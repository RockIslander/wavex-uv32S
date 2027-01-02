# WaveX features

> This is the `wavex_scanner` branch: receive-only. Transmit, TEXT, the DTMF app, speech and VOX are removed. See [SCANNER.md](SCANNER.md). Transmit sections below describe the main WaveX firmware.

Everything WaveX adds to the Baofeng UV-32, as of firmware 10.3s. Website: [wavexradio.com](https://wavexradio.com).

## Radio

- **Two sides, A and B.** `*` swaps. Each side remembers its channel or VFO and its frequency, and a channel side keeps all of the channel's settings: CTCSS or DCS (with polarity), shift, power, receive mode, listen-only and skip. All of them change with the side when you swap. The side you are not on is shown in the lower card (in the 2VFO display).
- **Display: 2VFO or 1VFO (9.9s).** Settings → Display. **2VFO** is the existing home screen: the side in use, with the other side in the lower card. **1VFO** shows only one side: the card fills the screen, the frequency uses the big digits, the mode and squelch pills are taller, the signal meter is wider and taller with the same S and dBm scale, and the S reading is larger. The other side is still there: dual watch keeps working, `*` still swaps the sides, and a signal on the other side still switches to it.
- **4VFO (first version, `wavex_scanner`).** Settings → Display adds **4VFO** for Channels and VFO (selecting it in FM leaves FM for VFO): four VFO slots A-D in a 2 x 2 grid, one active (blue border, **RX** when open) and the other three watched in turn (the sampled tile shows orange **LOOK**; saver watch windows skip that repaint until a promotion). In Channels mode the Mode setting stays Channels and the grid works on the active slot; leaving 4VFO for 2VFO/1VFO restores the selected channel and its tuning. `*` cycles the active slot, Up/Down, the knob and digit entry tune it, and an empty slot shows `---.---` / **EMPTY** (its first knob step seeds it at 146.520 MHz and steps). Hold `P1` (or the DUAL app) toggles the 4VFO watch: a watched slot with a signal for two looks becomes active, with the same thresholds as dual watch. With the battery saver on, 4VFO watch naps between wake windows; windows alternate the active slot and the next watched slot in turn (skipping the active, empty and duplicate-frequency slots), and a watched signal for two looks promotes that slot and ends the nap. Shared VFO settings apply to all slots. Slots, active slot, watch and display are saved on flash page `0x0801F800` (32 append-only records, magic `0x3456`), with first-run migration from the old VFO/other-side and 1VFO display settings. <kbd>#</kbd> in Channels scans channels in the normal layout and stop returns to the grid; in VFO it scans VFO and stop returns to the grid. FM hides the grid and returns to it. Not in this version: per-slot tones/settings, channels or FM in slots, equal-time scan and link/CPS commands.
- **Channels and VFO.** The top side button (the first under the talk button) switches; up to 8.5f it was the lower one. Up to 1000 channels: the flasher loads up to 118 of your own from a CHIRP CSV export, and **Send to radio** at [wavexradio.com/channels](https://wavexradio.com/channels) puts up to 990 in the radio's memory chip. Typing a frequency in VFO stays in VFO; a saved channel on that frequency shows its name above it. Settings → CTCSS and DCS set the VFO, and a channel keeps its own tone or code.
- **Channel menu (8.5).** Hold the top side button (the lower one up to 8.5f): find a channel by typing its name on the keys, save the VFO as a channel, rename, delete, and put the channel in one of 15 scan banks. Each channel can have its own receive mode and power. (On the scanner branch, scan banks replace zones: Settings > Banks names the 15 banks and selects the banks the scan visits; the home screen top strip shows the 15 bank numbers outside FM radio, white for banks on and dim for banks off.)
- **Frequency entry.** Type 6 digits (e.g. `146520`). Tuning steps 5, 6.25, 12.5, 25 and 100 kHz (Back on the home screen cycles the step).
- **Modulation.** Settings → Modulation (8.5a; was Receive): **Auto** (AM in the air band 108–137 MHz with the factory's AM settings, FM elsewhere), **Wide FM**, **Narrow FM** (narrow receive filter and, from 8.5a, narrow transmit), **AM**, **USB**.
- **Sound (8.5a).** Settings → Sound: **Clear** sets the radio chip's audio and microphone steps the way Baofeng's own firmware does on the 4829 chip; **Classic** is the sound of 8.5.
- **Squelch 0–9** on P1/P2, **monitor**. **CTCSS** (50 standard tones) and **DCS** (104 standard codes): Settings → CTCSS and Settings → DCS each have Receive, Transmit, Ch squelch (channels listen for their own code) and Auto detect. Receive and transmit can differ; `#` turns a row off; digits type a value (885, 1000, 023). On the DCS page `*` switches between normal and inverted codes (D023N, D023I). A channel can listen for a different tone or code than it sends, and use its own DCS polarity each way (from a CHIRP list or the channel editor).
- **Busy lock** (Settings): no transmitting while the channel is busy. **Tail** (Settings): 55 Hz / DCS turn-off tail when you let go, and other radios' tails are cut off. **VOX** (Settings): Off, 1 (loud voice) to 5 (soft voice); it reads the microphone level the way Baofeng's firmware does and ignores key and knob clicks. **Beep** (Settings): a key beep, a talk permit chirp before you transmit, or both. **1750 Hz** burst (Settings). **Caller ID** (Settings): MDC1200 IDs of stations heard.
- **Roger** (Settings → Roger): Off, Beep, or MDC1200 PTT ID with your own ID (Settings → MDC ID).
- **Two squelch types** (Settings → Sq). **Factory**, the default: the radio chip decides from signal strength and noise with the factory's thresholds for each band, the way the stock firmware does; level 1–3 is usual. **Classic**: by signal strength alone, as in 6.8.
- **S-meter** with S-units and dBm. The meter always shows the current signal or noise level, also when the squelch is shut. From 9.5s the meter subtracts a calibration offset, so the noise floor reads about S3–S5 instead of S9+10; from 9.6s **Settings → S-meter** sets that offset from 0 to 60 dB (default 42 dB) on a page with the live noise reading. From 9.8s the home meter has a scale: S values above the bar (S1, S3, S5, S7, S9, +20 and +40) and dBm values below it (-140 to -60, with ticks every 5 dB; the bar runs from -141 dBm at S1 to -53 dBm at S9+40). In 1VFO (9.9s) the meter is wider and taller, with the same scale. In FM broadcast the bar follows the FM chip's own reading and the numbers are hidden; in 2VFO the FM meter sits at row 140 without the "FM SIGNAL" label, to leave room for the larger RDS lines, and 1VFO keeps the label. Through FM watch the voice S-meter uses those same slots: 2VFO keeps the compact meter at row 140 with ticks only, 1VFO keeps the S numbers at row 186 and the meter at row 209 without the dBm labels, so the RDS lines stay below. From 10.3s a slim voice audio bar runs in the signal bar in 2VFO and 1VFO, showing the demodulated receive voice level from the radio chip's AF input amplitude register (`0x6F`) while audio is open; it is empty when audio is closed. (On the scanner branch the bar is red and sits in the middle of the full-height signal bar; from 10.4scan it is drawn in FM broadcast too, where it follows the FM signal level because the separate FM chip has no audio-level register.) The squelch still uses the raw reading.
- **Diagnostics (10.1s; in TOOLS from 10.3s).** TOOLS → Diagnostics opens a live, read-only page for fault reports: firmware and radio chip version and set-up, frequency, channel, mode and side, the raw `0x67` reading, corrected reading, S level and dBm, noise, glitch, battery ADC, squelch level, type, state and threshold, the receive and transmit tone or code, and the radio chip's status and tone/code registers. Values refresh about four times a second. OK or Back returns to Tools. Lite has no TOOLS app. In FM broadcast the rows below the frequency line are still the radio chip's: that chip is idle unless FM watch is listening on the other side, and the squelch lines are not used in FM.
- **Dual watch.** Watches the other side; a signal there switches you to it. It works in 2VFO and 1VFO.
- **Scan** (`#`) through channels or VFO steps, with a **priority channel**. Settings → Scan picks a group: All, Ham, GMRS, Air or Other. While scanning, the screen shows **SCANNING** in large orange text where the channel name and frequency go; the word stays steady and is hidden while an app or Settings is open. During a channel scan, the scan banks chosen for the scan show as plain white text under the word (names, or numbers for unnamed banks; nothing when no bank is selected or on a VFO scan). Up/Down moves on and **Back** leaves that channel out from now on (Settings → Skips brings them back).
- **Key lock.** Hold `*`. The talk button still works.
- **Battery saver** (Settings → Saver: Off, Light, Normal, Deep; a fresh radio starts on Normal and old Off/On records load as Off/Normal): after ten quiet seconds the radio chip sleeps between 100 ms listen windows. Light sleeps 200 ms; Normal 300 ms (600 ms after two quiet minutes); Deep 600 ms (1000 ms after two quiet minutes). A key, the knob, the computer or a signal ends the nap and restarts the quiet time. Dual watch alternates the two sides on successive windows; 4VFO watch alternates the active slot and the next watched slot in turn; weather alert looks run in the windows and the radio sleeps between them. It stays awake for scanning, Pager, monitor, squelch 0, an open squelch, a Bluetooth link, the VOR band, a weather alarm, menus and frequency entry. Not measured on hardware; the start of a call can be cut.
- **CPU sleep.** Between the 2 ms main-loop passes the processor sleeps (WFI), woken by the tick and by the cable, GPS and Bluetooth interrupts. The cable port collects bytes in a 64-byte ring, so a byte wakes the CPU and waits for `poll()` or the link; a full ring drops new bytes. GPS and Bluetooth switches keep the cable interrupt live, and interrupt masking saves and restores the previous state.
- **Screen light and dark screen.** Settings → Light sets 5, 10, 15, 30 or 60 s, or Always. Five seconds before the light goes off it dims to 10 % (half that time for the 5 s setting). Any key or a received signal restores full brightness; the first key in the dark only lights the screen. While dark, periodic redraws stop (meter, S-meter text, RDS, clock, battery, home GPS, counter, FM seek and diagnostics), hidden notes are skipped, and the home screen, clock or Pager is painted once when the light returns; a link screen wakes the light. The light timer also runs in the Pager app, and a new page wakes the screen. A Close Call hit wakes the screen and restarts the light timer. The LCD controller's own display-off commands (0x28/0x29) are not used; the dark screen keeps its last picture without the backlight.
- **Weather alert** (Settings → WX alert, experimental): checks the strongest NOAA weather channel for the alert tone every few quiet seconds.
- **Activity log.** The last places a signal was heard are kept.

## New in 10.3s
- **More flash space.** HUNT, APRS, SMETER and WAYPT are removed from the firmware: their app code, screen state, launcher entries, unused settings variables and unused 36px icon rows are gone. Full has 12 apps, 113,968 bytes (8,912 bytes free); Listen-only has 11 apps, 106,644 bytes (16,236 bytes free); Lite has 7 apps, 102,616 bytes (20,264 bytes free). Saved settings and WXCF hide-mask indices stay compatible.
- **Voice audio meter (test).** A slim cyan bar along the bottom of the signal meter in 2VFO and 1VFO shows receive voice audio level from the radio chip's AF input amplitude register (`0x6F`). The signal segments keep the upper part of the bar. It appears when radio-chip audio is open (normal receive, monitor, scan hold and FM watch voice) and is empty when audio is closed; FM broadcast (from 10.4scan) shows it too, following the FM signal level because that chip has no audio-level register. Not tested on a radio yet: the dB scale (40–100 dB full range) and the behavior of `0x6F` need checking on hardware.
- **Diagnostics moved to TOOLS.** TOOLS → Diagnostics opens the live, read-only page. OK or Back returns to Tools. Lite has no TOOLS app. Morse practice no longer has the APRS call sign shortcut.
- **Steady, larger SCANNING word.** While scanning, SCANNING is drawn at twice the medium text size in the open space, and it is painted once instead of on every carrier flicker. It is hidden while an app or Settings is open.

## New in 10.2s
- **Real build presets.** Lite and Listen-only are now compile-time choices (`WX_PRESET` in `main.c`), not only hidden apps:
  - **Full**: every app, 122,360 bytes (520 bytes free).
  - **Listen-only**: transmit is locked in the image, and the APRS and DTMF apps are left out (14 grid apps), 112,124 bytes (10,756 bytes free).
  - **Lite**: only SCOPE, SCAN, REPEAT, FM, DUAL, COMPASS and CLOCK in the grid, plus the dock. HUNT, RANGE, WAYPT, DTMF, SAT, APRS, SMETER, COUNTER and TOOLS are not compiled in, 105,348 bytes (17,532 bytes free).
  The flasher page embeds all three images (`PROGRAMS`) and loads the one for the preset you pick. Custom app choices still use the full image with the "WXCF" hide mask. Settings, TEXT, GPS, channels, scanning, REPEAT and the website lists work the same in every preset.

## New in 8.5e
- **Mic Auto** (Settings → Mic: 1-5, then Auto): the radio chip's voice compressor while transmitting. The mic starts at 4.
- **Brightness** page (Settings → Brightness, 5-100% with the knob), and the light comes on with a received signal.
- **My position** typed in the GPS app (P2) for REPEAT and TEXT without a fix.
- **FM broadcast seek and scan** (P2 / P1 / #), half-hour time zones, key lock remembered.

## New in 8.5a

| | |
|---|---|
| 🔊 **Sound** | Settings → Sound → **Clear**: crisper receive and transmit, microphone steps as the factory's (4829 radios). |
| 📶 **Wide / narrow** | Settings → Modulation → **Narrow FM** now transmits narrow too, as the stock radio. |

## New in 8.5

| | |
|---|---|
| 🔌 **My radio** | [wavexradio.com/radio](https://wavexradio.com/radio) talks to the radio over the cable (the radio opens the link by itself from its home screen) or Bluetooth: what is on it, the channel list read back into the editor, the Heard log as a spreadsheet file, a backup of the memory chip. |
| 🎨 **Studio** | [wavexradio.com/studio](https://wavexradio.com/studio): your own start-up picture, all 18 screen colours, start-up tune, roger beep, message chime, call sign on the start-up screen, what the side buttons do, an ID reminder. Settings → Colour → Studio. |
| 📡 **4000 repeaters** | Sent from [wavexradio.com/repeaters](https://wavexradio.com/repeaters) into the memory chip; no reflash. |
| 🛰 **Satellite passes and uplink** | [wavexradio.com/satellites](https://wavexradio.com/satellites) sends up to 890 passes. On the FM satellites the talk button in SAT transmits on the uplink with its tone, Doppler corrected. |
| 📚 **Channels on the radio** | Channel menu (hold the top side button), 15 scan banks, a mode and power for each channel. |
| 📋 **Copy a radio** | COUNTER: OK on a steady reading tunes the VFO to the radio keyed up next to you and offers to save it. |
| 🧭 **Find my group** | TEXT: OK with nothing typed sends your GPS position; the others see distance and direction. |

## New in 8.4
| | |
|---|---|
| 📚 **1000 channels** | Send up to 990 channels (+10 built in) from [wavexradio.com/channels](https://wavexradio.com/channels) over the cable: **OK → TOOLS → Load channels**, then **Send to radio**. Kept in the radio's memory chip; no reflash. |
| 🎯 **Crystal trim** | The radio's own crystal correction from its factory calibration is applied to every frequency, as the original firmware does. |

## New in 8.3

- **Build your radio** at [wavexradio.com/build](https://wavexradio.com/build): presets Full, Listen-only and Lite (from 10.2s separate compiled images), or tick apps one by one. Custom choices are written into the full image as a hidden-app mask ("WXCF" block); hidden apps are left off the app screen, RADIO / TEXT / GPS / SETUP stay in the dock.
- **Transmit choice** in the build: ham bands and GMRS (default), listen only (locked; Settings → TX shows "Locked"), or the radio's factory transmit range after a disclaimer (136–174, 220–260, 400–520 MHz; Settings → TX shows "Wide").
- **Radio check** (TOOLS → Radio check): a hardware report over the cable once a second, read by [wavexradio.com/check](https://wavexradio.com/check).
- **Squelch hang time**: about 0.3 s, so fluttering signals stay open.
- Repeater list up to 280.

## New in 8.2

- **FM radio on older UV-32s** (no FCC ID on the label): the FM chip is found at either address.
- **Settings → TX: Off**: listen only; the talk button and the jack's talk line are ignored.
- **FM radio signal bars**, **app menu that wraps** (Up from the top row: page before; Down from the dock: next page), **VOR ident** fix.

## New in 8.1

- **Wide RX** (Settings): VFO receive 14–660 and 894–1850 MHz (cell bands skipped). **USB** receive (Settings → Modulation). Auto AM also on 225–400 MHz.
- **1.25 m transmit** (222–225 MHz, experimental: check the 2nd harmonic first). **VOR ident** decoded on 108–118 MHz.
- **Settings → Audio**: receive level Normal / Low / High. **DMR** tag on home.
- **SCOPE** waterfall, **TOOLS** app: Heard log, Morse practice, Registers.

## Repeaters

- **Typed offsets.** Hold `#` on the home screen (or Settings → Offset). Type the offset in kHz, Up = +, Down = −, OK saves. The screen shows the RX and TX frequency live, and the TX turns red if the result is outside the transmit limits.
- **Per channel.** Every channel keeps its own offset; `#` on the offset screen returns to the value from your channel list.
- **VFO auto offset.** With nothing typed, the VFO follows the band plan: 2 m pairs ±600 kHz, 440–445 MHz +5 MHz. A typed VFO offset is kept separately for VHF and UHF.
- **Reverse.** Hold Back on the home screen to listen on the repeater's input; hold it again to go back.
- **Nearest repeaters (REPEAT).** With a repeater list sent from [wavexradio.com/repeaters](https://wavexradio.com/repeaters) (any CSV with output and input frequency or offset, tone, call sign, latitude and longitude; up to 4000 FM repeaters on 2 m and 70 cm, kept in the memory chip), the app lists the five closest by GPS with offset, tone, distance and direction. P2 switches between all, 2 m and 70 cm; OK tunes it in on the VFO with offset and tone set. Typing a listed frequency on the VFO applies its offset and tone too.
- **Auto tone.** While a repeater is heard, the CTCSS tone it sends is measured and matched to the 50 standard tones. When you transmit on that frequency and the channel has no tone of its own, that tone is sent. Shown as `A` + tone on the info line (`T` = a tone you set).

## FM broadcast

- 87.5–108 MHz on the separate FM chip. Lower side button (the top one up to 8.5f) or Settings → Mode.
- **Saved stations (10.4scan):** up to 64 broadcast stations with a 12-character name and Force mono, edited and sent from the My Radio **FM Radio** tab (memory chip `0x1C8000`, head `FMXB`). On the FM screen the scan bank numbers are hidden and the main card starts at the top of the screen; a saved station shows its name in larger text there (up to 12 characters at twice the small font size; longer messages use the medium font), its preset number (the list order, `P3` / `P12`) beside FM RADIO, and a live `ST` or `MONO` pill from the FM chip; Force mono sets the FM chip to mono. In FM radio the top knob steps through the saved stations in list order (wrapping at the ends; off the list it goes to the nearest saved station in that direction; with no saved stations it steps 0.1 MHz). Hold the top side key in FM radio to save the tuned station on the radio or remove a saved one. An unsaved station opens a name card: the default name is the RDS station name when it is there, else `FM 92.5`; OK with an empty card saves it, or type another name (2–9 letters, `*` digits, `#` delete; up to 12 characters). A saved station asks for OK twice to remove it; Back cancels. The radio writes the same `FMXB` block at `0x1C8000` (spare sector and journal note, like the channel list), so the My Radio **FM Radio** tab reads and sends the same list.
- **RDS** (9.7s; moved, enlarged and hardened in 10.4scan): stations that send RDS show their 8-character station name (PS) and programme type (PTY) below the signal meter in the medium font (PS white at the left, trimmed; PTY dim at the right with fuller names such as `EDUCATION`, `LIGHT CLASSIC`, `OTHER MUSIC` and `DOCUMENTARY`; PTY never takes the station-name place), with radio text below in the medium font white (up to 18 characters at a time, scrolling when longer, up to 64 characters; one character every 0.5 s). In 2VFO the FM meter moves up to row 140 and the "FM SIGNAL" label is dropped so the two medium lines fit below it; 1VFO keeps its meter and label, with the RDS lines below. Radio text follows the station's A/B flag and ends at the carriage return (0x0D); a line feed shows as a space. Characters follow the RDS basic set G0 (IEC 62106-4 Table 4): accented and special Latin letters show as their base ASCII letter (e.g. `é` as `e`, `ĳ` as `i`, `ß` as `s`), characters with a plain ASCII form use it (`¹²³` -> `123`, `±` -> `+`, `µ` -> `u`, `¿` -> `?`, `÷` -> `/`, `°` -> `o`, `ª`/`º` -> `a`/`o`, `$`), and symbols without an ASCII form show as spaces. From 10.4scan the decoder reads the status (0x0B) before and after the four blocks and reads the blocks twice; a group is used only when the status matches and both block reads agree (the chip can change them during a read, which mixed the station name with the song title). The programme identifier (block A) locks the text to one station (3 equal groups after a tune; 12 in a row, about 1 s, to change station); groups with `ABCD_E`, `BLERA` 3 or any `BLERB` error (as reported by the chip; the datasheet lists these bits for RDS verbose mode, for which it gives no switch) or a version B block C that differs from block A are dropped. PS and RT show only after two complete matching passes (a changed pair or character restarts the check, so a transient mixed name does not show); the last RT stays while the next one is built; a 2B text without CR ends at 32 characters. The chip's RDS decoder is restarted on each tune. Through FM watch the last station name, programme type and radio text stay on the screen, dimmed while the other voice plays, and come back to full brightness with the music (RDS is not reset). RDS clears when you tune to another station or leave FM, and after about 10 s with no valid group.
- **Audio bar in the meter (10.4scan):** a slim red bar through the middle of the full-height FM signal meter follows the FM signal level. The FM chip has no audio-level register, so this is not a sound reading.
- **FM watch** (Settings → FM watch, off by default): while the music plays, the radio chip keeps listening on your other side. When someone talks there, the music mutes and you hear them, with their channel name in green; the music returns about 2.5 s after they stop. The last RDS station name, programme type and radio text stay below the voice meter, dimmed, and return to full brightness with the music. With FM watch off, the radio chip sleeps fully while the FM chip plays (the factory sleep words `0x30 = 0`, `0x37 = 0x1D00`); `rf_tune()` wakes it when you leave FM or turn FM watch on. Sound settings skip the chip tune while it is asleep; Chip changes reinitialise the chip and put it back to sleep. Chimes and Morse practice briefly wake the chip for the speaker path and sleep it again.
- `*` leaves FM radio and switches sides.

## Transmit

- Only while the talk button is held, only on: 144–148 MHz, 222–225 MHz (experimental), 420–450 MHz, GMRS 1–7 and 15–22, and the GMRS repeater inputs 467.550–467.725 MHz.
- Low, Mid or High power (Settings → TX power) from the radio's own factory calibration, as on the original firmware (the factory's default values if it can't be read); GMRS channels 1–7 always use Low. 3-minute limit per press; the screen counts down the time left.
- Checked on the frequency actually transmitted (after offsets), so an offset can't take you out of band.

## Apps (OK on the home screen)

| App | What it does |
|---|---|
| SCOPE | Spectrum view around the current frequency. |
| SCAN | Scan the channel list. |
| REPEAT | The five repeaters nearest to you by GPS; OK tunes it in. |
| RANGE | Range scanner: sweeps a band over and over and lists where signals were found. |
| DUAL | Dual watch on/off. |
| FM | FM broadcast radio. |
| GPS | Position, altitude, speed, satellites, UTC and local time (US zones with automatic daylight saving). OK switches to a compass. |
| COMPASS | Direction of travel from GPS (while moving). |
| SAT | Satellite passes (sent from wavexradio.com/satellites for your location): next passes, countdown, pointing, Doppler-corrected receive, and on the FM satellites transmit on the uplink with its tone. |
| TEXT | Messages between radios with the radio chip's data modem: chat bubbles, delivery ticks, retries, new-message chime, optional spoken messages. OK with nothing typed sends your position. |
| DTMF | DTMF keypad; digits heard from other stations are shown too. |
| CLOCK | Stopwatch, and a countdown timer that rings anywhere. |
| COUNTER | Reads the frequency of a radio keyed up close by; OK copies it to the VFO. |
| TOOLS | Heard log, Morse practice, Registers, Diagnostics, Radio check and Website link. |
| PACMAN, TETRIS, SNAKE, FLAPPY | Games. |
| SETUP | Settings. |

## Bluetooth

- Settings → Bluetooth (first row): on/off, link status and speed, module name, and a live check of the module.
- **[Link app](../link.html)** for Chrome on a PC: frequency, S-meter, battery, GPS and status live; remote keypad; channel list; jump to a channel; send and receive TEXT messages; rename the module.
- **The website over Bluetooth (8.5):** channels, repeaters, satellite passes and Studio can be sent from wavexradio.com in Chrome on an Android phone or a laptop.
- **Firmware update over Bluetooth** (Link app → Update). The update routine runs from RAM, erases the first page first and writes it last, and checks the whole image with CRC32, so a cut-off update leaves the radio waiting for the cable instead of half-running.
- Protocol: [BLUETOOTH.md](BLUETOOTH.md).

## Look and feel

- iPhone-style cards and pills, 3×3 app launcher with a dock, status bar with clock, signal, battery icon and percentage.
- Colour themes, normal or large text, backlight timer, spoken feedback (Settings → Speak).
- Boot logo and jingle, or your own picture, colours and sounds from Studio (8.5).
- All settings saved to flash a few seconds after the last change.
