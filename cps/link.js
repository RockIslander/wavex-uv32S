/* WaveX link: talks to a radio running WaveX 8.4 or newer, over the programming cable (Web Serial) or,
   from 8.5, over Bluetooth (Web Bluetooth). Used by the channel editor, Repeaters, Satellites, Studio and My radio.
   Frames: 5A A5, command letter, 3-byte address, 2-byte length, data, CRC-16/XMODEM of command..data.
   The radio answers 06 (then what was asked for) or 15 and a reason. See docs/HARDWARE.md in the repository. */
(function (root) {
  'use strict';
  const BASE = { PIC: 0x180000, STU: 0x1A6000, SAX: 0x1A8000, RPX: 0x1B0000, LOG: 0x170000, CHX: 0x1F0000, ZON: 0x1F8000 };
  const SERVICES = [0xffe0, 0xfff0, 0xff00, 0xffb0, 0xffc0, 0xffd0, 0xffe5, 0xae00, 0xae30, 0xfee7, 0x18f0, 0xe0ff, 0x1910];
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  function crc16(b) { let c = 0; for (const x of b) { c ^= x << 8; for (let i = 0; i < 8; i++) c = c & 0x8000 ? (c << 1 ^ 0x1021) & 0xFFFF : c << 1 & 0xFFFF; } return c; }
  function Err(msg) { const e = new Error(msg); e.friendly = true; return e; }
  const WHY = { A: 'that part of the memory cannot be written (this needs WaveX 8.5)', T: 'the memory chip did not answer in time', V: 'what was written did not read back the same', F: 'this radio\'s firmware does not know that command' };

  // ---- the two ways in: each gives { write(bytes), q (received bytes), close() } ----------------
  async function openCable() {
    if (!('serial' in navigator)) throw Err('The cable needs Chrome or Edge on a computer. On a phone, use Bluetooth.');
    let port;
    try { port = root.WXPORT || await navigator.serial.requestPort(); root.WXPORT = port; } catch (e) { throw Err('No cable was picked. If the list was empty, the computer does not see the cable: plug it in, and on Windows install its driver (CH340, CP210x or PL2303, the same one CHIRP needs), then try again.'); }
    try { await port.open({ baudRate: 115200 }); } catch (e) { root.WXPORT = null; throw Err('Could not open the cable\'s port. Close CHIRP, the flasher or another tab that is using it, then try again.'); }
    try { await port.setSignals({ dataTerminalReady: true, requestToSend: true }); } catch (e) { /* not all adapters allow it; the installer does the same */ }
    const w = port.writable.getWriter(), r = port.readable.getReader(), q = [];
    let on = true;
    (async () => { try { while (on) { const { value, done } = await r.read(); if (done) break; for (const b of value) q.push(b); } } catch (e) {} })();
    return { q, write: b => w.write(b), bt: false,
      close: async () => { on = false; try { await r.cancel(); } catch (e) {} try { r.releaseLock(); w.releaseLock(); await port.close(); } catch (e) {} } };
  }
  async function openBt(say) {
    if (!navigator.bluetooth) throw Err('Bluetooth needs Chrome or Edge (on Android, Windows, Mac or a Chromebook). Safari on an iPhone cannot do it.');
    let dev;
    try { dev = root.WXBTDEV || await navigator.bluetooth.requestDevice({ acceptAllDevices: true, optionalServices: SERVICES }); root.WXBTDEV = dev; } catch (e) { throw Err('No Bluetooth device was picked. Turn Bluetooth on at the radio first (Settings, first row).'); }
    say('Connecting to ' + (dev.name || 'the radio') + '…');
    let gatt;
    try { gatt = await dev.gatt.connect(); } catch (e) { root.WXBTDEV = null; throw Err('Could not connect. On the radio turn Bluetooth on (Settings, first row), keep it close, and try again.'); }
    const q = [], writes = [];
    for (const s of await gatt.getPrimaryServices()) {
      let cs = []; try { cs = await s.getCharacteristics(); } catch (e) { continue; }
      for (const c of cs) {
        if (c.properties.notify || c.properties.indicate) { c.addEventListener('characteristicvaluechanged', ev => { const v = ev.target.value; for (let i = 0; i < v.byteLength; i++) q.push(v.getUint8(i)); }); try { await c.startNotifications(); } catch (e) {} }
        if (c.properties.write || c.properties.writeWithoutResponse) writes.push(c);
      }
    }
    if (!writes.length) { try { gatt.disconnect(); } catch (e) {} throw Err('That device has no serial service. Pick the radio (often shown as UV-32) in the list.'); }
    let tx = writes[0];
    const write = async b => { for (let i = 0; i < b.length; i += 20) { const part = b.slice(i, i + 20); if (tx.properties.writeWithoutResponse) await tx.writeValueWithoutResponse(part); else await tx.writeValue(part); await sleep(24); } };
    const text = () => String.fromCharCode.apply(null, q.slice(-400));
    say('Matching speed with the radio…');
    const cand = writes.filter(c => c.properties.notify || c.properties.indicate).concat(writes);
    let ver = null;
    for (let i = 0; i < 90 && !ver; i++) {                 // "?" until the radio answers: it tries serial speeds meanwhile
      tx = cand[i % cand.length];
      try { await write(new TextEncoder().encode('?\n')); } catch (e) {}
      await sleep(330);
      const m = text().match(/#UV32 fw (\d+)\.(\d+)/); if (m) ver = [+m[1], +m[2]];
    }
    const close = async () => { try { gatt.disconnect(); } catch (e) {} };
    if (!ver) { await close(); throw Err('The radio did not answer over Bluetooth. Turn Bluetooth on at the radio (Settings, first row) and try again.'); }
    if (ver[0] < 8 || (ver[0] === 8 && ver[1] < 5)) { await close(); throw Err('This radio runs WaveX ' + ver.join('.') + '. Sending over Bluetooth needs 8.5; use the cable, or update first.'); }
    await sleep(400); q.length = 0;
    let ok = false;
    for (let i = 0; i < 8 && !ok; i++) { await write(new TextEncoder().encode('L\n')); for (let k = 0; k < 12 && !ok; k++) { await sleep(120); ok = /OK\r?\n/.test(text()); } }
    if (!ok) { await close(); throw Err('The radio did not open the link. Put it on its home screen (press Back) and try again.'); }
    await sleep(700); q.length = 0;
    return { q, write, close, bt: true };
  }

  // ---- a link: hello, version, then read / erase / write ------------------------------------------
  async function connect(via, say) {
    say = say || (() => {});
    const io = via === 'bt' ? await openBt(say) : await openCable();
    const q = io.q, slow = io.bt;
    const get = async ms => { const t = Date.now() + ms; while (Date.now() < t) { if (q.length) return q.shift(); await sleep(4); } return -1; };
    const take = async (n, ms) => { const out = []; while (out.length < n) { const b = await get(ms); if (b < 0) return null; out.push(b); } return out; };
    // The radio's answer starts with 06 (yes) or 15 (no). On its home screen it also prints a line of text about once a
    // second ("#st ..."), which can sit in front of the answer: that is passed over
    const answer = async ms => { const t = Date.now() + ms; for (let b; (b = await get(t - Date.now())) >= 0;) if (b === 0x06 || b === 0x15) return b; return -1; };
    // until nothing has come for a while: late answers to earlier questions
    const hush = async () => { for (let quiet = 0, last = -1; quiet < 2;) { await sleep(200); quiet = q.length === last ? quiet + 1 : 0; last = q.length; } q.length = 0; };
    function build(cmd, addr, data) {
      const body = new Uint8Array(6 + data.length);
      body.set([cmd.charCodeAt(0), addr >> 16 & 255, addr >> 8 & 255, addr & 255, data.length >> 8, data.length & 255]); body.set(data, 6);
      const c = crc16(body), f = new Uint8Array(4 + body.length); f.set([0x5A, 0xA5]); f.set(body, 2); f.set([c >> 8, c & 255], 2 + body.length);
      return f;
    }
    // one command; `more` extra bytes are expected after the 06. Three tries when nothing comes back.
    async function frame(cmd, addr, data, ms, more) {
      data = data || new Uint8Array(0); ms = (ms || 600) * (slow ? 3 : 1);
      const f = build(cmd, addr, data);
      for (let tries = 0; tries < 3; tries++) {
        q.length = 0; await io.write(f);
        const a = await answer(ms);
        if (a === 0x06) { if (!more) return []; const rest = await take(more, slow ? 3000 : 500); if (rest) return rest; continue; }
        if (a === 0x15) { const why = String.fromCharCode(await get(300)); if (why === 'C') continue; const e = Err('The radio refused: ' + (WHY[why] || why) + '.'); e.why = why; throw e; }
      }
      return null;
    }
    const link = { via, bt: io.bt, ver: [8, 4], caps: 0, nchan: 0, chip: 0, BASE };
    say(io.bt ? 'Opening the link…' : 'Looking for the radio…');
    let hello = null;
    for (let i = 0; i < (io.bt ? 4 : 24) && !hello; i++) {
      q.length = 0;
      if (!io.bt) await io.write(new Uint8Array(2048).fill(0xFF));       // the knock: 8.5 opens the link by itself
      await io.write(build('H', 0, new Uint8Array(0)));
      const a = await answer(io.bt ? 2500 : 1200);
      if (a === 0x06) { const r = await take(4, 500); if (r) hello = r; }
      if (!hello && i === 4) say('Still looking… On the radio, go to the home screen (press Back). On WaveX 8.4, open Tools → Load channels.');
    }
    if (!hello) { await io.close(); root.WXPORT = null; throw Err('No answer from the radio. Check the cable, switch the radio on and leave it on its home screen. (WaveX 8.4: open Tools → Load channels first.)'); }
    link.chip = hello[0] << 16 | hello[1] << 8 | hello[2];
    await hush();                                          // answers to earlier hellos may still be on their way: let them pass
    // the version. A late hello answer in its place (chip id, not a version) is thrown away and the question asked again;
    // before, the page then took any radio for 8.4 and refused to read it. Only a radio that says it doesn't know the
    // question is 8.4
    let known = false;
    for (let i = 0; i < 5 && !known; i++) {
      let v = null;
      try { v = await frame('V', 0, null, 600, 7); } catch (e) { if (e.why !== 'F') throw e; break; }
      if (v && v[0] >= 8 && v[0] < 30 && v[1] < 100 && !v[5] && !v[6]) { link.ver = [v[0], v[1]]; link.caps = v[2]; link.nchan = v[3] | v[4] << 8; known = true; }
      else if (i === 4) { await io.close(); throw Err('The radio answered, but not clearly. Push the cable all the way in, leave the radio on its home screen and try again.'); }
      else await hush();
    }
    link.is85 = link.ver[0] > 8 || (link.ver[0] === 8 && link.ver[1] >= 5);
    try { localStorage.setItem('wx-radio-ver', link.ver.join('.')); } catch (e) {}   // 9.2: what the last radio runs (Studio's 9.2 key jobs)
    link.need85 = what => { if (!link.is85) throw Err(what + ' needs WaveX 8.5 on the radio. This one runs ' + link.ver.join('.') + '.'); };
    /* 9.4: the radio's own screen says what is going on: an app tile, a line of up to 21 characters and a bar. A job is
       [icon, colour, text]: the icon is an app's number, the colour one of the theme's (6 green 8 cyan 9 blue 12 orange
       13 purple). At most twice a second (Bluetooth: once): drawing takes the radio time */
    let job = '', pct = -1, at = 0;
    link.show = async (j, f) => {
      if (!j || !(link.caps & 4)) return;
      const p = Math.max(0, Math.min(100, Math.round(f * 100))), k = j.join(), same = k === job && p >= pct;
      if (same && (p === pct || Date.now() - at < (io.bt ? 1000 : 450))) return;
      const d = same ? [p] : [p, j[0], j[1], ...[...j[2].replace(/[^ -~]/g, '-').slice(0, 21)].map(c => c.charCodeAt(0))];
      job = k; pct = p; try { await frame('P', 0, Uint8Array.from(d), 500); } catch (e) {}
      at = Date.now();
    };
    link.label = null;
    link.erase = async addr => { if (!await frame('E', addr, null, 2500)) throw Err('The radio stopped answering while erasing. Try again.'); };
    link.read = async (addr, n, prog) => {
      link.need85('Reading from the radio');
      const out = new Uint8Array(n);
      const step = io.bt ? 64 : 256;                   // Bluetooth: small pieces, so the radio's Bluetooth module never has to hold a long answer
      for (let a = 0; a < n; a += step) {
        const k = Math.min(step, n - a); let ok = false;
        for (let t = 0; t < 4 && !ok; t++) { if (t && io.bt) await sleep(300); const r = await frame('R', addr + a, new Uint8Array([k >> 8, k & 255]), 800, k + 2); if (r && crc16(r.slice(0, k)) === (r[k] << 8 | r[k + 1])) { out.set(r.slice(0, k), a); ok = true; } }
        if (!ok) throw Err('Reading stopped at ' + Math.round(100 * a / n) + '%. Try again.');
        if (prog) prog((a + k) / n); if (link.label) await link.show(link.label, (a + k) / n);
      }
      return out;
    };
    // a block with a 16-byte head: erase its sectors, write the pages, the head last (a transfer cut short leaves no valid block)
    link.write = async (base, img, prog, wholeArea) => {
      const sectors = Math.ceil((wholeArea || img.length) / 4096), pages = Math.ceil(img.length / 256);
      for (let s = 0; s < sectors; s++) { await link.erase(base + s * 4096); if (prog) prog(0.15 * (s + 1) / sectors, 'Erasing'); if (link.label) await link.show(link.label, 0.15 * (s + 1) / sectors); }
      for (let p = 0; p < pages; p++) {
        const from = p === 0 ? 16 : p * 256, to = Math.min(img.length, (p + 1) * 256);
        if (to > from && !await frame('W', base + from, img.subarray(from, to), 1200)) throw Err('Sending stopped at ' + Math.round(100 * p / pages) + '%. Try again.');
        if (prog) prog(0.15 + 0.85 * (p + 1) / pages, 'Sending'); if (link.label) await link.show(link.label, 0.15 + 0.85 * (p + 1) / pages);
      }
      if (!await frame('W', base, img.subarray(0, 16), 1200)) throw Err('Could not finish. Try again.');
    };
    link.raw = async (base, data, prog) => {                 // no head: the boot picture
      const sectors = Math.ceil(data.length / 4096), pages = Math.ceil(data.length / 256);
      for (let s = 0; s < sectors; s++) { await link.erase(base + s * 4096); if (prog) prog(0.1 * (s + 1) / sectors, 'Erasing'); if (link.label) await link.show(link.label, 0.1 * (s + 1) / sectors); }
      for (let p = 0; p < pages; p++) {
        if (!await frame('W', base + p * 256, data.subarray(p * 256, Math.min(data.length, (p + 1) * 256)), 1200)) throw Err('Sending stopped at ' + Math.round(100 * p / pages) + '%. Try again.');
        if (prog) prog(0.1 + 0.9 * (p + 1) / pages, 'Sending'); if (link.label) await link.show(link.label, 0.1 + 0.9 * (p + 1) / pages);
      }
    };
    /* Before the first write to a part of the memory chip: it should be empty or hold WaveX's own block. This area
       was empty on the radios looked at, but a production run could differ, so anything else is asked about first. */
    link.vacant = async (spots, magic, what) => {
      if (!link.is85) return;                          // 8.4 cannot read back
      for (const at of [].concat(spots)) {
        const h = await link.read(at, 16);
        const blank = h.every(x => x === 0xFF), ours = magic && at === [].concat(spots)[0] && [...magic].every((c, i) => h[i] === c.charCodeAt(0));
        if (blank || ours) continue;
        if (root.confirm('The part of the radio\'s memory that ' + what + ' would use already holds something that WaveX 8.5 did not put there. ' +
          'It may be left over from a transfer that was cut short or from an earlier test build, or this radio may keep its own data there.\n\nIf you are not sure, press Cancel and save a backup first (My radio, Backup).\n\nOverwrite it?')) return;
        throw Err('Nothing was changed.');
      }
    };
    link.theme = async n => { await frame('T', 0, new Uint8Array([n]), 1500); };
    link.finish = async good => { if (good) await link.show([24, 6, good === true ? 'Done' : good], 1); try { await frame('Q', 0, good && link.caps & 4 ? new Uint8Array([1]) : null, 600); } catch (e) {} };
    link.close = io.close;
    return link;
  }

  /* One visit to the radio: connect, do the work, finish (the radio restarts if anything changed), hang up.
     ui: { say(text, cls), prog(fraction, word) }. Returns what fn returns, or undefined after an error (already shown). */
  async function session(via, ui, fn) {
    let link = null;
    const say = (t, cls) => ui.say(t, cls), prog = (f, word) => ui.prog && ui.prog(f, word);
    try {
      link = await connect(via, say);
      const out = await fn(link, prog);
      await link.finish();
      return out === undefined ? true : out;
    } catch (e) {
      if (e.message) say(e.friendly ? e.message : 'Something went wrong: ' + e.message, 'bad');
      if (link) await link.finish();
    } finally { if (link) await link.close(); if (ui.prog) ui.prog(-1); }
  }

  /* The little bar every page uses: Cable / Bluetooth choice, a line of status, a progress line.
     el: an empty element. Returns { via(), say(), prog() }. */
  function bar(el) {
    el.innerHTML = '<div class="lkbar"><span class="lkby">Connect by</span><label><input type="radio" name="lkvia" value="cable" checked> Cable</label><label><input type="radio" name="lkvia" value="bt"> Bluetooth</label>' +
      '<span class="lkmeter" hidden><i></i></span></div><p class="chmsg lkmsg" role="status"></p>';
    const msg = el.querySelector('.lkmsg'), meter = el.querySelector('.lkmeter'), fill = meter.firstChild;
    try { const v = localStorage.getItem('wx-via'); if (v === 'bt' && navigator.bluetooth) el.querySelector('input[value=bt]').checked = true; } catch (e) {}
    el.addEventListener('change', e => { if (e.target.name === 'lkvia') try { localStorage.setItem('wx-via', e.target.value); } catch (x) {} });
    return {
      via: () => el.querySelector('input[name=lkvia]:checked').value,
      say: (t, cls) => { msg.textContent = t; msg.className = 'chmsg lkmsg ' + (cls || ''); },
      prog: (f, word) => { meter.hidden = f < 0; if (f >= 0) { fill.style.width = Math.round(f * 100) + '%'; msg.textContent = (word || 'Working') + '… ' + Math.round(f * 100) + '%'; msg.className = 'chmsg lkmsg'; } }
    };
  }
  const u16 = (b, o, v) => { b[o] = v & 255; b[o + 1] = v >> 8 & 255; }, u32 = (b, o, v) => { u16(b, o, v & 0xFFFF); u16(b, o + 2, v >>> 16); };
  const str = (b, o, s, n) => { for (let i = 0; i < n; i++) b[o + i] = i < s.length ? s.charCodeAt(i) & 0x7F : 0; };
  root.WX = { BASE, connect, session, bar, crc16, u16, u32, str, sleep };
})(window);
