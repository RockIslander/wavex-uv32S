<div align="center">

<img src="assets/wavex-logo.png" width="140" alt="WaveX logo">

# WaveX Scanner — receive-only firmware for the Baofeng UV-32

**A scanner-first build of WaveX.** It is based on the listen-only build: all transmit code is removed, together with TEXT, speech output, the DTMF app and VOX. Channels, scanning, squelch, CTCSS/DCS receive, FM broadcast radio, satellite passes, repeaters, GPS, the counter, the spectrum scope, the range scan and the tools remain.

Branch: `wavex_scanner`. Main WaveX firmware: [uv32-wavex/wavex-uv32](https://github.com/uv32-wavex/wavex-uv32).

</div>

> [!CAUTION]
> **One way only: there is no way back to the original Baofeng firmware.** No factory firmware file for the UV-32 is available to load back, and the radio cannot give a complete copy of its own. Once WaveX is on the radio it stays on WaveX. WaveX never writes the radio's first 4 KB (the update loader), so an interrupted flash can be repeated over the cable, but **you use this at your own risk**.

---

## What is in this branch

| | |
|---|---|
| 📻 **Receive only** | No talk button action, no transmit path, no power setting, no TX tone or DCS, no 1750 Hz, roger, MDC ID, VOX, busy lock or tail cut. The radio chip TX registers are never armed. |
| 🔍 **Scanning** | SCAN is fixed in the dock. **15 scan banks** replace zones: each channel can be in one bank (channel menu → Its bank, or the Bank column on the website); Settings → Banks names the 15 banks (up to 8 characters, typed on the keys) and turns them on/off (none on scans all channels), the scan visits only the selected banks, the home screen top band is black and shows the 15 bank numbers (white for banks on, dim for banks off; hidden in FM radio), and the selected banks' names (or numbers for unnamed banks) show in white under the SCANNING word while a channel scan runs, with no badge. Top knob → Banks steps through single banks. On the fork's [My Radio](https://rockislander.github.io/wavex-uv32S/radio.html) Channels tab, the **Scan banks** card turns banks on/off, names the banks (up to 8 letters), edits which channels are in each bank, and sends or reads the bank names and the bank selection over the link. Also scan all, or by group (All, Ham, GMRS, Air, Other), priority channel, skip list, scan delay (Off, 1–5 s), resume modes (Normal, Carrier, Time), scan speed (Settings → Speed: Normal keeps the 8 ms look and dwell; Fast uses a 4 ms look, keeps the same settle, Delay, tone and hang time, and passes empty channels a little faster), temporary lockout during a channel scan (P1 until power off; Settings → Skips clears it), back-to-skip during a scan, lighter scan hops (Normal keeps its dwell and look timing), scan speed readout in TOOLS → Diagnostics (hops/s and main-loop pass time), weather alert watch, counter, Close Call (`CLOSE` app: stops on a nearby signal, keeps an 8-hit list), range scan, spectrum scope. |
| 📡 **Repeaters and satellites** | REPEAT lists the nearest repeaters by GPS and tunes offset and tone. SAT counts down to passes, points you and follows Doppler on the downlink. |
| 📍 **Home coordinates** | While the GPS has a fix, the bottom of the home screen shows the current latitude and longitude under the speed, heading and time line. |
| 🎚 **Squelch and tones** | Factory or Classic squelch, CTCSS and DCS receive (declared channel tone or Ch squelch), auto tone / auto DCS readout, tail cut, Caller ID (MDC1200) or DTMF decode on the home screen. |
| 📻 **FM broadcast** | FM radio with FM watch (pauses when someone talks on the other side), saved station names and presets from My Radio (up to 64, with Force mono; the top knob steps through saved stations; hold the top side key to save or remove the tuned station on the radio, with the RDS name as the default name), the station name in larger text at the top (the bank numbers are hidden in FM radio), stereo or mono pill, RDS station name, programme type and radio text in the medium font below the signal meter (status and blocks read twice, station-ID lock, two complete matching passes for the name and text, IEC 62106-4 G0 table; the last radio text stays until the next full text, kept dimmed through FM watch), signal bars with a red audio bar that follows the FM signal level. |
| 🧰 **Apps and tools** | Dock: RADIO, SCAN, GPS, SETUP. Apps: SCOPE, REPEAT, SAT, FM, DUAL, COMPASS, RANGE, COUNTER, CLOSE, CLOCK, TOOLS (Heard log, Diagnostics, Morse practice, Antenna test, Registers, Website link). Weather alert, squelch, tones, saver and Bluetooth are in SETUP. |
| 📟 **Optional pager** | Build with `WX_PAGER=1` to add the POCSAG pager receive app (numeric and alpha pages). It adds about 4 KB. |
| 🔵 **Bluetooth and website** | Live status and S-meter, remote keypad, channels (up to 1000, with scan banks), FM radio stations, repeaters, satellite passes, Studio, firmware updates over Bluetooth. Text messaging is removed from the Link app. |
| 🎨 **Studio** | Your own start-up picture, colours, start-up tune and side-button jobs. |

**Full details and the scanner audit:** [docs/SCANNER.md](docs/SCANNER.md). User guide for this build: [docs/GUIDE.md](docs/GUIDE.md). Upstream feature notes (main firmware): [docs/FEATURES.md](docs/FEATURES.md).

## Flash it

> **Use this fork's pages, not wavexradio.com/flash or wavexradio.com/link.** The main WaveX pages load the main build, which can transmit.

The fork's pages are published on GitHub Pages:
- [Flasher](https://rockislander.github.io/wavex-uv32S/) (`index.html`)
- [UV-32 Link](https://rockislander.github.io/wavex-uv32S/link.html) (`link.html`)
- [My Radio](https://rockislander.github.io/wavex-uv32S/radio.html) (`radio.html`)
- [wave-s32 test build flasher](https://rockislander.github.io/wavex-uv32S/wave-s32/) (`wave-s32/index.html`, `wave-s32/cps/`)

The hosted `wave-s32/` copy is made from the `wave-s32` branch. After a `wave-s32` change, run:

```sh
python3 scripts/sync_wave_s32.py            # copy the runtime files into wave-s32/
python3 scripts/sync_wave_s32.py --check    # fail if wave-s32/ differs
```

CI runs the check on pushes and pull requests for `wavex_scanner`, and once a day.

You need: a UV-32, its USB programming cable (Kenwood-style two-pin, CH340), and **Chrome or Edge on a computer**.

1. Close CHIRP if it is open, plug in the cable and turn the radio on.
2. Open the [fork flasher](https://rockislander.github.io/wavex-uv32S/) in Chrome or Edge (or `index.html` in this repo).
3. Tick the box under the warning, click **Start** and pick **USB-SERIAL CH340**. The page puts the radio in update mode by itself.
4. When the radio shows a frequency, click **Done** and unplug the cable.
5. Optional: pick a CHIRP export (.csv) on the page to replace the built-in channel list (up to 118 channels; power is ignored).

**Already on WaveX 6.3 or newer?** Open the [fork UV-32 Link page](https://rockislander.github.io/wavex-uv32S/link.html) in Chrome or Edge, connect over Bluetooth, go to **Update** and choose the new `index.html` or `firmware/wavex-uv32-10.4scan.bin`.

## Keys at a glance

| Key | Home screen |
|---|---|
| 0–9 | type a frequency (VFO) or channel number |
| ▲ / ▼ | next / previous channel or step |
| **\*** | switch side A ⇄ B · **hold \*** lock the keys |
| **#** | scan on/off · **hold #** repeater offset · during channel scan: **Back** skips from now on, **P1** locks out until power off |
| P1 / P2 | squelch down / up (P1 during a channel scan locks that channel out) · **hold P2** monitor |
| **hold Back** | reverse: listen on the repeater's input |
| OK | apps |
| Top side button (first under the talk button) | channels ⇄ VFO · **hold** the channel menu |
| Lower side button | FM broadcast on/off |
| Talk button | does nothing in this build |

## Build from source

```sh
# Debian/Ubuntu: clang lld llvm (Ubuntu 24.04 ships clang 18)
cd src
python3 gen_chans.py                 # only if you edited channels.csv
sh build.sh                          # -> wavex-uv32.bin; updates ../index.html
python3 update_page.py --check       # checks ../index.html matches the built image
WX_PAGER=1 sh build.sh               # optional POCSAG variant; run sh build.sh again to restore the default image
```

`build.sh` writes the image, its version text and the saved-firmware file name into `../index.html` (`PROGRAMS.scan`). `update_page.py --check` fails if the page and the image differ; CI runs it on every push. CI also fails if `src/wavex-uv32.bin` differs from `firmware/wavex-uv32-10.4scan.bin`. `build.sh` fails if `fw.elf` links `__aeabi_uidiv` or `__aeabi_uidivmod`. The build is plain C, no libraries, no hardware divide (Cortex-M0), `clang -Oz`, linked at `0x08001000` behind the factory loader. The image is about 106.3 KB (13.7 KB free of the 120 KB flash budget; 110.2 KB with the pager app).

## Tests

```sh
cc -Wall -Wextra -Werror tests/test_pocsag_rx.c -o /tmp/test-pocsag && /tmp/test-pocsag
```

## Status

- Receive-only firmware. The scanner firmware has had a first radio test (bank scanning with Normal and Fast; the receive path is inherited from the main WaveX firmware). The remaining on-radio checks are in the checklist in [docs/SCANNER.md](docs/SCANNER.md) (latest 10.4scan build).
- The scanner branch drops the main firmware's transmit, TEXT, DTMF app, TTS, VOX and related settings. Older settings records load safely (removed fields are ignored).

## Legal and safety

- This firmware does not transmit. It only receives.
- Changing the firmware of a radio may affect its equipment certification. That is your call; know your rules.
- Listening to some services may be restricted in your country. Check your local rules.
- No warranty. Not affiliated with or endorsed by Baofeng. Free software under GPL-3.0.
