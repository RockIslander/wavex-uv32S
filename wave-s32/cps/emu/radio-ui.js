/* The radio on the page: the real UV-32 photo with the emulated screen on its display and every key clickable.
   WaveXRadio.mount(element, {firmware: 'emu/fw.bin', photo: 'assets/radio.webp', signals: [...], keyboard: true}) */
(function () {
'use strict';
// positions in the 544 x 1120 radio photo (the studio photo from y 180 to 1300)
const PW = 544, PH = 1120, Y0 = 180;
const DISP = [155, 441, 240, 320];
const KEYS = {
  ok: [108, 815, 66, 140], back: [376, 815, 66, 140], up: [216, 815, 118, 43], down: [216, 912, 118, 43], p1: [193, 858, 73, 54], p2: [284, 858, 72, 54],
  '1': [108, 993, 98, 47], '2': [226, 993, 98, 47], '3': [344, 993, 98, 47], '4': [108, 1063, 98, 47], '5': [226, 1063, 98, 47], '6': [344, 1063, 98, 47],
  '7': [108, 1133, 98, 47], '8': [226, 1133, 98, 47], '9': [344, 1133, 98, 47], '*': [108, 1203, 98, 47], '0': [226, 1203, 98, 47], '#': [344, 1203, 98, 47],
  ptt: [-18, 525, 54, 280], side1: [-18, 862, 56, 56], side0: [-18, 956, 56, 56] };
const LABEL = { ok: 'Menu / OK', back: 'Back / home', up: 'Up', down: 'Down', p1: 'P1', p2: 'P2', ptt: 'Talk (hold)', side1: 'Top side key: channel / VFO (hold: channel menu)', side0: 'Lower side key: FM radio', '*': 'Star', '#': 'Hash' };
const KBD = { Enter: 'ok', Escape: 'back', Backspace: 'back', ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'p1', ArrowRight: 'p2', ' ': 'ptt', f: 'side0', F: 'side0', v: 'side1', V: 'side1', '*': '*', '#': '#' };
const MIN_HOLD = 90 * 96000;    // a press lasts at least 90 ms of the radio's own time, so a quick click counts once and never auto-repeats

const css = `
.wxr{position:relative;width:100%;aspect-ratio:${PW}/${PH};user-select:none;-webkit-user-select:none;touch-action:manipulation}
.wxr img.photo{position:absolute;inset:0;width:100%;height:100%;pointer-events:none;-webkit-mask-image:linear-gradient(to bottom,transparent 0,#000 7%,#000 94%,transparent 100%);mask-image:linear-gradient(to bottom,transparent 0,#000 7%,#000 94%,transparent 100%)}
.wxr canvas{position:absolute;image-rendering:pixelated;border-radius:2px}
.wxr .glare{position:absolute;pointer-events:none;background:linear-gradient(135deg,rgba(255,255,255,.10),rgba(255,255,255,0) 40%)}
.wxr button{position:absolute;background:transparent;border:0;border-radius:10px;cursor:pointer;padding:0}
.wxr button:hover{background:rgba(43,184,255,.16);box-shadow:0 0 0 2px rgba(43,184,255,.55) inset}
.wxr button.on{background:rgba(43,184,255,.32)}
.wxr button:focus-visible{outline:3px solid #2bb8ff;outline-offset:1px}
.wxr .side{border-radius:6px}
.wxr .boot{position:absolute;display:grid;place-items:center;color:#9db0c2;font:600 13px Inter,sans-serif;text-align:center;pointer-events:none}
.wxr .led{position:absolute;width:3.2%;aspect-ratio:1;border-radius:50%;top:19.2%;left:69%;background:#222;box-shadow:0 0 0 2px #111}
.wxr .led.rx{background:#3ccf6e;box-shadow:0 0 12px #3ccf6e}.wxr .led.tx{background:#ff3b30;box-shadow:0 0 14px #ff3b30}
`;
let cssDone = false;
function pct(v, of) { return (v / of * 100) + '%'; }

function mount(host, opts) {
  opts = opts || {};
  if (!cssDone) { const s = document.createElement('style'); s.textContent = css; document.head.appendChild(s); cssDone = true; }
  host.classList.add('wxr');
  host.innerHTML = '';
  const img = document.createElement('img'); img.className = 'photo'; img.src = opts.photo || 'assets/radio.webp'; img.alt = 'Baofeng UV-32 running WaveX'; host.appendChild(img);
  const cv = document.createElement('canvas'); cv.width = 240; cv.height = 320;
  Object.assign(cv.style, { left: pct(DISP[0], PW), top: pct(DISP[1] - Y0, PH), width: pct(DISP[2], PW), height: pct(DISP[3], PH) });
  host.appendChild(cv);
  const gl = document.createElement('div'); gl.className = 'glare'; Object.assign(gl.style, { left: cv.style.left, top: cv.style.top, width: cv.style.width, height: cv.style.height }); host.appendChild(gl);
  const boot = document.createElement('div'); boot.className = 'boot'; Object.assign(boot.style, { left: cv.style.left, top: cv.style.top, width: cv.style.width, height: cv.style.height }); boot.textContent = 'Loading WaveX…'; host.appendChild(boot);
  const ctx = cv.getContext('2d'), imgData = ctx.createImageData(240, 320);
  const btn = {};
  for (const k in KEYS) {
    const b = document.createElement('button'), r = KEYS[k];
    b.type = 'button'; b.setAttribute('aria-label', LABEL[k] || ('Key ' + k)); b.title = LABEL[k] || k;
    if (k === 'ptt' || k.startsWith('side')) b.className = 'side';
    Object.assign(b.style, { left: pct(r[0], PW), top: pct(r[1] - Y0, PH), width: pct(r[2], PW), height: pct(r[3], PH) });
    host.appendChild(b); btn[k] = b;
  }
  // A press is held until the firmware has really read the keypad a few times (it may be busy redrawing),
  // and quick taps wait their turn instead of overlapping, so no key is ever lost.
  const api = { emu: null, running: false, visible: true, onframe: null, held: new Map(), queue: [], lastUp: 0,
    press(k) { const e = api.emu; if (!e || api.queue.some(q => q.k === k && !q.up)) return;
      if (api.held.has(k)) { if (api.held.get(k).up && k !== 'ptt') { api.queue.push({ k, up: false }); } return; }
      const busy = [...api.held.values()].some(h => h.up && !h.hold) || (e.scans || 0) - api.lastUp < 2;
      if (busy && k !== 'ptt') { api.queue.push({ k, up: false }); btn[k] && btn[k].classList.add('on'); return; }
      api.down(k); },
    down(k) { const e = api.emu; e.press(k); api.held.set(k, { at: e.now, sc: e.scans || 0, up: false }); btn[k] && btn[k].classList.add('on'); },
    release(k) { const h = api.held.get(k); if (h && !h.up) { h.up = true; return; } const q = api.queue.find(q => q.k === k && !q.up); if (q) { q.up = true; return; } if (h) h.up = true; },
    tap(k) { api.press(k); api.release(k); },
    setSignals(list) { if (api.emu) api.emu.signals = list; },
    reset(clear) { if (clear) try { localStorage.removeItem('wavex-emu-settings'); } catch (e) {} start(); } };
  for (const k in btn) {
    const b = btn[k];
    b.addEventListener('pointerdown', ev => { ev.preventDefault(); b.setPointerCapture && b.setPointerCapture(ev.pointerId); api.press(k); });
    const up = () => api.release(k);
    b.addEventListener('pointerup', up); b.addEventListener('pointercancel', up); b.addEventListener('lostpointercapture', up);
    b.addEventListener('keydown', ev => { if (ev.key === 'Enter' || ev.key === ' ') { ev.preventDefault(); api.press(k); } });
    b.addEventListener('keyup', ev => { if (ev.key === 'Enter' || ev.key === ' ') api.release(k); });
  }
  if (opts.keyboard) {
    const map = ev => KBD[ev.key] || (/^[0-9]$/.test(ev.key) ? ev.key : null);
    window.addEventListener('keydown', ev => { if (ev.target.closest && ev.target.closest('input,select,textarea')) return; const k = map(ev); if (!k) return; ev.preventDefault(); if (!ev.repeat) api.press(k); });
    window.addEventListener('keyup', ev => { const k = map(ev); if (k) api.release(k); });
  }
  let fwBytes = null;
  function start() {
    api.held.clear(); api.queue = []; api.lastUp = 0; api.upAt = 0;
    let saved = null;
    try { const s = localStorage.getItem('wavex-emu-settings'); if (s && opts.remember !== false) saved = Uint8Array.from(atob(s), c => c.charCodeAt(0)); } catch (e) {}
    api.emu = new WaveXEmu(fwBytes, { signals: opts.signals || [], gps: opts.gps || null, settings: saved,
      onSettingsSaved: page => { if (opts.remember === false) return; try { let s = ''; page.forEach(b => s += String.fromCharCode(b)); localStorage.setItem('wavex-emu-settings', btoa(s)); } catch (e) {} } });
    api.held.clear(); for (const k in btn) btn[k].classList.remove('on');
    boot.style.display = 'none';
  }
  const go = bytes => { fwBytes = bytes; start(); api.running = true; requestAnimationFrame(loop); };
  if (window.WAVEX_FW) go(Uint8Array.from(atob(window.WAVEX_FW), c => c.charCodeAt(0)));
  else fetch(opts.firmware || 'emu/fw.bin').then(r => { if (!r.ok) throw new Error(r.status); return r.arrayBuffer(); }).then(buf => go(new Uint8Array(buf)))
    .catch(() => { boot.textContent = 'Could not load the firmware'; });
  if ('IntersectionObserver' in window) { const io = new IntersectionObserver(es => { api.visible = es[0].isIntersecting; }); io.observe(host); }
  document.addEventListener('visibilitychange', () => { if (!document.hidden && api.running) requestAnimationFrame(loop); });
  let lastT = 0, rate = 0;
  function loop(t) {
    if (!api.running || document.hidden) return;
    const e = api.emu;
    if (api.visible) {
      const dt = lastT ? Math.min(50, t - lastT) : 16; lastT = t;
      const n0 = e.now;
      for (let slice = 0; slice < 6; slice++) {                 // short slices, so a key is let go on time
        e.run(Math.min(12, dt * 0.7) / 6, dt / 6);
        for (const [k, h] of api.held) if (h.up && e.now - h.at >= MIN_HOLD && ((e.scans || 0) - h.sc >= 4 || e.now - h.at >= 8 * MIN_HOLD)) { e.release(k); api.held.delete(k); api.lastUp = e.scans || 0; api.upAt = e.now; btn[k] && btn[k].classList.remove('on'); }
        if (api.queue.length && !api.held.size && ((e.scans || 0) - api.lastUp >= 3 || e.now - (api.upAt || 0) >= 4 * MIN_HOLD)) { const q = api.queue.shift(); api.down(q.k); if (q.up) api.held.get(q.k).up = true; }
      }
      rate = rate * 0.9 + ((e.now - n0) / 96000 / dt) * 0.1;     // radio time per real time: 1 = real speed
      if (e.frameDirty) { e.paint(imgData.data); ctx.putImageData(imgData, 0, 0); }
      if (api.onframe) api.onframe(e, rate);
    } else lastT = 0;
    requestAnimationFrame(loop);
  }
  return api;
}
window.WaveXRadio = { mount, LABEL };
})();
