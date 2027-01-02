# Using WaveX Scanner on the UV-32

> This guide covers the `wavex_scanner` branch: WaveX 10.4scan6, receive-only. The talk button, transmit settings, TEXT, the DTMF app, speech and VOX are removed. See [SCANNER.md](SCANNER.md) for what changed from the main WaveX firmware.
>
> **To flash or update this build, use the fork's pages:** [Flasher](https://rockislander.github.io/wavex-uv32S/), [UV-32 Link](https://rockislander.github.io/wavex-uv32S/link.html), [My Radio](https://rockislander.github.io/wavex-uv32S/radio.html). Do not use wavexradio.com/flash or wavexradio.com/link: those load the main WaveX firmware.

For WaveX 10.4scan6 on the Baofeng UV-32. This guide covers what each key does, how to switch between channels, the VFO, sides A and B and the FM radio, every app and setting, and what to do when something does not work. The screens show the radio. This build only receives. The main WaveX firmware guide is at [wavexradio.com/guide](https://wavexradio.com/guide).

**Contents:** [The keys](#keys) · [The home screen](#home) · [How do I ...](#howto) · [Channels, scan banks and the VFO](#channels) · [Scanning](#scan) · [Sides A and B, dual watch](#ab) · [FM broadcast radio](#fm) · [The apps](#apps) · [Diagnostics](#diag) · [Settings](#settings) · [The PC pages](#pc) · [Troubleshooting](#trouble)

<a id="keys"></a>

## The keys

The numbers on the photo match the table. "Press" is a short press on the home screen. "Hold" means keep the key down for about 0.7 seconds; when you hold a key, its normal press does not happen. The two side keys under the talk button have no print on them: this guide calls them the upper and the lower side key.

<p><img src="guide/keys.jpg" width="360" alt="The UV-32 with numbered markers on its keys, knobs and side keys"></p>

*The UV-32 with WaveX: the keys and knobs, numbered as in the table.*

| Key | Press | Hold |
|---|---|---|
| 1 <kbd>PTT</kbd> (talk button) | Does nothing in this build. The radio only receives. | - |
| 2 Upper side key | Channels and the VFO, one or the other. From the FM radio: back to where you were. | The channel menu: find, save, rename, bank, delete. |
| 3 Lower side key | The FM broadcast radio on or off. | - (a Studio job, if you gave it one). |
| 4 <kbd>OK</kbd> | The apps. | - |
| 5 <kbd>Back</kbd> | On the VFO: the next tuning step. While typing: deletes. During a channel scan: leaves this channel out from now on (skip). | Reverse on or off (listen on the repeater's input). |
| 6 <kbd>Up</kbd> &nbsp; 7 <kbd>Down</kbd> | The next or previous channel, or one step on the VFO. FM radio: 0.1 MHz. While scanning: on to the next one now, and the scan goes on. In lists: move. | Keeps going. |
| 8 <kbd>P1</kbd> | Squelch down. FM radio: seek down. During a channel scan: locks this channel out until power off. | Dual watch on or off (in 4VFO: 4VFO watch on or off). |
| 9 <kbd>P2</kbd> | Squelch up. FM radio: seek up. | Monitor on or off (the squelch stays open). |
| 10 <kbd>0</kbd>-<kbd>9</kbd> | Type a frequency (VFO) or a channel number (channels). In the apps: open that app on the page. | - |
| 11 <kbd>*</kbd> | Swap sides A and B (in 4VFO: next slot A-D). | Lock or unlock the keys. |
| 12 <kbd>#</kbd> | Scan on or off. FM radio: scan for stations. | The repeater offset screen. |
| 13 Top knob | Turn: the next or previous channel, or one step on the VFO (or the next scan bank, when Settings \> Top knob = Banks and you are on channels). FM radio: the next or previous saved station (0.1 MHz when none are saved). In lists: move like Up and Down. | - |
| 14 Volume knob | Turns the radio on and off, and sets the volume. | - |

The holds of <kbd>*</kbd>, <kbd>#</kbd>, <kbd>Back</kbd>, <kbd>P1</kbd> and <kbd>P2</kbd> work on the home screen. The holds of <kbd>#</kbd>, <kbd>Back</kbd>, <kbd>P1</kbd> and <kbd>P2</kbd> do not work while you type or in the FM radio. When the keys are locked, only holding <kbd>*</kbd> works: the other keys and the top knob just show "Locked: hold *". [Studio](https://wavexradio.com/studio) can give the two side keys other jobs.

<a id="home"></a>

## The home screen

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/home_callouts.png" width="200" alt="The home screen with numbered callouts"><br><sub>The home screen on channel 2, a signal heard, the GPS on, and scan banks 1, 4 and 12 selected.</sub></td></tr>
</table>

1. **Clock**, 12-hour, from the GPS. It shows while the GPS is on and knows the time (Settings \> GPS = Always keeps it on).
2. **GPS pin**: green with a fix, grey while it looks for satellites. Only while the GPS is on.
3. **Signal bars**: how strong the signal is.
4. **Battery**: the icon and the charge percentage beside it.
5. **Channel name**. On the VFO: "VFO" and the tuning step, or the name of a saved channel on that frequency. In FM radio it is the saved station's name (or "FM broadcast"), in larger text. Short messages appear here in orange for a moment.
6. **Dot**: green while a signal is heard, and in FM radio. Dark when the squelch is shut.
7. **Frequency** in MHz.
8. **CH 002**, **VFO** or **FM RADIO** (blue). In FM radio, the preset number (P3, P12) and a live **ST** or **MONO** pill follow the blue pill when the tuned frequency is a saved station.
9. **SQ 2**: the squelch level, 0 to 9, or **MON** while the squelch is held open (orange).
10. **A** or **B**: the side in use. In its place: **LOCK** (red) when the keys are locked, **REV** in reverse, **DUAL** with dual watch on.
11. **S-meter**: a bar with a scale: S values above it (S1, S3, S5, S7, S9, +20 and +40) and dBm values below it (-140 to -60). In FM broadcast the bar follows the FM chip's reading and has a slim red bar through the middle that follows the FM signal level (the FM chip has no audio meter of its own). In 2VFO the FM meter sits higher, without the "FM SIGNAL" label, to leave room for the larger RDS text; 1VFO shows "FM SIGNAL" instead of numbers. Below the meter, RDS shows the station name (white) and programme type (dim, at the right), then the radio text, in the medium font. While FM watch plays the other side's voice, the voice S-meter and voice audio bar take over: in 2VFO the compact meter at row 140 with ticks only, in 1VFO the meter at row 209 with S numbers and no dBm labels. The RDS station name, programme type and radio text stay below it, dimmed, and come back to full brightness with the music. While voice audio is heard, a slim red bar through the middle of the S-meter shows the voice audio level; it is empty when the squelch is shut.
12. **S reading**: S0 to S9, then S9+10 and up.
13. **Detail line**: the mode (FM, NFM, AM, USB), the repeater offset (+0.6, -5.0), the tone: T100.0 is a tone you set, A and a tone is the tone measured from the repeater, D023 a DCS code. TSQ: the squelch waits for a tone or code. "skip" or "lock" (left out of scans) on a channel without an offset, or VHF / UHF on the VFO.
14. **The other side**: what side B (or A) is on. <kbd>*</kbd> swaps.
15. **GPS lines**: speed, heading and local time, and the current coordinates (latitude and longitude, four decimal degrees, with N/S/E/W) when there is a fix, while the GPS is on. Both lines stay in the small font at the Large text setting so they fit.
16. **Scan bank numbers**: all 15 bank numbers show at the top under the status bar as plain text, also when a bank has a name (in FM radio the top band is blank and the card starts at the top of the screen, for the larger station name). A bank that is on for scan is white; a bank that is off is dim. All 15 are dim when no bank is selected (All channels). While a channel scan runs, the names (or numbers, if a bank has no name) of the banks on for scan show in white text under the SCANNING word, with no badge behind them. Bank names show only while scanning.

**2VFO, 1VFO and 4VFO.** Settings \> Display picks the home screen: **2VFO** shows the side in use and the other side in the lower card; **1VFO** shows only the side in use, larger, with no lower card; **4VFO** (works in Channels and VFO; selecting it in FM leaves FM for VFO) shows four VFO slots A-D in a 2 x 2 grid, with one active slot (blue border) and the other three watched. In Channels mode the Mode setting stays Channels and the grid works on the active slot. Dual watch still works in 2VFO and 1VFO, and <kbd>*</kbd> still swaps the sides there. In 4VFO, <kbd>*</kbd> cycles the active slot A-D; Up/Down, the knob and digit entry tune that slot. The active tile shows **RX** when a signal opens the squelch; a watched tile shows **LOOK** in orange while it is sampled. An empty slot shows `---.---` and **EMPTY**; its first knob step seeds it at 146.520 MHz and then steps from there. Each tile shows the shared squelch/monitor state (**SQ** or **MON**) and receive mode; VFO settings (step, squelch, tone/code, reverse, wide RX) are shared by all four slots.

<a id="howto"></a>

## How do I ...

| To | Do this |
|---|---|
| Switch between channels and the VFO | Press the upper side key. |
| Go to the next channel | <kbd>Up</kbd> or <kbd>Down</kbd>, or turn the top knob. In FM radio, the top knob goes to the next saved station. |
| Choose scan banks | Settings \> Banks: <kbd>Up</kbd>/<kbd>Down</kbd> picks a bank, <kbd>OK</kbd>, <kbd>P1</kbd> or <kbd>P2</kbd> turns it on or off, <kbd>#</kbd> turns all off (scan all channels). Press <kbd>*</kbd> to type the bank's name (up to 8 letters): <kbd>2</kbd>-<kbd>9</kbd> letters, <kbd>0</kbd> space, <kbd>1</kbd> . , - /, <kbd>*</kbd> digits, <kbd>#</kbd> deletes, <kbd>OK</kbd> saves, <kbd>Back</kbd> cancels; an empty name clears it. Or set Settings \> Top knob = Banks and turn the knob to step through single banks. |
| Swap sides A and B | Press <kbd>*</kbd>. On a channel, its settings come with it: receive tone or code, repeater offset and receive mode. In 4VFO, <kbd>*</kbd> goes to the next slot A-D instead. |
| Show one larger VFO (1VFO) | Settings \> Display: 2VFO or 1VFO. |
| Use four VFO slots (4VFO) | Settings \> Display: 4VFO (works in Channels and VFO; selecting it in FM leaves FM for VFO). <kbd>*</kbd> cycles the active slot A-D; Up/Down, the knob or digits tune it; hold <kbd>P1</kbd> turns the 4VFO watch on or off. |
| Type a frequency | On the VFO, type six digits: <kbd>1</kbd><kbd>4</kbd><kbd>6</kbd><kbd>5</kbd><kbd>2</kbd><kbd>0</kbd> is 146.520 MHz. |
| Type a channel number | On channels, type three digits: <kbd>0</kbd><kbd>0</kbd><kbd>2</kbd> is channel 2. |
| Scan | <kbd>#</kbd> starts and stops. During a channel scan, <kbd>Back</kbd> leaves that channel out from now on (skip), and <kbd>P1</kbd> locks it out until power off. |
| Change the squelch | <kbd>P1</kbd> lower, <kbd>P2</kbd> higher. |
| Monitor (open the squelch) | Settings \> Monitor = On, squelch 0, or hold <kbd>P2</kbd>. |
| Lock the keys | Hold <kbd>*</kbd>. Hold it again to unlock. |
| Listen to FM broadcast radio | Press the lower side key. Press it again to leave. |
| Open the apps | <kbd>OK</kbd>. |
| Open Settings | <kbd>OK</kbd>, then go down to the dock at the bottom, pick SETUP (the gear) with <kbd>P1</kbd> / <kbd>P2</kbd>, <kbd>OK</kbd>. |
| Turn dual watch or 4VFO watch on or off | Hold <kbd>P1</kbd>, or the DUAL app. In 4VFO this turns the 4VFO watch on or off; in 2VFO and 1VFO it is dual watch. |
| Set a repeater offset | Hold <kbd>#</kbd>, type the offset in kHz, <kbd>Up</kbd> for +, <kbd>Down</kbd> for -, <kbd>OK</kbd> saves. |
| Set a CTCSS tone or DCS code | On the VFO: Settings \> CTCSS or DCS, then Receive. A channel keeps its own tone or code; Settings \> CTCSS or DCS \> Ch squelch decides whether channels listen for theirs. |
| Listen on a repeater's input | Hold <kbd>Back</kbd> (reverse). Again to stop. |
| Change the VFO step | Press <kbd>Back</kbd> on the VFO. |
| Save the VFO as a channel | Hold the upper side key, pick **Save as channel**, type a name, <kbd>OK</kbd>. |

<a id="channels"></a>

## Channels, scan banks and the VFO

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/find.png" width="200" alt="Find: 2 then 6 finds every name with &quot;2M&quot; or &quot;CM&quot; in it."><br><sub>Find: 2 then 6 finds every name with &quot;2M&quot; or &quot;CM&quot; in it.</sub></td><td align="center" valign="top" width="220"><img src="guide/savename.png" width="200" alt="Typing the name of a channel."><br><sub>Typing the name of a channel.</sub></td></tr>
</table>

**Channels.** WaveX starts with a short built-in list (calling frequencies, GMRS, MURS, weather and a few more). Your own list (up to 990 channels) goes on from the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) over the cable or Bluetooth, from a CHIRP export or a list you make there. It stays through firmware updates.

**Scan banks.** A channel can be in one of 15 scan banks. In Settings \> Banks you name each bank (up to 8 letters) and turn banks on or off. The scan visits only the channels in the selected banks. A channel in no bank is scanned only when no bank is selected. When no bank is selected at all, the scan visits all channels. The home screen shows the 15 bank numbers at the top as plain text (also when named): white for banks on for scan, dim for banks off (all dim when no bank is selected). In FM radio the bank numbers are hidden. Settings \> Top knob = Banks steps the top knob through single banks (All, 1 to 15) when you are on channels, and the top numbers change at once. On the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) Channels tab, the **Scan banks** card turns banks on or off, names the banks (up to 8 letters), edits which channels are in each bank, and sends or reads the bank names and the bank selection over the link.

**The VFO** tunes any frequency. Type it with six digits, or step with <kbd>Up</kbd> and <kbd>Down</kbd>. <kbd>Back</kbd> changes the step: 5, 6.25, 12.5, 25 or 100 kHz. Without Wide RX the VFO covers 100 to 600 MHz.

### The channel menu

Hold the upper side key on the home screen. <kbd>Up</kbd> and <kbd>Down</kbd> pick a row, <kbd>OK</kbd> opens it, <kbd>Back</kbd> leaves.

- **Find channel**: type the name on the keys, one press per letter, as on a phone keypad (<kbd>2</kbd> = A, B or C). <kbd>Up</kbd> / <kbd>Down</kbd> pick from what is found, <kbd>OK</kbd> goes there, <kbd>#</kbd> deletes a key.
- **Rename** (on a channel) or **Save as channel** (on the VFO): type the name. <kbd>2</kbd>-<kbd>9</kbd> letters (press again for the next letter), <kbd>0</kbd> a space, <kbd>1</kbd> . , - /, <kbd>*</kbd> switches to digits, <kbd>#</kbd> deletes, <kbd>OK</kbd> saves. With no name the frequency becomes the name. The repeater offset, receive tone or code and bank go with it.
- **Its bank**: the scan bank of this channel (None or Bank 1-15, with its name if it has one). <kbd>OK</kbd> or <kbd>P2</kbd> next, <kbd>P1</kbd> previous; it is kept when you leave.
- **Delete**: <kbd>OK</kbd>, then <kbd>OK</kbd> again at "Sure? OK again". The last channel stays.

### Repeater offset and reverse

Hold <kbd>#</kbd> on the home screen (or Settings \> Offset). Type the offset in kHz (600, 5000): <kbd>Up</kbd> = +, <kbd>Down</kbd> = -, <kbd>OK</kbd> saves, <kbd>#</kbd> goes back to the list's value (on the VFO: automatic), <kbd>Back</kbd> deletes a digit or leaves. The screen shows the receive frequency (**RX**) and the repeater input (**IN**). Each channel keeps its own offset; on the VFO, with nothing typed, the band plan sets it (2 m: ±600 kHz, 440-445 MHz: +5 MHz).

Hold <kbd>Back</kbd> on the home screen to turn reverse on or off. Reverse listens on the repeater's input (the frequency shown as IN); **REV** shows on the home screen in place of A or B. Reverse needs a repeater offset on the channel or VFO frequency.

### CTCSS and DCS

On the VFO, Settings \> CTCSS or DCS sets what the squelch listens for.

- **Receive**: the squelch opens only for that tone or code. <kbd>OK</kbd>, <kbd>P1</kbd> and <kbd>P2</kbd> change the value, <kbd>#</kbd> turns it off, and digits type it: <kbd>8</kbd><kbd>8</kbd><kbd>5</kbd> is 88.5, <kbd>1</kbd><kbd>0</kbd><kbd>0</kbd><kbd>0</kbd> is 100.0, and a DCS code is typed by its three digits (for example <kbd>0</kbd><kbd>2</kbd><kbd>3</kbd>). On the DCS page, <kbd>*</kbd> switches between normal and inverted codes (N or I).
- **Ch squelch**: On or Off. It says whether channels listen for their own tone or code.
- **Auto detect**: On or Off. When On, it measures the tone or DCS code that the repeater sends. If the channel or VFO has no tone or code set, the detail line shows what it found with **A** (or **AD** for DCS).

A channel uses its own tone or code. Receive tone and code work for listening only; there is no transmit tone or code in this build.

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/ctcss_home.png" width="200" alt="The VFO with offset -0.6 and tone T100.0."><br><sub>The VFO with offset -0.6 and tone T100.0.</sub></td><td align="center" valign="top" width="220"><img src="guide/reverse.png" width="200" alt="Reverse (hold Back): REV."><br><sub>Reverse (hold Back): REV.</sub></td></tr>
</table>

<a id="scan"></a>

## Scanning

While the scan looks for a signal, the screen shows **SCANNING** in large orange text where the channel name and frequency go. The word stays steady while the scan hops. It is hidden while an app or Settings is open. During a channel scan, the scan banks selected in Settings \> Banks show below the word as plain white names (or numbers when a bank has no name), with no badge behind them. They show only while the word shows: not while a signal is held, not when no bank is selected, and not on a VFO scan. When a signal stops the scan, the channel name and frequency come back; when the signal ends, SCANNING comes back after the time set in Settings \> Delay (3 seconds by default).

<kbd>#</kbd> on the home screen starts the scan, or the SCAN app in the dock. On channels it goes through the channels in the selected scan banks (or all channels when no bank is selected); on the VFO it steps through frequencies. If no allowed channel is in the selected banks, the scan stays off and shows "No channels to scan".

- <kbd>Up</kbd> / <kbd>Down</kbd>: on to the next one now; the scan goes on.
- <kbd>Back</kbd> (during a channel scan): leave this channel out from now on ("Skipped"). Settings \> Skips shows how many are left out; <kbd>OK</kbd> there puts them all back.
- <kbd>P1</kbd> (during a channel scan): lock this channel out until power off ("lock"). Settings \> Skips counts lockouts with the skipped channels, and <kbd>OK</kbd> clears both.
- <kbd>#</kbd> or any other key: stop.
- Settings \> Scan: only some channels: All, Ham, GMRS, Air or Other.
- Settings \> Prio: the channel you are on becomes the priority channel; the scan looks at it often, but only when it is in the scan list (in the selected banks, allowed by Settings \> Scan, not skipped or locked out). Press it again to turn it off.
- Settings \> Delay: Off, 1, 2, 3, 4 or 5 seconds (default 3 s). In Resume Normal and Carrier it is how long the scan stays after a signal drops. In Resume Time it is how long the scan stays on a signal before it moves on.
- Settings \> Resume: **Normal** stops only when the squelch opens on its own terms (a tone or code channel stops only on a match); **Carrier** stops on any carrier, even when a tone or code does not match (the audio still follows the squelch); **Time** stays for the Delay and then moves on even if the signal goes on (with Delay Off it never holds).
- Settings \> Speed: **Normal** is the default and keeps the 8 ms look. **Fast** looks every 4 ms and gives the chip the same squelch settle time as Normal (6 looks of 4 ms instead of 3 of 8 ms with Factory squelch, 2 instead of 1 with Classic; the carrier wait, hang, Delay and tone waits also keep their seconds). The move-on look comes one look earlier, so channels without a signal are passed a little faster (an empty Factory channel takes about 29 ms instead of 32 ms, about 1/7 more hops a second; Classic about 12.5 ms instead of 16 ms, 1/3 more), and the squelch opens sooner once a signal is there.
- TOOLS \> Diagnostics shows **HOP** (scan hops a second) and **PASS** (average main-loop pass time). Start a scan, open TOOLS \> Diagnostics, and compare runs taken with the same settings. With Fast, HOP is a little higher and PASS stays near the same.

<a id="ab"></a>

## Sides A and B, dual watch

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/sideb.png" width="200" alt="Side B in use: the VFO, with side A (2M CALL) in the lower card."><br><sub>Side B in use: the VFO, with side A (2M CALL) in the lower card.</sub></td><td align="center" valign="top" width="220"><img src="guide/dual.png" width="200" alt="Dual watch on: the DUAL pill."><br><sub>Dual watch on: the DUAL pill.</sub></td></tr>
</table>

The radio has two sides, A and B. Each keeps its own channel or VFO frequency. When a side is on a channel, the whole channel comes with it: its name, CTCSS tone or DCS code (and polarity), repeater shift and receive mode. All of these change with the side when you swap. <kbd>*</kbd> swaps them; the lower card shows the side you are not on. In the **1VFO** display (Settings \> Display) the lower card is hidden and only the side in use shows, larger.

**Dual watch** (hold <kbd>P1</kbd>, or the DUAL app) listens to the other side between looks at yours. When a signal comes on the other side, that side becomes the one in use. It needs a squelch above 0, and the two sides on different frequencies. It works in both displays: 2VFO and 1VFO.

**4VFO** (Settings \> Display = 4VFO; works in Channels and VFO, and selecting it in FM leaves FM for VFO) holds four VFO slots A-D. In Channels mode the Mode setting stays Channels and the grid works on the active slot; leaving 4VFO for 2VFO or 1VFO restores the selected channel and its tuning. One slot is active; the other three are watched in turn (round-robin, skipping the active slot, empty slots and slots on the active frequency; the sampled tile shows orange LOOK, but saver watch windows skip that repaint until a promotion). When a signal stays on a watched slot for two looks, that slot becomes active; after a signal opens the active slot the watch waits about three seconds of quiet before looking again. A key during a look first returns to the active slot. Hold <kbd>P1</kbd> or use the DUAL app to turn the 4VFO watch on or off. With the battery saver on, the watch naps between wake windows: windows alternate the active slot and the next watched slot in turn, and a watched signal for two looks promotes that slot and ends the nap. The four slots and the active slot are saved on their own flash page (`0x0801F800`) and survive power off; the first version keeps shared VFO settings for all slots. <kbd>#</kbd> in Channels scans channels in the normal layout and stopping returns to the grid; in VFO it scans the VFO and stopping returns to the grid. FM hides the grid and returns to it; the upper side key switches Channels and VFO with the grid kept in both.

**FM watch** (Settings \> FM watch): while the FM radio plays, the radio keeps listening on your other side. When someone talks there, the music stops and you hear them; it comes back about 2.5 seconds after they stop. While FM watch plays the other side's voice, the red voice audio bar in the middle of the S-meter shows its level. The voice S-meter takes the FM meter slot and the last RDS station name, programme type and radio text stay below it, dimmed. When the music comes back, the same RDS text shows in full brightness again (RDS is not reset). With FM watch off, the radio chip sleeps fully while the FM chip plays, which saves battery; leaving FM or turning FM watch on wakes it.

<a id="fm"></a>

## FM broadcast radio

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/fm.png" width="200" alt="The FM radio."><br><sub>The FM radio (screenshot before the 10.4scan FM screen changes; RDS now shows below the signal meter).</sub></td></tr>
</table>

Press the lower side key (or Settings \> Mode). 87.5 to 108 MHz on the radio's own FM chip.

- <kbd>Top knob</kbd>: the next or previous saved station, in list order (P1 to P64), wrapping at the ends. Off the list, it goes to the nearest saved station in that direction. With no saved stations it steps 0.1 MHz.
- <kbd>Up</kbd> / <kbd>Down</kbd>: 0.1 MHz.
- <kbd>P2</kbd> / <kbd>P1</kbd>: seek up or down to the next station; again stops.
- <kbd>#</kbd>: scan, stopping on each station for a few seconds.
- Digits: <kbd>9</kbd><kbd>2</kbd><kbd>5</kbd> is 92.5, <kbd>1</kbd><kbd>0</kbd><kbd>1</kbd><kbd>5</kbd> is 101.5.
- Saved stations (10.4scan): add up to 64 stations on the fork's My Radio page, **FM Radio** tab: name (up to 12 characters), frequency (87.5 to 108.0 MHz, 0.1 MHz steps) and **Force mono**, then send them to the radio. You can also save the tuned station on the radio itself: hold the top side key in FM radio. The name card shows the default name dim: the RDS station name if the station sends one, else `FM 92.5`. Press OK with no name to save the default, or type another name with the keys (2 to 9: letters, `*`: digits, `#`: delete; up to 12 characters). Hold the top side key on a saved station and press OK twice to remove it. Back cancels. The radio writes the same list, so My Radio Read and Send keep in sync. The scan bank numbers are hidden in FM radio. When the tuned frequency is a saved station, its name shows in larger text at the top of the screen, the preset number (P3, P12; the list order) shows beside FM RADIO, and **Force mono** sets the FM chip to mono. The pill after FM RADIO shows **ST** for a stereo station and **MONO** for mono.
- Stations that send RDS: the station name (PS) and programme type (PTY) show below the signal meter in the medium font (PS white at the left, PTY dim at the right; the station-name line shows only the station name), and radio text (up to 64 characters) shows below them in the medium font, up to 18 characters at a time, scrolling when it is longer. The station name appears when the whole name is received twice without a change; the radio text appears when the whole text is received twice without a change, and the last text stays until the next one is in. This keeps weak-signal errors and mixed groups from garbling the text or moving the song title into the station-name line. Accented letters show as plain letters; other special characters show as their plain form or a space. RDS clears when you tune to another station.
- The red bar through the middle of the FM signal meter follows the FM signal level. It is not a sound reading: the FM chip has no audio meter. In 2VFO the FM meter sits higher and has no "FM SIGNAL" label, to make room for the larger RDS text; 1VFO keeps the label.
- <kbd>*</kbd>: leave the FM radio and swap sides (or, with 4VFO display, return to the grid on the next slot). The lower side key again: back where you were.

With FM watch on, a call on your other side stops the music while it lasts. While it plays, the screen shows the voice S-meter and voice audio bar for that voice, and the last RDS station name, programme type and radio text stay below it, dimmed. When the music returns, the same RDS text shows in full brightness again.

<a id="apps"></a>

## The apps

<kbd>OK</kbd> on the home screen opens the apps: up to two pages of nine, and a dock of four at the bottom (RADIO, SCAN, GPS, SETUP).

- <kbd>1</kbd>-<kbd>9</kbd>: open that app on this page. <kbd>0</kbd>: the next page.
- <kbd>Up</kbd> / <kbd>Down</kbd> / <kbd>P1</kbd> / <kbd>P2</kbd>: move; <kbd>OK</kbd> opens; <kbd>Back</kbd>: home. The top knob moves one app at a time.
- Page 1: SCOPE, REPEAT, SAT, FM, DUAL, COMPASS, RANGE, COUNTER, CLOCK.
- Page 2: TOOLS (<kbd>1</kbd>), CLOSE (<kbd>2</kbd>).
- Dock: RADIO goes home; SCAN starts a scan; GPS opens GPS; SETUP opens Settings.

These apps are in the default build. A build made with `WX_PAGER=1` also adds the **PAGER** app (POCSAG pager receive) at place 7 on page 1: page 1 is then SCOPE, REPEAT, SAT, FM, DUAL, COMPASS, PAGER (<kbd>7</kbd>), RANGE, COUNTER, and page 2 is CLOCK (<kbd>1</kbd>), TOOLS (<kbd>2</kbd>), CLOSE (<kbd>3</kbd>). <kbd>Back</kbd> leaves any app.

### SCOPE

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/scope.png" width="200" alt="SCOPE around 146.520 MHz."><br><sub>SCOPE around 146.520 MHz.</sub></td></tr>
</table>

The band around the frequency you are on, as bars and a waterfall. The bars use the same S-meter scale as the home screen: the noise floor is a low band near the bottom, signals rise with strength, and the bars turn red from about S9. The waterfall is dark blue for quiet and yellow to red for strong signals.

- <kbd>Up</kbd> / <kbd>Down</kbd>: move a quarter of the width.
- <kbd>P1</kbd> / <kbd>P2</kbd>: narrower or wider (kHz per bar).
- <kbd>OK</kbd>: go and listen to the strongest bar, on the VFO.

### SCAN, DUAL and FM

SCAN (in the dock) starts a scan on the home screen ([Scanning](#scan)). DUAL turns the 4VFO watch on or off in 4VFO (Channels or VFO), and dual watch on or off in 2VFO/1VFO. FM opens the [FM radio](#fm).

### REPEAT

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/repeat.png" width="200" alt="REPEAT before a list is sent: No list loaded."><br><sub>REPEAT before a list is sent: No list loaded.</sub></td></tr>
</table>

The five repeaters nearest you, with offset, tone, distance and direction. The list comes from the Repeaters tab of the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) page; until then the app shows "No list loaded". REPEAT uses the GPS fix; with no fix it uses My position if you set one, then the last known position, or shows "Waiting for GPS".

- <kbd>Up</kbd> / <kbd>Down</kbd>: choose.
- <kbd>P1</kbd> / <kbd>P2</kbd>: all, 2 m or 70 cm.
- <kbd>OK</kbd>: tune it in on the VFO, with its offset and tone.

### SAT

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/sat.png" width="200" alt="SAT before passes are sent."><br><sub>SAT before passes are sent.</sub></td></tr>
</table>

The next satellite passes over you, sent from the Satellites tab of the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) page; until then "No passes loaded". SAT needs the GPS clock: until it has the time, it shows "Waiting for GPS time". Pick a pass to follow it: the radio tunes the downlink with Doppler correction and shows where to point and the height above the horizon. This build listens only: there is no uplink, and <kbd>PTT</kbd> does nothing.

- <kbd>Up</kbd> / <kbd>Down</kbd>: choose.
- <kbd>OK</kbd>: follow that pass.
- <kbd>Back</kbd>: the pass list.

### COMPASS and GPS

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/gps.png" width="200" alt="GPS: status, position and trip."><br><sub>GPS: status, position and trip.</sub></td><td align="center" valign="top" width="220"><img src="guide/compass.png" width="200" alt="COMPASS while moving."><br><sub>COMPASS while moving.</sub></td></tr>
</table>

GPS shows status (with the grid locator when there is a fix), satellites, position, altitude, speed, heading, time and trip distance. COMPASS shows the direction of travel; it needs you to move.

- <kbd>OK</kbd>: switch between the GPS page and the compass.
- <kbd>P1</kbd>: set the trip distance to 0.
- <kbd>P2</kbd>: type **My position** (used by REPEAT when there is no fix). In the editor, digits type the position, <kbd>*</kbd> switches N/S or E/W, <kbd>OK</kbd> moves on and saves, <kbd>#</kbd> takes the GPS fix, <kbd>P1</kbd> clears it, and <kbd>Back</kbd> cancels.

The GPS is on while these apps are open. Settings \> GPS = Always keeps it on (the clock and the GPS lines on the home screen need it).

### RANGE

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/range.png" width="200" alt="RANGE on the 2 m band."><br><sub>RANGE on the 2 m band.</sub></td></tr>
</table>

Sweeps a whole band again and again and lists where signals were found.

- <kbd>P1</kbd> / <kbd>P2</kbd>: the band (2 m, 70 cm, GMRS, MURS, Marine, Air, 1.25 m, MilAir, or 1 MHz around where you were).
- <kbd>OK</kbd>: clear the list and start again.
- <kbd>1</kbd>-<kbd>8</kbd>: listen to that one, on the VFO.

### COUNTER

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/counter.png" width="200" alt="COUNTER waiting for a radio."><br><sub>COUNTER waiting for a radio.</sub></td></tr>
</table>

Reads the frequency of a radio keyed up close by. Key the other radio up next to this one and wait for a steady (green) reading.

- <kbd>OK</kbd> when green: copy it to the VFO. The screen says "Keep it keyed" while it also reads the tone, then asks for a name to save it as a channel.

### CLOSE

Close Call finds a strong signal from a radio close by. It uses the radio chip's frequency counter on 18 to 600 MHz, much like COUNTER. When a signal stays steady for about 0.75 seconds (three counts within 3 kHz), the search stops, shows the frequency in green and saves it at the nearest 1.25 kHz. The hits list holds 8 frequencies, newest first, and stays through power off. A frequency already in the list is highlighted, not added again.

- <kbd>Up</kbd> / <kbd>Down</kbd>: pick a hit; the big readout follows it.
- <kbd>OK</kbd> or <kbd>1</kbd>-<kbd>8</kbd>: listen to that hit on the VFO.
- <kbd>P1</kbd>: search again.
- <kbd>#</kbd>: clear the list.
- <kbd>Back</kbd>: exit.

Opening CLOSE stops a channel scan. The chip decides what is strong enough; weak or very short signals can be missed.

### CLOCK

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/clock.png" width="200" alt="CLOCK: stopwatch and timer."><br><sub>CLOCK: stopwatch and timer.</sub></td></tr>
</table>

- <kbd>OK</kbd>: start or stop the stopwatch. <kbd>*</kbd> (while it is stopped): reset it.
- <kbd>#</kbd>: start or stop the timer. <kbd>Up</kbd> / <kbd>Down</kbd> (while it is stopped): its minutes. <kbd>P1</kbd>: reset it to 5:00.

Both keep going when you leave. The timer rings on any screen; any key stops it.

### TOOLS

<kbd>Up</kbd> / <kbd>Down</kbd> pick, <kbd>OK</kbd> opens, <kbd>Back</kbd> leaves.

- **Heard log**: every signal that held the squelch open for a second or more. <kbd>Up</kbd> / <kbd>Down</kbd>: older or newer.
- **Morse**: practice by ear. <kbd>OK</kbd> plays five letters and then shows them; <kbd>*</kbd> the speed. Nothing is transmitted.
- **Registers**: the radio chip's registers, read only. <kbd>Up</kbd> / <kbd>Down</kbd>: eight at a time.
- **Diagnostics**: the live, read-only page for fault reports (see [Diagnostics](#diag)). <kbd>OK</kbd> or <kbd>Back</kbd> returns to Tools.
- **Radio check**: with the cable in, it sends a hardware report to the [Radio check](https://wavexradio.com/check) page.
- **Website link**: connects to the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) over the cable.

<a id="diag"></a>

### Diagnostics (TOOLS \> Diagnostics)

TOOLS \> Diagnostics opens a live, read-only page for fault reports. It refreshes about four times a second. <kbd>OK</kbd> or <kbd>Back</kbd> returns to Tools. The frequency is the receive frequency (the repeater input while reverse is on). In FM broadcast, the rows below the frequency line are still the radio chip's: that chip is idle unless FM watch is listening on the other side, and the squelch lines are not used in FM.

| Line | Meaning |
|---|---|
| `FW 10.4scan6  chip 4819 Auto` | Firmware version and radio chip model: `4819` with its set-up (`Auto` or `8.4`), or `4829` (no set-up shown). |
| `CH 002 146.5200 FM A` | Channel or VFO, receive frequency, receive mode and side in use (above 1000 MHz the frequency has three decimals, e.g. `1296.200`). In FM broadcast the line reads `FM radio 94.9 A`. |
| `raw 123 sig 81 S5 -120dBm` | Raw `0x67` reading (low 9 bits), corrected reading after the S-meter offset, S level and dBm. Green while the squelch is open. |
| `nz 15 gl 0 batt 174` | Noise (`0x65`), glitch (`0x63`) and battery ADC (0-255). |
| `SQ 2 Factory OPEN th 123` | Squelch level, type (Factory or Classic), state (`OPEN`, `SHUT` or `MON` monitor) and threshold `th` (the factory open reading or the Classic threshold). |
| `RX T100.0 SET T100.0 TSQ` | Tone or code the chip detects now (`RX`) and the one set for the channel or VFO (`SET`): `T` and Hz, or `D` and three digits, or `off`. `TSQ` shows while the radio listens for a receive tone or code. |
| `0C:xxxx 68:xxxx 69:xxxx` | Chip status (`0C`: bit 1 chip squelch decision (Factory only), bit 10 tone found, bit 11 tail, bit 14 DCS code found, bit 15 inverted code found; on a code channel bit 10 is its 134.4 Hz turn-off code), tone measure (`68`: bit 15 clear = tone found, low 13 bits = Hz × 20.65) and DCS detect flag (`69`: bit 15 clear = code found). |
| `6A:xxxx 51:xxxx 52:xxxx` | Detected DCS code word (`6A`, low 12 bits), tone/DCS set-up (`51`) and tone/DCS filter word (`52`: from the tone table, `0049` for DCS, `828F` for the 134.4 Hz tail). |
| `67:xxxx 65:xxxx 63:xxxx` | Radio chip's raw reading, noise and glitch registers. |
| `00:xxxx 10:xxxx 78:xxxx` | Chip ID (`00`), set-up check (`10`: `007A` for the 4819 Auto set-up, `0318` for 4829 or 4819 8.4; another value means the chip was reset) and squelch threshold word (`78`). |
| `HOP 62.4/s PASS 2.08ms` | Scan hops a second (including the priority-channel look and return) and the average main-loop pass time. Measured over about one second. Green while a scan runs. With Settings \> Speed = Fast, HOP is a little higher (about 1/7 with Factory squelch, 1/3 with Classic) and PASS stays near the same. Shows dashes if the clock timer was not found. |

<a id="settings"></a>

## Settings

Open: <kbd>OK</kbd>, then go down to the dock at the bottom, pick SETUP (the gear) with <kbd>P1</kbd> / <kbd>P2</kbd>, then <kbd>OK</kbd>. <kbd>Up</kbd> / <kbd>Down</kbd> (or the knob) pick a row; <kbd>OK</kbd> or <kbd>P2</kbd> the next value, <kbd>P1</kbd> the one before; <kbd>Back</kbd> saves and goes home. Settings are kept when the radio is off.

| Row | What it does |
|---|---|
| Bluetooth | Its own page: Bluetooth on or off, Status (Off, Searching or Paired), Name, and Chip check. For the fork's [UV-32 Link page](https://rockislander.github.io/wavex-uv32S/link.html) and [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) over Bluetooth. |
| Mode | Channels, VFO or FM radio. |
| Display | 2VFO, 1VFO or 4VFO. 2VFO shows the side in use and the other side in the lower card. 1VFO shows only the side in use, larger; dual watch still works. 4VFO shows four VFO slots A-D in a 2 x 2 grid with watch of the other three (`*` cycles the active slot, hold P1 toggles watch); it works in Channels and VFO (the Mode setting stays as chosen), and selecting it in FM leaves FM for VFO. |
| Offset | Opens the offset screen (as holding <kbd>#</kbd>). |
| Squelch | 0 (open) to 9. |
| Step | The VFO step: 5, 6.25, 12.5, 25 or 100 kHz. |
| Modulation | Auto (AM in the air bands, FM elsewhere), Wide FM, Narrow FM (receive filter), AM, USB. |
| FM watch | On: a call on your other side stops the FM radio while it lasts; the RDS lines stay dimmed. |
| Monitor | On: the squelch stays open. |
| Size | Normal or Large text. |
| Colour | The colour theme: Cyan, Green, Yellow, White, Blue, Studio, or AU Light. Studio shows when you sent a Studio look. |
| GPS | App only (on while a GPS app is open) or Always. |
| Zone | Your time zone (US zones switch daylight saving by themselves; half-hour zones are included). |
| Saver | Off, Light, Normal or Deep (default Normal): after ten quiet seconds the radio chip sleeps between 100 ms listen windows. Light sleeps 200 ms; Normal 300 ms, then 600 ms after two quiet minutes; Deep 600 ms, then 1000 ms after two quiet minutes. A key, the knob, the computer or a signal wakes it and restarts the quiet time. Dual watch alternates the sides on successive windows; 4VFO watch alternates the active slot and the next watched slot in turn; weather alert looks run in the windows. Stays awake for scanning, Pager, monitor, squelch 0, open squelch, Bluetooth link, VOR band, weather alarm, menus and entry. The start of a call can be cut. |
| Prio | On a channel: makes the channel you are on the priority channel. Scans sample it between channels, but only when it is in the scan list. Press again to turn it off. |
| CTCSS | Its own page: Receive (the VFO's receive tone), Ch squelch, Auto detect. <kbd>#</kbd> turns the tone off; digits type it. |
| DCS | Its own page: Receive (the VFO's receive code), Ch squelch, Auto detect. <kbd>#</kbd> turns the code off; digits type it. <kbd>*</kbd> switches normal and inverted codes (N or I). |
| Light | How long the screen stays lit: 5 s, 10 s, 15 s, 30 s, 60 s or Always. It dims to 10 % for the last five seconds (half the time for 5 s), then goes dark. Any key or a signal restores full brightness. |
| Scan | Which channels a scan visits: All, Ham, GMRS, Air, Other. |
| Banks | The scan banks the scan visits, with their names (their own page; <kbd>*</kbd> renames the bank; none on = all channels; a channel in no bank is scanned only when no bank is selected). |
| Delay | Off, 1, 2, 3, 4 or 5 seconds (default 3 s). In Resume Normal and Carrier: how long the scan stays after a signal drops. In Resume Time: how long it stays on a signal before moving on. |
| Resume | Normal, Carrier or Time (see [Scanning](#scan)). |
| Speed | Normal (default; 8 ms look) or Fast (4 ms look; same squelch settle time as Normal, about 29 ms per empty channel instead of 32 ms). |
| Skips | How many channels are skipped (Back) or locked out (P1). <kbd>OK</kbd> puts them all back and clears the temporary lockouts. |
| WX alert | On: listens now and then for the 1050 Hz alert tone on the strongest NOAA weather channel. When it hears the tone, it chimes, shows WEATHER ALERT, opens the squelch and goes there; any key returns to what you were tuned to. |
| Sq | The kind of squelch: Factory (as the stock radio) or Classic (signal strength only). |
| Caller ID | Off or MDC: show the MDC1200 IDs of stations heard. When Caller ID is on, DTMF decode is off; when it is off, DTMF digits heard show on the home screen. |
| Wide RX | The VFO receives 14-660 and 894-1850 MHz. |
| Audio | Receive level: Normal, Low, High. |
| Chip | Only for radios with the older 4819 radio chip: Auto 4819 or As in 8.4. A 4829 chip shows Auto 4829. |
| Sound | Clear (as Baofeng's own firmware on the 4829 chip) or Classic (the WaveX 8.5 sound). |
| Top knob | The knob changes Channels or Banks. On Banks, it steps through single banks (All, 1 to 15) when you are on channels. In FM radio the knob always steps through the saved stations. |
| Beep | Off or On: a beep for each key. |
| DCS inv | DCS polarity: Normal or Invert (N or I; the same as <kbd>*</kbd> on the DCS page). |
| Brightness | Its own page: 5 to 100 % with the knob, <kbd>Up</kbd> / <kbd>Down</kbd> or <kbd>P1</kbd> / <kbd>P2</kbd>. |
| S-meter | Its own page: the meter offset, 0 to 60 dB (default 42 dB), with the live noise reading. <kbd>Up</kbd> / <kbd>Down</kbd> or the knob: 1 dB; <kbd>P1</kbd> / <kbd>P2</kbd>: less or more. |
| Start-up | Only after a Studio look was sent: removes the whole Studio block (start-up picture, call sign line, colours, sounds and side-key jobs) and goes back to the WaveX screen and colours (press twice). |

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/bt.png" width="200" alt="Settings &gt; Bluetooth."><br><sub>Settings &gt; Bluetooth.</sub></td></tr>
</table>

<a id="pc"></a>

## The PC pages

These pages talk to the radio. **Use the fork's pages to flash or update this scanner build:** [Flasher](https://rockislander.github.io/wavex-uv32S/), [UV-32 Link](https://rockislander.github.io/wavex-uv32S/link.html) and [My Radio](https://rockislander.github.io/wavex-uv32S/radio.html). Do not use wavexradio.com/flash or wavexradio.com/link: those load the main WaveX firmware.

For the flasher and the cable tools you need the programming cable (the Baofeng two-pin K-plug USB cable, the one CHIRP uses), and Chrome or Edge on a computer. Close CHIRP first. Turn the radio on normally and leave it on the home screen: it answers the page by itself. The speaker is silent while the cable is in. For the pages that work over Bluetooth, turn Bluetooth on (Settings \> Bluetooth) and pick the radio in the page; Chrome on a computer or Android phone can use Bluetooth.

| Page | What it is for |
|---|---|
| [Web flasher](https://rockislander.github.io/wavex-uv32S/) | Install or update this scanner build (fork page; cable). Optional: pick a CHIRP CSV to load that channel list (up to 118 channels here). |
| [UV-32 Link](https://rockislander.github.io/wavex-uv32S/link.html) | The fork's radio page over Bluetooth: live status, keypad, channels and update. There is no Messages tab in this build. |
| [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) | The fork's channel, scan bank (including bank names), repeater and satellite editors; what is on the radio, the channel list read back, a backup of the memory chip, and list removal. Cable or Bluetooth, except the backup (cable only, about 4 minutes). |
| [Radio check](https://wavexradio.com/check) | The hardware report from TOOLS \> Radio check and the known issues for your radio. |
| [Studio](https://wavexradio.com/studio) | Start-up picture, colours, sounds, call sign and side keys. Studio is not part of the fork's My Radio page. |

<a id="trouble"></a>

## Troubleshooting

Find what you see. For a fault report, open TOOLS \> Diagnostics for the live numbers, or TOOLS \> Radio check with the cable in and the [Radio check](https://wavexradio.com/check) page, and post the report in the [WaveX GitHub issues](https://github.com/uv32-wavex/wavex-uv32/issues/new/choose).

<details>
<summary>The talk button does nothing</summary>

This build only receives. The talk button has no action, and the screen never enters transmit. See [SCANNER.md](SCANNER.md).

</details>

<details>
<summary>The keys do nothing: &quot;Locked: hold *&quot;</summary>

The keys are locked. Hold <kbd>*</kbd> to unlock. The top knob is locked too while the keys are locked.

</details>

<details>
<summary>No sound</summary>

- Unplug the programming cable: the speaker is muted while it is in.
- Turn the volume knob up; check Settings \> Audio.
- Lower the squelch (<kbd>P1</kbd>), or turn Settings \> Monitor On (or hold <kbd>P2</kbd>) to hear the channel.
- "TSQ" on the detail line: the squelch waits for a tone or code. On the VFO set Settings \> CTCSS / DCS Receive to Off (<kbd>#</kbd>); for channels, Settings \> CTCSS \> Ch squelch decides.

</details>

<details>
<summary>The screen stays dark after a key</summary>

The light dims to 10 % for the last five seconds before it goes dark (half the time for the 5 s setting). When the screen is dark, the first key press only turns the light on; any key, a knob turn, a Close Call hit or a received signal restores full brightness, and the home screen, clock or Pager redraws once when the light returns; a link screen wakes the light. While dark, periodic redraws stop to save power. Settings \> Light sets 5, 10, 15, 30 or 60 s, or Always.

</details>

<details>
<summary>A frequency will not take</summary>

Type six digits. Without Wide RX the VFO takes 100 to 600 MHz; Settings \> Wide RX adds 14-660 and 894-1850 MHz.

</details>

<details>
<summary>Scan skips channels</summary>

Channels left out with <kbd>Back</kbd> stay out, and channels locked out with <kbd>P1</kbd> stay out until power off: Settings \> Skips counts both, and <kbd>OK</kbd> puts them all back. Also check Settings \> Scan (the group) and Settings \> Banks (a channel in no bank is scanned only when no bank is selected). "No channels to scan" means no allowed channel is in the selected banks.

</details>

<details>
<summary>The scan does not stop on a channel</summary>

Check Settings \> Resume and Settings \> Delay. With Resume Normal, the scan stops only when the squelch opens on its own terms, and a tone or code channel stops only on a match: check the channel's tone or code, Settings \> CTCSS \> Ch squelch and Settings \> DCS \> Ch squelch. Resume Carrier stops on any carrier. Resume Time moves on after the Delay; with Delay Off it never holds. With Resume Normal or Time, a channel that is not held waits a little while it checks the squelch and tone. Settings \> Speed Fast gives the squelch the same settle time as Normal; it only passes empty channels a little faster.

</details>

<details>
<summary>Dual watch never switches</summary>

It needs a squelch above 0 and the two sides on different frequencies.

</details>

<details>
<summary>&quot;No offset here&quot; when holding Back</summary>

Reverse needs a repeater offset on this channel or VFO frequency. Hold <kbd>#</kbd> to set one.

</details>

<details>
<summary>REPEAT says &quot;No list loaded&quot;, SAT says &quot;No passes loaded&quot;</summary>

Send the lists from the Repeaters and Satellites tabs of the fork's [My radio](https://rockislander.github.io/wavex-uv32S/radio.html) page. "All past: get new ones" in SAT: send new passes.

</details>

<details>
<summary>No clock on the home screen</summary>

The clock comes from the GPS. Set Settings \> GPS = Always and wait for a fix.

</details>

<details>
<summary>No DTMF digits on the home screen</summary>

Settings \> Caller ID is On. Caller ID uses the same radio chip modem as DTMF. Set Caller ID = Off to decode DTMF digits; with Caller ID = MDC, the radio shows MDC1200 IDs instead.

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

WaveX is free, open-source firmware (GPL-3.0). Not affiliated with Baofeng. This scanner build only receives.
