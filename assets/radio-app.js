/* WaveX My Radio page: tabs, local storage and radio actions. GPL-3.0. */
(function () {
  'use strict';
  const D = window.WXData, R = window.WXRadio;
  const $ = sel => document.querySelector(sel);
  const $$ = sel => Array.from(document.querySelectorAll(sel));
  const esc = value => String(value == null ? '' : value).replace(/[&<>"']/g, c => (
    { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]
  ));
  const toNum = (value, fallback) => {
    const n = typeof value === 'number' ? value : parseFloat(value);
    return Number.isFinite(n) ? n : (fallback == null ? 0 : fallback);
  };
  const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
  const round5 = v => Math.round(v * 1e5) / 1e5;

  const KEYS = {
    channels: 'uv32.radio.channels.v1',
    repeaters: 'uv32.radio.repeaters.v1',
    sats: 'uv32.radio.sats.v1',
    days: 'uv32.radio.days.v1',
    loc: 'uv32.radio.loc.v1',
    via: 'uv32.radio.via.v1',
    banks: 'uv32.radio.banks.v1',
    bankNames: 'uv32.radio.banknames.v1',
    fm: 'uv32.radio.fm.v1'
  };
  const store = {
    get(key, fallback) {
      try { const raw = localStorage.getItem(key); return raw == null ? fallback : JSON.parse(raw); }
      catch (e) { return fallback; }
    },
    set(key, value) { try { localStorage.setItem(key, JSON.stringify(value)); } catch (e) {} },
    del(key) { try { localStorage.removeItem(key); } catch (e) {} }
  };

  /* ---- state ---- */
  function normalizeChannel(raw) {
    const ch = D.blankChannel();
    if (!raw || typeof raw !== 'object') return ch;
    ch.name = D.sanitizeName(raw.name == null ? '' : raw.name);
    ch.freq = round5(toNum(raw.freq, 0));
    ch.duplex = (raw.duplex === '+' || raw.duplex === '-' || raw.duplex === 'off') ? raw.duplex : '';
    ch.offset = Math.abs(round5(toNum(raw.offset, 0)));
    ch.tone = (raw.tone === 'Tone' || raw.tone === 'DTCS') ? raw.tone : '';
    ch.toneVal = ch.tone ? String(raw.toneVal == null ? '' : raw.toneVal) : '';
    ch.skip = raw.skip ? 1 : 0;
    ch.bank = clamp(Math.trunc(toNum(raw.bank != null ? raw.bank : raw.zone, 0)), 0, D.BANK_COUNT);
    ch.mode = clamp(Math.trunc(toNum(raw.mode, 0)), 0, 4);
    ch.power = clamp(Math.trunc(toNum(raw.power, 0)), 0, 3);
    ch.rxTone = (raw.rxTone === 'none' || raw.rxTone === 'Tone' || raw.rxTone === 'DTCS') ? raw.rxTone : '';
    ch.rxVal = (ch.rxTone === 'Tone' || ch.rxTone === 'DTCS') ? String(raw.rxVal == null ? '' : raw.rxVal) : '';
    ch.txInv = ch.tone === 'DTCS' && raw.txInv ? 1 : 0;
    ch.rxInv = ch.rxTone === 'DTCS' && raw.rxInv ? 1 : 0;
    return ch;
  }
  function normalizeFm(raw) { return D.normalizeFmChannel(raw); }
  function defaultSats() {
    return [
      { on: 1, name: 'ISS', norad: 25544, down: 437.8, up: 145.99, tone: 67 },
      { on: 1, name: 'SO-50', norad: 27607, down: 436.795, up: 145.85, tone: 67 },
      { on: 1, name: 'PO-101', norad: 43678, down: 145.9, up: 437.5, tone: 141.3 },
      { on: 0, name: 'AO-91', norad: 43017, down: 145.96, up: 435.25, tone: 67 }
    ];
  }
  function normalizeSat(raw) {
    const sat = { on: 0, name: '', norad: 0, down: 0, up: 0, tone: 0 };
    if (!raw || typeof raw !== 'object') return sat;
    sat.on = raw.on ? 1 : 0;
    sat.name = String(raw.name == null ? '' : raw.name).replace(/[^\x20-\x7e]/g, '').slice(0, 7);
    const id = Math.trunc(toNum(raw.norad, 0));
    sat.norad = id > 0 ? Math.min(99999, id) : 0;
    sat.down = Math.max(0, toNum(raw.down, 0));
    sat.up = Math.max(0, toNum(raw.up, 0));
    sat.tone = Math.max(0, toNum(raw.tone, 0));
    return sat;
  }
  function normalizeRepeaters(raw) {
    if (!Array.isArray(raw)) return [];
    return raw.filter(r => r && typeof r === 'object').map(r => {
      const lat = toNum(r.lat, NaN), lon = toNum(r.lon, NaN);
      return {
        freq10: Math.round(toNum(r.freq10, 0)),
        shift10: Math.round(toNum(r.shift10, 0)),
        lat, lon,
        tone: clamp(Math.trunc(toNum(r.tone, 0)), 0, 50),
        call: String(r.call == null ? '' : r.call).toUpperCase().replace(/[^A-Z0-9/]/g, '').slice(0, 6),
        place: String(r.place == null ? '' : r.place).replace(/[^\x20-\x7e]/g, '').slice(0, 24)
      };
    }).filter(r => r.freq10 > 0 && Number.isFinite(r.lat) && Number.isFinite(r.lon) && Math.abs(r.lat) <= 90 && Math.abs(r.lon) <= 180);
  }

  function normalizeBankSel(raw) {
    return clamp(Math.trunc(toNum(raw, 0)), 0, D.BANK_MASK);
  }
  function normalizeBankNames(raw) {
    const list = Array.isArray(raw) ? raw : [];
    return Array.from({ length: D.BANK_COUNT }, (_, k) => D.sanitizeBankName(list[k] == null ? '' : list[k]));
  }
  const state = {
    channels: [], listName: '', openRow: -1, fmChannels: [],
    bankSel: normalizeBankSel(store.get(KEYS.banks, 0)),
    bankNames: normalizeBankNames(store.get(KEYS.bankNames, [])), openBank: null,
    repeaters: [], sats: defaultSats(), daysAhead: 14, passes: null,
    loc: null, rev: 0
  };
  const savedChannels = store.get(KEYS.channels, null);
  if (savedChannels && Array.isArray(savedChannels.list)) {
    state.channels = savedChannels.list.map(normalizeChannel);
    state.listName = typeof savedChannels.name === 'string' ? savedChannels.name : '';
    if (typeof savedChannels.extra === 'boolean') state.includeExtras = savedChannels.extra;
  }
  if (state.includeExtras == null) state.includeExtras = true;
  state.repeaters = normalizeRepeaters(store.get(KEYS.repeaters, []));
  const savedFm = store.get(KEYS.fm, []);
  state.fmChannels = Array.isArray(savedFm) ? savedFm.map(normalizeFm) : [];
  const savedSats = store.get(KEYS.sats, null);
  state.sats = Array.isArray(savedSats) ? savedSats.slice(0, D.SAT_MAX).map(normalizeSat) : defaultSats();
  state.daysAhead = store.get(KEYS.days, 14) === 7 || store.get(KEYS.days, 14) === '7' ? 7 : 14;
  const savedLoc = store.get(KEYS.loc, null);
  if (savedLoc && Number.isFinite(Number(savedLoc.lat)) && Number.isFinite(Number(savedLoc.lon)) &&
      Math.abs(Number(savedLoc.lat)) <= 90 && Math.abs(Number(savedLoc.lon)) <= 180) {
    state.loc = { lat: Number(savedLoc.lat), lon: Number(savedLoc.lon) };
  }

  let busy = false, computing = false;

  /* ---- shared helpers ---- */
  function setLocalMessage(target, text, cls) {
    const el = typeof target === 'string' ? $(target) : target;
    if (!el) return;
    el.textContent = text || '';
    el.className = 'local-msg' + (text && cls ? ' ' + cls : '');
  }
  function downloadBlob(name, blob) {
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url; a.download = name;
    document.body.appendChild(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1500);
  }
  const linkUI = {
    say(text, cls) {
      const el = $('#statusMsg');
      el.textContent = text || '';
      el.className = 'status' + (cls ? ' ' + cls : '');
    },
    prog(fraction, word) {
      const meter = $('#meter'), fillEl = $('#meterFill'), msg = $('#statusMsg');
      if (fraction == null || fraction < 0) { meter.hidden = true; fillEl.style.width = '0%'; return; }
      meter.hidden = false;
      const pct = Math.round(clamp(fraction, 0, 1) * 100);
      fillEl.style.width = pct + '%';
      msg.textContent = (word || 'Working') + '… ' + pct + '%';
      msg.className = 'status';
    }
  };
  function currentVia() {
    const checked = $$('input[name="via"]').find(i => i.checked);
    return checked ? checked.value : 'cable';
  }
  async function runRadio(fn) {
    if (busy) { linkUI.say('Wait for the current radio action to finish.', 'warn'); return undefined; }
    busy = true;
    document.body.classList.add('busy');
    syncAllButtons();
    try { return await R.session(currentVia(), linkUI, fn); }
    finally {
      busy = false;
      document.body.classList.remove('busy');
      syncAllButtons();
    }
  }
  function syncAllButtons() {
    syncChannelsButtons();
    syncFmButtons();
    const rpSend = $('#rpSend'); if (rpSend) rpSend.disabled = busy || !state.repeaters.length;
    const stSend = $('#stSend'); if (stSend) stSend.disabled = busy || !state.passes || !state.passes.passes.length;
    ['toolsLook', 'toolsBackup', 'toolsRead', 'toolsRemove', 'bankSend', 'bankNamesSend', 'bankNamesRead'].forEach(id => {
      const el = $('#' + id); if (el) el.disabled = busy;
    });
    const stGet = $('#stGet'); if (stGet) stGet.disabled = busy || computing;
  }
  function updateSatBadge() {
    const enabled = state.sats.filter(s => s.on && s.norad > 0 && s.down > 0).length;
    const badge = $('#badgeSatellites');
    if (badge) {
      badge.textContent = String(enabled);
      badge.title = enabled + ' satellite' + (enabled === 1 ? '' : 's') + ' ticked for passes';
    }
  }

  /* ---- tabs ---- */
  const TABS = ['channels', 'fm', 'repeaters', 'satellites', 'radio'];
  const tabButtons = $$('.tab-btn');
  const panels = $$('.panel');
  function normalizeTab(name) { return name === 'tools' ? 'radio' : name; }
  function setTab(name, updateHash) {
    if (!TABS.includes(name)) name = 'channels';
    tabButtons.forEach(btn => {
      const active = btn.dataset.tab === name;
      btn.setAttribute('aria-selected', active ? 'true' : 'false');
      btn.tabIndex = active ? 0 : -1;
    });
    panels.forEach(panel => { panel.hidden = panel.id !== 'panel-' + name; });
    if (updateHash !== false) {
      try { history.replaceState(null, '', '#' + name); } catch (e) {}
    }
  }
  tabButtons.forEach(btn => btn.addEventListener('click', () => setTab(btn.dataset.tab)));
  const tablist = $('.tabs');
  if (tablist) {
    tablist.addEventListener('keydown', event => {
      const index = tabButtons.indexOf(document.activeElement);
      if (index < 0) return;
      let next = -1;
      if (event.key === 'ArrowRight') next = (index + 1) % tabButtons.length;
      else if (event.key === 'ArrowLeft') next = (index - 1 + tabButtons.length) % tabButtons.length;
      else if (event.key === 'Home') next = 0;
      else if (event.key === 'End') next = tabButtons.length - 1;
      if (next >= 0) { event.preventDefault(); tabButtons[next].focus(); setTab(tabButtons[next].dataset.tab); }
    });
  }
  document.addEventListener('click', event => {
    const removeLink = event.target.closest('[data-goto-remove]');
    if (removeLink) {
      event.preventDefault();
      const sel = $('#toolsRmSel');
      sel.value = removeLink.dataset.gotoRemove;
      setTab('radio');
      sel.focus();
      return;
    }
    const tabLink = event.target.closest('[data-goto-tab]');
    if (tabLink) { event.preventDefault(); setTab(tabLink.dataset.gotoTab); }
  });
  window.addEventListener('hashchange', () => {
    const name = normalizeTab(location.hash.slice(1));
    if (TABS.includes(name)) setTab(name, false);
  });

  /* ---- connection bar ---- */
  $$('input[name="via"]').forEach(input => {
    input.addEventListener('change', () => { if (input.checked) store.set(KEYS.via, input.value); });
  });
  const savedVia = store.get(KEYS.via, 'cable');
  if (savedVia === 'bt' && navigator.bluetooth) {
    const btInput = $$('input[name="via"]').find(i => i.value === 'bt');
    if (btInput) btInput.checked = true;
  }

  /* ---- location (shared by Repeaters and Satellites) ---- */
  const latInputs = $$('[data-loc="lat"]');
  const lonInputs = $$('[data-loc="lon"]');
  const locMsgs = $$('[data-loc="msg"]');
  function setLocInputs(loc) {
    latInputs.forEach(i => { i.value = loc ? String(loc.lat) : ''; });
    lonInputs.forEach(i => { i.value = loc ? String(loc.lon) : ''; });
    setLocInvalid(false);
  }
  function setLocInvalid(flag) {
    latInputs.concat(lonInputs).forEach(i => {
      if (flag) i.setAttribute('aria-invalid', 'true'); else i.removeAttribute('aria-invalid');
    });
  }
  function parseLocInputs() {
    const latRaw = latInputs[0] ? latInputs[0].value.trim() : '';
    const lonRaw = lonInputs[0] ? lonInputs[0].value.trim() : '';
    if (latRaw === '' && lonRaw === '') return { empty: true, valid: false, loc: null };
    const lat = parseFloat(latRaw.replace(',', '.'));
    const lon = parseFloat(lonRaw.replace(',', '.'));
    if (!Number.isFinite(lat) || !Number.isFinite(lon) || Math.abs(lat) > 90 || Math.abs(lon) > 180) {
      return { empty: false, valid: false, loc: null };
    }
    return { empty: false, valid: true, loc: { lat, lon } };
  }
  function locationChanged(a, b) {
    return !a || !b || Math.abs(a.lat - b.lat) > 1e-9 || Math.abs(a.lon - b.lon) > 1e-9;
  }
  function refreshLocationDependents(oldLoc, newLoc) {
    renderRepeaters();
    if (state.passes && locationChanged(oldLoc, newLoc)) {
      invalidatePasses('Location changed. Work out the passes again.');
    }
  }
  function commitLocation() {
    const parsed = parseLocInputs();
    setLocInvalid(!parsed.empty && !parsed.valid);
    if (parsed.empty) {
      locMsgs.forEach(m => setLocalMessage(m, '', ''));
      const old = state.loc;
      state.loc = null;
      store.del(KEYS.loc);
      if (old) { state.rev++; refreshLocationDependents(old, null); }
      return;
    }
    if (!parsed.valid) {
      locMsgs.forEach(m => setLocalMessage(m, 'Enter latitude between -90 and 90 and longitude between -180 and 180.', 'bad'));
      return;
    }
    locMsgs.forEach(m => setLocalMessage(m, '', ''));
    const old = state.loc;
    state.loc = parsed.loc;
    store.set(KEYS.loc, parsed.loc);
    if (locationChanged(old, parsed.loc)) {
      state.rev++;
      refreshLocationDependents(old, parsed.loc);
    } else renderRepeaters();
  }
  latInputs.forEach(input => {
    input.addEventListener('input', () => latInputs.forEach(other => { if (other !== input) other.value = input.value; }));
    input.addEventListener('change', commitLocation);
  });
  lonInputs.forEach(input => {
    input.addEventListener('input', () => lonInputs.forEach(other => { if (other !== input) other.value = input.value; }));
    input.addEventListener('change', commitLocation);
  });
  $$('[data-loc="me"]').forEach(btn => {
    btn.addEventListener('click', () => {
      const card = btn.closest('.card');
      const msg = card ? card.querySelector('[data-loc="msg"]') : null;
      if (!navigator.geolocation) {
        setLocalMessage(msg, 'This browser cannot tell where it is. Type the numbers in.', 'bad');
        return;
      }
      setLocalMessage(msg, 'Asking the browser…', '');
      navigator.geolocation.getCurrentPosition(position => {
        latInputs.forEach(i => { i.value = position.coords.latitude.toFixed(4); });
        lonInputs.forEach(i => { i.value = position.coords.longitude.toFixed(4); });
        setLocInvalid(false);
        commitLocation();
        locMsgs.forEach(m => setLocalMessage(m, '', ''));
      }, () => {
        setLocalMessage(msg, 'No position from the browser. Type the numbers in.', 'bad');
      }, { timeout: 10000, maximumAge: 600000 });
    });
  });
  setLocInputs(state.loc);

  /* ---- focus retention across table re-renders ---- */
  function controlRef(el, bodySel) {
    if (!el || !el.closest) return null;
    const bodyEl = $(bodySel);
    const tr = el.closest('tr[data-i]');
    if (!bodyEl || !tr || !bodyEl.contains(tr)) return null;
    const field = el.dataset.field != null ? el.dataset.field : el.dataset.k;
    if (!field || field === 'remove') return null;
    return { i: tr.dataset.i, more: tr.classList.contains('more-row'), field };
  }
  function restoreControl(ref, bodySel) {
    if (!ref) return;
    const tr = $$(bodySel + ' tr[data-i="' + ref.i + '"]').find(r => r.classList.contains('more-row') === !!ref.more);
    if (!tr) return;
    const attr = bodySel === '#stBody' ? 'data-k' : 'data-field';
    const el = tr.querySelector('[' + attr + '="' + ref.field + '"]');
    if (el && !el.disabled) { try { el.focus({ preventScroll: true }); } catch (e) { el.focus(); } }
  }

  /* ---- channels ---- */
  function saveChannels() {
    store.set(KEYS.channels, { name: state.listName, list: state.channels, extra: state.includeExtras !== false });
  }
  function freqText(freq) {
    if (!freq) return '';
    const scaled = freq * 1e4;
    return freq.toFixed(Math.abs(scaled - Math.round(scaled)) > 1e-6 ? 5 : 4);
  }
  /* ---- scan banks ---- */
  function saveBanks() { store.set(KEYS.banks, state.bankSel & D.BANK_MASK); }
  function saveBankNames() { store.set(KEYS.bankNames, state.bankNames.slice()); }
  function setBankNamesState(names) {
    state.bankNames = normalizeBankNames(names);
    saveBankNames();
  }
  function bankLabel(n) { return state.bankNames[n - 1] || 'Bank ' + n; }
  function setBankName(n, value) {
    if (state.bankNames[n - 1] === value) return;
    state.bankNames[n - 1] = value;
    saveBankNames();
    const title = $('#bankEditorTitle');
    if (state.openBank === n && title) title.textContent = 'Edit ' + bankLabel(n);
  }
  function setBankSel(mask) {
    state.bankSel = normalizeBankSel(mask);
    saveBanks();
    setLocalMessage('#bankMsg', '', '');
    renderBanks();
  }
  function bankOn(n) { return !!(state.bankSel & (1 << (n - 1))); }
  function bankSelectionText(mask) {
    if (!mask) return 'No banks on: scan all channels';
    const nums = [];
    for (let n = 1; n <= D.BANK_COUNT; n++) if (mask & (1 << (n - 1))) nums.push(n);
    if (nums.length === D.BANK_COUNT) return `All ${D.BANK_COUNT} banks on`;
    return 'Bank' + (nums.length === 1 ? ' ' : 's ') + nums.join(', ') + ' on';
  }
  function renderBankEditor() {
    const ed = $('#bankEditor');
    if (!ed) return;
    const n = state.openBank;
    if (!n) { ed.hidden = true; return; }
    ed.hidden = false;
    const title = $('#bankEditorTitle');
    if (title) title.textContent = 'Edit ' + bankLabel(n);
    const members = [];
    state.channels.forEach((c, i) => { if (c.bank === n) members.push({ c, i }); });
    const membersEl = $('#bankMembers');
    if (membersEl) {
      membersEl.innerHTML = members.length
        ? members.map(({ c, i }) => `<div class="bank-member" data-i="${i}">
            <span class="mono">#${i + 1}</span>
            <span class="name">${esc(c.name || 'Channel ' + (i + 1))}</span>
            <span class="mono bank-freq">${esc(freqText(c.freq))}${c.freq ? ' MHz' : ''}</span>
            <button type="button" class="btn ghost-danger bank-remove-btn" data-bank-remove="${i}" aria-label="Remove channel ${i + 1} from ${esc(bankLabel(n))}">Remove</button>
          </div>`).join('')
        : `<div class="bank-empty">No channels in ${esc(bankLabel(n))} yet. Add one below, or set the Bank column in the channel list.</div>`;
    }
    const sel = $('#bankAddSel'), addBtn = $('#bankAddBtn');
    if (!sel || !addBtn) return;
    const previous = sel.value;
    const opts = [];
    state.channels.forEach((c, i) => {
      if (c.bank === n) return;
      const label = `#${i + 1} ${c.name || 'Channel ' + (i + 1)}` + (c.freq ? ' — ' + freqText(c.freq) + ' MHz' : '') + (c.bank ? ' (now Bank ' + c.bank + ')' : '');
      opts.push(`<option value="${i}">${esc(label)}</option>`);
    });
    if (opts.length) {
      sel.innerHTML = opts.join('');
      if (previous && state.channels[+previous] && state.channels[+previous].bank !== n) sel.value = previous;
      sel.disabled = false;
      addBtn.disabled = false;
    } else {
      sel.innerHTML = `<option value="">${state.channels.length ? 'Every channel is already in this bank' : 'No channels yet'}</option>`;
      sel.disabled = true;
      addBtn.disabled = true;
    }
  }
  function renderBanks() {
    const grid = $('#bankGrid');
    if (!grid) return;
    if (state.openBank != null && (state.openBank < 1 || state.openBank > D.BANK_COUNT)) state.openBank = null;
    const active = document.activeElement;
    let ref = null;
    if (active && grid.contains(active) && active.dataset) {
      if (active.dataset.bankOn) ref = { on: active.dataset.bankOn };
      else if (active.dataset.bankEdit) ref = { edit: active.dataset.bankEdit };
      else if (active.dataset.bankName) ref = { name: active.dataset.bankName };
    }
    const counts = new Array(D.BANK_COUNT + 1).fill(0);
    state.channels.forEach(c => { if (c.bank >= 1 && c.bank <= D.BANK_COUNT) counts[c.bank]++; });
    grid.innerHTML = Array.from({ length: D.BANK_COUNT }, (_, k) => {
      const n = k + 1, on = bankOn(n), count = counts[n], editing = state.openBank === n;
      const countText = count + ' channel' + (count === 1 ? '' : 's');
      const name = state.bankNames[n - 1] || '';
      return `<div class="bank-tile${on ? ' is-on' : ''}" data-bank="${n}">
        <div class="bank-tile-head">
          <label class="bank-on"><input type="checkbox" data-bank-on="${n}"${on ? ' checked' : ''} aria-label="Scan Bank ${n}"><span>Bank ${n}</span></label>
          <span class="bank-tile-count">${countText}</span>
        </div>
        <div class="bank-name-field">
          <input class="bank-name-input" type="text" data-bank-name="${n}" value="${esc(name)}" maxlength="${D.BANK_NAME_MAX}" placeholder="Add a name" aria-label="Name for Bank ${n} (up to ${D.BANK_NAME_MAX} characters)" autocomplete="off" spellcheck="false">
        </div>
        <div class="bank-tile-foot">
          <span class="small dim bank-state">${on ? 'In scan' : 'Not in scan'}</span>
          <button type="button" class="btn bank-edit-btn" data-bank-edit="${n}" aria-expanded="${editing}" aria-controls="bankEditor">${editing ? 'Editing' : 'Edit'}</button>
        </div>
      </div>`;
    }).join('');
    if (ref) {
      const sel = ref.on ? `input[data-bank-on="${ref.on}"]`
        : ref.edit ? `button[data-bank-edit="${ref.edit}"]`
        : `input[data-bank-name="${ref.name}"]`;
      const el = grid.querySelector(sel);
      if (el) {
        try { el.focus({ preventScroll: true }); } catch (e) { el.focus(); }
        if (ref.name) { try { el.setSelectionRange(el.value.length, el.value.length); } catch (e) {} }
      }
    }
    const summary = $('#bankSummary');
    if (summary) {
      const none = state.channels.filter(c => !c.bank).length;
      let text = bankSelectionText(state.bankSel) + '.';
      if (!state.bankSel) {
        text += none
          ? ` ${none} channel${none === 1 ? '' : 's'} with no bank ${none === 1 ? 'is' : 'are'} scanned too.`
          : ' Every channel is scanned.';
      } else if (none) {
        text += ` ${none} channel${none === 1 ? '' : 's'} with no bank ${none === 1 ? 'is' : 'are'} skipped while banks are on.`;
      }
      summary.textContent = text;
    }
    renderBankEditor();
  }
  function toneOptionsHtml(kind, value) {
    if (kind === 'Tone') {
      return D.TONE_LABELS.map(t => `<option value="${t}"${t === String(value) ? ' selected' : ''}>${t}</option>`).join('');
    }
    if (kind === 'DTCS') {
      return D.DCS.map(c => `<option value="${c}"${c === String(value) ? ' selected' : ''}>${c}</option>`).join('');
    }
    return '<option value="">—</option>';
  }
  function rowHtml(ch, i) {
    const problems = D.channelProblems(ch);
    const isOpen = state.openRow === i;
    const hasExtra = !!(ch.mode || ch.power || ch.rxTone || ch.txInv || ch.rxInv);
    const offsetActive = ch.duplex === '+' || ch.duplex === '-';
    const offsetValue = offsetActive ? (ch.offset ? String(ch.offset) : '') : '';
    let html = `<tr data-i="${i}"${problems.length ? ' class="row-bad"' : ''}>
      <td class="num-cell">${i + 1}</td>
      <td><input class="cell-input" data-field="name" value="${esc(ch.name)}" maxlength="11" aria-label="Name of channel ${i + 1}" autocomplete="off" spellcheck="false"></td>
      <td><input class="cell-input num-input" data-field="freq" value="${esc(freqText(ch.freq))}" inputmode="decimal" aria-label="Frequency of channel ${i + 1} in MHz" autocomplete="off"></td>
      <td><select class="cell-select" data-field="duplex" aria-label="Shift of channel ${i + 1}">${[['', 'Simplex'], ['+', '+ offset'], ['-', '− offset'], ['off', 'Listen only']].map(([v, l]) => `<option value="${v}"${ch.duplex === v ? ' selected' : ''}>${l}</option>`).join('')}</select></td>
      <td><input class="cell-input num-input" data-field="offset" value="${esc(offsetValue)}" inputmode="decimal" aria-label="Offset of channel ${i + 1} in MHz" ${offsetActive ? '' : 'disabled'} autocomplete="off"></td>
      <td><select class="cell-select" data-field="tone" aria-label="Tone type of channel ${i + 1}">${[['', 'None'], ['Tone', 'CTCSS'], ['DTCS', 'DCS']].map(([v, l]) => `<option value="${v}"${ch.tone === v ? ' selected' : ''}>${l}</option>`).join('')}</select></td>
      <td><select class="cell-select" data-field="toneVal" aria-label="Tone or code of channel ${i + 1}" ${ch.tone ? '' : 'disabled'}>${toneOptionsHtml(ch.tone, ch.toneVal)}</select></td>
      <td><label class="scan-check"><input type="checkbox" data-field="scan" ${ch.skip ? '' : 'checked'} aria-label="Scan channel ${i + 1}"><span class="sr-only">Scan</span></label></td>
      <td><select class="cell-select" data-field="bank" aria-label="Scan bank of channel ${i + 1}"><option value="0">—</option>${Array.from({ length: D.BANK_COUNT }, (_, k) => k + 1).map(b => `<option value="${b}"${ch.bank === b ? ' selected' : ''}>Bank ${b}</option>`).join('')}</select></td>
      <td class="acts"><button type="button" class="row-btn${hasExtra ? ' has-extra' : ''}" data-act="more" aria-label="Mode, power and receive tone for channel ${i + 1}" aria-expanded="${isOpen}" title="Mode, power and receive tone">⋯</button><button type="button" class="row-btn" data-act="up" aria-label="Move channel ${i + 1} up" title="Move up"${i === 0 ? ' disabled' : ''}>↑</button><button type="button" class="row-btn" data-act="down" aria-label="Move channel ${i + 1} down" title="Move down"${i === state.channels.length - 1 ? ' disabled' : ''}>↓</button><button type="button" class="row-btn del" data-act="del" aria-label="Delete channel ${i + 1}" title="Delete">×</button></td>
    </tr>`;
    if (isOpen) {
      const rxValue = (ch.rxTone === 'Tone' || ch.rxTone === 'DTCS')
        ? `<label>Receive value <select class="cell-select more-select" data-field="rxVal" aria-label="Receive tone or code">${toneOptionsHtml(ch.rxTone, ch.rxVal)}</select></label>`
        : '';
      html += `<tr class="more-row" data-i="${i}"><td colspan="10">
        <div class="more-controls">
          <label>Receive mode <select class="cell-select more-select" data-field="mode" aria-label="Receive mode">${D.MODES.map((m, k) => `<option value="${k}"${ch.mode === k ? ' selected' : ''}>${k ? m : "Auto (the radio's setting)"}</option>`).join('')}</select></label>
          <label>Power (ignored) <select class="cell-select more-select" data-field="power" aria-label="Power (ignored by scanner)">${D.POWERS.map((p, k) => `<option value="${k}"${ch.power === k ? ' selected' : ''}>${esc(p)}</option>`).join('')}</select></label>
          <label>Receive tone <select class="cell-select more-select" data-field="rxTone" aria-label="Receive tone">${[['', "The radio's Ch squelch"], ['none', 'None (open)'], ['Tone', 'CTCSS'], ['DTCS', 'DCS']].map(([v, l]) => `<option value="${v}"${ch.rxTone === v ? ' selected' : ''}>${esc(l)}</option>`).join('')}</select></label>
          ${rxValue}
          ${ch.tone === 'DTCS' ? `<label class="check-inline"><input type="checkbox" data-field="txInv" ${ch.txInv ? 'checked' : ''}> DCS polarity inverted</label>` : ''}
          ${ch.rxTone === 'DTCS' ? `<label class="check-inline"><input type="checkbox" data-field="rxInv" ${ch.rxInv ? 'checked' : ''}> Listen for DCS inverted</label>` : ''}
        </div>
        <p class="more-note">For this channel only. The scanner firmware is receive only: power is ignored; tone, receive tone, mode and DCS polarity are used for listening.</p>
      </td></tr>`;
    }
    if (problems.length) {
      html += `<tr class="warn-row"><td colspan="10">${problems.map(p => `<div>${esc(p)}</div>`).join('')}</td></tr>`;
    }
    return html;
  }
  function syncChannelsButtons() {
    const hasBad = state.channels.some(c => D.channelProblems(c).length > 0);
    const over = state.channels.length > D.MAX_CHANNELS;
    const send = $('#chSend'), exp = $('#chExport'), read = $('#chRead');
    if (send) send.disabled = busy || !state.channels.length || hasBad || over;
    if (exp) exp.disabled = !state.channels.length;
    if (read) read.disabled = busy;
  }
  function renderChannels() {
    if (state.openRow >= state.channels.length) state.openRow = -1;
    const body = $('#chBody');
    body.innerHTML = state.channels.map((c, i) => rowHtml(c, i)).join('') ||
      '<tr><td colspan="10" class="empty-cell">No channels yet. Import a CSV, add one, or add the 32 built-in channels.</td></tr>';
    let bad = 0;
    state.channels.forEach(c => { if (D.channelProblems(c).length) bad++; });
    const over = state.channels.length > D.MAX_CHANNELS;
    const count = $('#chCount');
    count.textContent = `${state.channels.length} of ${D.MAX_CHANNELS} channels`;
    count.className = 'count' + ((over || bad) ? ' bad' : state.channels.length ? ' ok' : '');
    const note = $('#chNote');
    note.textContent = over ? `Too many: the radio holds ${D.MAX_CHANNELS} of your own channels (plus 10 built in). Remove ${state.channels.length - D.MAX_CHANNELS}.`
      : bad ? `${bad} channel${bad > 1 ? 's need' : ' needs'} fixing (marked in red).`
      : state.channels.length ? 'Ready to send.' : '';
    note.className = 'note' + ((over || bad) ? ' bad' : state.channels.length ? ' ok' : '');
    $('#badgeChannels').textContent = String(state.channels.length);
    const extra = $('#chExtra'); if (extra) extra.checked = state.includeExtras !== false;
    syncChannelsButtons();
    saveChannels();
    renderBanks();
  }
  function clearChannelMessage() { setLocalMessage('#chMsg', '', ''); }
  $('#bankGrid').addEventListener('input', event => {
    const input = event.target.closest('input[data-bank-name]');
    if (!input) return;
    const n = +input.dataset.bankName;
    const raw = D.cleanBankName(input.value);
    if (raw !== input.value) input.value = raw;
    setBankName(n, raw);
  });
  $('#bankGrid').addEventListener('change', event => {
    const nameInput = event.target.closest('input[data-bank-name]');
    if (nameInput) {
      const n = +nameInput.dataset.bankName;
      const clean = D.sanitizeBankName(nameInput.value);
      nameInput.value = clean;
      setBankName(n, clean);
      return;
    }
    const cb = event.target.closest('input[data-bank-on]');
    if (!cb) return;
    const n = +cb.dataset.bankOn;
    setBankSel(cb.checked ? state.bankSel | (1 << (n - 1)) : state.bankSel & ~(1 << (n - 1)));
  });
  $('#bankGrid').addEventListener('click', event => {
    const btn = event.target.closest('button[data-bank-edit]');
    if (!btn) return;
    const n = +btn.dataset.bankEdit;
    state.openBank = state.openBank === n ? null : n;
    setLocalMessage('#bankMsg', '', '');
    renderBanks();
  });
  $('#bankAllOn').addEventListener('click', () => setBankSel(D.BANK_MASK));
  $('#bankAllOff').addEventListener('click', () => setBankSel(0));
  $('#bankEditorClose').addEventListener('click', () => {
    const n = state.openBank;
    state.openBank = null;
    renderBanks();
    const btn = n ? $(`#bankGrid button[data-bank-edit="${n}"]`) : null;
    if (btn) btn.focus();
  });
  $('#bankMembers').addEventListener('click', event => {
    const btn = event.target.closest('button[data-bank-remove]');
    if (!btn) return;
    const i = +btn.dataset.bankRemove;
    const ch = state.channels[i];
    if (!ch || state.openBank == null) return;
    const bank = state.openBank;
    ch.bank = 0;
    renderChannels();
    setLocalMessage('#bankMsg', `Removed ${ch.name || 'Channel ' + (i + 1)} from ${bankLabel(bank)}.`, 'ok');
    const next = $('#bankMembers').querySelector('button[data-bank-remove]');
    const addSel = $('#bankAddSel');
    if (next) next.focus();
    else if (addSel && !addSel.disabled) addSel.focus();
    else { const close = $('#bankEditorClose'); if (close) close.focus(); }
  });
  $('#bankAddBtn').addEventListener('click', () => {
    const sel = $('#bankAddSel');
    const bank = state.openBank;
    if (!sel || !bank) return;
    const i = parseInt(sel.value, 10);
    const ch = Number.isFinite(i) ? state.channels[i] : null;
    if (!ch) return;
    const old = ch.bank;
    ch.bank = bank;
    renderChannels();
    const moved = old && old !== bank ? ` (moved from ${bankLabel(old)})` : '';
    setLocalMessage('#bankMsg', `Added ${ch.name || 'Channel ' + (i + 1)} to ${bankLabel(bank)}${moved}.`, 'ok');
    const addSel2 = $('#bankAddSel');
    if (addSel2 && !addSel2.disabled) addSel2.focus();
    else { const close = $('#bankEditorClose'); if (close) close.focus(); }
  });

  $('#chFile').addEventListener('change', async () => {
    const input = $('#chFile');
    const file = input.files && input.files[0];
    if (!file) return;
    try {
      const added = D.parseChannelCsv(await file.text());
      const replace = !state.channels.length || $('#chMode').value === 'replace';
      if (replace) {
        state.channels = added;
        state.listName = file.name.replace(/\.(csv|txt|tsv)$/i, '');
      } else {
        state.channels = state.channels.concat(added);
      }
      state.openRow = -1;
      renderChannels();
      setLocalMessage('#chMsg', `${added.length} channel${added.length === 1 ? '' : 's'} ${replace ? 'loaded' : 'added'} from ${file.name}.`, 'ok');
    } catch (err) {
      setLocalMessage('#chMsg', err && err.message ? err.message : String(err), 'bad');
    }
    input.value = '';
  });
  $('#chAdd').addEventListener('click', () => {
    state.channels.push(D.blankChannel());
    state.openRow = -1;
    renderChannels();
    clearChannelMessage();
    const inputs = $$('#chBody input[data-field="name"]');
    if (inputs.length) { const last = inputs[inputs.length - 1]; last.focus(); last.select(); }
  });
  $('#chDef').addEventListener('click', () => {
    state.channels = state.channels.concat(D.defaultChannels());
    state.openRow = -1;
    renderChannels();
    setLocalMessage('#chMsg', `The ${D.DEFAULTS.length} built-in channels were added to the end of the list.`, 'ok');
  });
  $('#chSort').addEventListener('click', () => {
    state.channels.sort((a, b) => a.freq - b.freq);
    state.openRow = -1;
    renderChannels();
    setLocalMessage('#chMsg', 'Sorted by frequency.', 'ok');
  });
  $('#chClear').addEventListener('click', () => {
    if (state.channels.length && !confirm('Remove all channels from this list?')) return;
    state.channels = [];
    state.listName = '';
    state.openRow = -1;
    renderChannels();
    clearChannelMessage();
  });
  $('#chExport').addEventListener('click', () => {
    if (!state.channels.length) return;
    const base = (state.listName || 'wavex-channels').replace(/[^\w\- ]/g, '').trim() || 'wavex-channels';
    const name = base + '.csv';
    downloadBlob(name, new Blob([D.channelCsv(state.channels)], { type: 'text/csv;charset=utf-8' }));
    setLocalMessage('#chMsg', `Exported ${state.channels.length} channel${state.channels.length === 1 ? '' : 's'} to ${name}.`, 'ok');
  });
  $('#chExtra').addEventListener('change', event => {
    state.includeExtras = event.target.checked;
    saveChannels();
  });
  $('#chBody').addEventListener('change', event => {
    const tr = event.target.closest('tr[data-i]');
    if (!tr) return;
    const index = +tr.dataset.i;
    const ch = state.channels[index];
    const field = event.target.dataset.field;
    if (!ch || !field) return;
    const keepFocus = controlRef(document.activeElement, '#chBody');
    const el = event.target;
    if (field === 'name') ch.name = D.sanitizeName(el.value);
    else if (field === 'freq') { const v = D.parseNum(el.value); ch.freq = Number.isFinite(v) ? round5(v) : 0; }
    else if (field === 'offset') { const v = D.parseNum(el.value); ch.offset = Number.isFinite(v) ? Math.abs(round5(v)) : 0; }
    else if (field === 'duplex') {
      ch.duplex = (el.value === '+' || el.value === '-' || el.value === 'off') ? el.value : '';
      if ((ch.duplex === '+' || ch.duplex === '-') && !(ch.offset > 0)) ch.offset = ch.freq >= 400 ? 5 : ch.freq >= 220 ? 1.6 : 0.6;
    } else if (field === 'tone') {
      ch.tone = (el.value === 'Tone' || el.value === 'DTCS') ? el.value : '';
      ch.toneVal = ch.tone === 'Tone' ? '100.0' : ch.tone === 'DTCS' ? '023' : '';
      if (ch.tone !== 'DTCS') ch.txInv = 0;
    } else if (field === 'toneVal') {
      const previous = ch.toneVal;
      ch.toneVal = el.value;
      if (ch.tone === 'DTCS' && ch.rxTone === 'DTCS' && ch.rxVal === previous) ch.rxVal = ch.toneVal;
    } else if (field === 'scan') ch.skip = el.checked ? 0 : 1;
    else if (field === 'bank') ch.bank = clamp(parseInt(el.value, 10) || 0, 0, 15);
    else if (field === 'mode') ch.mode = clamp(parseInt(el.value, 10) || 0, 0, 4);
    else if (field === 'power') ch.power = clamp(parseInt(el.value, 10) || 0, 0, 3);
    else if (field === 'rxTone') {
      ch.rxTone = (el.value === 'none' || el.value === 'Tone' || el.value === 'DTCS') ? el.value : '';
      ch.rxVal = ch.rxTone === 'Tone' ? (ch.tone === 'Tone' ? ch.toneVal : '100.0')
        : ch.rxTone === 'DTCS' ? (ch.tone === 'DTCS' ? ch.toneVal : '023') : '';
      if (ch.rxTone !== 'DTCS') ch.rxInv = 0;
    } else if (field === 'rxVal') {
      const previous = ch.rxVal;
      ch.rxVal = el.value;
      if (ch.rxTone === 'DTCS' && ch.tone === 'DTCS' && previous === ch.toneVal) ch.toneVal = ch.rxVal;
    }     else if (field === 'txInv') ch.txInv = el.checked ? 1 : 0;
    else if (field === 'rxInv') ch.rxInv = el.checked ? 1 : 0;
    renderChannels();
    restoreControl(keepFocus, '#chBody');
  });
  $('#chBody').addEventListener('click', event => {
    const btn = event.target.closest('button[data-act]');
    if (!btn) return;
    const tr = btn.closest('tr[data-i]');
    if (!tr) return;
    const i = +tr.dataset.i;
    const act = btn.dataset.act;
    let focusRow = null;
    if (act === 'more') { state.openRow = state.openRow === i ? -1 : i; focusRow = i; }
    else {
      state.openRow = -1;
      if (act === 'del') state.channels.splice(i, 1);
      else if (act === 'up' && i > 0) {
        [state.channels[i - 1], state.channels[i]] = [state.channels[i], state.channels[i - 1]];
        focusRow = i - 1;
      } else if (act === 'down' && i < state.channels.length - 1) {
        [state.channels[i + 1], state.channels[i]] = [state.channels[i], state.channels[i + 1]];
        focusRow = i + 1;
      }
    }
    renderChannels();
    if (focusRow != null) {
      const target = $('#chBody').querySelector(`tr[data-i="${focusRow}"] button[data-act="${act}"]`);
      if (target && !target.disabled) target.focus();
    }
  });

  async function readChannelsFromLink(link, prog) {
    link.need85('Reading the list back');
    const headBytes = await link.read(R.BASE.CHX, 16);
    const hv = new DataView(headBytes.buffer, headBytes.byteOffset, headBytes.byteLength);
    let raw, count, builtin = false;
    if (hv.getUint32(0, true) === 0x42584843 && hv.getUint32(4, true) <= 1000) {
      count = hv.getUint32(4, true);
      raw = count ? await link.read(R.BASE.CHX + 16, count * 28, f => prog(f, 'Reading')) : new Uint8Array(0);
    } else {
      builtin = true;
      const img = await link.read(0x801000, 0x1E000, f => prog(f, 'Reading'));
      let at = -1;
      for (let i = 0; i + 8 < img.length; i += 4) {
        if (img[i] === 0x43 && img[i + 1] === 0x48 && img[i + 2] === 0x54 && img[i + 3] === 0x42) { at = i; break; }
      }
      if (at < 0) throw new Error('No channel list found in the radio.');
      const iv = new DataView(img.buffer, img.byteOffset, img.byteLength);
      count = Math.min(128, iv.getUint32(at + 4, true));
      raw = img.subarray(at + 8, at + 8 + count * 28);
    }
    const list = D.decodeChannelRecords(raw, 0, count);
    const bankSel = await link.readBanks();
    const bankNames = await link.readBankNames();
    return { list, builtin, bankSel, bankNames };
  }
  async function doReadChannels() {
    const replacing = state.channels.length > 0;
    const data = await runRadio(async (link, prog) => {
      if (replacing && !confirm('Replace the channel list in this editor with the list from the radio? Your saved list in this browser will be replaced.')) {
        return { cancelled: true };
      }
      return readChannelsFromLink(link, prog);
    });
    if (!data || data === true) return;
    if (data.cancelled) {
      setLocalMessage('#chMsg', 'Nothing was changed.', '');
      linkUI.say('Nothing was changed.', '');
      return;
    }
    const split = data.builtin ? { list: data.list, extras: null } : D.splitExtras(data.list);
    state.channels = split.list.map(normalizeChannel);
    if (!data.builtin) state.includeExtras = !!split.extras;
    if (data.bankSel != null) {
      state.bankSel = normalizeBankSel(data.bankSel);
      saveBanks();
    }
    if (data.bankNames != null) setBankNamesState(data.bankNames);
    state.listName = 'From my radio';
    state.openRow = -1;
    renderChannels();
    setTab('channels');
    let text = `${state.channels.length} channel${state.channels.length === 1 ? '' : 's'} read${data.builtin ? " (the radio's built-in list)" : ''}.`;
    if (data.bankSel != null) text += ' Scan banks: ' + bankSelectionText(state.bankSel) + '.';
    else text += ' The scan bank on/off selection was not read (needs scanner firmware 10.4scan or newer).';
    if (data.bankNames != null) {
      const named = state.bankNames.filter(Boolean).length;
      text += ` Bank names: ${named} named, ${D.BANK_COUNT - named} unnamed.`;
    } else if (data.bankSel != null) {
      text += ' Bank names were not read (needs the latest scanner firmware with bank names).';
    }
    setLocalMessage('#chMsg', text, 'ok');
    linkUI.say(text, 'ok');
  }
  $('#chRead').addEventListener('click', doReadChannels);
  $('#toolsRead').addEventListener('click', doReadChannels);

  $('#chSend').addEventListener('click', async () => {
    const list = state.channels.map(c => Object.assign({}, c));
    const extra = $('#chExtra').checked;
    if (!list.length) { linkUI.say('Add or import channels first.', 'bad'); return; }
    if (list.length > D.MAX_CHANNELS) { linkUI.say(`Too many channels: remove ${list.length - D.MAX_CHANNELS}.`, 'bad'); return; }
    if (list.some(c => D.channelProblems(c).length)) { linkUI.say('Fix the channels marked in red first.', 'bad'); return; }
    const bankMask = state.bankSel & D.BANK_MASK;
    const usesBank = list.some(c => c.bank);
    const uses85 = list.some(c => c.bank || c.mode || c.power);
    const uses90 = list.some(c => c.rxTone === 'Tone' || c.rxTone === 'DTCS' || c.txInv || c.rxInv);
    const usesRxInv = list.some(c => c.rxTone === 'DTCS' && c.rxInv);
    const names = state.bankNames.map(n => D.sanitizeBankName(n));
    const namesSet = names.some(Boolean);
    const info = await runRadio(async (link, prog) => {
      await link.vacant(R.BASE.CHX, 'CHXB', 'the channel list');
      const v90 = link.ver[0] >= 9;
      const image = D.packChannels(list, { includeExtras: extra, v90 });
      await link.write(R.BASE.CHX, image, prog);
      if (link.hasBanks) await link.setBanks(bankMask);
      if (link.hasBankNames) await link.setBankNames(names);
      return { radio85: link.is85, v90, total: list.length + (extra ? 10 : 0), banksSent: link.hasBanks, namesSent: link.hasBankNames };
    });
    if (!info || info === true) return;
    if (info.namesSent) { setBankNamesState(names); renderBanks(); }
    let msg = `Done: ${info.total} channels are on the radio.`;
    if (uses85 && !info.radio85) msg += ' Scan banks, modes and power need WaveX 8.5; this radio ignored them.';
    if (uses90 && !info.v90) msg += ' Receive tones and DCS polarity need WaveX 9.0; this radio uses only the plain tone fields.';
    if (usesRxInv && info.v90) msg += ' Inverted receive DCS needs WaveX 9.0c.';
    if (info.banksSent) msg += ' Scan bank on/off: ' + bankSelectionText(bankMask) + '.';
    else if (info.radio85 && usesBank) msg += ' The scan bank on/off selection was not sent; it needs scanner firmware 10.4scan or newer.';
    if (info.namesSent) msg += namesSet ? ' Bank names sent.' : ' Bank names cleared.';
    else if (info.radio85 && namesSet) msg += ' Bank names were not sent; they need scanner firmware 10.4scan with bank names.';
    if (info.radio85) msg += ' It restarts now.';
    linkUI.say(msg, 'ok');
  });
  $('#bankSend').addEventListener('click', async () => {
    const mask = state.bankSel & D.BANK_MASK;
    setLocalMessage('#bankMsg', '', '');
    const info = await runRadio(async link => {
      await link.setBanks(mask);
      return { mask };
    });
    if (!info || info === true) return;
    setLocalMessage('#bankMsg', 'Bank on/off selection sent to the radio.', 'ok');
    linkUI.say('Bank on/off sent: ' + bankSelectionText(info.mask) + '.', 'ok');
  });
  $('#bankNamesSend').addEventListener('click', async () => {
    const names = state.bankNames.map(n => D.sanitizeBankName(n));
    setLocalMessage('#bankMsg', '', '');
    const info = await runRadio(async link => {
      await link.setBankNames(names);
      return { names };
    });
    if (!info || info === true) return;
    setBankNamesState(info.names);
    renderBanks();
    const named = state.bankNames.filter(Boolean).length;
    const msg = `Bank names sent to the radio (${named} named, ${D.BANK_COUNT - named} unnamed).`;
    setLocalMessage('#bankMsg', msg, 'ok');
    linkUI.say('Bank names sent to the radio.', 'ok');
  });
  $('#bankNamesRead').addEventListener('click', async () => {
    setLocalMessage('#bankMsg', '', '');
    const info = await runRadio(async link => {
      link.needBankNames('Reading scan bank names');
      const names = await link.readBankNames();
      return { names };
    });
    if (!info || info === true) return;
    setBankNamesState(info.names);
    renderBanks();
    const named = state.bankNames.filter(Boolean).length;
    const msg = `Bank names read from the radio (${named} named, ${D.BANK_COUNT - named} unnamed).`;
    setLocalMessage('#bankMsg', msg, 'ok');
    linkUI.say(msg, 'ok');
  });

  /* ---- broadcast FM stations ---- */
  function saveFm() { store.set(KEYS.fm, state.fmChannels); }
  function fmNextFreq() {
    const used = new Set(state.fmChannels.map(c => Math.round(Number(c.freq) * 10)));
    for (let t = 1000; t <= 1080; t++) if (!used.has(t)) return t / 10;
    for (let t = 875; t < 1000; t++) if (!used.has(t)) return t / 10;
    return 0;
  }
  function syncFmButtons() {
    if (!$('#fmCount')) return;
    const hasBad = state.fmChannels.some((c, i) => D.fmChannelProblems(c, i, state.fmChannels).length > 0);
    const over = state.fmChannels.length > D.FM_MAX;
    const send = $('#fmSend'), read = $('#fmRead'), sort = $('#fmSort'), clear = $('#fmClear'), add = $('#fmAdd');
    if (send) send.disabled = busy || !state.fmChannels.length || hasBad || over;
    if (read) read.disabled = busy;
    if (sort) sort.disabled = !state.fmChannels.length;
    if (clear) clear.disabled = !state.fmChannels.length;
    if (add) add.disabled = state.fmChannels.length >= D.FM_MAX;
  }
  function fmRowHtml(ch, i) {
    const problems = D.fmChannelProblems(ch, i, state.fmChannels);
    let html = `<tr data-i="${i}"${problems.length ? ' class="row-bad"' : ''}>
      <td class="num-cell">${i + 1}</td>
      <td><input class="cell-input" data-field="name" value="${esc(ch.name)}" maxlength="${D.FM_NAME_MAX}" placeholder="Station name" aria-label="Name of FM station ${i + 1}" autocomplete="off" spellcheck="false"></td>
      <td><input class="cell-input num-input" data-field="freq" value="${ch.freq ? (D.fmFreqValid(ch.freq) ? Number(ch.freq).toFixed(1) : String(ch.freq)) : ''}" inputmode="decimal" placeholder="e.g. 94.9" aria-label="Frequency of FM station ${i + 1} in MHz" autocomplete="off"></td>
      <td><label class="check-inline"><input type="checkbox" data-field="mono"${ch.mono ? ' checked' : ''}> <span>Force mono</span></label></td>
      <td class="acts"><button type="button" class="row-btn" data-act="up" aria-label="Move station ${i + 1} up" title="Move up"${i === 0 ? ' disabled' : ''}>↑</button><button type="button" class="row-btn" data-act="down" aria-label="Move station ${i + 1} down" title="Move down"${i === state.fmChannels.length - 1 ? ' disabled' : ''}>↓</button><button type="button" class="row-btn del" data-act="del" aria-label="Delete station ${i + 1}" title="Delete">×</button></td>
    </tr>`;
    if (problems.length) html += `<tr class="warn-row"><td colspan="5">${problems.map(p => `<div>${esc(p)}</div>`).join('')}</td></tr>`;
    return html;
  }
  function renderFm() {
    const body = $('#fmBody');
    if (!body) return;
    body.innerHTML = state.fmChannels.map((c, i) => fmRowHtml(c, i)).join('') ||
      '<tr><td colspan="5" class="empty-cell">No FM stations yet. Add one, or read the list from the radio.</td></tr>';
    let bad = 0;
    state.fmChannels.forEach((c, i) => { if (D.fmChannelProblems(c, i, state.fmChannels).length) bad++; });
    const over = state.fmChannels.length > D.FM_MAX;
    const count = $('#fmCount');
    count.textContent = `${state.fmChannels.length} of ${D.FM_MAX} stations`;
    count.className = 'count' + ((over || bad) ? ' bad' : state.fmChannels.length ? ' ok' : '');
    const note = $('#fmNote');
    note.textContent = over ? `Too many: the radio holds ${D.FM_MAX} FM stations. Remove ${state.fmChannels.length - D.FM_MAX}.`
      : bad ? `${bad} station${bad > 1 ? 's need' : ' needs'} fixing (marked in red).`
      : state.fmChannels.length ? 'Ready to send.' : '';
    note.className = 'note' + ((over || bad) ? ' bad' : state.fmChannels.length ? ' ok' : '');
    const badge = $('#badgeFm'); if (badge) badge.textContent = String(state.fmChannels.length);
    syncFmButtons();
    saveFm();
  }
  $('#fmAdd').addEventListener('click', () => {
    if (state.fmChannels.length >= D.FM_MAX) {
      setLocalMessage('#fmMsg', `The radio holds ${D.FM_MAX} FM stations. Remove one first.`, 'bad');
      return;
    }
    const ch = D.blankFmChannel();
    ch.name = 'NEW FM';
    ch.freq = fmNextFreq();
    state.fmChannels.push(ch);
    setLocalMessage('#fmMsg', '', '');
    renderFm();
    const inputs = $$('#fmBody input[data-field="name"]');
    if (inputs.length) { const last = inputs[inputs.length - 1]; last.focus(); last.select(); }
  });
  $('#fmSort').addEventListener('click', () => {
    state.fmChannels.sort((a, b) => a.freq - b.freq);
    renderFm();
    setLocalMessage('#fmMsg', 'Sorted by frequency.', 'ok');
  });
  $('#fmClear').addEventListener('click', () => {
    if (state.fmChannels.length && !confirm('Remove all FM stations from this list?')) return;
    state.fmChannels = [];
    renderFm();
    setLocalMessage('#fmMsg', '', '');
  });
  $('#fmBody').addEventListener('change', event => {
    const tr = event.target.closest('tr[data-i]');
    if (!tr) return;
    const index = +tr.dataset.i;
    const ch = state.fmChannels[index];
    const field = event.target.dataset.field;
    if (!ch || !field) return;
    const keepFocus = controlRef(document.activeElement, '#fmBody');
    const el = event.target;
    if (field === 'name') ch.name = D.sanitizeFmName(el.value);
    else if (field === 'freq') {
      const v = D.parseNum(el.value);
      ch.freq = Number.isFinite(v) && v > 0 ? v : 0;
    } else if (field === 'mono') ch.mono = el.checked ? 1 : 0;
    setLocalMessage('#fmMsg', '', '');
    renderFm();
    restoreControl(keepFocus, '#fmBody');
  });
  $('#fmBody').addEventListener('click', event => {
    const btn = event.target.closest('button[data-act]');
    if (!btn) return;
    const tr = btn.closest('tr[data-i]');
    if (!tr) return;
    const i = +tr.dataset.i, act = btn.dataset.act;
    let focusRow = null;
    if (act === 'del') state.fmChannels.splice(i, 1);
    else if (act === 'up' && i > 0) {
      [state.fmChannels[i - 1], state.fmChannels[i]] = [state.fmChannels[i], state.fmChannels[i - 1]];
      focusRow = i - 1;
    } else if (act === 'down' && i < state.fmChannels.length - 1) {
      [state.fmChannels[i + 1], state.fmChannels[i]] = [state.fmChannels[i], state.fmChannels[i + 1]];
      focusRow = i + 1;
    }
    setLocalMessage('#fmMsg', '', '');
    renderFm();
    if (focusRow != null) {
      const target = $('#fmBody').querySelector(`tr[data-i="${focusRow}"] button[data-act="${act}"]`);
      if (target && !target.disabled) target.focus();
    }
  });
  $('#fmRead').addEventListener('click', async () => {
    const replacing = state.fmChannels.length > 0;
    const data = await runRadio(async (link, prog) => {
      link.needFm('Reading FM radio channels');
      const head = await link.read(R.BASE.FMX, 16);
      const hv = new DataView(head.buffer, head.byteOffset, head.byteLength);
      if (hv.getUint32(0, true) !== 0x42584D46 || hv.getUint32(4, true) > D.FM_MAX) return { list: null };
      const count = hv.getUint32(4, true);
      if (count && replacing && !confirm('Replace the FM station list in this editor with the list from the radio? Your saved list in this browser will be replaced.')) {
        return { cancelled: true };
      }
      const raw = count ? await link.read(R.BASE.FMX + 16, count * 16, f => prog(f, 'Reading')) : new Uint8Array(0);
      return { list: D.decodeFmRecords(raw, 0, count) };
    });
    if (!data || data === true) return;
    if (data.cancelled) {
      setLocalMessage('#fmMsg', 'Nothing was changed.', '');
      linkUI.say('Nothing was changed.', '');
      return;
    }
    if (data.list == null) {
      setLocalMessage('#fmMsg', 'There are no FM stations on the radio yet.', '');
      linkUI.say('There are no FM stations on the radio yet.', '');
      return;
    }
    state.fmChannels = data.list.map(normalizeFm);
    renderFm();
    setTab('fm');
    const n = state.fmChannels.length;
    const msg = n ? `${n} FM station${n === 1 ? '' : 's'} read from the radio.` : 'The FM station list on the radio is empty.';
    setLocalMessage('#fmMsg', msg, 'ok');
    linkUI.say(msg, 'ok');
  });
  $('#fmSend').addEventListener('click', async () => {
    const list = state.fmChannels.map(c => Object.assign({}, c));
    if (!list.length) { linkUI.say('Add FM stations first.', 'bad'); return; }
    if (list.length > D.FM_MAX) { linkUI.say(`Too many FM stations: remove ${list.length - D.FM_MAX}.`, 'bad'); return; }
    if (list.some((c, i) => D.fmChannelProblems(c, i, list).length)) { linkUI.say('Fix the FM stations marked in red first.', 'bad'); return; }
    const info = await runRadio(async (link, prog) => {
      link.needFm('Saving FM radio channels');
      const packed = D.packFmChannels(list);
      await link.vacant(R.BASE.FMX, 'FMXB', 'the FM radio channel list');
      await link.write(R.BASE.FMX, packed.bytes, prog);
      return { count: packed.count };
    });
    if (!info || info === true) return;
    const msg = `Done: ${info.count} FM station${info.count === 1 ? '' : 's'} are on the radio. It restarts now.`;
    setLocalMessage('#fmMsg', msg, 'ok');
    linkUI.say(msg, 'ok');
  });

  /* ---- repeaters ---- */
  function renderRepeaters() {
    const n = state.repeaters.length;
    $('#badgeRepeaters').textContent = String(n);
    $('#rpCount').textContent = n ? `${n} repeater${n === 1 ? '' : 's'}` : 'No list';
    $('#rpCount').className = 'count' + (n ? ' ok' : '');
    $('#rpForget').hidden = !n;
    $('#rpCard').hidden = !n;
    $('#rpNote').textContent = '';
    if (!n) { $('#rpBody').innerHTML = ''; syncAllButtons(); return; }
    const loc = state.loc;
    const vhf = state.repeaters.filter(r => r.freq10 < 30000000).length;
    const sorted = loc ? state.repeaters.slice().sort((a, b) => D.miles(a, loc) - D.miles(b, loc)) : state.repeaters.slice();
    const nearest = sorted.slice(0, 10);
    $('#rpHead').textContent = `${loc ? 'Nearest to you' : 'From the list'} (${n} repeater${n === 1 ? '' : 's'}: ${vhf} on 2 m, ${n - vhf} on 70 cm)`;
    if (n > D.RP_MAX) {
      $('#rpNote').textContent = loc ? `The radio holds ${D.RP_MAX}: the nearest ${D.RP_MAX} to you will be sent.` : `The radio holds ${D.RP_MAX}. Fill in where you are and the nearest ones are sent.`;
    }
    $('#rpBody').innerHTML = nearest.map(r => {
      const shift = r.shift10 ? (r.shift10 > 0 ? '+' : '−') + (Math.abs(r.shift10) / 1e5).toFixed(1) : '';
      const tone = r.tone ? D.TONE_LABELS[r.tone - 1] : '';
      const dist = loc ? D.miles(r, loc).toFixed(1) : '';
      return `<tr><td class="mono">${(r.freq10 / 1e5).toFixed(4)}</td><td class="mono">${esc(shift)}</td><td class="mono">${esc(tone)}</td><td class="call-sign">${esc(r.call || '')}</td><td>${esc(r.place || '')}</td><td class="mono">${esc(dist)}</td></tr>`;
    }).join('');
    syncAllButtons();
  }
  $('#rpFile').addEventListener('change', async () => {
    const input = $('#rpFile');
    const file = input.files && input.files[0];
    if (!file) return;
    try {
      const buffer = await file.arrayBuffer();
      const bytes = new Uint8Array(buffer);
      const isZip = bytes.length >= 2 && bytes[0] === 0x50 && bytes[1] === 0x4B;
      const avoid = /pending|expire|about|readme/i;
      let text;
      if (isZip) {
        try { text = await D.zipText(bytes, /rptrlist[^/]*\.csv$/i, avoid); }
        catch (err) {
          if (!/No matching file/i.test(err && err.message ? err.message : '')) throw err;
          text = await D.zipText(bytes, /\.csv$/i, avoid);
        }
      } else {
        text = new TextDecoder('utf-8').decode(bytes);
      }
      const list = D.parseRepeaters(text);
      state.repeaters = list;
      store.set(KEYS.repeaters, list);
      setLocalMessage('#rpMsg', `${list.length} repeater${list.length === 1 ? '' : 's'} found in ${file.name}.`, 'ok');
      renderRepeaters();
    } catch (err) {
      setLocalMessage('#rpMsg', err && err.message ? err.message : String(err), 'bad');
    }
    input.value = '';
  });
  $('#rpForget').addEventListener('click', () => {
    state.repeaters = [];
    store.del(KEYS.repeaters);
    setLocalMessage('#rpMsg', '', '');
    renderRepeaters();
  });
  $('#rpSend').addEventListener('click', async () => {
    const list = state.repeaters.slice();
    const loc = state.loc ? Object.assign({}, state.loc) : null;
    if (!list.length) { linkUI.say('Open a repeater list first.', 'bad'); return; }
    const info = await runRadio(async (link, prog) => {
      link.need85('The repeater list');
      const packed = D.packRepeaters(list, loc);
      await link.vacant(R.BASE.RPX, 'RPXB', 'the repeater list');
      await link.write(R.BASE.RPX, packed.bytes, prog);
      return packed;
    });
    if (!info || info === true) return;
    let msg = `${info.count} repeater${info.count === 1 ? '' : 's'} are on the radio (${info.vhf} on 2 m, ${info.count - info.vhf} on 70 cm).`;
    if (info.dropped > 0) msg += ` Only the nearest ${D.RP_MAX} were sent.`;
    msg += ' It restarts now; open REPEAT.';
    linkUI.say(msg, 'ok');
  });

  /* ---- satellites ---- */
  function drawSats() {
    const body = $('#stBody');
    body.innerHTML = state.sats.map((s, i) => `<tr data-i="${i}">
      <td><input type="checkbox" data-k="on" ${s.on ? 'checked' : ''} aria-label="Use ${esc(s.name || 'satellite ' + (i + 1))}"></td>
      <td><input class="cell-input" data-k="name" value="${esc(s.name)}" maxlength="7" aria-label="Name of satellite ${i + 1}" autocomplete="off" spellcheck="false"></td>
      <td><input class="cell-input num-input" data-k="norad" value="${s.norad ? s.norad : ''}" inputmode="numeric" aria-label="NORAD number of satellite ${i + 1}" autocomplete="off"></td>
      <td><input class="cell-input num-input" data-k="down" value="${s.down ? s.down : ''}" inputmode="decimal" aria-label="Downlink of satellite ${i + 1} in MHz" autocomplete="off"></td>
      <td><input class="cell-input num-input" data-k="up" value="${s.up ? s.up : ''}" inputmode="decimal" aria-label="Uplink of satellite ${i + 1} in MHz" autocomplete="off"></td>
      <td><input class="cell-input num-input" data-k="tone" value="${s.tone ? s.tone : ''}" inputmode="decimal" aria-label="Tone of satellite ${i + 1} in Hz" autocomplete="off"></td>
      <td><button type="button" class="row-btn del" data-k="remove" aria-label="Remove satellite ${i + 1}" title="Remove">×</button></td>
    </tr>`).join('') || '<tr><td colspan="7" class="empty-cell">No satellites. Click <b>Add satellite</b> to add one.</td></tr>';
    $('#stCount').textContent = `${state.sats.length} of ${D.SAT_MAX} satellites`;
    const add = $('#stAdd'); if (add) add.disabled = state.sats.length >= D.SAT_MAX;
    updateSatBadge();
    syncAllButtons();
  }
  function clearPasses() {
    const had = !!state.passes;
    state.passes = null;
    $('#stCard').hidden = true;
    $('#stPassBody').innerHTML = '';
    $('#stNote').textContent = '';
    updateSatBadge();
    syncAllButtons();
    return had;
  }
  function invalidatePasses(note) {
    if (clearPasses()) setLocalMessage('#stMsg', note || 'Settings changed. Work out the passes again.', '');
  }
  function satSettingsChanged(note) {
    state.rev++;
    store.set(KEYS.sats, state.sats);
    invalidatePasses(note);
  }
  $('#stBody').addEventListener('change', event => {
    const tr = event.target.closest('tr[data-i]');
    if (!tr) return;
    const sat = state.sats[+tr.dataset.i];
    if (!sat) return;
    const key = event.target.dataset.k;
    const el = event.target;
    const keepFocus = controlRef(document.activeElement, '#stBody');
    if (key === 'on') sat.on = el.checked ? 1 : 0;
    else if (key === 'name') sat.name = String(el.value).replace(/[^\x20-\x7e]/g, '').slice(0, 7);
    else if (key === 'norad') {
      const n = parseInt(el.value, 10);
      sat.norad = Number.isFinite(n) && n > 0 ? Math.min(99999, n) : 0;
    } else if (key === 'down' || key === 'up' || key === 'tone') {
      const v = D.parseNum(el.value);
      sat[key] = Number.isFinite(v) && v > 0 ? v : 0;
    } else return;
    satSettingsChanged('Satellites changed. Work out the passes again.');
    drawSats();
    restoreControl(keepFocus, '#stBody');
  });
  $('#stBody').addEventListener('click', event => {
    const btn = event.target.closest('button[data-k="remove"]');
    if (!btn) return;
    const tr = btn.closest('tr[data-i]');
    if (!tr) return;
    const i = +tr.dataset.i;
    if (!(i >= 0 && i < state.sats.length)) return;
    state.sats.splice(i, 1);
    satSettingsChanged('Satellites changed. Work out the passes again.');
    drawSats();
  });
  $('#stAdd').addEventListener('click', () => {
    if (state.sats.length >= D.SAT_MAX) return;
    state.sats.push({ on: 1, name: '', norad: 0, down: 0, up: 0, tone: 0 });
    satSettingsChanged();
    drawSats();
    const rows = $$('#stBody tr[data-i]');
    if (rows.length) { const input = rows[rows.length - 1].querySelector('input[data-k="name"]'); if (input) input.focus(); }
  });
  $('#stDays').value = String(state.daysAhead);
  $('#stDays').addEventListener('change', event => {
    state.daysAhead = event.target.value === '7' ? 7 : 14;
    store.set(KEYS.days, state.daysAhead);
    state.rev++;
    invalidatePasses('Days changed. Work out the passes again.');
  });
  $('#stGet').addEventListener('click', async () => {
    if (busy || computing) return;
    const loc = state.loc ? Object.assign({}, state.loc) : null;
    if (!loc) { setLocalMessage('#stMsg', 'Fill in where you are first.', 'bad'); return; }
    const use = state.sats.filter(s => s.on && s.norad > 0 && s.down > 0).map(s => Object.assign({}, s));
    if (!use.length) { setLocalMessage('#stMsg', 'Tick at least one satellite with a NORAD number and a downlink.', 'bad'); return; }
    clearPasses();
    const rev = state.rev;
    const days = state.daysAhead;
    const pasted = D.parseTleText($('#stTle').value);
    computing = true;
    syncAllButtons();
    try {
      const got = [];
      for (let idx = 0; idx < use.length; idx++) {
        const sat = use[idx];
        const id = Math.round(sat.norad);
        let tle = pasted[id] || null;
        if (!tle) {
          setLocalMessage('#stMsg', `Getting orbit data (${idx + 1} of ${use.length})…`, '');
          const controller = new AbortController();
          const timer = setTimeout(() => controller.abort(), 12000);
          try {
            const res = await fetch('https://celestrak.org/NORAD/elements/gp.php?CATNR=' + id + '&FORMAT=TLE', { signal: controller.signal, cache: 'no-store' });
            if (res.ok) {
              const parsed = D.parseTleText(await res.text());
              tle = parsed[id] || null;
            }
          } catch (e) { tle = null; }
          finally { clearTimeout(timer); }
        }
        if (tle) got.push({ name: sat.name, down: sat.down, up: sat.up, tone: sat.tone, tle });
      }
      if (rev !== state.rev) {
        setLocalMessage('#stMsg', 'Settings changed while working out passes. Click Work out passes again.', '');
        return;
      }
      if (!got.length) {
        $('#stPaste').open = true;
        setLocalMessage('#stMsg', 'Could not download the orbit data. Paste it into the box below, then click Work out passes again.', 'bad');
        return;
      }
      const inputs = got.map(s => ({
        name: s.name, down: s.down, up: D.usableUplink(s.up),
        tone: D.standardToneIndex(s.tone) ? s.tone : 0, tle: s.tle
      }));
      let packed;
      try {
        packed = D.packSatellites(inputs, loc.lat, loc.lon, Date.now() / 1000, days, 10);
      } catch (err) {
        setLocalMessage('#stMsg', err && err.message ? err.message : String(err), 'bad');
        return;
      }
      if (rev !== state.rev) {
        setLocalMessage('#stMsg', 'Settings changed while working out passes. Click Work out passes again.', '');
        return;
      }
      state.passes = { bytes: packed.bytes, passes: packed.passes, total: packed.total, last: packed.last, sats: inputs, days };
      const fmt = new Intl.DateTimeFormat(undefined, { weekday: 'short', month: 'short', day: 'numeric', hour: 'numeric', minute: '2-digit' });
      $('#stPassBody').innerHTML = packed.passes.slice(0, 15).map(p =>
        `<tr><td>${esc(fmt.format(new Date(p.t * 1000)))}</td><td>${esc(inputs[p.sat].name || 'Satellite ' + (p.sat + 1))}</td><td class="mono">${Math.round(p.maxEl)}&deg;</td><td class="mono">${Math.floor(p.dur / 60)} min ${p.dur % 60} s</td></tr>`
      ).join('');
      $('#stCard').hidden = !packed.passes.length;
      $('#stHead').textContent = 'Next passes';
      $('#stNote').textContent = `${packed.passes.length} in ${days} days` + (packed.passes.length < packed.total ? ` (${packed.total} found; the radio holds ${D.PASS_MAX})` : '');
      $('#stPassFoot').textContent = packed.passes.length > 15
        ? `Showing the next 15. All ${packed.passes.length} computed passes are sent to the radio.`
        : 'All computed passes are sent to the radio.';
      const missing = use.length - got.length;
      let msg = packed.passes.length
        ? `${packed.passes.length} pass${packed.passes.length === 1 ? '' : 'es'} worked out for ${got.length} satellite${got.length === 1 ? '' : 's'}.`
        : 'No passes above 10 degrees in that time.';
      if (missing > 0) msg += ` No orbit data for ${missing} satellite${missing === 1 ? '' : 's'}.`;
      setLocalMessage('#stMsg', msg, packed.passes.length ? 'ok' : 'bad');
      syncAllButtons();
    } finally {
      computing = false;
      syncAllButtons();
    }
  });
  $('#stSend').addEventListener('click', async () => {
    const packed = state.passes;
    if (!packed || !packed.passes.length) { linkUI.say('Work out the passes first.', 'bad'); return; }
    const info = await runRadio(async (link, prog) => {
      link.need85('Satellite passes');
      await link.vacant(R.BASE.SAX, 'SAXB', 'the satellite passes');
      await link.write(R.BASE.SAX, packed.bytes, prog);
      return { count: packed.passes.length };
    });
    if (!info || info === true) return;
    linkUI.say(`${info.count} passes are on the radio. It restarts now; open SAT outdoors.`, 'ok');
  });

  /* ---- radio tools ---- */
  $('#toolsLook').addEventListener('click', async () => {
    const rows = await runRadio(async link => {
      const out = [
        ['Firmware', 'WaveX ' + link.ver.join('.')],
        ['Memory chip', link.chip.toString(16).toUpperCase().padStart(6, '0')]
      ];
      if (!link.is85) {
        out.push(['Channels', 'Needs WaveX 8.5'], ['Repeaters', 'Needs WaveX 8.5'], ['Satellite passes', 'Needs WaveX 8.5']);
        return out;
      }
      const readHead = async addr => {
        const b = await link.read(addr, 16);
        return new DataView(b.buffer, b.byteOffset, b.byteLength);
      };
      const ch = await readHead(R.BASE.CHX);
      const rp = await readHead(R.BASE.RPX);
      const st = await readHead(R.BASE.SAX);
      const fx = await readHead(R.BASE.FMX);
      const custom = ch.getUint32(0, true) === 0x42584843 && ch.getUint32(4, true) <= 1000;
      out.push(['Channels', custom ? `${ch.getUint32(4, true)} (your list)` : `${link.nchan} (the built-in list)`]);
      out.push(['FM radio channels', fx.getUint32(0, true) === 0x42584D46 && fx.getUint32(4, true) <= D.FM_MAX ? String(fx.getUint32(4, true)) : 'none']);
      out.push(['Repeaters', rp.getUint32(0, true) === 0x42585052 && rp.getUint32(4, true) <= D.RP_MAX ? String(rp.getUint32(4, true)) : 'none']);
      if (st.getUint32(0, true) === 0x42584153 && st.getUint16(8, true) <= D.PASS_MAX && st.getUint16(10, true) <= 16) {
        const made = new Date(st.getUint32(4, true) * 1000);
        out.push(['Satellite passes', `${st.getUint16(8, true)} for ${st.getUint16(10, true)} satellites, worked out ${made.toLocaleDateString()}`]);
      } else out.push(['Satellite passes', 'none']);
      const bankMaskRead = await link.readBanks();
      if (bankMaskRead != null) out.push(['Scan banks', bankSelectionText(bankMaskRead)]);
      return out;
    });
    if (!rows || rows === true) return;
    $('#toolsInfo').innerHTML = rows.map(([k, v]) => `<dt>${esc(k)}</dt><dd>${esc(v)}</dd>`).join('');
    $('#toolsInfo').hidden = false;
    linkUI.say('Connected. This is what the radio has.', 'ok');
  });
  $('#toolsBackup').addEventListener('click', async () => {
    if (currentVia() === 'bt') {
      linkUI.say('A backup is 2 MB: over Bluetooth it takes more than half an hour. Use the cable for it.', 'bad');
      return;
    }
    const data = await runRadio(async (link, prog) => {
      if (link.bt) throw new Error('A backup needs the cable.');
      link.need85('Reading the whole memory chip');
      return await link.read(0, 0x200000, f => prog(f, 'Reading'));
    });
    if (!data || data === true) return;
    const name = 'wavex-memory-backup-' + new Date().toISOString().slice(0, 10) + '.bin';
    downloadBlob(name, new Blob([data], { type: 'application/octet-stream' }));
    linkUI.say('Backup saved to your Downloads folder (2 MB).', 'ok');
  });
  $('#toolsRemove').addEventListener('click', async () => {
    const sel = $('#toolsRmSel');
    const key = sel.value;
    const label = sel.options[sel.selectedIndex].text;
    const done = await runRadio(async link => {
      if (!confirm('Remove from the radio: ' + label + '?')) return { cancelled: true };
      if (key === 'FMX') link.needFm('Removing FM radio channels');
      else if (key !== 'CHX') link.need85('Removing that');
      await link.erase(R.BASE[key]);
      return true;
    });
    if (!done) return;
    if (done === true) linkUI.say('Removed. The radio restarts.', 'ok');
    else if (done && done.cancelled) linkUI.say('Nothing was changed.', '');
  });

  /* ---- start ---- */
  const badges = { badgeChannels: 'Channels in this editor', badgeFm: 'FM stations in this editor', badgeRepeaters: 'Repeaters in the local list', badgeSatellites: 'Satellites ticked for passes' };
  Object.keys(badges).forEach(id => { const el = $('#' + id); if (el) el.title = badges[id]; });
  renderChannels();
  renderFm();
  renderRepeaters();
  drawSats();
  setTab(normalizeTab(location.hash.slice(1)), false);
  syncAllButtons();
})();
