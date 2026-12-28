/* WaveX radio emulator: runs the real WaveX firmware for the Baofeng UV-32 in the browser.
   An ARMv6-M (Cortex-M0) core plus a model of the radio's pins: the 240x320 screen on an 8-bit bus,
   the keypad matrix, the side keys and talk button, the radio chip's 3-wire bus (with simulated
   signals), the FM chip's 2-wire bus, the memory chip on SPI, the battery input and the flash
   pages the firmware keeps its settings in. Ported from the Python test bench WaveX is tested on. */
(function (root) {
'use strict';
const W = 240, H = 320;
const FLASH_SIZE = 0x20000, RAM_SIZE = 0x4000, XF_SIZE = 1 << 21;
const SET_PAGE = 0x0801FC00, WP_PAGE = 0x0801F800, OF_PAGE = 0x0801F400;
// keypad matrix (row, column) as the firmware scans it
const KEYMAP = { '1': [3, 0], '2': [2, 0], '3': [1, 0], '4': [3, 1], '5': [2, 1], '6': [1, 1], '7': [3, 2], '8': [2, 2], '9': [1, 2],
  '*': [3, 3], '0': [2, 3], '#': [1, 3], ok: [0, 1], back: [0, 0], up: [4, 0], down: [4, 1], p2: [4, 2], p1: [4, 3] };

function Emu(firmware, opts) {
  opts = opts || {};
  this.flash = new Uint8Array(FLASH_SIZE).fill(0xFF);
  this.flash.set(firmware, 0x1000);
  if (opts.settings) this.flash.set(opts.settings, SET_PAGE - 0x08000000);
  this.fw = firmware;
  this.xf = new Uint8Array(XF_SIZE).fill(0xFF);
  this.fb = new Uint16Array(W * H);
  this.frameDirty = true;
  this.signals = opts.signals || [];
  this.gps = opts.gps || null;          // {lat, lon, alt, knots, course}: a simulated GPS fix     // [{f: 14652000 (10 Hz units), level: 0..300}]
  this.onSettingsSaved = opts.onSettingsSaved || null;
  this.powerOn();
}
const P = Emu.prototype;

P.powerOn = function () {
  this.ram = new Uint8Array(RAM_SIZE);
  this.r = new Uint32Array(16);
  this.n = this.z = this.c = this.v = 0;
  this.primask = 1; this.handler = 0;
  this.now = 0; this.steps = 0;
  // GPIO registers as the factory loader leaves them
  this.g = {
    a: { moder: 0x68690140, otyper: 0, ospeedr: 0xccff03c0, pupdr: 0x24000000, odr: 0x0100, afr: [0, 0] },
    b: { moder: 0x55551001, otyper: 0, ospeedr: 0xffff3003, pupdr: 0x00000554, odr: 0xff01, afr: [0, 0] },
    c: { moder: 0x55505555, otyper: 0, ospeedr: 0xfff0ffff, pupdr: 0x00050000, odr: 0x8420, afr: [0, 0] },
    d: { moder: 0, otyper: 0, ospeedr: 0, pupdr: 0x10, odr: 0, afr: [0, 0] },
    f: { moder: 0x1500, otyper: 0, ospeedr: 0x3f00, pupdr: 0x4000, odr: 0x20, afr: [0, 0] } };
  this.ports = { 0x48000000: this.g.a, 0x48000400: this.g.b, 0x48000800: this.g.c, 0x48000c00: this.g.d, 0x48001400: this.g.f };
  this.portName = new Map([[this.g.a, 'a'], [this.g.b, 'b'], [this.g.c, 'c'], [this.g.d, 'd'], [this.g.f, 'f']]);
  this.ahbenr = 0x5e0014; this.csr = 7; this.rvr = 95999; this.lastWrap = 0;
  this.rcc = {}; this.adc = {}; this.audI = 0; this.adcLevel = 174;
  this.down = new Set(); this.side = [0, 0]; this.ptt = 1;
  // screen
  this.lcdCmd = -1; this.lcdArgs = []; this.win = [0, W - 1, 0, H - 1]; this.cx = 0; this.cy = 0; this.half = -1;
  this.backlight = 0;
  // radio chip
  this.rfreg = new Uint16Array(128); this.rfreg[0x67] = 0x55; this.rfreg[0x40] = 0x3000;
  this.rfreg[0x00] = 0x4829; this.rfreg[0x01] = 0x238B;
  this.rfbits = 0; this.rfnb = 0; this.rfReading = false; this.rfN = 0; this.rfVal = 0; this.rfReg = 0; this.sqState = 0;
  // FM chip
  this.fmCur = null; this.fmN = 0; this.fmByte = 0; this.fmRegs = {};
  // memory chip
  this.spiRx = 0; this.spiCmd = []; this.spiCsCount = 0; this.spiCsSeen = -1; this.spiWel = false;
  // flash controller, timers, uarts
  this.fl = { acr: 0x32, cr: 0x80, ar: 0, keys: [], done: 0 };
  this.t2 = {}; this.t2At = 0; this.tim1 = {}; this.u1cr1 = 0x2D; this.u2 = { cr1: 0, brr: 0, rdr: -1, ore: 0, feed: [], at: 0, next: 0 }; this.nvic = 0xFFFFFFFF;
  this.resetRequested = false; this.speaker = 0; this.txing = 0; this.lamp = 0;
  const sp = this.rd32(0x08001000), entry = this.rd32(0x08001004);
  this.r[13] = sp; this.r[15] = entry & ~1;
};

// ---------------------------------------------------------------- memory
P.rd32 = function (a) { a >>>= 0;
  if (a >= 0x08000000 && a < 0x08000000 + FLASH_SIZE - 3) { const o = a - 0x08000000, f = this.flash; return (f[o] | f[o + 1] << 8 | f[o + 2] << 16 | f[o + 3] << 24) >>> 0; }
  if (a >= 0x20000000 && a < 0x20000000 + RAM_SIZE - 3) { const o = a - 0x20000000, m = this.ram; return (m[o] | m[o + 1] << 8 | m[o + 2] << 16 | m[o + 3] << 24) >>> 0; }
  return this.io(a, 4) >>> 0; };
P.rd16 = function (a) { a >>>= 0;
  if (a >= 0x08000000 && a < 0x08000000 + FLASH_SIZE - 1) { const o = a - 0x08000000; return this.flash[o] | this.flash[o + 1] << 8; }
  if (a >= 0x20000000 && a < 0x20000000 + RAM_SIZE - 1) { const o = a - 0x20000000; return this.ram[o] | this.ram[o + 1] << 8; }
  return this.io(a, 2) & 0xFFFF; };
P.rd8 = function (a) { a >>>= 0;
  if (a >= 0x08000000 && a < 0x08000000 + FLASH_SIZE) return this.flash[a - 0x08000000];
  if (a >= 0x20000000 && a < 0x20000000 + RAM_SIZE) return this.ram[a - 0x20000000];
  return this.io(a, 1) & 0xFF; };
P.wr32 = function (a, v) { a >>>= 0;
  if (a >= 0x20000000 && a < 0x20000000 + RAM_SIZE - 3) { const o = a - 0x20000000, m = this.ram; m[o] = v; m[o + 1] = v >>> 8; m[o + 2] = v >>> 16; m[o + 3] = v >>> 24; return; }
  this.iow(a, 4, v >>> 0); };
P.wr16 = function (a, v) { a >>>= 0;
  if (a >= 0x20000000 && a < 0x20000000 + RAM_SIZE - 1) { const o = a - 0x20000000; this.ram[o] = v; this.ram[o + 1] = v >>> 8; return; }
  this.iow(a, 2, v & 0xFFFF); };
P.wr8 = function (a, v) { a >>>= 0;
  if (a >= 0x20000000 && a < 0x20000000 + RAM_SIZE) { this.ram[a - 0x20000000] = v; return; }
  this.iow(a, 1, v & 0xFF); };

P.idr = function (g) {
  const o = g.odr;
  if (g === this.g.b) {
    let v = (o & 0xFF41) | (1 << 1) | 0x3C;              // PB1 high, PB7 low (no headset)
    for (const k of this.down) { const rc = KEYMAP[k]; if (!rc) continue; const r = rc[0], c = rc[1];
      if (r === 0 || !((o >> (11 + r)) & 1)) v &= ~(4 << c); }
    return v; }
  if (g === this.g.a) return (o & 0x2010) | (this.ptt << 10) | (1 << 12) | 0x0100;
  if (g === this.g.c) { let v = (o & 0xBCFF) | (1 << 8) | (1 << 9);
    if (((g.moder >>> 28) & 3) === 1) v |= o & 0x4000;
    else if (this.rfReading && this.rfN >= 1 && this.rfN <= 16) v |= ((this.rfVal >> (16 - this.rfN)) & 1) << 14;
    return v; }
  if (g === this.g.f) { const out = ((g.moder >> 8) & 3) === 1; let sda = out ? (o & 0x10) : 0;
    if (!out && this.fmReadBit !== undefined) sda = this.fmReadBit ? 0x10 : 0;
    return (o & 0x0060) | sda | ((this.side[0] ? 0 : 1) << 7); }
  if (g === this.g.d) { this.scans = (this.scans || 0) + 1; return (this.side[1] ? 0 : 1) << 2; }
  return 0;
};

P.io = function (a, n) {
  if (a === 0x40013008) return 3;
  if (a >= 0x40012C00 && a < 0x40012C50) return a === 0x40012C10 ? 1 : (this.tim1[a & 0xFF] || 0);
  if (a === 0x4001300C && n === 1) return this.spiRx;
  if (a >= 0x40013000 && a < 0x40013010) return 0;
  const base = a & ~0x3FF, off = a & 0x3FF, g = this.ports[base];
  if (g) {
    if (off === 0) return g.moder; if (off === 4) return g.otyper; if (off === 8) return g.ospeedr; if (off === 0xC) return g.pupdr;
    if (off === 0x14) return g.odr; if (off === 0x10) return this.idr(g); if (off === 0x20) return g.afr[0]; if (off === 0x24) return g.afr[1];
    return 0; }
  switch (a) {
    case 0x40021014: return this.ahbenr;
    case 0x4001380C: return this.u1brr || 833;
    case 0x40004400: return this.u2.cr1;
    case 0x4000441C: return 0xC0 | (this.u2.rdr >= 0 ? 0x20 : 0) | (this.u2.ore ? 0x08 : 0);
    case 0x40004424: { const v = this.u2.rdr >= 0 ? this.u2.rdr : 0; this.u2.rdr = -1; return v; }
    case 0xE000E100: case 0xE000E180: return this.nvic;
    case 0x40022000: return this.fl.acr;
    case 0x4002200C: return this.fl.done ? 0x20 : 0;
    case 0x40022010: return this.fl.cr;
    case 0x40012400: return 0x05;
    case 0x40012408: return (this.adc[a] || 0) & ~0x80000004;
    case 0x40012440: if (this.adc[0x40012428] === 1) return 4 << 4;   /* PA0: the microphone level (9.0 VOX reads it): quiet */ return this.adcLevel << 4;
    case 0x40000024: return Math.floor((this.now - this.t2At) / ((this.t2[0x28] || 0) + 1)) & 0xFFFF;
    case 0x40000424: return Math.floor((this.now - (this.t3At || 0)) / (((this.t3 || {})[0x28] || 0) + 1)) & 0xFFFF;
    case 0xE000E010: { this.now += 4000; const wraps = Math.floor(this.now / (this.rvr + 1)); const flag = wraps !== this.lastWrap; this.lastWrap = wraps; return this.csr | (flag ? 0x10000 : 0); }
    case 0x4001381C: return 0xC0;
    case 0x40013800: return this.u1cr1;
    case 0x40013824: return 0;
  }
  if (a >= 0x40012400 && a < 0x40012500) return this.adc[a] || 0;
  if (a >= 0x40021000 && a < 0x40021400) return this.rcc[a] || 0;
  return 0;
};

P.iow = function (a, n, v) {
  const base = a & ~0x3FF, off = a & 0x3FF, g = this.ports[base];
  if (g) {
    if (off === 0) { g.moder = v; return; } if (off === 4) { g.otyper = v; return; } if (off === 8) { g.ospeedr = v; return; } if (off === 0xC) { g.pupdr = v; return; }
    if (off === 0x18) { this.setOdr(g, ((g.odr | (v & 0xFFFF)) & ~(v >>> 16)) & 0xFFFF); return; }
    if (off === 0x28) { this.setOdr(g, g.odr & ~(v & 0xFFFF)); return; }
    if (off === 0x14) { this.setOdr(g, v & 0xFFFF); return; }
    if (off === 0x20) { g.afr[0] = v; return; } if (off === 0x24) { g.afr[1] = v; return; }
    return; }
  if (a === 0x40021014) { this.ahbenr = v; return; }
  if (a >= 0x40021000 && a < 0x40021400) { this.rcc[a] = v; return; }
  if (a === 0x40004400) { this.u2.cr1 = v; return; }
  if (a === 0x40004420) { this.u2.ore = 0; return; }
  if (a === 0x4001380C) { this.u1brr = v; return; }
  if (a === 0x40013800) { this.u1cr1 = v; return; }
  if (a === 0xE000E100) { this.nvic |= v; return; }
  if (a === 0xE000E180) { this.nvic &= ~v; return; }
  if (a === 0x40022000) { this.fl.acr = v; return; }
  if (a === 0x40022004) { this.fl.keys.push(v); const k = this.fl.keys; if (k.length >= 2 && k[k.length - 2] === 0x45670123 && k[k.length - 1] === 0xCDEF89AB) this.fl.cr &= ~0x80; return; }
  if (a === 0x4002200C) { this.fl.done = 0; return; }
  if (a === 0x40022014) { this.fl.ar = v; return; }
  if (a === 0x40022010) {
    if (v & 0x40) { const ar = this.fl.ar >>> 0;
      if (ar === SET_PAGE || ar === WP_PAGE || ar === OF_PAGE) this.flash.fill(0xFF, ar - 0x08000000, ar - 0x08000000 + 1024);
      this.fl.done = 1; v &= ~0x40; }
    this.fl.cr = v; return; }
  if (n === 2 && ((a >= WP_PAGE && a < SET_PAGE + 1024) || (a >= OF_PAGE && a < OF_PAGE + 1024))) {
    const o = a - 0x08000000; this.flash[o] &= v; this.flash[o + 1] &= v >>> 8; this.fl.done = 1;
    if (a >= SET_PAGE && this.onSettingsSaved) { clearTimeout(this._saveT); this._saveT = setTimeout(() => this.onSettingsSaved(this.flash.slice(SET_PAGE - 0x08000000, SET_PAGE - 0x08000000 + 1024)), 500); }
    return; }
  if (a >= 0x40000000 && a < 0x40000400) { this.t2[a & 0x3FF] = v; if (a === 0x40000014) this.t2At = this.now; return; }
  if (a >= 0x40000400 && a < 0x40000800) { this.t3 = this.t3 || {}; this.t3[a & 0x3FF] = v; if (a === 0x40000414) this.t3At = this.now; return; }
  if (a >= 0x40012400 && a < 0x40012500) { this.adc[a] = v; return; }
  if (a === 0xE000E010) { this.csr = v & 7; this.lastWrap = Math.floor(this.now / (this.rvr + 1)); return; }
  if (a === 0xE000E014) { this.rvr = v; this.lastWrap = Math.floor(this.now / (this.rvr + 1)); return; }
  if (a >= 0x40012C00 && a < 0x40012C50) { this.tim1[a & 0xFF] = v; return; }
  if (a === 0x4001300C && n === 1) { this.spiByte(v); return; }
  if (a === 0xE000ED0C && v === 0x05FA0004) { this.resetRequested = true; return; }
};

// ---------------------------------------------------------------- pins
P.rssiAt = function (f) {
  let best = 0x50 + ((this.steps >> 12) & 7);           // a little noise
  for (const s of this.signals) if (Math.abs(s.f - f) <= 600) best = Math.max(best, s.level);
  return best;
};
P.setOdr = function (g, nw) {
  const old = g.odr, diff = old ^ nw;
  if (!diff) return;
  g.odr = nw;
  if (g === this.g.c) {
    this.speaker = (nw >> 4) & 1; this.lamp = (nw >> 7) & 1; this.txing = (nw & 0x6) ? 1 : 0;
    if ((diff >> 15) & 1) {
      if (!((nw >> 15) & 1)) { this.rfbits = 0; this.rfnb = 0; this.rfReading = false; }
      else {
        if (!this.rfReading && this.rfnb === 24) { const reg = (this.rfbits >>> 16) & 0xFF, val = this.rfbits & 0xFFFF; this.rfreg[reg & 0x7F] = val; }
        this.rfReading = false; }
    }
    if ((diff >> 13) & 1 && !((nw >> 15) & 1) && ((nw >> 13) & 1)) {
      if (this.rfReading) this.rfN++;
      else {
        this.rfbits = ((this.rfbits << 1) | ((nw >> 14) & 1)) >>> 0; this.rfnb++;
        if (this.rfnb === 8 && (this.rfbits & 0x80)) {
          this.rfReading = true; this.rfReg = this.rfbits & 0x7F; this.rfVal = this.rfreg[this.rfReg]; this.rfN = 0;
          const fr = (this.rfreg[0x39] << 16) | this.rfreg[0x38];
          if (this.rfReg === 0x67) this.rfVal = this.rssiAt(fr) & 0x1FF;
          if (this.rfReg === 0x0C) { const rs = this.rssiAt(fr) & 0x1FF, th = this.rfreg[0x78];
            if (rs >= (th >> 8)) this.sqState = 1; else if (rs < (th & 0xFF)) this.sqState = 0;
            this.rfVal = (this.rfVal & ~2) | (this.sqState << 1); }
          if (this.rfReg === 0x65) this.rfVal = this.rssiAt(fr) > 0x80 ? 0x0010 : 0x0050;   // noise reading
        }
      }
    }
    if ((diff >> 12) & 1 && ((nw >> 12) & 1) && !((nw >> 10) & 1)) this.lcdByte((this.g.b.odr >> 8) & 0xFF, (nw >> 11) & 1);
  } else if (g === this.g.a) {
    if ((diff >> 8) & 1 && !((nw >> 8) & 1)) this.spiCsCount++;
    this.backlight = (nw >> 4) & 1;
  } else if (g === this.g.f && (diff & 0x30)) {
    const out = ((g.moder >> 8) & 3) === 1, scl = (nw >> 5) & 1, sda = (nw >> 4) & 1;
    if ((diff >> 4) & 1 && scl && ((old >> 5) & 1) && out) {
      if (!sda) { this.fmCur = []; this.fmN = 0; this.fmByte = 0; }
      else this.fmCur = null;
    }
    if ((diff >> 5) & 1 && scl && this.fmCur) {
      this.fmN++;
      if (this.fmN <= 8) this.fmByte = (this.fmByte << 1) | sda;
      else { this.fmCur.push(this.fmByte); this.fmN = 0; this.fmByte = 0; }
    }
    this.fmReadBit = 0;
  }
};
P.lcdByte = function (b, isData) {
  if (!isData) { this.lcdCmd = b; this.lcdArgs = []; this.half = -1; if (b === 0x2C) { this.cx = this.win[0]; this.cy = this.win[2]; } return; }
  if (this.lcdCmd === 0x2C) {
    if (this.half < 0) { this.half = b; return; }
    const px = (this.half << 8) | b; this.half = -1;
    if (this.cx < W && this.cy < H) this.fb[this.cy * W + this.cx] = px;
    this.frameDirty = true;
    if (++this.cx > this.win[1]) { this.cx = this.win[0]; if (++this.cy > this.win[3]) this.cy = this.win[2]; }
    return; }
  this.lcdArgs.push(b);
  if ((this.lcdCmd === 0x2A || this.lcdCmd === 0x2B) && this.lcdArgs.length === 4) {
    const c = this.lcdArgs, lo = (c[0] << 8) | c[1], hi = (c[2] << 8) | c[3];
    if (this.lcdCmd === 0x2A) { this.win[0] = lo; this.win[1] = hi; } else { this.win[2] = lo; this.win[3] = hi; } }
};
P.spiByte = function (v) {
  if ((this.g.a.odr >> 8) & 1) { this.spiRx = 0xFF; return; }
  if (this.spiCsSeen !== this.spiCsCount) { this.spiCmd = []; this.spiCsSeen = this.spiCsCount; }
  const c = this.spiCmd; c.push(v);
  if (c.length === 1 && v === 0x06) this.spiWel = true;
  if (c[0] === 0x05) { this.spiRx = 0; return; }
  if (c[0] === 0x20 && c.length === 4 && this.spiWel) { const a = ((c[1] << 16) | (c[2] << 8) | c[3]) & ~0xFFF; this.xf.fill(0xFF, a, a + 4096); this.spiWel = false; }
  if (c[0] === 0x02 && c.length > 4 && this.spiWel) { const a = (c[1] << 16) | (c[2] << 8) | ((c[3] + c.length - 5) & 0xFF); this.xf[a % XF_SIZE] &= v; }
  if (c[0] === 0x9F) this.spiRx = c.length > 1 ? [0, 0xC8, 0x40, 0x17][Math.min(c.length - 1, 3)] : 0;
  else if (c[0] === 0x03 && c.length > 4) { const a = ((c[1] << 16) | (c[2] << 8) | c[3]) + c.length - 5; this.spiRx = this.xf[a % XF_SIZE]; }
  else this.spiRx = 0;
};

// ---------------------------------------------------------------- core
function sx(v, bits) { const s = 32 - bits; return (v << s) >> s; }
P.nz = function (res) { res >>>= 0; this.n = res >>> 31; this.z = res === 0 ? 1 : 0; return res; };
P.addc = function (a, b, carry) { a >>>= 0; b >>>= 0; const full = a + b + carry, res = full >>> 0;
  this.c = full > 0xFFFFFFFF ? 1 : 0; this.v = (((a ^ res) & (b ^ res)) >>> 31) & 1; return this.nz(res); };
P.cond = function (cc) { const n = this.n, z = this.z, c = this.c, v = this.v;
  switch (cc) { case 0: return z; case 1: return !z; case 2: return c; case 3: return !c; case 4: return n; case 5: return !n; case 6: return v; case 7: return !v;
    case 8: return c && !z; case 9: return !c || z; case 10: return n === v; case 11: return n !== v; case 12: return !z && n === v; default: return z || n !== v; } };
P.xpsr = function () { return ((this.n << 31) | (this.z << 30) | (this.c << 29) | (this.v << 28) | (1 << 24) | this.handler) >>> 0; };
P.excReturn = function () {
  const r = this.r, sp = r[13];
  r[0] = this.rd32(sp); r[1] = this.rd32(sp + 4); r[2] = this.rd32(sp + 8); r[3] = this.rd32(sp + 12); r[12] = this.rd32(sp + 16); r[14] = this.rd32(sp + 20);
  const pc = this.rd32(sp + 24), psr = this.rd32(sp + 28);
  this.n = psr >>> 31; this.z = (psr >>> 30) & 1; this.c = (psr >>> 29) & 1; this.v = (psr >>> 28) & 1; this.handler = psr & 0x3F;
  r[13] = sp + 32; r[15] = pc & ~1; };
P.bwrite = function (v) { v >>>= 0; if (this.handler && (v & 0xFFFFFFF0) >>> 0 === 0xFFFFFFF0) this.excReturn(); else this.r[15] = v & ~1; };

P.step = function () {
  const r = this.r, pc = r[15], op = this.rd16(pc);
  let nxt = pc + 2; const pcv = (pc + 4) >>> 0, top5 = op >>> 11;
  if (top5 < 3) {
    const imm = (op >> 6) & 31, rm = (op >> 3) & 7, rd = op & 7; let val = r[rm];
    if (top5 === 0) { if (imm) { this.c = (val >>> (32 - imm)) & 1; val = val << imm; } }
    else if (top5 === 1) { const s = imm || 32; this.c = (val >>> (s - 1)) & 1; val = s === 32 ? 0 : val >>> s; }
    else { const s = imm || 32; const sv = val | 0; this.c = (sv >> (s - 1)) & 1; val = s === 32 ? (sv >> 31) : sv >> s; }
    r[rd] = this.nz(val);
  } else if (top5 === 3) {
    const opc = (op >> 9) & 3, rn = (op >> 3) & 7, rd = op & 7, operand = opc < 2 ? r[(op >> 6) & 7] : (op >> 6) & 7;
    r[rd] = (opc & 1) ? this.addc(r[rn], ~operand, 1) : this.addc(r[rn], operand, 0);
  } else if (top5 < 8) {
    const rd = (op >> 8) & 7, imm = op & 0xFF;
    if (top5 === 4) r[rd] = this.nz(imm); else if (top5 === 5) this.addc(r[rd], ~imm, 1); else if (top5 === 6) r[rd] = this.addc(r[rd], imm, 0); else r[rd] = this.addc(r[rd], ~imm, 1);
  } else if ((op >> 10) === 0x10) {
    const opc = (op >> 6) & 15, rm = (op >> 3) & 7, rd = op & 7, a = r[rd], b = r[rm];
    switch (opc) {
      case 0: r[rd] = this.nz(a & b); break;
      case 1: r[rd] = this.nz(a ^ b); break;
      case 2: { const sh = b & 0xFF; let val = a; if (sh) { this.c = sh <= 32 ? (a >>> (32 - sh)) & 1 : 0; val = sh < 32 ? a << sh : 0; } r[rd] = this.nz(val); break; }
      case 3: { const sh = b & 0xFF; let val = a; if (sh) { this.c = sh <= 32 ? (a >>> (sh - 1)) & 1 : 0; val = sh < 32 ? a >>> sh : 0; } r[rd] = this.nz(val); break; }
      case 4: { const sh = b & 0xFF; let val = a; if (sh) { const sa = a | 0; this.c = (sa >> (Math.min(sh, 32) - 1)) & 1; val = sa >> Math.min(sh, 31); } r[rd] = this.nz(val); break; }
      case 7: { const sh = b & 0xFF; let val = a; if (sh) { const rot = sh & 31; if (rot) val = (a >>> rot) | (a << (32 - rot)); this.c = (val >>> 31) & 1; } r[rd] = this.nz(val); break; }
      case 5: r[rd] = this.addc(a, b, this.c); break;
      case 6: r[rd] = this.addc(a, ~b, this.c); break;
      case 8: this.nz(a & b); break;
      case 9: r[rd] = this.addc(~b, 0, 1); break;
      case 10: this.addc(a, ~b, 1); break;
      case 11: this.addc(a, b, 0); break;
      case 12: r[rd] = this.nz(a | b); break;
      case 13: r[rd] = this.nz(Math.imul(a, b)); break;
      case 14: r[rd] = this.nz(a & ~b); break;
      default: r[rd] = this.nz(~b);
    }
  } else if ((op >> 10) === 0x11) {
    const opc = (op >> 8) & 3, rm = (op >> 3) & 15, rd = (op & 7) | ((op >> 4) & 8), vm = rm === 15 ? pcv : r[rm];
    if (opc === 0) { const res = ((rd === 15 ? pcv : r[rd]) + vm) >>> 0; if (rd === 15) nxt = res & ~1; else r[rd] = res; }
    else if (opc === 1) this.addc(r[rd], ~vm, 1);
    else if (opc === 2) { if (rd === 15) nxt = vm & ~1; else r[rd] = vm; }
    else { if (op & 0x80) r[14] = nxt | 1; r[15] = nxt; this.bwrite(vm); return; }
  } else if (top5 === 9) {
    r[(op >> 8) & 7] = this.rd32(((pcv & ~3) + (op & 0xFF) * 4) >>> 0);
  } else if ((op >> 12) === 5) {
    const opc = (op >> 9) & 7, addr = (r[(op >> 3) & 7] + r[(op >> 6) & 7]) >>> 0, rt = op & 7;
    switch (opc) { case 0: this.wr32(addr, r[rt]); break; case 1: this.wr16(addr, r[rt]); break; case 2: this.wr8(addr, r[rt]); break;
      case 3: r[rt] = sx(this.rd8(addr), 8); break; case 4: r[rt] = this.rd32(addr); break; case 5: r[rt] = this.rd16(addr); break;
      case 6: r[rt] = this.rd8(addr); break; default: r[rt] = sx(this.rd16(addr), 16); }
  } else if ((op >> 13) === 3) {
    const byte = (op >> 12) & 1, load = (op >> 11) & 1, imm = (op >> 6) & 31, rn = (op >> 3) & 7, rt = op & 7;
    const addr = (r[rn] + (byte ? imm : imm * 4)) >>> 0;
    if (load) r[rt] = byte ? this.rd8(addr) : this.rd32(addr); else if (byte) this.wr8(addr, r[rt]); else this.wr32(addr, r[rt]);
  } else if ((op >> 12) === 8) {
    const imm = (op >> 6) & 31, rn = (op >> 3) & 7, rt = op & 7, addr = (r[rn] + imm * 2) >>> 0;
    if (op & 0x800) r[rt] = this.rd16(addr); else this.wr16(addr, r[rt]);
  } else if ((op >> 12) === 9) {
    const rt = (op >> 8) & 7, addr = (r[13] + (op & 0xFF) * 4) >>> 0;
    if (op & 0x800) r[rt] = this.rd32(addr); else this.wr32(addr, r[rt]);
  } else if ((op >> 12) === 10) {
    r[(op >> 8) & 7] = (((op & 0x800) ? r[13] : (pcv & ~3)) + (op & 0xFF) * 4) >>> 0;
  } else if ((op >> 12) === 11) {
    const sub = (op >> 8) & 15;
    if (sub === 0) { const imm = (op & 0x7F) * 4; r[13] = (op & 0x80) ? r[13] - imm : r[13] + imm; }
    else if (sub === 2) { const v = r[(op >> 3) & 7], rd = op & 7, k = (op >> 6) & 3; r[rd] = k === 0 ? sx(v, 16) : k === 1 ? sx(v, 8) : k === 2 ? v & 0xFFFF : v & 0xFF; }
    else if (sub === 4 || sub === 5) { let cnt = 0; for (let i = 0; i < 8; i++) if ((op >> i) & 1) cnt++; if (op & 0x100) cnt++;
      let sp = (r[13] - 4 * cnt) >>> 0; r[13] = sp; for (let i = 0; i < 8; i++) if ((op >> i) & 1) { this.wr32(sp, r[i]); sp += 4; } if (op & 0x100) this.wr32(sp, r[14]); }
    else if (sub === 6) this.primask = (op >> 4) & 1;
    else if (sub === 10) { const v = r[(op >> 3) & 7], rd = op & 7, k = (op >> 6) & 3;
      if (k === 0) r[rd] = ((v & 0xFF) << 24) | ((v & 0xFF00) << 8) | ((v >>> 8) & 0xFF00) | (v >>> 24);
      else if (k === 1) r[rd] = ((v & 0xFF00FF00) >>> 8) | ((v & 0x00FF00FF) << 8);
      else r[rd] = sx(((v & 0xFF) << 8) | ((v >> 8) & 0xFF), 16); }
    else if (sub === 12 || sub === 13) { let sp = r[13];
      for (let i = 0; i < 8; i++) if ((op >> i) & 1) { r[i] = this.rd32(sp); sp += 4; }
      if (op & 0x100) { const t = this.rd32(sp); r[13] = sp + 4; this.bwrite(t); return; }
      r[13] = sp; }
  } else if ((op >> 12) === 12) {
    const rn = (op >> 8) & 7; let addr = r[rn];
    if (op & 0x800) { for (let i = 0; i < 8; i++) if ((op >> i) & 1) { r[i] = this.rd32(addr); addr += 4; } if (!((op >> rn) & 1)) r[rn] = addr; }
    else { for (let i = 0; i < 8; i++) if ((op >> i) & 1) { this.wr32(addr, r[i]); addr += 4; } r[rn] = addr; }
  } else if ((op >> 12) === 13) {
    const cc = (op >> 8) & 15; if (cc < 14 && this.cond(cc)) nxt = (pcv + sx(op & 0xFF, 8) * 2) >>> 0;
  } else if (top5 === 0x1C) {
    nxt = (pcv + sx(op & 0x7FF, 11) * 2) >>> 0;
  } else if (top5 >= 0x1D) {
    const op2 = this.rd16(pc + 2); nxt = pc + 4;
    if (top5 === 0x1E && (op2 & 0xD000) === 0xD000) {
      const s = (op >> 10) & 1, j1 = (op2 >> 13) & 1, j2 = (op2 >> 11) & 1, i1 = 1 - (j1 ^ s), i2 = 1 - (j2 ^ s);
      const imm = sx((s << 24) | (i1 << 23) | (i2 << 22) | ((op & 0x3FF) << 12) | ((op2 & 0x7FF) << 1), 25);
      r[14] = nxt | 1; nxt = (pcv + imm) >>> 0;
    } else if (op === 0xF3EF) { const rd = (op2 >> 8) & 15, sysm = op2 & 0xFF; r[rd] = (sysm === 8 || sysm === 9) ? r[13] : sysm === 16 ? this.primask : this.xpsr(); }
    else if ((op & 0xFFF0) === 0xF380) { const rn = op & 15, sysm = op2 & 0xFF; if (sysm === 8 || sysm === 9) r[13] = r[rn] & ~3; else if (sysm === 16) this.primask = r[rn] & 1; }
  }
  r[15] = nxt;
};

// ---------------------------------------------------------------- GPS receiver on USART2 (9600 baud NMEA)
function nmea(body) { let c = 0; for (let i = 0; i < body.length; i++) c ^= body.charCodeAt(i); return '$' + body + '*' + (c < 16 ? '0' : '') + c.toString(16).toUpperCase() + '\r\n'; }
P.gpsSentences = function () {
  const g = this.gps; if (!g) return '';
  const d = new Date(), p2 = x => (x < 10 ? '0' : '') + x;
  const t = p2(d.getUTCHours()) + p2(d.getUTCMinutes()) + p2(d.getUTCSeconds()) + '.00';
  const date = p2(d.getUTCDate()) + p2(d.getUTCMonth() + 1) + p2(d.getUTCFullYear() % 100);
  const la = Math.abs(g.lat), lo = Math.abs(g.lon);
  const lat = p2(Math.floor(la)) + ((la % 1) * 60).toFixed(4).padStart(7, '0'), ns = g.lat >= 0 ? 'N' : 'S';
  const lon = String(Math.floor(lo)).padStart(3, '0') + ((lo % 1) * 60).toFixed(4).padStart(7, '0'), ew = g.lon >= 0 ? 'E' : 'W';
  return nmea('GPRMC,' + t + ',A,' + lat + ',' + ns + ',' + lon + ',' + ew + ',' + (g.knots || 0).toFixed(1) + ',' + (g.course || 0).toFixed(1) + ',' + date + ',,,A') +
         nmea('GPGGA,' + t + ',' + lat + ',' + ns + ',' + lon + ',' + ew + ',1,09,0.9,' + (g.alt || 20).toFixed(1) + ',M,-25.0,M,,');
};
P.gpsService = function () {
  const u = this.u2;
  if (!(u.cr1 & 1) || (this.g.b.odr & 1)) return;           // port off, or the receiver powered down (PB0 high)
  if (!u.feed.length && this.now >= u.next) { const s = this.gpsSentences(); for (let i = 0; i < s.length; i++) u.feed.push(s.charCodeAt(i)); u.next = this.now + 96000000; }
  if (u.feed.length && this.now - u.at >= 100000 && (u.cr1 & 5) === 5) { if (u.rdr >= 0) u.ore = 1; u.rdr = u.feed.shift(); u.at = this.now; }
  if ((u.rdr >= 0 || u.ore) && (u.cr1 & 0x21) === 0x21 && ((this.nvic >>> 28) & 1) && !this.primask && !this.handler) {
    const r = this.r, sp = (r[13] - 32) >>> 0, fr = [r[0], r[1], r[2], r[3], r[12], r[14], r[15] & ~1, this.xpsr()];
    for (let i = 0; i < 8; i++) this.wr32(sp + 4 * i, fr[i]);
    r[13] = sp; r[14] = 0xFFFFFFF9; this.handler = 44; r[15] = this.rd32(0x20001008) & ~1;
  }
};

/* Run until the radio's own clock has moved on by `emuMs` (96 000 ticks a millisecond), or `budgetMs` of real
   time is used up, whichever comes first. Returns the number of instructions executed. */
P.run = function (budgetMs, emuMs) {
  const t0 = (typeof performance !== 'undefined' ? performance : Date).now();
  const until = emuMs ? this.now + emuMs * 96000 : Infinity;
  let done = 0;
  for (;;) {
    if (this.now >= until) break;
    let k = 0;
    for (; k < 10 && this.now < until; k++) { for (let i = 0; i < 1000; i++) { this.step(); this.now += 2; } if (this.u2.cr1 & 1) this.gpsService(); }
    this.steps += k * 1000; done += k * 1000;
    if (this.resetRequested) { this.resetRequested = false; this.powerOn(); }
    if ((typeof performance !== 'undefined' ? performance : Date).now() - t0 >= budgetMs) break;
  }
  return done;
};
P.runSteps = function (n) { for (let d = 0; d < n; d += 2000) { for (let i = 0; i < 2000; i++) { this.step(); this.now += 2; } if (this.u2.cr1 & 1) this.gpsService(); } this.steps += n; };
P.press = function (k) { if (k === 'side0') this.side[0] = 1; else if (k === 'side1') this.side[1] = 1; else if (k === 'ptt') this.ptt = 0; else this.down.add(k); };
P.release = function (k) { if (k === 'side0') this.side[0] = 0; else if (k === 'side1') this.side[1] = 0; else if (k === 'ptt') this.ptt = 1; else this.down.delete(k); };
P.frequency = function () { return ((this.rfreg[0x39] << 16) | this.rfreg[0x38]) >>> 0; };
/* RGBA pixels of the screen, for a canvas ImageData. */
P.paint = function (rgba) {
  const fb = this.fb, bl = this.backlight ? 1 : 0.35;
  for (let i = 0, j = 0; i < W * H; i++, j += 4) { const v = fb[i];
    rgba[j] = ((v >> 11) * 255 / 31) * bl; rgba[j + 1] = (((v >> 5) & 63) * 255 / 63) * bl; rgba[j + 2] = ((v & 31) * 255 / 31) * bl; rgba[j + 3] = 255; }
  this.frameDirty = false;
};
Emu.W = W; Emu.H = H; Emu.KEYMAP = KEYMAP;
if (typeof module !== 'undefined') module.exports = Emu; else root.WaveXEmu = Emu;
})(this);
