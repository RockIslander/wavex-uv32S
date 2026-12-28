# WaveX CPS — offline copy (wave-s32)

This folder is a self-contained copy of the [WaveX CPS](https://wavexradio.com/uv32/cps/) with all assets and data kept on disk. It runs without an internet connection. It has the same pages as the online CPS and adds offline firmware flashing for this branch.

## Start

Open `cps/index.html` in **Chrome or Edge on a computer**. For the most reliable storage, Bluetooth and serial access, run the small local server instead:

```sh
python3 cps/serve.py
```

It opens `http://127.0.0.1:8765/cps/`. The server only listens on localhost and needs no internet. It serves this repository folder so links to `../index.html` (branch flasher), `../link.html` and `../chirp/wavex_uv32.py` work. Press Ctrl+C to stop it.

## What is included

| Page | What it does |
|---|---|
| Radio | Read the radio, see its firmware and memory chip, read/write over cable or Bluetooth. |
| Codeplug | Channels (up to 1,000) and 15 zones; add, edit, sort, find and fix problems; import/export CHIRP CSV and WaveX project files. |
| Repeaters | Bundled HearHam snapshot (14,140 entries, 2026-12-28); nearest repeaters by your position; add to channels or put up to 4,000 in the radio list; import your own CSV or ZIP. |
| Satellites | Bundled CelesTrak orbit data for 11 satellites; work out passes for your position; add to the radio table; paste other TLEs; import a CSV. |
| Studio | Start-up picture, colours, call sign, side keys, sounds, and a live preview that runs the wave-s32 9.4 firmware from this branch in the browser. |
| Write | Shows the differences, keeps a copy of what the radio had, writes, checks and restarts the radio. |
| Backups & undo | Undo/redo, kept copies before writes, restore, save/load a full backup, project files. |
| Live | Heard log read/save, local Bluetooth link page (`../link.html`). |
| Firmware | Flash WaveX from the bundled git catalog or from a downloaded `.bin` / `.html` file. |
| Guide / CHIRP | Offline instructions, local CHIRP driver link (`../chirp/wavex_uv32.py`). |

Some optional links (radio check, AMSAT status, CHIRP download) and the ZIP code lookup are web features. Everything else works offline. Repeater and satellite lookups use the bundled snapshots first; the network is only tried when data is missing.

## Firmware flashing

The **Firmware** page has three steps:

1. **Firmware from this git branch** — every image in `firmware/` on `wave-s32` (18 images, default `wavex-uv32-9.4.bin`). Each is checked against the bundled catalog (length, CRC16, SHA-256) and for UV-32 stack/entry/version before it is sent.
2. **Downloaded firmware** — choose a WaveX `.html` flasher page or a `.bin`. An `.html` page carries the firmware's length, CRC and SHA-256, and these are checked before flashing. A raw `.bin` has no checksum inside; it is checked for the UV-32 header, version and size only. For exact verification, use a git image or an `.html` flasher file.
3. **Flash over cable** — uses Web Serial (Chrome or Edge), 115200 baud. The update loader is never written, so a failed flash can be repeated. After writing, the page waits for the radio to report its restart; if it does not, it shows a warning instead of claiming success. Bluetooth firmware updates are on the local `../link.html` page.

## Rebuild the bundled data

After changing firmware in `firmware/`, run from the repository root:

```sh
python3 cps/tools/build_offline.py
```

This rebuilds `cps/data/firmware-data.js` (all branch firmware images) and `cps/emu/fw.js` (the current branch firmware for the Studio preview). The repeater snapshot (`cps/data/repeaters-data.js`, from HearHam) and orbit snapshot (`cps/data/tle-data.js`, from CelesTrak GP data) are dated snapshots and are edited only when refreshed.

## Files

- `index.html` — entry page (local scripts only, no external fonts).
- `flash.js` — firmware validation, `.bin`/`.html` parsing, and cable loader.
- `app.js`, `core.js`, `link.js`, `lists.js`, `style.css` — CPS UI, data model, serial/Bluetooth link, list formats and styles.
- `data/` — firmware, repeater and TLE snapshots.
- `emu/` — Studio emulator and branch firmware for the live preview.
- `tools/build_offline.py` — regenerates firmware data and emulator firmware.
- `serve.py` — local-only web server launcher.

The CPS and emulator come from the WaveX project and are GPL-3.0. The firmware images are from this branch.
