# Using WaveX on the UV-32

> This is the `wavex_scanner` branch: receive-only. Talk button, transmit settings, TEXT, the DTMF app, speech and VOX are removed. See [SCANNER.md](SCANNER.md). Sections below about those features describe the main WaveX firmware.
>
> **To flash or update this build, use the fork's pages:** [Flasher](https://rockislander.github.io/wavex-uv32S/), [UV-32 Link](https://rockislander.github.io/wavex-uv32S/link.html), [My Radio](https://rockislander.github.io/wavex-uv32S/radio.html). Do not use wavexradio.com/flash or wavexradio.com/link: those load the main WaveX firmware.

For WaveX 10.3s on the Baofeng UV-32. What each key does, how to switch between channels, the VFO, sides A and B and the FM radio, every app and setting, and what to do when something does not work. Every screen here is the real firmware. You can try the keys in the [emulator](https://wavexradio.com/try) first. The main WaveX firmware guide is at [wavexradio.com/guide](https://wavexradio.com/guide).

**Contents:** [The keys](#keys) · [The home screen](#home) · [How do I ...](#howto) · [Channels, scan banks and the VFO](#channels) · [Scanning](#scan) · [Sides A and B, dual watch](#ab) · [Talking](#talk) · [FM broadcast radio](#fm) · [The apps](#apps) · [Settings](#settings) · [The PC pages](#pc) · [Troubleshooting](#trouble)

<a id="keys"></a>

## The keys

The numbers on the photo match the table. "Press" is a short press on the home screen. "Hold" means keep the key down for about 0.7 seconds; the key's press then does not happen. The two side keys under the talk button have no print on them: this guide calls them the upper and the lower side key.

<p><img src="guide/keys.jpg" width="360" alt="The UV-32 with numbered markers on its keys, knobs and side keys"></p>

*The UV-32 with WaveX: the keys and knobs, numbered as in the table.*

| Key | Press | Hold |
|---|---|---||
| 1 <kbd>PTT</kbd> | Talk while you hold it (only where the radio may transmit, see [Talking](#talk)). | - |
| 2 Upper side key | Channels and the VFO, one or the other. From the FM radio: back to where you were. | The channel menu: find, save, rename, bank, delete. |
| 3 Lower side key | The FM broadcast radio on or off. | - |
| 4 <kbd>OK</kbd> | The apps. | - |
| 5 <kbd>Back</kbd> | On the VFO: the next tuning step. While typing: deletes. While scanning: leaves this channel out of the scan. | Reverse on or off (listen on the repeater's input). |
| 6 <kbd>Up</kbd>  7 <kbd>Down</kbd> | The next or previous channel, or one step on the VFO. FM radio: 0.1 MHz. While scanning: on to the next one. | Keeps going. |
| 8 <kbd>P1</kbd> | Squelch down. FM radio: seek down. | Dual watch on or off. |
| 9 <kbd>P2</kbd> | Squelch up. FM radio: seek up. | Transmit power: Low, Mid, High. |
| 10 <kbd>0</kbd>-<kbd>9</kbd> | Type a frequency (VFO) or a channel number (channels). | - |
| 11 <kbd>&&#35;42;</kbd> | Swap sides A and B. | Lock or unlock the keys. |
| 12 <kbd>&#35;</kbd> | Scan on or off. FM radio: scan for stations. | The repeater offset screen. |
| 13 Top knob | Turn: the next or previous channel (Settings \> Top knob can make it change scan banks). In lists it moves like Up and Down. | - |
| 14 Volume knob | Turns the radio on and off, and sets the volume. | - |

The holds of <kbd>&#35;</kbd>, <kbd>Back</kbd>, <kbd>P1</kbd> and <kbd>P2</kbd> work on the home screen when you are not typing and not in the FM radio. While you hold <kbd>PTT</kbd>, the keys <kbd>0</kbd>-<kbd>9</kbd>, <kbd>&&#35;42;</kbd> and <kbd>&#35;</kbd> send DTMF tones. [Studio](https://wavexradio.com/studio) on the website can give the two side keys other jobs.

<a id="home"></a>

## The home screen

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/home_callouts.png" width="200" alt="The home screen with numbered callouts"><br><sub>The home screen on channel 2, a signal heard, the GPS on, and scan banks 1, 4 and 12 selected.</sub></td></tr>
</table>

1. **Clock**, 12-hour, from the GPS. It shows while the GPS is on and knows the time (Settings \> GPS = Always).
2. **GPS pin**: green with a fix, grey while it looks for satellites. Only while the GPS is on.
3. **Signal bars**: how strong the signal is.
4. **Battery**.
5. **Channel name**. On the VFO: "VFO" and the tuning step, or the name of a saved channel on that frequency. Short messages appear here in orange for a moment; red while you transmit, with the power and the time left.
6. **Dot**: green while a signal is heard, red while you transmit.
7. **Frequency** in MHz.
8. **CH 002**, **VFO** or **FM RADIO** (blue).
9. **SQ 2**: the squelch level, 0 to 9, or **MON** while the squelch is held open (orange).
10. **A** or **B**: the side in use. In its place: **LOCK** (red) when the keys are locked, **REV** in reverse, **DUAL** with dual watch on.
11. **S-meter**: a bar with a scale: S values above it (S1, S3, S5, S7, S9, +20 and +40) and dBm values below it (-140 to -60). In FM broadcast the bar follows the FM chip's reading and shows "FM SIGNAL" instead of numbers. From 10.3s, while voice audio is heard, a slim cyan bar along the bottom of the S-meter shows the voice audio level; it is empty when the squelch is shut and is not shown in FM broadcast.
12. **S reading**: S0 to S9, then S9+10 and up.
13. **Detail line**: the mode (FM, NFM, AM, USB), the repeater offset (+0.6, -5.0), the tone: T100.0 is a tone you set, A and a tone is the tone measured from the repeater, D023 a DCS code. TSQ: the squelch waits for a tone or code. "skip" (left out of scans), "listen only", or VHF / UHF on the VFO.
14. **The other side**: what side B (or A) is on. <kbd>&&#35;42;</kbd> swaps.
15. **GPS lines**: speed, heading and time, and the current coordinates (latitude and longitude, four decimal degrees) when there is a fix, while the GPS is on. Both lines stay in the small font at the Large text setting so they fit.
16. **Scan bank badges**: the names (or numbers, if a bank has no name) of the scan banks selected in Settings \> Banks, in a strip at the top under the status bar. They do not show when no bank is selected.

**2VFO and 1VFO.** Settings \> Display picks the home screen: **2VFO** shows the side in use and the other side in the lower card; **1VFO** shows only the side in use, larger, with no lower card. Dual watch still works in 1VFO, and <kbd>&&#35;42;</kbd> still swaps the sides.

<a id="howto"></a>

## How do I ...

| To | Do this |
|---|---||
| Switch between channels and the VFO | Press the upper side key. |
| Go to the next channel | <kbd>Up</kbd> or <kbd>Down</kbd>, or turn the top knob. |
| Choose scan banks | Settings \> Banks: Up/Down picks a bank, <kbd>OK</kbd>, <kbd>P1</kbd> or <kbd>P2</kbd> turns it on or off, <kbd>&#35;</kbd> turns all off (scan all channels). Press <kbd>&&#35;42;</kbd> to type the bank's name (up to 8 letters): <kbd>2</kbd>-<kbd>9</kbd> letters, <kbd>0</kbd> space, <kbd>1</kbd> . , - /, <kbd>&&#35;42;</kbd> digits, <kbd>&#35;</kbd> deletes, <kbd>OK</kbd> saves, <kbd>Back</kbd> cancels; an empty name clears it. Or set Settings \> Top knob = Banks and turn the knob to step through single banks. |
| Swap sides A and B | Press <kbd>&&#35;42;</kbd>. On a channel, its settings come with it: tone or code, shift, power and receive mode. |
| Show one larger VFO (1VFO) | Settings \> Display: 2VFO or 1VFO. |
| Type a frequency | On the VFO, type six digits: <kbd>1</kbd><kbd>4</kbd><kbd>6</kbd><kbd>5</kbd><kbd>2</kbd><kbd>0</kbd> is 146.520 MHz. |
| Type a channel number | On channels, type three digits: <kbd>0</kbd><kbd>0</kbd><kbd>2</kbd> is channel 2. |
| Scan | <kbd>&#35;</kbd> starts and stops. While scanning, <kbd>Back</kbd> leaves a channel out. |
| Change the squelch | <kbd>P1</kbd> lower, <kbd>P2</kbd> higher. |
| Monitor (open the squelch) | Settings \> Monitor = On, or squelch 0. |
| Lock the keys | Hold <kbd>&&#35;42;</kbd>. Hold it again to unlock. |
| Change transmit power | Hold <kbd>P2</kbd>: Low, Mid, High. Or Settings \> TX power. |
| Listen to FM broadcast radio | Press the lower side key. Press it again to leave. |
| Open the apps | <kbd>OK</kbd>. |
| Open Settings | <kbd>OK</kbd>, then <kbd>Down</kbd> to the row of four icons at the bottom, <kbd>P2</kbd> to the gear (SETUP), <kbd>OK</kbd>. |
| Turn dual watch on or off | Hold <kbd>P1</kbd>, or the DUAL app. |
| Set a repeater offset | Hold <kbd>&#35;</kbd>, type the offset in kHz, <kbd>Up</kbd> for +, <kbd>Down</kbd> for -, <kbd>OK</kbd> saves. |
| Set a CTCSS tone or DCS code | On the VFO: Settings \> CTCSS or DCS. A channel keeps its own. |
| Listen on a repeater's input | Hold <kbd>Back</kbd> (reverse). Again to stop. |
| Change the VFO step | Press <kbd>Back</kbd> on the VFO. |
| Save the VFO as a channel | Hold the upper side key, pick **Save as channel**, type a name, <kbd>OK</kbd>. |

<a id="channels"></a>

## Channels, scan banks and the VFO

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/chmenu.png" width="200" alt="The channel menu (hold the upper side key)."><br><sub>The channel menu (hold the upper side key).</sub></td><td align="center" valign="top" width="220"><img src="guide/find.png" width="200" alt="Find: 2 then 6 finds every name with &quot;2M&quot; or &quot;CM&quot; in it."><br><sub>Find: 2 then 6 finds every name with &quot;2M&quot; or &quot;CM&quot; in it.</sub></td></tr>
</table>

**Channels.** WaveX starts with a short built-in list (calling frequencies, GMRS, MURS, weather and a few more). Your own list of up to 990 channels goes on from the [channel editor](https://wavexradio.com/channels) or the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) over the cable, from a CHIRP export or a list you make there. It stays through firmware updates.

**Scan banks.** A channel can be in one of 15 scan banks. In Settings \> Banks you name each bank (up to 8 letters) and turn banks on or off; the scan visits only the selected banks, or all channels when none is selected. The home screen shows the selected banks as small badges at the top: their names, or their numbers when a bank has no name. Settings \> Top knob = Banks steps the knob through single banks. On the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) Channels tab, the **Scan banks** card turns banks on or off, edits which channels are in each bank, and sends or reads the bank selection over the link.

**The VFO** tunes any frequency. Type it with six digits, or step with <kbd>Up</kbd> and <kbd>Down</kbd>. <kbd>Back</kbd> changes the step: 5, 6.25, 12.5, 25 or 100 kHz. Without Wide RX the VFO covers 100 to 600 MHz.

### The channel menu

Hold the upper side key on the home screen. <kbd>Up</kbd> and <kbd>Down</kbd> pick a row, <kbd>OK</kbd> opens it, <kbd>Back</kbd> leaves.

- **Find channel**: type the name on the keys, one press per letter, as on a phone keypad (<kbd>2</kbd> = A, B or C). <kbd>Up</kbd> / <kbd>Down</kbd> pick from what is found, <kbd>OK</kbd> goes there, <kbd>&#35;</kbd> deletes a key.
- **Rename** (on a channel) or **Save as channel** (on the VFO): type the name. <kbd>2</kbd>-<kbd>9</kbd> letters (press again for the next letter), <kbd>0</kbd> a space, <kbd>1</kbd> . , - /, <kbd>&&#35;42;</kbd> switches to digits, <kbd>&#35;</kbd> deletes, <kbd>OK</kbd> saves. With no name the frequency becomes the name. The offset and tone go with it.
- **Its bank**: the scan bank of this channel (None or Bank 1-15, with its name if it has one). <kbd>OK</kbd> or <kbd>P2</kbd> next, <kbd>P1</kbd> previous; it is kept when you leave.
- **Delete**: <kbd>OK</kbd>, then <kbd>OK</kbd> again at "Sure? OK again".

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/savevfo.png" width="200" alt="On the VFO the menu offers Save as channel."><br><sub>On the VFO the menu offers Save as channel.</sub></td><td align="center" valign="top" width="220"><img src="guide/savename.png" width="200" alt="Typing the name of the new channel."><br><sub>Typing the name of the new channel.</sub></td></tr>
</table>

<a id="scan"></a>

## Scanning

While the scan looks for a signal, the screen shows **SCANNING** in large orange text where the channel name and frequency go. The word stays steady while the scan hops. It is hidden while an app or Settings is open. When a signal stops the scan, the channel name and frequency come back; when the signal ends, SCANNING comes back after three seconds.

<kbd>&#35;</kbd> on the home screen starts the scan, or the SCAN app. On channels it goes through the channels in the selected scan banks (or all channels when no bank is selected); on the VFO it steps through frequencies. It stops on a signal and goes on three seconds after the signal ends.

- <kbd>Up</kbd> / <kbd>Down</kbd>: on to the next one now.
- <kbd>Back</kbd>: leave this channel out of scans ("Skipped"). Settings \> Skips shows how many are left out; <kbd>OK</kbd> there puts them all back.
- <kbd>&#35;</kbd> or any other key: stop.
- Settings \> Scan: only some channels: All, Ham, GMRS, Air or Other.
- Settings \> Prio: the channel you are on becomes the priority channel; the scan looks at it often. Again turns it off.

<a id="ab"></a>

## Sides A and B, dual watch

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/sideb.png" width="200" alt="Side B in use: the VFO, with side A (2M CALL) in the lower card."><br><sub>Side B in use: the VFO, with side A (2M CALL) in the lower card.</sub></td><td align="center" valign="top" width="220"><img src="guide/dual.png" width="200" alt="Dual watch on: the DUAL pill."><br><sub>Dual watch on: the DUAL pill.</sub></td></tr>
</table>

The radio has two sides, A and B. Each keeps its own channel or VFO frequency. When a side is on a channel, the whole channel comes with it: its name, CTCSS tone or DCS code (and polarity), repeater shift, power, receive mode and listen-only setting. All of these change with the side when you swap. <kbd>&&#35;42;</kbd> swaps them; the lower card shows the side you are not on. In the **1VFO** display (Settings \> Display) the lower card is hidden and only the side in use shows, larger.

**Dual watch** (hold <kbd>P1</kbd>, or the DUAL app) listens to the other side between looks at yours. When a signal comes on the other side, that side becomes the one in use. It needs a squelch above 0, and the two sides on different frequencies. It works in both displays: 2VFO and 1VFO.

**FM watch** (Settings \> FM watch): while the FM radio plays, the radio keeps listening on your other side. When someone talks there, the music stops and you hear them; it comes back about 2.5 seconds after they stop. While FM watch plays the other side's voice, the voice audio bar under the S-meter shows its level.

<a id="talk"></a>

## Talking

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/tx.png" width="200" alt="Transmitting: power and the time left."><br><sub>Transmitting: power and the time left.</sub></td><td align="center" valign="top" width="220"><img src="guide/notx.png" width="200" alt="PTT outside the transmit bands: No TX here."><br><sub>PTT outside the transmit bands: No TX here.</sub></td></tr>
</table>

Hold <kbd>PTT</kbd> and talk; let go to listen. The name line turns red and shows the power and the time left: one press can last 3 minutes, then the radio stops and shows "3 min limit". Let go and press again.

**Where it transmits** (the standard build): 144-148 MHz, 222-225 MHz (experimental), 420-450 MHz, GMRS channels 1-7 and 15-22, and the GMRS repeater inputs 467.550-467.725 MHz. GMRS 8-14, MURS, CB and everything else are receive only. The check is made on the frequency really sent, after the offset. Anywhere else <kbd>PTT</kbd> shows "No TX here". [Build your radio](https://wavexradio.com/build) can make a listen-only radio instead.

> You need the licence for the band you transmit on: an amateur licence for the ham bands, a GMRS licence for GMRS.

- **Power**: hold <kbd>P2</kbd> or Settings \> TX power: Low, Mid, High. GMRS 1-7 always use Low, and so does a nearly empty battery.
- **Repeater offset**: hold <kbd>&#35;</kbd>. Type the offset in kHz (600, 5000), <kbd>Up</kbd> = +, <kbd>Down</kbd> = -, <kbd>OK</kbd> saves, <kbd>&#35;</kbd> goes back to the list's value (on the VFO: automatic), <kbd>Back</kbd> deletes a digit or leaves. The screen shows the receive and transmit frequency. Each channel keeps its own offset; on the VFO, with nothing typed, the band plan sets it (2 m: 600 kHz, 440-445 MHz: +5 MHz).
- **CTCSS and DCS on the VFO**: Settings \> CTCSS or DCS. Receive (the squelch opens only for that tone or code) and Transmit are separate rows. <kbd>OK</kbd>, <kbd>P1</kbd> and <kbd>P2</kbd> change, <kbd>&#35;</kbd> turns it off, digits type it: <kbd>8</kbd><kbd>8</kbd><kbd>5</kbd> is 88.5, <kbd>1</kbd><kbd>0</kbd><kbd>0</kbd><kbd>0</kbd> is 100.0, a DCS code by its three digits. On the DCS page <kbd>&&#35;42;</kbd> switches normal and inverted codes. A channel uses its own tone or code; **Ch squelch** says whether channels listen for theirs. **Auto detect** measures the tone a repeater sends.
- **1750 Hz**: Settings \> 1750 Hz = On sends a half-second 1750 Hz tone at the start of each transmission.
- **DTMF**: while you hold <kbd>PTT</kbd>, <kbd>0</kbd>-<kbd>9</kbd>, <kbd>&&#35;42;</kbd> and <kbd>&#35;</kbd> send their tones. The DTMF app sends one tone per key.
- **Roger, ID and more**: Settings \> Roger (a beep or an MDC1200 ID when you let go), Busy lock, VOX, Tail cut.

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/offset.png" width="200" alt="The offset screen (hold #)."><br><sub>The offset screen (hold #).</sub></td><td align="center" valign="top" width="220"><img src="guide/ctcss.png" width="200" alt="Settings &gt; CTCSS: 100.0 typed on the Transmit row."><br><sub>Settings &gt; CTCSS: 100.0 typed on the Transmit row.</sub></td><td align="center" valign="top" width="220"><img src="guide/ctcss_home.png" width="200" alt="The VFO with offset -0.6 and tone T100.0."><br><sub>The VFO with offset -0.6 and tone T100.0.</sub></td></tr>
<tr><td align="center" valign="top" width="220"><img src="guide/reverse.png" width="200" alt="Reverse (hold Back): REV."><br><sub>Reverse (hold Back): REV.</sub></td></tr>
</table>

### When the radio will not transmit

| Message | Why |
|---|---||
| No TX here | The frequency (after the offset) is outside the transmit bands, or the channel is listen only. |
| TX off: Settings \> TX | Settings \> TX is Off. |
| TX locked: this build | This firmware was built listen only. |
| Busy | Busy lock is on and someone is talking. |
| 3 min limit | The 3-minute limit was reached. Let go of PTT. |
| No transmit here | In DTMF: this frequency cannot transmit. |
| Receive only here | In TEXT: this frequency cannot transmit. |

<a id="fm"></a>

## FM broadcast radio

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/fm.png" width="200" alt="The FM radio."><br><sub>The FM radio.</sub></td></tr>
</table>

Press the lower side key (or Settings \> Mode). 87.5 to 108 MHz on the radio's own FM chip.

- <kbd>Up</kbd> / <kbd>Down</kbd>: 0.1 MHz.
- <kbd>P2</kbd> / <kbd>P1</kbd>: seek up or down to the next station; again stops.
- <kbd>&#35;</kbd>: scan, stopping on each station for a few seconds.
- Digits: <kbd>9</kbd><kbd>2</kbd><kbd>5</kbd> is 92.5, <kbd>1</kbd><kbd>0</kbd><kbd>1</kbd><kbd>5</kbd> is 101.5.
- Stations that send RDS: the station name shows in the name line, and radio text (up to 64 characters) scrolls along the bottom line when it is long. Both clear when you tune to another station.
- <kbd>&&#35;42;</kbd>: leave the FM radio and swap sides. The lower side key again: back where you were.

With FM watch on, a call on your other side stops the music while it lasts. In FM broadcast the signal meter has no voice audio bar: the radio chip that measures it is idle unless FM watch is playing a voice.

<a id="apps"></a>

## The apps

<kbd>OK</kbd> on the home screen opens the apps: up to two pages of nine, and a row of four at the bottom (RADIO, TEXT, GPS, SETUP).

- <kbd>1</kbd>-<kbd>9</kbd>: open that app on this page. <kbd>0</kbd>: the next page.
- <kbd>Up</kbd> / <kbd>Down</kbd> / <kbd>P1</kbd> / <kbd>P2</kbd>: move; <kbd>OK</kbd> opens; <kbd>Back</kbd>: home.
- Page 1: SCOPE, SCAN, REPEAT, SAT, FM, DUAL, COMPASS, RANGE, DTMF.
- Page 2: COUNTER (<kbd>1</kbd>), CLOCK (<kbd>2</kbd>), TOOLS (<kbd>3</kbd>).

[Build your radio](https://wavexradio.com/build) can leave apps out, so your pages may hold fewer. Listen-only leaves out DTMF: page 1 ends with COUNTER, and page 2 has CLOCK and TOOLS. Lite has SCOPE, SCAN, REPEAT, FM, DUAL, COMPASS and CLOCK on page 1 (no second page) plus the dock. HUNT, APRS, SMETER and WAYPT are not built in (removed in 10.3s). <kbd>Back</kbd> leaves any app.

### SCOPE

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/scope.png" width="200" alt="SCOPE around 146.520 MHz."><br><sub>SCOPE around 146.520 MHz.</sub></td></tr>
</table>

The band around the frequency you are on, as bars and a waterfall.

- <kbd>Up</kbd> / <kbd>Down</kbd>: move a quarter of the width.
- <kbd>P1</kbd> / <kbd>P2</kbd>: narrower or wider (kHz per bar).
- <kbd>OK</kbd>: go and listen to the strongest bar, on the VFO.

### SCAN, DUAL and FM

SCAN starts a scan on the home screen ([Scanning](#scan)). DUAL turns dual watch on or off. FM opens the [FM radio](#fm).

### REPEAT

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/repeat.png" width="200" alt="REPEAT before a list is sent: No list loaded."><br><sub>REPEAT before a list is sent: No list loaded.</sub></td></tr>
</table>

The five repeaters nearest you by GPS, with offset, tone, distance and direction. The list comes from the [Repeaters](https://wavexradio.com/repeaters) page over the cable; until then the app shows "No list loaded".

- <kbd>Up</kbd> / <kbd>Down</kbd>: choose.
- <kbd>P1</kbd> / <kbd>P2</kbd>: all, 2 m or 70 cm.
- <kbd>OK</kbd>: tune it in on the VFO, with its offset and tone.

### SAT

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/sat.png" width="200" alt="SAT before passes are sent."><br><sub>SAT before passes are sent.</sub></td></tr>
</table>

The next satellite passes over you, sent from the [Satellites](https://wavexradio.com/satellites) page; until then "No passes loaded". Pick a pass to follow it: the radio tunes the downlink with Doppler correction, and on the FM satellites <kbd>PTT</kbd> sends on the uplink with its tone.

- <kbd>Up</kbd> / <kbd>Down</kbd>: choose.
- <kbd>OK</kbd>: follow that pass.
- <kbd>Back</kbd>: the pass list.

### COMPASS and GPS

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/gps.png" width="200" alt="GPS: the simulator&#x27;s made-up fix."><br><sub>GPS: the simulator&#x27;s made-up fix.</sub></td><td align="center" valign="top" width="220"><img src="guide/compass.png" width="200" alt="COMPASS while moving."><br><sub>COMPASS while moving.</sub></td></tr>
</table>

GPS shows status, satellites, position, altitude, speed, heading and time. COMPASS shows the direction of travel; it needs you to move.

- <kbd>OK</kbd>: switch between the GPS page and the compass.
- <kbd>P1</kbd>: set the trip distance to 0.
- <kbd>P2</kbd>: type **My position** (used by REPEAT and TEXT when there is no fix).

The GPS is on while these apps are open. Settings \> GPS = Always keeps it on (the clock and the GPS lines on the home screen need it).

### RANGE

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/range.png" width="200" alt="RANGE on the 2 m band."><br><sub>RANGE on the 2 m band.</sub></td></tr>
</table>

Sweeps a whole band again and again and lists where signals were found.

- <kbd>P1</kbd> / <kbd>P2</kbd>: the band.
- <kbd>OK</kbd>: clear the list.
- <kbd>1</kbd>-<kbd>8</kbd>: listen to that one, on the VFO.

### DTMF

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/dtmf.png" width="200" alt="DTMF on 146.520."><br><sub>DTMF on 146.520.</sub></td></tr>
</table>

Each key sends its DTMF tone pair for a fifth of a second. Digits heard from other stations show under "Heard".

- <kbd>0</kbd>-<kbd>9</kbd>, <kbd>&&#35;42;</kbd>, <kbd>&#35;</kbd>: send that tone.

Only where the radio may transmit; elsewhere it says "No transmit here".

### COUNTER

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/counter.png" width="200" alt="COUNTER waiting for a radio."><br><sub>COUNTER waiting for a radio.</sub></td></tr>
</table>

Reads the frequency of a radio keyed up close by. Key the other radio up next to this one and wait for a steady (green) reading.

- <kbd>OK</kbd> when green: copy it to the VFO. The screen says "Keep it keyed" while it also reads the tone, then asks for a name to save it as a channel.

### CLOCK

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/clock.png" width="200" alt="CLOCK: stopwatch and timer."><br><sub>CLOCK: stopwatch and timer.</sub></td></tr>
</table>

- <kbd>OK</kbd>: start or stop the stopwatch. <kbd>&&#35;42;</kbd>: reset it.
- <kbd>&#35;</kbd>: start or stop the timer. <kbd>Up</kbd> / <kbd>Down</kbd>: its minutes. <kbd>P1</kbd>: reset it to 5:00.

Both keep going when you leave. The timer rings on any screen; any key stops it.

### TOOLS

<kbd>Up</kbd> / <kbd>Down</kbd> pick, <kbd>OK</kbd> opens, <kbd>Back</kbd> leaves.

- **Heard log**: every signal that held the squelch open for a second or more. <kbd>Up</kbd> / <kbd>Down</kbd>: older or newer.
- **Morse**: practice by ear. <kbd>OK</kbd> plays five letters and then shows them; <kbd>&&#35;42;</kbd> the speed. Nothing is transmitted.
- **Registers**: the radio chip's registers, read only. <kbd>Up</kbd> / <kbd>Down</kbd>: eight at a time.
- **Diagnostics**: the live, read-only page for fault reports (moved here in 10.3s). <kbd>OK</kbd> or <kbd>Back</kbd> returns to Tools.
- **Radio check**: with the cable in, it sends a hardware report to the [Radio check](https://wavexradio.com/check) page.
- **Website link**: connects to the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) over the cable.

### TEXT

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/text.png" width="200" alt="TEXT with no messages yet."><br><sub>TEXT with no messages yet.</sub></td></tr>
</table>

Short messages between radios running WaveX, on the frequency you are on. Bubbles show delivered or "Not Delivered"; it tries up to 8 times.

- <kbd>2</kbd>-<kbd>9</kbd>: letters, as on a phone keypad (press again for the next letter).
- <kbd>&#35;</kbd>: delete a letter. <kbd>P1</kbd>: clear.
- <kbd>OK</kbd>: send. With nothing typed, <kbd>OK</kbd> sends your position; the other radios show how far and which way.
- <kbd>&&#35;42;</kbd>: send a PING.
- <kbd>P2</kbd>: read aloud what is typed, or the last message received.

With Settings \> Caller ID on, messages are received only while TEXT is open. Settings \> Speak reads new messages aloud.

<a id="settings"></a>

## Settings

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/set1.png" width="200" alt="Settings, the first rows."><br><sub>Settings, the first rows.</sub></td></tr>
</table>

Open: <kbd>OK</kbd>, <kbd>Down</kbd> to the bottom row, <kbd>P2</kbd> to the gear, <kbd>OK</kbd>. <kbd>Up</kbd> / <kbd>Down</kbd> (or the knob) pick a row; <kbd>OK</kbd> or <kbd>P2</kbd> the next value, <kbd>P1</kbd> the one before; <kbd>Back</kbd> saves and goes home. Settings are kept when the radio is off.

| Row | What it does |
|---|---||
| Bluetooth | Its own page: Bluetooth on or off, its status and name, and a check of the module. For the fork's [UV-32 Link page](https://rockislander.github.io/wavex-uv32S/link.html) and My Radio on a phone. |
| Mode | Channels, VFO or FM radio. |
| Display | 2VFO or 1VFO. 2VFO shows the side in use and the other side in the lower card. 1VFO shows only the side in use, larger; dual watch still works. |
| Offset | Opens the offset screen (as holding <kbd>&#35;</kbd>). |
| Squelch | 0 (open) to 9. |
| Step | The VFO step: 5, 6.25, 12.5, 25, 100 kHz. |
| Modulation | Auto (AM in the air bands, FM elsewhere), Wide FM, Narrow FM (narrow transmit too), AM, USB. |
| FM watch | On: a call on your other side stops the FM radio while it lasts. |
| Monitor | On: the squelch stays open. |
| Size | Normal or Large text. |
| Colour | The colour theme: Cyan, Green, Yellow, White, Blue, AU Light, or Studio when you sent one. |
| TX power | Low, Mid, High. |
| GPS | App only (on while a GPS app is open) or Always. |
| Zone | Your time zone (US zones switch daylight saving by themselves). |
| Saver | Battery saver: after ten quiet seconds the receiver naps between short looks. The start of a call can be cut. |
| Prio | Makes the channel you are on the priority channel for scans, or Off. |
| CTCSS, DCS | Their own pages: the VFO's receive and transmit tone or code, Ch squelch, Auto detect. |
| Light | How long the screen stays lit: 15 s, 30 s, 60 s, Always. |
| Speak | Read new TEXT messages aloud. |
| Scan | Which channels a scan visits: All, Ham, GMRS, Air, Other. |
| Banks | The scan banks the scan visits, with their names (their own page; <kbd>&&#35;42;</kbd> renames the bank; none on = all channels). |
| Skips | How many channels are left out of scans. <kbd>OK</kbd> puts them all back. |
| WX alert | Listens now and then for the alert tone on the strongest NOAA weather channel. |
| Sq | The kind of squelch: Factory (as the stock radio) or Classic (signal strength only). |
| Roger | Off, Beep, or MDC (your MDC1200 ID) when you let go of PTT. |
| MDC ID | Your MDC1200 ID: type it with the digit keys on this row. |
| Caller ID | Off or MDC: show the MDC1200 IDs of stations heard. |
| 1750 Hz | A 1750 Hz tone at the start of each transmission. |
| Busy lock | No transmitting while a signal is heard. |
| Tail cut | Sends a tail when you let go so other radios close cleanly, and cuts the tails of others. |
| VOX | Off, or 1 (a loud voice) to 5 (a soft voice): talk to transmit. |
| Wide RX | The VFO receives 14-660 and 894-1850 MHz. Transmit does not change. |
| Audio | Receive level: Normal, Low, High. |
| TX | On, or Off: the radio never transmits. "Locked" on a listen-only build, "Wide" on a factory-range build. |
| Chip | Only for radios with the older 4819 radio chip: its own set-up or the one of 8.4. |
| Mic | Microphone level 1 to 5, or Auto. |
| Sound | Clear (as Baofeng's own firmware) or Classic. |
| Top knob | The knob changes Channels or Banks. |
| Beep | Off, Keys (a beep per key), Talk (a chirp before you transmit), Both. |
| DCS TX | DCS codes sent Normal or Invert. |
| Brightness | Its own page: 5 to 100 % with the knob, <kbd>Up</kbd> / <kbd>Down</kbd> or <kbd>P1</kbd> / <kbd>P2</kbd>. |
| S-meter | Its own page: the meter offset, 0 to 60 dB (default 42 dB), with the live noise reading. |
| Start-up | Only after a Studio start-up picture was sent: back to the WaveX start-up screen (press twice). |

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/set2.png" width="200" alt="Settings, further down."><br><sub>Settings, further down.</sub></td><td align="center" valign="top" width="220"><img src="guide/set5.png" width="200" alt="Settings: transmit rows."><br><sub>Settings: transmit rows.</sub></td><td align="center" valign="top" width="220"><img src="guide/set8.png" width="200" alt="Settings: the last rows."><br><sub>Settings: the last rows.</sub></td></tr>
<tr><td align="center" valign="top" width="220"><img src="guide/bt.png" width="200" alt="Settings &gt; Bluetooth."><br><sub>Settings &gt; Bluetooth.</sub></td></tr>
</table>

### Diagnostics (10.1s, in TOOLS from 10.3s)

TOOLS \> Diagnostics opens a live, read-only page for fault reports. It refreshes about four times a second. <kbd>OK</kbd> or <kbd>Back</kbd> returns to Tools. Lite has no TOOLS app, so Diagnostics is not in Lite. The frequency is the receive frequency (the repeater input while reverse is on). In FM broadcast, the rows below the frequency line are still the radio chip's: that chip is idle unless FM watch is listening on the other side, and the squelch lines are not used in FM.

| Line | Meaning |
|---|---|
| `FW 10.3s chip 4819 Auto` | Firmware version, radio chip ID (`00`) and set-up: `Auto` or `8.4` (only on a 4819), or `4829` for the other chip. |
| `CH 002 146.5200 FM A` | Channel or VFO, receive frequency, receive mode and side in use (above 1000 MHz the frequency has three decimals, e.g. `1296.200`). In FM broadcast the line reads `FM radio 94.9 A`. |
| `raw 123 sig 81 S5 -120dBm` | Raw `0x67` reading (low 9 bits), corrected reading after the S-meter offset, S level and dBm. Green while the squelch is open. |
| `nz 15 gl 0 batt 174` | Noise (`0x65`), glitch (`0x63`) and battery ADC (0-255). |
| `SQ 2 Factory OPEN th 123` | Squelch level, type (Factory or Classic), state (`OPEN`, `SHUT` or `MON` monitor) and threshold `th` (the factory open reading or the Classic threshold). |
| `RX T100.0 TX T100.0 TSQ` | Receive and transmit tone (`T` and Hz) or DCS code (`D` and three digits), or `off`. `TSQ` shows while the radio listens for the receive tone or code. |
| `0C:xxxx 68:xxxx 69:xxxx` | Chip status (`0C`: bit 1 chip squelch decision (Factory only), bit 10 tone found, bit 11 tail, bit 14 DCS code found, bit 15 inverted code found; on a code channel bit 10 is its 134.4 Hz turn-off code), tone measure (`68`: bit 15 clear = tone found, low 13 bits = Hz × 20.65) and DCS detect flag (`69`: bit 15 clear = code found). |
| `6A:xxxx 51:xxxx 52:xxxx` | Detected DCS code word (`6A`, low 12 bits), tone/DCS set-up (`51`) and tone/DCS filter word (`52`: from the tone table, `0049` for DCS, `828F` for the 134.4 Hz tail). |
| `67:xxxx 65:xxxx 63:xxxx` | Radio chip's raw reading, noise and glitch registers. |
| `00:xxxx 10:xxxx 78:xxxx` | Chip ID (`00`), set-up check (`10`: `007A` for the 4819 Auto set-up, `0318` for 4829 or 4819 8.4; another value means the chip was reset) and squelch threshold word (`78`). |

<a id="pc"></a>

## The PC pages

These pages talk to the radio. **On this scanner branch, use the fork's published pages to flash or update the firmware:** [Flasher](https://rockislander.github.io/wavex-uv32S/), [UV-32 Link](https://rockislander.github.io/wavex-uv32S/link.html) and [My Radio](https://rockislander.github.io/wavex-uv32S/radio.html). Do not use wavexradio.com/flash or wavexradio.com/link: they load the main WaveX firmware. The other pages below are on wavexradio.com and serve the main WaveX firmware.

You need the programming cable (the Baofeng two-pin K-plug USB cable, the one CHIRP uses), and Chrome or Edge on a computer. Close CHIRP first. Turn the radio on normally and leave it on the home screen: it answers the website by itself. The speaker is silent while the cable is in. On an Android phone, Chrome can use Bluetooth instead (Settings \> Bluetooth on).

| Page | What it is for |
|---|---||
| [Web flasher](https://rockislander.github.io/wavex-uv32S/) | Install or update this scanner build (fork page). |
| [Build your radio](https://wavexradio.com/build) | Main WaveX firmware only: choose a preset (Full, Listen-only with transmit locked, or Lite), or your own apps, and the transmit range. |
| [Channel editor](https://wavexradio.com/channels) | Main WaveX firmware channel editor: make or import a channel list (CHIRP CSV) and send it to the radio. |
| [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) | The fork's channel, scan bank, repeater and satellite editors; what is on the radio, the channel list read back, the Heard log, a backup of the memory chip. |
| [Repeaters](https://wavexradio.com/repeaters) | Send a repeater list for REPEAT. |
| [Satellites](https://wavexradio.com/satellites) | Send satellite passes for SAT. |
| [Studio](https://wavexradio.com/studio) | Start-up picture, colours, sounds, call sign, side keys. |
| [Radio check](https://wavexradio.com/check) | A hardware report and the known issues for your radio. |
| [UV-32 Link](https://rockislander.github.io/wavex-uv32S/link.html) | The fork's radio page over Bluetooth from a PC: live status, keypad, channels, update (TEXT is removed from this build). |
| [Try it](https://wavexradio.com/try) | The emulator: this firmware in your browser. |

<a id="trouble"></a>

## Troubleshooting

Find what you see. For a fault report, open TOOLS \> Diagnostics for the live numbers, or TOOLS \> Radio check with the cable in and the [Radio check](https://wavexradio.com/check) page, and post the report in a [GitHub issue](https://github.com/uv32-wavex/wavex-uv32/issues/new/choose).

<details>
<summary>PTT does nothing and the screen says &quot;No TX here&quot;</summary>

The frequency is outside the transmit bands (see [Talking](#talk)), the repeater offset takes it outside, or the channel is listen only. GMRS 8-14, MURS and CB are receive only on the standard build.

</details>

<details>
<summary>&quot;TX off: Settings &gt; TX&quot; or &quot;TX locked: this build&quot;</summary>

Settings \> TX is Off: set it On. "Locked" means the firmware was built listen only: build again at [Build your radio](https://wavexradio.com/build) and flash it.

</details>

<details>
<summary>&quot;Busy&quot; when I press PTT</summary>

Busy lock is on and a signal is heard. Wait, or Settings \> Busy lock = Off.

</details>

<details>
<summary>The transmission stopped: &quot;3 min limit&quot;</summary>

One press can last 3 minutes. Let go of PTT and press again.

</details>

<details>
<summary>The keys do nothing: &quot;Locked: hold *&quot;</summary>

The keys are locked. Hold <kbd>&&#35;42;</kbd> to unlock. PTT still works while locked.

</details>

<details>
<summary>The radio keys up by itself</summary>

An earbud or adapter in the jack can short the talk line. Use a 3.5 mm-only adapter, or set Settings \> TX = Off for listening only.

</details>

<details>
<summary>No sound</summary>

- Unplug the programming cable: the speaker is muted while it is in.
- Turn the volume knob up; check Settings \> Audio.
- Lower the squelch (<kbd>P1</kbd>), or turn Settings \> Monitor On to hear the channel.
- "TSQ" on the detail line: the squelch waits for a tone or code. On the VFO set Settings \> CTCSS / DCS Receive to Off (<kbd>&#35;</kbd>); for channels, Settings \> CTCSS \> Ch squelch decides.

</details>

<details>
<summary>The screen stays dark after a key</summary>

When the screen is dark, the first key press only turns the light on. Settings \> Light sets how long it stays on.

</details>

<details>
<summary>A frequency will not take</summary>

Type six digits. Without Wide RX the VFO takes 100 to 600 MHz; Settings \> Wide RX adds 14-660 and 894-1850 MHz.

</details>

<details>
<summary>Scan skips channels</summary>

Channels left out with <kbd>Back</kbd> stay out: Settings \> Skips, <kbd>OK</kbd> puts them back. Also check Settings \> Scan (the group) and the selected scan banks.

</details>

<details>
<summary>Dual watch never switches</summary>

It needs a squelch above 0 and the two sides on different frequencies.

</details>

<details>
<summary>&quot;No offset here&quot; when holding Back</summary>

Reverse needs a repeater offset on this channel or VFO frequency. Hold <kbd>&#35;</kbd> to set one.

</details>

<details>
<summary>REPEAT says &quot;No list loaded&quot;, SAT says &quot;No passes loaded&quot;</summary>

Send the lists from [Repeaters](https://wavexradio.com/repeaters) and [Satellites](https://wavexradio.com/satellites). "All past: get new ones" in SAT: send new passes.

</details>

<details>
<summary>No clock on the home screen</summary>

The clock comes from the GPS. Set Settings \> GPS = Always and wait for a fix.

</details>

<details>
<summary>FM radio or NOAA weather is silent</summary>

Older UV-32s needed 8.2 or later for the FM radio. NOAA on radios with the older 4819 radio chip is a known issue: the [Radio check](https://wavexradio.com/check) page shows which chip yours has.

</details>

<details>
<summary>The web page cannot find the radio</summary>

- Use Chrome or Edge on a computer. Close CHIRP and any other serial program.
- Push the plug fully into the radio; try another USB port; reinstall the CH340 driver.
- Leave the radio on its home screen. With Bluetooth paired, turn Bluetooth off first.

</details>

<details>
<summary>Loading the firmware stopped part way</summary>

Turn the radio off and on and run the [fork web flasher](https://rockislander.github.io/wavex-uv32S/) again. The update loader is never overwritten, so a new load always starts cleanly.

</details>

<details>
<summary>Can I go back to the original firmware?</summary>

No. The UV-32 cannot give a copy of its original firmware, so there is no way back to stock. You can always load any WaveX version again.

</details>

---

WaveX is free, open-source firmware (GPL-3.0). Not affiliated with Baofeng. Transmit only where you are licensed to.
