# WaveX Scanner (`wavex_scanner` branch)

A receive-only build of WaveX for the Baofeng UV-32, based on the listen-only
build. Version string: `10.4scan6` (FW_VER `10.4`, FW_TAG `scan6`), shown
in Settings, Diagnostics, the boot screen and Bluetooth. Includes the first
version of the 4VFO display and watch (Channels or VFO); the display choice is
also backed up in the offsets page when the 4VFO page has no valid record.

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
  COMPASS, RANGE, COUNTER, CLOSE (Close Call), CLOCK, TOOLS, plus PAGER when
  built with `WX_PAGER=1`. The old TEXT, DTMF, HUNT, APRS, SMETER and WAYPT
  slots are empty.
- Channels (up to 1000 with 15 scan banks), VFO, sides A and B, dual watch,
  4VFO (four VFO slots A-D, first version), priority channel, skip list, scan groups (All, Ham, GMRS, Air, Other), scan delay
  (Off, 1-5 s; default 3 s), scan resume (Normal, Carrier, Time), temporary
  lockout during a channel scan (P1; RAM only, cleared at power off or by
  Settings > Skips), weather alert watch, battery saver, key lock, reverse
  (repeater input), repeater offset screen, auto tone / auto DCS receive
  readout, Ch squelch, MDC1200 Caller ID or DTMF decode on the home screen, FM
  broadcast with FM watch and RDS, GPS, Bluetooth (status, remote keys,
  channels, Studio, OTA update).
- Web tools: `index.html` flasher (scanner image + optional CHIRP CSV),
  `link.html` Bluetooth remote and updater, `radio.html` channel, scan bank,
  repeater and satellite editor (Studio is not part of `radio.html`).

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
   `t_bg_arm()` saves the nine chip registers it touches, `t_bg_stop()`
   restores them and retunes. DTMF decode is off while Caller ID is on
   (shared FSK modem). The Settings footer says so. Its packet wait was cut
   from 350 to 60 steps (about 120 ms) so a data burst cannot block a key
   press for most of a second.
8. **Missing forward declarations** (`t_bg_stop`, `t_poll`) added; unused
   `rbox` helper, `nb_left` timer and other dead TX/TEXT leftovers removed.
   `-Wall -Wextra -Werror` is clean for both `WX_PAGER=0` and `WX_PAGER=1`.
9. **No listener tear-down on home key presses; packet poll yields to keys.**
   `on_key()` no longer calls `t_close()` on every home key. The listener
   stays armed on the home screen, and a key that tunes or changes mode
   (CH/VFO, side A/B, reverse, Bluetooth tune, dual-watch side switch) keeps
   the modem set-up and only calls `t_rx_restart()` (FIFO and flags start
   clean on the new frequency); it does not tear down or re-arm the modem.
   FM broadcast stops the listener (no background listener in FM mode), and a
   DCS receive code stops it on the next main-loop pass, as before. The saved
   `0x2B` register was removed from `t_regs`: the modem never writes it (only
   the removed transmit path did), and restoring it would put back a stale
   audio word after a tune to a tone, code, AM or Sound change. The tools
   that take the radio chip (Spectrum, Range scan, Counter, Pager) stop the
   listener before they set the chip up; other tools and screens let the main
   loop stop it on that same pass.
   `t_modem_poll()` checks `scan()` and returns early while a key is down
   (each 2 ms wait step, and every 16th active loop pass), so a key is not
   held back. A key on the home screen during dual watch's other-side look
   first brings the chip back to this side (frequency, squelch and modem
   FIFO restart). The wait count is kept in `t_wait`, so the packet poll
   resumes on a later pass when the key is released. A key that changes
   frequency drops a packet in flight (the modem FIFO restarts on the new
   frequency).
10. **Scan delay, resume modes and temporary lockout.** Settings > Delay sets
    the hold after a signal drops: Off, 1, 2, 3, 4 or 5 s (default 3 s, the
    old fixed 375-look hold at 8 ms a look). Settings > Resume sets how a scan
    holds: **Normal** (squelch open on its own terms; tone/code channels only
    on a match), **Carrier** (any carrier, tone/code or not; audio still
    follows the squelch), or **Time** (stay for the Delay, then move on even
    if the signal goes on; with Delay Off it never holds). Delay 0 in Normal
    or Carrier holds while the signal is there and moves on at once when it
    drops. P1 during a channel scan locks out the channel it is on (or holding)
    until power off: a RAM bitmask of 125 bytes covers all 1000 channels; the
    lockout is kept across scan stop/start and cleared by power off or by
    Settings > Skips OK (which also clears the permanent skip marks). Back
    still marks a channel permanently. Settings > Skips counts both kinds; the
    info line shows `skip` or `lock`. The priority channel is sampled only if
    it is in the scan list (not skipped, locked out, outside the group or
    outside the selected scan banks).
    Old save records load with Delay 3 s and Resume Normal.
11. **Close Call app (CLOSE).** New grid app that reuses the COUNTER code and
    the chip's own frequency scan (`0x32` on/off, `0x0D`/`0x0E` in 10 Hz steps,
    the same `fc_last`/`fc_same` steady test and RX_A/RX_B input switch). A
    reading from 18 to 600 MHz that stays within 3 kHz for three counts (short
    dwell, about 0.75 s) stops the search, shows the frequency in green and
    saves it at the nearest 1.25 kHz. The hits list holds 8 frequencies, newest
    first, in free words 242-258 of the offsets flash page; new slots and the
    header are written in one page update per hit (`of_write`), and the list
    survives power off. A repeat of a saved hit stops and highlights that row
    instead of adding a second copy. Up/Down picks a row from the 8-row list
    and the big readout follows the selected hit; OK tunes the VFO to that hit
    (the COUNTER copy action: stop the counter, restore the receive path, tune
    VFO), and keys 1-8 tune directly to their row. P1 searches again, # clears
    the list and Back exits.
    Opening CLOSE stops a running channel scan, the background modem listener
    and any open squelch; the chip counter owns the radio chip, and the normal
    `listen()` pass and chip check are skipped while CLOSE or COUNTER is open.
    COUNTER also gets the same scan/FM cleanup on open.
12. **Faster scan hops without a shorter signal window (10.4scan).** In
    Normal (still the default), the 8 ms look (4 main-loop passes), the
    `scan_wait` settle counts (3 looks with Factory squelch, 1 with Classic)
    and the tone/code waits are unchanged, so the time a channel is given to
    show a signal is the same. (Settings > Speed Fast is a separate option,
    item 14.) Work per hop is lower:
    - While hopping, the S meter repaints every 8th look (64 ms), not every
      hop; a held signal and its delay keep it live.
    - `sq_set` remembers the last `0x78` / `0x4F` squelch words and writes
      them only when they change: Classic writes them once per set-up,
      Factory skips hops within the same squelch band. This uses the same
      register retention that `rf_hop` already relies on across retunes;
      `rf_start` clears the remembered pair after a chip start.
    - Classic squelch on a plain channel no longer reads register `0x0C`; it
      is read only for tone/code channels and Factory squelch.
    - The plain-channel fast tune now covers VFO scanning as well as channel
      scanning.
    - `rf_freq` skips the software divide when the crystal trim is neutral.
    - `scan_list_build` keeps the memory chip awake for the whole list build
      (one wake and power-down, not one for every 16 channels); `scan_pass`
      returns early for the All group.
    These are code-path reductions, not a measured radio speed figure; item
    13 adds the radio readout for measuring them.
13. **Scan diagnostic (10.4scan).** TOOLS > Diagnostics has a new bottom
    line: `HOP  62.4/s PASS  2.08ms`. `HOP` is the number of scan tune hops a
    second (`scan_tune()` calls, including the priority-channel look and its
    return). `PASS` is the average main-loop pass time, from one pass start
    to the next, in milliseconds: the `delay_ms(2)` wait plus the work in
    that pass. Both are measured over about one second by the half-ms clock
    timer (`ck_t`), so `HOP` shows tenths of a hop a second and `PASS` shows
    hundredths of a millisecond. The counters always run (one add for a hop,
    one add for a pass) and the calculation runs once a second; the line
    refreshes with the rest of the page, about four times a second. It is
    green while a scan runs and the normal text colour otherwise. If no
    clock timer was found at start-up, it shows `HOP  --.-/s PASS --.--ms`.
    After a gap in the pass samples (the Pager app, where the clock is not
    polled), the window starts again before a new value is shown.
    A running scan is not stopped by opening TOOLS or Diagnostics, so start
    a scan, open TOOLS > Diagnostics, and compare runs with the same scan
    settings. The page itself reads 12 chip registers and redraws about four
    times a second; that small work is in the reading, so compare readings
    taken the same way. With Settings > Speed Fast, `HOP` is higher (about
    1/7 with Factory squelch, 1/3 with Classic) and `PASS` stays near the
    same.
14. **Fast/Normal scan speed (10.4scan).** Settings > Speed switches between
    Normal (default; old records load as Normal) and Fast. The choice is
    saved in `w[3]` bit 11, which old records left 0. **Normal is unchanged:**
    8 ms look (4 main-loop passes), 4 looks per empty Factory channel (about
    32 ms) and 2 per empty Classic channel (about 16 ms), with the same
    `scan_wait`, hang, tone/code and Delay timing. **Fast** looks every 2
    passes (about 4 ms) and keeps every wait in real time: the post-hop
    settle is 6 looks with Factory squelch and 2 with Classic (3 and 1 in
    Normal), the tone/code carrier wait is 120 looks and a plain carrier 6
    looks (60 and 3 in Normal), Delay counts at 250 looks a second (125 in
    Normal), and the hang, tone-lost, S meter and auto-tone counts are
    doubled (about 64 ms between samples). Empty Factory channels therefore
    take 7 looks (about 29 ms) and Classic 3 looks (about 12.5 ms): the hop
    rate is a little higher (about 1/7 with Factory squelch, 1/3 with
    Classic; `HOP` in TOOLS > Diagnostics shows it and `PASS` stays near
    2 ms), and the squelch opens sooner once a signal is there. Changing
    Speed while a scan runs rescales the remaining Delay, carrier/tone wait
    and post-hop settle to keep their seconds. **Why the settle changed:**
    the first on-air test (two radios scanning the same list with Factory
    squelch) showed that Fast with the same 3 settle looks at 4 ms (about
    12 ms settle, 16 ms per channel) missed signals on plain channels that
    Normal caught and the stock radio caught: the chip's squelch does not
    settle in time. Fast now gives the chip the same settle time as Normal.
15. **Scan banks replace zones (10.4scan).** Each channel can be in one of 15
    scan banks, kept in the same channel byte as the old zone (offset 26), so
    old zones 1-15 map straight to banks 1-15. Zone names and the zone write
    on the website are removed; the time zone setting (`Settings > Zone`)
    stays. **Settings > Banks** opens a page with the 15 banks: Up/Down picks
    a bank, OK/P1/P2 turns it on or off, `*` types its name, `#` turns all
    off (scan every channel), Back returns to Settings. Each bank has an
    editable name of up to 8 characters (2-9 letters as on a phone keypad,
    0 space, 1 punctuation, `*` switches to digits, `#` deletes, OK saves,
    Back cancels; an empty name clears it). Names are saved in offsets page
    words 260-319 (`BANK_NAME_WORD`, 4 half-words a bank, low byte first,
    zero padded); old saves have no name there (0xFFFF), load safely and
    show `Bank N` in Settings and the bank number on the home badges. The
    15-bit mask (`bank_sel`, 0 = all channels) is saved in offsets page word
    259 (`BANK_WORD`) and read at start-up. `scan_pass` skips channels with
    no bank or outside the selected mask; Up/Down still step through all
    non-empty channels. The home screen shows the selected banks as a top
    strip of larger blue badges (14 px high with rounded corners, rows
    23-36: below the status bar and clock cell, over the blank top rows of
    the main card; the name text starts at row 38 in 2VFO and row 39 in
    1VFO, and the GPS lines stay at the bottom). A named bank's badge shows its name in the 3x5
    mini font at twice size (6x10 pixels a letter); an unnamed bank shows
    its number (10 px wide for one digit, 18 px for two). A badge has 2 px
    at each side of its text and each letter starts 8 px after the one
    before. Long names are cut to fit, down to one letter, while a
    two-digit number keeps both digits. With many selected banks each name
    is cut shorter so all the badges fit the 240 px strip (up to 15
    numbered banks fit). While a channel scan shows the SCANNING word, the
    same badges show again under the word (item 18).
    Pressing scan when no allowed channel is in the
    selected banks shows `No channels to scan` and stays off; otherwise the
    scan starts on a channel inside the selected banks; a Studio bank change
    rebuilds a running scan list and stops a scan with no channels. The channel menu has **Its bank** (None or
    Bank 1-15; P1 previous, P2 next, saved when you leave) in place of Its
    zone and Show zone; a new saved channel starts in the lowest selected
    bank, or None. Settings > Top knob > Channels/Banks steps the knob
    through single banks (All, 1..15; old saved bit loads as Banks); Studio
    action `0x84` selects the next bank. Old save-record zone bits in `w[7]`
    are ignored (and written as 0); Settings > Banks adds one row after Scan
    (`MI_BANKS`, 37 rows total). Website `radio.html` has a Bank column (1-15,
    blank for none), accepts an old `Zone` column in CHIRP CSV, exports `Bank`
    and no longer writes zone names to `ZON_BASE`. The flasher page reads a
    `Bank` or `Zone` column from its CHIRP CSV into the same channel byte.
    The Channels tab on `radio.html` has a **Scan banks** card: 15 tiles with
    an on/off checkbox each (kept in the browser), a bank name field (up to 8
    characters, kept in the browser), **All on** / **All off**, and **Edit**
    for a bank to list its channels with **Remove** and an **Add to bank**
    list (a channel moves from its old bank; each channel is in one bank at a
    time). **Send bank on/off** sends only which banks are on; **Send bank
    names** sends only the names; **Send to radio** sends the channel list,
    bank on/off selection and bank names together; **Read from radio** reads
    all three; **Read bank names** reads only the names; **Radio tools >
    Connect and look** shows the bank on/off selection. Link protocol: `V`
    capability bit 2 marks bank on/off support and bit 3 marks bank names
    support (the scanner build answers caps 31: bits 2, 3 and 4; bit 4 is the FM station list, item 24); `B` takes 2 bytes low first
    (bit 0 = bank 1), sets `bank_sel`, saves `BANK_WORD` and rebuilds or stops
    a running scan with no allowed channels; `R` at `81F606` with count 2
    reads the same word, and word 511 at `81F7FE` must be `OF_MAGIC` (`0x4F46`)
    or the page reads as no banks on. `N` takes 120 bytes: 15 names of 8
    printable characters, zero padded, bank 1 first; the radio trims spaces
    and saves words 260-319 in one page write. `R` at `81F608` with count 120
    bytes (60 half-words) reads the names back when the page magic is present (otherwise the page
    has no names). Older firmware still gets channels but no bank on/off
    selection (no caps bit 2) or names (no caps bit 3); the message says so.
    No radio hardware test yet: check the Banks page, name entry and saved
    names across power off, persisted mask across power off, home badges with
    names and numbers, top-knob cycling, Its bank, scanning with one, several
    and no banks selected, and the website B/N commands and read-back.
16. **Current coordinates on the home screen (10.4scan).** While the GPS runs,
    the bottom of the home screen has two lines: speed, heading and local time
    on the first, and the current latitude and longitude in decimal degrees
    with four places and N/S/E/W on the second (for example
    `40.7128N 74.0060W`, at most 18 characters). The coordinates come from a
    valid GGA fix and stay until the next GGA; speed and heading also need a
    valid RMC sentence. Without a fix, the first line shows `no fix` or `no data` and
    the second line is blank; old coordinates clear when the fix is lost.
    Both lines use the fixed small font (`F_S8`) in Normal and Large text, so
    both fit at the bottom. To make room, the 2VFO other-side card moves up
    and is shorter, and the 1VFO main card is 8 px shorter (the 2VFO main card
    is unchanged). No radio hardware test yet: check the coordinate line with
    a fix, that it follows movement, that it clears without a fix, and both
    2VFO and 1VFO layouts in Normal and Large text.
17. **Red audio bar through the middle of the S-meter (10.4scan).** The
    voice audio bar is now red (`C_RED`) and sits in the middle of the
    S-meter in 2VFO and 1VFO (3 px tall in the 14 px meter, 4 px in the 22 px
    1VFO meter). The signal segments fill the full meter height again, in FM
    broadcast too (item 24 later adds a red audio bar to FM, following the FM
    signal level because that chip has no audio meter; in this item's own
    change FM had no bar). When the signal level changes,
    the bar is painted again over the redrawn segments so it stays unbroken;
    its scale, reading and decay are unchanged. No radio hardware test yet:
    check the bar in 2VFO and 1VFO, that it is red and centred, that it
    stays whole when the signal segments change, and that the FM broadcast
    meter fills its full height.
18. **Bank names under SCANNING (10.4scan).** While a channel scan shows the
    SCANNING word, the selected scan banks show again as a row of badges
    under the word: the same names (or numbers for unnamed banks) and the
    same 14 px blue badges with rounded corners as the top strip. The row
    is centred in the card: 2VFO rows 86-99 (2 blank rows under the word's
    ink and 2 above the tile's end at row 101), 1VFO rows 108-121 (5 blank
    rows under the word's ink; the medium font has blank rows top and
    bottom). Names and badges
    shrink to fit the 228 px card width with the same rule as the 240 px top
    strip; with many long names they cut shorter than at the top. Up to 15
    numbered banks fit.
    The strip is hidden while the scan holds a signal (the channel readout is
    back), in apps and Settings, on a VFO scan, and when no bank is selected
    (the scan then visits all channels). When the scan leaves, the cleared
    tile covers the full card width, so no badge pixels stay on screen.
    Opening Settings with OK keeps a scan running, so Settings > Banks can
    change the banks and the strip shows the new choice on return (the scan
    stops if no allowed channel remains). Studio key 84 stops the scan first;
    the next scan shows the new bank. No radio hardware test yet: check the
    strip in 2VFO and 1VFO with named and unnamed banks, one bank and several
    banks, that it comes and goes with the word, and that it changes after
    Settings > Banks.
19. **Offsets page write fixed (10.4scan).** The multi-word page write
    `of_write()` (added with the Close Call list, item 11) shifted every word
    up by one in its erase-and-rewrite path: it took `buf[j++]` and then
    stored at `pg[j]`. The page magic (`OF_MAGIC`, word 511) landed in word
    512 (the first half-word of the unused waypoint page at `0x0801F800`)
    and word 511 stayed `0xFFFF`, so the offsets page never became valid.
    Typed repeater offsets, skips, key lock, meter offset, brightness,
    position, Close Call hits, the bank mask and bank names therefore did
    not stay; bank names saved on the radio or sent with the `N` command
    never showed, and the badges and Settings showed the bank number or
    `Bank N`. The write loop now reads `buf[j]` and stores at `pg[j]`.
    Checked with a host model of the page write: bank mask first, `N` names,
    radio rename, mask change (full rewrite), name clear and an old garbage
    page all read back with the magic in word 511 and no write failures.
    On the first start after the update, the boot code finds no magic and
    rewrites the offsets page clean with the once-per-radio squelch word
    (`SQT_WORD`), so an old shifted page heals by itself. No radio hardware
    test yet: check that bank names saved in Settings > Banks or sent from
    My Radio show on the badges and stay after power off, and that a typed
    repeater offset, a Back skip, key lock and a Close Call hit stay after
    power off. The full on-radio test checklist is under Known limits.
20. **Larger bank badges (10.4scan).** The badges were too small to read on
    a radio (3x5 letters in 7 px high badges). The same 3x5 mini font is
    now drawn at twice size: each letter is 6x10 pixels in a 14 px high
    blue badge, with 2 px padding top and bottom. Each badge has 4 px
    rounded corners like the CH / VFO pill (the corner pixels are left
    clear, so the wall, card or tile behind shows through); the curves
    stay outside the letters and leave 1 px between the curve and the
    letter pixels. The top strip is rows 23-36 and covers only the blank
    top rows of the main card; the name text starts at row 38 in 2VFO and
    row 39 in 1VFO. Under SCANNING the row is rows 86-99 in 2VFO and
    108-121 in 1VFO. Each letter starts 8 px after the one before; a badge
    has 2 px at each side. One-digit badges
    are 10 px wide and two-digit numbers 18 px wide; long names are cut to
    fit, down to one letter, while two-digit bank numbers keep both digits.
    Up to 15 numbered banks still fit the 228 px card width. No radio
    hardware test yet: check that the badge names are easy to read on the
    radio at home and under SCANNING, in 2VFO and 1VFO, with named and
    unnamed banks, one bank and several banks, with 15 banks selected, and
    that the rounded corners show the background cleanly at the top strip
    (over the wall and the card's top edge) and under SCANNING.
21. **Top badges redraw with the top knob (10.4scan).** Turning the top knob
    with Settings > Top knob = Banks on the home screen now redraws the top
    bank badge strip at once. It puts back the wall and the rounded top rows
    of the main card over rows 23-36 (14 px high), then draws the new badges,
    or leaves the strip empty when the knob moves to All (no bank selected).
    It does not clear or redraw the rest of the screen. No radio hardware
    test yet: check that each knob step changes or clears the top badges at
    once in 2VFO and 1VFO, and that the rest of the screen stays as it was.
22. **SCOPE bars and waterfall on the S-meter scale (10.4scan).** The 9.5
    S-meter calibration made `spec_step()` subtract the meter offset from
    the radio reading, but the bar and waterfall thresholds still came from
    the raw scale. The calibrated noise floor (about S3-S5, reading 62-98)
    sat just above the old thresholds (50 for bars, 60 for the waterfall), so
    it drew only 3-12 px bars of 72 and a waterfall from black to dark blue;
    below those thresholds a bin had no bar and a black waterfall. The bar
    scale now starts at the S1 floor (38) and maps S9 (134) to half height
    and S9+40 (214) to 66 of 72 px; the bars turn red just above S9. The
    waterfall also starts at the S1 floor and spans the blue-to-red range,
    full red at about S9+30. Both use the same corrected reading as the home
    S-meter and the strongest dBm line. No radio hardware test yet: check
    that an empty channel shows a low blue band of bars and waterfall,
    signals rise and turn red near S9, and Settings > S-meter offset changes
    the scope in the same way as the home meter.

23. **Bank numbers in the top band (10.4scan).** The top band behind the bank
    strip is now black (`C_WALL` default 0x0000) instead of dark blue; the same
    colour is behind the app launcher, so that band is black too. The top
    strip no longer shows coloured badges. It now always shows all 15 bank
    numbers as plain text in the same 3x5 mini font at twice size (6x10 px a
    digit, rows 25-34, centred: 9 px at each side, 6 px between numbers).
    These are always the numbers 1-15, also when a bank has a name; a bank
    name shows only under SCANNING. A
    bank on for scan is white (`C_TEXT`); a bank off is dim (`C_DIM`); for
    All channels (mask 0) all 15 numbers are dim. When the top knob steps
    through banks or a bank is changed in Settings > Banks, the top strip
    redraws in place as before. While a channel scan shows the SCANNING
    word, the strip under the word still shows only the banks on for scan,
    with their names (or numbers for unnamed banks) in white text; the blue
    rounded badge behind the text is gone. This replaces the blue badges of
    items 15, 18, 20 and 21; bank names still appear in Settings > Banks and
    the My Radio Scan banks card. No radio hardware test yet: check that the
    top band is black, all 15 numbers show (also when banks have names; names
    show only under SCANNING) and change between dim and white as banks are
    turned on and off (and with the top knob), and that the names under
    SCANNING are white without a badge in 2VFO and 1VFO.
24. **Broadcast FM stations and a fuller FM screen (10.4scan).** The My Radio
    page has a new **FM Radio** tab: add, edit, sort and remove up to 64
    broadcast FM stations (87.5-108.0 MHz in 0.1 MHz steps) with a name up to
    12 characters and "Force mono". The list is saved in the browser and sent
    to the memory chip at `0x1C8000` (head `FMXB`, count, 8 spare; 16-byte
    records: 16-bit frequency in 100 kHz steps, flags bit 0 = mono, 1 spare,
    12-byte name, printable ASCII, zero padded) with the existing link
    `R`/`E`/`W` commands. The `V` reply now has caps bit 4, so caps is 31; the
    page needs that bit to send or read the list. The radio restarts after a
    write and reads the list into RAM at start (64 records = 1024 bytes in
    the variables region; the pager build's spare-memory state is not used;
    loading stops before a record outside 87.5-108.0 MHz).
    On the radio itself, holding the top side key in FM radio (the channel
    menu hold) opens an FM STATION page instead of the channel menu. On an
    unsaved station it shows a name card with the default name dim: the RDS
    station name (trimmed) when it is there, else `FM 92.5`; the name can be
    typed on the keys (2-9 letters, `*` digits/letters, `#` delete, up to 12
    characters; `OK` with an empty card saves the default). `fsv_open()` stops
    an active seek or scan first, so the station tuned then is the one saved
    or removed (the default name is taken before the stop resets RDS). `OK`
    saves the station as the last preset: the record is appended to `fmx[]`,
    the list is written by `fmx_store()` (the new sector is built in the spare
    sector SCR_SEC, JRN_SEC is erased, a `JRNL` note with `FMX_BASE` goes into
    JRN_SEC, then the sector is copied to `0x1C8000` and the journal erased,
    so `chx_init()` finishes an interrupted copy at the next start), and
    `fm_preset` updates at once with "Station saved" in the name line. On a
    saved station the page shows its name and preset number; OK twice removes
    it (the list shifts down and is written the same way; `fm_retune()`
    updates the preset and turns Force mono off without resetting RDS).
    `fmx_store()` reads the head back after the copy; on a failure the RAM
    list is put back and the page says "Save failed: OK to retry" or
    "Remove failed: OK to retry". Back cancels. A full list (64) says
    "Station list full". The `FMXB` format is unchanged, so the My Radio FM
    Radio tab reads and sends the same list and stays in sync. The FM screen now
    shows the saved station's name in the name line, and the pills beside
    FM RADIO show the preset number (`P3`, `P12`; list order) and live stereo
    (`ST`) or `MONO` from FM chip register `0x0A` bit 10. A station marked
    Force mono sets register `0x02` bit 13 (`0x2000`) and shows `MONO`. RDS
    moved below the signal meter: station name (PS) and programme type (PTY,
    block B bits 9:5) on the first line under the meter, radio text below
    that; the name line no longer repeats RDS PS. In FM radio the red audio
    bar is now drawn through the middle of the full-height signal meter too.
    The FM chip has no audio-level register, so this bar follows the FM signal
    level (it is not a sound reading). The FM watch voice bar is unchanged.
    In FM radio the top knob steps through the saved stations in list order
    (`P1` to `P64`), wrapping at the ends; off the list it goes to the nearest
    saved station above or below, and with no saved stations it still steps
    0.1 MHz. A knob click during a seek or scan stops the seek first, and the
    preset pill and station name update at once. Up/Down and digits stay
    0.1 MHz. Old saves and radios with no FMX block load safely (no presets).
    In FM radio the scan bank numbers are hidden: the top strip is blank and
    the main card starts at row 23 (its rounded top is redrawn there), so the
    station name uses the top of the screen. The FM name (saved station name,
    "FM broadcast", the FM watch side or a short message) is drawn at twice
    the small font size (16 x 34 px a letter), up to 12 characters, left at
    x = 16 in rows 26-59 (1VFO: 27-60); longer text ("Type frequency", "No
    station found", "A: " plus a long channel name, "WEATHER ALERT") uses the
    medium font in the same header. The FM frequency stays at row 62 in every
    theme, including AU Light (no theme swap in FM). RDS display: PS and PTY
    use the medium font (PS white, trimmed and left at x = 18; PTY small dim,
    right-aligned to x = 222 / 228, with fuller names: EDUCATION, LIGHT
    CLASSIC, SERIOUS, OTHER MUSIC, DOCUMENTARY, ALARM TEST); radio text uses
    the medium font, white, 18 characters at a time, shifting one character
    every 250 rds_step calls (about 0.5 s). In 2VFO the FM signal meter moves
    to row 140 (no "FM SIGNAL" label; scale ticks are still drawn), PS sits at
    row 159 and radio text at row 185 (23 px rows); 1VFO keeps the meter at
    row 209 and the label, with PS at row 236 and radio text at row 260.
    Through FM watch the RDS lines stay on screen, dimmed (PS and radio text in
    C_DIM, PTY already C_DIM), and the RDS data is not reset when the music
    returns (fm_retune() retunes the chip without rds_reset()); the voice meter
    keeps those slots free: in 2VFO the compact meter at row 140 with ticks
    only, in 1VFO S labels at row 186 and meter at row 209 with no dBm labels.
    draw_meter_scale's force clear now covers the whole scale, meter and RDS
    block (2VFO x 16-223, rows 134-211; 1VFO x 6-233, rows 178-273 plus
    x 16-223, rows 274-283; clear of the card's rounded corners) so FM watch
    and mode changes leave no old pixels. Leaving FM clears the larger FM
    header and its higher dot, but only on the home screen (not over Settings
    or an app); fm_draw_name() returns in menus too, so FM watch changes do not
    paint over Settings or apps; draw_freq_au no longer has the unreachable FM
    branches. RDS decoding (10.4scan
    fix): `rds_poll()` runs every 8th `rds_step()` (about 15 ms) and reads
    the status register 0x0B before and after the four blocks; it reads the
    blocks twice and uses a group only when the status matches and both reads
    agree. The chip can change the blocks during a read, which mixed the
    station name with the song title. The programme identifier (block A)
    locks the text to one station: 3 equal ones after a tune, and a different
    one must come 12 times in a row (about 1 s) before the station changes and
    the text clears. Groups with `ABCD_E`, `BLERA` 3 or any `BLERB` error are
    dropped (the chip reports BLERA/BLERB for blocks A and B only, and the
    datasheet lists them as available in RDS verbose mode, for which it
    documents no bit; blocks C and D have no error flag); version B groups
    must repeat the PI in block C. `fm_tune()` switches RDS_EN off and on to
    clear a stale group or bad lock. PS is built in `rds_ps_a` and replaces
    `rds_ps` only after two complete matching passes of all four pairs; a
    changed pair during the second pass restarts the check, so a transient
    mixed name (old and new pairs) is not shown. Radio text is built in
    `rds_rt_n[64]` (bit 7 = received, 0 = CR) and replaces `rds_rt` only
    after two complete matching passes: every place up to the CR, or 32
    places for a 2B text (64 for 2A) when there is no CR; a changed character
    during the second pass restarts the check. An A/B change clears the next
    text only, so the last complete text stays until the next one is
    confirmed. `rds_char()` follows the RDS basic set G0 (IEC 62106-4:2018
    Table 4): accented and special Latin letters fold to their base ASCII
    letter (e.g. 0x82 `é` -> e, 0x9F `ĳ` -> i, 0xE8 `Þ` -> T), 0x5E and 0x7E
    -> '-', 0x24 and symbols without an ASCII form -> space; superscript 1-3,
    `±` -> '+', `µ` -> u, `¿` -> '?', `÷` -> '/', `°` -> o and `ª`/`º` -> a/o
    use their ASCII form; 0x7F and 0xFF are spaces. Radio text ends at 0x0D
    (carriage return), and 0x0A (line feed) shows as a space. PS display
    trims leading and trailing spaces, and PTY is always small and dim at the
    right (it never takes the station-name place). Text clears after about
    10 s without a valid group. Flash: see headroom below. Not yet checked on a radio: check the My Radio FM Radio
    tab (add/edit/sort/clear, range and duplicate errors, send, read, remove),
    that the list stays after power off, that a saved station shows its name,
    preset number and ST/MONO pill when tuned, that Force mono takes effect,
    that the FM screen has no bank numbers and the card starts at row 23, that
    the station name is larger (up to 12 characters; longer messages use the
    medium font), that RDS PS/PTY and radio text use the medium font and fit
    below the meter in 2VFO (meter at row 140, no "FM SIGNAL" label) and in
    1VFO, that long radio text scrolls 18 characters at a time and accented
    letters show without accents, that the red audio bar moves with the FM
    signal in 2VFO and 1VFO, that the RDS station name, programme type and
    radio text stay dimmed through FM watch and come back in full brightness
    with the music without a reset, that the voice meter keeps the RDS rows
    free (2VFO ticks only at row 140, 1VFO S numbers and no dBm labels), that
    switching to FM watch and back repaints the meter cleanly, and that the
    top knob steps through the saved stations (wraps at the ends, nearest
    station off the list, 0.1 MHz with no list) and updates the name,
    frequency and preset pill at once.
25. **Power saving (10.4scan).** Settings > Saver has four levels: Off,
    Light, Normal and Deep (a fresh radio defaults to Normal; old Off/On
    records map to Off/Normal). The level is stored in `w[10]` bit 8
    (high bit) and bit 15 (low bit). After ten quiet seconds (500 looks)
    on the home screen the radio chip sleeps with the factory sleep words
    (`0x30=0`, `0x37=0x1D00`) and wakes with `0x37 = cp4819 ? 0x1D0F :
    0x9D1F`, an 8 ms delay and `rf_tune()` for a wake window of one
    skipped settling look plus five listens (about 100 ms of listening;
    about 120 ms awake plus the 8 ms wake delay). Sleep times:
    Light 200 ms; Normal 300 ms, then 600 ms after two quiet minutes;
    Deep 600 ms, then 1000 ms after two quiet minutes. A key, the knob,
    the computer or an open squelch ends a nap and restarts the quiet
    time; scanning, Pager, monitor, squelch 0, an open squelch, a
    Bluetooth link, the VOR band, a weather alarm, menus and frequency
    entry stay awake. Dual watch alternates the two sides on successive
    windows; its normal 300 ms other-side trigger pauses while the saver
    naps, and Factory squelch gets six looks (120 ms) for its decision. 4VFO
    watch alternates the active slot and the next watched slot in turn on
    successive windows (round-robin, skipping the active, empty and
    duplicate-frequency slots; all valid watched slots including a single
    remaining one are visited); its normal look trigger also pauses while the
    saver naps, Factory gets six looks, and a watched slot with two looks in
    a window becomes active and ends the nap. Saver watch windows do not
    repaint the 4VFO LOOK tile or bar; a promotion repaints the tiles when
    the light is on. Weather
    alert looks advance in the wake windows, with `wx_restore()` putting
    the channel and tone words back after each wake. CPU sleep uses WFI
    in `ps_doze()` for every 2 ms main-loop pass; SysTick only wakes it
    (jump-table handler `idle_isr`), while the cable, GPS and Bluetooth
    interrupts run at once. USART1 cable bytes go through `u1_cable_isr()`
    into a 64-byte ring (`poll()` / `ser_get()` take them; a full ring drops
    new bytes). `poll()` stops at 24 FF bytes so link bytes behind a website
    knock stay in the ring; `lk_run()` keeps that ring for a website knock,
    sets `lk_cable` before `ps_kick()` so the wake delay cannot eat it, and
    wakes the light for the link screen. `gps_start()`, `gps_stop()`,
    `bt_route()` and the BT check keep the cable interrupt live, and masked
    sections save and restore PRIMASK. `ps_kick()` wakes a sleeping chip
    before `wx_end()` and the Bluetooth pair path ends a nap. Every key or
    knob wakes the light for the full timer: Settings > Light offers 5, 10,
    15, 30, 60 s or Always (3 bits in `w[12]` bits 9-11, old values load as
    before), dimming to 10 % for the last five seconds (half the time for
    5 s) before `bl_off()`. While `bl_dark`, periodic redraws are skipped
    (meter, cached S-meter text, RDS, clock, battery icon and percentage, home GPS, counter, FM
    seek/scan, diagnostics, S-meter page), hidden notes are skipped, and the
    home screen, clock or Pager is painted once on wake; a link screen wakes
    the light; the first key in the dark only lights the screen. A Close Call hit wakes the
    light from dim or dark and restarts the timer. FM broadcast with FM watch
    Off puts the radio chip into the same factory sleep in `fm_on()`;
    `fm_sleep` tracks the radio chip state. Turning FM watch On, leaving FM,
    changing Chip or a saver/weather wake uses the wake word (`0x37 = cp4819
    ? 0x1D0F : 0x9D1F`), an 8 ms delay and `rf_tune()`. `fm_watch_arm()`
    keeps the chip asleep while FM watch is Off and re-arms the other-side
    listen when On; Sound settings in FM watch On rearm through it instead
    of a bare `rf_tune()`. Chimes, clock/weather alarms and Morse practice
    wake a sleeping radio chip with the wake word and `rf_tune()` for the
    speaker path; `spk_end()` returns FM to sleep (or re-arms FM watch On),
    restores FM music and the speaker amp with `fm_retune()`, and returns a
    non-FM saver nap to sleep; ending a voice this way repaints the home
    screen. The light timer also runs in Pager (`bl_time_tick()` in
    `pager_poll()`; a new page wakes the screen, a knob turn wakes it and is
    discarded, the first key in the dark only lights it). The
    LCD controller's own 0x28/0x29 display-off is not used. Not tested on hardware: wake timing,
    reception in the windows, dual watch and weather through naps, cable
    frames during CPU sleep, LCD dim/dark behavior and measured current
    savings all need an on-radio check. Flash: see headroom below.

26. **4VFO (first version, `wavex_scanner`).** Settings > Display now cycles
    2VFO, 1VFO and 4VFO; `vfo1` mirrors only the 1VFO display. 4VFO works in
    both Channels and VFO modes: selecting it in Channels keeps Channels mode
    selected and shows the grid, and selecting it in VFO keeps VFO; the Mode
    row is not changed. Selecting it in FM leaves FM for VFO so the grid shows.
    A running scan stops so the grid shows at once. Version 3 records store
    the display; versions 1 (10.4scan4) and 2 (10.4scan5) are accepted, so an
    old record saved with 4VFO on Channels now boots to the Channels grid.
    The home screen in 4VFO mode is a 2 x 2 grid of tiles A-D at x = 6 / 122 and
    y = 40 / 164 (112 x 118 each), with the top bar, an empty bank strip and
    the GPS rows kept at the bottom. The active tile has a blue border and
    shows RX when open; a watched tile shows LOOK in orange while sampled and
    has its own bar. Frequencies normally show the medium 8-character field
    and a small fifth decimal; 1000 MHz and above show four MHz digits and
    three decimals. An empty slot shows `---.---` and EMPTY (VFO or a saved
    channel name otherwise), with SQ/MON and the receive mode on each tile.
    Shared VFO settings apply to all slots. <kbd>*</kbd> cycles the active slot
    A-D (also from FM with 4VFO display, back to the previous non-FM mode's
    grid); Up/Down, the knob and digit entry tune the active slot and commit a
    valid frequency to it. An
    empty active slot tunes a 146.520 MHz placeholder without writing the
    slot; the first knob step seeds it at 146.520 and steps. <kbd>#</kbd> in
    Channels scans channels in the normal layout and stop restores the grid
    and active slot; in VFO it starts a VFO scan and stop restores the grid,
    committing the stopped frequency. The upper side key/CH switches Channels
    and VFO and the grid stays in both. The lower side key/FM hides the grid;
    returning to Channels or VFO restores it. Hold <kbd>P1</kbd> or the DUAL
    app toggles the 4VFO watch (the 2VFO/1VFO dual watch is unchanged).
    Watch samples the other slots round-robin, skipping the active slot, empty
    slots and slots on the active frequency. It reuses the DUAL thresholds
    (15 quiet looks, 50 with a carrier tone; 2 hits to promote; 4 looks with
    Classic, 6 with Factory; 150-look hold after a signal); two hits promote
    the sampled slot to active. Any key cancels a look back to the active
    slot before its normal action. Watch pauses for scan, menus, monitor,
    squelch 0, entry, FM and weather alert. With the battery saver on, after
    ten quiet seconds the radio chip naps between wake windows; windows
    alternate the active slot and the next watched slot in turn (round-robin,
    skipping the active, empty and duplicate-frequency slots, including when
    only one watched slot remains). A watched slot with a signal for two looks
    in a window becomes active, ends the nap and restarts the quiet time; a
    key or knob ends the nap and returns to the active slot. Saver watch
    windows do not repaint the LOOK tile or bar; a promotion repaints the
    tiles when the light is on. Weather looks skip an active 4VFO watch.
    State is saved on its own flash page `0x0801F800`, using the same shared
    16-half-word record scan, validation, page erase and programming helpers as
    the settings page: 32 append-only records; `w[0]` magic `0x3456`; `w[1]` active slot (bits 0-1),
    watch (bit 2), display (bits 3-4), version (bits 5-7 = 3; versions 1 and 2
    are accepted from 10.4scan4 and 10.4scan5); `w[2..9]` four
    28-bit frequencies in 10 Hz units (0 = empty); `w[10..14]` zero;
    `w[15] = (sum w[0..14]) ^ 0xA5A5`. Records are validated (magic, version,
    display and checksum), invalid frequencies load as empty, and the newest
    valid record wins; the settings Back key flushes changes and the page is
    erased when all 32 records are used. The Display choice is also saved as
    display + 1 in offsets page word 237 (checked against the offsets magic on
    load); it is used when the 4VFO page has no valid record (missing, erased
    or unwritten), so 4VFO stays selected. The Link updater accepts the
    scanner `index.html` as well as `.bin` files. With no 4VFO record, first-run
    migration takes the display from the old 1VFO flag, slot A from the active
    VFO (else 146.520), slot B from the other VFO side when it is a VFO (else
    446.000; a fresh radio's default other side is VFO 146.520, so A and B
    both start at 146.520), leaves C/D empty, starts on A and turns watch on.
    Not in this first version: per-slot tones/settings, channels or FM in slots,
    equal-time scan, and link/CPS commands. Checked in the JavaScript emulator: first-run load and
    migration, Display menu cycling, slot cycling, empty-slot seed, digit
    entry, Channels grid tuning and slot cycling, channel scan stop returning
    to the active slot, leaving 4VFO restoring the selected channel, FM
    hide/return, watch
    promotion/hold/round-robin/cancel/toggle, 4VFO saver naps (active/watched
    window alternation, round-robin, single watched slot, watched-slot
    promotion, key/hold wake, watch-off active-only saver), dual watch saver
    regression, 2VFO DUAL and
    <kbd>*</kbd> side swap, wide-band formatting, corrupt/invalid records,
    append at slot 31 and page erase, and the 2VFO/1VFO/4VFO screenshots.

### Known limits and remaining findings (not changed)

- **Listener only runs on the home screen** while not scanning, not in dual
  watch's other-side phase, and not beside a DCS receive code. It stays
  armed across non-tuning home keys; tuning restarts its FIFO (a packet in
  flight is dropped), and a key held down pauses modem packet polling until
  it is released.
- **Squelch/code search interaction:** `t_modem_poll()` closes the squelch on
  a data start (`squelch(0)`) to keep the modem warble out of the speaker.
  When scanning with Caller ID on, the listener is stopped, so no warble
  mute is applied during a scan.
- **Scan settle wait:** with Resume Normal or Time, a channel that is not
  held waits `scan_wait` (3 loops with factory squelch, 1 with classic;
  6 and 2 in Fast) before moving on, and a carrier alone does not lock the
  scan. Resume Carrier lifts the tone/code condition, and Resume Time can move
  on after the Delay while a
  signal is still there; short transmissions can still be missed.
- **Fast scan tradeoff:** Fast looks every 4 ms and keeps every wait in real
  time (post-hop settle, carrier/tone wait, hang, Delay), so the chip gets
  the same settle time as in Normal. The move-on look comes one look
  earlier: an empty Factory channel takes 7 looks (about 29 ms) instead of
  4 looks of 8 ms (about 32 ms, 1/7 fewer hops a second); Classic takes 3
  looks (about 12.5 ms) instead of 2 (about 16 ms, 1/3 fewer).
- **Close Call limits:** the chip's frequency scan owns the radio chip, so
  Close Call cannot run at the same time as a channel scan (open the CLOSE app;
  a running scan stops). It has no user threshold: the chip decides what is
  strong enough, and three steady readings take about 0.75 s, so weak or very
  short transmissions can be missed. Only 8 hits are kept; a ninth replaces
  the oldest. The hits list uses the offsets page's free words; if that page
  is erased, the list is lost with it.
- **Hardware test (first, 10.4scan).** The scanner image has been run on a
  radio with two radios on the same channel list (banks on, Factory
  squelch): Normal caught the signals; Fast with the old half-time settle
  missed them. Changed in item 14; needs a retest on the radio. The receive
  path is inherited from the main firmware.
- **On-radio test checklist (latest 10.4scan6 build, in this order).**
    1. Top bank strip (home, 2VFO and 1VFO): the top band is black; all 15
       bank numbers show (also for named banks; names show only under
       SCANNING), white when on for scan and dim when off (all dim for All
       channels); top knob cycling redraws the strip at once without
       a full screen refresh; the bank names under SCANNING are white with
       no badge (named and unnamed banks, one bank and several banks); and
       names and chosen banks stay after power off: type names in Settings >
       Banks; send and read names from My Radio.
    2. A typed repeater offset, a Back skip, key lock (hold `*`) and Close
       Call hits staying after power off.
    3. The other unchecked 10.4scan items: bank on/off, names and channels
       sent and read from My Radio; Settings > Banks (OK/P1/P2 on/off, `*`
       name entry, # all off); the SCANNING word (steady, hidden in apps and
       Settings) and the bank names under it; channel menu > Its bank; Top
       knob > Banks; scanning with one, several and no banks selected;
       Settings > Delay, Resume and Speed; Fast scan catching signals like
       Normal in the two-radio test; P1 lockout during a scan; Settings >
       Skips OK; the CLOSE hit screen and hits list; the HOP/PASS line in
       TOOLS > Diagnostics during a scan at Normal and Fast; the SCOPE bars
       and waterfall on the calibrated scale (noise floor visible, red near
       S9); home GPS coordinates with a fix and without one; the red voice
       audio bar in the middle of the S-meter (2VFO and 1VFO, whole when the
       signal bars move); FM broadcast signal meter filling its full height.
    4. Broadcast FM (item 24): My Radio FM Radio tab (add, edit, sort, clear,
       range and duplicate errors, send, read, remove); the list stays after
       power off; a saved station shows its name in larger text at the top,
       preset number (P3/P12) and ST or MONO pill when tuned; Force mono takes
       effect; no bank numbers in FM (card starts at row 23; check 2VFO, 1VFO
       and AU Light); the frequency stays below the name in every theme; RDS
       PS (white, medium) and PTY (dim, right) show below the meter and radio
       text (medium, white, 18 characters, scrolling when longer) below that,
       with no overlap: in 2VFO the meter is at row 140 with no "FM SIGNAL"
       label, in 1VFO below the label; accented RDS letters and symbols show
       in plain ASCII (é -> e, ĳ -> i, ¹ -> 1, α -> a, symbols without an
       ASCII form as spaces); the station name and radio text do not mix (no
       song title in the station-name line, no garbled or backwards text, also
       on weak stations and just after tuning); the station name shows only
       after two complete matching passes; the last radio text stays until
       the next full text has passed twice (a 2B 32-character text with no CR
       shows too); RDS station name, programme type and radio text stay dimmed
       through FM watch and return with the music without a reset; the voice
       meter keeps the RDS rows free (2VFO ticks only at row 140, 1VFO S
       numbers and no dBm labels); switching to FM watch and back redraws the
       meter with no leftovers; the red audio bar moves with the FM signal in
       2VFO and 1VFO; hold the top side key in FM radio saves an unsaved
       station (the default name is the RDS PS, else FM 92.5; type a custom
       name too), the saved name and preset pill appear at once, the list
       stays after power off, OK twice removes a saved station, and Read on
       My Radio shows the same list and Send still works; the top knob steps
       through the saved stations (wraps, nearest station off the list, 0.1
       MHz with no list).
    5. Power saving (item 25): Settings > Saver cycles Off/Light/Normal/Deep
       and survives power off; old records load as Off/Normal; fresh radio
       starts on Normal; after ten quiet seconds on home the radio sleeps
       between 100 ms listen windows at each level's timing (including the
       deeper stage after two quiet minutes); keys, knob, computer and a
       signal wake it and restart the quiet time; scanning, Pager, monitor,
       squelch 0, open squelch, Bluetooth link, VOR band, weather alarm,
       menus and frequency entry stay awake; dual watch alternates sides on
       successive windows (both squelch types); 4VFO watch alternates the
       active slot and next watched slot on successive windows (round-robin,
       including a single remaining watched slot), promotes a watched signal
       during a window and ends the nap, and a key or hold P1 wakes the nap
       back to the active slot; weather alert looks run in
       windows and survive naps; the cable update frame, Tools and website
       link still work while the CPU sleeps (64-byte ring; `lk_run()` keeps
       bytes behind a website knock; GPS/BT switching, BT check); Settings >
       Light cycles 5/10/15/30/60 s and Always, dims to 10 % before dark and
       restores full brightness on a key or signal; the first key in the
       dark only lights the screen; periodic redraws and hidden notes stop
       while dark and home/clock/Pager redraw on wake; a link screen wakes
       the light; Pager follows the light timer and a new page or knob turn
       wakes it (the turn is discarded); a computer link, website knock or
       Bluetooth link ends a nap; turning the
       knob in the dark ends a nap; Close Call keeps capturing while dark and
       wakes on a hit from dim or dark; FM broadcast with FM watch Off sleeps
       the radio chip (music, RDS, seek/scan; Sound settings stay asleep; Chip
       changes reinitialise then sleep; timer/weather chime and Morse briefly
       wake with the wake word and sleep again; leaving FM or turning FM
       watch On wakes it); FM watch On re-arms after sound and uses the wake
       word after a Chip change; FM music and the speaker amp return after
       every sound. Current use not measured.
    6. 4VFO (item 26) on the updated `10.4scan6` build: Settings > Display
       cycles 2VFO, 1VFO and 4VFO. In Channels mode, selecting 4VFO keeps the
       Mode row on Channels, shows the 2 x 2 grid at once and after power off,
       and `*`, Up/Down, the knob, digit entry, watch and `#` scan/stop all
       work (the scan runs in the channel layout and returns to the active
       slot). In VFO mode the grid works as before; selecting 4VFO in FM
       leaves FM for VFO. Leaving 4VFO for 2VFO/1VFO in Channels returns to
       the selected channel and its tuning. A radio carrying 10.4scan4/scan5
       Channels + 4VFO state boots to the Channels grid; a missing or erased
       4VFO page still keeps the Display choice; the boot screen, Settings
       footer, Diagnostics and Bluetooth/UV-32 Link show `10.4scan6`.
- **Flash headroom:** see the build output (fits the 120 KB limit; pager
  variant also fits).

### Efficiency notes for a scanner

- Scan hop timing: Normal (default) looks every ~8 ms while scanning; Fast
  (Settings > Speed) looks every 2 passes (~4 ms) and scales every wait,
  the post-hop settle included, to keep its real time (item 14). The screen word is steady while hopping, the
  S meter repaints every 8th look in Normal (16th in Fast, about 64 ms), and
  the hop pass skips unchanged squelch writes and the unused `0x0C` read on
  Classic plain channels. In Normal, the look interval and settle waits are
  unchanged so detection is not weakened. Remaining per-hop costs are
  the chip reads (`0x0C` / `0x67`), the `rf_hop` register writes plus
  `sq_set` when it changes, and the memory-chip block read every 16
  channels on a long list. `rf_chk` runs about twice a second and is cheap.
  For a radio timing measurement, open TOOLS > Diagnostics during a scan:
  `HOP` is the scan hop rate and `PASS` is the average main-loop pass time
  (item 13). The counters cost one add each; the once-a-second calculation
  and the page's own 12 register reads are small but are part of the reading.
- The background modem listener costs 9 register reads to arm and 9 writes
  to disarm. Non-tuning home keys add no listener overhead. Tuning does not
  tear it down or re-arm it: it only rewrites the modem FIFO set-up
  (`t_rx_restart()`, four writes). The listener is torn down once when
  leaving home, starting a scan, switching to FM broadcast or tuning to a
  DCS receive code.
- `dtmf_got()` and `mdc_take()` only run on events, so they are cheap at idle.
- Settings load/save is word-based and compatible; `vrx` (VFO receive code)
  rides in the old spare bits and old TX codes in the low byte of word 12
  are ignored safely. Scan delay uses `w[2]` bits 2-3 and `w[12]` bit 15
  (code 0 in old records means the 3 s default); scan resume uses `w[2]`
  bits 6-7 (0 Normal). Scan speed uses `w[3]` bit 11 (0 Normal, 1 Fast; old
  records leave it 0 and load as Normal). Old records leave those bits 0 and
  load as 3 s Normal and Normal speed.

## 4. Scanner feature brainstorm (Uniden / Whistler / GRE style)

| Feature | What it is | Fit on the UV-32 |
|---|---|---|
| **Close Call / RF capture** | Stop on any strong nearby signal and show or save it. | **Added (10.4scan):** CLOSE app reuses the COUNTER frequency scan and steady test (three counts within 3 kHz, 18-600 MHz, about 0.75 s dwell) to stop on a hit, show it and save it at the nearest 1.25 kHz in an 8-hit persistent list (offsets page words 242-258, one page write a hit). Up/Down selects a hit (big readout follows), OK or 1-8 listens in VFO, P1 searches again, # clears. No user threshold; runs instead of a channel scan. |
| **Service search** | Scan preset bands (Public Safety, Air, Marine, Railroad, GMRS/FRS, Ham, Weather) with the right step and mode. | Good: a table of band ranges + modes + steps; reuse the existing scan engine and screen. Air needs 8.33 kHz and 25 kHz steps. |
| **Custom search ranges** | Program lower/upper frequency, step and mode, then search. | Good: store 5–10 ranges in the settings/flash area; RANGE app already screens a band. |
| **Band scope** | Small spectrum display around the current frequency with a marker; tap to tune. | Partial: SCOPE exists as a sweeping bar/waterfall. Add a zoomed band-scope view (span ±25/±50/±100 kHz) and tune-to-marker. |
| **Priority scan / priority watch** | Sample a priority channel while scanning or listening. | Good: dual watch and a `prio` setting already exist. While scanning, insert the priority channel every N steps; optionally use the second side as a priority receiver. |
| **Scan delay / resume modes** | Wait 2 s after a signal drops; resume on carrier, tone or search. | **Added (10.4scan):** Settings > Delay (Off, 1-5 s; default 3 s) and Settings > Resume (Normal, Carrier, Time). Small code, uses existing squelch/tone checks. |
| **Temporary lockout** | Skip a channel during this scan session only; it returns on power cycle. | **Added (10.4scan):** P1 during a channel scan locks the channel out until power off (RAM bitmask, all 1000 channels in 125 bytes); Settings > Skips counts and clears lockouts with the permanent skips. Back stays permanent. |
| **Scan lists / banks** | Select named lists or banks (e.g. Bank 1..10) to scan instead of one category. | **Added (10.4scan):** scan banks replace zones. Each channel has one of 15 banks; Settings > Banks names each bank (up to 8 characters, offsets words 260-319) and turns banks on/off (persisted 15-bit mask in offsets word 259, 0 = all channels), the scan visits only selected banks, the black home top band always shows the 15 bank numbers (white for banks on, dim for off), the selected banks' names (or numbers when unnamed) show in white under the SCANNING word with no badge, Top knob > Banks cycles single banks, and the website editor/flasher use a Bank column. `radio.html` also has a Scan banks card to turn banks on/off, edit their channels, and send or read the bank selection over the link (`B` command). Old zones map to banks 1-15; zone names are removed; old saves with no bank names load safely. |
| **Per-channel delay / beep alert** | Channel alert beep and flash when a channel opens. | Good: 1 flag bit + a short beep (`beep_m`) and screen flash. Useful for priority/emergency channels. |
| **Alert / tone-out** | Detect two-tone, DTMF or long tones (fire/EMS paging) and alarm. | Partial: DTMF decoding exists (Caller ID mode off). Add a simple DTMF sequence match for one stored alert code; two-tone detection needs timer/ADC work on the audio path. |
| **CTCSS/DCS code search** | Show the tone or code found on a signal; store it to the channel. | Mostly there: auto tone / auto DCS readout and the COUNTER app copy a tone. Add "store tone/code into this channel" and a persistent search mode while scanning. |
| **Data skip** | Ignore channels with digital/data noise while scanning. | Good: use the modem/DTMF detect or a short noise-burst check before locking; one rule in the scan settle logic. |
| **Birdie / intermod skip** | Skip known internally generated birdie frequencies. | Good: a small table of known birdies for this radio, or mark them as skip in the default list. |
| **Hit log / discovery** | Log every new frequency with time, RSSI and tone; review later on the radio or website. | Mostly there: Heard log stores hits in the memory chip. Extend it with RSSI, CTCSS/DCS and a website download over Bluetooth. |
| **Signal strength / peak hold** | Peak-hold S-meter and RSSI history on the scope. | Good: RSSI is read every pass; keep a peak value and decay. |
| **Alpha tags** | Longer channel names shown while scanning. | Partial: channels carry 8-character names; the info/Bluetooth name can be longer. A wider tag in the home layout is a UI change. |
| **Scan speed / turbo search** | Skip empty channels faster, adjustable scan rate. | **Added (10.4scan):** hop work is lower (meter throttled while hopping, unchanged squelch words skipped, Classic plain channels skip the `0x0C` read, VFO fast tune, shorter long-list build). Settings > Speed selects Normal (unchanged 8 ms look, same `scan_wait` and dwell) or Fast (4 ms look, every wait kept real-time, the post-hop settle included, so it catches the same signals; hop rate about 1/7 higher with Factory squelch, 1/3 with Classic). TOOLS > Diagnostics shows `HOP n/s` and `PASS n.nn ms` to measure it on the radio. Radio test: Fast with the old half-time settle missed signals; fixed. |
| **Weather scan + alert** | Scan NOAA channels and alarm on the 1050 Hz tone. | Already present (WX alert watch). SAME decoding would need audio tone decoding and is not practical here. |
| **POCSAG pager receive** | Decode pager messages (numeric/alpha). | Already in the repo as `WX_PAGER=1`; fits in the free flash (about 4 KB). Could become default in the scanner build. |
| **Audio recording** | Record received audio to the flash chip. | Not practical: the radio chip audio path is not routed to the MCU, and the memory chip is small and slow. |
| **Broadcast FM stations and display** | Save and name broadcast FM stations; show station details and RDS on the FM screen; add an audio bar to the FM meter. | **Added (10.4scan):** My Radio **FM Radio** tab edits up to 64 stations (name up to 12 characters, 87.5-108.0 MHz in 0.1 MHz steps, Force mono), saved in the browser and sent to memory chip `0x1C8000` (`FMXB`, 16-byte records) through the link's `R`/`E`/`W` commands (caps bit 4 = 16, caps 31); the radio loads the list into RAM at start. In FM radio the bank numbers are hidden and the card starts at row 23; a saved station shows its name in larger text at the top, preset number (`P3` / `P12`) and live `ST` / `MONO` pill (`0x0A` bit 10; Force mono sets `0x02` bit 13). RDS PS and programme type (PTY) show below the signal meter in the medium font with radio text below (18 characters at a time; 2VFO FM meter at row 140 so both lines fit; 1VFO below its meter); PTY is small and dim at the right only. RDS decoding is hardened: the status (0x0B) is read before and after the blocks and each group is read twice (used only when the status matches and both reads agree), the PI (block A) locks the text to one station (3 equal groups after a tune; 12 in a row, about 1 s, to change), groups with ABCD_E, BLERA 3 or any BLERB error as reported by the chip or a bad version B PI are dropped, PS shows only after two complete matching passes, RT is built in rds_rt_n and replaces the shown text only after two complete matching passes (up to the CR, or 32 places for a 2B text / 64 for 2A without CR; the last text stays on an A/B change), the chip's RDS decoder restarts on each tune, and rds_char uses the RDS basic set G0 from IEC 62106-4 Table 4 (accented letters fold to base ASCII; symbols without an ASCII form show as spaces, ¹²³/±/µ/¿/÷/° use 123/+/u/?//o); text clears after about 10 s without a valid group. The red audio bar through the FM signal meter follows the FM signal level (the FM chip has no audio meter). In FM radio the top knob steps through the saved stations in list order (wrapping; nearest saved station off the list; 0.1 MHz when no stations are saved). A hold of the top side key in FM radio saves the tuned station on the radio (name defaults to the RDS station name, or `FM xx.x`; type a custom name with the keys) or removes a saved station (OK twice), writing the same `FMXB` block through the spare sector and journal; the My Radio tab stays in sync. |
| **Trunking / digital modes (P25, DMR, Fusion)** | Follow trunked systems or decode digital voice. | Not practical on this hardware: no baseband audio to the MCU, limited RAM/CPU, and the chip is analog FM/AM/USB only. |

### Suggested first steps

1. Service search presets and a per-channel alert flag.
2. Promote `WX_PAGER=1` to the default scanner image if the pager app is wanted.
