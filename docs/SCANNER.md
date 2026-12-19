# WaveX Scanner (`wavex_scanner` branch)

A receive-only build of WaveX for the Baofeng UV-32, based on the listen-only
build. Version string: `10.4scan` (FW_VER `10.4`, FW_TAG `scan`).

This file records what changed, the audit of the remaining code, and a list of
scanner features (from Uniden, Whistler/GRE and others) that fit this radio.

## 1. What was removed

- **Transmit path:** `tx_start`, `tx_stop`, `tx_ok`, `tx_band_ok`, `tx_freq`,
  `tx_level`, PA register set-up, microphone ADC, MDC/roger/tail/1750 Hz/
  busy-lock/VOX/talk-timer logic, PTT and side-button TX power actions.
- **Settings:** TX, TX power, TX tone/DCS, Mic, 1750 Hz, Roger, MDC ID, VOX,
  Busy lock, Tail cut. The settings save record is unchanged in size; removed
  fields are written as 0 and stale values in old records are ignored.
- **Apps:** TEXT (word prediction, T9, chat, GPS-position send), DTMF keypad
  app, speech output (formant TTS, recorded voice, phoneme table).
- **SAT:** uplink tuning and transmit.
- **Web pages:** `index.html` has one scanner image (`PROGRAMS.scan`) instead
  of Full/Listen/Lite presets and the WXCF build/transmit options.
  `link.html` has no Messages tab or send box. `radio.html` keeps the channel
  and satellite formats (Tone is the channel's receive tone; power and uplink
  are ignored by the firmware) and labels them so.
- **Source files deleted:** `src/au_cb.h` (AU CB TX rules), `src/t9dict.h`,
  `tests/test_au_cb.c`. Kept: `src/pocsag_rx.h`, `src/pocsag_history.h`
  (optional `WX_PAGER=1` build).

## 2. What remains

- Dock: RADIO, SCAN, GPS, SETUP. Grid apps: SCOPE, REPEAT, SAT, FM, DUAL,
  COMPASS, RANGE, COUNTER, CLOCK, TOOLS, plus PAGER when built with
  `WX_PAGER=1`. The old TEXT, DTMF, HUNT, APRS, SMETER and WAYPT slots are
  empty.
- Channels (up to 1000 with zones), VFO, sides A and B, dual watch, priority
  channel, skip list, scan groups (All, Ham, GMRS, Air, Other), weather alert
  watch, battery saver, key lock, reverse (repeater input), repeater offset
  screen, auto tone / auto DCS receive readout, Ch squelch, MDC1200 Caller ID
  or DTMF decode on the home screen, FM broadcast with FM watch and RDS,
  GPS, Bluetooth (status, remote keys, channels, Studio, OTA update).
- Web tools: `index.html` flasher (scanner image + optional CHIRP CSV),
  `link.html` Bluetooth remote and updater, `radio.html` channel, repeater
  and satellite editor (Studio is not part of `radio.html`).

## 3. Audit of the receive-only code

### Fixed while stripping

1. **Build break in the app grid (real logic-to-library bug).** Once the
   number of grid apps became a compile-time constant (`sizeof order0`), LLVM
   recognised the `while (t >= NG && t >= base + 3) t -= 3;` loop as a
   division by 3 and emitted a call to `__aeabi_uidivmod`, which does not
   exist on this Cortex-M0 build. Replaced with an equivalent bounded `if`
   pair; no library divide is linked.
2. **Restored accidentally removed Bluetooth helpers** (`bt_dec`, `bt_deg`,
   `bt_status`). The status line still has the `tx` field for protocol
   compatibility and now always sends `0`; `#wx` reports `tx=locked hide=0`
   and `#st` reports `tx=0`.
3. **Microphone ADC disabled.** `batt_init()` now sets only PA1 (battery) to
   analog mode; PA0 (microphone level for VOX) is left alone.
4. **Diagnostics screen** no longer reads removed transmit tone state; it
   shows `RX` (what the chip detects) and `SET` (the tone/code declared for
   the current channel or VFO).
5. **Repeater offset screen** no longer reads `tx_band_ok()` or channel
   `CH_NOTX` flags; it shows `RX` and `IN` (the reverse/repeater input
   frequency).
6. **Boot tone output** kept as a small `spk_out()` helper; the former
   `tts_out` name no longer implies speech.
7. **Caller ID / DTMF listener** is receive-only background code:
   `t_bg_arm()` saves the chip registers it touches, `t_bg_stop()` restores
   them and retunes. DTMF decode is off while Caller ID is on (shared FSK
   modem). The Settings footer says so. Its packet wait was cut from 350 to
   60 steps (about 120 ms) so a data burst cannot block a key press for most
   of a second.
8. **Missing forward declarations** (`t_bg_stop`, `t_poll`) added; unused
   `rbox` helper, `nb_left` timer and other dead TX/TEXT leftovers removed.
   `-Wall -Wextra -Werror` is clean for both `WX_PAGER=0` and `WX_PAGER=1`.

### Known limits and remaining findings (not changed)

- **Modem polling still blocks briefly.** `t_modem_poll()` can pause key
  handling for up to about 120 ms after the last word of an MDC1200/DTMF
  packet. A longer-term fix is to bail out when a key is pending.
- **Listener set-up is torn down on every key press.** On the home screen,
  `on_key()` calls `t_close()` whenever the listener is armed (register
  restore + `rf_tune()`), then the main loop arms it again on the next pass.
  This costs chip writes and a retune per key and can add a click. Only tear
  down and re-arm when the frequency, mode or screen actually changes.
- **Listener only runs on the home screen** while not scanning, not in dual
  watch's other-side phase, and not beside a DCS receive code.
- **Squelch/code search interaction:** `t_modem_poll()` closes the squelch on
  a data start (`squelch(0)`) to keep the modem warble out of the speaker.
  When scanning with Caller ID on, the listener is stopped, so no warble
  mute is applied during a scan.
- **Scan uses the chip's squelch decision**, then waits `scan_wait` (3 loops
  with factory squelch, 1 with classic) before moving on; a carrier alone
  does not lock the scan. This is the intended fast scan, but it means very
  short transmissions can be missed.
- **No hardware verification yet.** The scanner image compiles and the
  flasher page embeds it (CRC-16 checked), but it has not been run on a
  radio. The receive path is inherited from the main firmware.
- **Flash headroom:** single image 95,584 bytes (27,296 free of the 120 KB
  limit); with `WX_PAGER=1` 99,712 bytes (23,168 free). Space exists for one
  or two small scan features, not for large tables.

### Efficiency notes for a scanner

- Scan hop timing is already fast (main loop looks every ~8 ms while
  scanning; screen repaint is suppressed while hopping). Display redraws and
  chip register checks are the main remaining per-hop costs; `rf_chk` runs
  about twice a second and is cheap.
- The background modem listener costs 10 register reads to arm and 10 writes
  to disarm. Avoiding the arm/disarm churn above saves most of its overhead.
- `dtmf_got()` and `mdc_take()` only run on events, so they are cheap at idle.
- Settings load/save is word-based and compatible; `vrx` (VFO receive code)
  rides in the old spare bits and old TX codes in the low byte of word 12
  are ignored safely.

## 4. Scanner feature brainstorm (Uniden / Whistler / GRE style)

| Feature | What it is | Fit on the UV-32 |
|---|---|---|
| **Close Call / RF capture** | Stop on any strong nearby signal and show or save it. | Good: COUNTER already reads a nearby keyed radio. Add an RSSI-rise trigger (threshold + short dwell) that tunes the VFO and logs the frequency into a "hits" list. |
| **Service search** | Scan preset bands (Public Safety, Air, Marine, Railroad, GMRS/FRS, Ham, Weather) with the right step and mode. | Good: a table of band ranges + modes + steps; reuse the existing scan engine and screen. Air needs 8.33 kHz and 25 kHz steps. |
| **Custom search ranges** | Program lower/upper frequency, step and mode, then search. | Good: store 5–10 ranges in the settings/flash area; RANGE app already screens a band. |
| **Band scope** | Small spectrum display around the current frequency with a marker; tap to tune. | Partial: SCOPE exists as a sweeping bar/waterfall. Add a zoomed band-scope view (span ±25/±50/±100 kHz) and tune-to-marker. |
| **Priority scan / priority watch** | Sample a priority channel while scanning or listening. | Good: dual watch and a `prio` setting already exist. While scanning, insert the priority channel every N steps; optionally use the second side as a priority receiver. |
| **Scan delay / resume modes** | Wait 2 s after a signal drops; resume on carrier, tone or search. | Good: add a delay setting (0–5 s) and "resume on tone/carrier". Small code, uses existing squelch/tone checks. |
| **Temporary lockout** | Skip a channel during this scan session only; it returns on power cycle. | Good: skip list already exists (Back). Add a long-press or P1 action for a temporary bitmask in RAM (up to 128 channels), cleared at boot. |
| **Scan lists / banks** | Select named lists or banks (e.g. Bank 1..10) to scan instead of one category. | Good: zones already exist. Add bank membership or "scan only this zone/list" with a quick bank toggle screen; website can set the list. |
| **Per-channel delay / beep alert** | Channel alert beep and flash when a channel opens. | Good: 1 flag bit + a short beep (`beep_m`) and screen flash. Useful for priority/emergency channels. |
| **Alert / tone-out** | Detect two-tone, DTMF or long tones (fire/EMS paging) and alarm. | Partial: DTMF decoding exists (Caller ID mode off). Add a simple DTMF sequence match for one stored alert code; two-tone detection needs timer/ADC work on the audio path. |
| **CTCSS/DCS code search** | Show the tone or code found on a signal; store it to the channel. | Mostly there: auto tone / auto DCS readout and the COUNTER app copy a tone. Add "store tone/code into this channel" and a persistent search mode while scanning. |
| **Data skip** | Ignore channels with digital/data noise while scanning. | Good: use the modem/DTMF detect or a short noise-burst check before locking; one rule in the scan settle logic. |
| **Birdie / intermod skip** | Skip known internally generated birdie frequencies. | Good: a small table of known birdies for this radio, or mark them as skip in the default list. |
| **Hit log / discovery** | Log every new frequency with time, RSSI and tone; review later on the radio or website. | Mostly there: Heard log stores hits in the memory chip. Extend it with RSSI, CTCSS/DCS and a website download over Bluetooth. |
| **Signal strength / peak hold** | Peak-hold S-meter and RSSI history on the scope. | Good: RSSI is read every pass; keep a peak value and decay. |
| **Alpha tags** | Longer channel names shown while scanning. | Partial: channels carry 8-character names; the info/Bluetooth name can be longer. A wider tag in the home layout is a UI change. |
| **Scan speed / turbo search** | Skip empty channels faster, adjustable scan rate. | Good: tune the `scan_wait` and hop interval; add a "Fast/Normal" scan setting. |
| **Weather scan + alert** | Scan NOAA channels and alarm on the 1050 Hz tone. | Already present (WX alert watch). SAME decoding would need audio tone decoding and is not practical here. |
| **POCSAG pager receive** | Decode pager messages (numeric/alpha). | Already in the repo as `WX_PAGER=1`; fits in the free flash (about 4 KB). Could become default in the scanner build. |
| **Audio recording** | Record received audio to the flash chip. | Not practical: the radio chip audio path is not routed to the MCU, and the memory chip is small and slow. |
| **Trunking / digital modes (P25, DMR, Fusion)** | Follow trunked systems or decode digital voice. | Not practical on this hardware: no baseband audio to the MCU, limited RAM/CPU, and the chip is analog FM/AM/USB only. |

### Suggested first steps

1. Scan delay + temporary lockout + close-call/RSSI capture (small, high value).
2. Fix the modem-listener arm/disarm churn and bound the polling loop.
3. Service search presets and a per-channel alert flag.
4. Promote `WX_PAGER=1` to the default scanner image if the pager app is wanted.
