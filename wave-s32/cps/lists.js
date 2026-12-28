/* WaveX lists: repeaters with positions and satellite passes, worked out in the browser and packed the way
   WaveX 8.5 keeps them in the radio's memory chip. Used by the Repeaters and Satellites pages. */
(function (root) {
'use strict';
const STD_TONES = [670,693,719,744,770,797,825,854,885,915,948,974,1000,1035,1072,1109,1148,1188,1230,1273,1318,1365,1413,1462,1514,1567,1598,1622,1655,1679,1713,1738,1773,1799,1835,1862,1899,1928,1966,1995,2035,2065,2107,2181,2257,2291,2336,2418,2503,2541];
function parseCsv(text) {
  const first = text.slice(0, text.search(/\r?\n|$/));
  const sep = first.includes(",") ? "," : first.includes("\t") ? "\t" : first.includes(";") ? ";" : ",";   // comma, tab or semicolon
  const rows = []; let row = [], cell = "", q = false;
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (q) { if (c === '"') { if (text[i + 1] === '"') { cell += '"'; i++; } else q = false; } else cell += c; }
    else if (c === '"') q = true;
    else if (c === sep) { row.push(cell); cell = ""; }
    else if (c === "\n" || c === "\r") { if (c === "\r" && text[i + 1] === "\n") i++; row.push(cell); cell = ""; if (row.length > 1 || row[0] !== "") rows.push(row); row = []; }
    else cell += c;
  }
  if (cell !== "" || row.length) { row.push(cell); rows.push(row); }
  if (!rows.length) return [];
  const head = rows[0];
  return rows.slice(1).map(r => Object.fromEntries(head.map((h, i) => [h, r[i] === undefined ? "" : r[i]])));
}

// A CHIRP export -> the radio's channel table. Same rules as the list the firmware was built with.

// ---- repeaters ---------------------------------------------------------------------------------------
// Any list with an output frequency, an input frequency or offset, a latitude and a longitude: a frequency
// coordinator's CSV, a repeater directory export. FM repeaters on 2 m, 70 cm and GMRS are kept.
const RP_MAX = 4000;
function parseRepeaters(csvText) {
  let text = String(csvText).replace(/^\uFEFF/, "");
  if (/^\s*DATA_SPEC_VERSION/i.test(text)) text = text.slice(text.indexOf("\n") + 1);
  const rows = parseCsv(text), list = [];
  const keyOf = {}; if (rows.length) for (const k of Object.keys(rows[0])) keyOf[k.toLowerCase().replace(/\(.*?\)/g, "").replace(/[^a-z0-9]/g, "").replace(/mhz$/, "")] = k;   // "Frequency (MHz)" -> frequency
  const pick = (r, names) => { for (const n of names) { const k = keyOf[n]; if (k !== undefined && String(r[k]).trim() !== "") return String(r[k]).trim(); } return ""; };
  const inBand = x => (x >= 14400000 && x <= 14800000) || (x >= 42000000 && x <= 45000000) || (x >= 46255000 && x <= 46772500);   // 2 m, 70 cm, GMRS
  for (const r of rows) {
    const outMhz = parseFloat(pick(r, ["outputfreq", "outputfrequency", "downlinkfrequency", "output", "frequency", "freq", "rxfreq", "rxfrequency"]));
    if (!isFinite(outMhz)) continue;
    let inMhz = parseFloat(pick(r, ["inputfreq", "inputfrequency", "uplinkfrequency", "input", "txfreq", "txfrequency"]));
    if (!isFinite(inMhz)) {                          // no input column: a sign or a number of MHz as the offset
      const off = pick(r, ["offset", "duplex", "shift"]), std = outMhz < 300 ? 0.6 : 5, amt = Math.abs(parseFloat(pick(r, ["offsetmhz"]) || off)) || std;
      inMhz = /^\+/.test(off) ? outMhz + amt : /^-/.test(off) ? outMhz - amt : outMhz;
    }
    const lat = parseFloat(pick(r, ["latitude", "lat"])), lon = parseFloat(pick(r, ["longitude", "long", "lon", "lng"]));
    if (!(Math.abs(lat) <= 90) || !(Math.abs(lon) <= 180) || (lat === 0 && lon === 0)) continue;
    if (keyOf.fmwide !== undefined && r[keyOf.fmwide] !== "Y" && r[keyOf.fmnarrow] !== "Y") continue;      // digital only
    const f = Math.round(outMhz * 100000), tx = Math.round(inMhz * 100000);
    if (!inBand(f) || !inBand(tx)) continue;         // the radio transmits on 2 m, 70 cm and GMRS
    const tone = STD_TONES.indexOf(Math.round(parseFloat(pick(r, ["ctcssin", "uplinkctcss", "uplinktone", "pl", "tone", "ctcss"])) * 10)) + 1;
    const name = pick(r, ["call", "callsign"]).toUpperCase().replace(/[^A-Z0-9/]/g, "").slice(0, 6);
    list.push({ f, shift: tx - f, lat, lon, tone, name, place: pick(r, ["city", "location", "nearestcity", "landmark"]).slice(0, 24) });
  }
  if (!list.length) {
    const head = (rows[0] ? Object.keys(rows[0]) : []).join(" ").toLowerCase();
    if (/rtonefreq|ctonefreq|duplex/.test(head) && !/lat/.test(head)) throw new Error("That is a CHIRP export: it has no latitude and longitude, so the nearest repeaters cannot be worked out. Use a list that has positions (step 1), or load this file as channels in the channel editor.");
    throw new Error("No FM repeaters on 2 m, 70 cm or GMRS with a latitude and longitude were found in that file. The list needs latitude, longitude and frequency columns (step 1).");
  }
  return list;
}
const miles = (a, b) => { const c = Math.cos((a.lat + b.lat) / 2 * Math.PI / 180), dy = (a.lat - b.lat) * 69.05, dx = (a.lon - b.lon) * 69.17 * c; return Math.hypot(dx, dy); };
// The radio's list: the nearest RP_MAX to `near` (all of them if there are fewer), sorted by frequency ("RPXB").
function packRepeaters(list, near) {
  let keep = list.slice();
  if (near) keep.sort((a, b) => miles(a, near) - miles(b, near));
  const dropped = Math.max(0, keep.length - RP_MAX);
  keep = keep.slice(0, RP_MAX).sort((a, b) => a.f - b.f);
  const bytes = new Uint8Array(16 + keep.length * 24), dv = new DataView(bytes.buffer);
  bytes.set([0x52, 0x50, 0x58, 0x42]); dv.setUint32(4, keep.length, true);
  keep.forEach((e, i) => {
    const o = 16 + i * 24;
    dv.setUint32(o, e.f, true); dv.setInt32(o + 4, e.shift, true); dv.setInt32(o + 8, Math.round(e.lat * 600000), true); dv.setInt32(o + 12, Math.round(e.lon * 600000), true);
    bytes[o + 16] = e.tone;
    for (let j = 0; j < e.name.length; j++) bytes[o + 18 + j] = e.name.charCodeAt(j);
  });
  return { bytes, count: keep.length, dropped, vhf: keep.filter(e => e.f < 30000000).length };
}

// ---- satellites: passes from two-line element sets ------------------------------------------------------
const MU = 398600.4418, RE = 6378.137, J2 = 1.08262668e-3, TAU = 2 * Math.PI, D2R = Math.PI / 180;

function parseTle(l1, l2) {
  const yy = parseInt(l1.slice(18, 20), 10), day = parseFloat(l1.slice(20, 32));
  const year = yy < 57 ? 2000 + yy : 1900 + yy;
  const epoch = Date.UTC(year, 0, 1) / 1000 + (day - 1) * 86400;
  const ndot2 = parseFloat(l1.slice(33, 43)) * TAU / 86400 / 86400;         // rad/s^2 (already halved)
  const inc = parseFloat(l2.slice(8, 16)) * D2R, raan = parseFloat(l2.slice(17, 25)) * D2R;
  const ecc = parseFloat("0." + l2.slice(26, 33).trim()), argp = parseFloat(l2.slice(34, 42)) * D2R;
  const m0 = parseFloat(l2.slice(43, 51)) * D2R, n = parseFloat(l2.slice(52, 63)) * TAU / 86400;   // rad/s
  if (![epoch, inc, raan, ecc, argp, m0, n].every(isFinite) || n <= 0) throw new Error("That element set could not be read.");
  // the element set's mean motion -> the ellipse's size (as SGP4 does at the start)
  const k2 = J2 * RE * RE / 2, ci = Math.cos(inc), x = (3 * ci * ci - 1) / Math.pow(1 - ecc * ecc, 1.5);
  const a1 = Math.cbrt(MU / (n * n)), d1 = 1.5 * k2 * x / (a1 * a1);
  const a0 = a1 * (1 - d1 / 3 - d1 * d1 - 134 / 81 * d1 * d1 * d1), d0 = 1.5 * k2 * x / (a0 * a0);
  const nb = n / (1 + d0), a = a0 / (1 - d0), p = a * (1 - ecc * ecc), k = 1.5 * J2 * (RE / p) * (RE / p) * nb;
  return { epoch, ndot2, inc, raan, ecc, argp, m0, n, a,
           raanDot: -k * ci, argpDot: k * (2 - 2.5 * Math.sin(inc) * Math.sin(inc)), norad: parseInt(l2.slice(2, 7), 10) };
}
function gmst(unix) {                       // radians
  const d = unix / 86400 + 2440587.5 - 2451545.0;
  return (((280.46061837 + 360.98564736629 * d) % 360 + 360) % 360) * D2R;
}
function satEcef(s, unix) {                 // km, Earth-fixed
  const dt = unix - s.epoch;
  let M = s.m0 + s.n * dt + s.ndot2 * dt * dt, E;
  M = ((M % TAU) + TAU) % TAU; E = M;
  for (let i = 0; i < 8; i++) E -= (E - s.ecc * Math.sin(E) - M) / (1 - s.ecc * Math.cos(E));
  const nu = 2 * Math.atan2(Math.sqrt(1 + s.ecc) * Math.sin(E / 2), Math.sqrt(1 - s.ecc) * Math.cos(E / 2));
  const r = s.a * (1 - s.ecc * Math.cos(E)), u = s.argp + s.argpDot * dt + nu, O = s.raan + s.raanDot * dt;
  const cu = Math.cos(u), su = Math.sin(u), cO = Math.cos(O), sO = Math.sin(O), ci = Math.cos(s.inc), si = Math.sin(s.inc);
  const x = r * (cO * cu - sO * su * ci), y = r * (sO * cu + cO * su * ci), z = r * su * si, g = gmst(unix);
  return [x * Math.cos(g) + y * Math.sin(g), -x * Math.sin(g) + y * Math.cos(g), z];
}
function observer(latDeg, lonDeg, altM) {
  const lat = latDeg * D2R, lon = lonDeg * D2R, f = 1 / 298.257223563, e2 = f * (2 - f), h = (altM || 0) / 1000;
  const N = RE / Math.sqrt(1 - e2 * Math.sin(lat) * Math.sin(lat));
  return { lat, lon, p: [(N + h) * Math.cos(lat) * Math.cos(lon), (N + h) * Math.cos(lat) * Math.sin(lon), (N * (1 - e2) + h) * Math.sin(lat)] };
}
function look(s, ob, unix) {                // { az, el } in degrees, range in km
  const q = satEcef(s, unix), dx = q[0] - ob.p[0], dy = q[1] - ob.p[1], dz = q[2] - ob.p[2];
  const sl = Math.sin(ob.lat), cl = Math.cos(ob.lat), so = Math.sin(ob.lon), co = Math.cos(ob.lon);
  const e = -so * dx + co * dy, n = -sl * co * dx - sl * so * dy + cl * dz, up = cl * co * dx + cl * so * dy + sl * dz;
  const range = Math.sqrt(dx * dx + dy * dy + dz * dz);
  return { az: ((Math.atan2(e, n) / D2R) + 360) % 360, el: Math.asin(up / range) / D2R, range };
}
function findPasses(s, ob, from, days, minEl) {
  const out = [], end = from + days * 86400, el = t => look(s, ob, t).el;
  const cross = (a, b) => { for (let i = 0; i < 20; i++) { const m = (a + b) / 2; if ((el(a) > 0) === (el(m) > 0)) a = m; else b = m; } return (a + b) / 2; };
  let prev = el(from), rise = prev > 0 ? from : null;
  for (let t = from + 20; t <= end; t += 20) {
    const e = el(t);
    if (prev <= 0 && e > 0) rise = cross(t - 20, t);
    else if (prev > 0 && e <= 0 && rise !== null) {
      const set = cross(t - 20, t), dur = set - rise, p = { t: Math.round(rise), dur: Math.round(dur), az: [], el: [], rr: [], maxEl: 0 };
      for (let i = 0; i < 9; i++) {
        const ts = rise + dur * i / 8, l = look(s, ob, ts);
        p.az.push(l.az); p.el.push(Math.max(0, l.el));
        p.rr.push((look(s, ob, ts + 0.5).range - look(s, ob, ts - 0.5).range) * 1000);      // m/s
      }
      for (let ts = rise; ts <= set; ts += 5) p.maxEl = Math.max(p.maxEl, el(ts));
      if (p.maxEl >= minEl && dur >= 60 && dur < 65000) out.push(p);
      rise = null;
    }
    prev = e;
  }
  return out;
}
function parseTleText(text) {               // "name / line 1 / line 2" blocks or bare pairs -> { norad: [l1, l2] }
  const lines = text.split(/\r?\n/).map(l => l.trimEnd()).filter(l => l), out = {};
  for (let i = 0; i + 1 < lines.length; i++)
    if (lines[i].startsWith("1 ") && lines[i + 1].startsWith("2 ")) out[parseInt(lines[i + 1].slice(2, 7), 10)] = [lines[i], lines[i + 1]];
  return out;
}


const SAT_MAX = 16, PASS_MAX = 890;
// sats: [{ name, down, up (MHz, 0 = none), tone (Hz, 0 = none), tle: [l1, l2] }] -> the radio's table ("SAXB") and the pass list
function packSatellites(sats, latDeg, lonDeg, fromUnix, days, minEl) {
  const ob = observer(latDeg, lonDeg, 0), all = [];
  sats = sats.slice(0, SAT_MAX);
  sats.forEach((s, i) => { for (const p of findPasses(parseTle(s.tle[0], s.tle[1]), ob, fromUnix, days, minEl)) all.push(Object.assign(p, { sat: i })); });
  all.sort((a, b) => a.t - b.t);
  const passes = all.slice(0, PASS_MAX), out = new Uint8Array(400 + passes.length * 36), dv = new DataView(out.buffer);
  out.set([0x53, 0x41, 0x58, 0x42]);                 // "SAXB"
  dv.setUint32(4, Math.round(fromUnix), true); dv.setUint16(8, passes.length, true); dv.setUint16(10, sats.length, true);
  sats.forEach((s, i) => {
    const o = 16 + i * 24, name = String(s.name).replace(/[^\x20-\x7e]/g, "?").slice(0, 7);
    for (let j = 0; j < name.length; j++) out[o + j] = name.charCodeAt(j);
    dv.setUint32(o + 8, Math.round(s.down * 100000), true); dv.setUint32(o + 12, Math.round((s.up || 0) * 100000), true);
    out[o + 16] = s.tone ? STD_TONES.indexOf(Math.round(s.tone * 10)) + 1 : 0;
  });
  passes.forEach((p, i) => {
    const o = 400 + i * 36;
    dv.setUint32(o, p.t, true); dv.setUint16(o + 4, p.dur, true); out[o + 6] = p.sat; out[o + 7] = Math.min(90, Math.round(p.maxEl));
    for (let j = 0; j < 9; j++) {
      out[o + 8 + j] = Math.round(p.az[j] / 2) % 180;
      out[o + 17 + j] = Math.min(90, Math.round(p.el[j]));
      dv.setInt8(o + 26 + j, Math.max(-127, Math.min(127, Math.round(p.rr[j] / 60))));
    }
  });
  return { bytes: out, passes, total: all.length, last: passes.length ? passes[passes.length - 1].t : 0 };
}
// The text of one file inside a zip archive (the first whose name matches `want` and not `avoid`), without
// unpacking by hand.
async function zipText(buf, want, avoid) {
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength), td = new TextDecoder("utf-8");
  let end = -1;
  for (let i = buf.length - 22; i >= 0 && i >= buf.length - 66000; i--) if (dv.getUint32(i, true) === 0x06054b50) { end = i; break; }
  if (end < 0) throw new Error("That file is not a zip archive.");
  let p = dv.getUint32(end + 16, true);
  for (let k = dv.getUint16(end + 10, true); k > 0; k--) {
    if (p + 46 > buf.length || dv.getUint32(p, true) !== 0x02014b50) break;
    const method = dv.getUint16(p + 10, true), csize = dv.getUint32(p + 20, true), nl = dv.getUint16(p + 28, true), el = dv.getUint16(p + 30, true), cl = dv.getUint16(p + 32, true), lho = dv.getUint32(p + 42, true);
    const name = td.decode(buf.subarray(p + 46, p + 46 + nl));
    if (want.test(name) && !(avoid && avoid.test(name))) {
      const at = lho + 30 + dv.getUint16(lho + 26, true) + dv.getUint16(lho + 28, true), data = buf.subarray(at, at + csize);
      if (method === 0) return td.decode(data);
      if (method !== 8 || typeof DecompressionStream === "undefined") throw new Error("Can't unpack that zip here. Unpack it yourself and pick the CSV file inside.");
      const out = await new Response(new Blob([data]).stream().pipeThrough(new DecompressionStream("deflate-raw"))).arrayBuffer();
      return td.decode(new Uint8Array(out));
    }
    p += 46 + nl + el + cl;
  }
  throw new Error("No repeater list (a .csv file) was found inside that zip.");
}

root.WXLists = { parseCsv, parseRepeaters, packRepeaters, miles, parseTle, parseTleText, findPasses, observer, look, packSatellites, zipText, STD_TONES, RP_MAX, PASS_MAX };
})(typeof window !== "undefined" ? window : globalThis);
