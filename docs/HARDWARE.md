# Baofeng UV-32 hardware notes

> On `wavex_scanner` the transmit code is removed; microphone/VOX and power amplifier set-up are not used. See [SCANNER.md](SCANNER.md).

What WaveX knows about the radio, found by reading what the factory program does and confirming it on a real radio. Corrections welcome.

## Processor and memory

- **MCU:** FMD FT32F072-family, ARM Cortex-M0 at 96 MHz (8 MHz HSI × 12). No hardware divide. STM32F0-style peripherals.
- **Flash:** 128 KB at `0x08000000`, 1 KB pages. Read-out protection is on (no debugger read), first 4 KB write-protected.
- **RAM:** at least 16 KB from `0x20000000`.

| Flash | Use |
|---|---|
| `0x08000000`–`0x08000FFF` | Factory update loader. **Never written by WaveX.** |
| `0x08001000`–`0x0801EFFF` | Program (120 KB max) |
| `0x0801F400` | WaveX: typed repeater offsets |
| `0x0801F800` | WaveX 4VFO state (`wavex_scanner`, first version): 32 append-only records of 16 half-words, magic `0x3456` in `w[0]`, active/watch/display/version in `w[1]` (version bits 5-7: 3 in 10.4scan6, 1 and 2 accepted from 10.4scan4 and 10.4scan5), four 28-bit frequencies in 10 Hz units in `w[2..9]`, checksum `(sum w[0..14]) ^ 0xA5A5` in `w[15]`; the page is erased when all 32 records are used. Replaces the old GPS waypoint use on this branch; an older scanner-build `4F46` word there is ignored, the first 4VFO save writes the next blank slot (slot 1), and the old word stays until the page is erased |
| `0x0801FC00` | WaveX: settings (32 records of 16 half-words, wear-levelled) |

| RAM | Use |
|---|---|
| `0x20000000`–`0x20000FFF` | WaveX variables (includes the 1 KB FM radio station list, 10.4scan) |
| `0x20001000`–`0x2000100F` | Loader's interrupt jump table (tick, cable UART, GPS UART) |
| below `0x20002000` | WaveX stack (grows down) |
| `0x20002000`–`0x200037FF` | Channel keys and block cache, record buffers for the memory chip, link and page buffers; the Bluetooth update routine while updating |
| `0x20003800`–`0x20003FFF` | Optional POCSAG pager build: pager state (2 KB at most) |

## Update loader (the "flash" protocol)

- USART1 on PA9 (TX) / PA10 (RX), 115200 8N1, through the programming cable.
- Frames: `AA cmd arg lenHi lenLo data… crcHi crcLo EF`, CRC-16/XMODEM over `cmd…data`.
- For ~250 ms after every reset it listens for `AA 42 00 00 00 83 F4 EF` (enter update mode). No buttons needed.
- `01` greeting → `04` [block count] → `03` block n with exactly 1024 bytes, in order → `45` finish (restarts).
- Status bytes: `06` ok, `E1` bad frame, `E2` out of order, `E3` write failed, `E5` not now.
- Blocks are stored at `0x08001000 + n×1024`. Blocks 0, 1 and the last two are sent plain; in between, block n%3 == 1 is XORed with `KDHT` and n%3 == 2 with `RBGI` (bytes `00`, `FF`, the key byte and key^`FF` are left as they are).
- The loader starts the program only if the first word (initial stack pointer) looks like a RAM address: `(word & 0x2FFE0000) == 0x20000000`.

## Memory chip

- A second flash chip (SPI NOR) on SPI1: PA5 clock, PA6 MISO, PA7 MOSI, PA8 select (low = selected), mode 3. 2 MB on the radio this was worked out on (ID `C4 60 15`); TOOLS → Radio check and [wavexradio.com/radio](https://wavexradio.com/radio) report the ID.
- What the factory keeps there, from one radio's backup (other production runs may differ): settings, channels and calibration below `0x010000` (calibration records at `0xA020`, the crystal trim byte at `0xF216`), fonts and voice data between `0x020000` and `0x0EF000`, the boot picture (240 × 320, RGB565) at `0x100000`, the voice table at `0x130000`.
- **Crystal trim (8.4):** the byte at `0xF216` (0–16, 8 = none, 0.5 ppm a step) is applied to every frequency WaveX writes, as the factory program does.
- **Channel list (8.4):** from `0x1F0000`. A 16-byte head (`CHXB`, the channel count as a 32-bit little-endian number, 8 spare bytes), then one 28-byte record per channel: the `Chan` structure in [`src/chans.h`](../src/chans.h) (frequency in 10 Hz units, offset, number, DCS code, tone index, flags, 12-byte name, and from 8.5 a zone byte (10.4scan: scan bank 1-15) and a mode/power byte). A valid head with 1–1000 channels makes this list replace the one built into the program. A record whose frequency is 0 is an empty place.
- **Heard log (8.1):** `0x170000`–`0x17FFFF`, 4096 entries of 16 bytes (sequence number, seconds open, frequency, UTC time, signal strength); the oldest 4 KB sector is wiped when the log comes round to it.
- The chip is kept in deep power-down and woken only for a read or a write: left awake, it stops the radio's power switch from working.

### What WaveX keeps in the chip (8.5)

Everything WaveX writes is in `0x170000`–`0x1FFFFF`, which was empty on the radio this was worked out on. Numbers are little-endian unless said otherwise.

| Address | What |
|---|---|
| `0x170000` | Heard log (64 KB) |
| `0x180000` | Start-up picture: 240 × 320 dots, 2 bytes each (RGB565, high byte first), row by row, no head: 153,600 bytes |
| `0x1A6000` | Studio block (218 bytes, below) |
| `0x1A8000` | Satellites and passes: head `SAXB`, when it was made (32-bit Unix time), number of passes (16-bit), number of satellites (16-bit), 4 spare; 16 satellite records of 24 bytes (name[8], downlink and uplink in 10 Hz units, tone index, 7 spare); from byte 400 one 36-byte record per pass (start as Unix time, seconds long, satellite, highest elevation, then 9 points along the pass: direction halved, elevation, and range rate in units of 60 m/s as a signed byte), 890 at most |
| `0x1B0000` | Repeaters: head `RPXB`, count (32-bit), 8 spare; 24-byte records sorted by frequency (frequency and offset in 10 Hz units, latitude and longitude in 1/10000 minute of arc, tone index, flags, name[6]), 4000 at most |
| `0x1C8000` | FM radio stations (10.4scan): head `FMXB`, count (32-bit), 8 spare; 16-byte records: frequency in 100 kHz steps (16-bit, 875–1080 = 87.5–108.0 MHz), flags (bit 0 = force mono), 1 spare, name[12] (printable ASCII, zero padded); 64 at most. Written by the radio itself on an on-radio save or remove (`fmx_store()`, same spare sector and journal note as the channel list) and by My Radio through the link |
| `0x1EE000` | Spare sector for changing the channel list or the FM station list on the radio |
| `0x1EF000` | Note for that change: `JRNL` and the address of the sector being replaced |
| `0x1F0000` | Channel list (above), 1000 channels at most |
| `0x1F8000` | Old zone names (`WXZN`, 15 names of 12 bytes): not used by the scanner firmware, where scan banks replace zones; the bank selection is in offsets page word 259 and the bank names (up to 8 characters each) in words 260-319 |

**Studio block** at `0x1A6000`: `WXST`; [4] version 1; [5] flags (1 own colours, 2 start-up picture, 4 call sign or second line); [6] ID reminder in minutes; [7], [8], [9] number of notes in the start-up tune (16 at most), roger beep (8) and message chime (8); [10]–[13] what the side buttons do (lower pressed, top pressed, lower held, top held; 0 = as always, below `0x40` an app, `0x80` lock, `0x81` reverse, `0x82` offset, `0x83` monitor, `0x84` next zone, `0x85` channel menu); `0x10` 18 colours (RGB565): background, top bar, cards, text, dim text, highlights, green, red, cyan, blue, yellow, empty meter, orange, purple, groups, top band, chosen row, accent; `0x34` call sign [12]; `0x40` second line [24]; `0x58` tune, `0x98` roger, `0xB8` chime, each note a frequency in Hz and a length in ms (16-bit each; 0 Hz is a pause); `0xD8` CRC-16/XMODEM of bytes 0 to `0xD7`. Colours whose text is about as bright as the background are not used.

**Changing the channel list on the radio** rewrites one 4 KB sector at a time: the new sector is built in the spare one, the note is written, the real sector is wiped and filled from the spare, the note is wiped. A note found at start-up means the power went in the middle: the copy is done again.

### The link with the website (8.4: TOOLS → Load channels; 8.5: by itself)

- 115200 8N1 on the programming cable, or the same frames over Bluetooth (8.5). A frame is `5A A5`, a command letter, a 3-byte address, a 2-byte length, the data, and CRC-16/XMODEM over command…data; address, length and CRC are sent high byte first.
- **Opening it (8.5):** on the cable, a run of at least 24 `FF` bytes makes a radio that is on its home screen (not transmitting, no Bluetooth link) open the link by itself; it closes again after about four seconds without a frame. TOOLS → Website link opens it by hand. Over Bluetooth, the command `L` opens it (see [BLUETOOTH.md](BLUETOOTH.md)). On 8.4 it is TOOLS → Load channels.
- `H` hello: answers `06`, the chip's three ID bytes and its status byte.
- `V` version (8.5): answers `06`, then 8, 5, what the build can do (bit 0 read, bit 1 Studio, bit 2 scan banks on/off over the link, bit 3 scan bank names over the link, bit 4 FM radio channels over the link; bits 2–4 are on the latest 10.4scan), the number of channels (16-bit, low byte first) and 2 spare bytes. The scanner build answers 9.0 with caps 31. 8.4 answers `15 F`.
- `R` read (8.5): the data is the count (2 bytes, high byte first, 1 to 256). An address below `200000` reads the memory chip; `801000`–`81FFFF` reads the program and its saved pages. Answer: `06`, the bytes, their CRC-16 (high byte first).
- `E` erases the 4 KB sector at the address. `W` writes up to 256 bytes inside one 256-byte page; the radio reads them back and compares.
- `B` scan banks (10.4scan): data 2 bytes, low byte first; bit 0 = Bank 1, 0 = all channels. Sets the scan bank mask at once and saves it in the offsets page word 259 (`0x0801F606`); `R` at `81F606` with count 2 reads it back when word 511 at `81F7FE` holds the page magic `4F46` (otherwise the radio scans all channels). The 15 bank names (up to 8 characters each, zero padded) are in words 260-319 (4 words a bank, low byte first).
- `N` scan bank names (latest 10.4scan): data 120 bytes, 15 names of 8 characters, Bank 1 first, zero padded printable ASCII. Each name loses leading and trailing spaces; one page write saves words 260-319. `R` at `81F608` with count 120 (bytes, 60 half-words) reads them back when the page magic at `81F7FE` holds `4F46` (otherwise there are no names). The names are also edited on the radio in Settings > Banks and read straight from flash.
- `T` (8.5): choose the colour theme, data one byte 0 to 5 (5 = Studio).
- `Q` finishes. The radio restarts if anything was changed (8.4: it takes up the new list and leaves the loader).
- Answers: `06` done, or `15` and a reason: `C` bad CRC, `A` address not allowed, `T` the chip did not finish in time, `V` the read-back differs, `F` unknown command.
- **What can be written:** 8.5 allows `E` and `W` only in `0x180000`–`0x1FFFFF` (8.4: only the channel list). The factory's data, the Heard log and the program cannot be written through the link.
- The website writes a block's head last, so a transfer that stops half-way leaves no valid block. Before its first write to an area it reads the area's first bytes and asks before overwriting anything that is neither empty nor WaveX's own.

## Screen

- 240 × 320 portrait, ST7789-type controller, 8-bit parallel bus.
- D0–D7 = PB8–PB15, CS = PC10, D/C = PC11, WR = PC12, RESET = PF6, backlight = PA4 (high = on). RGB565.

## Keys

- Columns PB2–PB5 (inputs, pull-ups, low = pressed); rows PB12–PB15 driven low one at a time (shared with the screen bus).
- OK and Back connect a column straight to ground (PB3, PB2).
- Talk button: PA10 low (shared with the cable's serial receive line: needs ~48 ms of low before it counts).
- Side buttons: PD2 (upper), PF7 (lower). Knob: PC8 / PC9.

## Radio

- Radio chip register-compatible with the Beken BK4819 family, on a 3-wire bus: PC13 clock, PC14 data, PC15 select.
- PC0 / PC3 receive paths, PC1 UHF / PC2 VHF transmit paths, PC4 speaker amplifier, PC6 red transmit lamp, PC7 receive lamp.
- Useful registers: `0x30` power/mode, `0x38`/`0x39` frequency (10 Hz units), `0x43` receive filter (`0x3028` wide, `0x4048` narrow), `0x47` audio, `0x67` signal strength (the meter shows value/2 − 160 as dBm; from 9.5s it subtracts a calibration offset, so the noise floor reads about S3–S5; from 9.6s Settings → S-meter sets that offset from 0 to 60 dB (default 42 dB); not calibrated against a signal generator), `0x68` measured CTCSS (bit 15 clear = found, low 13 bits ≈ Hz × 20.65), `0x6F` AF Tx/Rx input amplitude in dB (read only, bits 6:0; the 10.3s voice audio overlay reads it while receive audio is open, with a 40–100 dB scale not yet calibrated on a radio), `0x0C` status, `0x36` PA bias/gain.

## Squelch, the way the factory program does it

- The chip makes its own decision: bit 1 of register `0x0C` is set while a signal passes three tests at once. Strength (`0x67`) against `0x78` (open threshold in the high byte, close in the low byte), noise (`0x65`, low 7 bits) against `0x4F` (close threshold in the high byte, open in the low byte), and crackle (`0x63`) against `0x4D` / `0x4E`.
- The factory program sets `0x78` for every frequency: open = `0x73` + squelch level − a band correction, close = open − 1. Corrections: 10 on 136–150 MHz, 8 on 150–155, 6 on 155–165, 4 on 165–170, 2 on 170–180, 30 on 400–450, 28 on 450–460, 26 on 460–470, 25 above 470. Below 130 MHz it is fixed at `0x726F`.
- `0x4F` is `0x2827` on 130–180 MHz, `0x2928` from 400 MHz and `0x2F2E` elsewhere. `0x4D` / `0x4E` stay at `0xA015` / `0x5C10`.
- The factory program opens after 5 positive looks in a row and closes after 10 negative ones. WaveX's Factory squelch type uses the same registers and decision, with 3 looks to open and 6 to close; the Classic type compares `0x67` with 78 + 12 × level and ignores the chip's decision.
- Readings from one radio, for scale: an empty channel on 462 MHz gave strength 111, noise 45, crackle 48 (closed); a strong station on 162 MHz gave 178, 33, 3 (open). The values above were read out on one radio and may include its calibration.

## FM broadcast

- Separate RDA5807-compatible FM chip on a 2-wire bus, PF4 data / PF5 clock, device byte `0x60` (`0x22` if `0x60` does not answer).
- PA13 selects the audio: low = FM chip, high = radio chip.
- Register `0x02` bit 13 (`0x2000`, `MONO`) forces mono; a saved station with "Force mono" sets it (10.4scan).
- Register `0x0A` bit 10 (`ST`) shows a stereo pilot; the FM screen uses it for the live `ST` / `MONO` pill.
- RDS/RBDS is enabled from 9.7s by register `0x02` bit 3 (`RDS_EN`, `0x0008`). `0x0A` bit 15 is `RDSR` (group ready); `0x0B` bits 3:2 / 1:0 are `BLERA` / `BLERB` and bit 4 is `ABCD_E`; `0x0C`–`0x0F` hold blocks A–D. The firmware polls about every 15 ms while a station plays: it reads a group when `RDSR` is set and the blocks changed (or `RDSR` went low in between, because some chips keep it high), reads the status register `0x0B` before and after reading the four blocks twice, and uses the group only when the status is the same and both block reads agree (the chip can change them during a read, which mixed PS with radio text). Groups with `ABCD_E`, `BLERA` 3 or any `BLERB` error are dropped; the datasheet gives BLERA/BLERB for blocks A and B only and lists them as available in RDS verbose mode (no enable bit is documented, so on a chip that does not report them they read 0), and blocks C and D have no error flag. A version B group must repeat the PI in block C. Block A (PI) locks the text to one station: 3 equal ones after a tune, and a different one must come 12 times in a row (about 1 s) before the station changes and the text clears. `fm_tune()` switches `RDS_EN` off and on to clear a stale group or bad lock. Groups 0A/0B carry the station name (PS, built in `rds_ps_a` and shown only after two complete matching passes of the four pairs) and 2A/2B the radio text: RT is collected in `rds_rt_n` (bit 7 = received) and replaces `rds_rt` only after two complete matching passes (every place up to the CR, or 32 places for 2B / 64 for 2A with no CR), so a changed character restarts the check and the last text stays while the next one is built; block B bits 9:5 give the programme type (PTY). From 10.4scan PS and PTY show below the signal meter in the medium font (PTY small at the right only), with radio text below (18 characters at a time, scrolling when longer); in 2VFO the FM meter moves up to row 140 so both lines fit. `rds_char()` maps the RDS basic set G0 (IEC 62106-4:2018 Table 4) to the font: accented and special Latin letters fold to base ASCII, 0x5E/0x7E become `-`, 0x24 and symbols without an ASCII form become spaces, and `¹²³`, `±`, `µ`, `¿`, `÷`, `°`, `ª`/`º` use `123`, `+`, `u`, `?`, `/`, `o`, `a`/`o`; radio text ends at 0x0D (a line feed shows as a space). After about 10 s with no valid group the text clears. Through FM watch the last PS, PTY and radio text stay in `rds_ps` / `rds_rt` and draw dimmed; `fm_retune()` tunes the chip again without `rds_reset()`, so the text returns with the music. The voice meter keeps the FM slots: 2VFO tick-only compact meter at row 140, 1VFO S labels at row 186 and no dBm labels. The radio saves or removes a station itself from the FM STATION page (hold the top side key in FM radio): the name defaults to the RDS station name (else `FM xx.x`), is editable with the keys, and the updated list is written back to the same `FMXB` block with `fmx_store()`; a saved station is removed after two OK presses.
- The FM chip has no audio-level register. From 10.4scan the red bar through the middle of the FM signal meter follows the FM signal level (it is not a sound reading).

## GPS

- Power: PB0 low = on. USART2 PA2/PA3, 9600 baud NMEA.

## Bluetooth

- BLE serial module. Power PC5 high = on. UART PB6/PB7 (AF0), 9600 baud. Link pin PA14 high when connected.
- Service `FFE0`, data characteristic `FFE1`. See [BLUETOOTH.md](BLUETOOTH.md).

## Battery

- ADC channel 1 (PA1).
