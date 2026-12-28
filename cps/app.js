/* WaveX CPS for the UV-32: the pages. Preact, no build step. GPL-3.0, WaveX (wavexradio.com). */
(function () {
'use strict';
const h = preact.h, C = CPS, S = C.S, $ = (s, e) => (e || document).querySelector(s);
const cx = (...a) => a.filter(Boolean).join(' ');
const time = t => new Date(t).toLocaleString(undefined, { month: 'short', day: 'numeric', hour: 'numeric', minute: '2-digit' });
const mhz = f => { const s = f.toFixed(5); return s.endsWith('0') ? s.slice(0, -1) : s; };
const plural = (n, w) => n + ' ' + w + (n === 1 ? '' : 's');
const save = (name, data, type) => { const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([data], { type: type || 'application/octet-stream' })); a.download = name; document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000); };
const day = () => new Date().toISOString().slice(0, 10);
const SITE = 'https://wavexradio.com', BRANCH = 'wave-s32', REPO = 'https://github.com/RockIslander/wavex-uv32S';
const fetchT = (url, ms) => { const c = typeof AbortController !== 'undefined' ? new AbortController() : null, t = c ? setTimeout(() => c.abort(), ms || 5000) : 0; return fetch(url, c ? { signal: c.signal } : undefined).finally(() => clearTimeout(t)); };

// ---- small parts ------------------------------------------------------------------------------------------------
const P = { radio: 'M9 7V3M7 7h10a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1H7a1 1 0 0 1-1-1V8a1 1 0 0 1 1-1zM9 11h6M9 15h.01M12 15h.01M15 15h.01M9 18h.01M12 18h.01M15 18h.01', list: 'M8 6h12M8 12h12M8 18h12M4 6h.01M4 12h.01M4 18h.01', mast: 'M12 10v11M9 21h6M8 6a4 4 0 1 1 8 0M5.5 8a7 7 0 1 1 13 0', sat: 'M13 7l4 4-3 3-4-4zM10 4l3 3M17 11l3 3M8 14a4 4 0 0 0-4 6h6a4 4 0 0 0-2-6', brush: 'M12 3a9 9 0 1 0 0 18c1.500 0 2-1 1.500-2-.8-1.600.2-3 2-3H18a3 3 0 0 0 3-3c0-5.500-4-10-9-10zM7.500 11h.01M10 7.500h.01M14.500 7.500h.01', chip: 'M8 8h8v8H8zM5 5h14v14H5zM9 2v3M15 2v3M9 19v3M15 19v3M2 9h3M2 15h3M19 9h3M19 15h3', box: 'M4 4h16v5H4zM5 9v11h14V9M10 13h4', wave: 'M3 12h4l2-6 4 12 2-6h6', book: 'M4 19.500V5a2 2 0 0 1 2-2h13v16H6a2 2 0 0 0-2 2M6 21h13M9 7h6', up: 'M12 20V9M7 13l5-5 5 5M5 4h14', down: 'M12 4v11M7 10l5 5 5-5M5 20h14', plug: 'M9 3v5M15 3v5M7 8h10v3a5 5 0 0 1-10 0zM12 16v5', undo: 'M9 7L4 12l5 5M4 12h10a6 6 0 0 1 6 6', redo: 'M15 7l5 5-5 5M20 12H10a6 6 0 0 0-6 6', plus: 'M12 5v14M5 12h14', file: 'M7 3h7l5 5v13H7zM14 3v5h5', trash: 'M4 7h16M9 7V4h6v3M6 7l1 14h10l1-14', x: 'M6 6l12 12M18 6L6 18', ext: 'M14 4h6v6M20 4L10 14M18 14v5a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V7a1 1 0 0 1 1-1h5', pin: 'M12 3v3M12 18v3M3 12h3M18 12h3M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8z', play: 'M7 4l13 8-13 8z', copy: 'M9 9h11v11H9zM5 15H4V4h11v1', check: 'M4 12l5 5L20 6', link: 'M10 14a4 4 0 0 0 6 0l3-3a4 4 0 0 0-6-6l-1 1M14 10a4 4 0 0 0-6 0l-3 3a4 4 0 0 0 6 6l1-1' };
P.chirp = 'M4 7h16v10H4zM8 11h.01M12 11h.01M16 11h.01M10 14h.01M14 14h.01';
const Ic = (n, z) => h('svg', { 'aria-hidden': 'true', width: z || 18, height: z || 18, viewBox: '0 0 24 24', fill: 'none', stroke: 'currentColor', 'stroke-width': 1.8, 'stroke-linecap': 'round', 'stroke-linejoin': 'round' }, h('path', { d: P[n] }));
const Btn = (icon, text, onClick, o) => h('button', Object.assign({ type: 'button', class: cx('btn', o && o.pri && 'pri', o && o.sm && 'sm', o && o.red && 'red'), onClick, disabled: (o && o.off) || (S.busy && !(o && o.free)) }, o && o.attr), icon && Ic(icon, 16), text && h('span', null, text));
const Lnk = (icon, text, href, o) => h('a', Object.assign({ class: cx('btn', o && o.pri && 'pri'), href }, /^https?:/.test(href) ? { target: '_blank', rel: 'noopener' } : null, o && o.attr), icon && Ic(icon, 16), h('span', null, text));
const FileBtn = (icon, text, accept, f) => h('label', { class: cx('btn', S.busy && 'dis') }, Ic(icon, 16), h('span', null, text), h('input', { type: 'file', accept, class: 'vh', disabled: !!S.busy, onChange: async e => { const x = e.target.files[0]; e.target.value = ''; if (x) try { await f(x); } catch (er) { toast(er.message, 1); } } }));
const Card = (title, sub, ...kids) => h('section', { class: 'card' }, title && h('h2', null, title), sub && h('p', { class: 'sub' }, sub), ...kids);
const Row = (...k) => h('div', { class: 'row' }, ...k);
const Sel = (val, opts, set, o) => h('select', Object.assign({ value: String(val), onChange: e => set(e.target.value) }, o), opts.map(([v, l]) => h('option', { value: String(v), selected: String(v) === String(val) }, l)));
const Inp = (val, set, o) => h('input', Object.assign({ value: val, onChange: e => set(e.target.value) }, o));
const Fld = (label, el, hint) => h('label', { class: 'fld' }, h('span', null, label), el, hint && h('small', null, hint));
const H = (title, sub) => h('header', { class: 'ph' }, h('h1', { tabindex: -1 }, title), h('p', null, sub));
let note = null, noteT = 0;
function toast(t, bad, act) { note = { t, bad, act }; clearTimeout(noteT); noteT = setTimeout(() => { note = null; draw(); }, bad ? 9000 : 6000); draw(); }
let dlg = null;                                       // one question at a time: a dialog of the page's own
const ask = (title, text, yes, o) => new Promise(ok => { dlg = Object.assign({ title, text, yes, done: v => { dlg = null; draw(); ok(v); } }, o); draw(); const b = $('.dlg .pri') || $('.dlg button'); if (b) b.focus(); });

// ---- the page's own state ------------------------------------------------------------------------------------------
const U = { tab: 'channels', q: '', zf: '', sel: new Set(), cur: -1, shown: 120, via: 'cable', pick: null, imp: null, near: null, sats: null, tle: '', view: 'home', log: null, copies: null, work: null, liveDirty: false, fwKey: '', fwFile: null, fwMode: 'git', fwBusy: false, fwProg: 0, fwStatus: '', fwErr: '', fwDone: '', fwLog: [], fwCache: {} };
try { if (localStorage.getItem('wx-via') === 'bt' && navigator.bluetooth) U.via = 'bt'; } catch (e) {}
try { const l = JSON.parse(localStorage.getItem('wx-loc') || 'null'); if (l && isFinite(l.lat) && isFinite(l.lon)) U.loc = l; } catch (e) {}
const canCable = 'serial' in navigator, canBt = 'bluetooth' in navigator; if (!canCable && canBt) U.via = 'bt';
const setLoc = (lat, lon) => { U.loc = { lat: Math.round(lat * 1e4) / 1e4, lon: Math.round(lon * 1e4) / 1e4 }; try { localStorage.setItem('wx-loc', JSON.stringify(U.loc)); } catch (e) {} draw(); };
const zname = i => S.doc.zones[i - 1] || 'Zone ' + i;
const usedZones = () => S.doc.zones.map((z, i) => i + 1).filter(i => S.doc.zones[i - 1] || S.doc.channels.some(c => c.z === i));
const dirty = () => C.changed();
async function doRead(withPic) {
  if (dirty().length && !await ask('Read the radio again?', 'The changes on this page that you have not written are replaced by what the radio has. Save the project first if you want to keep them.', 'Read the radio')) return;
  const first = !S.read; if (await C.read(U.via, withPic)) { U.sel = new Set(); U.cur = -1; U.sats = null; if (first && page() === 'Radio') toast('Read. Everything on this page is what the radio has.'); }
  else if (S.msg) toast(S.msg.t, S.msg.bad);
}
async function doWrite(keys, from) {
  const bad = keys.includes('channels') && !from && S.doc.channels.filter(c => C.problems(c).length).length;
  if (bad) { U.tab = 'problems'; location.hash = '#Codeplug'; toast(plural(bad, 'channel') + ' must be fixed first.', 1); return; }
  if (keys.includes('studio') && !from && S.doc.studio) { try { C.pack('studio', S.doc); } catch (e) { toast(e.message, 1); return; } if (!C.readable(S.doc.studio)) { toast('Studio: Text and Background are too close to read on the radio. Change one of them first.', 1); return; } }
  if (keys.includes('channels') && !from && !S.doc.channels.length && !await ask('Take the channel list off?', 'There are no channels on this page. The radio then goes back to the list built into its firmware.', 'Take it off')) return;
  if (keys.includes('channels') && !from && !S.read && !await ask('Replace the radio\'s channels?', 'The radio was not read first. The ' + S.doc.channels.length + ' channels of this page replace every channel it has now. A copy of them is kept under Backups & undo.', 'Replace them')) return;
  const ok = await C.write(U.via, keys, other => ask('The radio was changed since it was read', 'Different now on the radio: ' + other.join(', ').toLowerCase() + '. If you go on, this page replaces it. A copy of what the radio has is kept under Backups & undo.', 'Write anyway'), from);
  U.copies = null; toast(S.msg ? S.msg.t : 'Nothing was written.', S.msg && S.msg.bad); if (ok) U.pick = null;
}

// ---- frame -----------------------------------------------------------------------------------------------------------
const NAV = [['Radio', 'radio', 'Your radio'], ['Codeplug', 'list', 'Codeplug'], ['Repeaters', 'mast', 'Repeaters'], ['Satellites', 'sat', 'Satellites'], ['Studio', 'brush', 'Studio'], ['Firmware', 'chip', 'Firmware'], ['Backups', 'box', 'Backups & undo'], ['Live', 'wave', 'Live tools'], ['Guide', 'book', 'How to use'], ['Chirp', 'chirp', 'Use CHIRP']];
const page = () => { const n = decodeURIComponent(location.hash.replace(/^#\/?/, '')).split('?')[0]; return PAGES[n] ? n : 'Radio'; };
function Side() {
  const p = page(), n = dirty().length, r = S.read;
  return h('aside', { class: 'side' },
    h('a', { class: 'brand', href: '#Radio' }, h('img', { src: 'assets/favicon.svg', alt: '', width: 34, height: 34 }), h('span', null, h('b', null, 'WaveX CPS'), h('small', null, 'Baofeng UV-32 · offline'))),
    h('nav', { 'aria-label': 'Sections' }, NAV.map(([k, i, t]) => h('a', { href: '#' + k, class: cx(p === k && 'on', k === 'Guide' && 'gap'), 'aria-current': p === k ? 'page' : null }, Ic(i), h('span', null, t), k === 'Codeplug' && S.doc.channels.length ? h('em', null, S.doc.channels.length) : null))),
    h('div', { class: 'conn' },
      h('a', { class: cx('btn', 'pri', 'wide', !n && 'dis0'), href: '#Write' }, Ic('up', 16), h('span', null, n ? 'Write ' + plural(n, 'change') : 'Write to radio')),
      h('div', { class: 'state' }, h('b', null, h('i', { class: cx('dot', S.busy ? 'busy' : r ? 'ok' : '') }), S.busy ? 'Talking to the radio' : r ? 'Radio read' : 'Not read yet'),
        S.busy ? h('p', { role: 'status' }, S.busy) : r ? h('p', null, 'WaveX ' + r.ver, h('br'), time(r.at) + (r.via === 'bt' ? ', Bluetooth' : ', cable')) : h('p', null, 'Connect to read your radio.'),
        S.prog != null && h('div', { class: 'bar' }, h('i', { style: { width: Math.round(S.prog * 100) + '%' } })),
        Btn(r ? 'down' : 'plug', r ? 'Read again' : 'Read the radio', () => doRead(), { sm: 1 })),
      h('a', { class: 'old', href: '../index.html' }, Ic('chip', 14), 'Branch flasher (cable)')));
}
const Via = () => h('div', { class: 'seg', role: 'group', 'aria-label': 'Connect by' }, [['cable', 'Cable', canCable], ['bt', 'Bluetooth', canBt]].map(([k, t, can]) => h('button', { type: 'button', class: U.via === k ? 'on' : '', 'aria-pressed': U.via === k, disabled: !can || !!S.busy, onClick: () => { U.via = k; try { localStorage.setItem('wx-via', k); } catch (e) {} draw(); } }, t)));

// ---- Your radio --------------------------------------------------------------------------------------------------------
function Radio() {
  const r = S.read, d = S.doc, sx = C.satellitesFrom(d.sax), tile = (k, icon, big, t, sub) => h('a', { class: 'tile', href: '#' + k }, h('span', { class: 'ti' }, Ic(icon, 20)), h('b', null, big), h('span', null, t), h('small', null, sub));
  return [H('Your radio', r ? 'WaveX ' + r.ver + ', read ' + time(r.at) + '.' : 'Everything on your UV-32 in one place: channels, repeaters, satellites, look and sound.'),
    !r && h('section', { class: 'card hero' }, h('div', null, h('h2', null, 'Connect your radio'), h('ol', { class: 'steps' },
        h('li', null, h('b', null, 'Turn the radio on'), h('span', null, 'Leave it on its home screen (press Back). It needs WaveX 9.0 or newer.')),
        U.via === 'bt' ? h('li', null, h('b', null, 'Turn Bluetooth on at the radio'), h('span', null, 'Settings, first row. Keep the radio close.')) : h('li', null, h('b', null, 'Plug in the programming cable'), h('span', null, 'Push it all the way in. Close CHIRP and other pages that use it.')),
        h('li', null, h('b', null, 'Press Read the radio'), h('span', null, U.via === 'bt' ? 'Pick the radio in the list (often UV-32).' : 'Pick the cable once: it is often called USB Serial or CH340.'))),
      Row(Via(), Btn('plug', S.busy ? 'Reading…' : 'Read the radio', () => doRead(), { pri: 1, off: !canCable && !canBt })),
      !canCable && h('p', { class: 'warn' }, canBt ? 'This browser has no cable access: Bluetooth works. For the cable use Chrome or Edge on a computer.' : 'This browser can\'t reach a radio. Open this page in Chrome or Edge on a computer (or Chrome on Android, by Bluetooth).'),
      S.busy && h('p', { class: 'status', role: 'status' }, S.busy), S.prog != null && h('div', { class: 'bar big' }, h('i', { style: { width: Math.round(S.prog * 100) + '%' } })), S.msg && S.msg.bad && !S.busy && h('p', { class: 'warn', role: 'alert' }, S.msg.t)),
      h('img', { src: 'assets/radio.webp', alt: 'Baofeng UV-32', class: 'rad' })),
    U.work && !r && Card('Carry on where you stopped', 'This browser kept your work from ' + time(U.work.at) + ': ' + plural(U.work.doc.channels.length, 'channel') + '.', Row(Btn('file', 'Open it', () => { S.doc = C.docIn(U.work.doc); S.base = C.doc0(); S.undo = []; S.redo = []; U.work = null; C.tell(); location.hash = '#Codeplug'; }), Btn('x', 'No, thanks', () => { U.work = null; draw(); }))),
    U.old && !r && !U.work && Card('Your list from the old channel editor', 'This browser has ' + plural(U.old.channels.length, 'channel') + ' you made there' + (U.old.name ? ' (' + U.old.name + ')' : '') + '.', Row(Btn('file', 'Open it here', () => { const o = U.old; C.edit('Open the old list', d => { d.channels = o.channels; d.zones = o.zones; }); U.old = null; location.hash = '#Codeplug'; draw(); }), Btn('x', 'No, thanks', () => { U.old = null; draw(); }))),
    r && h('div', { class: 'tiles' }, tile('Codeplug', 'list', d.channels.length, 'Channels', r.builtin && !dirty().includes('channels') ? 'the list built into the firmware' : plural(usedZones().length, 'zone')), tile('Repeaters', 'mast', C.repeatersFrom(d.rpt).length, 'Repeaters', d.rpt ? 'the radio shows the nearest by GPS' : 'none yet'), tile('Satellites', 'sat', sx ? sx.passes.filter(p => p.t + p.dur > Date.now() / 1000).length : 0, 'Passes to come', sx ? plural(sx.sats.length, 'satellite') : 'none yet'), tile('Studio', 'brush', d.studio ? (d.studio.palOn ? 'Yours' : 'WaveX') : 'WaveX', 'Look and sound', d.studio && d.studio.call ? d.studio.call : 'picture, colours, sounds')),
    h('div', { class: 'grid' },
      Card('Start from a file', 'Open a project you saved here, or bring in a CHIRP or repeater list.', Row(FileBtn('file', 'Open a project', '.json', openProject), FileBtn('up', 'Import CSV / CHIRP', '.csv,text/csv', importCsv))),
      Card('Backup', 'What the radio had is kept in this browser before every write. You can also save the whole memory chip to a file.', Row(Lnk('box', 'Backups & undo', '#Backups'), Btn('down', 'Save the whole chip', wholeChip))),
      Card('Use CHIRP', 'WaveX has its own CHIRP driver: read and write your channels and zones right from CHIRP.', Row(Lnk('chirp', 'Step by step', '#Chirp'), Lnk('down', 'The driver', DRV, { attr: { download: 'wavex_uv32.py' } }))),
      Card('Take something off', 'Goes back to what the firmware has. A copy is kept first.', Row(Sel(U.rm || 'studio', [['studio', 'Studio: look, sounds, picture'], ['repeaters', 'Repeater list'], ['sats', 'Satellites'], ['channels', 'Channel list (built-in one back)']], v => { U.rm = v; draw(); }, { 'aria-label': 'What to take off' }), Btn('trash', 'Take off', takeOff))),
      r && Card('About this radio', null, h('dl', { class: 'kv' }, [['Firmware', 'WaveX ' + r.ver], r.chip && ['Memory chip', r.chip], ['Channels', r.builtin ? 'built into the firmware' : 'your own list'], ['Read by', r.via === 'bt' ? 'Bluetooth' : 'cable']].filter(Boolean).map(([a, b]) => [h('dt', null, a), h('dd', null, b)])), Row(Lnk('ext', 'Radio check', SITE + '/uv32/check'))))];
}
const DRV = '../chirp/wavex_uv32.py';
async function takeOff() {
  const k = U.rm || 'studio', keys = k === 'studio' ? ['studio', 'pic'] : [k], s = C.SECTIONS.find(x => x.k === k);
  if (!await ask('Take ' + s.what + ' off the radio?', 'A copy is kept under Backups & undo, so you can put it back.', 'Take it off')) return;
  await doWrite(k === 'studio' ? ['studio'] : keys, k === 'studio' ? { studio: null } : { [k]: null });
}
async function wholeChip() { const b = await C.fullBackup(U.via); if (b) save('wavex-uv32-memory-' + day() + '.bin', b); toast(S.msg.t, S.msg.bad); }
async function openProject(f) {
  const o = JSON.parse(await f.text().catch(() => '')); if (!o || o.app !== 'wavex-uv32-cps') throw new Error('That is not a UV-32 project saved by this page.');
  const d = C.docIn(o.doc); C.edit('Open ' + f.name, x => { Object.assign(x, d); }); U.sel = new Set(); U.cur = -1; toast('Opened ' + f.name + ': ' + plural(d.channels.length, 'channel') + '. Write to radio when you are ready.'); location.hash = '#Codeplug';
}
const saveProject = () => save('wavex-uv32-project-' + day() + '.json', JSON.stringify({ app: 'wavex-uv32-cps', v: 1, saved: new Date().toISOString(), doc: C.docOut(S.doc) }), 'application/json');
async function importCsv(f) { let list; try { list = C.csvChannels(await f.text()); } catch (e) { throw new Error(e.message); } U.imp = { name: f.name, list, how: S.doc.channels.length ? 'add' : 'replace', z: 0 }; location.hash = '#Codeplug'; U.tab = 'channels'; draw(); }

// ---- Codeplug -------------------------------------------------------------------------------------------------------------
const TABS = [['channels', 'Channels'], ['zones', 'Zones'], ['problems', 'Problems']];
const toneText = c => { const a = c.t === 'Tone' ? c.tv : c.t === 'DTCS' ? 'D' + c.tv + (c.di ? 'I' : 'N') : '', b = c.rt === 'Tone' ? c.rv : c.rt === 'DTCS' ? 'D' + c.rv + (c.ri ? 'I' : 'N') : ''; return !a && !b ? '—' : a === b ? a + ' both' : b ? (a || 'none') + ' / ' + b : a; };
const txText = c => c.d === 'off' ? 'Listen only' : c.d ? (c.d === '+' ? '+' : '−') + c.o.toFixed(3).replace(/0$/, '') : 'Simplex';
const shownList = () => { const q = U.q.trim().toLowerCase(); return S.doc.channels.map((c, i) => [c, i]).filter(([c]) => (U.zf === '' || (c.z || 0) === +U.zf) && (!q || c.n.toLowerCase().includes(q) || c.f.toFixed(5).includes(q) || C.MODES[c.m].toLowerCase() === q)); };
const setCh = (i, label, f) => C.edit(label, d => { f(d.channels[i]); });
const picked = () => [...U.sel].filter(i => i < S.doc.channels.length).sort((a, b) => a - b);
function remove(ix) { const s = new Set(ix); C.edit('Delete ' + plural(ix.length, 'channel'), d => { d.channels = d.channels.filter((_, i) => !s.has(i)); }); U.sel = new Set(); U.cur = -1; toast(plural(ix.length, 'channel') + ' deleted.', 0, ['Undo', C.undo]); }
function addChannels(list, label) { const room = C.MAX - S.doc.channels.length; if (!room) { toast('The radio holds ' + C.MAX + ' channels: this list is full.', 1); return 0; } const l = list.slice(0, room); C.edit(label, d => { d.channels.push(...l.map(c => Object.assign({}, c))); }); return l.length; }
function newChannel() { const last = S.doc.channels[U.cur] || null, c = C.mk('NEW', last ? last.f : 146.52, { z: +U.zf || 0 }); if (addChannels([c], 'New channel')) { U.q = ''; U.cur = S.doc.channels.length - 1; U.shown = Math.max(U.shown, S.doc.channels.length); U.tab = 'channels'; draw(); const e = $('.det input'); if (e) { e.focus(); e.select(); } } }
function move(i, by) { const j = i + by; if (j < 0 || j >= S.doc.channels.length) return; C.edit('Move channel', d => { [d.channels[i], d.channels[j]] = [d.channels[j], d.channels[i]]; }); U.cur = j; U.sel = new Set(); draw(); }
function Codeplug() {
  const bad = S.doc.channels.filter(c => C.problems(c).length).length, cnt = { channels: S.doc.channels.length, zones: usedZones().length, problems: bad }, nd = dirty().filter(k => k === 'channels' || k === 'zones').length;
  return [H('Codeplug', S.read ? (S.read.builtin && !nd ? 'These are the channels built into the firmware. Change what you like: they become your own list.' : 'Read from WaveX ' + S.read.ver + ' at ' + time(S.read.at) + '. Change what you like, then Write to radio.') : 'Nothing read yet. You can also start a list here, or import one, and write it later.'),
    h('div', { class: 'tools' }, Btn('down', S.read ? 'Read again' : 'Read the radio', () => doRead()), Lnk('up', 'Write to radio', '#Write', { pri: 1 }), h('i', { class: 'sep' }), Btn('undo', 'Undo', C.undo, { off: !S.undo.length, attr: { title: S.undo.length ? 'Undo: ' + S.undo[S.undo.length - 1].label : 'Nothing to undo' } }), Btn('redo', 'Redo', C.redo, { off: !S.redo.length }), h('i', { class: 'sep' }), FileBtn('up', 'Import CSV / CHIRP', '.csv,text/csv', importCsv), Btn('down', 'CHIRP CSV', () => save('wavex-uv32-channels-' + day() + '.csv', C.chirpCsv(S.doc.channels), 'text/csv'), { off: !S.doc.channels.length || !!bad }), Btn('file', 'Save project', saveProject), FileBtn('file', 'Open project', '.json', openProject)),
    U.imp && ImportBox(),
    h('div', { class: 'tabs', role: 'tablist' }, TABS.map(([k, t]) => h('button', { type: 'button', role: 'tab', 'aria-selected': U.tab === k, class: U.tab === k ? 'on' : '', onClick: () => { U.tab = k; draw(); } }, t, h('em', { class: k === 'problems' && bad ? 'bad' : '' }, cnt[k])))),
    U.tab === 'channels' ? ChannelsTab() : U.tab === 'zones' ? ZonesTab() : ProblemsTab()];
}
function ImportBox() {
  const i = U.imp, n = i.list.length, bad = i.list.filter(c => C.problems(c).length).length;
  return h('section', { class: 'card imp' }, h('h2', null, plural(n, 'channel') + ' in ' + i.name), h('p', { class: 'sub' }, i.list.slice(0, 6).map(c => (c.n || 'no name') + ' ' + mhz(c.f)).join(' · ') + (n > 6 ? ' …' : '') + (bad ? '. ' + plural(bad, 'channel') + ' will need a look (Problems tab).' : '')),
    Row(Sel(i.how, [['add', 'Add to the list'], ['replace', 'Replace the list']], v => { i.how = v; draw(); }, { 'aria-label': 'How' }), Sel(i.z, [[0, 'Zones as in the file']].concat(S.doc.zones.map((_, k) => [k + 1, 'All into ' + zname(k + 1)])), v => { i.z = +v; draw(); }, { 'aria-label': 'Zone' }),
      Btn('check', 'Import', () => { const l = i.list.map(c => i.z ? Object.assign({}, c, { z: i.z }) : c); let k = 0; if (i.how === 'replace') { k = Math.min(l.length, C.MAX); C.edit('Import ' + i.name, d => { d.channels = l.slice(0, C.MAX); }); } else k = addChannels(l, 'Import ' + i.name); U.imp = null; U.sel = new Set(); U.cur = -1; toast(plural(k, 'channel') + ' imported.' + (k < n ? ' ' + (n - k) + ' did not fit: the radio holds ' + C.MAX + '.' : ''), k < n, ['Undo', C.undo]); }, { pri: 1 }), Btn('x', 'Cancel', () => { U.imp = null; draw(); })));
}
function ChannelsTab() {
  const l = shownList(), vis = l.slice(0, U.shown), sel = picked(), all = l.length && l.every(([, i]) => U.sel.has(i));
  const pick = (i, e) => { if (e.shiftKey && U.cur >= 0) { const a = Math.min(i, U.cur), b = Math.max(i, U.cur); l.forEach(([, k]) => { if (k >= a && k <= b) U.sel.add(k); }); } U.cur = i; draw(); };
  return h('div', { class: 'two' }, h('div', { class: 'main' },
    h('div', { class: 'row filt' }, h('input', { type: 'search', placeholder: 'Find by name, MHz or mode', value: U.q, 'aria-label': 'Find', onInput: e => { U.q = e.target.value; U.shown = 120; draw(); } }), Sel(U.zf, [['', 'All channels (' + S.doc.channels.length + ')']].concat(S.doc.zones.map((_, k) => [k + 1, zname(k + 1) + ' (' + S.doc.channels.filter(c => c.z === k + 1).length + ')'])).concat([['0', 'In no zone (' + S.doc.channels.filter(c => !c.z).length + ')']]), v => { U.zf = v; U.sel = new Set(); U.shown = 120; draw(); }, { 'aria-label': 'Zone' }), Btn('plus', 'New channel', newChannel),
      h('details', { class: 'menu' }, h('summary', { class: 'btn' }, Ic('plus', 16), h('span', null, 'Ready-made')), h('div', null, Object.keys(C.SETS).map(k => h('button', { type: 'button', onClick: e => { e.target.closest('details').open = false; const n = addChannels(C.SETS[k].map(c => Object.assign({}, c, { z: +U.zf || 0 })), 'Add ' + k); if (n) toast(plural(n, 'channel') + ' added at the end.', 0, ['Undo', C.undo]); } }, k))))),
    sel.length > 0 && Bulk(sel),
    h('div', { class: 'tw' }, h('table', { class: 'tb ch' }, h('thead', null, h('tr', null, h('th', { class: 'ck' }, h('input', { type: 'checkbox', checked: !!all, 'aria-label': 'Pick all shown', onChange: () => { if (all) U.sel = new Set(); else l.forEach(([, i]) => U.sel.add(i)); draw(); } })), h('th', { class: 'nr' }, '#'), h('th', null, 'Name'), h('th', null, 'MHz'), h('th', { class: 'c2' }, 'Mode'), h('th', { class: 'c1' }, 'Transmit'), h('th', { class: 'c1' }, 'Tone'), h('th', { class: 'c3' }, 'Power'), h('th', { class: 'c2' }, 'Zone'))),
      h('tbody', null, vis.map(([c, i]) => h('tr', { key: i, class: cx(U.cur === i && 'cur', C.problems(c).length && 'bad'), onClick: e => { if (e.target.closest('.ck')) return; pick(i, e); } }, h('td', { class: 'ck' }, h('input', { type: 'checkbox', checked: U.sel.has(i), 'aria-label': 'Pick channel ' + (i + 1), onChange: () => { U.sel.has(i) ? U.sel.delete(i) : U.sel.add(i); draw(); } })), h('td', { class: 'nr' }, i + 1), h('td', null, h('button', { type: 'button', class: 'nm', onClick: e => { e.stopPropagation(); pick(i, e); } }, c.n || 'no name'), c.s ? h('i', { class: 'tag', title: 'The scan skips it' }, 'skip') : null), h('td', { class: 'mono' }, mhz(c.f)), h('td', { class: 'c2' }, h('i', { class: 'md m' + c.m }, C.MODES[c.m])), h('td', { class: 'c1' }, txText(c)), h('td', { class: 'c1' }, toneText(c)), h('td', { class: 'c3' }, c.p ? C.POWERS[c.p] : '—'), h('td', { class: 'c2' }, c.z ? zname(c.z) : '—'))),
        !l.length && h('tr', null, h('td', { colspan: 9, class: 'empty' }, S.doc.channels.length ? 'No channel fits that.' : 'No channels yet. Read the radio, import a file, or add one.'))))),
    l.length > vis.length && Row(Btn('down', 'Show ' + Math.min(200, l.length - vis.length) + ' more of ' + l.length, () => { U.shown += 200; draw(); }))),
    h('aside', { class: 'det' }, Details()));
}
function Bulk(sel) {
  const all = (label, f) => { C.edit(label + ' of ' + plural(sel.length, 'channel'), d => { sel.forEach(i => f(d.channels[i])); }); };
  return h('div', { class: 'bulk' }, h('b', null, sel.length + ' picked'), Sel('', [['', 'Move to zone…'], [0, 'No zone']].concat(S.doc.zones.map((_, k) => [k + 1, zname(k + 1)])), v => { if (v !== '') { all('Zone', c => { c.z = +v; }); U.sel = new Set(); draw(); } }, { 'aria-label': 'Move to zone' }), Sel('', [['', 'Power…']].concat(C.POWERS.map((p, i) => [i, p])), v => { if (v !== '') all('Power', c => { c.p = +v; }); }, { 'aria-label': 'Power' }), Sel('', [['', 'Mode…']].concat(C.MODES.slice(0, 4).map((p, i) => [i, p])), v => { if (v !== '') all('Mode', c => { c.m = +v; }); }, { 'aria-label': 'Mode' }), Sel('', [['', 'Scan…'], [0, 'Scan them'], [1, 'Skip them']], v => { if (v !== '') all('Scan', c => { c.s = +v; }); }, { 'aria-label': 'Scan' }),
    Btn('list', 'Sort by MHz', () => { C.edit('Sort', d => { const x = sel.map(i => d.channels[i]).sort((a, b) => a.f - b.f); sel.forEach((i, k) => { d.channels[i] = x[k]; }); }); }, { sm: 1 }), Btn('trash', 'Delete', () => remove(sel), { sm: 1, red: 1 }), Btn('x', '', () => { U.sel = new Set(); draw(); }, { sm: 1, attr: { 'aria-label': 'Pick none' } }));
}
function Details() {
  const i = U.cur, c = S.doc.channels[i]; if (!c) return Card('Channel', 'Click a channel in the list to change it. Hold Shift and click to pick a row of them.');
  const p = C.problems(c), up = (label, f) => setCh(i, label, f), tones = C.TONES.map(t => [t.toFixed(1), t.toFixed(1)]), codes = C.DCS.map(d => [d, 'D' + d]);
  const kind = c.t === 'Tone' && c.rt === 'Tone' && c.rv === c.tv ? 'TSQL' : c.t;
  return h('section', { class: 'card', key: i }, h('div', { class: 'dh' }, h('h2', null, 'Channel ' + (i + 1)), h('span', null, Btn('', '↑', () => move(i, -1), { sm: 1, off: i === 0, attr: { 'aria-label': 'Move up' } }), Btn('', '↓', () => move(i, 1), { sm: 1, off: i === S.doc.channels.length - 1, attr: { 'aria-label': 'Move down' } }), Btn('copy', '', () => { C.edit('Copy channel', d => { if (d.channels.length >= C.MAX) return false; d.channels.splice(i + 1, 0, Object.assign({}, d.channels[i])); }); U.cur = i + 1; draw(); }, { sm: 1, attr: { 'aria-label': 'Copy', title: 'Copy' } }), Btn('trash', '', () => remove([i]), { sm: 1, red: 1, attr: { 'aria-label': 'Delete', title: 'Delete' } }))),
    p.length > 0 && h('ul', { class: 'probs' }, p.map(x => h('li', null, x))),
    Fld('Name', Inp(c.n, v => up('Name', x => { x.n = C.clean(v, 11); }), { maxlength: 11 })),
    Fld('Frequency (MHz)', Inp(mhz(c.f), v => up('Frequency', x => { x.f = C.r5(C.num(v)) || 0; }), { inputmode: 'decimal' })),
    h('div', { class: 'f2' }, Fld('Transmit', Sel(c.d, [['', 'Same frequency'], ['+', 'Above (+)'], ['-', 'Below (−)'], ['off', 'Listen only']], v => up('Transmit', x => { x.d = v; if ((v === '+' || v === '-') && !x.o) x.o = x.f >= 400 ? 5 : x.f >= 220 ? 1.6 : 0.6; }))), (c.d === '+' || c.d === '-') && Fld('Offset (MHz)', Inp(c.o, v => up('Offset', x => { x.o = Math.abs(C.r5(C.num(v))) || 0; }), { inputmode: 'decimal' }), 'Sends on ' + mhz(c.d === '+' ? c.f + c.o : c.f - c.o))),
    h('div', { class: 'f2' }, Fld('Tone sent', Sel(kind, [['', 'None'], ['Tone', 'CTCSS'], ['TSQL', 'CTCSS both ways'], ['DTCS', 'DCS']], v => up('Tone', x => { const was = x.t === 'Tone' ? x.tv : ''; x.t = v === 'TSQL' ? 'Tone' : v; x.tv = x.t === 'Tone' ? was || '100.0' : x.t === 'DTCS' ? (x.rt === 'DTCS' ? x.rv : '023') : ''; if (v === 'TSQL') { x.rt = 'Tone'; x.rv = x.tv; } else if (x.rt === 'Tone' && kind === 'TSQL') { x.rt = 'none'; x.rv = ''; } if (x.t !== 'DTCS') delete x.di; }))), c.t && Fld(c.t === 'Tone' ? 'Tone (Hz)' : 'Code', Sel(c.tv, c.t === 'Tone' ? tones : codes, v => up('Tone', x => { if (kind === 'TSQL' || (x.t === 'DTCS' && x.rt === 'DTCS')) x.rv = v; x.tv = v; })))),
    h('div', { class: 'f2' }, Fld('Listens for', Sel(c.rt || '', [['', "The radio's Ch squelch"], ['none', 'Anything (open)'], ['Tone', 'CTCSS'], ['DTCS', 'DCS']], v => up('Receive tone', x => { if (!v) { delete x.rt; delete x.rv; delete x.ri; return; } x.rt = v; x.rv = v === 'Tone' ? (x.t === 'Tone' ? x.tv : '100.0') : v === 'DTCS' ? (x.t === 'DTCS' ? x.tv : '023') : ''; if (v !== 'DTCS') delete x.ri; }))), (c.rt === 'Tone' || c.rt === 'DTCS') && Fld(c.rt === 'Tone' ? 'Tone (Hz)' : 'Code', Sel(c.rv, c.rt === 'Tone' ? tones : codes, v => up('Receive tone', x => { x.rv = v; if (x.rt === 'DTCS' && x.t === 'DTCS') x.tv = v; })))),
    (c.t === 'DTCS' || c.rt === 'DTCS') && h('div', { class: 'cks' }, c.t === 'DTCS' && h('label', null, h('input', { type: 'checkbox', checked: !!c.di, onChange: e => up('Code sent inverted', x => { if (e.target.checked) x.di = 1; else delete x.di; }) }), 'Send the code inverted'), c.rt === 'DTCS' && h('label', null, h('input', { type: 'checkbox', checked: !!c.ri, onChange: e => up('Code received inverted', x => { if (e.target.checked) x.ri = 1; else delete x.ri; }) }), 'Listen for it inverted')),
    h('div', { class: 'f2' }, Fld('Mode', Sel(c.m, C.MODES.slice(0, c.m === 4 ? 5 : 4).map((m, k) => [k, k ? m : "Auto"]), v => up('Mode', x => { x.m = +v; }))), Fld('Power', Sel(c.p, C.POWERS.map((m, k) => [k, m]), v => up('Power', x => { x.p = +v; })))),
    Fld('Zone', Sel(c.z || 0, [[0, 'No zone']].concat(S.doc.zones.map((_, k) => [k + 1, zname(k + 1)])), v => up('Zone', x => { x.z = +v; }))),
    h('div', { class: 'cks' }, h('label', null, h('input', { type: 'checkbox', checked: !c.s, onChange: e => up('Scan', x => { x.s = e.target.checked ? 0 : 1; }) }), 'The scan stops here')));
}
const ZonesTab = () => Card('Zones', 'Up to 15 zones, each channel in one of them. Zones without channels don\'t show on the radio.', h('div', { class: 'zg' }, S.doc.zones.map((z, i) => { const n = S.doc.channels.filter(c => c.z === i + 1).length; return h('div', { class: 'zc', key: i }, h('b', null, i + 1), Inp(z, v => C.edit('Zone name', d => { d.zones[i] = C.clean(v, 11); }), { maxlength: 11, placeholder: 'Zone ' + (i + 1), 'aria-label': 'Name of zone ' + (i + 1) }), h('button', { type: 'button', class: 'lnk', onClick: () => { U.zf = String(i + 1); U.tab = 'channels'; draw(); } }, plural(n, 'channel'))); })));
function ProblemsTab() {
  const l = S.doc.channels.map((c, i) => [c, i, C.problems(c)]).filter(x => x[2].length), seen = new Map(), dup = []; S.doc.channels.forEach((c, i) => { const k = [c.f, c.d, c.o, c.tv, c.rv].join(); if (seen.has(k)) dup.push([c, i, seen.get(k)]); else seen.set(k, i); });
  const go = i => { U.cur = i; U.tab = 'channels'; U.zf = ''; U.q = ''; U.shown = Math.max(U.shown, i + 20); draw(); const e = $('tr.cur'); if (e) e.scrollIntoView({ block: 'center' }); };
  return Card(l.length ? plural(l.length, 'channel') + ' to fix' : 'Nothing to fix', l.length ? 'These must be right before the list can be written.' : 'Every channel can be written.', h('ul', { class: 'pl' }, l.map(([c, i, p]) => h('li', { key: 'p' + i }, h('button', { type: 'button', class: 'lnk', onClick: () => go(i) }, 'Channel ' + (i + 1) + ' ' + (c.n || '')), h('span', null, p.join(' '))))), dup.length > 0 && [h('h3', null, plural(dup.length, 'channel') + ' twice in the list'), h('p', { class: 'sub' }, 'Not wrong, only double: the same frequency, offset and tones.'), h('ul', { class: 'pl' }, dup.slice(0, 60).map(([c, i, j]) => h('li', { key: 'd' + i }, h('button', { type: 'button', class: 'lnk', onClick: () => go(i) }, 'Channel ' + (i + 1) + ' ' + (c.n || '')), h('span', null, 'the same as channel ' + (j + 1))))), Row(Btn('trash', 'Delete the doubles', () => remove(dup.map(x => x[1]))))]);
}

// ---- where you are -----------------------------------------------------------------------------------------------------------
function Where() {
  const l = U.loc || {}, set = (k, v) => { const x = { lat: l.lat, lon: l.lon }; x[k] = C.num(v); if (isFinite(x.lat) && isFinite(x.lon) && Math.abs(x.lat) <= 90 && Math.abs(x.lon) <= 180) setLoc(x.lat, x.lon); else { U.loc = x; draw(); } };
  return [h('div', { class: 'row' }, h('input', { placeholder: 'US ZIP code', 'aria-label': 'US ZIP code', inputmode: 'numeric', maxlength: 5, class: 'zip', onChange: async e => { const z = e.target.value.trim(); if (!/^\d{5}$/.test(z)) return; try { const r = await fetchT('https://api.zippopotam.us/us/' + z, 5000), j = await r.json(), p = j.places[0]; setLoc(+p.latitude, +p.longitude); toast(p['place name'] + ', ' + p['state abbreviation']); } catch (x) { toast('ZIP lookup needs internet. Type latitude and longitude instead; they are saved in this browser.', 1); } } }), h('span', { class: 'or' }, 'or'), Inp(l.lat == null || isNaN(l.lat) ? '' : l.lat, v => set('lat', v), { placeholder: 'Latitude', 'aria-label': 'Latitude', class: 'll' }), Inp(l.lon == null || isNaN(l.lon) ? '' : l.lon, v => set('lon', v), { placeholder: 'Longitude', 'aria-label': 'Longitude', class: 'll' }), Btn('pin', 'Use my location', () => navigator.geolocation ? navigator.geolocation.getCurrentPosition(p => setLoc(p.coords.latitude, p.coords.longitude), () => toast('No position from the browser. Type a ZIP code or the numbers.', 1), { timeout: 10000 }) : toast('This browser can\'t tell where it is.', 1), { free: 1 })), h('p', { class: 'fine' }, 'Your position stays in this browser. ZIP lookup uses zippopotam.us when online; latitude and longitude work offline.')];
}
const hereOk = () => U.loc && isFinite(U.loc.lat) && isFinite(U.loc.lon);

// ---- Repeaters ------------------------------------------------------------------------------------------------------------------
async function findNear(list, src) {
  if (!list) {
    U.near = { busy: 1 }; draw();
    let j = window.WX_HH || null, bundled = !!j;
    if (!j) {
      try { const r = await fetchT(SITE + '/dm32/hh.json', 5000); if (!r.ok) throw 0; j = await r.json(); } catch (e) {
        U.near = null; toast('The bundled repeater directory is missing and the online directory did not answer. Use your own CSV or ZIP.', 1); return;
      }
    }
    list = j.r.map(a => ({ f: a[0], shift: a[1], lat: a[2] / 1e4, lon: a[3] / 1e4, tone: a[4], name: a[5].slice(0, 6), place: a[6] }));
    src = (j.src || 'HearHam') + (bundled ? ' snapshot ' + (j.at || '') : ' online');
  }
  U.near = { list, src, n: U.near && U.near.n || 1000 }; draw();
}
const toChannel = r => C.mk(r.name || mhz(r.f / 1e5), r.f / 1e5, { d: r.shift > 0 ? '+' : r.shift < 0 ? '-' : '', o: Math.abs(r.shift) / 1e5, t: r.tone ? 'Tone' : '', tv: r.tone ? C.TONES[r.tone - 1].toFixed(1) : '', z: 0, m: 1, rt: r.tone ? 'none' : undefined, rv: r.tone ? '' : undefined });
const RpTable = (list, miles) => h('div', { class: 'tw short' }, h('table', { class: 'tb' }, h('thead', null, h('tr', null, h('th', null, 'Call'), h('th', null, 'MHz'), h('th', null, 'Offset'), h('th', { class: 'c1' }, 'Tone'), list.some(r => r.place) && h('th', { class: 'c2' }, 'Near'), miles && h('th', null, 'Miles'), h('th', { class: 'act' }, ''))), h('tbody', null, list.slice(0, 100).map((r, i) => h('tr', { key: i }, h('td', null, h('b', null, r.name || '—')), h('td', { class: 'mono' }, (r.f / 1e5).toFixed(4)), h('td', null, r.shift ? (r.shift > 0 ? '+' : '−') + (Math.abs(r.shift) / 1e5).toFixed(1) : '—'), h('td', { class: 'c1' }, r.tone ? C.TONES[r.tone - 1].toFixed(1) : '—'), list.some(x => x.place) && h('td', { class: 'c2' }, r.place || ''), miles && h('td', null, WXLists.miles(r, U.loc).toFixed(1)), h('td', { class: 'act' }, Btn('plus', 'Channel', () => { if (addChannels([toChannel(r)], 'Add ' + r.name)) toast((r.name || 'Repeater') + ' is now a channel in your codeplug.', 0, ['Undo', C.undo]); }, { sm: 1, attr: { title: 'Make it a channel' } })))))));
function Repeaters() {
  const on = C.repeatersFrom(S.doc.rpt), near = U.near && U.near.list ? (hereOk() ? U.near.list.slice().sort((a, b) => WXLists.miles(a, U.loc) - WXLists.miles(b, U.loc)) : U.near.list) : null, sorted = hereOk() ? on.slice().sort((a, b) => WXLists.miles(a, U.loc) - WXLists.miles(b, U.loc)) : on;
  return [H('Repeaters', 'A list with positions: the radio\'s REPEAT app shows the nearest ones by GPS, with offset and tone set.'),
    Card('Repeaters near you', 'FM repeaters on 2 m, 70 cm and GMRS from the bundled HearHam snapshot (no internet needed), or your own CSV or ZIP with latitude and longitude.', Where(),
      Row(Btn('mast', U.near && U.near.busy ? 'Getting the list…' : 'Find repeaters', () => findNear(), { pri: 1, off: !hereOk() || !!(U.near && U.near.busy) }), FileBtn('up', 'Use my own CSV or ZIP', '.csv,.zip,text/csv', async f => { const u = new Uint8Array(await f.arrayBuffer()), not = /pending|expire|about|readme/i, t = u[0] === 0x50 && u[1] === 0x4B ? await WXLists.zipText(u, /rptrlist[^\/]*\.csv$/i, not).catch(() => WXLists.zipText(u, /\.csv$/i, not)) : new TextDecoder().decode(u); findNear(WXLists.parseRepeaters(t), f.name); })),
      near && [h('div', { class: 'row put' }, h('b', null, near.length.toLocaleString() + ' repeaters (' + U.near.src + ')'), Sel(U.near.n, [[100, 'The nearest 100'], [300, 'The nearest 300'], [1000, 'The nearest 1,000'], [4000, 'The nearest 4,000 (all it holds)']], v => { U.near.n = +v; draw(); }, { 'aria-label': 'How many', disabled: !hereOk() }), Btn('check', 'Put them in the list', () => { const p = WXLists.packRepeaters(near.slice(0, U.near.n), hereOk() ? U.loc : null); C.edit('Repeaters', d => { d.rpt = p.bytes; }); toast(p.count.toLocaleString() + ' repeaters in the list. Write to radio puts them on.', 0, ['Undo', C.undo]); }, { pri: 1 })), RpTable(near, hereOk()), near.length > 100 && h('p', { class: 'fine' }, 'The nearest 100 are shown.')]),
    Card('In your list' + (on.length ? ' (' + on.length.toLocaleString() + ')' : ''), on.length ? (dirty().includes('repeaters') ? 'Not on the radio yet: Write to radio puts them there.' : 'This is what the radio has.') : 'Nothing yet.', on.length > 0 && RpTable(sorted, hereOk()), on.length > 0 && Row(Lnk('up', 'Write to radio', '#Write', { pri: 1 }), Btn('trash', 'Take the list off', () => { C.edit('Repeaters off', d => { d.rpt = null; }); })))];
}

// ---- Satellites --------------------------------------------------------------------------------------------------------------------
const SAT0 = [{ on: 1, name: 'ISS', id: 25544, down: 437.8, up: 145.99, tone: 67 }, { on: 1, name: 'SO-50', id: 27607, down: 436.795, up: 145.85, tone: 67 }, { on: 1, name: 'PO-101', id: 43678, down: 145.9, up: 437.5, tone: 141.3 }, { on: 0, name: 'AO-91', id: 43017, down: 145.96, up: 435.25, tone: 67 }];
function satList() { if (!U.sats) { try { U.sats = JSON.parse(localStorage.getItem('wx-sats') || 'null'); } catch (e) {} if (!Array.isArray(U.sats) || !U.sats.length) U.sats = SAT0.map(s => Object.assign({}, s)); } return U.sats; }
async function workOut() {
  const use = satList().filter(s => s.on && s.id && s.down); if (!use.length) { toast('Tick at least one satellite with a NORAD number and a downlink.', 1); return; }
  U.sbusy = 'Getting the orbits…'; draw(); const own = WXLists.parseTleText(U.tle || ''), builtin = (window.WX_TLE && window.WX_TLE.sats) || {}, got = [];
  for (const s of use) { let t = own[s.id] || builtin[s.id]; for (const u of t ? [] : ['https://tle.ivanstanojevic.me/api/tle/' + Math.round(s.id)]) { if (t) break; try { const r = await fetchT(u, 5000); if (!r.ok) continue; const j = await r.json(); t = [j.line1, j.line2]; if (t && !(t[0] && t[1])) t = null; } catch (e) {} } if (t) got.push(Object.assign({ tle: t }, s)); }
  U.sbusy = '';
  if (!got.length) { U.paste = true; toast('No orbit data for those satellites offline. Paste their TLE lines into the box (from CelesTrak) and try again.', 1); return; }
  const ham = f => (f >= 144 && f <= 148) || (f >= 420 && f <= 450);
  try { const p = WXLists.packSatellites(got.map(s => ({ name: s.name, down: s.down, up: s.up && ham(s.up) ? s.up : 0, tone: C.TONES.includes(+s.tone) ? s.tone : 0, tle: s.tle })), U.loc.lat, U.loc.lon, Date.now() / 1000, U.days || 14, 10);
    if (!p.passes.length) { toast('No pass rises above 10 degrees in that time.', 1); return; } C.edit('Satellite passes', d => { d.sax = p.bytes; }); toast(p.passes.length + ' passes for ' + plural(got.length, 'satellite') + (use.length > got.length ? '; no orbit data for ' + (use.length - got.length) : '') + '. Write to radio puts them on.', 0, ['Undo', C.undo]); } catch (e) { toast(e.message, 1); }
}
function Satellites() {
  const l = satList(), sx = C.satellitesFrom(S.doc.sax), now = Date.now() / 1000, next = sx ? sx.passes.filter(p => p.t + p.dur > now) : [], put = () => { try { localStorage.setItem('wx-sats', JSON.stringify(l)); } catch (e) {} draw(); };
  const fmt = new Intl.DateTimeFormat(undefined, { weekday: 'short', month: 'short', day: 'numeric', hour: 'numeric', minute: '2-digit' }), F = (s, k, w, o) => Inp(s[k] || '', v => { s[k] = k === 'name' ? C.clean(v, 7) : Math.max(0, C.num(v) || 0); put(); }, Object.assign({ style: { width: w }, 'aria-label': k }, o));
  return [H('Satellites', 'Passes over you, worked out here and kept on the radio: its SAT app points the way and follows the Doppler shift.'),
    Card('1. Where you are', null, Where()),
    Card('2. Satellites', h('span', null, 'Frequencies in MHz. No uplink: listen only. Which ones are on the air: ', h('a', { href: 'https://www.amsat.org/status/', target: '_blank', rel: 'noopener' }, 'AMSAT status'), '.'), h('div', { class: 'tw' }, h('table', { class: 'tb' }, h('thead', null, h('tr', null, ['Use', 'Name', 'NORAD', 'Down', 'Up', 'Tone', ''].map(t => h('th', null, t)))), h('tbody', null, l.map((s, i) => h('tr', { key: i }, h('td', null, h('input', { type: 'checkbox', checked: !!s.on, 'aria-label': 'Use ' + s.name, onChange: e => { s.on = e.target.checked ? 1 : 0; put(); } })), h('td', null, F(s, 'name', 84, { maxlength: 7 })), h('td', null, F(s, 'id', 78)), h('td', null, F(s, 'down', 88)), h('td', null, F(s, 'up', 88)), h('td', null, F(s, 'tone', 66)), h('td', null, Btn('x', '', () => { l.splice(i, 1); put(); }, { sm: 1, attr: { 'aria-label': 'Remove ' + s.name } }))))))),
      Row(Btn('plus', 'Add a satellite', () => { if (l.length < 16) { l.push({ on: 1, name: '', id: 0, down: 0, up: 0, tone: 0 }); put(); } }, { off: l.length >= 16 }), Sel(U.days || 14, [[7, 'For 7 days'], [14, 'For 14 days'], [30, 'For 30 days']], v => { U.days = +v; draw(); }, { 'aria-label': 'Days' }), Btn('sat', U.sbusy || 'Work out the passes', workOut, { pri: 1, off: !hereOk() || !!U.sbusy })), !hereOk() && h('p', { class: 'fine' }, 'Fill in where you are first.'),
      h('details', { open: !!U.paste }, h('summary', null, 'Paste orbit data (TLE) by hand' + (window.WX_TLE && window.WX_TLE.generated ? ' (bundled snapshot: ' + window.WX_TLE.generated + ')' : '')), h('textarea', { rows: 5, 'aria-label': 'Orbit data', value: U.tle, onChange: e => { U.tle = e.target.value; } }))),
    Card(next.length ? '3. Next passes (' + next.length + ')' : '3. Next passes', sx ? (dirty().includes('sats') ? 'Not on the radio yet.' : 'On the radio, worked out ' + time(sx.made * 1000) + '.') : 'None yet.', next.length > 0 && h('div', { class: 'tw short' }, h('table', { class: 'tb' }, h('thead', null, h('tr', null, h('th', null, 'Rises'), h('th', null, 'Satellite'), h('th', null, 'Highest'), h('th', null, 'Lasts'))), h('tbody', null, next.slice(0, 60).map((p, i) => h('tr', { key: i }, h('td', null, fmt.format(new Date(p.t * 1000))), h('td', null, h('b', null, (sx.sats[p.sat] || {}).name || '?')), h('td', null, p.maxEl + '°'), h('td', null, Math.floor(p.dur / 60) + ' min ' + p.dur % 60 + ' s')))))), sx && Row(Lnk('up', 'Write to radio', '#Write', { pri: 1 }), Btn('trash', 'Take them off', () => C.edit('Satellites off', d => { d.sax = null; }))))];
}

// ---- Studio ----------------------------------------------------------------------------------------------------------------------------
const CN = ['Background', 'Top bar', 'Cards', 'Text', 'Dim text', 'Highlights', 'Green', 'Red', 'Cyan', 'Blue', 'Yellow', 'Empty meter', 'Orange', 'Purple', 'Groups', 'Top band', 'Chosen row', 'Accent'];
const THEMES = { 'WaveX dark': C.PAL0.map(C.hexOf), 'Daylight': ['#f5f5f0', '#f5f5f0', '#e1e4e8', '#14141e', '#6e6e78', '#b45a00', '#008c3c', '#c81e1e', '#0082a0', '#005ac8', '#aa7800', '#c8c8cd', '#dc7800', '#8c3cbe', '#d2d4d8', '#e6e8ec', '#becde6', '#006ec8'], 'Amber': ['#000000', '#000000', '#1a1200', '#ffb000', '#9a6a00', '#ffd060', '#ffb000', '#ff5a1f', '#ffc840', '#c88a00', '#ffd060', '#3a2a00', '#ff8a00', '#e0a030', '#241a00', '#120c00', '#4a3600', '#ffb000'], 'Night red': ['#000000', '#000000', '#180404', '#ff4a3a', '#8a2a22', '#ff7a6a', '#ff4a3a', '#ff2010', '#d04030', '#a02a20', '#ff7a6a', '#300a08', '#ff5a40', '#c03a50', '#200606', '#100202', '#401010', '#ff4a3a'], 'Forest': ['#06120a', '#06120a', '#0f2416', '#e8f5e9', '#86a890', '#d6f070', '#4ade80', '#ff6b5a', '#5eead4', '#38bdf8', '#d6f070', '#1e3a28', '#fbbf24', '#c4b5fd', '#16301f', '#0a1c10', '#285238', '#4ade80'], 'High contrast': ['#000000', '#000000', '#000000', '#ffffff', '#ffffff', '#ffff00', '#00ff00', '#ff0000', '#00ffff', '#0000ff', '#ffff00', '#606060', '#ff8000', '#ff00ff', '#202020', '#000000', '#0000a0', '#ffff00'] };
const JOBS = [[0, 'Its normal job'], [135, 'Channels / VFO'], [133, 'Channel menu'], [132, 'Next zone'], [131, 'Monitor (squelch open)'], [128, 'Lock the keys'], [129, 'Reverse (listen on the input)'], [130, 'Offset screen'], [3, 'Scan'], [5, 'Dual watch'], [6, 'FM radio'], [21, 'REPEAT'], [17, 'SAT'], [13, 'TEXT'], [7, 'GPS'], [1, 'SCOPE'], [2, 'HUNT'], [22, 'COUNTER'], [23, 'CLOCK'], [24, 'TOOLS'], [8, 'Settings'], [4, 'ZONES (needs 9.2)'], [26, 'GAMES (needs 9.2)']];
const KEYN = [[1, 'Top side key, pressed'], [3, 'Top side key, held'], [0, 'Lower side key, pressed'], [2, 'Lower side key, held']];
const ed = (label, f) => { C.edit(label, d => { if (!d.studio) d.studio = C.studio0(); f(d.studio, d); }); U.liveDirty = true; draw(); };
let ac = null; function play(l) { ac = ac || new (window.AudioContext || window.webkitAudioContext)(); let t = ac.currentTime + 0.05; for (const [hz, ms] of l) { if (hz) { const o = ac.createOscillator(), g = ac.createGain(); o.frequency.value = hz; g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(0.25, t + 0.01); g.gain.setValueAtTime(0.25, t + ms / 1000 - 0.012); g.gain.linearRampToValueAtTime(0, t + ms / 1000); o.connect(g); g.connect(ac.destination); o.start(t); o.stop(t + ms / 1000 + 0.02); } t += ms / 1000; } }
async function picture(f, fit) {
  if (f) { const im = await createImageBitmap(f).catch(() => null); if (!im) throw new Error('That file is not a picture this browser can open.'); U.img = im; } if (!U.img) return; U.fit = fit || U.fit || 'cover';
  const c = document.createElement('canvas'); c.width = 240; c.height = 320; const x = c.getContext('2d'), s = (U.fit === 'cover' ? Math.max : Math.min)(240 / U.img.width, 320 / U.img.height), w = U.img.width * s, k = U.img.height * s; x.fillStyle = '#000'; x.fillRect(0, 0, 240, 320); x.imageSmoothingQuality = 'high'; x.drawImage(U.img, (240 - w) / 2, (320 - k) / 2, w, k);
  const d = x.getImageData(0, 0, 240, 320).data, B = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5], p = new Uint8Array(153600);
  for (let i = 0; i < 76800; i++) { const t = (B[(i % 240 & 3) + ((i / 240 | 0) & 3) * 4] - 7.5) / 16, q = (v, b) => { const m = (1 << b) - 1; return Math.max(0, Math.min(m, Math.round(v / 255 * m + t))); }, v = q(d[i * 4], 5) << 11 | q(d[i * 4 + 1], 6) << 5 | q(d[i * 4 + 2], 5); p[i * 2] = v >> 8; p[i * 2 + 1] = v & 255; }
  ed('Start-up picture', (s2, d2) => { d2.pic = p; d2.picKept = false; });
}
let drawnPic = null; function paintPic(cv) { const p = S.doc.pic; if (!cv || !p || (cv.__p === p)) return; cv.__p = p; const g = cv.getContext('2d'), im = g.createImageData(240, 320); for (let i = 0; i < 76800; i++) { const v = p[i * 2] << 8 | p[i * 2 + 1]; im.data[i * 4] = (v >> 11) * 255 / 31; im.data[i * 4 + 1] = (v >> 5 & 63) * 255 / 63; im.data[i * 4 + 2] = (v & 31) * 255 / 31; im.data[i * 4 + 3] = 255; } g.putImageData(im, 0, 0); }
// the real firmware beside the settings: what is on the page is put into the emulated radio's memory chip, then it starts
let live = null; const loadJs = u => new Promise((ok, no) => { const s = document.createElement('script'); s.src = u; s.onload = ok; s.onerror = no; document.head.appendChild(s); });
async function liveStart(el) {
  if (!el || live) return; live = { el }; const base = 'emu/';
  try { if (!(window.WaveXRadio && window.WAVEX_FW)) { for (const f of ['wavex-emu.js', 'fw.js', 'radio-ui.js']) await loadJs(base + f); } live.api = WaveXRadio.mount(el, { photo: 'assets/radio.webp', remember: false, keyboard: false, signals: [{ f: 14652000, level: 175 }, { f: 16255000, level: 230 }, { f: 44600000, level: 160 }] }); setTimeout(liveShow, 60); } catch (e) { live = null; el.textContent = 'The preview could not be loaded.'; }
}
// the settings record the firmware itself keeps when the Studio look is on, at the start of its settings page
const SETREC = '34102205100000000000b5031808f8006092df000c200000000000000000d370';
function liveShow() {
  if (!live || !live.api) return; const a = live.api; a.reset(); const e = a.emu; if (!e) return; C.toChip(e.xf); U.liveDirty = false;
  if (S.doc.studio && S.doc.studio.palOn) e.flash.set(SETREC.match(/../g).map(x => parseInt(x, 16)), 0x1FC00);
  draw();
}
function Studio() {
  const s = S.doc.studio || C.studio0(), theme = !s.palOn ? '-' : Object.keys(THEMES).find(n => THEMES[n].every((c, i) => c === s.pal[i])) || '';
  return [H('Studio', 'Make it yours: start-up picture, every colour of the screen, sounds, your call sign and what the side keys do.'),
    h('div', { class: 'two stu' }, h('div', { class: 'main' },
      Card('Start-up picture', 'Shown while the radio starts, 240 × 320 dots.', h('div', { class: 'pic' }, S.doc.pic ? h('canvas', { width: 240, height: 320, ref: paintPic, 'aria-label': 'Your picture as the radio shows it' }) : h('div', { class: 'nopic' }, S.doc.picKept ? 'There is a picture on the radio. It stays.' : 'The WaveX start-up screen'), h('div', null, Row(FileBtn('up', S.doc.pic ? 'Another picture' : 'Choose a picture', 'image/*', f => picture(f))), U.img && S.doc.pic && Row(Sel(U.fit || 'cover', [['cover', 'Fill the screen'], ['contain', 'Show all of it']], v => picture(null, v), { 'aria-label': 'How to fit' })), (S.doc.pic || S.doc.picKept) && Row(Btn('trash', 'Take it off', () => ed('Picture off', (x, d) => { d.pic = null; d.picKept = false; U.img = null; }))), S.doc.picKept && Row(Btn('down', 'Read it (a few minutes)', () => doRead(true)))))),
      Card('Colours', null, h('div', { class: 'ths' }, h('button', { type: 'button', class: cx('th0', theme === '-' && 'on'), onClick: () => ed("The radio's own colours", x => { x.palOn = false; }) }, h('i', { class: 'own' }), "Radio's setting"), Object.keys(THEMES).map(n => h('button', { type: 'button', class: cx('th0', theme === n && 'on'), onClick: () => ed('Theme ' + n, x => { x.palOn = true; x.pal = THEMES[n].slice(); }) }, h('i', { style: { background: THEMES[n][0] } }, [17, 6, 12, 7].map(k => h('u', { style: { background: THEMES[n][k] } }))), n))),
        s.palOn && [h('details', { open: theme === '' }, h('summary', null, 'Change single colours'), h('div', { class: 'sw' }, CN.map((n, i) => h('label', null, h('input', { type: 'color', value: s.pal[i], onChange: e => ed('Colour: ' + n, x => { x.pal[i] = e.target.value; }) }), n)))), !C.readable(s) && h('p', { class: 'warn' }, 'Text and Background are too close: nobody could read the radio. Change one of them.')]),
      Card('Sounds', h('span', null, 'Pick one, or write your own: a note or a frequency, a colon, and how long in milliseconds. A dash is a pause: ', h('code', null, 'C5:160 -:40 880:200'), '.'), C.SOUNDS.map(x => { const v = s.snd[x.k]; let l = null, er = ''; try { l = C.notes(v, x.max, x.ms); } catch (e) { er = e.message; } return h('div', { class: 'snd', key: x.k }, h('b', null, x.name), Sel(!v ? '' : Object.values(x.pre).includes(v) ? v : '?', [['', "The radio's own"]].concat(Object.entries(x.pre).map(([n, t]) => [t, n])).concat([['?', 'My own']]), t => ed(x.name, z => { z.snd[x.k] = t === '?' ? z.snd[x.k] || 'C5:160 G5:200' : t; }), { 'aria-label': x.name }), Inp(v, t => ed(x.name, z => { z.snd[x.k] = t.trim(); }), { placeholder: 'up to ' + x.max + ' notes', 'aria-label': x.name + ': notes', class: er ? 'bad' : '' }), Btn('play', '', () => play(l && l.length ? l : C.notes(Object.values(x.pre)[0], x.max, x.ms)), { sm: 1, off: !!er, free: 1, attr: { 'aria-label': 'Play ' + x.name } }), er && h('small', { class: 'er' }, er)); }), h('p', { class: 'fine' }, 'The roger beep plays when Settings › Roger is on.')),
      Card('Your name on it', 'Shown at start-up. The second line also shows on a locked radio.', h('div', { class: 'f2' }, Fld('Call sign', Inp(s.call, v => ed('Call sign', x => { x.call = C.clean(v, 11).toUpperCase(); }), { maxlength: 11 })), Fld('Second line', Inp(s.owner, v => ed('Second line', x => { x.owner = C.clean(v, 15); }), { maxlength: 15, placeholder: 'for example a phone number' })), Fld('Remind me to say my call sign', Sel(s.id, [[0, 'Never'], [10, 'Every 10 minutes'], [15, 'Every 15 minutes']], v => ed('Reminder', x => { x.id = +v; }))))),
      Card('Side keys', null, h('div', { class: 'f2' }, KEYN.map(([i, n]) => Fld(n, Sel(s.keys[i], JOBS, v => ed(n, x => { x.keys[i] = +v; })))))),
      Row(Lnk('up', 'Write to radio', '#Write', { pri: 1 }), Btn('undo', 'Undo', C.undo, { off: !S.undo.length }))),
    h('aside', { class: 'det live' }, h('section', { class: 'card' }, h('h2', null, 'Live preview'), h('p', { class: 'sub' }, 'The wave-s32 WaveX firmware with your channels, look and keys. Its buttons work. Runs locally in this browser.'), h('div', { class: 'emu', ref: e => { if (e) setTimeout(() => liveStart(e), 0); } }), Row(Btn('play', U.liveDirty ? 'Show my changes' : 'Start it again', liveShow, { pri: U.liveDirty, free: 1 })))))];
}

// ---- Write -------------------------------------------------------------------------------------------------------------------------------
function Write() {
  const ch = dirty(), pick = U.pick || new Set(ch), diff = ch.length ? C.differences() : [], keys = [...pick].filter(k => ch.includes(k));
  return [H('Write to radio', 'What changes on the radio, checked before and after it is written.'),
    h('section', { class: 'card' }, h('h2', null, 'What to write'), h('p', { class: 'sub' }, ch.length ? plural(ch.length, 'part') + ' of this page that the radio doesn\'t have yet.' : S.read ? 'Nothing changed: the radio has what this page shows.' : 'Nothing to write yet.'),
      h('ul', { class: 'wl' }, C.SECTIONS.map(s => h('li', { key: s.k, class: ch.includes(s.k) ? '' : 'no' }, h('label', null, h('input', { type: 'checkbox', disabled: !ch.includes(s.k) || !!S.busy, checked: pick.has(s.k) && ch.includes(s.k), onChange: e => { const p = new Set(pick); e.target.checked ? p.add(s.k) : p.delete(s.k); if (s.k === 'pic' && e.target.checked) p.add('studio'); U.pick = p; draw(); } }), h('span', null, h('b', null, s.name), h('small', null, !ch.includes(s.k) ? 'The same as on the radio' : S.doc[s.k === 'repeaters' ? 'rpt' : s.k === 'sats' ? 'sax' : s.k] ? 'Changed on this page' : 'Taken off')))))),
      diff.length > 0 && h('details', { open: diff.length < 9 }, h('summary', null, 'Every change (' + diff.length + ')'), h('ul', { class: 'df' }, diff.slice(0, 200).map(x => h('li', null, x)), diff.length > 200 && h('li', null, 'and ' + (diff.length - 200) + ' more'))),
      S.busy ? h('div', { role: 'status' }, h('p', { class: 'status' }, S.busy), h('div', { class: 'bar big' }, h('i', { style: { width: Math.round((S.prog || 0) * 100) + '%' } })), h('p', { class: 'fine' }, 'Leave the radio on and the cable in.')) : Row(Via(), Btn('up', 'Check and write', () => doWrite(ch.includes('pic') && pick.has('pic') && !keys.includes('studio') && ch.includes('studio') ? keys.concat('studio') : keys), { pri: 1, off: !keys.length }), Btn('file', 'Save project', saveProject)),
      S.msg && !S.busy && h('p', { class: S.msg.bad ? 'warn' : 'good', role: 'status' }, S.msg.t), S.undoWrite && !S.busy && Row(Btn('undo', 'Undo this write', () => doWrite(S.undoWrite.keys.filter(k => k !== 'pic' || S.undoWrite.raw.pic), Object.fromEntries(S.undoWrite.keys.filter(k => k !== 'pic' || S.undoWrite.raw.pic).map(k => [k, S.undoWrite.raw[k] || null]))))),
      h('p', { class: 'fine' }, 'First the CPS looks at what the radio has now and keeps a copy in this browser. Then only the parts ticked here are written, read back and compared. The factory\'s calibration and the firmware are never touched.'))];
}

// ---- Backups, firmware, live tools, guide -----------------------------------------------------------------------------------------------------
function Backups() {
  if (!U.copies) { U.copies = []; C.copies().then(l => { U.copies = l; draw(); }); }
  const names = r => Object.keys(r).filter(k => r[k]).map(k => k === 'channels' ? new DataView(r[k].buffer, r[k].byteOffset).getUint32(4, true) + ' channels' : C.SECTIONS.find(s => s.k === k).name.toLowerCase()).join(', ') || 'nothing (the firmware\'s own)';
  return [H('Backups & undo', 'Before every write, what the radio had is kept in this browser (the last 12).'),
    Card('Kept copies', U.copies.length ? null : 'None yet: the first one is made when you write.', U.copies.length > 0 && h('ul', { class: 'wl' }, U.copies.map(c => h('li', { key: c.at, class: 'cp' }, h('span', null, h('b', null, time(c.at)), h('small', null, c.why + ', WaveX ' + c.ver + ': ' + names(c.raw))), h('span', { class: 'row' }, Btn('undo', 'Put back', async () => { const ks = c.keys.filter(k => k !== 'pic' || c.raw.pic); if (await ask('Put this copy back on the radio?', 'The radio gets ' + ks.map(k => C.SECTIONS.find(s => s.k === k).what).join(', ') + ' as it was on ' + time(c.at) + '. What it has now is kept first.', 'Put it back')) doWrite(ks, Object.fromEntries(ks.map(k => [k, c.raw[k] || null]))); }, { sm: 1 }), Btn('trash', '', async () => { if (await ask('Delete this copy?', 'It can\'t be brought back.', 'Delete')) { await C.dropCopy(c.at); U.copies = null; draw(); } }, { sm: 1, red: 1, attr: { 'aria-label': 'Delete this copy' } })))))),
    h('div', { class: 'grid' }, Card('Project file', 'Everything on this page in one file, for another computer or a friend.', Row(Btn('down', 'Save project', saveProject), FileBtn('file', 'Open project', '.json', openProject))), Card('The whole memory chip', 'All 2 MB: lists, Studio and the factory\'s calibration. About 4 minutes by cable. Keep the file somewhere safe.', Row(Btn('down', 'Save the whole chip', wholeChip))))];
}
const fwCatalog = () => (window.WX_FIRMWARE && Array.isArray(window.WX_FIRMWARE.programs)) ? window.WX_FIRMWARE.programs : [];
function fwKey() {
  const cat = fwCatalog();
  if (!cat.length) return '';
  if (!cat.some(p => p.name === U.fwKey)) {
    const cur = cat.find(p => p.current) || cat[cat.length - 1];
    U.fwKey = cur.name;
  }
  return U.fwKey;
}
async function fwChooseFile(f) {
  try {
    const info = await WXFlash.loadFile(f);
    U.fwFile = info; U.fwMode = 'file'; U.fwErr = ''; U.fwDone = '';
    toast('Firmware checked: WaveX ' + info.ver + ', ' + info.len.toLocaleString() + ' bytes.');
  } catch (e) { U.fwFile = null; U.fwErr = (e && e.message) || String(e); toast(U.fwErr, 1); }
  draw();
}
async function fwFlashRun(source) {
  if (U.fwBusy) return;
  let info;
  try {
    if (source === 'file') {
      if (!U.fwFile) throw new Error('Choose a downloaded firmware file first.');
      info = U.fwFile;
    } else {
      const k = fwKey();
      if (!k) throw new Error('No bundled git firmware was found.');
      if (!U.fwCache[k]) U.fwCache[k] = await WXFlash.loadCatalog(k);
      info = U.fwCache[k];
    }
  } catch (e) { U.fwErr = (e && e.message) || String(e); toast(U.fwErr, 1); draw(); return; }
  const ok = await ask('Flash WaveX ' + info.ver + '?', 'Write ' + (info.name || 'this firmware') + ' (' + info.len.toLocaleString() + ' bytes) to the radio over the cable. Keep the radio on and the cable in until it restarts. Channels, lists and Studio on the radio stay. Do not disconnect while it writes.', 'Flash firmware');
  if (!ok) return;
  U.fwBusy = true; U.fwProg = 0; U.fwStatus = 'Starting…'; U.fwErr = ''; U.fwDone = ''; U.fwLog = []; draw();
  const log = t => { U.fwLog.push(t); if (U.fwLog.length > 60) U.fwLog.shift(); draw(); };
  try {
    const res = await WXFlash.flashCable(info.img, {
      status: t => { U.fwStatus = t; draw(); },
      progress: (f, done, total) => { U.fwProg = f; U.fwStatus = 'Writing block ' + done + ' of ' + total + '…'; draw(); },
      log,
    });
    if (res.ready) {
      U.fwDone = 'Firmware loaded: WaveX ' + info.ver + '. The radio restarted (' + res.chip + ').';
      toast('Firmware loaded: WaveX ' + info.ver + '.', 0);
    } else {
      U.fwErr = 'Firmware was written, but the radio did not report that it restarted. Look at the radio screen. If it is off or still in update mode, turn it off, wait two seconds and turn it on normally. If it does not start, flash again over the cable.';
      toast('Firmware written, but the radio did not report a restart.', 1);
    }
  } catch (e) {
    U.fwErr = e && e.friendly ? e.message : 'Something went wrong: ' + ((e && e.message) || e);
    toast(U.fwErr, 1);
  } finally { U.fwBusy = false; U.fwStatus = ''; draw(); }
}
function Firmware() {
  const cat = fwCatalog(), key = fwKey(), prog = cat.find(p => p.name === key), v = S.read && S.read.ver, fw = U.fwFile, busy = U.fwBusy;
  const mode = U.fwMode === 'file' ? 'file' : 'git';
  return [H('Firmware', 'Flash WaveX from this git branch or from a downloaded firmware file, over the programming cable. Works offline.'),
    Card(v ? 'Your radio has WaveX ' + v : 'Radio firmware', 'Flashing WaveX again or a newer version keeps your channels, lists and Studio on the radio. The update loader is never written.',
      Row(Btn('plug', S.busy ? 'Reading…' : 'Read the radio', () => doRead(), { sm: 1 }), Lnk('book', 'How to use', '#Guide'))),
    h('div', { class: 'grid' },
      Card('1. Firmware from this git branch', 'Bundled from firmware/ on branch ' + ((window.WX_FIRMWARE && window.WX_FIRMWARE.branch) || BRANCH) + ' (snapshot ' + ((window.WX_FIRMWARE && window.WX_FIRMWARE.generated) || '') + '). No internet needed.',
        cat.length ? [Row(Sel(key, cat.map(p => [p.name, 'WaveX ' + p.label + (p.current ? ' (this branch)' : '') + ' · ' + p.len.toLocaleString() + ' B']), v => { U.fwMode = 'git'; U.fwKey = v; U.fwErr = ''; U.fwDone = ''; draw(); }, { 'aria-label': 'Firmware in this git branch' }),
          Btn('chip', busy ? 'Flashing…' : 'Flash git firmware', () => fwFlashRun('git'), { pri: mode === 'git', off: busy || !prog }))] : h('p', { class: 'warn' }, 'No bundled firmware catalog found. Run cps/tools/build_offline.py.'),
        prog && h('p', { class: 'fine' }, 'WaveX ' + prog.label + ' · ' + prog.len.toLocaleString() + ' bytes · CRC16 0x' + prog.crc16.toString(16).toUpperCase().padStart(4, '0') + ' · SHA-256 ' + prog.sha256.slice(0, 16) + '…' + (prog.current ? ' · Current branch firmware.' : '')),
        h('p', { class: 'fine' }, 'Every firmware image in firmware/ in this repository is listed here, including the wave-s32 9.4 build. It is checked before it is sent.')),
      Card('2. Downloaded firmware', 'Choose a firmware file you downloaded: a WaveX .html flasher page or a .bin (for example wavex-uv32-9.4.bin). An .html page carries its own length, CRC and SHA-256. A raw .bin is checked for the UV-32 header, version and size; it has no checksum inside.',
        Row(FileBtn('up', fw ? 'Another firmware file' : 'Choose firmware file', '.bin,.html,.htm', fwChooseFile)),
        fw ? [h('p', null, h('b', null, fw.name)), h('p', { class: 'fine' }, 'WaveX ' + fw.ver + ' · ' + fw.len.toLocaleString() + ' bytes · CRC16 0x' + fw.crc16.toString(16).toUpperCase().padStart(4, '0') + (fw.sha256 ? ' · SHA-256 ' + fw.sha256.slice(0, 16) + '…' : ' · no embedded checksum (raw .bin)')),
          !fw.sha256 && h('p', { class: 'fine' }, 'A raw .bin has no checksum inside. Its header, size and version look right; for an exact check use a git image or a WaveX .html flasher file.'),
          Row(Btn('chip', busy ? 'Flashing…' : 'Flash downloaded file', () => fwFlashRun('file'), { pri: mode === 'file', off: busy }), Btn('x', 'Clear', () => { U.fwFile = null; U.fwMode = 'git'; U.fwErr = ''; U.fwDone = ''; draw(); }, { sm: 1 }))] : h('p', { class: 'fine' }, 'Nothing chosen yet. The file is checked offline; nothing is uploaded.')),
      Card('3. Flash over cable', 'Uses Web Serial in Chrome or Edge. About 15 seconds. Keep the radio on and the cable in until it restarts.',
        Row(Btn('up', busy ? 'Flashing…' : 'Flash firmware', () => fwFlashRun(mode), { pri: 1, off: busy || (mode === 'file' ? !fw : !prog) })),
        h('p', { class: 'fine' }, 'If the radio is already in update mode, or does not answer, turn it off, wait two seconds and turn it on normally when asked.'),
        !canCable && h('p', { class: 'warn' }, 'This browser has no cable access. Open the offline CPS in Chrome or Edge on a computer.'),
        h('p', { class: 'fine' }, 'Bluetooth firmware update: open ', h('a', { href: '../link.html' }, 'UV-32 Link'), ' (local page on this branch).'),
        U.fwErr && h('p', { class: 'warn', role: 'alert' }, U.fwErr),
        U.fwDone && h('p', { class: 'good', role: 'status' }, U.fwDone),
        busy && [h('p', { class: 'status', role: 'status' }, U.fwStatus), h('div', { class: 'bar big' }, h('i', { style: { width: Math.round((U.fwProg || 0) * 100) + '%' } })), h('p', { class: 'fine' }, 'Do not unplug the cable or turn the radio off while it writes.')],
        U.fwLog.length > 0 && h('details', { open: busy }, h('summary', null, 'Flash log'), h('pre', { style: 'white-space:pre-wrap;font-size:12px;color:var(--dim)' }, U.fwLog.join('\n')))),
      Card('Source and branch', 'Offline copy of the WaveX CPS with local data and firmware flashing for the wave-s32 branch.',
        Row(Lnk('ext', 'wave-s32 source on GitHub', REPO + '/tree/wave-s32'), Lnk('ext', 'Branch flasher page', REPO + '/blob/wave-s32/index.html'))),
    )];
}
function Live() {
  const l = U.log;
  return [H('Live tools', 'What the radio heard, and the radio live over Bluetooth.'), h('div', { class: 'grid' }, Card('UV-32 Link', 'Signal meter, frequency, keys, messages and firmware updates over Bluetooth, live. Local page on this branch.', Row(Lnk('chip', 'Open UV-32 Link', '../link.html', { pri: 1 }))), Card('Heard log', 'The last 4,096 signals the radio heard (Tools › Heard log).', Row(Btn('down', 'Read the log', async () => { const r = await C.heardLog(U.via); if (r) U.log = r; toast(S.msg.t, S.msg.bad); }), l && l.length ? Btn('file', 'Save as CSV', () => save('wavex-heard-log-' + day() + '.csv', 'Time (UTC),Frequency (MHz),Seconds,Signal (dBm)\r\n' + l.map(r => [r.utc > 1e9 ? new Date(r.utc * 1000).toISOString().replace('T', ' ').slice(0, 19) : '', (r.f / 1e5).toFixed(5), r.dur, r.dbm].join(',')).join('\r\n') + '\r\n', 'text/csv')) : null))),
    l && l.length > 0 && Card('Newest first', plural(l.length, 'entry').replace('entrys', 'entries') + '.', h('div', { class: 'tw short' }, h('table', { class: 'tb' }, h('thead', null, h('tr', null, h('th', null, 'Time'), h('th', null, 'MHz'), h('th', null, 'Seconds'), h('th', null, 'Signal'), h('th', { class: 'act' }))), h('tbody', null, l.slice(-200).reverse().map((r, i) => h('tr', { key: i }, h('td', null, r.utc > 1e9 ? time(r.utc * 1000) : 'no GPS time'), h('td', { class: 'mono' }, mhz(r.f / 1e5)), h('td', null, r.dur), h('td', null, r.dbm + ' dBm'), h('td', { class: 'act' }, Btn('plus', 'Channel', () => { if (addChannels([C.mk(mhz(r.f / 1e5), r.f / 1e5)], 'Add from the log')) toast('Added to your codeplug.', 0, ['Undo', C.undo]); }, { sm: 1 }))))))))];
}
const Guide = () => [H('How to use', 'Read, change, write. That is all there is to it.'),
  Card('The three steps', null, h('ol', { class: 'steps' }, h('li', null, h('b', null, 'Read'), h('span', null, 'Radio on its home screen, cable in, Read the radio. The radio shows what is being read.')), h('li', null, h('b', null, 'Change'), h('span', null, 'Channels and zones in Codeplug, lists in Repeaters and Satellites, the look in Studio. Undo takes back any step. Nothing is on the radio yet.')), h('li', null, h('b', null, 'Write'), h('span', null, 'Write to radio shows what changes, keeps a copy of what the radio had, writes, checks, and the radio restarts.')))),
  Card('The radio does not answer', null, h('ul', { class: 'df' }, ['Leave it on the home screen: press Back until you see the frequency.', 'Push the cable all the way in. Most problems are a cable that sits half a millimetre out.', 'Close CHIRP, the installer and other tabs that use the cable.', 'The list of cables is empty: install the cable\'s driver (CH340, CP210x or PL2303), then plug it in again.', 'Picked the wrong one? Reload this page and pick again.'].map(t => h('li', null, t)))),
  Card('Use CHIRP with WaveX', 'Prefer CHIRP? It reads and writes your channels and zones with our driver.', Row(Lnk('chirp', 'CHIRP, step by step', '#Chirp', { pri: 1 }))),
  Card('Offline use', null, h('ul', { class: 'df' }, ['Everything in this CPS is local: no internet connection is needed to edit your codeplug, repeaters, satellites, Studio or firmware.', 'The repeater directory is a bundled HearHam snapshot; orbit data is a bundled TLE snapshot. You can also import your own CSV, ZIP, TLE, picture or project file.', 'A few optional links (Radio check, AMSAT status, CHIRP download) and ZIP code lookup need the internet. Everything else works offline.', 'On the Firmware page you can flash a firmware from this git branch or any downloaded .bin or WaveX .html flasher file over the cable.', 'Studio\'s live preview runs the wave-s32 firmware locally in this browser.', 'Run cps/tools/build_offline.py to refresh the bundled firmware list and emulator after firmware changes.'].map(t => h('li', null, t)))),
  Card('Settings on the radio', null, h('ul', { class: 'df' }, ['Your work is kept in this browser. Save a project file to be sure.', 'Settings such as squelch, light and roger are changed on the radio itself.', 'Bluetooth works too, only slower: a start-up picture takes a few minutes.', 'The CPS writes lists, Studio, the picture and firmware. It never writes the factory\'s calibration or the update loader.'].map(t => h('li', null, t))))];
// CHIRP from nothing to a written radio. The drawings are of the places people miss: the model list and the window's title
const St = (t, ...k) => h('li', null, h('b', null, t), h('div', { class: 'sb' }, ...k));
const M = t => h('kbd', null, t);
const Chirp = () => [H('Use CHIRP with WaveX', 'Read and write your channels, tones and zone names from CHIRP. Works with WaveX 9.0 and newer.'),
  h('section', { class: 'card key' }, h('b', null, 'The one thing to remember'), h('p', null, 'In the Model list pick ', h('b', null, 'UV-32 WaveX'), ', not UV-32. UV-32 is CHIRP\'s own driver for Baofeng\'s firmware and can\'t talk to WaveX.')),
  Card('Set up, once', null, h('ol', { class: 'steps big' },
    St('Install CHIRP', 'Get the newest one from ', h('a', { href: 'https://chirpmyradio.com/projects/chirp/wiki/Download', target: '_blank', rel: 'noopener' }, 'chirpmyradio.com'), '. An old one may not know everything the driver needs.'),
    St('Download the WaveX driver', h('div', null, Lnk('down', 'wavex_uv32.py', DRV, { pri: 1, attr: { download: 'wavex_uv32.py' } })), 'Keep it in your Downloads folder. Don\'t open, rename or unpack it: CHIRP reads it as it is.'),
    St('Turn on Developer Mode', 'In CHIRP: ', M('Help'), ' › ', M('Developer Mode'), '. Then close CHIRP and open it again: only now does the File menu have Load Module.'))),
  Card('Every time you start CHIRP', null, h('ol', { class: 'steps big' },
    St('Load the driver', M('File'), ' › ', M('Load Module…'), '. CHIRP first shows a strong warning: it does that for every module that is not its own. Press Yes, then pick ', h('b', null, 'wavex_uv32.py'), ' in your Downloads.', h('div', { class: 'win' }, h('div', { class: 'wt' }, 'CHIRP **Module Loaded**')), 'Nothing else opens. When the title of the window says Module Loaded, it worked. CHIRP forgets it when you close it.'))),
  Card('Read the radio', null, h('ol', { class: 'steps big' },
    St('Get the radio ready', 'Turn it on, press Back until you see the frequency, push the cable all the way in. Close other tabs and programs that use the cable.'),
    St('Open the download window', M('Radio'), ' › ', M('Download from radio…')),
    St('Pick the port, the vendor and the model', h('div', { class: 'win' }, h('div', { class: 'wt' }, 'Communicate with radio'), h('div', { class: 'wb' }, [['Port', 'COM3: USB-SERIAL CH340'], ['Vendor', 'Baofeng']].map(([a, b]) => [h('span', null, a), h('i', null, b, h('u', null, '▾'))]), h('span', null, 'Model'), h('div', { class: 'wl2' }, h('i', null, 'UV-28Plus'), h('i', { class: 'no' }, 'UV-32', h('em', null, 'not this one')), h('i', { class: 'yes' }, 'UV-32 WaveX', h('em', null, 'this one')), h('i', null, 'UV-3R')))), 'The port is the one with your cable\'s name (CH340, CP210x or Prolific); its number can be another. UV-32 WaveX is in the list only while the driver is loaded.'),
    St('Press OK', 'Say Yes to the note that the driver is new, then OK on the next one. The radio shows what it is doing, and after some seconds your channels are in the table.'))),
  Card('Change and write', null, h('ol', { class: 'steps big' },
    St('Keep a copy first', M('File'), ' › ', M('Save As…'), '. That file brings your channels back if you don\'t like the result.'),
    St('Change what you like', 'Channels are in ', h('b', null, 'Memories'), ', zone names in ', h('b', null, 'Settings'), '. The zone of a channel: ', M('View'), ' › ', M('Show extra fields'), ', then the Zone column.'),
    St('Write it', M('Radio'), ' › ', M('Upload to radio…'), ', the same port and model, OK. Leave the radio on until it restarts by itself.'))),
  Card('It doesn\'t work', null, h('dl', { class: 'faq' }, [
    ['There is no Load Module in the File menu', 'Developer Mode is off, or CHIRP was not restarted after turning it on.'],
    ['The model list has no UV-32 WaveX', 'The driver is not loaded in this window. Load it again: CHIRP forgets it each time it closes.'],
    ['“Radio did not respond” or a clone error', 'Most often the model is UV-32 instead of UV-32 WaveX. If not: is the radio on its home screen, the cable all the way in, and every other program and tab that uses the cable closed?'],
    ['The port is not in the list', 'The computer doesn\'t see the cable: install its driver (CH340, CP210x or PL2303), then plug it in again.'],
    ['“This needs WaveX 9.0 or newer”', 'Update the radio on the Firmware page of this CPS first (cable), or with the branch flasher. Your channels stay.'],
    ['Loading the driver gives an error', 'Download it again, and update CHIRP. Still an error? Send us its text on Discord or GitHub.'],
    ['CHIRP has no settings, repeaters or pictures', 'Right: it does channels and zone names. Everything else is in this CPS.']].map(([a, b]) => [h('dt', null, a), h('dd', null, b)])))];
const PAGES = { Chirp, Radio, Codeplug, Repeaters, Satellites, Studio, Write, Firmware, Backups, Live, Guide };

// ---- drawing ------------------------------------------------------------------------------------------------------------------------------------------
let queued = false, last = '';
function paint() {
  queued = false; const p = page(); if (p !== 'Studio' && live) { if (live.api) live.api.running = false; live = null; }
  preact.render(h('div', { class: 'app' }, Side(), h('main', { class: cx('pg', p) , key: p }, PAGES[p]()), note && h('div', { class: cx('toast', note.bad && 'bad'), role: note.bad ? 'alert' : 'status' }, h('span', null, note.t), note.act && h('button', { type: 'button', onClick: () => { const f = note.act[1]; note = null; f(); draw(); } }, note.act[0]), h('button', { type: 'button', 'aria-label': 'Close', onClick: () => { note = null; draw(); } }, Ic('x', 14))), dlg && h('div', { class: 'veil', onKeyDown: e => { if (e.key === 'Escape') dlg.done(false); } }, h('div', { class: 'dlg', role: 'dialog', 'aria-modal': 'true', 'aria-label': dlg.title }, h('h2', null, dlg.title), h('p', null, dlg.text), Row(h('button', { type: 'button', class: 'btn pri', onClick: () => dlg.done(true) }, dlg.yes), h('button', { type: 'button', class: 'btn', onClick: () => dlg.done(false) }, 'Cancel'))))), $('#app'));
  if (p !== last) { const first = !last; last = p; document.title = (p === 'Radio' ? '' : (p === 'Write' ? 'Write to radio' : NAV.find(n => n[0] === p)[2]) + ' · ') + 'WaveX CPS for the UV-32'; if (!first) { scrollTo(0, 0); const t = $('h1'); if (t) t.focus({ preventScroll: true }); } }
}
function draw() { if (!queued) { queued = true; Promise.resolve().then(paint); } }
C.on(draw); addEventListener('hashchange', () => { U.imp = page() === 'Codeplug' ? U.imp : null; draw(); });
addEventListener('beforeunload', e => { if (S.busy) { e.preventDefault(); e.returnValue = ''; } });
addEventListener('keydown', e => { if (!(e.ctrlKey || e.metaKey) || e.target.closest('input:not([type=checkbox]),textarea,select')) return; if (e.key === 'z' && !e.shiftKey) { e.preventDefault(); C.undo(); } else if (e.key === 'y' || e.key === 'Z') { e.preventDefault(); C.redo(); } });
C.lastWork().then(w => { if (w && w.doc && w.doc.channels.length && !S.read) { U.work = w; draw(); } });
// a list left by the old channel editor, when there is nothing newer
try { const o = JSON.parse(localStorage.getItem('wx-channels-v1') || 'null'); if (o && Array.isArray(o.list) && o.list.length) { const d = C.docIn({ channels: o.list, zones: o.zones }); if (d.channels.length) U.old = { name: String(o.name || '').slice(0, 40), channels: d.channels, zones: d.zones }; } } catch (e) {}
draw();
})();
