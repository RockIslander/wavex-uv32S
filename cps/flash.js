/* WaveX offline firmware flashing engine.
   Reads firmware from the repository catalog or a downloaded .bin/.html file, checks it,
   and writes it through the UV-32 update loader over a Web Serial cable.
   Loader protocol: AA cmd arg lenHi lenLo data... crcHi crcLo EF (CRC-16/XMODEM over cmd..data).
   Blocks are 1024 bytes; middle blocks are XOR-scrambled exactly as the loader expects.
   GPL-3.0, WaveX. */
(function (root) {
  'use strict';

  const BAUD = 115200;
  const PKG = 1024;
  const MIN_BLOCKS = 100;
  const MAX_BLOCKS = 120;
  const KEYS = { 1: [0x4B, 0x44, 0x48, 0x54], 2: [0x52, 0x42, 0x47, 0x49] };
  const TIMING = {
    loaderReply: 2000,
    loaderWrite: 6000,
    loaderEnd: 700,
    enterEvery: 30,
    look: 8000,
    find: 150000,
    ready: 8000,
    readyStep: 200,
  };
  const LOADER_ERRORS = {
    0xE1: 'damaged or wrong-sized frame',
    0xE2: 'block out of order',
    0xE3: 'storing the block failed',
    0xE5: 'command not accepted now',
  };

  const sleep = ms => new Promise(r => setTimeout(r, ms));
  function Err(message) { const e = new Error(message); e.friendly = true; return e; }

  function crc16(bytes) {
    let crc = 0;
    for (let i = 0; i < bytes.length; i++) {
      crc ^= bytes[i] << 8;
      for (let bit = 0; bit < 8; bit++) crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
    }
    return crc;
  }

  function crc32(bytes) {
    let c = 0xFFFFFFFF;
    for (let i = 0; i < bytes.length; i++) {
      c ^= bytes[i];
      for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xEDB88320 & -(c & 1));
    }
    return (c ^ 0xFFFFFFFF) >>> 0;
  }

  function verIn(img) {
    let t = '';
    const n = Math.min(img.length, 200000);
    for (let i = 0; i < n; i += 8192) t += String.fromCharCode.apply(null, img.subarray(i, Math.min(n, i + 8192)));
    const m = t.match(/UV-?32 fw (\d+\.\d+[a-z]?)/);
    return m ? m[1] : '';
  }

  async function sha256(bytes) {
    if (root.crypto && root.crypto.subtle && typeof root.crypto.subtle.digest === 'function') {
      try {
        const h = await root.crypto.subtle.digest('SHA-256', bytes);
        return Array.from(new Uint8Array(h), b => b.toString(16).padStart(2, '0')).join('');
      } catch (e) { /* fall back below */ }
    }
    return '';
  }

  function b64decode(s) {
    if (typeof atob === 'function') return Uint8Array.from(atob(s), c => c.charCodeAt(0));
    return Uint8Array.from(Buffer.from(s, 'base64'));
  }

  function validateImage(img, name) {
    const tag = name ? '"' + name + '" ' : '';
    if (!(img instanceof Uint8Array)) throw Err('The firmware file has no readable bytes.');
    if (img.length < MIN_BLOCKS * PKG || img.length > MAX_BLOCKS * PKG) {
      throw Err('That file is not WaveX UV-32 firmware: its size is ' + img.length.toLocaleString() + ' bytes, outside the firmware range (about 100–120 KB).');
    }
    const dv = new DataView(img.buffer, img.byteOffset, img.byteLength);
    const sp = dv.getUint32(0, true), entry = dv.getUint32(4, true);
    if ((sp & 0x2FFE0000) !== 0x20000000) throw Err('That file is not UV-32 firmware: the first word is not a radio stack address.');
    if ((entry & 1) !== 1 || entry < 0x08001000 || entry >= 0x08001000 + img.length) {
      throw Err('That file is not UV-32 firmware: the start address is outside the program.');
    }
    const ver = verIn(img);
    if (!ver) throw Err('That file is not UV-32 firmware: no WaveX version string was found inside it.');
    return { name: name || '', ver, len: img.length, crc16: crc16(img), crc32: crc32(img), sha256: '', img };
  }

  async function parseFirmwareBytes(bytes, name) {
    const text = new TextDecoder().decode(bytes);
    const html = /\.html?$/i.test(name || '') || /^\s*<!doctype html|<html[\s>]/i.test(text.slice(0, 400)) || /const\s+PROGRAM/.test(text.slice(0, 400000));
    if (!html) return validateImage(bytes, name);
    let m = text.match(/const\s+PROGRAM\s*=\s*\{\s*b64:\s*"([A-Za-z0-9+/=]+)",\s*len:\s*(\d+),\s*crc:\s*0x([0-9A-Fa-f]+),\s*sha256:\s*"([0-9A-Fa-f]+)"/);
    if (!m) {
      // Older scanner/combined pages keep one or more images in a PROGRAMS block.
      const block = text.match(/const\s+PROGRAMS\s*=\s*\{([\s\S]*?)\};/);
      if (block) {
        const entry = block[1].match(/(?:^|[,{\s])(?:(\w+):\s*)?\{\s*b64:\s*"([A-Za-z0-9+/=]+)",\s*len:\s*(\d+),\s*crc:\s*0x([0-9A-Fa-f]+),\s*sha256:\s*"([0-9A-Fa-f]+)"/);
        if (entry) m = [entry[0], entry[2], entry[3], entry[4], entry[5]];
      }
    }
    if (!m) throw Err('There is no radio firmware inside that HTML file.');
    let img;
    try { img = b64decode(m[1]); } catch (e) { throw Err('The firmware inside that HTML file is damaged (bad base64).'); }
    const len = +m[2], crc = parseInt(m[3], 16), sha = m[4].toLowerCase();
    if (img.length !== len || crc16(img) !== crc) throw Err('The firmware inside that HTML file is damaged (length or checksum does not match).');
    const gotSha = await sha256(img);
    if (gotSha && gotSha !== sha) throw Err('The firmware inside that HTML file is damaged (SHA-256 does not match).');
    const info = validateImage(img, name);
    info.sha256 = sha;
    return info;
  }

  async function loadFile(file) {
    const buf = await file.arrayBuffer();
    return parseFirmwareBytes(new Uint8Array(buf), file.name || 'firmware');
  }

  async function loadBytes(bytes, name) {
    return parseFirmwareBytes(bytes, name || 'firmware.bin');
  }

  function catalog() {
    return (root.WX_FIRMWARE && Array.isArray(root.WX_FIRMWARE.programs)) ? root.WX_FIRMWARE.programs : [];
  }

  async function loadCatalog(name) {
    const entry = catalog().find(p => p.name === name);
    if (!entry) throw Err('That firmware is not in the bundled git list. Choose a downloaded file instead.');
    let bytes;
    try { bytes = b64decode(entry.b64); } catch (e) { throw Err('The bundled firmware "' + entry.name + '" is damaged (bad base64). Run cps/tools/build_offline.py to rebuild it.'); }
    if (bytes.length !== entry.len || crc16(bytes) !== entry.crc16) {
      throw Err('The bundled firmware "' + entry.name + '" is damaged (length or CRC16 does not match the catalog). Run cps/tools/build_offline.py to rebuild it.');
    }
    const gotSha = await sha256(bytes);
    if (gotSha && entry.sha256 && gotSha !== String(entry.sha256).toLowerCase()) {
      throw Err('The bundled firmware "' + entry.name + '" is damaged (SHA-256 does not match the catalog). Run cps/tools/build_offline.py to rebuild it.');
    }
    const info = await parseFirmwareBytes(bytes, entry.name);
    info.sha256 = gotSha || String(entry.sha256 || '').toLowerCase();
    info.label = entry.label;
    info.fromGit = true;
    return info;
  }

  /* ---- loader frames ---------------------------------------------------------------- */
  function packFrame(cmd, arg, data) {
    data = data || new Uint8Array(0);
    const body = new Uint8Array(4 + data.length);
    body[0] = cmd; body[1] = arg; body[2] = (data.length >> 8) & 255; body[3] = data.length & 255;
    body.set(data, 4);
    const c = crc16(body), out = new Uint8Array(8 + data.length);
    out[0] = 0xAA; out.set(body, 1); out[5 + data.length] = c >> 8; out[6 + data.length] = c & 255; out[7 + data.length] = 0xEF;
    return out;
  }

  function scramble(block, k, n) {
    const count = n < 2 ? 5 : n;
    if (k < 2 || k >= count - 2 || k % 3 === 0) return block;
    const key = KEYS[k % 3];
    for (let i = 0; i < block.length; i++) {
      const b = block[i], q = key[i & 3];
      if (b !== 0 && b !== 0xFF && b !== q && b !== (q ^ 0xFF)) block[i] = b ^ q;
    }
    return block;
  }

  class FlashLink {
    constructor(port) { this.port = port; this.buf = []; this.waiters = []; this.err = null; this.closed = false; }
    async open(baud) {
      await this.port.open({ baudRate: baud, dataBits: 8, stopBits: 1, parity: 'none', flowControl: 'none', bufferSize: 65536 });
      try { await this.port.setSignals({ dataTerminalReady: true, requestToSend: true }); } catch (e) {}
      this.reader = this.port.readable.getReader();
      this.writer = this.port.writable.getWriter();
      this.pump = this._pump();
    }
    async _pump() {
      for (;;) {
        try {
          for (;;) {
            const { value, done } = await this.reader.read();
            if (done) { this._wake(); return; }
            if (value && value.length) { for (const b of value) this.buf.push(b); this._wake(); }
          }
        } catch (e) {
          if (this.closed) break;
          this.err = e; break;
        }
      }
      this._wake();
    }
    _wake() { const w = this.waiters; this.waiters = []; for (const f of w) f(); }
    _wait(ms) {
      return new Promise(res => {
        let done = false;
        const fin = () => { if (!done) { done = true; clearTimeout(t); res(); } };
        const t = setTimeout(fin, ms); this.waiters.push(fin);
      });
    }
    async read(n, timeoutMs) {
      const deadline = performance.now() + timeoutMs;
      while (this.buf.length < n) {
        if (this.err) throw this.err;
        const left = deadline - performance.now();
        if (left <= 0) break;
        await this._wait(left);
      }
      if (this.err) throw this.err;
      return Uint8Array.from(this.buf.splice(0, Math.min(n, this.buf.length)));
    }
    takeAll() { return Uint8Array.from(this.buf.splice(0)); }
    async drain(ms) { await sleep(ms); return this.takeAll(); }
    async write(bytes) { if (this.err) throw this.err; await this.writer.write(bytes); }
    async close() {
      this.closed = true;
      try { await this.reader.cancel(); } catch (e) {}
      try { await this.pump; } catch (e) {}
      try { this.reader.releaseLock(); } catch (e) {}
      try { this.writer.releaseLock(); } catch (e) {}
      try { await this.port.close(); } catch (e) {}
    }
  }

  async function readLoaderFrame(link, timeoutMs) {
    const deadline = performance.now() + timeoutMs;
    const seen = [];
    for (;;) {
      const left = deadline - performance.now();
      if (left <= 0) return { kind: seen.length ? 'garbage' : 'timeout', raw: Uint8Array.from(seen) };
      const b = await link.read(1, left);
      if (!b.length) continue;
      seen.push(b[0]);
      if (b[0] === 0xAA) break;
    }
    const rest = await link.read(7, Math.max(100, deadline - performance.now()));
    seen.push(...rest);
    const raw = Uint8Array.from(seen);
    if (rest.length < 7) return { kind: 'garbage', raw };
    const f = raw.subarray(raw.length - 8);
    const crcOk = crc16(f.subarray(1, 5)) === ((f[5] << 8) | f[6]);
    if (f[3] !== 0 || f[4] !== 0 || !crcOk || f[7] !== 0xEF) return { kind: 'garbage', raw };
    return { kind: 'frame', cmd: f[1], status: f[2], raw };
  }

  async function loaderCommand(link, step, cmd, arg, data, timeoutMs, tries, log) {
    const frame = packFrame(cmd, arg, data);
    let status = null;
    for (let i = 1; i <= tries; i++) {
      link.takeAll();
      await link.write(frame);
      const r = await readLoaderFrame(link, timeoutMs);
      const answered = r.kind === 'frame' && r.cmd === cmd;
      status = answered ? r.status : null;
      if (log) log(step + ' attempt ' + i + ' -> ' + (answered ? 'status 0x' + status.toString(16) : r.kind));
      if (answered && r.status !== 0xE1) return status;
      if (i < tries) await link.drain(250);
    }
    return status;
  }

  async function catchLoader(link, quietMs, maxMs, log) {
    const frame = packFrame(0x42, 0);
    const t0 = performance.now();
    let tail = [];
    if (quietMs) await sleep(quietMs);
    while (performance.now() - t0 < maxMs) {
      await link.write(frame);
      const got = await link.read(4096, TIMING.enterEvery);
      if (!got.length) continue;
      tail.push(...got);
      for (let i = 0; i + 8 <= tail.length; i++) {
        if (tail[i] !== 0xAA || tail[i + 1] !== 0x42 || tail[i + 3] || tail[i + 4] || tail[i + 7] !== 0xEF) continue;
        if (crc16(tail.slice(i + 1, i + 5)) !== ((tail[i + 5] << 8) | tail[i + 6])) continue;
        const status = tail[i + 2];
        if (log) log('loader answered enter-update-mode with 0x' + status.toString(16));
        await link.drain(120);
        return status;
      }
      tail = tail.slice(-7);
    }
    return null;
  }

  async function storeImage(link, img, progress, log) {
    const n = Math.ceil(img.length / PKG);
    let st = await loaderCommand(link, 'greeting', 0x01, 0, Uint8Array.from('BOOTLOADER', c => c.charCodeAt(0)), TIMING.loaderReply, 3, log);
    if (st !== 0x06) throw Err(st === null ? 'Lost the radio while starting the loader. Check the cable and try again.' : 'The radio loader refused the greeting (status 0x' + st.toString(16) + ').');
    st = await loaderCommand(link, 'block count', 0x04, 0, Uint8Array.from([n]), TIMING.loaderReply, 3, log);
    if (st !== 0x06) throw Err(st === null ? 'Lost the radio while sending the block count. Check the cable and try again.' : 'The radio loader refused the block count (status 0x' + st.toString(16) + ').');
    for (let k = 0; k < n; k++) {
      const block = new Uint8Array(PKG).fill(0xFF);
      block.set(img.subarray(k * PKG, Math.min(img.length, (k + 1) * PKG)));
      scramble(block, k, n);
      let stored = false, unanswered = false, last = null;
      for (let i = 1; i <= 4 && !stored; i++) {
        st = await loaderCommand(link, 'block ' + (k + 1) + '/' + n, 0x03, k, block, TIMING.loaderWrite, 1, null);
        last = st;
        if (st === 0x06 || (st === 0xE2 && unanswered)) stored = true;
        else if (st === null) unanswered = true;
        else if (st !== 0xE3 && st !== 0xE1) throw Err('The radio loader refused block ' + (k + 1) + ' (status 0x' + st.toString(16) + ').');
        if (!stored) await link.drain(250);
      }
      if (!stored) throw Err(unanswered ? 'Lost the radio at block ' + (k + 1) + ' of ' + n + '. Keep the cable in and try again.' : 'The radio could not store block ' + (k + 1) + ' of ' + n + ' (status ' + (last === null ? 'none' : '0x' + last.toString(16)) + '). Try again.');
      if (progress) progress((k + 1) / n, k + 1, n);
    }
  }

  /* Flash a validated image over the Web Serial cable. Returns { blocks, ready, chip }.
     opts: { progress(fraction, done, total), status(text), log(text) } */
  async function flashCable(img, opts) {
    opts = opts || {};
    const status = opts.status || (() => {});
    const log = opts.log || (() => {});
    const progress = opts.progress || (() => {});
    if (!('serial' in navigator)) throw Err('Flashing over the cable needs Chrome or Edge on a computer. For Bluetooth updates, open the UV-32 Link page.');
    let port;
    try { port = await navigator.serial.requestPort(); }
    catch (e) { throw Err('No cable was picked. If the list was empty, check that the cable is plugged in and its driver is installed.'); }
    let link = null;
    try {
      link = new FlashLink(port);
      try { await link.open(BAUD); }
      catch (e) { throw Err('Could not open the cable port. Close CHIRP, the flasher or any other tab using the cable, then try again.'); }
      log('Port open at ' + BAUD + ' baud.');
      status('Looking for the radio…');
      let found = await catchLoader(link, 0, TIMING.look, log);
      if (found === null) {
        status('Turn the radio off, wait two seconds, then turn it on normally (no buttons). Waiting for it…');
        found = await catchLoader(link, 0, TIMING.find, log);
      }
      if (found === null) throw Err('No answer from the radio. Check the cable, turn the radio on normally and try again.');
      status('Radio found. Writing firmware…');
      await storeImage(link, img, (f, done, total) => {
        progress(f, done, total);
        status('Writing block ' + done + ' of ' + total + '…');
      }, log);
      // finish: the loader restarts the radio; its reply is often cut off by the restart
      await link.write(packFrame(0x45, 0));
      log('Firmware stored (' + Math.ceil(img.length / PKG) + ' blocks). Waiting for the radio to restart…');
      progress(1, Math.ceil(img.length / PKG), Math.ceil(img.length / PKG));
      status('Firmware stored. Waiting for the radio to restart…');
      let text = '', chip = '', ready = false, finishStatus = null, fbuf = [];
      const until = performance.now() + TIMING.ready;
      while (!ready && performance.now() < until) {
        const got = await link.read(4096, TIMING.readyStep);
        if (!got.length) continue;
        fbuf.push(...got);
        for (let i = 0; i + 8 <= fbuf.length; i++) {
          if (fbuf[i] !== 0xAA || fbuf[i + 1] !== 0x45 || fbuf[i + 3] || fbuf[i + 4] || fbuf[i + 7] !== 0xEF) continue;
          if (crc16(fbuf.slice(i + 1, i + 5)) !== ((fbuf[i + 5] << 8) | fbuf[i + 6])) continue;
          finishStatus = fbuf[i + 2];
        }
        if (fbuf.length > 4096) fbuf = fbuf.slice(-7);
        for (const b of got) text += (b >= 0x20 && b < 0x7F) || b === 10 ? String.fromCharCode(b) : '';
        const lines = text.split('\n'); text = lines.pop() || '';
        for (const line of lines) {
          const at = line.lastIndexOf('#');
          if (at < 0) continue;
          const said = line.slice(at + 1).trim();
          if (/^chip /.test(said)) { chip = said; ready = true; }
        }
        if (finishStatus !== null && finishStatus !== 0x06) break;
      }
      if (finishStatus !== null && finishStatus !== 0x06) {
        throw Err('The radio loader refused to finish (status 0x' + finishStatus.toString(16) + '). Keep the radio on and try again.');
      }
      log(ready ? 'Radio restarted: ' + chip : 'Radio did not report back in time; it may still be restarting.');
      return { blocks: Math.ceil(img.length / PKG), ready, chip };
    } catch (e) {
      if (e && e.name === 'NetworkError' || /device has been lost|NetworkError/i.test(String(e && e.message))) {
        throw Err('The cable connection was lost. Push the plug in at both ends, reset the radio and try again.');
      }
      throw e;
    } finally {
      if (link) { try { await link.close(); } catch (e) {} }
    }
  }

  root.WXFlash = {
    BAUD, PKG, MIN_BLOCKS, MAX_BLOCKS, TIMING,
    crc16, crc32, verIn, sha256, validateImage, parseFirmwareBytes, loadFile, loadBytes,
    catalog, loadCatalog, packFrame, scramble, flashCable,
    _test: { FlashLink, readLoaderFrame, loaderCommand, catchLoader, storeImage },
  };
})(typeof window !== 'undefined' ? window : globalThis);
