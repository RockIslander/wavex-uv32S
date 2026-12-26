/* WaveX My Radio link layer: Web Serial and Web Bluetooth for WaveX 8.4+.
   Frames: 5A A5, command, 3-byte BE address, 2-byte BE length, data, CRC-16/XMODEM (BE).
   Reply: 06 + data, or 15 + reason. See docs/HARDWARE.md. GPL-3.0. */
(function (root) {
  'use strict';

  const BASE = Object.freeze({
    PIC: 0x180000, STU: 0x1A6000, SAX: 0x1A8000, RPX: 0x1B0000, FMX: 0x1C8000,
    LOG: 0x170000, CHX: 0x1F0000
  });
  const SERVICES = [0xffe0, 0xfff0, 0xff00, 0xffb0, 0xffc0, 0xffd0, 0xffe5,
    0xae00, 0xae30, 0xfee7, 0x18f0, 0xe0ff, 0x1910];
  const WHY = {
    A: 'that part of the memory cannot be written (it needs WaveX 8.5)',
    T: 'the memory chip did not answer in time',
    V: 'what was written did not read back the same',
    F: "this radio's firmware does not know that command"
  };

  const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

  function crc16(bytes) {
    let crc = 0;
    for (let i = 0; i < bytes.length; i++) {
      crc ^= bytes[i] << 8;
      for (let bit = 0; bit < 8; bit++) {
        crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
      }
    }
    return crc;
  }

  function friendly(message) {
    const err = new Error(message);
    err.friendly = true;
    return err;
  }
  function cancelError() {
    const err = new Error('');
    err.friendly = true;
    err.cancelled = true;
    return err;
  }

  function buildFrame(cmd, addr, data) {
    data = data || new Uint8Array(0);
    const body = new Uint8Array(6 + data.length);
    body[0] = cmd.charCodeAt(0);
    body[1] = (addr >>> 16) & 255;
    body[2] = (addr >>> 8) & 255;
    body[3] = addr & 255;
    body[4] = (data.length >>> 8) & 255;
    body[5] = data.length & 255;
    body.set(data, 6);
    const crc = crc16(body);
    const frame = new Uint8Array(4 + body.length);
    frame[0] = 0x5A;
    frame[1] = 0xA5;
    frame.set(body, 2);
    frame[2 + body.length] = (crc >>> 8) & 255;
    frame[3 + body.length] = crc & 255;
    return frame;
  }

  /* ---- programming cable (Web Serial) ---- */
  async function openCable() {
    if (!('serial' in navigator)) {
      throw friendly('The cable needs Chrome or Edge on a computer. On a phone, use Bluetooth.');
    }
    let port;
    try { port = await navigator.serial.requestPort(); } catch (e) { throw cancelError(); }
    try {
      await port.open({ baudRate: 115200 });
    } catch (e) {
      throw friendly("Could not open the cable's port. Close CHIRP, the flasher or another tab that uses it, then try again.");
    }
    const writer = port.writable.getWriter();
    const reader = port.readable.getReader();
    const q = [];
    let running = true;
    (async () => {
      try {
        while (running) {
          const { value, done } = await reader.read();
          if (done) break;
          if (value) for (let i = 0; i < value.length; i++) q.push(value[i]);
        }
      } catch (e) { /* port closed or unplugged */ }
    })();
    return {
      q,
      bt: false,
      write: bytes => writer.write(bytes),
      close: async () => {
        running = false;
        try { await reader.cancel(); } catch (e) {}
        try { reader.releaseLock(); } catch (e) {}
        try { await writer.close(); } catch (e) {}
        try { writer.releaseLock(); } catch (e) {}
        try { await port.close(); } catch (e) {}
      }
    };
  }

  /* ---- Bluetooth (Web Bluetooth, WaveX 8.5+) ---- */
  async function openBluetooth(say) {
    say = say || (() => {});
    if (!navigator.bluetooth || typeof navigator.bluetooth.requestDevice !== 'function') {
      throw friendly('Bluetooth is not available in this browser. Use Chrome or Edge on Android, Windows, Mac or ChromeOS. On Linux, turn on chrome://flags/#enable-experimental-web-platform-features and restart Chrome.');
    }
    let device;
    try {
      device = await navigator.bluetooth.requestDevice({ acceptAllDevices: true, optionalServices: SERVICES });
    } catch (e) {
      const msg = (e && e.message) || '';
      if (e && e.name === 'NotFoundError' && (!msg || /cancel|chooser|abort|select/i.test(msg))) throw cancelError();
      throw friendly('Could not open the Bluetooth list' + (msg ? ': ' + msg : '.') + ' Check that Bluetooth is on in this computer and try again.');
    }
    say('Connecting to ' + (device.name || 'the radio') + '…');
    let gatt = null;
    for (let attempt = 0; attempt < 3 && !gatt; attempt++) {
      try { gatt = await device.gatt.connect(); }
      catch (e) { if (attempt < 2) await sleep(500); }
    }
    if (!gatt) {
      throw friendly('Could not connect. Turn Bluetooth on at the radio (Settings, first row), keep it close, and try again.');
    }
    const q = [];
    const writeChars = [];
    try {
      const services = await gatt.getPrimaryServices();
      for (const service of services) {
        let chars = [];
        try { chars = await service.getCharacteristics(); } catch (e) { continue; }
        for (const ch of chars) {
          if (ch.properties.notify || ch.properties.indicate) {
            ch.addEventListener('characteristicvaluechanged', ev => {
              const value = ev.target.value;
              if (value) for (let i = 0; i < value.byteLength; i++) q.push(value.getUint8(i));
            });
            try { await ch.startNotifications(); } catch (e) {}
          }
          if (ch.properties.write || ch.properties.writeWithoutResponse) writeChars.push(ch);
        }
      }
    } catch (e) {
      try { gatt.disconnect(); } catch (x) {}
      throw friendly('Could not list the Bluetooth services of that device. Pick the radio and try again.');
    }
    const close = async () => { try { gatt.disconnect(); } catch (e) {} };
    if (!writeChars.length) {
      await close();
      throw friendly('That device has no serial service. Pick the radio (often shown as walkie-talkie or UV-32) in the list.');
    }
    let tx = writeChars[0];
    const write = async bytes => {
      for (let i = 0; i < bytes.length; i += 20) {
        const part = bytes.slice(i, i + 20);
        if (tx.properties.writeWithoutResponse) await tx.writeValueWithoutResponse(part);
        else await tx.writeValue(part);
        await sleep(24);
      }
    };
    const encoder = new TextEncoder();
    const replyText = () => {
      const slice = q.slice(-400);
      let text = '';
      for (let i = 0; i < slice.length; i += 100) text += String.fromCharCode.apply(null, slice.slice(i, i + 100));
      return text;
    };
    say('Matching speed with the radio…');
    const candidates = writeChars.filter(c => c.properties.notify || c.properties.indicate).concat(writeChars);
    let btVer = null;
    for (let i = 0; i < 90 && !btVer; i++) {
      tx = candidates[i % candidates.length];
      try { await write(encoder.encode('?\n')); } catch (e) {}
      await sleep(330);
      const match = replyText().match(/#UV32 fw (\d+)\.(\d+)/);
      if (match) btVer = [+match[1], +match[2]];
    }
    if (!btVer) {
      await close();
      throw friendly('The radio did not answer over Bluetooth. Turn Bluetooth on at the radio (Settings, first row), keep it close, and try again. If you picked another device, pick the radio (often shown as walkie-talkie or UV-32).');
    }
    if (btVer[0] < 8 || (btVer[0] === 8 && btVer[1] < 5)) {
      await close();
      throw friendly('This radio runs WaveX ' + btVer.join('.') + '. Sending over Bluetooth needs 8.5; use the cable, or update first.');
    }
    await sleep(400);
    q.length = 0;
    tx = writeChars.find(c => String(c.uuid).toLowerCase().includes('ffe1')) ||
      writeChars.find(c => (c.properties.notify || c.properties.indicate) && c.properties.write) ||
      writeChars.find(c => c.properties.notify || c.properties.indicate) || tx;
    const statusScreen = async () => {           // last field of the radio's S; status line: 0 = home
      q.length = 0;
      try { await write(encoder.encode('S\n')); } catch (e) { return -1; }
      for (let t = 0; t < 8; t++) {
        await sleep(80);
        const lines = replyText().match(/S;[^\r\n]*\r?\n/g);
        if (lines && lines.length) {
          const last = lines[lines.length - 1].replace(/[\r\n]+$/, '');
          const n = Number(last.slice(last.lastIndexOf(';') + 1));
          if (Number.isFinite(n)) return n;
        }
      }
      return -1;
    };
    let screen = await statusScreen();
    let backs = 0;
    for (; backs < 4 && screen !== 0; backs++) { // the radio only opens the link on its home screen
      say('Putting the radio on its home screen…');
      q.length = 0;
      try { await write(encoder.encode('K0\n')); } catch (e) {}
      await sleep(300);
      screen = await statusScreen();
    }
    say('Opening the link…');
    let opened = false;
    for (let i = 0; i < 8 && !opened; i++) {
      if (i) {
        await sleep(300);
        if (screen !== 0 && backs < 6) {
          try { await write(encoder.encode('K0\n')); } catch (e) {}
          await sleep(300);
          backs++;
          screen = await statusScreen();
        }
        q.length = 0;
      }
      await write(encoder.encode('L\n'));
      for (let k = 0; k < 12 && !opened; k++) {
        await sleep(120);
        opened = /OK\r?\n/.test(replyText());
      }
    }
    if (!opened) {
      await close();
      throw friendly('The radio did not open the link. Put it on its home screen (press Back) and try again.');
    }
    await sleep(700);
    q.length = 0;
    return { q, write, bt: true, close };
  }

  /* ---- link protocol on an open transport ---- */
  async function connectIO(io, say) {
    say = say || (() => {});
    const q = io.q;
    const slow = !!io.bt;
    const get = async ms => {
      const end = Date.now() + ms;
      while (Date.now() < end) {
        if (q.length) return q.shift();
        await sleep(4);
      }
      return -1;
    };
    const take = async (n, ms) => {
      const out = [];
      while (out.length < n) {
        const b = await get(ms);
        if (b < 0) return null;
        out.push(b);
      }
      return out;
    };
    async function frame(cmd, addr, data, ms, more) {
      data = data || new Uint8Array(0);
      const timeout = (ms || 600) * (slow ? 3 : 1);
      const bytes = buildFrame(cmd, addr, data);
      for (let attempt = 0; attempt < 3; attempt++) {
        q.length = 0;
        try { await io.write(bytes); } catch (e) {
          throw friendly('Lost the connection to the radio. Check the cable or Bluetooth and try again.');
        }
        const first = await get(timeout);
        if (first === 0x06) {
          if (!more) return [];
          const rest = await take(more, slow ? 3000 : 500);
          if (rest) return rest;
          continue;
        }
        if (first === 0x15) {
          const code = await get(300);
          const why = code >= 0 ? String.fromCharCode(code) : '';
          if (why === 'C') continue;
          const err = friendly('The radio refused: ' + (WHY[why] || why || 'no reason given') + '.');
          err.why = why;
          throw err;
        }
      }
      return null;
    }

    const link = { via: io.bt ? 'bt' : 'cable', bt: !!io.bt, ver: [8, 4], caps: 0, nchan: 0, chip: 0, BASE, hasBanks: false, hasBankNames: false, hasFm: false };
    say(io.bt ? 'Opening the link…' : 'Looking for the radio…');
    let hello = null;
    const attempts = io.bt ? 4 : 24;
    for (let i = 0; i < attempts && !hello; i++) {
      q.length = 0;
      if (!io.bt) {
        try { await io.write(new Uint8Array(2048).fill(0xFF)); } catch (e) {}
      }
      try { await io.write(buildFrame('H', 0, new Uint8Array(0))); } catch (e) {}
      const first = await get(io.bt ? 2500 : 1200);
      if (first === 0x06) {
        const rest = await take(4, 500);
        if (rest) hello = rest;
      }
      if (!hello && i === 4) say('Still looking… On the radio, go to the home screen (press Back). On WaveX 8.4, open Tools → Load channels.');
    }
    if (!hello) {
      try { await io.close(); } catch (e) {}
      if (io.bt) throw friendly('No answer from the radio over Bluetooth. Turn Bluetooth on at the radio (Settings, first row), keep it close, and try again.');
      throw friendly('No answer from the radio. Check the cable, switch the radio on and leave it on its home screen. (WaveX 8.4: open Tools → Load channels first.)');
    }
    link.chip = (hello[0] << 16) | (hello[1] << 8) | hello[2];
    for (let quiet = 0, last = -1, guard = 0; quiet < 2 && guard < 20; guard++) {
      await sleep(200);
      quiet = q.length === last ? quiet + 1 : 0;
      last = q.length;
    }
    q.length = 0;
    try {
      const ver = await frame('V', 0, null, 600, 7);
      if (ver && ver[0] >= 8 && ver[0] < 30 && ver[1] < 100) {
        link.ver = [ver[0], ver[1]];
        link.caps = ver[2];
        link.nchan = ver[3] | (ver[4] << 8);
      }
    } catch (e) {
      if (e.why !== 'F') throw e;
    }
    link.is85 = link.ver[0] > 8 || (link.ver[0] === 8 && link.ver[1] >= 5);
    link.need85 = what => {
      if (!link.is85) throw friendly(what + ' needs WaveX 8.5 on the radio. This one runs ' + link.ver.join('.') + '.');
    };
    link.hasBanks = !!(link.caps & 4);            // 10.4scan: B command and scan bank mask
    link.hasBankNames = !!(link.caps & 8);        // 10.4scan update: N command and scan bank names
    link.hasFm = !!(link.caps & 16);              // 10.4scan: FM radio channel list (FMX at 0x1C8000)
    link.needFm = what => {
      link.need85(what);
      if (!link.hasFm) {
        throw friendly(what + ' needs the latest scanner firmware (10.4scan with FM radio channels). Update the radio first. This radio reports WaveX ' + link.ver.join('.') + '.');
      }
    };

    // Scan bank selection and names: offsets page at 0x0801F400 (R address 0x81F400). The page is valid only when
    // word 511 (0x0801F7FE, OF_MAGIC 0x4F46) is present; otherwise the radio scans all channels and has no names.
    // Word 259 (0x81F606) holds the 15-bit mask; words 260-319 (0x81F608, 120 bytes) hold the 15 names, 8 characters each.
    link.readBanks = async () => {
      if (!link.hasBanks) return null;
      const h = await link.read(0x81F7FE, 2);
      if ((h[0] | (h[1] << 8)) !== 0x4F46) return 0;
      const b = await link.read(0x81F606, 2);
      const mask = b[0] | (b[1] << 8);
      return mask === 0xFFFF ? 0 : mask & 0x7FFF;
    };
    link.setBanks = async mask => {
      link.need85('Saving the scan bank on/off selection');
      if (!link.hasBanks) throw friendly('Turning scan banks on or off over the link needs scanner firmware 10.4scan. This radio reports WaveX ' + link.ver.join('.') + '.');
      const m = mask & 0x7FFF;
      const reply = await frame('B', 0, new Uint8Array([m & 255, (m >> 8) & 255]), 2000);
      if (!reply) throw friendly('The radio stopped answering while saving the bank on/off selection. Try again.');
    };
    const D = root.WXData;                        // bank count, name length and name cleaning (radio-data.js)
    link.needBankNames = what => {
      link.need85(what);
      if (!link.hasBankNames) {
        throw friendly(what + ' over the link needs the latest scanner firmware (10.4scan with bank names). Update the radio first. This radio reports WaveX ' + link.ver.join('.') + '.');
      }
    };
    link.readBankNames = async () => {
      if (!link.hasBankNames) return null;
      const h = await link.read(0x81F7FE, 2);
      if ((h[0] | (h[1] << 8)) !== 0x4F46) return new Array(D.BANK_COUNT).fill('');
      const raw = await link.read(0x81F608, D.BANK_COUNT * D.BANK_NAME_MAX);
      const names = [];
      for (let b = 0; b < D.BANK_COUNT; b++) {
        let s = '';
        for (let i = 0; i < D.BANK_NAME_MAX; i++) {
          const c = raw[b * D.BANK_NAME_MAX + i];
          if (c < 0x20 || c > 0x7e) break;
          s += String.fromCharCode(c);
        }
        names.push(D.sanitizeBankName(s));
      }
      return names;
    };
    link.setBankNames = async names => {
      link.needBankNames('Saving scan bank names');
      const data = new Uint8Array(D.BANK_COUNT * D.BANK_NAME_MAX);
      for (let b = 0; b < D.BANK_COUNT; b++) {
        const s = D.sanitizeBankName(names && names[b]);
        for (let i = 0; i < s.length; i++) data[b * D.BANK_NAME_MAX + i] = s.charCodeAt(i);
      }
      const reply = await frame('N', 0, data, 2500);
      if (!reply) throw friendly('The radio stopped answering while saving the bank names. Try again.');
    };

    link.erase = async addr => {
      if (!await frame('E', addr, null, 2500)) throw friendly('The radio stopped answering while erasing. Try again.');
    };

    link.read = async (addr, length, prog) => {
      link.need85('Reading from the radio');
      const out = new Uint8Array(length);
      const step = io.bt ? 64 : 256;
      for (let offset = 0; offset < length; offset += step) {
        const n = Math.min(step, length - offset);
        let done = false;
        for (let attempt = 0; attempt < 4 && !done; attempt++) {
          if (attempt && io.bt) await sleep(300);
          const reply = await frame('R', addr + offset, new Uint8Array([n >> 8, n & 255]), 800, n + 2);
          if (reply && crc16(reply.slice(0, n)) === ((reply[n] << 8) | reply[n + 1])) {
            out.set(reply.slice(0, n), offset);
            done = true;
          }
        }
        if (!done) throw friendly('Reading stopped at ' + Math.round(100 * offset / length) + '%. Try again.');
        if (prog) prog((offset + n) / length);
      }
      return out;
    };

    link.write = async (base, image, prog) => {
      const sectors = Math.ceil(image.length / 4096);
      const pages = Math.ceil(image.length / 256);
      for (let s = 0; s < sectors; s++) {
        await link.erase(base + s * 4096);
        if (prog) prog(0.15 * (s + 1) / sectors, 'Erasing');
      }
      for (let p = 0; p < pages; p++) {
        const from = p === 0 ? 16 : p * 256;
        const to = Math.min(image.length, (p + 1) * 256);
        if (to > from && !await frame('W', base + from, image.subarray(from, to), 1200)) {
          throw friendly('Sending stopped at ' + Math.round(100 * p / pages) + '%. Try again.');
        }
        if (prog) prog(0.15 + 0.85 * (p + 1) / pages, 'Sending');
      }
      if (!await frame('W', base, image.subarray(0, 16), 1200)) throw friendly('Could not finish. Try again.');
    };

    link.vacant = async (spots, magic, what) => {
      if (!link.is85) return;
      const list = [].concat(spots);
      for (const at of list) {
        const head = await link.read(at, 16);
        const blank = head.every(b => b === 0xFF);
        const ours = !!magic && at === list[0] && Array.from(magic).every((ch, i) => head[i] === ch.charCodeAt(0));
        if (blank || ours) continue;
        const overwrite = root.confirm("The part of the radio's memory that " + what + ' would use already holds something that WaveX did not put there. ' +
          'It may be left over from a transfer that was cut short, an earlier test build, or data this radio keeps there.\n\n' +
          'If you are not sure, press Cancel and save a backup first (Radio tab, Backup).\n\nOverwrite it?');
        if (!overwrite) throw friendly('Nothing was changed.');
        return;
      }
    };

    link.finish = async () => { try { await frame('Q', 0, null, 600); } catch (e) {} };
    link.close = () => io.close();
    return link;
  }

  async function connect(via, say) {
    const io = via === 'bt' ? await openBluetooth(say || (() => {})) : await openCable();
    try { return await connectIO(io, say); }
    catch (e) { try { await io.close(); } catch (x) {} throw e; }
  }

  /* One visit to the radio: connect, do the work, finish, hang up.
     ui: { say(text, cls), prog(fraction, word) }. Returns fn's result, true, or undefined on error. */
  async function session(via, ui, fn) {
    let link = null;
    const say = (text, cls) => ui && ui.say && ui.say(text, cls);
    const prog = (f, word) => ui && ui.prog && ui.prog(f, word);
    try {
      link = await connect(via, say);
      const value = await fn(link, prog);
      await link.finish();
      return value === undefined ? true : value;
    } catch (e) {
      if (e && e.cancelled) say('Cancelled — nothing was changed.', '');
      else if (e && e.message) say(e.friendly ? e.message : 'Something went wrong: ' + e.message, 'bad');
      else say('Something went wrong. Try again.', 'bad');
      if (link) { try { await link.finish(); } catch (x) {} }
      return undefined;
    } finally {
      if (link) { try { await link.close(); } catch (e) {} }
      if (ui && ui.prog) ui.prog(-1);
    }
  }

  root.WXRadio = { BASE, SERVICES, WHY, crc16, buildFrame, openCable, openBluetooth, connectIO, connect, session };
})(window);
