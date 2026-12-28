/* WaveX CPS for the UV-32: the radio's data. What was read (raw blocks), the project being edited, the way between the
   two, imports and exports, writing with a check and a kept copy. The link itself is link.js (WX). GPL-3.0, WaveX. */
(function (root) {
'use strict';
const TONES = [67.0,69.3,71.9,74.4,77.0,79.7,82.5,85.4,88.5,91.5,94.8,97.4,100.0,103.5,107.2,110.9,114.8,118.8,123.0,127.3,131.8,136.5,141.3,146.2,151.4,156.7,159.8,162.2,165.5,167.9,171.3,173.8,177.3,179.9,183.5,186.2,189.9,192.8,196.6,199.5,203.5,206.5,210.7,218.1,225.7,229.1,233.6,241.8,250.3,254.1];
const DCS = ['023','025','026','031','032','036','043','047','051','053','054','065','071','072','073','074','114','115','116','122','125','131','132','134','143','145','152','155','156','162','165','172','174','205','212','223','225','226','243','244','245','246','251','252','255','261','263','265','266','271','274','306','311','315','325','331','332','343','346','351','356','364','365','371','411','412','413','423','431','432','445','446','452','454','455','462','464','465','466','503','506','516','523','526','532','546','565','606','612','624','627','631','632','654','662','664','703','712','723','731','732','734','743','754'];
const MODES = ['Auto', 'FM', 'NFM', 'AM', 'USB'], POWERS = ["Radio's setting", 'Low', 'Mid', 'High'], MAX = 1000;
const dv = b => new DataView(b.buffer, b.byteOffset, b.byteLength);
const ascii = (b, o, n) => { let s = ''; for (let i = 0; i < n && b[o + i] && b[o + i] !== 0xFF; i++) s += String.fromCharCode(b[o + i]); return s.trimEnd(); };
const clean = (s, n) => String(s || '').replace(/;/g, ',').replace(/[^\x20-\x7e]/g, '').slice(0, n);
const has = (b, m) => !!b && ascii(b, 0, 4) === m;
const same = (a, b) => a === b || (!!a && !!b && a.length === b.length && a.every((x, i) => x === b[i]));

// ---- channels: a record is 28 bytes ------------------------------------------------------------------
// c: n name, f MHz, d '' + - off, o offset MHz, t/tv the tone sent ('' Tone DTCS), rt/rv the tone listened for (undefined: the
// radio's Ch squelch setting decides; none, Tone, DTCS), di/ri the code inverted, s scan skips it, z zone 0-15, m mode, p power
function channelsFrom(b, count) {
  const d = dv(b), out = [];
  for (let i = 0; i < count; i++) {
    const o = i * 28, f = d.getUint32(o, true); if (!f || f === 0xFFFFFFFF) continue;
    const sh = d.getInt32(o + 4, true), fl = b[o + 13], tone = b[o + 12], dc = d.getUint16(o + 10, true), code = dc & 0x1FF, rx = dc >> 9 & 63, own = fl & 8;
    const oct = v => v.toString(8).padStart(3, '0'), hz = t => t >= 1 && t <= 50 ? TONES[t - 1].toFixed(1) : '', txd = (own ? fl & 4 : code) ? code : 0;
    const c = { n: ascii(b, o + 14, 11), f: f / 1e5, d: fl & 2 ? 'off' : sh > 0 ? '+' : sh < 0 ? '-' : '', o: Math.abs(sh) / 1e5, t: txd ? 'DTCS' : hz(tone) ? 'Tone' : '', tv: txd ? oct(txd) : hz(tone), s: fl & 1, z: b[o + 26] & 15, m: Math.min(4, b[o + 27] >> 2 & 7), p: b[o + 27] & 3 };
    if (own) { if (fl & 16 && code) { c.rt = 'DTCS'; c.rv = oct(code); } else if (hz(rx)) { c.rt = 'Tone'; c.rv = hz(rx); } else { c.rt = 'none'; c.rv = ''; } }
    if (fl & 32 && txd) c.di = 1;
    if (fl & 64 && c.rt === 'DTCS') c.ri = 1;
    out.push(c);
  }
  return out;
}
function channelBlock(list) {
  const out = new Uint8Array(16 + list.length * 28), d = dv(out);
  WX.str(out, 0, 'CHXB', 4); d.setUint32(4, list.length, true);
  list.forEach((c, i) => {
    const o = 16 + i * 28, code = c.t === 'DTCS' ? parseInt(c.tv, 8) || 0 : c.rt === 'DTCS' ? parseInt(c.rv, 8) || 0 : 0, off = Math.round((c.o || 0) * 1e5);
    d.setUint32(o, Math.round(c.f * 1e5), true); d.setInt32(o + 4, c.d === '+' ? off : c.d === '-' ? -off : 0, true); d.setUint16(o + 8, i + 1, true);
    d.setUint16(o + 10, code | (c.rt === 'Tone' ? TONES.indexOf(+c.rv) + 1 << 9 : 0), true);
    out[o + 12] = c.t === 'Tone' ? TONES.indexOf(+c.tv) + 1 : 0;
    out[o + 13] = (c.s ? 1 : 0) | (c.d === 'off' ? 2 : 0) | (c.t === 'DTCS' ? 4 : 0) | (c.rt ? 8 : 0) | (c.rt === 'DTCS' ? 16 : 0) | (c.di && c.t === 'DTCS' ? 32 : 0) | (c.ri && c.rt === 'DTCS' ? 64 : 0);
    WX.str(out, o + 14, clean(c.n, 11), 11); out[o + 26] = c.z || 0; out[o + 27] = (c.p || 0) | (c.m || 0) << 2;
  });
  return out;
}
function problems(c) {
  const p = [];
  if (!(c.f >= 100 && c.f < 600)) p.push('The frequency must be between 100 and 600 MHz.');
  if (c.t === 'Tone' && TONES.indexOf(+c.tv) < 0) p.push('Pick a standard CTCSS tone to send.');
  if (c.t === 'DTCS' && !DCS.includes(String(c.tv))) p.push('Pick a standard DCS code to send.');
  if (c.d === '+' || c.d === '-') { const tx = c.d === '+' ? c.f + c.o : c.f - c.o; if (!(c.o > 0) || !(tx >= 100 && tx < 600)) p.push('The transmit frequency must be between 100 and 600 MHz: check the offset.'); }
  if (c.rt === 'Tone' && TONES.indexOf(+c.rv) < 0) p.push('Pick a standard receive tone.');
  if (c.rt === 'DTCS' && !DCS.includes(String(c.rv))) p.push('Pick a standard receive code.');
  if (c.rt === 'DTCS' && c.t === 'DTCS' && String(c.rv) !== String(c.tv)) p.push('The radio keeps one DCS code a channel: use the same one to send and receive.');
  return p;
}
const zoneBlock = z => { const b = new Uint8Array(184); WX.str(b, 0, 'WXZN', 4); z.forEach((n, i) => WX.str(b, 4 + i * 12, clean(n, 11), 11)); return b; };
const zonesFrom = b => Array.from({ length: 15 }, (_, i) => has(b, 'WXZN') ? ascii(b, 4 + i * 12, 11) : '');

// ---- repeaters and satellites ---------------------------------------------------------------------------
function repeatersFrom(b) {
  if (!has(b, 'RPXB')) return [];
  const d = dv(b), n = Math.min(d.getUint32(4, true), (b.length - 16) / 24 | 0), out = [];
  for (let i = 0; i < n; i++) { const o = 16 + i * 24; out.push({ f: d.getUint32(o, true), shift: d.getInt32(o + 4, true), lat: d.getInt32(o + 8, true) / 600000, lon: d.getInt32(o + 12, true) / 600000, tone: b[o + 16], name: ascii(b, o + 18, 6) }); }
  return out;
}
function satellitesFrom(b) {
  if (!has(b, 'SAXB')) return null;
  const d = dv(b), np = d.getUint16(8, true), ns = Math.min(16, d.getUint16(10, true)), sats = [], passes = [];
  for (let i = 0; i < ns; i++) { const o = 16 + i * 24, t = b[o + 16]; sats.push({ name: ascii(b, o, 7), down: d.getUint32(o + 8, true) / 1e5, up: d.getUint32(o + 12, true) / 1e5, tone: t >= 1 && t <= 50 ? TONES[t - 1] : 0 }); }
  for (let i = 0; i < np && 436 + i * 36 <= b.length; i++) { const o = 400 + i * 36; passes.push({ t: d.getUint32(o, true), dur: d.getUint16(o + 4, true), sat: b[o + 6], maxEl: b[o + 7] }); }
  return { made: d.getUint32(4, true), sats, passes };
}

// ---- Studio ------------------------------------------------------------------------------------------------
const PAL0 = [0x0000, 0x0000, 0x18E3, 0xFFFF, 0x8C72, 0xFE62, 0x368B, 0xF904, 0x2EB7, 0x0C3F, 0xFE62, 0x39C7, 0xFBE0, 0xBADE, 0x2965, 0x0885, 0x4A69, 0x2EB7];
const hexOf = v => { const r = v >> 11, g = v >> 5 & 63, b = v & 31; return '#' + [r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2].map(x => x.toString(16).padStart(2, '0')).join(''); };
const to565 = h => { const v = parseInt(h.slice(1), 16); return (v >> 19) << 11 | (v >> 10 & 63) << 5 | v >> 3 & 31; };
const SOUNDS = [
  { k: 'j', name: 'Start-up tune', max: 16, ms: 1500, at: 0x58, pre: { 'Rise': 'C5:160 -:40 E5:170 -:40 G5:190 -:40 C6:480', 'Two notes': 'A5:120 -:40 E6:260', 'Fanfare': 'G4:120 C5:120 E5:120 G5:300 -:60 E5:120 G5:420', 'Sonar': '1200:90 -:260 1200:90' } },
  { k: 'r', name: 'Roger beep', max: 8, ms: 500, at: 0x98, pre: { 'Down': '1540:80 1310:80', 'Up': '1310:80 1540:80', 'One short': '1200:70', 'Three up': 'C6:60 E6:60 G6:90', 'Chirp': '2400:40 1800:40 1200:60' } },
  { k: 'c', name: 'Message chime', max: 8, ms: 1500, at: 0xB8, pre: { 'Two rising, twice': 'E6:90 -:30 A6:140 -:120 E6:90 A6:140', 'Ding': 'A6:220', 'Knock': '880:60 -:60 880:60 -:60 880:120' } }];
const SEMI = { C: -9, D: -7, E: -5, F: -4, G: -2, A: 0, B: 2 };
function notes(text, max, maxMs) {
  const out = [];
  for (const w of String(text || '').trim().split(/[\s,]+/).filter(Boolean)) {
    const m = w.match(/^([A-Ga-g][#b]?\d|\d{2,4}|-)[:x](\d{1,4})$/); if (!m) throw new Error('"' + w + '" is not a note. Write for example C5:160, 880:200 or -:40.');
    let hz = 0;
    if (/^\d/.test(m[1])) hz = +m[1];
    else if (m[1] !== '-') { const n = m[1].toUpperCase(), semi = SEMI[n[0]] + (n[1] === '#' ? 1 : n[1] === 'B' && n.length === 3 ? -1 : 0) + (+n.slice(-1) - 4) * 12; hz = Math.round(440 * Math.pow(2, semi / 12)); }
    if (hz && (hz < 200 || hz > 4000)) throw new Error('Notes must be between 200 and 4000 Hz.');
    out.push([hz, Math.max(10, Math.min(maxMs, +m[2]))]);
  }
  if (out.length > max) throw new Error('At most ' + max + ' notes fit.');
  return out;
}
const studio0 = () => ({ palOn: false, pal: PAL0.map(hexOf), call: '', owner: '', id: 0, keys: [0, 0, 0, 0], snd: { j: '', r: '', c: '' } });
function studioFrom(b) {
  if (!has(b, 'WXST') || b.length < 0xDA || WX.crc16(b.subarray(0, 0xD8)) !== (b[0xD8] | b[0xD9] << 8)) return null;
  const d = dv(b), s = studio0(), cnt = { j: b[7], r: b[8], c: b[9] };
  s.palOn = !!(b[5] & 1); if (s.palOn) s.pal = s.pal.map((_, i) => hexOf(d.getUint16(0x10 + 2 * i, true)));
  s.call = ascii(b, 0x34, 11); s.owner = ascii(b, 0x40, 15); s.id = b[6]; s.keys = [b[10], b[11], b[12], b[13]];
  for (const x of SOUNDS) { const l = []; for (let i = 0; i < Math.min(cnt[x.k], x.max); i++) { const hz = d.getUint16(x.at + 4 * i, true); l.push((hz || '-') + ':' + d.getUint16(x.at + 4 * i + 2, true)); } s.snd[x.k] = l.join(' '); }
  return s;
}
function studioBlock(s, pic) {
  const b = new Uint8Array(0xDA), n = {};
  for (const x of SOUNDS) try { n[x.k] = notes(s.snd[x.k], x.max, x.ms); } catch (e) { throw new Error(x.name + ': ' + e.message); }
  WX.str(b, 0, 'WXST', 4); b[4] = 1; b[5] = (s.palOn ? 1 : 0) | (pic ? 2 : 0) | (s.call || s.owner ? 4 : 0); b[6] = s.id; b[7] = n.j.length; b[8] = n.r.length; b[9] = n.c.length;
  s.keys.forEach((k, i) => b[10 + i] = k);
  (s.palOn ? s.pal.map(to565) : PAL0).forEach((c, i) => WX.u16(b, 0x10 + 2 * i, c));
  WX.str(b, 0x34, clean(s.call, 11), 11); WX.str(b, 0x40, clean(s.owner, 15), 15);
  for (const x of SOUNDS) n[x.k].forEach((v, i) => { WX.u16(b, x.at + 4 * i, v[0]); WX.u16(b, x.at + 4 * i + 2, v[1]); });
  WX.u16(b, 0xD8, WX.crc16(b.subarray(0, 0xD8)));
  return b;
}
const lum = h => { const v = to565(h); return (v >> 11) * 3 + (v >> 5 & 63) * 5 + (v & 31); };
const readable = s => !s.palOn || Math.abs(lum(s.pal[3]) - lum(s.pal[0])) >= 100;      // the same sum as the firmware's

// ---- files: CHIRP, repeater directories, CSV -----------------------------------------------------------------
const num = v => { const x = parseFloat(String(v).replace(/[^0-9.\-]/g, '')); return isFinite(x) ? x : NaN; };
const nearTone = hz => { if (!(hz > 0)) return ''; let b = TONES[0]; for (const t of TONES) if (Math.abs(t - hz) < Math.abs(b - hz)) b = t; return Math.abs(b - hz) < 0.6 ? b.toFixed(1) : ''; };
const r5 = x => Math.round(x * 1e5) / 1e5;
function csvChannels(text) {                          // -> { list, zones: { number: name } | null }
  text = String(text).replace(/^\uFEFF/, '');
  const rows = WXLists.parseCsv(text).map(r => Object.fromEntries(Object.entries(r).map(([k, v]) => [k.trim(), String(v).trim()])));
  if (!rows.length) throw new Error('No rows found in that file.');
  const keys = Object.keys(rows[0]), find = (...re) => { for (const r of re) { const k = keys.find(k => r.test(k)); if (k) return k; } };
  const chirp = keys.includes('Frequency') && keys.includes('Duplex'), out = [];
  for (const r of rows) {
    let c;
    if (chirp) {
      const f = num(r.Frequency); if (!(f > 0)) continue;
      const code = v => { const x = String(v || '').replace(/\D/g, '').padStart(3, '0'); return DCS.includes(x) ? x : ''; };
      const side = (k, w) => k === 'Tone' ? { t: 'Tone', v: nearTone(num(w === 'r' ? r.rToneFreq : r.cToneFreq)) } : k === 'DTCS' ? { t: 'DTCS', v: code(w === 'r' ? r.DtcsCode : r.RxDtcsCode || r.DtcsCode) } : { t: '', v: '' };
      let tx = { t: '', v: '' }, rx = null;
      if (r.Tone === 'Tone') { tx = side('Tone', 'r'); rx = { t: 'none', v: '' }; }
      else if (r.Tone === 'TSQL') { tx = side('Tone', 'c'); rx = { t: 'Tone', v: tx.v }; }
      else if (r.Tone === 'DTCS') { tx = { t: 'DTCS', v: code(r.DtcsCode) }; rx = { t: 'DTCS', v: tx.v }; }
      else if (r.Tone === 'Cross') { const [a, b] = String(r.CrossMode || '').split('->'); tx = side(a, 'r'); rx = b ? side(b, 'c') : { t: 'none', v: '' }; if (!rx.t) rx = { t: 'none', v: '' }; }
      if (!tx.v) tx = { t: '', v: '' };
      if (rx && rx.t !== 'none' && !rx.v) rx = { t: 'none', v: '' };
      const pw = String(r.Power || '').toLowerCase(), w = num(pw);
      let d = ['+', '-', 'off'].includes(r.Duplex) ? r.Duplex : '', o = num(r.Offset) || 0;
      if (r.Duplex === 'split' && o > 0 && Math.abs(o - f) > 0.0001) { d = o > f ? '+' : '-'; o = Math.abs(o - f); }
      c = { n: r.Name || '', f, d, o: d === '+' || d === '-' ? o : 0, t: tx.t, tv: tx.v, s: r.Skip === 'S' ? 1 : 0,
        m: r.Mode === 'FM' ? ((f >= 108 && f < 137) || (f >= 225 && f < 400) ? 0 : 1) : r.Mode === 'NFM' ? 2 : r.Mode === 'AM' ? 3 : r.Mode === 'USB' ? 4 : 0,
        p: /low/.test(pw) || w > 0 && w < 2 ? 1 : /mid/.test(pw) || w >= 2 && w < 4 ? 2 : /high/.test(pw) || w >= 4 ? 3 : 0, z: Math.max(0, Math.min(15, parseInt(r.Zone, 10) || 0)) };
      if (rx) { c.rt = rx.t; c.rv = rx.v; }
      if (tx.t === 'DTCS' && /^R/.test(r.DtcsPolarity || '')) c.di = 1;
      if (c.rt === 'DTCS' && /^.R/.test(r.DtcsPolarity || '')) c.ri = 1;
    } else {
      const fk = find(/^(output|downlink|rx)?\s*freq/i, /^frequency$/i, /output/i), ik = find(/^input/i, /uplink\s*freq/i, /^tx/i), ok = find(/^offset$/i), tk = find(/uplink tone|^tone$|ctcss|^pl$|access tone|tone up/i), nk = find(/^call/i, /callsign/i, /^name$/i, /^location$/i);
      const f = num(r[fk]); if (!(f > 0)) continue;
      let d = '', o = 0;
      if (ik && num(r[ik]) > 0 && Math.abs(num(r[ik]) - f) > 0.0001) { const x = num(r[ik]) - f; d = x > 0 ? '+' : '-'; o = Math.abs(x); }
      else if (ok && num(r[ok])) { const v = num(r[ok]); d = v > 0 ? '+' : '-'; o = Math.abs(v); }
      const raw = String(r[tk] || ''), dcs = raw.match(/D?(\d{3})\s*N?$/i) && /D/i.test(raw), tv = dcs ? raw.match(/(\d{3})/)[1] : nearTone(num(raw));
      c = { n: r[nk] || '', f, d, o, t: dcs ? 'DTCS' : tv ? 'Tone' : '', tv, s: 0, z: 0, m: 0, p: 0 };
    }
    c.n = clean(c.n, 11); c.f = r5(c.f); c.o = r5(c.o); out.push(c);
  }
  if (!out.length) throw new Error('No channels with a frequency found in that file. Use a CHIRP export or a CSV with a frequency column.');
  return out;
}
function chirpTone(c) {
  const tx = c.t, rx = c.rt || '', tv = String(c.tv || ''), rv = String(c.rv || '');
  if (!rx || rx === 'none') return tx === 'Tone' ? ['Tone', tv, tv, '023', '023', 'Tone->Tone'] : tx === 'DTCS' ? (rx ? ['Cross', '88.5', '88.5', tv, '023', 'DTCS->'] : ['DTCS', '88.5', '88.5', tv, tv, 'Tone->Tone']) : ['', '88.5', '88.5', '023', '023', 'Tone->Tone'];
  if (rx === tx && rv === tv) return tx === 'Tone' ? ['TSQL', tv, tv, '023', '023', 'Tone->Tone'] : ['DTCS', '88.5', '88.5', tv, tv, 'Tone->Tone'];
  return ['Cross', tx === 'Tone' ? tv : '88.5', rx === 'Tone' ? rv : '88.5', tx === 'DTCS' ? tv : '023', rx === 'DTCS' ? rv : '023', (tx === 'Tone' ? 'Tone' : tx === 'DTCS' ? 'DTCS' : '') + '->' + (rx === 'Tone' ? 'Tone' : 'DTCS')];
}
function chirpCsv(list) {
  const q = v => /[",]/.test(v) ? '"' + String(v).replace(/"/g, '""') + '"' : v;
  return ['Location,Name,Frequency,Duplex,Offset,Tone,rToneFreq,cToneFreq,DtcsCode,DtcsPolarity,RxDtcsCode,CrossMode,Mode,TStep,Skip,Comment,URCALL,RPT1CALL,RPT2CALL,Power,Zone'].concat(list.map((c, i) => { const [tm, rt, ct, dc, rd, cm] = chirpTone(c);
    return [i + 1, q(c.n), c.f.toFixed(6), c.d, (c.o || 0).toFixed(6), tm, rt, ct, dc, (c.di && c.t === 'DTCS' ? 'R' : 'N') + (c.ri && c.rt === 'DTCS' ? 'R' : 'N'), rd, cm, c.m ? MODES[c.m] : 'FM', '5.00', c.s ? 'S' : '', '', '', '', '', c.p ? POWERS[c.p] : '', c.z || ''].join(','); })).join('\r\n') + '\r\n';
}
const mk = (n, f, o) => Object.assign({ n, f, d: '', o: 0, t: '', tv: '', s: 0, z: 0, m: 0, p: 0 }, o);
const SETS = {
  'GMRS and FRS (22)': [462.5625,462.5875,462.6125,462.6375,462.6625,462.6875,462.7125,467.5625,467.5875,467.6125,467.6375,467.6625,467.6875,467.7125,462.55,462.575,462.6,462.625,462.65,462.675,462.7,462.725].map((f, i) => mk('GMRS ' + (i + 1), f)),
  'NOAA weather (7)': [162.4,162.425,162.45,162.475,162.5,162.525,162.55].map(f => mk('WX ' + f.toFixed(3), f, { s: 1 })),
  'MURS (5)': [151.82,151.88,151.94,154.57,154.6].map((f, i) => mk('MURS ' + (i + 1), f)),
  'Calling and emergency': [mk('2M CALL', 146.52), mk('70CM CALL', 446), mk('MARINE 16', 156.8), mk('AIR GUARD', 121.5)],
  'Space station and FM satellites': [mk('ISS VOICE', 145.8, { d: 'off', s: 1 }), mk('ISS APRS', 145.825, { d: 'off', s: 1 }), mk('ISS RPT DN', 437.8, { d: 'off', s: 1 }), mk('SO-50 DN', 436.795, { d: 'off', s: 1 })]
};

// ---- the project: what is on the page ---------------------------------------------------------------------------
const SECTIONS = [
  { k: 'channels', name: 'Channels', base: 'CHX', magic: 'CHXB', what: 'the channel list' }, { k: 'zones', name: 'Zone names', base: 'ZON', magic: 'WXZN', what: 'the zone names' },
  { k: 'repeaters', name: 'Repeaters', base: 'RPX', magic: 'RPXB', what: 'the repeater list' }, { k: 'sats', name: 'Satellites', base: 'SAX', magic: 'SAXB', what: 'the satellite passes' },
  { k: 'studio', name: 'Studio', base: 'STU', magic: 'WXST', what: 'Studio' }, { k: 'pic', name: 'Start-up picture', base: 'PIC', magic: '', what: 'the start-up picture' }];
const doc0 = () => ({ channels: [], zones: new Array(15).fill(''), rpt: null, sax: null, studio: null, pic: null, picKept: false });      // picKept: the radio has a picture this page did not read
// a section as the bytes the radio would get; null: nothing of it on the radio
function pack(k, d) {
  if (k === 'channels') return d.channels.length ? channelBlock(d.channels) : null;
  if (k === 'zones') return d.zones.some(Boolean) ? zoneBlock(d.zones) : null;
  if (k === 'repeaters') return d.rpt;
  if (k === 'sats') return d.sax;
  if (k === 'studio') return d.studio ? studioBlock(d.studio, d.pic || d.picKept) : null;
  return d.pic;
}
const S = { read: null, base: doc0(), doc: doc0(), undo: [], redo: [], busy: '', prog: null, msg: null, undoWrite: null };
const subs = []; const on = f => subs.push(f), tell = () => subs.forEach(f => f());
function edit(label, fn) {                            // one undo step
  const d = Object.assign({}, S.doc); d.channels = S.doc.channels.map(c => Object.assign({}, c)); d.zones = S.doc.zones.slice(); d.studio = S.doc.studio && JSON.parse(JSON.stringify(S.doc.studio));
  if (fn(d) === false) return;
  if (d.pic && !d.studio) d.studio = studio0();        // the picture shows only with a Studio block
  S.undo.push({ label, doc: S.doc }); if (S.undo.length > 100) S.undo.shift(); S.redo = []; S.doc = d; keep(); tell();
}
const undo = () => { const u = S.undo.pop(); if (u) { S.redo.push({ label: u.label, doc: S.doc }); S.doc = u.doc; keep(); tell(); } };
const redo = () => { const u = S.redo.pop(); if (u) { S.undo.push({ label: u.label, doc: S.doc }); S.doc = u.doc; keep(); tell(); } };
function changed() {                                  // the sections that differ from what was read
  return SECTIONS.filter(s => { let a, b; try { a = pack(s.k, S.doc); } catch (e) { return true; } b = pack(s.k, S.base); return !same(a, b); }).map(s => s.k);
}
function differences() {                              // in words, for the Write page
  const out = [], a = S.base, b = S.doc, key = c => JSON.stringify(c);
  const old = new Map(a.channels.map((c, i) => [key(c), i])), now = new Set(b.channels.map(key)), gone = a.channels.filter(c => !now.has(key(c))), fresh = b.channels.map((c, i) => [c, i]).filter(([c]) => !old.has(key(c)));
  for (const [c, i] of fresh) { const g = gone.findIndex(x => x.n === c.n || x.f === c.f); if (g >= 0) { const x = gone.splice(g, 1)[0]; out.push('Channel ' + (i + 1) + ' ' + (c.n || c.f.toFixed(4)) + ' changed' + (x.n !== c.n ? ' (was ' + (x.n || 'no name') + ')' : x.f !== c.f ? ' (was ' + x.f.toFixed(4) + ' MHz)' : '')); } else out.push('Channel ' + (i + 1) + ' ' + (c.n || '') + ' ' + c.f.toFixed(4) + ' MHz added'); }
  gone.forEach(c => out.push('Channel ' + (c.n || '') + ' ' + c.f.toFixed(4) + ' MHz taken out'));
  if (!out.length && changed().includes('channels')) out.push('Channels in a new order');
  b.zones.forEach((z, i) => { if (z !== a.zones[i]) out.push('Zone ' + (i + 1) + (z ? ' is now called ' + z : ' has no name any more')); });
  if (!same(a.rpt, b.rpt)) out.push(b.rpt ? repeatersFrom(b.rpt).length + ' repeaters' : 'Repeater list taken off');
  if (!same(a.sax, b.sax)) out.push(b.sax ? satellitesFrom(b.sax).passes.length + ' satellite passes' : 'Satellites taken off');
  if (changed().includes('studio')) out.push(b.studio ? 'Studio: colours, sounds, texts or keys' : 'Studio taken off');
  if (!same(a.pic, b.pic)) out.push(b.pic ? 'A new start-up picture' : 'Start-up picture taken off');
  return out;
}

// ---- kept in this browser -----------------------------------------------------------------------------------------
const b64 = b => { if (!b) return null; let s = ''; for (let i = 0; i < b.length; i += 8192) s += String.fromCharCode.apply(null, b.subarray(i, i + 8192)); return btoa(s); };
const un64 = s => s ? Uint8Array.from(atob(s), c => c.charCodeAt(0)) : null;
const docOut = d => ({ channels: d.channels, zones: d.zones, rpt: b64(d.rpt), sax: b64(d.sax), studio: d.studio, pic: b64(d.pic), picKept: !!d.picKept });
function docIn(o) {
  const d = doc0(), T = ['', 'Tone', 'DTCS'];
  d.channels = (Array.isArray(o.channels) ? o.channels : []).slice(0, MAX).filter(c => c && +c.f > 0).map(c => { const x = mk(clean(c.n, 11), r5(+c.f), { d: ['+', '-', 'off'].includes(c.d) ? c.d : '', o: r5(Math.abs(+c.o) || 0), t: T.includes(c.t) ? c.t : '', tv: String(c.tv || ''), s: c.s ? 1 : 0, z: Math.max(0, Math.min(15, c.z | 0)), m: Math.max(0, Math.min(4, c.m | 0)), p: Math.max(0, Math.min(3, c.p | 0)) }); if (['none', 'Tone', 'DTCS'].includes(c.rt)) { x.rt = c.rt; x.rv = String(c.rv || ''); } if (c.di) x.di = 1; if (c.ri) x.ri = 1; return x; });
  d.zones = d.zones.map((_, i) => clean(o.zones && o.zones[i], 11));
  const blk = (v, m) => { try { const b = un64(v); return !m || has(b, m) ? b : null; } catch (e) { return null; } };
  d.rpt = blk(o.rpt, 'RPXB'); d.sax = blk(o.sax, 'SAXB'); d.pic = blk(o.pic); if (d.pic && d.pic.length !== 153600) d.pic = null; d.picKept = !d.pic && !!o.picKept;
  if (o.studio && Array.isArray(o.studio.pal) && o.studio.pal.length === 18) { const s = studio0(), i = o.studio; s.palOn = !!i.palOn; s.pal = i.pal.map((p, k) => /^#[0-9a-f]{6}$/i.test(p) ? p : s.pal[k]); s.call = clean(i.call, 11); s.owner = clean(i.owner, 15); s.id = [0, 10, 15].includes(i.id) ? i.id : 0; s.keys = s.keys.map((_, k) => (i.keys && i.keys[k]) & 255); for (const x of SOUNDS) s.snd[x.k] = String((i.snd || {})[x.k] || ''); d.studio = s; }
  return d;
}
let db = null, mem = { loaded: false, work: null, copies: [] }, lsOK = false;
try { localStorage.setItem('wx-cps-test', '1'); localStorage.removeItem('wx-cps-test'); lsOK = true; } catch (e) {}
// Copies hold binary blocks; JSON cannot keep Uint8Array, so encode each block as base64 on disk.
function copyOut(c) { const raw = {}; for (const k of Object.keys(c.raw || {})) raw[k] = c.raw[k] ? b64(c.raw[k]) : null; return Object.assign({}, c, { raw }); }
function copyIn(c) { const raw = {}; for (const k of Object.keys(c.raw || {})) raw[k] = c.raw[k] ? un64(c.raw[k]) : null; return Object.assign({}, c, { raw }); }
function memLoad() {
  if (mem.loaded) return;
  mem.loaded = true;
  if (!lsOK) return;
  try { mem.work = JSON.parse(localStorage.getItem('wx-cps-work') || 'null'); } catch (e) {}
  try { const l = JSON.parse(localStorage.getItem('wx-cps-copies') || '[]'); if (Array.isArray(l)) mem.copies = l.map(copyIn); } catch (e) {}
}
function memSave() {
  if (!lsOK) return;
  try { localStorage.setItem('wx-cps-work', JSON.stringify(mem.work)); } catch (e) {}
  try { localStorage.setItem('wx-cps-copies', JSON.stringify((mem.copies || []).slice(0, 12).map(copyOut))); } catch (e) {}
}
// Fallback when IndexedDB is unavailable (some browsers block it on file://): localStorage, or memory.
function memTx(name, mode, f) {
  memLoad();
  const m = {};
  const st = {
    put(v) {
      m.result = v && v.at !== undefined ? v.at : undefined;
      if (name === 'work') mem.work = v;
      else {
        mem.copies = (mem.copies || []).filter(c => c.at !== v.at);
        mem.copies.push(v); mem.copies.sort((a, b) => b.at - a.at); mem.copies = mem.copies.slice(0, 12);
      }
      memSave();
    },
    get() { m.result = name === 'work' ? mem.work : null; },
    delete(k) { mem.copies = (mem.copies || []).filter(c => c.at !== k); memSave(); m.result = undefined; },
    getAll() { m.result = name === 'copies' ? (mem.copies || []).slice() : []; },
  };
  try { f(st); } catch (e) { return Promise.reject(e); }
  return Promise.resolve(m.result);
}
const store = () => db || (db = new Promise((ok, no) => {
  try {
    if (typeof indexedDB === 'undefined') return no(new Error('no IndexedDB'));
    const r = indexedDB.open('wx-uv32-cps', 1);
    r.onupgradeneeded = () => { r.result.createObjectStore('copies', { keyPath: 'at' }); r.result.createObjectStore('work'); };
    r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); r.onblocked = () => no(new Error('blocked'));
  } catch (e) { no(e); }
}));
const tx = async (name, mode, f) => {
  try {
    const d = await store();
    return await new Promise((ok, no) => {
      try {
        const t = d.transaction(name, mode), r = f(t.objectStore(name));
        t.oncomplete = () => ok(r && r.result);
        t.onerror = () => no(t.error);
        t.onabort = () => no(t.error || new Error('aborted'));
      } catch (e) { no(e); }
    });
  } catch (e) { return memTx(name, mode, f); }
};
let keepT = 0;
function keep() { clearTimeout(keepT); keepT = setTimeout(() => tx('work', 'readwrite', s => s.put({ at: Date.now(), doc: docOut(S.doc), base: docOut(S.base), read: S.read && { ver: S.read.ver, at: S.read.at, chip: S.read.chip, builtin: S.read.builtin } }, 'now')).catch(() => {}), 400); }
const lastWork = () => tx('work', 'readonly', s => s.get('now')).catch(() => null);
const copies = () => tx('copies', 'readonly', s => s.getAll()).then(l => (l || []).sort((a, b) => b.at - a.at)).catch(() => []);
const dropCopy = at => tx('copies', 'readwrite', s => s.delete(at));
async function addCopy(c) { await tx('copies', 'readwrite', s => s.put(c)); const l = await copies(); for (const x of l.slice(12)) await dropCopy(x.at); }
// ---- the radio --------------------------------------------------------------------------------------------------------
const RAWMAX = { CHX: 0x7000, ZON: 184, RPX: 16 + 4000 * 24, SAX: 400 + 890 * 36, STU: 0xDA, PIC: 153600 };
async function readBlock(link, s, prog) {              // the block as it is, or null
  const at = WX.BASE[s.base], h = await link.read(at, 16), d = dv(h);
  if (ascii(h, 0, 4) !== s.magic) return null;
  let n = s.k === 'channels' ? 16 + d.getUint32(4, true) * 28 : s.k === 'zones' ? 184 : s.k === 'repeaters' ? 16 + d.getUint32(4, true) * 24 : s.k === 'sats' ? 400 + d.getUint16(8, true) * 36 : 0xDA;
  if (n > RAWMAX[s.base] || n < 16) return null;
  return link.read(at, n, prog);
}
async function builtIn(link, prog) {                  // the list inside the firmware ("CHTB")
  let img = new Uint8Array(0), at = -1, n = 0;
  for (let a = 0; a < 0x1E000; a += 4096) {
    const p = await link.read(0x801000 + a, 4096), x = new Uint8Array(img.length + 4096); x.set(img); x.set(p, img.length); img = x; prog(a / 0x1E000);
    for (let i = Math.max(0, a - 8) & ~3; at < 0 && i + 8 <= img.length; i += 4) if (img[i] === 0x43 && img[i + 1] === 0x48 && img[i + 2] === 0x54 && img[i + 3] === 0x42) at = i;
    if (at >= 0) { n = Math.min(128, dv(img).getUint32(at + 4, true)); if (img.length >= at + 8 + n * 28) break; }
  }
  return at < 0 ? [] : channelsFrom(img.subarray(at + 8, at + 8 + n * 28), n);
}
// what the radio shows meanwhile (9.4): the app's icon, a colour and a few words
const LOOK = { channels: [4, 8, 'channels'], zones: [4, 6, 'zone names'], repeaters: [21, 13, 'repeaters'], sats: [17, 12, 'satellites'], studio: [8, 9, 'Studio'], pic: [8, 13, 'picture'] };
const look = (verb, k) => [LOOK[k][0], LOOK[k][1], verb + ' ' + LOOK[k][2]];
async function session(via, fn) {                    // one visit: connect, work, let go
  if (S.busy) return;
  const say = t => { S.busy = t; tell(); }, prog = (f, t) => { S.prog = f; if (t) S.busy = t; tell(); };
  S.msg = null; say('Looking for the radio…'); let link = null, out, good = false;
  const t0 = Date.now();
  try { link = await WX.connect(via, say); link.need85('The CPS'); out = await fn(link, prog); good = out ? link.done || 'All read' : false; }
  catch (e) { S.msg = { bad: 1, t: e.friendly ? e.message : 'Something went wrong: ' + e.message, none: !link }; }
  finally { if (link) { try { await link.finish(good); } catch (e) {} try { await link.close(); } catch (e) {} } S.busy = ''; S.prog = null; S.took = Date.now() - t0; tell(); }
  return out;
}
function read(via, withPic) {
  return session(via, async (link, prog) => {
    const raw = {}; let builtin = null;
    for (const s of SECTIONS) if (s.k !== 'pic') { prog(0, 'Reading ' + s.what + '…'); link.label = look('Reading', s.k); raw[s.k] = await readBlock(link, s, f => prog(f)); }
    if (!raw.channels || !dv(raw.channels).getUint32(4, true)) { raw.channels = null; prog(0, "Reading the firmware's own channels…"); link.label = [4, 8, 'Built-in channels']; builtin = await builtIn(link, f => prog(f)); }
    const hasPic = !!raw.studio && !!(raw.studio[5] & 2);
    if (hasPic && (withPic || !link.bt)) { prog(0, 'Reading the start-up picture…'); link.label = look('Reading', 'pic'); raw.pic = await link.read(WX.BASE.PIC, 153600, f => prog(f)); } else raw.pic = null;
    const d = docOf(raw, builtin);
    S.read = { ver: link.ver.join('.'), chip: link.chip.toString(16).toUpperCase().padStart(6, '0'), at: Date.now(), via, raw, builtin: !!builtin, picLeft: hasPic && !raw.pic };
    if (builtin) S.bi = builtin.map(c => Object.assign({}, c));
    S.base = d; S.doc = d; S.undo = []; S.redo = []; S.undoWrite = null; keep();
    S.msg = { t: 'Read: ' + d.channels.length + ' channels.' };
    return true;
  });
}
function docOf(raw, builtin) {
  const d = doc0(); d.channels = raw.channels ? channelsFrom(raw.channels.subarray(16), dv(raw.channels).getUint32(4, true)) : builtin || [];
  d.zones = zonesFrom(raw.zones); d.rpt = raw.repeaters; d.sax = raw.sats; d.studio = studioFrom(raw.studio); d.pic = raw.pic; d.picKept = !raw.pic && !!raw.studio && !!(raw.studio[5] & 2); return d;
}
/* Write the sections named. First what the radio has now is read and kept in this browser; if that isn't what this page
   started from, ask(names) decides. Only 180000 to 1FFFFF can be written, and the radio itself checks every page. */
function write(via, keys, ask, from) {
  const src = from || Object.fromEntries(keys.map(k => [k, pack(k, S.doc)]));
  return session(via, async (link, prog) => {
    const list = SECTIONS.filter(s => keys.includes(s.k)), was = {};
    for (const s of list) {
      prog(0, 'Checking ' + s.what + ' on the radio…'); link.label = look('Checking', s.k);
      if (s.k === 'pic') { const st = await readBlock(link, SECTIONS[4]); was.pic = st && st[5] & 2 ? (link.bt ? null : await link.read(WX.BASE.PIC, 153600, f => prog(f))) : null; if (!was.pic && src.pic) await link.vacant(st ? [] : [WX.BASE.PIC, WX.BASE.PIC + 0x10000, WX.BASE.PIC + 0x20000], '', s.what); }
      else { was[s.k] = await readBlock(link, s, f => prog(f)); if (!was[s.k] && src[s.k]) await link.vacant(WX.BASE[s.base], s.magic, s.what); }
    }
    if (!from && src.studio && S.doc.picKept && !(was.studio && was.studio[5] & 2)) src.studio = studioBlock(S.doc.studio, false);      // another radio, with no picture
    const raw = S.read && S.read.raw;
    if (!from && raw) { const other = list.filter(s => s.k !== 'pic' && !same(was[s.k], raw[s.k])).map(s => s.name); if (other.length && !await ask(other)) { S.msg = { t: 'Nothing was written.' }; return false; } }
    await addCopy({ at: Date.now(), ver: link.ver.join('.'), why: from ? 'Before a copy was put back' : 'Before a write', keys: list.map(s => s.k), raw: was });
    for (const s of list.slice().sort((a, b) => (a.k === 'studio') - (b.k === 'studio'))) {      // Studio last: it says the picture is there
      const b = src[s.k], at = WX.BASE[s.base], p = f => prog(f, (b ? 'Writing ' : 'Taking off ') + s.what + '…'); p(0); link.label = look(b ? 'Writing' : 'Removing', s.k); await link.show(link.label, 0);
      if (!b) await link.erase(at); else if (s.k === 'pic') await link.raw(at, b, p); else await link.write(at, b, p);
      if (b && s.k !== 'pic') { p(1); link.label = look('Checking', s.k); if (!same(await link.read(at, b.length), b)) { const e = new Error('What the radio kept of ' + s.what + ' is not what was sent. Write again, or use Backups & undo.'); e.friendly = 1; throw e; } }
      if (s.k === 'studio' && b && b[5] & 1) await link.theme(5);
    }
    link.done = 'All written';
    S.undoWrite = { keys: list.map(s => s.k), raw: was };
    if (S.read) { const r = Object.assign({}, S.read.raw || {}, src); S.read = Object.assign({}, S.read, { raw: r, builtin: !r.channels }); } else S.read = { ver: link.ver.join('.'), chip: '', at: Date.now(), via, raw: src, builtin: false, part: 1 };
    const nb = Object.assign({}, S.base); const full = docOf(Object.assign({ channels: null, zones: null, repeaters: null, sats: null, studio: null, pic: null }, src), S.bi || []);
    if (keys.includes('channels')) nb.channels = full.channels; if (keys.includes('zones')) nb.zones = full.zones; if (keys.includes('repeaters')) nb.rpt = full.rpt; if (keys.includes('sats')) nb.sax = full.sax; if (keys.includes('studio')) nb.studio = full.studio; if (keys.includes('pic')) nb.pic = full.pic;
    if (keys.includes('studio')) { if (!src.studio || !(src.studio[5] & 2)) nb.pic = null; nb.picKept = !nb.pic && !!src.studio && !!(src.studio[5] & 2); }
    S.base = nb;
    if (from) { S.undo.push({ label: 'Put back', doc: S.doc }); S.doc = nb; } else { const D = { channels: 'channels', zones: 'zones', repeaters: 'rpt', sats: 'sax', studio: 'studio', pic: 'pic' }, d = Object.assign({}, S.doc); for (const k of keys) d[D[k]] = nb[D[k]]; d.picKept = nb.picKept && !d.pic; S.doc = d; }
    keep();
    S.msg = { t: (from ? 'Put back: ' : 'Written and checked: ') + list.map(s => s.name.toLowerCase()).join(', ') + '. The radio restarts now.' + (keys.includes('channels') && !src.channels && !S.bi ? " Read it again to see the firmware's own channels." : '') };
    return true;
  });
}
async function heardLog(via) {
  return session(via, async (link, prog) => { link.label = [3, 7, 'Reading the log']; const b = await link.read(WX.BASE.LOG, 65536, f => prog(f, 'Reading the heard log…')), d = dv(b), rows = [];
    for (let i = 0; i < 4096; i++) { const o = i * 16; if (d.getUint16(o + 14, true) !== 0x4C48) continue; rows.push({ seq: d.getUint16(o, true), dur: d.getUint16(o + 2, true), f: d.getUint32(o + 4, true), utc: d.getUint32(o + 8, true), dbm: Math.round(d.getUint16(o + 12, true) / 2 - 140) }); }
    rows.sort((a, b) => (a.utc || 0) - (b.utc || 0) || a.seq - b.seq); S.msg = { t: rows.length ? rows.length + ' entries read.' : 'The heard log is empty.' }; return rows; });
}
const fullBackup = via => session(via, async (link, prog) => { if (link.bt) { const e = new Error('A full backup is 2 MB: over Bluetooth that takes more than half an hour. Use the cable for it.'); e.friendly = 1; throw e; } link.label = [24, 9, 'Reading the chip']; const b = await link.read(0, 0x200000, f => prog(f, 'Reading the whole memory chip…')); S.msg = { t: 'Backup saved to your Downloads folder (2 MB).' }; return b; });
// the project on the emulated radio of the Studio page: the same bytes at the same places
function toChip(xf) {
  for (const s of SECTIONS) { let b = null; try { b = pack(s.k, S.doc); } catch (e) {} const at = WX.BASE[s.base]; xf.fill(0xFF, at, at + Math.ceil(RAWMAX[s.base] / 4096) * 4096); if (b) xf.set(b, at); }
}
root.CPS = { S, on, tell, edit, undo, redo, changed, differences, read, write, heardLog, fullBackup, toChip, pack, docOut, docIn, doc0, studio0, lastWork, copies, dropCopy, problems, channelsFrom, channelBlock, repeatersFrom, satellitesFrom, studioFrom, studioBlock, csvChannels, chirpCsv, notes, readable, hexOf, to565, same, mk, clean, r5, num, TONES, DCS, MODES, POWERS, MAX, SETS, SOUNDS, SECTIONS, PAL0, keep, zonesFrom, zoneBlock };
})(window);
