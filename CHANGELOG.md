# Changelog

## wave-s32
- **Games removed.** All games and the GAMES app are gone, and the Games key job is gone too. The app numbers stay stable.
- **Faster scanning routines.** A prebuilt scan list, a look every 4 passes (8 ms) in Normal and 2 passes (4 ms) in Fast, a fast tune (`rf_hop` with a write-cached squelch), the SCANNING tile, three seconds on a signal, a live meter on a held signal and throttled meter repaints while hopping. Settings → Scan & more → Speed. No scan banks were added and zones did not change.
- **1VFO / 2VFO display.** Settings → Channel → Display. 1VFO uses one full-height card with the large frequency, chips, meter and detail line; 2VFO stays the default. The choice is saved in settings.
- **Signal meter.** An always-on 36-segment S/dBm meter with the S reading, noise-floor calibration (Settings → Look & sound → S-meter, 0–60 dB, default 42 dB) and a red voice audio bar (register 0x6F). SCOPE, HUNT, RANGE, the SMETER needle, the Heard log and Bluetooth readings use the calibrated value.
- **Diagnostics page** in TOOLS: live firmware and chip version, frequency and side, raw and calibrated signal reading, noise, glitch, battery ADC, squelch state and threshold, RX/TX tone or code, radio chip registers, and the scan hop rate and main-loop pass time. Read only.
- **Pager builds removed.** The opt-in POCSAG pager build (`WX_PAGER=1`) and its files are gone; there is one firmware build.

## 9.4
- **A new WaveX CPS for the UV-32:** channels, zones, repeaters, satellites, Studio with a live radio beside it, backups and undo on one page, by cable or Bluetooth: [wavexradio.com/uv32/cps](https://wavexradio.com/uv32/cps/). The older pages stay.
- **CHIRP:** a driver of our own, [`chirp/wavex_uv32.py`](chirp/wavex_uv32.py). It reads and writes channels, tones and zone names on WaveX 9.0 and newer. [How to use it](https://wavexradio.com/uv32/cps/#Chirp).
- **The radio shows what the computer does:** the icon and name of what is read or written, a bar with percent, and a last page when it is done. New command `P` on the link (docs/HARDWARE.md); older pages and radios keep working without it.
- **Each side has its own transmit power (#205),** also after power off. LO, MID or HI no longer leaves a part of itself on the screen when a channel without it follows.
- **Saver (#172):** the processor sleeps while the radio chip naps, and after about two quiet minutes the naps are twice as long. The start of a call can be cut by up to about 0.7 s then. The gain in battery life is not measured yet.
- **Offset page:** Back keeps a typed Off (0), as OK does.
- Settings saved by 9.4 are not read by 9.3: going back to 9.3 starts with its default settings. Channels, zones and offsets stay.

## 9.3
- **Dual watch stays on the side you pick (#195, #181).** `*` swaps and the radio stays there. A look at the other side skips the first readings after the hop and needs the radio chip's own squelch decision several times in a row, so noise no longer flips the sides. A call on the other side still takes the radio there; about 5 seconds after it ends the radio goes back. Any key there makes that side the one in use. A side that shows a carrier without its tone is left alone until it is quiet.
- **Settings → FM → CTCSS / DCS on a channel (#175)** shows the channel's own tones, and a key on Receive or Transmit opens the channel editor on that row. Up to 9.2 these rows set the VFO only, so nothing changed on the channel. The rows in Settings → FM say On when the channel has a tone or code. The transmit tone is written again once the transmitter is on.
- **DTMF.** Digits from other radios show on the home screen and in the DTMF app; noise no longer shows as digits. Sending uses the chip's DTMF block with the compressor off, after half a second of carrier, so other radios read it.
- **Roger → Both:** the start beep goes out half a second in, and you hear it too.
- **Each side keeps its own step and modulation,** also after power off (#179, #189), and the VFO keeps its frequency after a visit to the channels (#190).
- **Settings → Units: km** now also means km/h and km on the GPS page and a 24 hour clock (#187, #191).
- **Bluetooth link (#186):** the screen lights up when it starts, and it ends by itself after two idle minutes.
- **No flashing** in the channel editor, the channel menu and the zone lists: only the rows that change are drawn.
- **Room:** one more compiler option (block placement off) saves about 1.2 KB.

## 9.2
9.2 also carries everything from the 9.1 tests (9.1 was not released on its own).

- **A channel editor on the radio.** Hold the top side button on a channel for the channel menu: **Find by name**, **Edit channel**, **Copy as new**, **Zones**, **Delete channel**, **Show zone**. On the VFO the menu has **Save as channel**.
  - Edit channel: name, receive frequency, transmit (a split frequency, an offset, or receive only with `#`), offset, mode (Auto, FM, FM narrow, AM), RX tone and TX tone, power, scan and zone. Up / Down pick a row, OK, P1 and P2 change it, the digit keys type (`*` is the point in a frequency, the sign of an offset, or N / I on a DCS code), Back saves, `*` cancels.
  - Every CTCSS tone and DCS code (normal or inverted) on both RX and TX, typed or stepped. A channel keeps one DCS code (the record has room for one); the screen says so when the two follow each other. RX tone can also be Ch squelch (the radio's setting decides).
  - The saved channel is the same 28 bytes the website's channel editor writes. Saving is power-cut safe (the spare sector and a journal), also when a change spans two memory sectors.
- **Zones on the radio.** The new **ZONES** app (or Channel menu → Zones) lists No zone and your zones with how many channels each. `#` a new zone (up to 15), `7` rename, `*` twice delete (its channels go to No zone), `0` tick or untick (an unticked zone is skipped by Up / Down and scan in All channels; with every zone unticked, all channels are used). Open a zone for its channels: + Add channels, OK listens, `#` edits, `*` takes one out, P1 / P2 the zone before / after. Zone names made on the radio show on the website. Each side keeps its own zone after power off (#113).
- **Settings → Keys & knob → Keys:** what each side button does when pressed and when held, from Studio's list of jobs, plus ZONES. It is the same place Studio writes. `#` goes back to the default layout.
- **Settings → Look & sound → Big line:** Freq or **Name**. Name shows a channel's name large (11 letters fit) with its frequency on the line above; the VFO and the FM radio still show the frequency large (#136).
- **Organized like WaveX DM-32.** The apps on two pages: the radio (SCOPE, SCAN, HUNT, REPEAT, ZONES, DUAL, FM, RANGE, SMETER), then data and tools (APRS, SAT, DTMF, COMPASS, WAYPT, CLOCK, COUNTER, TOOLS). Settings in groups: Bluetooth, Channel, FM, Look & sound, Scan & more, GPS & time, Keys & knob; every setting keeps its value through the update. Titles and key hints look the same everywhere. Settings → Modulation is now RX mode, Top knob is Keys & knob → Knob, and Antenna test in TOOLS is the SMETER app.
- **Squelch 0 on a channel with a receive tone** now says **Sq 0 needs tone** instead of "open": such a channel waits for its tone or code at every squelch level, as on the stock radio.
- **Monitor:** hold the lower side button on the home screen to turn Monitor on or off (it opens the speaker past any tone or code; the pill shows MON). A short press is still the FM radio, and a job you gave that button in Studio keeps working.
- **Texts (#155):** the radio that gets a text answers within half a second, even on a noisy channel. Texts to a WaveX DM-32: a receipt that comes the other way up is read, and when none comes the radio says whether anything came back (No reply heard / Not confirmed).
- **Side A / B and Channels / VFO (#149, #132):** switching loads the channel's own modulation and power, so an AM channel and an FM channel no longer swap modes. Each side keeps its own VFO tone, receive tone or code and modulation, and the lower card shows what the other side uses (AM, NFM, FM TONE).
- **Dual watch (#130)** stays 1 s on a side after its signal ends (was 3 s) and catches the other side more reliably.
- **Radios with the 4819 chip:** narrow FM is about 6 dB louder, and the air band (AM) uses the factory's AM set-up on both chips (#148).
- **Settings → Step: 8.33 kHz** for the air band (#131).
- **APRS:** a beacon sent during a scan no longer ends the scan (#106, thanks cniebla).
- **DTMF app:** type a string with 0–9, `*` and `#`, OK sends it; P1 deletes one, P2 clears (#111). **Messages:** key 1 also types @ (#144). Battery percent on the home screen. (#116, thanks RoscoeBones.)
- **Transmit power on the home screen (#136):** LO, MID or HI at the end of the name line where the radio may transmit; the lower card shows the other side's.
- **Settings → Units (#134):** mi / mph or km / km/h, for the GPS line, the GPS app, repeaters nearby, waypoints and positions in Messages.
- **Settings → Roger → Both:** the roger beep when you press the talk button and when you let go.
- **Settings → DTMF RX:** Show or Off. Off stops DTMF digits popping up during voice calls.
- **Room:** the letters, the start-up picture, the app icons and the speech tables are stored packed (they look and sound the same; screens full of small text draw a few percent slower), and the build uses a few more size options. The CTCSS words for the radio chip are worked out from the tone instead of a table, so `chans.h` no longer carries one.
- **Website (goes live with 9.2):** the channel editor keeps a channel's DCS receive polarity, Studio offers ZONES for 9.2 radios, the Send to radio button asks before it replaces a list that differs (#154), the CSV import adds by default, the Tone column has TSQL (#143), and a Show filter picks one zone (#139).

## 9.0
- **The two side buttons have changed places.** The top one (the first under the talk button) now switches channels and VFO, and opens the channel menu when held. The lower one turns the FM radio on and off. A button you gave another job in Studio keeps that job, and Studio has a new job, Channels / VFO, if you want the switch back on the lower button.
- **DCS fixed, sending and receiving (#70, #44).**
  - **Sending:** on radios with the 4829 chip, codes went out inverted and with a chip setting that could drop the voice, so other radios and repeaters stayed shut or heard a carrier with no speech. DCS is now set up exactly as Baofeng's own firmware does it, at the radio's own calibrated level.
  - **Receiving:** a channel or VFO that listens for a DCS code now opens for that code only. It used to look at the wrong flag of the radio chip, so any DCS signal opened it. The other radio's turn-off code shuts the speaker without a noise burst. Dual watch, scan and the battery saver give a code time to be read before they move on.
  - **Normal and inverted:** on Settings → DCS, `*` switches between normal and inverted codes (D023N, D023I). A channel can also send and listen with its own polarity (CHIRP DTCS polarity NN, NR, RN, RR).
  - While a channel or the VFO listens for a DCS code, texts are received only inside the TEXT app and DTMF digits are not shown.
  - **Typing a frequency in VFO stays in VFO.** It used to jump to a saved channel on that frequency. Settings → CTCSS and Settings → DCS set the VFO and a channel keeps its own tone or code, so after the jump the squelch opened for everything. The channel's name still shows above the frequency. Dual watch also leaves the other side alone when it is on the same frequency.
  - Checked on the air between two radios, both directions.
- **CTCSS:** a channel that listens for a tone sets the radio chip up the way Baofeng's firmware does while it listens.
- **Transmit audio on 4829 radios** always uses Baofeng's own transmit settings. Some of these radios sent a carrier with no voice on 8.5c to 8.5f (#31).
- **AM (#65):** AM chosen in Settings or by a channel now uses Baofeng's own AM set-up, and AM plays about 12 dB louder. Air band was garbled or nearly silent on 4829 radios when AM was chosen by hand or by a channel.
- **Power, microphone and DCS level come from the radio's own factory calibration.** Each radio transmits the power it does on the original firmware (the fixed values used before were lower on most radios). Mic level 5 is the radio's factory level and the other levels step down from it. If the calibration can't be read, the earlier values are used. GMRS channels 1 to 7 stay on low power.
- **Squelch starts on Factory again (#95).** Since 8.5 a new radio came up on the Classic squelch by mistake, and on many radios that sat open or showed S7 on plain noise. At the first start of 9.0 the radio switches once to Settings → Sq → Factory, level 2. Whatever you choose after that stays.
- **Scan** waits on a busy channel until the squelch and any CTCSS tone or DCS code have decided, so it stops on channels it used to pass. The signal meter no longer jumps while scanning (#30).
- **Narrow FM** is louder on receive.
- **Settings → Beep (#63):** a key beep, a talk permit chirp before you transmit, or both.
- **Channels can listen for a different tone or code than they send.** The channel editor and the flasher's import read CHIRP's Tone, TSQL, DTCS and Cross modes, the DTCS polarity, and each channel's power and mode. Cross-band repeaters (CHIRP split) load, and offsets of 100 MHz and more show right (#40, thanks ukbodypilot).
- **A channel's own power** applies on that channel only. P2 or Settings → TX power changes it until you change channel (#32).
- **Frequency entry:** six digits snap to the 6.25 kHz step inside the kHz you typed (145.712 becomes 145.7125), and the fifth decimal is shown.
- **Flasher and UV-32 Link** (#43, thanks ukbodypilot): a firmware update over Bluetooth that was interrupted resumes safely, and the flasher's channel import lists what it could not use.
- **S-meter app:** with a receive tone or code set, the bottom line shows what the radio chip reports about it (four groups of digits and letters). Send a photo of it with a fault report about tones or codes.
- **VOX** now reads the microphone level the way Baofeng's own firmware does. It used the radio chip's own voice detector until now, which heard nothing on some radios. Levels are 1 (a loud voice) to 5 (a soft voice) as before. It waits two seconds after a transmission or a sound of the radio's own, and half a second after a received signal or a key. With VOX on, the bottom line of SMETER shows the microphone level.
- Small things: VOX shows in the top bar; the start-up screen shows the version; the top knob set to Zones changes channels when no zones are in use.

## 8.5f
- **S-meter app reads the right dBm (#29):** it showed signals 20 dB too strong, so it said -82 dBm where Scope and Hunt said -102. All three now agree.
- **Settings scrolls without flashing (#28, chrismyers2000):** moving through the list redraws only the rows that change instead of the whole screen. The screens look the same as before.
- **UV-32 Link page fixed:** firmware updates over Bluetooth said "That is not UV-32 firmware" for every recent firmware file, and the page did not recognise the radio's hello from versions with a letter (8.5e). Both are fixed, and UV-32 Link is now on the website at wavexradio.com/link.
- **Repeaters page:** reads lists with column names like "Frequency (MHz)", tab-separated files, and GMRS repeaters (they show under the 70 cm band in the REPEAT app).

## 8.5e
- **Clearer transmit audio.** While you talk, the radio chip now uses its transmit filter setting, as the factory firmware does. The "Clear" sound mode used to keep its receive setting during transmit, which made voice sound raspy.
- **Mic Auto.** Settings → Mic now goes 1 to 5, then **Auto**. Auto turns on the radio chip's voice compressor while you transmit: a soft voice is lifted, loud peaks are held below clipping, and quiet room noise isn't boosted. Received audio isn't affected, and APRS, MDC and roger tones skip it. The Mic setting starts at 4. Try Auto and see if you prefer it.
- **Screen brightness:** Settings → Brightness opens its own page. Use the top knob or Up/Down to set 5% to 100% in steps of 5%. The dimming runs well above the audio range, so it doesn't buzz into the mic.
- **Screen light on with a signal:** the light comes on when a signal opens the squelch, stays on while it's heard, then goes off after your usual Light time (idea: Z24Guyi).
- **My position without a GPS fix:** in the GPS app, P2 lets you type your latitude and longitude (# takes the current fix). APRS beacons and the repeater list use it when there is no fix (Andreas).
- **FM broadcast seek and scan:** in FM radio, P2 seeks up, P1 seeks down, and # scans through the stations, stopping a few seconds on each. Press the same key again, or any other key, to stop (Vitaliy).
- **APRS on 432.500 MHz** (1200 bps): in the APRS app, * steps through the region frequencies; "Europe 70 cm" has been added (Rafal).
- **VOX safety (#20):** VOX can no longer start a transmission while a signal is playing in the speaker, or for 2 seconds after a channel change.
- **Key lock is remembered** after power off (#21).
- **Half-hour time zones (#17):** Settings → Zone now has Newfoundland time (NST/NDT), UTC+3:30, +4:30, +5:30 and +9:30.
- **Settings → Start-up:** removes a Studio start-up screen (press twice). The row only shows when there is one to remove.
- From chrismyers2000:
  - #24: DTMF digits and texts are decoded on the home screen with dual watch on.
  - #25: Settings warns that MDC Caller ID turns off background texts.
  - #26: the screen lights up when a Bluetooth update starts.
  - #27: phone-style arrow keys on the Apps screen.

## 8.5c
- **DCS receive fixed.** With a receive DCS code set, the squelch opens for that code again: WaveX looked at the chip's CTCSS flag instead of its DCS flags, so a radio with RX DCS stayed silent (reported by a WaveX user, thank you).
- **Shorter squelch tail on CTCSS and DCS channels:** when the other radio's tone or code ends, the speaker shuts after two looks instead of fifteen.
- **AU Light theme** (Settings → Colour, thanks rodgrech, #11): a light theme with its own home screen (in channel mode the channel name large with the frequency above, the zone name, and a clock in the top bar). The other themes look as before.

## 8.5b
- **Clear sound on 4819 radios too.** Settings → Sound → Clear now also works on radios whose chip reads 4819 (TOOLS → Registers, line 00), with the values Baofeng's own firmware uses for that chip. Those radios start on Classic until you choose Clear; 4829 radios keep Clear as their default.
- **Top knob: channels or zones** (Settings → Top knob, thanks rodgrech, #15). With Zones, turning the knob in channel mode steps through your zones instead of the channels.
- **DTMF while talking** (thanks chrismyers2000, #16). Press 0–9, * or # while holding the talk button: the radio sends that DTMF tone for as long as the key is down, with the microphone muted, and plays it in the speaker too.
- A channel's saved modulation is applied on the very first tune after switching on (thanks rodgrech, #14).
- **Australian UHF CB voice channels, opt-in** (thanks rodgrech, #14): build with `WX_AU_CB=1 sh src/build.sh`.
- The firmware is about 7 KB smaller: the screen fonts are stored without the blank space around each letter (`src/compact_fonts.py`); the screen is pixel for pixel the same.
- Website: reading from the radio over Bluetooth works in small pieces (it stopped at 0% with some Bluetooth modules), and the Repeaters page explains that a list with positions is needed first.

## 8.5a
- **Clearer sound: Settings → Sound.** **Clear** (the default) sets the radio chip's audio the way Baofeng's own firmware sets this chip: crisper receive, cleaner transmit audio, and the five **Mic** levels follow the factory's steps (level 3 is the factory level). **Classic** is the sound of 8.5. For radios whose chip reads 4829 (TOOLS → Registers, line 00); radios with the 4819 chip keep Classic for now.
- **Wide and narrow FM, transmit and receive, as the stock radio.** Settings → Receive is now **Settings → Modulation**: Auto, Wide FM, Narrow FM, AM, USB. **Narrow FM** now also transmits narrow (12.5 kHz filter and half the deviation), not only receives narrow. Channels marked NFM in a CHIRP list or the channel editor do the same.
- Channel editor ([wavexradio.com/channels](https://wavexradio.com/channels)): a **+ Built-in channels** button adds the 32 channels built into the firmware (NOAA, calling channels, GMRS, MURS, Marine 16, air guard) to your list before you send it.

## 8.5
- **My radio: the website talks to the radio.** Plug in the programming cable, leave the radio on its home screen and open [wavexradio.com/radio](https://wavexradio.com/radio): the radio opens the link by itself, no menu needed. It also works over Bluetooth (Chrome or Edge on Android, Windows, a Mac or a Chromebook). The page shows what is on the radio, reads the channel list back into the editor, downloads the Heard log as a spreadsheet file and saves a backup of the memory chip. What is sent this way stays on the radio through firmware updates.
- **Studio** ([wavexradio.com/studio](https://wavexradio.com/studio)): your own start-up picture, all 18 colours of the screen (with ready-made themes), your own start-up tune, roger beep and message chime, your call sign and a second line on the start-up screen, what the two side buttons do (pressed and held), and a reminder to say your call sign every 10 or 15 minutes. A look can be shared as a link. On the radio it is Settings → Colour → Studio. What you send stays on the radio through firmware updates; to go back to the normal WaveX look, open [wavexradio.com/radio](https://wavexradio.com/radio) and use **Remove → Studio**.
- **Repeaters without reflashing:** [wavexradio.com/repeaters](https://wavexradio.com/repeaters) sends up to 4000 repeaters (was 280) to the radio's memory chip.
- **Satellite passes without reflashing:** [wavexradio.com/satellites](https://wavexradio.com/satellites) works out the passes over you (up to 890 passes of up to 16 satellites) and sends them. **FM satellite uplink:** during a pass of a satellite that has an uplink, the talk button in SAT transmits on the uplink with its tone. Uplink and downlink are both corrected for Doppler.
- **Channels on the radio:** hold the lower side button for the channel menu: find a channel by typing its name, save the VFO as a channel, rename, delete, put it in a zone, show one zone only. 15 zones, named in the channel editor. Each channel can have its own receive mode and power (the Mode and Power columns of a CHIRP export are read).
- **Copy a radio:** in COUNTER, OK on a steady reading tunes the VFO to the radio keyed up next to you. Its tone or code follows from auto detect, and the radio offers to save it as a channel.
- **Find my group:** in TEXT, OK with nothing typed sends your GPS position. A radio that receives it shows how far away you are and in which direction (the coordinates, if it has no position of its own).
- **Beta builds:** when a test build is open, the flasher page says so and links to it.
- **Microphone:** louder by default, and **Settings → Mic** sets it from 1 (quiet) to 5 (loudest). New radios start at 4.
- **Tail cut** (Settings, was "Tail"): when On, a short 55 Hz turn-off tone goes out as you let go, so radios with tail elimination (STE, such as a Quansheng) shut without the noise burst. With CTCSS or DCS it sends the matching turn-off code. Off by default.
- **Receive:** when a strong signal ends, the speaker shuts at once instead of after 0.3 s of hang, so the other radio's noise burst is mostly cut off. Weak, fluttering signals keep the hang.
- **FM radio:** FM watch is Off by default, which makes FM broadcast sound cleaner (turn it On in Settings to have calls on your channel interrupt the music). Tuning takes three digits when the first is 8 or 9: **9 2 5** is 92.5, **1 0 1 5** is 101.5.
- **TX starts On after every flash.** Settings → TX → Off still holds until the next flash.
- Settings are saved as soon as you leave the Settings screen (thanks to lalcaraz), and two seconds after a change otherwise (was five).
- **P1 held:** dual watch on and off. **P2 held:** transmit power low, mid, high.
- COUNTER on 70 cm switches the receive path while it looks, and gives the radio back its set-up when closed.
- Everything from 8.4c: both radio chips (4819 and 4829) set up as found, the chip set up again if it loses its set-up, and COUNTER reading correctly.
- The flasher no longer loads repeater lists and satellite passes with the firmware, and Setup → Memory backup is gone: the website does both, without a reflash.
- The link with the website and the layout of the memory chip are described in [docs/HARDWARE.md](docs/HARDWARE.md).

## 8.4c
- **Both radio chips.** UV-32s have one of two radio chips (TOOLS → Registers, line 00: 4819 or 4829). 8.4c sets up the one it finds; 4819 radios now hear properly. Settings → Chip can switch a 4819 radio back to the 8.4 set-up.
- If the radio chip ever loses its set-up, WaveX notices and sets it up again.
- COUNTER no longer reads about half of all frequencies 327.68 kHz low.
- The flasher page could write a repeater list saved by an older page over the radio chip's set-up, which left some radios silent. A saved list can no longer do that.

## 8.4
- **1000 channels.** Lists longer than the firmware can hold now live in the radio's memory chip: up to 990 of your own plus the 10 built-in weather and satellite channels. Import a CHIRP export or a repeater directory CSV at [wavexradio.com/channels](https://wavexradio.com/channels), open **OK → TOOLS → Load channels** on the radio and click **Send to radio**. No reflash; every block is read back and checked. "Go back to the built-in list" on the same page removes it again.
- The list built into the firmware now holds 128 channels (the flasher fits 118 of yours plus the 10 built in), to make room. Longer lists go through Send to radio.
- Offsets typed on the radio and scan skips marked on the radio apply to the first 200 channels; channels after that use the offset and skip setting from the list.
- **Crystal trim:** each radio's own crystal correction is now read from its factory calibration and applied to every frequency, exactly as the original firmware does (up to ±4 ppm, about ±650 Hz at 162.55 MHz).
- NOAA on older BK4819 radios (issue #3): a separate **8.4 NOAA test** pre-release holds the receiver's gain control at its top step on those radios. Please report back on the issue.

## 8.3
- **Build your radio:** pick a preset (Full, Ham, Listen-only, Lite) or tick apps one by one at [wavexradio.com/build](https://wavexradio.com/build). The flasher writes your choices into the firmware as it loads it. Hidden apps are left off the app screen; RADIO, TEXT, GPS and SETUP stay in the dock.
- **Transmit choice:** ham bands and GMRS (the default), **listen only** (transmit locked off, Settings shows "Locked"), or, after a disclaimer, the radio's **factory transmit range** (136–174, 220–260, 400–520 MHz; Settings shows "Wide"). You are responsible for being licensed for every frequency you transmit on.
- **Radio check:** OK → TOOLS → Radio check sends a hardware report over the cable (radio chip, FM chip address, memory chip, battery, transmit mode, build). [wavexradio.com/check](https://wavexradio.com/check) reads it in Chrome or Edge, explains it and makes a ready-made GitHub issue.
- **Squelch hang time:** the squelch stays open about 0.3 s after a signal dips, so fluttering signals (weak repeaters, nets) no longer chop open and closed.
- **wavexradio.com** on the radio (bottom of Settings) and on the flasher page.
- The Bluetooth link now reports the right firmware version.
- The repeater list holds up to 280 repeaters (was 320), to make room for the above.
- Still open: NOAA weather on radios with the older BK4819 radio chip (issue #3). Coming in 8.4: 1000+ channels.

## 8.2
- **FM radio on older UV-32s** (no FCC ID on the label): their FM chip answers at its standard address instead of the one newer radios use. WaveX now checks both and uses the one that answers. Confirmed on two older radios.
- **Settings → TX: Off** makes the radio listen-only: the talk button and the talk line on the jack are ignored. Useful with earbud adapters that short the jack's talk contact.
- **FM radio signal bars:** the bars under the frequency now show the FM chip's own signal reading.
- **App menu wraps around:** Up on the top row goes to the page before (from the first page to the last), Down from the dock goes to the next page.
- **VOR ident:** adapts to the station's Morse speed, and the VOR tone no longer shows as a DTMF digit.
- The small and medium fonts no longer have the rarely used characters { | } ~ (they show as blank), to make room.
- Still open: NOAA weather on radios with the older BK4819 radio chip (issue #3).

## 8.1
- **Wide RX** (Settings → Wide RX): the VFO receives 14–660 MHz and 894–1850 MHz (the cell phone bands are skipped). Receive only, and weak far from the radio's own bands. Type `050000` for 50 MHz; above 1 GHz tune with Up/Down.
- **USB (single sideband) receive**: Settings → Receive → USB. Up/Down tune in 100 Hz steps.
- **Auto AM on the military air band** (225–400 MHz) as well as the civil air band.
- **1.25 m transmit (222–225 MHz), experimental.** Check your radio's 2nd harmonic (444–450 MHz) with an SDR before using it on air.
- **VOR ident**: tuned to 108–118 MHz, the station's Morse identifier is decoded and shown.
- **Audio**: the FM receive filters are set the stock way at start-up (less hiss and treble), and **Settings → Audio** (Normal / Low / High) sets the receive level so the volume knob has more room. High is the old level.
- **APRS frequency by region**: in the APRS app, `*` picks 144.390 (N America), 144.800 (Europe), 145.175 (Australia), 144.575 (New Zealand), 144.640 (Japan/China) or 145.570 (Brazil).
- **SCOPE waterfall** under the spectrum bars.
- **Antenna compare** in the S-meter app: OK saves antenna A, then the difference in dB is shown.
- **DMR tag**: "DMR" shows instead of FM when a signal comes in 30 ms bursts (experimental; DMR voice cannot be decoded).
- **TOOLS app**: Heard log (every signal that held the squelch a second or more, kept in the memory chip), Morse practice, Antenna test, Registers (read only).
- **RANGE app**: new bands 1.25 m and MilAir.
- Tested in an emulator only. Feedback welcome.

## 8.0
Includes 7.5, which was not released on its own.
- **CTCSS and DCS pages.** Settings → CTCSS and Settings → DCS replace Tone and Tone sq. Each page has **Receive** (the squelch opens only for that tone or code), **Transmit** (sent with the talk button), **Ch squelch** (channels listen for their own code) and **Auto detect** (auto tone / auto DCS on or off). Receive and transmit can differ. **#** turns a row off in one press; digits type a value (885 = 88.5 Hz, 023 = D023).
- **DCS on transmit fixed:** now sent with normal polarity, so scanners and other radios decode it.
- **Busy lock** (Settings): the talk button does nothing while someone is on the channel.
- **Tail** (Settings): a short tail tone when you let go (55 Hz for CTCSS, the 134.4 Hz turn-off code for DCS), so other radios close without a squelch burst. It also cuts off the tail from other radios.
- **VOX** (Settings): Off, or 1 (loud voice) to 5 (soft voice), using the radio chip's own voice detection.
- **CLOCK app:** stopwatch, and a countdown timer (1–99 min) that rings wherever you are; any key stops it.
- **COUNTER app:** reads the frequency of a radio keyed up close by.
- **Talk timer:** while you transmit, the screen counts down the time left before the 3-minute stop.
- **Caller ID** (Settings): shows the MDC1200 ID of whoever keys up. **DTMF** digits heard are shown on the home screen and in the DTMF app. **Auto DCS:** the DCS code a station sends is shown as `AD023`.
- **1750 Hz** (Settings): a half-second 1750 Hz burst at the start of each transmission, for repeaters that need one.
- The radio's speaker stays off while you transmit (no feedback).
- Checked on a real radio: the CTCSS/DCS pages, DCS on transmit, busy lock, tail, VOX, CLOCK, COUNTER, talk timer, 1750 Hz. Tested in an emulator only: caller ID, DTMF decoding, auto DCS.

## 7.4
- **DCS receive.** With Settings → Tone sq on, a channel with a DCS code only opens for that code, as for CTCSS tones.
- **DCS on the VFO.** Settings → Tone (was "CTCSS"): # switches between tones and the 104 DCS codes; or type one directly (885 = 88.5 Hz, 1000 = 100.0 Hz, 023 = DCS 023).
- **Roger** (Settings → Roger): Off, Beep (two short tones) or MDC (an MDC1200 PTT ID burst, as on Motorola radios). Settings → MDC ID: type your four-digit ID; saved when you leave Settings.
- DCS receive and the MDC1200 roger were tested on air.

## 7.3
The first public release since 6.8; it includes everything from 6.9 to 7.3.
- **Squelch like the stock radio.** A second squelch type, **Factory** (Settings → Sq), is now what a radio starts with: the radio chip decides from signal strength *and* noise, with the factory's thresholds for each band, so level 1–3 stays quiet on every band. The strength-only squelch of 6.8 is still there as **Classic**. Coming from 6.8, the squelch level is set to 2 once, because the same number is much tighter on the new scale.
- **The meter no longer shows noise as a signal** (Factory type). The S-meter app has a line with the numbers the chip works from (strength, noise, crackle, open or not).
- **REPEAT app:** the five repeaters closest to you by GPS with offset, tone, distance and direction; OK tunes it in. The flasher page loads the list from any CSV that has coordinates.
- **Transmit power:** Low / Mid / High now use the factory's default values (6.8's three steps were much weaker). GMRS channels 1–7 always use Low.
- **Battery saver** (Settings → Saver, off at first), **scan groups** (All, Ham, GMRS, Air, Other) and **skip with one key** while scanning, **key lock** (hold \*), **reverse** (hold Back), **NOAA weather alert** (experimental).
- Air band: AM now uses the factory's AM settings. Receive = AM keeps the old method.
- One screen font instead of two, which frees space.
- Flasher page: a clear one-way warning with a tick box, and "Save firmware file with my lists" for updates over Bluetooth.
- The clock starts on UTC until you set Settings → Zone.

## 6.8
- **Fix:** the stack had only 412 bytes and needed up to 736, so it could overwrite text-message buffers, waypoints and the scan list (random garbled texts or freezes). It now has its own 4 KB.
- Typed VFO offsets are kept separately for VHF and UHF.

## 6.7
- Auto tone: the CTCSS tone a repeater sends is detected and used when you transmit.
- VFO auto offset from the band plan (2 m ±600 kHz, 440–445 MHz +5 MHz).
- Receive modes Auto / FM / NFM / AM.

## 6.6
- Type any repeater offset: hold `#` on the home screen. Saved per channel, live RX/TX preview, out-of-band shown in red.

## 6.5
- FM watch: FM radio pauses while someone talks on your other side, then resumes.

## 6.4
- `*` switches A/B from FM radio.

## 6.3
- Firmware update over Bluetooth (Link app → Update).

## 6.0 – 6.2
- Bluetooth settings page, automatic speed matching with the module, remote keypad, channel list and live status for the Link app.

## 5.x
- iPhone-style interface, S-meter app, Bluetooth, TEXT chat bubbles and chime, background text listening.

## 4.x
- New home screen and launcher, compass, 12-hour clock with US time zones.

## 1.x – 3.x
- TEXT messaging between radios, word prediction, speech, APRS beacon, satellites, waypoints, range scanner, GPS.

## 0.x
- First builds: receive, transmit with band limits, channels, scan, FM broadcast, GPS.
