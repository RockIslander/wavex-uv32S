# WaveX UV-32 — review for a faster scan and a Bluetooth speaker mic

Analysis of `uv32-wavex/wavex-uv32` at commit `678ec87` (firmware 9.0, `src/main.c`, 12,128 lines).
The radio in this review is the **4819 version**: the receiver chip answers register 0 with `0x4819`
(`rf_start()`, `main.c:1548`). On that radio `cp4819 = 1` unless Settings → Chip is set to `4829`.
Keep it on **Auto**.

Status: the scan changes S1, S2, S3 and S5 below are now applied in `src/main.c` (see `git diff`);
the rest are still proposals. All line numbers are from the commit above, before the change.
A review of the applied changes found four faults; they are fixed (see Part 6).

---

## Part 1 — How the scan works today

The scan is not its own loop. It is a state machine inside `listen()` (`main.c:11301`), which the main
loop calls only once every ten passes:

| Step | Where | Time |
|---|---|---|
| Main loop pass | `delay_ms(2)` at `main.c:11718` | about 2–2.5 ms |
| `listen()` gate | `if (++sub >= 10u)`, `main.c:12042` | one look every ~22 ms |
| Tune | `move()` → `retune()` → `rf_tune()`, `main.c:2790`, `2651` | ~25 register writes ≈ 3–4 ms |
| Redraw | `retune()` calls `draw_freq()`, `draw_name()`, `draw_info()`; `move()` adds `draw_status()` | ~4–5 ms |
| Dwell | `scan_wait = sq_fac ? 4 : 3` looks, `main.c:11468` | ~88–110 ms |
| Open test | `opn = scanning ? 2u : 3u`, `main.c:11335` | 2 looks in a row |

So one channel costs about **95–110 ms**, or **9–10 channels a second**. A full 1000-channel list needs
about 100 s per pass. A 243-channel list (tested on 8.4, per the README) would need about 25 s at
that rate; the README does not give a time.

Three costs are avoidable:

1. **The dwell is measured in looks, and a look is a slow tick.** Every channel waits 3–4 × 22 ms,
   even when the RSSI is already readable after 8 ms. The firmware itself trusts 8 ms per frequency in
   the spectrum sweep (`spec_step()`, `main.c:3205`, one bar every 8 ms) and in the weather alert
   (`wx_step()`: "40 ms for the reading to settle").
2. **Every hop writes the whole receive set-up.** `rf_tune()` rewrites audio level, filter, tone
   registers, DTMF detector, RX path and more. Only the frequency, the band words and (when the band
   changes) the squelch threshold change during a scan. `rf_hop()` (`main.c:3153`) already does the
   short version for the sweep.
3. **Every hop paints the screen.** `draw_freq()` alone fills 214 × 40 pixels = 17 KB over the 8-bit
   parallel bus. Nobody reads the frequency while it is hopping.

A fourth cost only appears with a list in the memory chip: `chp()` (`main.c:10327`) reads 448 bytes from
the SPI flash on a cache miss, and `scan_pass()` / `ch_hide()` / `sk_get()` each ask for channel records
again on every candidate.

---

## Part 2 — Revisions for a faster scan

Ordered by gain per effort. S1–S3 are the core.

### S1. Give the scan its own tick

Add a scan-only step and call it every main-loop pass, not every tenth one. Keep `listen()` for the
normal receiver.

```c
/* new, beside listen() */
static uint32_t sc_ms;
static void scan_step(void)
{
    if (++sc_ms < 8u)                 /* PLL + RSSI settle: the sweep uses 8 ms */
        return;
    sc_ms = 0;
    if (sq_seen(rf_read(0x67) & 0x1FFu)) {     /* plain channels: reading alone */
        scan_hold_ms = 2000;                   /* 2 s listen after the signal */
        return;
    }
    bump(1);
    rf_scan_tune(CH(ch).f);
}
```

In the main loop, inside `else if (mode != M_FM && !txing)` and before the `sub` gate:

```c
if (scanning && in_menu == SCR_HOME) {
    scan_step();
    continue;                        /* the scan does not need the app ticks */
}
```

A hop then costs ~8 ms (settle) + ~1 ms (fast tune) ≈ **10 ms**, or 80–100 channels a second in the
best case. Count on 20–25 ms and 40–50 channels a second in practice, because the 0x0C bit and the
screen update are not free.

**Risk:** the loop counters are written in looks, not milliseconds. If the look rate changes, these
must be rescaled or converted to milliseconds:

| Counter | Now | Meaning at ~22 ms/look |
|---|---|---|
| `scan_hold` (`main.c:11446`) | 150 looks | 3 s |
| `scan_wait` (`main.c:11468`) | 3–4 looks | 70–90 ms |
| `dw_cnt`, `dw_hold` (dual watch) | 15/150 | 0.3 s / 3 s |
| `PS_IDLE` (battery saver) | 500 looks | 10 s |

Use one millisecond counter (a `volatile uint32_t ms` incremented by SysTick) for all of them. Do not
just divide the numbers.

### S2. Fast tune for a hop

```c
static uint32_t sc_thr;                                  /* open threshold last written */
static void rf_scan_tune(uint32_t f)
{
    uint32_t th;
    rf_write(0x30, 0x0000);
    rf_freq(f);                                          /* 0x38/0x39, plus 0x1A/0x40 on a band change */
    rf_write(0x30, 0xBFF1u);
    R32(GPIOC + BRR) = RX_A | RX_B | TX_A | TX_B;
    R32(GPIOC + BSRR) = f < 30000000u ? RX_A : RX_B;
    th = sq_fth(f, 0, 0);
    if (th != sc_thr) {                                  /* only when the band or the level changes */
        sc_thr = th;
        sq_set(f);
    }
}
```

This removes about 15 register writes per hop (~1.5–2 ms). `rf_freq()` already caches the 4819 band
words in `rf_band`, so the two extra writes happen only when the scan crosses a band.

Stopping the scan still calls `retune()`, so the tone registers, filter and audio words are correct on
the channel where the scan stops.

### S3. Build the scan list once

At scan start, walk the channels once and set one bit per channel that the scan may stop on. 1000 bits
= 125 bytes. A free area exists at `0x20003600`–`0x200037FF` (the keys and cache end at `0x200035E0`).

```c
static uint8_t sc_ok[125];
static void scan_list_build(void)
{
    for (uint32_t i = 0; i < NCHAN; i++)
        if (!ch_hide(i) && !scan_pass(i))
            sc_ok[i >> 3] |= (uint8_t)(1u << (i & 7u));
        else
            sc_ok[i >> 3] &= (uint8_t)~(1u << (i & 7u));
}
```

`bump()` then tests one bit instead of calling `ch_hide()` + `scan_pass()` + `sk_get()` + two channel
record reads per candidate. The list also gives the scan a known length, so the display can show
"12 / 243".

Rebuild the list when the scan starts, when the zone changes, and when Back marks a skip. Do not rebuild
it on every hop.

### S4. Sort the scan list by frequency (4819 only)

On the 4819, `rf_freq()` writes the band words `0x1A` and `0x40` when the band changes. A list in
channel order can cross 2 m and 70 cm on every other hop. A list sorted by frequency crosses a band
about three times per pass and saves two writes plus settling each time. Keep the channel number for
the display; sort only the index list.

### S5. Do not paint the home screen per hop

Replace `move(1)` in the scan branch with `bump(1)` + `rf_scan_tune()`. Paint at most five times a
second: the SCAN pill is already on the status line, and the user needs the channel name, not the
frequency. A small dedicated line "SCAN 462.5625  CH 12" is enough. Redraw the full home screen when
the scan stops.

Expected saving: 4–5 ms per hop.

### S6. Two-stage open test

For plain FM channels, one look at `0x0C` bit 1 after the 8 ms settle is enough. Only when the channel
has a CTCSS tone or DCS code (the 9.0 scan already gives it 0.4 s) should the scan wait for the tone
bit. This keeps the scan from stopping on a noise spike and still keeps 9.0c's code handling.

```c
if (car && !need)            /* no tone: 2 of 2 looks is enough */
    ...
else if (car)                /* tone or code: the 9.0 dwell */
    ...
```

### S7. Cache the squelch number

`listen()` calls `sq_look(f)` on every look (`main.c:11333`), and `sq_fth()` does a software divide
(`udiv`, 32 shifts) plus a table walk each time. During a scan, use the value `sq_set()` already
computed (`sq_op`) and store it:

```c
car = sg || rssi >= sc_op + 24u;      /* sc_op set in rf_scan_tune() */
```

This removes two software divides and a table walk per look.

### S8. Priority channel and hold time

- The priority check `(++scan_n & 3u) == 0` sends one hop in four to the priority channel with a full
  `retune()`. Make it time-based (every 2 s) and use the fast tune.
- Make the hold time a setting: 0.5 / 1 / 2 / 3 s. Many users want 1 s on a repeater scan.
- Add "resume after the signal ends" as the same setting, not a fixed 3 s.

### S9. Small items

- `sk_get()` reads the settings flash page on every call. The page is cached by the hardware, so this
  is cheap, but with the bitmap in S3 it disappears anyway.
- `scan_pass()` classifies every channel by frequency on every hop. The bitmap removes this too.
- The 3-wire bus is bit-banged with a 30-iteration wait (`rf_wait()`, `main.c:332`). Do not shorten it
  without checking the chip's clock limit on a scope. At 25 writes it is not the main cost.

### What this would give

| | Now | After S1–S5 |
|---|---|---|
| Per channel | ~100 ms | ~20–25 ms |
| Channels a second | ~10 | ~40–50 |
| 243-channel list | ~25 s | ~6 s |
| 1000-channel list | ~100 s | ~20–25 s |

These are estimates from the code, not measurements. Measure them: send a 1000-channel list, time one
full pass with a stopwatch, then repeat after the change. The serial `#st` line already prints the
tuned frequency and can be extended with a hop counter.

---

## Part 3 — Bluetooth speaker mics

### The blocker

The radio's Bluetooth module is a **BLE serial bridge**, nothing more:

- Service `FFE0`, data characteristic `FFE1`; text commands over a UART at **9600 baud**
  (`docs/BLUETOOTH.md`, `docs/HARDWARE.md`).
- No audio pins, no SCO/HFP link, no PCM or I2S connection to the processor.
- The whole audio path is analogue and internal: the radio chip's audio register `0x47`, the speaker
  amplifier on PC4, the microphone on the radio chip, and the level detector on PA0.

At 9600 baud the link carries about 1 KB/s. Voice needs 8 kHz × 8 bit = 64 kbit/s before any
compression. No firmware change can put voice through this module.

Community reports agree: the UV-32's Bluetooth is for programming only, not for accessories
(RadioReference, "UV 32 Bluetooth and abree wireless speaker mic", Sep 2025). The manual also
describes only app-based programming.

So there are three honest options. Only two of them give a real speaker mic.

### Option A — no firmware change: a Bluetooth dongle in the 2-pin jack

A speaker mic with its own Bluetooth dongle (for example the Abree set) plugs into the Kenwood-style
2-pin jack. The radio sees a normal speaker mic: the dongle's PTT shorts the talk line (PA10). This
works today on WaveX, and the firmware already handles the talk line, busy lock, VOX and the jack.

Limits: the dongle must be plugged in, and the audio quality is the dongle's.

### Option B — firmware plus a second, audio-capable module

This is the only way to get a real Bluetooth speaker mic inside the radio. It needs a BT audio module
that speaks **HFP/HSP** (for example a CSR8645- or AC6925-based board). Check that the board has:

- microphone input and speaker output (analogue),
- a PTT or "state" output pin,
- an enable pin, and a standby current you can live with.

Wiring, in the same way the 2-pin jack works:

| Module | Radio |
|---|---|
| MIC in | radio microphone input (or its own microphone in the mic housing) |
| SPK out | radio audio input, at the level the jack gives |
| PTT / state out | talk line PA10 through a transistor, or a spare GPIO |
| 3V3, GND | radio 3V3, with an enable pin |

**If the PTT output drives PA10, the firmware needs no change for PTT** — the existing 48 ms debounce,
busy lock, talk timer and TX limits all apply.

Firmware revisions that go with this:

1. **Settings → BT mic** (a new page, built like the Bluetooth page at `main.c:3732`): on/off, module
   state, and "use BT mic for transmit".
2. **Enable pin:** PC5 powers the BLE module. Either share it or add a pin (PB1 or PA15 are free) and
   set it in `bt_power()` (`main.c:4455`) and at power-down.
3. **Audio:** the radio does not need a new audio path if the module feeds the same nets as the jack.
   Add a flag so the firmware does not mute the speaker while the BT mic is linked, and so FM watch and
   the TEXT chime duck while the module is keyed.
4. **VOX:** force VOX off while a BT mic is linked. The module's microphone hears its own speaker, so
   VOX would transmit on receive audio.
5. **Status:** show "BT MIC" in the top bar where "B" and the signal icon are drawn
   (`status_top()`, `main.c:2091`).
6. **Power:** keep the module off unless the setting is on. A second BT module on standby costs tens of
   milliamps and will show on the battery.

Do not plan on AT commands for the module: USART1 is the BLE module and the cable, and USART2 is the
GPS at 9600 baud. A module with hardware pins avoids the problem.

### Option C — firmware only: a remote PTT, not a microphone

This is small and it uses the module that is already there. Add a PTT command to `bt_cmd()`
(`main.c:8360`) and the Link app:

```c
else if (c == 'P' && btl_n >= 2) {              /* P1 down, P0 up */
    if (btl[1] == '1' && !txing && voice_tx_ok()) {
        tx_start();
        bt_line('O', "K", 1);
    } else if (btl[1] == '0' && txing) {
        tail_out();
        tx_stop();
        bt_line('O', "K", 1);
    } else
        bt_line('E', "RR", 2);
}
```

Add `P` to the `sane` test, and a PTT button to `link.html`. The phone then keys the radio and the
phone's own speaker and microphone are used from the app. This is useful (a phone as a remote control),
but it is **not** a radio speaker mic: the phone's microphone does not reach the transmitter.

---

## Part 4 — Notes for your 4819 radio

- Leave **Settings → Chip** on **Auto**. `cp4819` then follows the chip ID and uses the FD6818 set-up.
  Setting 4829 on a 4819 radio gives the wrong audio and squelch words.
- The 4819 keeps the noise word `0x4F = 0x302F` (`sq_set()`, `main.c:1374`). A scan that changes the
  squelch threshold per band must not rewrite `0x4F`; only `0x78` changes.
- The default sound on a 4819 is **Classic** (`snd_wx`, `main.c:1085`). The "Clear" option is the
  4829's sound. If the audio sounds thin after a scan change, check this first.
- Microphone gain is the low six bits of `0x7D` (`mic_gain()`), or the radio's own calibration byte from
  the memory chip when it is valid. A BT module that feeds the radio's microphone input uses the same
  gain, so no new setting is needed.

---

## Part 5 — How to check the changes

1. `cd src && sh build.sh`. The image must stay at or below 120 blocks (122,880 bytes). 9.0 is full, so
   check the size after every edit.
2. Time a full scan of a 1000-channel list before and after. Use a stopwatch, and the serial `#st` line
   for the frequency. Do not trust a code estimate.
3. Check that the scan still stops on: a repeater with a CTCSS tone, a DCS channel, and a channel with
   `CH_SKIP`. These are the three cases the 9.0 scan was fixed for (`CHANGELOG.md:7`, `:17`).
4. Check that the scan does not stop on noise at squelch 1–2 on 2 m and 70 cm. The 4819 factory squelch
   is the sensitive part.
5. For the BT mic, test on the bench first: the 2-pin jack dongle (Option A) proves the audio path and
   the talk line before any board work.

---

## Part 6 — Review of the applied changes (9.1)

The four changes (S1, S2, S3, S5) were read again against the code they touch. Five faults were found
and fixed. The image still builds: **122,876 bytes of 122,880** (4 bytes free, clang 19).

**R1 — a tone channel broke the next plain channel.** `rf_tune()` writes the chip's tone and DCS words
(`0x51`, `0x07`, `0x52`, `0x24`); `rf_hop()` does not. The fast tune was chosen by the *new* channel
alone, so after a CTCSS or DCS channel the next plain channel still ran with the old tone detector
set. On the factory squelch the chip then keeps the squelch shut, and the scan skips that channel.
Fix: `rf_tune()` now records whether it left a plain channel (`rf_plain`), and the fast tune is used
only when the channel before and the channel now are both plain. AM and a channel's own receive mode
have the same problem and are covered by the same test.

**R2 — a VFO scan froze.** The fast tune only changes the frequency for channel mode. Started in VFO,
the scan stayed on one frequency and never moved. (`#` in FM broadcast runs the FM seek, not this scan.)
Fix: `scan_tune()` steps a VFO with `move(1)`, as 9.0 did.

**R3 — the display never updated during a scan.** S5 removed the repaint per hop, and nothing else
painted. Fix (the final one): the screen does not repaint while the scan hops. The name line says
SCANNING whenever the scan has no signal to show (R7), and the whole readout is drawn when a signal
stops the scan (R6).

**R4 — VOX could key on the scan.** `rf_tune()` sets `vox_hold = 120` on every channel change, which
keeps VOX quiet. The fast tune did not, so the microphone could start a transmission while the scan
hopped. Fix: the fast tune sets `vox_hold` too.

**R5 — a scan started with Reverse on listened on the wrong frequency.** `rev` stayed set, so `rxf()`
gave the repeater's input on every fast hop, while the screen showed the output. 9.0 cleared `rev` in
`retune()` on every hop. Fix: `scan_tune()` clears `rev`.

**R6 — the readout could show the wrong channel when a signal stopped the scan.** S5 took the repaint out
of the hop, so a signal could stop on one channel while the number and meter showed another. Fix: the
scan draws the whole readout (`draw_all()`) once, when the squelch opens on a signal, and does not paint at
all while it hops. A carrier alone is not enough: the scan waits for the tone or code with SCANNING still
on the screen, so noise and a tone that does not match cost no paint. The word SCANNING fills the name line through
`scan_word()` (R7).

**R7 — a channel name could stay on the screen during a scan.** `note("SCANNING")` put the word on the
name line, but Up, Down and Back painted that line through `draw_name()` instead, and Back's "Skipped"
stayed too (the squelch-message restore was suppressed while scanning). Fix: the word has one owner,
`scan_word()`, which `draw_name()` asks before anything writes the name line. Every path that paints the
name now ends with SCANNING: the start of a scan, Up and Down, Back, the priority look, the VFO hop and
the end of a signal. The word steps aside only while the scan holds a channel, and for a weather alert or
a transmission. "Holds a channel" is one test, `scan_holds()` (`is_open && sql && !mon`), shared with the
scan tail, so the monitor and a fully open squelch show SCANNING like every other hopping state too. Both
themes are covered (the AU Light layout draws the name line in its own function). Back during a scan no
longer says "Skipped" (it still leaves the channel out of the scan).

Paying for it: the green SCAN pill in the top box is gone (the name line says SCANNING instead), which
freed 40 bytes; the periodic repaint, the paint at a carrier and the `note()`/`sq_note` word went too. A
VFO hop now tunes with `bump(1); ch_mp = 0; rp_match(); rf_tune()` instead of `move(1)`, so it does not
paint either. The scan list is built in one place (`scan_start()`), and `scan_tune()` reads the frequency
once. The image is 122,872 bytes with 8 free.

Also changed: the settle after a hop is 3 looks with the factory squelch and 1 with Classic
(`sq_fac ? 3 : 1`), not 1 for both. The 4819's own squelch decision needs longer than the RSSI reading.

**Not tested:** the scan speed, and the tone, DCS, skip and priority behaviour are still unmeasured.
They need the radio. See Part 5, items 2 to 4. The image has 8 bytes free with clang 19: the CI
compiler (clang 18) made the 9.0 image 112 bytes larger, so a CI build very likely will not fit.

**The 9.1s build.** `FW_VER` is `9.1` and `FW_TAG` is `s`, so the radio, the Serial line (`#wx fw=9.1`)
and Bluetooth say 9.1s in About. The file is `firmware/wavex-uv32-9.1s.bin`, 122,876 bytes
(sha256 `186a05ca11f4ad3028a5891edcbb09164bd0a954238e5da6cfa48bc106b8ea1e`). The tag shows in the About
line only; the start-up screen and the Bluetooth hello show `9.1`.

**The 9.2s build.** `FW_VER` is `9.2` and `FW_TAG` is `s`. While the scan has no signal to show, the screen
says **SCANNING** where the channel name and the frequency go; when the squelch opens on a signal, the
channel's name and frequency come back; when the signal goes, the word comes back after the three-second
hold (`listen()`), and at once after Up, Down or Back. `scan_word()` is still the one owner: `draw_name()`
asks it first, and `draw_freq()` now leaves the screen alone while the word is up. `scan_show()` fills the
two cards (`14, 38, 214 x 64`) and centres the word in the medium font, in orange.

The games are gone: Snake, Pac-Man, Flappy and Tetris (about 700 lines), `game_over()`, their four apps,
their 24-pixel and 36-pixel marks and their key and tick calls. The app numbers after them moved down;
`order0`, `dock`, the hidden-app mask (`0x1FF66E`) and the Settings marks were changed to match. Free
space went from 8 bytes to **7,344 bytes**: `firmware/wavex-uv32-9.2s.bin` is 115,536 bytes (CRC `0x68A9`,
sha256 `e1e2120b1fd89c79bfe0e9062e2d58527a8d16bc5e095b2778cc9bb9600cfd75`). Two builds were identical, and a
clang 18 CI build now has room too.

**Not tested:** all of this needs the radio: the SCANNING screen while it hops, while a signal is held and
after it goes, also after Up, Down or Back; the app screen with the games gone; and that a hidden-app
choice saved before this build still hides the app it named (the numbers moved).

**The 9.3s build.** The signal meter now works in FM broadcast. `fm_watch()` is called every ~22 ms while the
FM chip plays, and it now asks `draw_meter(0)` first, so the twelve bars and the four small bars follow
`fm_level()`, the FM chip's own reading of register 0x0B. Before, that call came only from `draw_all()` once,
when the radio switched to FM, so the bars stayed still. `FW_VER` is `9.3` and `FW_TAG` is `s`; the file is
`firmware/wavex-uv32-9.3s.bin`, 115,556 bytes (CRC `0x35F8`, sha256
`f1211c3328df84ea0aebd6228b94bef2075175220d0d9cc94fa93260c9a6c788`), with 7,324 bytes free. Two builds
were identical.

**Not tested:** the FM bars need the radio: a strong station, a weak one, and the change as the tuning moves.

**The 9.4s build.** The signal meter is always on. `s_level()` (used by the home twelve-bar meter, the four small
bars at the top and the S-level text) now returns `s_of(rssi)` with no squelch test. Up to 9.3 it returned 0
whenever the Factory squelch was shut and no signal was open (`(sq_fac || scanning) && !is_open && !mon && sql`),
so on an empty channel the bars went dark; while a scan ran they stayed dark too (the 9.0 #30 fix that hid each
channel's noise at every hop). Both are gone by request: noise now shows as its low S-level, also while a scan
hops. The FM meter is unchanged, and Classic outside a scan is unchanged; during a scan Classic also shows each
channel's noise now. The S-meter app already read the raw `rssi` and showed noise. `FW_VER` is `9.4` and
`FW_TAG` is `s`; the file is `firmware/wavex-uv32-9.4s.bin`, 115,500 bytes
(CRC `0x1309`, sha256 `a5ef89cde6a57024a170a605df8bd7aa04c4920045975767d7145d9d423faa34`), with 7,380 bytes
free. Two builds were identical.

**Not tested:** the meter needs the radio: an empty channel with the Factory squelch, a weak signal, and a
scan (the bars should follow each channel's noise and the held signal).

**The 9.5s build.** The signal meter is calibrated to this radio's noise floor. On an empty channel the
meter showed S9+10 noise where the user expects S3-S5. `s_meter_value()` now subtracts 84 raw counts
(42 dB) from the reading before `s_of()`; the squelch still uses the raw `rssi`. The home twelve-bar meter,
the four small bars, the S-level text, the S-meter app (needle, S-level, dBm, peak and the `sig` number),
the range scanner's S-levels, the signal hunter, the scope's dBm, the Bluetooth status and the PC link
app's S-meter all use the corrected reading. The heard log's green mark moves with it. `FW_VER` is `9.5` and `FW_TAG` is `s`; the file is
`firmware/wavex-uv32-9.5s.bin`, 115,648 bytes (CRC `0x913C`, sha256
`eb93502fbc90aa0ad25711ea9f2f2f1a48fd61549291f49ad5ed4a45402de12b`), with 7,232 bytes free. Two builds
were identical.

**Not tested:** the meter needs the radio: an empty channel (should read about S3-S5), a weak signal and a
strong one. The offset is a fixed calibration; if the noise reads too low or too high, change
`S_METER_OFFSET` in `src/main.c`.

**The 9.6s build.** The signal meter offset is a setting. Settings > S-meter opens a page with the offset
(0-60 dB, default 42) and the live noise reading: S-level, dBm and a bar. Up/Down or the knob changes it by
1 dB, P1/P2 by 1 dB, OK or Back saves it in the offsets page (`SMTR_WORD`, dB + 1). `s_meter_value()` uses
`meter_offset_db * 2` raw counts, so every display that follows the meter (home bars, S-level text, S-meter
app, scan results, Scope, Hunt, heard log, Bluetooth status and the PC link app) follows the setting. The
squelch still uses the raw reading. `FW_VER` is `9.6` and `FW_TAG` is `s`; the file is
`firmware/wavex-uv32-9.6s.bin`, 116,376 bytes (CRC `0x973E`, sha256
`4ce7399ee1859537ff84a4f90c737e6928258890f5b1abd8de4f1519b764f667`), with 6,504 bytes free. Two builds
were identical.

**Not tested:** the page needs the radio: the offset changes the reading at once, the setting is kept after
power off, and the squelch still behaves as before.

**The 9.7s build.** RDS decoding on FM broadcast. `FM_REG2` (`0xC069`) now sets RDS_EN (register `0x02`
bit 3). `rds_poll()` runs about every 10 ms while an FM station plays (not during a seek or an FM watch
voice): it checks RDSR (`0x0A` bit 15), reads block error flags and blocks A-D (`0x0B`-`0x0F`), and
treats a group as new when the blocks change or RDSR went low since the last read (some chips keep RDSR
high after a read). Groups 0A/0B build the 8-character station name (PS) with a two-reception check for
each pair; groups 2A/2B build radio text (RT) up to 64 characters, clearing it when the A/B flag
changes, stopping at CR/LF, and replacing characters outside the font range with spaces. The station
name replaces "FM broadcast" (or "FM Radio" in AU Light) in the name line; radio text shows in the bottom
info line in the small font, scrolling when it is longer than 25 characters. Both clear on tune,
seek/scan, FM watch voice and leaving FM, and after about 10 s with no valid group while tuned. `FW_VER`
is `9.7` and `FW_TAG` is `s`; the file is `firmware/wavex-uv32-9.7s.bin`, 118,420 bytes (CRC `0xD435`,
sha256 `aa2f92d38fea8c9d1b03175b4ea2fbb779cbc8310762c88bf173c8eed1621f33`), with 4,460 bytes free. Two
builds were identical.

**Not tested:** RDS needs the radio and an FM station that sends RDS: check the station name, the radio
text and that both clear when tuning to another station and leaving FM.

**The 9.8s build.** Signal meter scale on the home screen. The twelve rounded blocks are replaced by a
36-segment bar with a dual scale: S values above it (`S1`, `S3`, `S5`, `S7`, `S9`, `+20`, `+40`) and dBm
below it (ticks every 5 dB from -140 to -60, labels every 20 dB; each scale has its own ticks, so the
readings stay accurate). In channel and VFO modes the lit segments follow the corrected reading
(`s_meter_value(rssi)`) linearly from 38 (S1, -141 dBm) to 214 (S9+40, -53 dBm), green to S9, orange
above it and red at the top of the scale. The bar rounds to the nearest segment, and only the segments
that change are redrawn. FM broadcast still maps the FM chip's 0-12 level to three segments each; its
numbers are hidden (the label says "FM SIGNAL") because that reading is not in S units or dBm. The
pills moved up 6 px, the main card is 16 px taller, the info line (and FM RDS radio text) moved down
to `Y_INFO` 192, and the other-side card moved down 16 px. `FW_VER` is `9.8` and `FW_TAG` is `s`; the
file is `firmware/wavex-uv32-9.8s.bin`, 119,048 bytes (CRC `0x50B2`, sha256
`4283246a45d754ee6df4336d31ea7e031ab6a48e27ea9d67352e1ab2b37beb96`), with 3,832 bytes free. Two builds
were identical.

**Not tested:** the scale needs the radio: check the S and dBm labels and the moving bar on an empty
channel, a weak signal and a strong one, and check FM broadcast (bar with "FM SIGNAL").

**The 9.9s build.** 1VFO display mode. Settings > Display (the new `MI_DISP` row, right after Mode) switches
the home screen between **2VFO** (the existing layout: the side in use, with the other side in the lower
card) and **1VFO** (only the side in use, in one card from y 30 to 292). In 1VFO the frequency uses the
28 x 52 big digit font, centred, with "MHz" on its own line; the mode and squelch pills are 36 px high;
the meter is 215 px wide with 36 taller segments (22 px) and the same S/dBm scale, labels and ticks; the
S reading uses the medium font; and the detail line and FM RDS radio text sit at `Y_INFO1` 260. AU Light
uses the same large layout. The other-side card is not drawn in 1VFO, but the other side still exists:
dual watch and `*` still switch between A and B, and the home screen then shows the new side. The setting
is kept in the settings page, `w[3]` bit 10 (earlier records have 0 there, so they read as 2VFO).
`FW_VER` is `9.9` and `FW_TAG` is `s`; the file is `firmware/wavex-uv32-9.9s.bin`, 120,472 bytes (CRC
`0x85D9`, sha256 `b7ec1a504a090ef92e050322fad1dd21c128fa095046c19be07e7e5df78469cb`), with 2,408 bytes
free. Two builds were identical.

**Not tested:** the display needs the radio: check Settings > Display switches between 2VFO and 1VFO and
stays after power off, the large layout fits in channel, VFO and FM modes and in AU Light, and dual watch
still switches sides with the other-side card hidden.

**The 10.0s build.** Channel settings follow side A/B. `ab_switch()` swapped `ch` and `freq`, and tone,
DCS (with polarity), shift, listen-only, skip and name already came from the swapped channel record, but
`set_mode()` called `rf_tune()` without reloading the channel's own power and receive mode (`ch_mp`).
After `*` or a dual-watch switch, a channel could keep the other side's power and mode, and a channel's
mode could leak into a VFO. `set_mode()` also skipped the VFO repeater match, an open squelch stayed open
across the switch, and entering FM broadcast left `ch_mp` set for FM watch. A new `side_apply()` now
closes an open squelch, sets `ch_mp = 0` and, in channel mode, `freq = CH(ch).f; ch_mp = CH(ch).mp`;
in VFO mode it calls `rp_match()`. `retune()`, `set_mode()` and `scan_tune()` use it, and `set_mode(M_FM)`
clears `ch_mp`. `FW_VER` is `10.0` and `FW_TAG` is `s`; the file is `firmware/wavex-uv32-10.0s.bin`,
120,496 bytes (CRC `0x64F1`, sha256
`7cba3ec4d1b677a04e2675bdc9d88420197a3ec6e3425da2e7e61647f151ce9c`), with 2,384 bytes free. Two builds
were identical.

**Not tested:** side switching needs the radio: put a CTCSS channel and a DCS channel on A and B, check
that name, frequency, tone or code, shift, power and receive mode all change with `*` and in the receive
and transmit paths, also with dual watch, and that a channel with its own NFM or AM mode keeps it.

**The 10.1s build.** Diagnostics page. Settings has a new row, Diagnostics, between S-meter and Start-up
(shown in all builds). It opens a read-only page that refreshes from the main loop every 127 ticks (about four
times a second): firmware and radio chip version and set-up (`chip_id19`, `chip_set`), channel or VFO
receive frequency (`rxf()`, so reverse shows the input; above 1 GHz three decimals), mode and side, raw `0x67`
reading, corrected reading, S level and dBm, `0x65` noise and `0x63` glitch (low bits), battery ADC, squelch
level, type, state and threshold (`sq_op` or `SQ_TH`), decoded RX/TX
tone or code and `TSQ`, plus the raw registers `0x0C`, `0x68`, `0x69`, `0x6A`, `0x51`, `0x52`, `0x67`, `0x65`,
`0x63`, `0x00`, `0x10` and `0x78`, read with `rf_read_up()`. OK or Back returns to Settings. The page uses
`SCR_DIAG`; `diag_draw()` paints 29-character rows in `F_S8` so each update overwrites the old values in place.
`FW_VER` is `10.1` and `FW_TAG` is `s`; the file is `firmware/wavex-uv32-10.1s.bin`, 122,364 bytes (CRC
`0xF07A`, sha256 `8ff62e024cb634528e320579c4d37aa258e9481821d60c9b82cd10f6007feb60`), with 516 bytes free. Two
builds were identical.

**Not tested:** the page needs the radio: check Settings > Diagnostics opens in channel, VFO and FM modes, the
values follow a signal and squelch changes, and OK or Back returns to Settings (and the settings list scrolls
to the new row).

**The 10.2s build.** Compile-time build presets. `WX_PRESET` in `main.c` (default 0) chooses the image:
0 full, 1 listen-only, 2 lite. It derives `WX_HAS_APRS` and `WX_HAS_DTMF` (full only) and `WX_HAS_HUNT`,
`WX_HAS_RANGE`, `WX_HAS_WAYPT`, `WX_HAS_SAT`, `WX_HAS_SMETER`, `WX_HAS_COUNTER` and `WX_HAS_TOOLS` (not
lite). `RX_LOCK` is `1u` in the listen-only build, so transmit is locked in the image; `ST_TXF` and `ST_TN`
become `0u` without SAT. The apps a preset leaves out are removed with `#if` guards: APRS (kept `ap_ch` and
`ap_unpack` for the APRS settings and Morse "my call"), DTMF, SAT (kept `utc_now` when TOOLS is built),
waypoints (kept `isqrt` and `geo` for REPEAT and TEXT), RANGE, HUNT, SMETER, COUNTER (kept `cm_name` out of
lite) and TOOLS (Heard log, Morse, Registers, Radio check). The peak signal reset (`hl_pk = rssi` when the
squelch opens) moved from `hl_heard()` into `listen()` so the squelch-tail cut works the same in Lite, where the
Heard log is not compiled. The `apps[]` table keeps all 21 indices; `order0[]`,
`apps_launch`, the `on_key` dispatch, the main-loop updates, the GPS tick, `wp_load()` and the SAT header load
in `chx_init` are guarded. Lite keeps SCOPE, SCAN, REPEAT, FM, DUAL, COMPASS and CLOCK in the grid (7 apps)
plus the dock; listen-only keeps 14 grid apps plus the dock. Settings, TEXT, GPS, channels and scanning are
unchanged in all presets.

`src/build.sh` now builds all three images: `wavex-uv32.bin` (full), `wavex-uv32-listen.bin` (listen) and
`wavex-uv32-lite.bin` (lite), each checked against the 122,880-byte limit. The full image is 122,360 bytes (CRC
`0xD660`, sha256 `b4ee1aefe2365871957b548d014f2e1ea7f207303a7f73efc72ab288e71e64c7`), 520 bytes free (4 bytes
less than 10.1s); listen-only is 112,124 bytes (CRC `0x8A15`, sha256
`72958829f206a1a02398c1b63cf9a42ce08c45365e22d39a3aba5cba0881be20`), 10,756 bytes free; lite is 105,348 bytes
(CRC `0x83FC`, sha256 `8e1195a89554fb404c913409e12d8482ebf76248fe69f2ad5d36872bc4fc1317`), 17,532 bytes free.
The binaries are in `firmware/wavex-uv32-10.2s.bin`, `firmware/wavex-uv32-10.2s-listen.bin` and
`firmware/wavex-uv32-10.2s-lite.bin`. `FW_VER` is `10.2` and `FW_TAG` is `s`.

`index.html` now embeds all three images in `PROGRAMS`; `programImage()` picks the image for the preset picked
on the page (`listen` or `lite`, otherwise full). Custom app choices still use the full image with the `WXCF`
hide mask. The listen preset sets the lock flag and disables the wide-transmit box; Lite and Full allow the
transmit choices. `src/update_page.py` updates and checks all three `PROGRAMS` entries and the same version
heading and file names. The README and CI check compare all three images; variant builds (`WX_PAGER=1`,
`WX_AU_CB=1`) build only the full image as before. The pager variant still does not fit in flash (pre-existing).

Checked: all three presets compile with clang 19.1.7 and `-Wall -Wextra -Werror`; `sh build.sh` builds all
three and updates the page; `update_page.py --check` passes; page JavaScript syntax and preset switching were
checked outside a browser. The AU CB and pager variants compile to object; the pager variant still does not
link (flash overflow, pre-existing).

**Not tested:** the presets need the radio or emulator: check the app grid of each image (full 16 apps,
listen-only 14, lite 7, plus the dock), that both pages and every kept app open, that listen-only ignores PTT,
and that full behaves as 10.1s.

**The 10.3s build.** Remove HUNT, APRS, SMETER and WAYPT from the firmware, and move Diagnostics into TOOLS.
Their source blocks are deleted from `main.c`: the `WX_HAS_HUNT`, `WX_HAS_WAYPT`, `WX_HAS_SMETER` and
`WX_HAS_APRS` switches and all guarded app code, the `SCR_HUNT`, `SCR_WPT`, `SCR_SMTR` and `SCR_APRS` screen
values, launcher entries and dispatch branches are gone. The `ap_call`, `ap_ssid`, `ap_iv` and `ap_fi`
globals, APRS tables, waypoint flash records, S-meter needle state and Morse APRS call-sign shortcut are gone
too; full has 12 grid apps, listen-only 11 and lite 7. Removed app slots in `apps[]` stay empty at indices 2,
10, 14 and 16 so the `WXCF` hide-mask bits remain compatible; the full-grid hide mask is `0x1EB26A`, and
`vis()` keeps TOOLS (bit 20) visible when all grid apps are hidden. `icon36_map[]` maps the old app indices
to the 12 remaining 36x36 icon rows in `icons36.h`. Only the 12 grid apps use 36px icons; the dock apps use
`icons.h`. The four removed-app rows and the five rows used only by the dock or the unlisted SONDE app are
gone, cutting the table from 21 to 12 rows (1,620 bytes of icon data less, plus the 21-byte map). The pager
icon check in `draw_icon36()` now uses the pager app index 21 instead of the stale 25.
Settings stay compatible: the 16-halfword record layout, word offsets and checksum are unchanged.
`set_saved[]` keeps the reserved bytes unchanged in `set_pack`: word 3 bits 12-14, word 11 bits 8-15, and
words 13-14 pass through from the previous record. Old records load as before, and a downgrade still sees
the old APRS settings; the new firmware just does not use them. `rf_read_up()` is guarded by `WX_HAS_TOOLS`,
so Lite compiles without it. Diagnostics leaves Settings (`MI_DIAG` removed from the
menu enum, labels and icons), is guarded by `WX_HAS_TOOLS`, and replaces Antenna test in the TOOLS list
(Antenna test used the removed SMETER screen). TOOLS > Diagnostics opens the same live read-only page; OK
or Back returns to Tools instead of Settings. Lite has no TOOLS app, so Diagnostics is not in Lite. The
S-meter offset setting, home S-meter and S-meter calibration code remain; only the SMETER app is gone. The
stale guide screenshots that showed the removed apps and the old TOOLS list are removed; the text lists
remain. The page reports 1 app (TOOLS) for a custom build with every full-grid app hidden, as the firmware
keeps TOOLS visible. The SCANNING word is now twice the medium text size, centred in the open space in both
2VFO and 1VFO, and it is painted once per appearance instead of on every carrier flicker. `scan_shown`
records that the tile is up, so `scan_show()` does nothing while the word is already on screen; `scan_leave()`
clears the tile and the flag in one place when the word leaves, including when `name_put()` draws a note.
`scan_word()` now also requires the home screen (`!in_menu`), so the word is not drawn over apps or Settings,
and `home_draw()` resets the flag. `text2()` draws the medium font at 2x in one LCD window. The stale guide
scan screenshot (`docs/guide/scan.png`) is removed. The source cleanup, settings simplification and icon trim
bring Full 1,160 bytes below the first 10.3s build (Listen-only 1,132, Lite 1,204).

**Voice audio meter (test).** A slim cyan overlay now runs along the bottom of the signal meter in both 2VFO and
1VFO. The signal segments keep the upper part of the bar (`MTR_SH` 11 px in 2VFO, `MTR1_SH` 18 px in 1VFO), and the
bottom strip (`MTR_AH` 3 px / `MTR1_AH` 4 px) is a `C_GROUP` track with a `C_CYAN` fill. While radio-chip receive audio
is open and not transmitting, `draw_meter()` reads register `0x6F` bits 6:0 (BK4819 AF Tx/Rx Input Amplitude, dB) and
scales 40–100 dB across the bar; it rises at once and falls 3 px per normal look (about 20 ms) or 1 px per scan
look (about 8 ms), so the release stays much the same while scanning.
The bar is empty when audio is closed, clears as transmit starts, and snaps to the live reading on a full redraw.
FM broadcast hides the overlay and draws the signal bar at full height, because the separate RDA5807 chip has no
audio-level register; when FM watch plays the other side's voice, the radio chip is active and the overlay appears.
The scale and the behavior of `0x6F` are not calibrated on a radio yet.

`FW_VER` is `10.3` and `FW_TAG` is `s`; the files are `firmware/wavex-uv32-10.3s.bin`, 113,968 bytes (CRC
`0xB2DE`, sha256 `b7bc3c3da582b72cbf135e8edef939d0620134bdda96eb0390f89cac6f3d1e27`), 8,912 bytes free;
`firmware/wavex-uv32-10.3s-listen.bin`, 106,644 bytes (CRC `0x9F2B`, sha256
`c0967eaedaa1a3eaad86e57d13f0e1e3e657a09990c54e69e56d60d1969d2e5a`), 16,236 bytes free; and
`firmware/wavex-uv32-10.3s-lite.bin`, 102,616 bytes (CRC `0xF868`, sha256
`502b99f69cfcff8de24b118b4d81f998933d110a263a1301a25118d7479133f3`), 20,264 bytes free. Full is 8,392 bytes
smaller than 10.2s. The voice overlay adds 340 bytes to Full, 296 to Listen-only and 368 to Lite. `index.html` embeds
all three images in `PROGRAMS`; the build box lists Full 12 apps, Listen-only 11 apps and Lite 7 apps, and the custom
hide mask uses the new full-grid bits. The README, guide,
features list and CI comparison use the 10.3s names.

Checked: all three presets compile with clang 19.1.7 and `-Wall -Wextra -Werror`; `sh build.sh` builds all
three and updates the page; `update_page.py --check` passes; no removed app identifiers remain in `main.c`;
no removed app names remain in the full binary (except the built-in channel name "ISS APRS"); the icon map
uses all 12 remaining rows, every grid app still maps to its original icon, and no removed or dock-only row
is referenced; AU CB and pager objects compile; the
settings layout and reserved masks match the old 16-word record; the voice overlay compiles in all three presets
and the AU CB and pager objects, and its bar geometry fits both meter layouts; page JavaScript syntax and preset
build-choice logic were checked outside a browser, including 0x1EB26A for the all-hidden custom case
(1 app: TOOLS); the SCANNING tile fits both layouts (176 x 46 in the 214 x 64 and 228 x 101 tiles),
`scan_word()` is false in menus, and the `text2()` glyph indexing matches `text()` for every medium glyph.

**Not tested:** check on the radio or emulator that the Full app grid has 12 apps over two pages (SCOPE, SCAN,
REPEAT, SAT, FM, DUAL, COMPASS, RANGE, DTMF on page 1; COUNTER, CLOCK, TOOLS on page 2), Listen-only has 11
(no DTMF), Lite has 7, that TOOLS > Diagnostics opens in channel, VFO and FM modes and OK or Back returns
to Tools, that SCANNING is steady while scanning, larger in 2VFO and 1VFO, hidden in apps and Settings,
and returns after a held signal, and that the voice audio bar follows receive voice level in 2VFO and 1VFO, stays
empty when audio is shut, clears during transmit, and is absent in FM broadcast (present during FM watch voice).
