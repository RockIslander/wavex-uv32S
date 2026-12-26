/* WaveX My Radio data layer: CSV import/export and the packed channel, repeater,
   satellite and pass records for the radio's memory chip. No DOM access. GPL-3.0. */
(function (root) {
  'use strict';

  const TONES = [67.0, 69.3, 71.9, 74.4, 77.0, 79.7, 82.5, 85.4, 88.5, 91.5, 94.8, 97.4,
    100.0, 103.5, 107.2, 110.9, 114.8, 118.8, 123.0, 127.3, 131.8, 136.5, 141.3, 146.2,
    151.4, 156.7, 159.8, 162.2, 165.5, 167.9, 171.3, 173.8, 177.3, 179.9, 183.5, 186.2,
    189.9, 192.8, 196.6, 199.5, 203.5, 206.5, 210.7, 218.1, 225.7, 229.1, 233.6, 241.8,
    250.3, 254.1];
  const TONE_LABELS = TONES.map(t => t.toFixed(1));
  const TONE_LABELS_SET = new Set(TONE_LABELS);
  const TONE_TENTHS = TONES.map(t => Math.round(t * 10));
  const DCS = ['023', '025', '026', '031', '032', '036', '043', '047', '051', '053', '054', '065',
    '071', '072', '073', '074', '114', '115', '116', '122', '125', '131', '132', '134', '143', '145',
    '152', '155', '156', '162', '165', '172', '174', '205', '212', '223', '225', '226', '243', '244',
    '245', '246', '251', '252', '255', '261', '263', '265', '266', '271', '274', '306', '311', '315',
    '325', '331', '332', '343', '346', '351', '356', '364', '365', '371', '411', '412', '413', '423',
    '431', '432', '445', '446', '452', '454', '455', '462', '464', '465', '466', '503', '506', '516',
    '523', '526', '532', '546', '565', '606', '612', '624', '627', '631', '632', '654', '662', '664',
    '703', '712', '723', '731', '732', '734', '743', '754'];
  const MODES = ['Auto', 'FM', 'NFM', 'AM', 'USB'];
  const POWERS = ["Radio's setting", 'Low', 'Mid', 'High'];
  const MAX_CHANNELS = 990;
  const TOTAL_CHANNELS = 1000;
  const BANK_COUNT = 15;
  const BANK_MASK = (1 << BANK_COUNT) - 1;
  const BANK_NAME_MAX = 8;
  const RP_MAX = 4000;
  const FM_MAX = 64;
  const FM_NAME_MAX = 12;
  const FM_LO = 87.5;
  const FM_HI = 108.0;
  const SAT_MAX = 16;
  const PASS_MAX = 890;
  const EXTRA_WEATHER = [['WX 162.400', 162.4], ['WX 162.425', 162.425], ['WX 162.450', 162.45],
    ['WX 162.475', 162.475], ['WX 162.500', 162.5], ['WX 162.525', 162.525]];
  const EXTRA_SATS = [['ISS VOICE', 145.8], ['ISS APRS', 145.825], ['ISS RPT DN', 437.8], ['SO-50 DN', 436.795]];
  const DEFAULTS = [['NOAA WX', 162.55, 1], ['2M CALL', 146.52, 0], ['70CM CALL', 446.0, 0],
    ['GMRS 1', 462.5625, 0], ['GMRS 2', 462.5875, 0], ['GMRS 3', 462.6125, 0], ['GMRS 4', 462.6375, 0],
    ['GMRS 5', 462.6625, 0], ['GMRS 6', 462.6875, 0], ['GMRS 7', 462.7125, 0], ['GMRS 8', 467.5625, 0],
    ['GMRS 9', 467.5875, 0], ['GMRS 10', 467.6125, 0], ['GMRS 11', 467.6375, 0], ['GMRS 12', 467.6625, 0],
    ['GMRS 13', 467.6875, 0], ['GMRS 14', 467.7125, 0], ['GMRS 15', 462.55, 0], ['GMRS 16', 462.575, 0],
    ['GMRS 17', 462.6, 0], ['GMRS 18', 462.625, 0], ['GMRS 19', 462.65, 0], ['GMRS 20', 462.675, 0],
    ['GMRS 21', 462.7, 0], ['GMRS 22', 462.725, 0], ['MURS 1', 151.82, 0], ['MURS 2', 151.88, 0],
    ['MURS 3', 151.94, 0], ['MURS 4', 154.57, 0], ['MURS 5', 154.6, 0], ['MARINE 16', 156.8, 0],
    ['AIR GUARD', 121.5, 0]];

  const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
  const round5 = v => Math.round(v * 1e5) / 1e5;

  function parseNum(value) {
    let s = String(value == null ? '' : value).trim().replace(/[^0-9.,\-]/g, '');
    if (s.includes(',') && s.includes('.')) s = s.replace(/,/g, '');
    else if (s.includes(',')) s = /^-?\d+,\d{1,6}$/.test(s) ? s.replace(',', '.') : s.replace(/,/g, '');
    const x = parseFloat(s);
    return Number.isFinite(x) ? x : NaN;
  }

  function sanitizeName(value) {
    return String(value == null ? '' : value).replace(/;/g, ',').replace(/[^\x20-\x7e]/g, '').slice(0, 11);
  }
  function cleanBankName(value) {
    return String(value == null ? '' : value).replace(/[^\x20-\x7e]/g, '').slice(0, BANK_NAME_MAX);
  }
  function sanitizeBankName(value) {
    return cleanBankName(value).trim();
  }
  function blankChannel() {
    return { name: 'NEW', freq: 146.52, duplex: '', offset: 0, tone: '', toneVal: '', skip: 0, bank: 0,
      mode: 0, power: 0, rxTone: '', rxVal: '', txInv: 0, rxInv: 0 };
  }
  function defaultChannels() {
    return DEFAULTS.map(([name, freq, skip]) => Object.assign(blankChannel(), { name, freq, skip }));
  }
  function nearTone(hz) {
    if (!Number.isFinite(hz) || hz <= 0) return '';
    let best = TONES[0];
    for (const t of TONES) if (Math.abs(t - hz) < Math.abs(best - hz)) best = t;
    return Math.abs(best - hz) < 0.6 ? best.toFixed(1) : '';
  }
  function standardToneIndex(hz) {
    const tenths = Math.round(Number(hz) * 10);
    const i = TONE_TENTHS.indexOf(tenths);
    return i < 0 ? 0 : i + 1;
  }
  function standardDcs(value) {
    let s = String(value == null ? '' : value).replace(/\D/g, '');
    if (!s) return '';
    s = s.padStart(3, '0').slice(-3);
    return DCS.includes(s) ? s : '';
  }

  /* ---- CSV ---- */
  function splitCsv(text) {
    text = String(text == null ? '' : text).replace(/^\uFEFF/, '');
    const firstLine = (text.split(/\r?\n/).find(l => l.trim() !== '') || '');
    let sep = ',';
    if (!firstLine.includes(',')) {
      if (firstLine.includes('\t')) sep = '\t';
      else if (firstLine.includes(';')) sep = ';';
    }
    const rows = [];
    let row = [], cell = '', quoted = false;
    for (let i = 0; i < text.length; i++) {
      const c = text[i];
      if (quoted) {
        if (c === '"') { if (text[i + 1] === '"') { cell += '"'; i++; } else quoted = false; }
        else cell += c;
      } else if (c === '"') quoted = true;
      else if (c === sep) { row.push(cell); cell = ''; }
      else if (c === '\n' || c === '\r') {
        if (c === '\r' && text[i + 1] === '\n') i++;
        row.push(cell); cell = '';
        if (row.some(x => x.trim() !== '')) rows.push(row);
        row = [];
      } else cell += c;
    }
    if (cell !== '' || row.length) {
      row.push(cell);
      if (row.some(x => x.trim() !== '')) rows.push(row);
    }
    return rows;
  }
  function parseTable(text) {
    const raw = splitCsv(text);
    if (!raw.length) return { headers: [], rows: [] };
    return { headers: raw[0].map(h => h.trim()), rows: raw.slice(1) };
  }
  function normalizeHeader(h) {
    return String(h || '').toLowerCase().replace(/\(.*?\)/g, '').replace(/[^a-z0-9]/g, '').replace(/mhz$/, '');
  }
  function makeColumns(headers) {
    const map = new Map();
    headers.forEach((h, i) => { const k = normalizeHeader(h); if (k && !map.has(k)) map.set(k, i); });
    const col = names => { for (const n of names) if (map.has(n)) return map.get(n); return -1; };
    return {
      has: key => map.has(key),
      col,
      pick(cells, names) {
        for (const n of names) {
          if (map.has(n)) {
            const v = String(cells[map.get(n)] == null ? '' : cells[map.get(n)]).trim();
            if (v !== '') return v;
          }
        }
        return '';
      },
      get(cells, key) {
        if (!map.has(key)) return '';
        return String(cells[map.get(key)] == null ? '' : cells[map.get(key)]).trim();
      }
    };
  }

  const OUT_FREQ_KEYS = ['outputfreq', 'outputfrequency', 'downlinkfrequency', 'downlinkfreq', 'downlink', 'output', 'frequency', 'freq', 'rxfreq', 'rxfrequency'];
  const IN_FREQ_KEYS = ['inputfreq', 'inputfrequency', 'uplinkfrequency', 'uplinkfreq', 'input', 'uplink', 'txfreq', 'txfrequency'];
  const OFFSET_KEYS = ['offsetmhz', 'offset', 'shift'];
  const DUPLEX_KEYS = ['duplex', 'direction'];
  const CALL_KEYS = ['call', 'callsign'];
  const PLACE_KEYS = ['city', 'location', 'nearestcity', 'landmark'];
  const CH_NAME_KEYS = ['name', 'call', 'callsign', 'repeater', 'location'];
  const CHIRP_TONE_KEYS = ['uplinktone', 'tone', 'ctcss', 'pl', 'accesstone', 'toneup', 'ctcssin', 'uplinkctcss'];

  /* ---- channels ---- */
  function parseChannelCsv(text) {
    const table = parseTable(text);
    if (!table.rows.length) throw new Error('No rows found in that file.');
    const c = makeColumns(table.headers);
    const isChirp = c.has('frequency') && c.has('duplex');
    const out = [];
    for (const cells of table.rows) {
      let ch;
      if (isChirp) {
        const get = key => c.get(cells, key);
        const f = parseNum(get('frequency'));
        if (!(f > 0)) continue;
        const rawPol = get('dtcspolarity').toUpperCase().replace(/[^NR]/g, '');
        const txPolInv = rawPol.charAt(0) === 'R';
        const rxPolInv = rawPol.charAt(1) === 'R';
        const sideFor = (kindRaw, side) => {
          const kind = String(kindRaw || '').trim().toUpperCase();
          if (kind === 'TONE') {
            const hz = parseNum(side === 'left' ? get('rtonefreq') : get('ctonefreq'));
            return { tone: 'Tone', value: nearTone(hz) };
          }
          if (kind === 'DTCS') {
            const raw = side === 'left' ? get('dtcscode') : (get('rxdtcscode') || get('dtcscode'));
            const code = standardDcs(raw);
            return { tone: 'DTCS', value: code };
          }
          return null;
        };
        let tx = null, rx = null;
        const tm = get('tone').toUpperCase();
        if (tm === 'TONE') {
          tx = sideFor('Tone', 'left');
          rx = { tone: 'none', value: '' };
        } else if (tm === 'TSQL') {
          tx = sideFor('Tone', 'right');
          rx = (tx && tx.value) ? { tone: 'Tone', value: tx.value } : { tone: 'none', value: '' };
        } else if (tm === 'TSQL-R') {
          tx = { tone: '', value: '' };
          const r = sideFor('Tone', 'right');
          rx = (r && r.value) ? r : { tone: 'none', value: '' };
        } else if (tm === 'DTCS') {
          const code = standardDcs(get('dtcscode'));
          tx = code ? { tone: 'DTCS', value: code } : { tone: '', value: '' };
          rx = code ? { tone: 'DTCS', value: code } : { tone: 'none', value: '' };
        } else if (tm === 'DTCS-R') {
          const code = standardDcs(get('rxdtcscode') || get('dtcscode'));
          tx = { tone: '', value: '' };
          rx = code ? { tone: 'DTCS', value: code } : { tone: 'none', value: '' };
        } else if (tm === 'CROSS') {
          const parts = get('crossmode').split('->');
          const leftKind = (parts[0] || '').trim();
          const rightKind = parts.length > 1 ? (parts[1] || '').trim() : '';
          const left = sideFor(leftKind, 'left');
          const right = sideFor(rightKind, 'right');
          tx = (left && left.value) ? left : { tone: '', value: '' };
          rx = (right && right.value) ? right : { tone: 'none', value: '' };
        } else {
          tx = { tone: '', value: '' };
          rx = null;
        }
        if (!tx || !tx.value) tx = { tone: '', value: '' };
        if (rx && rx.tone !== 'none' && !rx.value) rx = { tone: 'none', value: '' };

        let duplex = '', offset = 0;
        const rawDup = get('duplex').toLowerCase();
        const offVal = Math.abs(parseNum(get('offset')));
        const offAmt = Number.isFinite(offVal) ? offVal : 0;
        if (rawDup === '+') { duplex = '+'; offset = offAmt; }
        else if (rawDup === '-') { duplex = '-'; offset = offAmt; }
        else if (rawDup === 'off') { duplex = 'off'; offset = offAmt; }
        else if (rawDup === 'split') {
          const txFreq = parseNum(get('offset'));
          if (txFreq > 0 && Math.abs(txFreq - f) > 0.0001) {
            duplex = txFreq > f ? '+' : '-';
            offset = Math.abs(txFreq - f);
          } else offset = offAmt;
        } else offset = offAmt;

        const rawMode = get('mode').toUpperCase();
        let mode = 0;
        if (rawMode === 'FM') mode = ((f >= 108 && f < 137) || (f >= 225 && f < 400)) ? 0 : 1;
        else if (rawMode === 'NFM') mode = 2;
        else if (rawMode === 'AM') mode = 3;
        else if (rawMode === 'USB') mode = 4;

        const pw = get('power').toLowerCase();
        const watts = parseNum(pw);
        let power = 0;
        if (/low/.test(pw) || (watts > 0 && watts < 2)) power = 1;
        else if (/mid/.test(pw) || /med/.test(pw) || (watts >= 2 && watts < 4)) power = 2;
        else if (/high/.test(pw) || watts >= 4) power = 3;

        const skipRaw = get('skip').toUpperCase();
        const bankRaw = parseInt(get('bank') || get('zone'), 10);
        ch = {
          name: sanitizeName(get('name')),
          freq: round5(f),
          duplex,
          offset: round5(offset),
          tone: tx.tone || '',
          toneVal: tx.value || '',
          skip: (skipRaw === 'S' || skipRaw === 'SKIP') ? 1 : 0,
          bank: clamp(Number.isFinite(bankRaw) ? bankRaw : 0, 0, 15),
          mode,
          power,
          rxTone: rx ? (rx.tone || '') : '',
          rxVal: rx ? (rx.value || '') : '',
          txInv: tx.tone === 'DTCS' && txPolInv ? 1 : 0,
          rxInv: rx && rx.tone === 'DTCS' && rxPolInv ? 1 : 0
        };
      } else {
        const f = parseNum(c.pick(cells, OUT_FREQ_KEYS));
        if (!(f > 0)) continue;
        let duplex = '', offset = 0;
        const inRaw = c.pick(cells, IN_FREQ_KEYS);
        const inNum = parseNum(inRaw);
        if (inNum > 0) {
          if (Math.abs(inNum - f) > 0.0001) { duplex = inNum > f ? '+' : '-'; offset = Math.abs(inNum - f); }
        } else {
          const offRaw = c.pick(cells, OFFSET_KEYS);
          const dupRaw = c.pick(cells, DUPLEX_KEYS);
          const signSource = /^\s*[+\-]/.test(offRaw) ? offRaw : (/^\s*[+\-]/.test(dupRaw) ? dupRaw : '');
          const sign = signSource.trim().charAt(0);
          let amt = Math.abs(parseNum(offRaw));
          if (!(amt > 0)) amt = Math.abs(parseNum(dupRaw));
          if (sign === '+' || sign === '-') {
            if (!(amt > 0)) amt = f >= 400 ? 5 : f >= 220 ? 1.6 : 0.6;
            duplex = sign; offset = amt;
          } else if (amt > 0) {
            duplex = '+'; offset = amt;
          }
        }
        const rawTone = c.pick(cells, CHIRP_TONE_KEYS);
        const dm = rawTone.match(/D\s*(\d{3})\s*([NI])?/i);
        let tone = '', toneVal = '', txInv = 0;
        if (dm) {
          const code = standardDcs(dm[1]);
          if (code) { tone = 'DTCS'; toneVal = code; if (dm[2] && dm[2].toUpperCase() === 'I') txInv = 1; }
        }
        if (!tone) {
          const tv = nearTone(parseNum(rawTone));
          if (tv) { tone = 'Tone'; toneVal = tv; }
        }
        ch = {
          name: sanitizeName(c.pick(cells, CH_NAME_KEYS)),
          freq: round5(f), duplex, offset: round5(offset), tone, toneVal,
          skip: 0, bank: 0, mode: 0, power: 0, rxTone: '', rxVal: '', txInv, rxInv: 0
        };
      }
      out.push(ch);
    }
    if (!out.length) {
      throw new Error('No channels with a frequency found in that file. Use a CHIRP export or a CSV with a frequency column.');
    }
    return out;
  }

  function channelProblems(ch) {
    const p = [];
    if (!(ch.freq >= 100 && ch.freq < 600)) p.push('Channels must be between 100 and 600 MHz.');
    if (ch.tone === 'Tone' && !TONE_LABELS_SET.has(String(ch.toneVal))) p.push('Pick a standard CTCSS tone.');
    if (ch.tone === 'DTCS' && !DCS.includes(String(ch.toneVal))) p.push('Pick a standard DCS code.');
    if (ch.duplex === '+' || ch.duplex === '-') {
      const off = Number(ch.offset) || 0;
      const tx = ch.duplex === '+' ? ch.freq + off : ch.freq - off;
      if (!(off > 0) || !(tx >= 100 && tx < 600)) {
        p.push('The transmit frequency (' + (Number.isFinite(tx) ? tx.toFixed(4) : '?') + ' MHz) must be between 100 and 600 MHz.');
      }
    }
    if (ch.rxTone === 'Tone' && !TONE_LABELS_SET.has(String(ch.rxVal))) p.push('Pick a standard receive tone.');
    if (ch.rxTone === 'DTCS' && !DCS.includes(String(ch.rxVal))) p.push('Pick a standard receive DCS code.');
    if (ch.rxTone === 'DTCS' && ch.tone === 'DTCS' && String(ch.rxVal) !== String(ch.toneVal)) {
      p.push('The radio keeps one DCS code per channel: use the same code to send and receive.');
    }
    return p;
  }

  function chirpFields(ch) {
    const txKind = ch.tone || '';
    const rxKind = ch.rxTone || '';
    const txVal = String(ch.toneVal || '');
    const rxVal = String(ch.rxVal || '');
    const defTone = '88.5', defDcs = '023';
    let mode = '', rTone = defTone, cTone = defTone, dtcs = defDcs, rxDtcs = defDcs, cross = 'Tone->Tone';
    let first = (txKind === 'DTCS' && ch.txInv) ? 'R' : 'N';
    let second = (rxKind === 'DTCS' && ch.rxInv) ? 'R' : 'N';
    if (!rxKind || rxKind === 'none') {
      if (txKind === 'Tone') { mode = 'Tone'; rTone = txVal; cTone = txVal; }
      else if (txKind === 'DTCS') {
        if (rxKind === 'none') { mode = 'Cross'; cross = 'DTCS->'; dtcs = txVal; rxDtcs = defDcs; second = 'N'; }
        else { mode = 'DTCS'; dtcs = txVal; rxDtcs = txVal; }
      }
    } else if (rxKind === 'Tone') {
      if (txKind === 'Tone') {
        if (rxVal === txVal) { mode = 'TSQL'; rTone = txVal; cTone = txVal; }
        else { mode = 'Cross'; cross = 'Tone->Tone'; rTone = txVal; cTone = rxVal; }
      } else if (txKind === 'DTCS') {
        mode = 'Cross'; cross = 'DTCS->Tone'; dtcs = txVal; rxDtcs = defDcs; cTone = rxVal;
      } else { mode = 'Cross'; cross = '->Tone'; cTone = rxVal; }
      second = 'N';
    } else if (rxKind === 'DTCS') {
      if (txKind === 'DTCS') {
        if (txVal === rxVal) { mode = 'DTCS'; dtcs = txVal; rxDtcs = rxVal; }
        else { mode = 'Cross'; cross = 'DTCS->DTCS'; dtcs = txVal; rxDtcs = rxVal; }
      } else if (txKind === 'Tone') {
        mode = 'Cross'; cross = 'Tone->DTCS'; rTone = txVal; cTone = defTone; rxDtcs = rxVal;
      } else { mode = 'Cross'; cross = '->DTCS'; rxDtcs = rxVal; }
    }
    return { mode, rTone, cTone, dtcs, rxDtcs, cross, polarity: first + second };
  }

  function csvCell(value) {
    const s = String(value == null ? '' : value);
    return /[",\r\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s;
  }
  function channelCsv(list) {
    const head = ['Location', 'Name', 'Frequency', 'Duplex', 'Offset', 'Tone', 'rToneFreq', 'cToneFreq',
      'DtcsCode', 'DtcsPolarity', 'RxDtcsCode', 'CrossMode', 'Mode', 'TStep', 'Skip', 'Comment',
      'URCALL', 'RPT1CALL', 'RPT2CALL', 'Power', 'Bank'];
    const lines = [head.join(',')];
    list.forEach((ch, i) => {
      const f = chirpFields(ch);
      const modeText = ch.mode ? (ch.mode === 1 ? 'FM' : (MODES[ch.mode] || 'FM')) : 'FM';
      const row = [i + 1, ch.name, Number(ch.freq).toFixed(6), ch.duplex || '',
        (Number(ch.offset) || 0).toFixed(6), f.mode, f.rTone, f.cTone, f.dtcs, f.polarity,
        f.rxDtcs, f.cross, modeText, '5.00', ch.skip ? 'S' : '', '', '', '', '',
        ch.power ? POWERS[ch.power] : '', ch.bank || ''];
      lines.push(row.map(csvCell).join(','));
    });
    return lines.join('\r\n') + '\r\n';
  }

  function toneIndex(value) {
    const i = TONE_LABELS.indexOf(String(value));
    return i < 0 ? 0 : i + 1;
  }
  function dcsToNumber(value) {
    return parseInt(String(value), 8) || 0;
  }

  function packChannels(list, options) {
    options = options || {};
    const v90 = options.v90 !== false;
    const includeExtras = options.includeExtras !== false;
    const records = list.map((ch, i) => {
      const txDcs = ch.tone === 'DTCS';
      const rxDcs = ch.rxTone === 'DTCS';
      const rxTone = ch.rxTone === 'Tone';
      const code = txDcs ? dcsToNumber(ch.toneVal) : rxDcs ? dcsToNumber(ch.rxVal) : 0;
      const dcs = v90 ? (code | (rxTone ? (toneIndex(ch.rxVal) << 9) : 0)) : (txDcs ? dcsToNumber(ch.toneVal) : 0);
      const flags = (ch.skip ? 1 : 0) | (ch.duplex === 'off' ? 2 : 0) | (txDcs ? 4 : 0) |
        (v90 && ch.rxTone ? 8 : 0) | (v90 && rxDcs ? 16 : 0) |
        (v90 && txDcs && ch.txInv ? 32 : 0) | (v90 && rxDcs && ch.rxInv ? 64 : 0);
      const shift = ch.duplex === '+' ? Math.round((Number(ch.offset) || 0) * 1e5)
        : ch.duplex === '-' ? -Math.round((Number(ch.offset) || 0) * 1e5) : 0;
      return {
        num: i + 1,
        freq10: Math.round(Number(ch.freq) * 1e5),
        shift,
        dcs,
        tone: ch.tone === 'Tone' ? toneIndex(ch.toneVal) : 0,
        flags,
        name: String(ch.name || ''),
        bank: Number(ch.bank) || 0,
        mp: (((Number(ch.mode) || 0) & 7) << 2) | ((Number(ch.power) || 0) & 3)
      };
    });
    if (includeExtras) {
      for (const [name, mhz] of EXTRA_WEATHER) {
        records.push({ num: records.length + 1, freq10: Math.round(mhz * 1e5), shift: 0, dcs: 0, tone: 0, flags: 1, name, bank: 0, mp: 0 });
      }
      for (const [name, mhz] of EXTRA_SATS) {
        records.push({ num: records.length + 1, freq10: Math.round(mhz * 1e5), shift: 0, dcs: 0, tone: 0, flags: 3, name, bank: 0, mp: 0 });
      }
    }
    if (records.length > TOTAL_CHANNELS) {
      throw new Error('The radio holds up to 1000 channels in total (990 of your own plus 10 built in).');
    }
    const out = new Uint8Array(16 + records.length * 28);
    const dv = new DataView(out.buffer);
    out.set([0x43, 0x48, 0x58, 0x42]);
    dv.setUint32(4, records.length, true);
    records.forEach((r, i) => {
      const o = 16 + i * 28;
      dv.setUint32(o, r.freq10 >>> 0, true);
      dv.setInt32(o + 4, r.shift, true);
      dv.setUint16(o + 8, r.num & 0xFFFF, true);
      dv.setUint16(o + 10, r.dcs & 0xFFFF, true);
      out[o + 12] = r.tone & 0xFF;
      out[o + 13] = r.flags & 0xFF;
      const nm = r.name.replace(/[;\r\n]/g, ',').replace(/[^\x20-\x7e]/g, '?').slice(0, 11);
      for (let j = 0; j < nm.length; j++) out[o + 14 + j] = nm.charCodeAt(j);
      out[o + 26] = r.bank & 15;
      out[o + 27] = r.mp & 0xFF;
    });
    return out;
  }

  function decodeName(bytes, offset, max) {
    let name = '';
    for (let j = 0; j < max; j++) {
      const b = bytes[offset + j];
      if (!b || b === 0xFF) break;
      name += String.fromCharCode(b & 0x7F);
    }
    return name;
  }

  function decodeChannelRecords(bytes, start, count) {
    const list = [];
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    for (let i = 0; i < count; i++) {
      const o = start + i * 28;
      if (o + 28 > bytes.length) break;
      const f10 = dv.getUint32(o, true);
      const shift10 = dv.getInt32(o + 4, true);
      const dcs = dv.getUint16(o + 10, true);
      const toneIdx = bytes[o + 12];
      const flags = bytes[o + 13];
      if (!f10 || f10 === 0xFFFFFFFF) continue;
      const code = dcs & 0x1FF;
      const rxToneIdx = (dcs >>> 9) & 63;
      const xt = !!(flags & 8);
      const hasTxDcs = (xt ? !!(flags & 4) : true) && code !== 0;
      let tone = '', toneVal = '';
      if (hasTxDcs) { tone = 'DTCS'; toneVal = code.toString(8).padStart(3, '0'); }
      else if (toneIdx >= 1 && toneIdx <= 50) { tone = 'Tone'; toneVal = TONE_LABELS[toneIdx - 1]; }
      let rxTone = '';
      if (xt) {
        if ((flags & 16) && code) rxTone = 'DTCS';
        else if (rxToneIdx >= 1 && rxToneIdx <= 50) rxTone = 'Tone';
        else rxTone = 'none';
      }
      const duplex = (flags & 2) ? 'off' : shift10 > 0 ? '+' : shift10 < 0 ? '-' : '';
      const rawMode = (bytes[o + 27] >>> 2) & 7;
      list.push({
        name: decodeName(bytes, o + 14, 11),
        freq: f10 / 1e5,
        duplex,
        offset: Math.abs(shift10) / 1e5,
        tone, toneVal,
        skip: flags & 1 ? 1 : 0,
        bank: bytes[o + 26] & 15,
        mode: rawMode <= 4 ? rawMode : 0,
        power: bytes[o + 27] & 3,
        rxTone,
        rxVal: rxTone === 'DTCS' ? code.toString(8).padStart(3, '0') : rxTone === 'Tone' ? TONE_LABELS[rxToneIdx - 1] : '',
        txInv: (flags & 32) && hasTxDcs ? 1 : 0,
        rxInv: (flags & 64) && rxTone === 'DTCS' ? 1 : 0
      });
    }
    return list;
  }

  const EXTRA_SPEC = EXTRA_WEATHER.map(([name, mhz]) => ({ name, freq10: Math.round(mhz * 1e5) }))
    .concat(EXTRA_SATS.map(([name, mhz]) => ({ name, freq10: Math.round(mhz * 1e5) })));
  /* Remove the 10 built-in channels that packChannels adds after the user's list. */
  function splitExtras(list) {
    const arr = Array.isArray(list) ? list.slice() : [];
    const n = EXTRA_SPEC.length;
    if (arr.length >= n) {
      const tail = arr.slice(arr.length - n);
      const ok = tail.every((ch, i) => {
        const ex = EXTRA_SPEC[i];
        return ch && ch.name === ex.name && Math.round(ch.freq * 1e5) === ex.freq10 &&
          ch.skip === 1 && (ch.duplex === '' || ch.duplex === 'off') &&
          !ch.tone && !ch.toneVal && !ch.rxTone && ch.mode === 0 && ch.power === 0 && ch.bank === 0;
      });
      if (ok) return { list: arr.slice(0, arr.length - n), extras: true };
    }
    return { list: arr, extras: false };
  }

  /* ---- broadcast FM stations (FMX block at 0x1C8000) ---- */
  function cleanFmName(value) {
    return String(value == null ? '' : value).replace(/[^\x20-\x7e]/g, '').slice(0, FM_NAME_MAX);
  }
  function sanitizeFmName(value) {
    return cleanFmName(value).trim();
  }
  function blankFmChannel() {
    return { name: '', freq: 0, mono: 0 };
  }
  function normalizeFmChannel(raw) {
    const ch = blankFmChannel();
    if (!raw || typeof raw !== 'object') return ch;
    ch.name = sanitizeFmName(raw.name == null ? '' : raw.name);
    const f = parseNum(raw.freq);
    ch.freq = Number.isFinite(f) && f > 0 ? f : 0;
    ch.mono = raw.mono ? 1 : 0;
    return ch;
  }
  function fmFreqValid(freq) {
    const n = Number(freq);
    if (!Number.isFinite(n)) return false;
    const t = Math.round(n * 10);
    return Math.abs(n * 10 - t) < 1e-6 && t >= 875 && t <= 1080;
  }
  function fmChannelProblems(ch, index, list) {
    const p = [];
    const freq = Number(ch && ch.freq);
    if (!(freq > 0)) p.push('Enter a frequency from 87.5 to 108.0 MHz.');
    else if (!fmFreqValid(freq)) p.push('Use 87.5 to 108.0 MHz in steps of 0.1 MHz.');
    else if (Array.isArray(list) && list.some((o, j) => j !== index && o && Math.round(Number(o.freq) * 10) === Math.round(freq * 10))) {
      p.push('Another station in this list uses this frequency.');
    }
    return p;
  }
  function packFmChannels(list) {
    const keep = (Array.isArray(list) ? list : []).slice(0, FM_MAX).map(ch => ({
      name: sanitizeFmName(ch && ch.name),
      freq10: Math.round(Number(ch && ch.freq) * 10),
      mono: ch && ch.mono ? 1 : 0
    }));
    const out = new Uint8Array(16 + keep.length * 16);
    const dv = new DataView(out.buffer);
    out.set([0x46, 0x4D, 0x58, 0x42]);            // 'FMXB'
    dv.setUint32(4, keep.length, true);
    keep.forEach((ch, i) => {
      const o = 16 + i * 16;
      dv.setUint16(o, ch.freq10 & 0xFFFF, true);
      out[o + 2] = ch.mono;
      for (let j = 0; j < ch.name.length; j++) out[o + 4 + j] = ch.name.charCodeAt(j);
    });
    return { bytes: out, count: keep.length };
  }
  function decodeFmRecords(raw, start, count) {
    const bytes = raw instanceof Uint8Array ? raw : new Uint8Array(raw);
    const base = start || 0;
    const out = [];
    for (let i = 0; i < count; i++) {
      const o = base + i * 16;
      if (o + 16 > bytes.length) break;
      const dv = new DataView(bytes.buffer, bytes.byteOffset + o, 16);
      const f = dv.getUint16(0, true);
      const flags = bytes[o + 2];
      let s = '';
      for (let j = 0; j < FM_NAME_MAX; j++) {
        const c = bytes[o + 4 + j];
        if (!c) break;
        s += (c >= 0x20 && c <= 0x7e) ? String.fromCharCode(c) : ' ';
      }
      out.push({ name: sanitizeFmName(s), freq: f >= 875 && f <= 1080 ? f / 10 : 0, mono: flags & 1 ? 1 : 0 });
    }
    return out;
  }

  /* ---- repeaters ---- */
  function stripPreamble(text) {
    text = String(text == null ? '' : text).replace(/^\uFEFF/, '').replace(/^(?:[ \t]*\r?\n)+/, '');
    if (/^\s*DATA_SPEC_VERSION/i.test(text)) {
      const nl = text.search(/\r?\n/);
      text = nl < 0 ? '' : text.slice(nl + 1);
    }
    return text;
  }
  function inBand10(hz10) {
    return (hz10 >= 14400000 && hz10 <= 14800000) ||
      (hz10 >= 42000000 && hz10 <= 45000000) ||
      (hz10 >= 46255000 && hz10 <= 46772500);
  }
  function parseRepeaters(text) {
    const table = parseTable(stripPreamble(text));
    const c = makeColumns(table.headers);
    const list = [];
    const fwCol = c.col(['fmwide']);
    const fnCol = c.col(['fmnarrow']);
    const yes = v => { const s = String(v == null ? '' : v).trim().toUpperCase(); return s === 'Y' || s === 'YES' || s === '1' || s === 'TRUE'; };
    for (const cells of table.rows) {
      const outMhz = parseNum(c.pick(cells, OUT_FREQ_KEYS));
      if (!(outMhz > 0)) continue;
      let inMhz = parseNum(c.pick(cells, IN_FREQ_KEYS));
      if (!(inMhz > 0)) {
        const offRaw = c.pick(cells, OFFSET_KEYS);
        const dupRaw = c.pick(cells, DUPLEX_KEYS);
        const signSource = /^\s*[+\-]/.test(offRaw) ? offRaw : (/^\s*[+\-]/.test(dupRaw) ? dupRaw : '');
        const sign = signSource.trim().charAt(0);
        if (sign === '+' || sign === '-') {
          let amt = Math.abs(parseNum(offRaw));
          if (!(amt > 0)) amt = Math.abs(parseNum(dupRaw));
          if (!(amt > 0)) amt = outMhz < 300 ? 0.6 : 5;
          inMhz = sign === '+' ? outMhz + amt : outMhz - amt;
        } else inMhz = outMhz;
      }
      const lat = parseNum(c.pick(cells, ['latitude', 'lat']));
      const lon = parseNum(c.pick(cells, ['longitude', 'long', 'lon', 'lng']));
      if (!(Math.abs(lat) <= 90) || !(Math.abs(lon) <= 180) || (lat === 0 && lon === 0)) continue;
      if (fwCol >= 0 || fnCol >= 0) {
        if (!(fwCol >= 0 && yes(cells[fwCol])) && !(fnCol >= 0 && yes(cells[fnCol]))) continue;
      }
      const f = Math.round(outMhz * 1e5);
      const tx = Math.round(inMhz * 1e5);
      if (!inBand10(f) || !inBand10(tx)) continue;
      const tone = standardToneIndex(parseNum(c.pick(cells, ['ctcssin', 'uplinkctcss', 'uplinktone', 'pl', 'tone', 'ctcss', 'rxctcss', 'txctcss', 'accesstone', 'toneup'])));
      const call = c.pick(cells, CALL_KEYS).toUpperCase().replace(/[^A-Z0-9/]/g, '').slice(0, 6);
      const place = c.pick(cells, PLACE_KEYS).replace(/[^\x20-\x7e]/g, '').slice(0, 24);
      list.push({ freq10: f, shift10: tx - f, lat, lon, tone, call, place });
    }
    if (!list.length) {
      const head = table.headers.join(' ').toLowerCase();
      if (/rtonefreq|ctonefreq|duplex/.test(head) && !/lat/.test(head)) {
        throw new Error('That is a CHIRP export: it has no latitude and longitude, so the nearest repeaters cannot be worked out. Load it as channels in the Channels tab instead.');
      }
      throw new Error('No FM repeaters on 2 m, 70 cm or GMRS with a latitude and longitude were found in that file. The list needs latitude, longitude and frequency columns.');
    }
    return list;
  }
  function miles(a, b) {
    const cos = Math.cos((a.lat + b.lat) / 2 * Math.PI / 180);
    const dy = (a.lat - b.lat) * 69.05;
    const dx = (a.lon - b.lon) * 69.17 * cos;
    return Math.hypot(dx, dy);
  }
  function packRepeaters(list, near) {
    let keep = list.slice();
    if (near) keep.sort((a, b) => miles(a, near) - miles(b, near));
    const dropped = Math.max(0, keep.length - RP_MAX);
    keep = keep.slice(0, RP_MAX).sort((a, b) => a.freq10 - b.freq10);
    const out = new Uint8Array(16 + keep.length * 24);
    const dv = new DataView(out.buffer);
    out.set([0x52, 0x50, 0x58, 0x42]);
    dv.setUint32(4, keep.length, true);
    keep.forEach((r, i) => {
      const o = 16 + i * 24;
      dv.setUint32(o, r.freq10 >>> 0, true);
      dv.setInt32(o + 4, r.shift10, true);
      dv.setInt32(o + 8, Math.round(r.lat * 600000), true);
      dv.setInt32(o + 12, Math.round(r.lon * 600000), true);
      out[o + 16] = r.tone & 255;
      const call = String(r.call || '').replace(/[^A-Z0-9/]/g, '').slice(0, 6);
      for (let j = 0; j < call.length; j++) out[o + 18 + j] = call.charCodeAt(j) & 0x7F;
    });
    return { bytes: out, count: keep.length, dropped, vhf: keep.filter(r => r.freq10 < 30000000).length };
  }

  /* ---- zip reader ---- */
  async function zipText(buffer, want, avoid) {
    const bytes = buffer instanceof Uint8Array ? buffer : new Uint8Array(buffer);
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const decoder = new TextDecoder('utf-8');
    let eocd = -1;
    for (let i = bytes.length - 22; i >= 0 && i >= bytes.length - 66000; i--) {
      if (dv.getUint32(i, true) === 0x06054b50) { eocd = i; break; }
    }
    if (eocd < 0) throw new Error('That file is not a zip archive.');
    const count = dv.getUint16(eocd + 10, true);
    let p = dv.getUint32(eocd + 16, true);
    for (let k = 0; k < count; k++) {
      if (p + 46 > bytes.length || dv.getUint32(p, true) !== 0x02014b50) break;
      const flags = dv.getUint16(p + 8, true);
      const method = dv.getUint16(p + 10, true);
      const csize = dv.getUint32(p + 20, true);
      const nameLen = dv.getUint16(p + 28, true);
      const extraLen = dv.getUint16(p + 30, true);
      const commentLen = dv.getUint16(p + 32, true);
      const localOffset = dv.getUint32(p + 42, true);
      const name = decoder.decode(bytes.subarray(p + 46, p + 46 + nameLen));
      if (want.test(name) && !(avoid && avoid.test(name))) {
        if (flags & 1) throw new Error('That zip file is password protected. Unpack it yourself and pick the CSV file inside.');
        if (localOffset + 30 > bytes.length || dv.getUint32(localOffset, true) !== 0x04034b50) throw new Error('That zip file is damaged.');
        const start = localOffset + 30 + dv.getUint16(localOffset + 26, true) + dv.getUint16(localOffset + 28, true);
        const data = bytes.subarray(start, start + csize);
        if (method === 0) return decoder.decode(data);
        if (method === 8) {
          if (typeof DecompressionStream === 'undefined') throw new Error("This browser cannot unpack that zip here. Unpack it yourself and pick the CSV file inside.");
          const stream = new Blob([data]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
          return decoder.decode(new Uint8Array(await new Response(stream).arrayBuffer()));
        }
        throw new Error('That zip uses an unsupported compression method. Unpack it yourself and pick the CSV file inside.');
      }
      p += 46 + nameLen + extraLen + commentLen;
    }
    throw new Error('No matching file was found inside that zip.');
  }

  /* ---- satellites ---- */
  const MU = 398600.4418, RE = 6378.137, J2 = 1.08262668e-3, TAU = 2 * Math.PI, D2R = Math.PI / 180;

  function parseTle(line1, line2) {
    const l1 = String(line1 || ''), l2 = String(line2 || '');
    const yy = parseInt(l1.slice(18, 20), 10);
    const day = parseFloat(l1.slice(20, 32));
    const year = yy < 57 ? 2000 + yy : 1900 + yy;
    const epoch = Date.UTC(year, 0, 1) / 1000 + (day - 1) * 86400;
    const ndot2 = parseFloat(l1.slice(33, 43)) * TAU / (86400 * 86400);
    const incDeg = parseFloat(l2.slice(8, 16));
    const raanDeg = parseFloat(l2.slice(17, 25));
    const ecc = parseFloat('0.' + l2.slice(26, 33).trim());
    const argpDeg = parseFloat(l2.slice(34, 42));
    const m0Deg = parseFloat(l2.slice(43, 51));
    const revPerDay = parseFloat(l2.slice(52, 63));
    if (![yy, day, epoch, ndot2, incDeg, raanDeg, ecc, argpDeg, m0Deg, revPerDay].every(Number.isFinite) ||
        !(revPerDay > 0) || !(ecc >= 0 && ecc < 1)) {
      throw new Error('That two-line element set could not be read.');
    }
    const inc = incDeg * D2R, raan = raanDeg * D2R, argp = argpDeg * D2R, m0 = m0Deg * D2R;
    const n = revPerDay * TAU / 86400;
    const k2 = J2 * RE * RE / 2;
    const ci = Math.cos(inc);
    const x = (3 * ci * ci - 1) / Math.pow(1 - ecc * ecc, 1.5);
    const a1 = Math.cbrt(MU / (n * n));
    const d1 = 1.5 * k2 * x / (a1 * a1);
    const a0 = a1 * (1 - d1 / 3 - d1 * d1 - 134 / 81 * d1 * d1 * d1);
    const d0 = 1.5 * k2 * x / (a0 * a0);
    const nb = n / (1 + d0);
    const a = a0 / (1 - d0);
    const p = a * (1 - ecc * ecc);
    const k = 1.5 * J2 * (RE / p) * (RE / p) * nb;
    return {
      epoch, ndot2, inc, raan, ecc, argp, m0, n, a,
      raanDot: -k * ci,
      argpDot: k * (2 - 2.5 * Math.sin(inc) * Math.sin(inc)),
      norad: parseInt(l2.slice(2, 7), 10)
    };
  }
  function parseTleText(text) {
    const lines = String(text || '').split(/\r?\n/).map(l => l.trimEnd()).filter(l => l.trim() !== '');
    const out = {};
    for (let i = 0; i + 1 < lines.length; i++) {
      if (lines[i].startsWith('1 ') && lines[i + 1].startsWith('2 ')) {
        const id = parseInt(lines[i + 1].slice(2, 7), 10);
        if (Number.isFinite(id)) out[id] = [lines[i], lines[i + 1]];
      }
    }
    return out;
  }
  function gmst(unix) {
    const d = unix / 86400 + 2440587.5 - 2451545.0;
    return ((((280.46061837 + 360.98564736629 * d) % 360) + 360) % 360) * D2R;
  }
  function satelliteEcef(s, unix) {
    const dt = unix - s.epoch;
    let M = s.m0 + s.n * dt + s.ndot2 * dt * dt;
    M = ((M % TAU) + TAU) % TAU;
    let E = M;
    for (let i = 0; i < 8; i++) E -= (E - s.ecc * Math.sin(E) - M) / (1 - s.ecc * Math.cos(E));
    const nu = 2 * Math.atan2(Math.sqrt(1 + s.ecc) * Math.sin(E / 2), Math.sqrt(1 - s.ecc) * Math.cos(E / 2));
    const r = s.a * (1 - s.ecc * Math.cos(E));
    const u = s.argp + s.argpDot * dt + nu;
    const O = s.raan + s.raanDot * dt;
    const cu = Math.cos(u), su = Math.sin(u), cO = Math.cos(O), sO = Math.sin(O);
    const ci = Math.cos(s.inc), si = Math.sin(s.inc);
    const x = r * (cO * cu - sO * su * ci);
    const y = r * (sO * cu + cO * su * ci);
    const z = r * su * si;
    const g = gmst(unix);
    return [x * Math.cos(g) + y * Math.sin(g), -x * Math.sin(g) + y * Math.cos(g), z];
  }
  function observer(latDeg, lonDeg, altM) {
    const lat = latDeg * D2R, lon = lonDeg * D2R;
    const flatten = 1 / 298.257223563;
    const e2 = flatten * (2 - flatten);
    const h = (altM || 0) / 1000;
    const N = RE / Math.sqrt(1 - e2 * Math.sin(lat) * Math.sin(lat));
    const pos = [
      (N + h) * Math.cos(lat) * Math.cos(lon),
      (N + h) * Math.cos(lat) * Math.sin(lon),
      (N * (1 - e2) + h) * Math.sin(lat)
    ];
    return { lat, lon, pos };
  }
  function look(s, obs, unix) {
    const q = satelliteEcef(s, unix);
    const dx = q[0] - obs.pos[0], dy = q[1] - obs.pos[1], dz = q[2] - obs.pos[2];
    const sl = Math.sin(obs.lat), cl = Math.cos(obs.lat);
    const so = Math.sin(obs.lon), co = Math.cos(obs.lon);
    const east = -so * dx + co * dy;
    const north = -sl * co * dx - sl * so * dy + cl * dz;
    const up = cl * co * dx + cl * so * dy + sl * dz;
    const range = Math.sqrt(dx * dx + dy * dy + dz * dz);
    return {
      az: ((Math.atan2(east, north) / D2R) + 360) % 360,
      el: Math.asin(up / range) / D2R,
      range
    };
  }
  function findPasses(s, obs, fromUnix, days, minEl) {
    const passes = [];
    const end = fromUnix + days * 86400;
    const threshold = minEl == null ? 10 : minEl;
    const elevationAt = t => look(s, obs, t).el;
    const horizon = (a, b) => {
      let lo = a, hi = b;
      for (let i = 0; i < 20; i++) {
        const mid = (lo + hi) / 2;
        if ((elevationAt(lo) > 0) === (elevationAt(mid) > 0)) lo = mid; else hi = mid;
      }
      return (lo + hi) / 2;
    };
    let prev = elevationAt(fromUnix);
    let rise = prev > 0 ? fromUnix : null;
    for (let t = fromUnix + 20; t <= end; t += 20) {
      const el = elevationAt(t);
      if (prev <= 0 && el > 0) rise = horizon(t - 20, t);
      else if (prev > 0 && el <= 0 && rise !== null) {
        const set = horizon(t - 20, t);
        const duration = set - rise;
        if (duration >= 60 && duration < 65000) {
          const p = { t: Math.round(rise), dur: Math.round(duration), az: [], el: [], rr: [], maxEl: 0 };
          for (let j = 0; j < 9; j++) {
            const ts = rise + duration * j / 8;
            const l = look(s, obs, ts);
            p.az.push(l.az);
            p.el.push(Math.max(0, l.el));
            p.rr.push((look(s, obs, ts + 0.5).range - look(s, obs, ts - 0.5).range) * 1000);
          }
          for (let ts = rise; ts <= set; ts += 5) p.maxEl = Math.max(p.maxEl, elevationAt(ts));
          if (p.maxEl >= threshold) passes.push(p);
        }
        rise = null;
      }
      prev = el;
    }
    return passes;
  }
  function packSatellites(sats, latDeg, lonDeg, fromUnix, days, minEl) {
    const obs = observer(latDeg, lonDeg, 0);
    const chosen = sats.slice(0, SAT_MAX);
    const all = [];
    chosen.forEach((sat, index) => {
      if (!sat.tle || !sat.tle[0] || !sat.tle[1]) throw new Error('Missing orbit data for ' + (sat.name || 'a satellite') + '.');
      const parsed = parseTle(sat.tle[0], sat.tle[1]);
      for (const p of findPasses(parsed, obs, fromUnix, days, minEl == null ? 10 : minEl)) {
        all.push(Object.assign(p, { sat: index }));
      }
    });
    all.sort((a, b) => a.t - b.t);
    const passes = all.slice(0, PASS_MAX);
    const out = new Uint8Array(400 + passes.length * 36);
    const dv = new DataView(out.buffer);
    out.set([0x53, 0x41, 0x58, 0x42]);
    dv.setUint32(4, Math.round(fromUnix), true);
    dv.setUint16(8, passes.length, true);
    dv.setUint16(10, chosen.length, true);
    chosen.forEach((sat, i) => {
      const o = 16 + i * 24;
      const name = String(sat.name || '').replace(/[^\x20-\x7e]/g, '?').slice(0, 7);
      for (let j = 0; j < name.length; j++) out[o + j] = name.charCodeAt(j);
      dv.setUint32(o + 8, Math.round((sat.down || 0) * 1e5), true);
      dv.setUint32(o + 12, Math.round((sat.up || 0) * 1e5), true);
      out[o + 16] = sat.tone ? standardToneIndex(sat.tone) : 0;
    });
    passes.forEach((p, i) => {
      const o = 400 + i * 36;
      dv.setUint32(o, p.t >>> 0, true);
      dv.setUint16(o + 4, p.dur, true);
      out[o + 6] = p.sat;
      out[o + 7] = clamp(Math.round(p.maxEl), 0, 90);
      for (let j = 0; j < 9; j++) {
        out[o + 8 + j] = Math.round(p.az[j] / 2) % 180;
        out[o + 17 + j] = clamp(Math.round(p.el[j]), 0, 90);
        dv.setInt8(o + 26 + j, clamp(Math.round(p.rr[j] / 60), -127, 127));
      }
    });
    return { bytes: out, passes, total: all.length, last: passes.length ? passes[passes.length - 1].t : 0 };
  }
  function usableUplink(upMhz) {
    return upMhz && ((upMhz >= 144 && upMhz <= 148) || (upMhz >= 420 && upMhz <= 450)) ? upMhz : 0;
  }

  root.WXData = {
    TONES, TONE_LABELS, DCS, MODES, POWERS, MAX_CHANNELS, TOTAL_CHANNELS, BANK_COUNT, BANK_MASK, BANK_NAME_MAX, RP_MAX, SAT_MAX, PASS_MAX,
    FM_MAX, FM_NAME_MAX, FM_LO, FM_HI,
    EXTRA_WEATHER, EXTRA_SATS, DEFAULTS,
    parseNum, sanitizeName, cleanBankName, sanitizeBankName, blankChannel, defaultChannels, nearTone, standardToneIndex, standardDcs,
    splitCsv, parseChannelCsv, channelProblems, chirpFields, channelCsv, packChannels, decodeChannelRecords, splitExtras,
    cleanFmName, sanitizeFmName, blankFmChannel, normalizeFmChannel, fmFreqValid, fmChannelProblems, packFmChannels, decodeFmRecords,
    parseRepeaters, miles, packRepeaters, zipText,
    parseTle, parseTleText, observer, look, findPasses, packSatellites, usableUplink
  };
})(typeof window !== 'undefined' ? window : globalThis);
