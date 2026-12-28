# Using WaveX on the UV-32

For WaveX 9.4 on the Baofeng UV-32. What each key does, how to switch between channels, the VFO, sides A and B and the FM radio, every app and setting, and what to do when something does not work. Every screen here is the real firmware. You can try the keys in the [emulator](https://wavexradio.com/try) first. This guide is also on the website: [wavexradio.com/guide](https://wavexradio.com/guide).

**Contents:** [The keys](#keys) · [The home screen](#home) · [How do I ...](#howto) · [Channels, zones and the VFO](#channels) · [Scanning](#scan) · [Sides A and B, dual watch](#ab) · [Talking](#talk) · [FM broadcast radio](#fm) · [The apps](#apps) · [Settings](#settings) · [The PC pages](#pc) · [Troubleshooting](#trouble)

<a id="keys"></a>

## The keys

The numbers on the photo match the table. "Press" is a short press on the home screen. "Hold" means keep the key down for about 0.7 seconds; the key's press then does not happen. The two side keys under the talk button have no print on them: this guide calls them the upper and the lower side key.

<p><img src="guide/keys.jpg" width="360" alt="The UV-32 with numbered markers on its keys, knobs and side keys"></p>

*The UV-32 with WaveX: the keys and knobs, numbered as in the table.*

| Key | Press | Hold |
|---|---|---||
| 1 <kbd>PTT</kbd> | Talk while you hold it (only where the radio may transmit, see [Talking](#talk)). | - |
| 2 Upper side key | Channels and the VFO, one or the other. From the FM radio: back to where you were. | The channel menu: find, edit, copy, zones, delete. |
| 3 Lower side key | The FM broadcast radio on or off. | Monitor on or off (MON: the speaker opens past any tone or code). |
| 4 <kbd>OK</kbd> | The apps. | - |
| 5 <kbd>Back</kbd> | On the VFO: the next tuning step. While typing: deletes. While scanning: leaves this channel out of the scan. | Reverse on or off (listen on the repeater's input). |
| 6 <kbd>Up</kbd>  7 <kbd>Down</kbd> | The next or previous channel, or one step on the VFO. FM radio: 0.1 MHz. While scanning: on to the next one. | Keeps going. |
| 8 <kbd>P1</kbd> | Squelch down. FM radio: seek down. | Dual watch on or off. |
| 9 <kbd>P2</kbd> | Squelch up. FM radio: seek up. | Transmit power: Low, Mid, High. |
| 10 <kbd>0</kbd>-<kbd>9</kbd> | Type a frequency (VFO) or a channel number (channels). | - |
| 11 <kbd>&#42;</kbd> | Swap sides A and B. | Lock or unlock the keys. |
| 12 <kbd>&#35;</kbd> | Scan on or off. FM radio: scan for stations. | The repeater offset screen. |
| 13 Top knob | Turn: the next or previous channel (Settings \> Keys & knob \> Knob can make it change zones). In lists it moves like Up and Down. | - |
| 14 Volume knob | Turns the radio on and off, and sets the volume. | - |

The holds of <kbd>&#35;</kbd>, <kbd>Back</kbd>, <kbd>P1</kbd> and <kbd>P2</kbd> work on the home screen when you are not typing and not in the FM radio. While you hold <kbd>PTT</kbd>, the keys <kbd>0</kbd>-<kbd>9</kbd>, <kbd>&#42;</kbd> and <kbd>&#35;</kbd> send DTMF tones. [Studio](https://wavexradio.com/studio) on the website, or Settings \> Keys & knob \> Keys on the radio, can give the two side keys other jobs.

<a id="home"></a>

## The home screen

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/home_callouts.png" width="200" alt="The home screen with numbered callouts"><br><sub>The home screen on channel 2, a signal heard, the GPS on.</sub></td></tr>
</table>

1. **Clock**, from the GPS: 12-hour with Units mi, 24-hour with Units km. It shows while the GPS is on and knows the time (Settings \> GPS = Always).
2. **GPS pin**: green with a fix, grey while it looks for satellites. Only while the GPS is on.
3. **Signal bars**: how strong the signal is.
4. **Battery**.
5. **Channel name**. On the VFO: "VFO" and the tuning step, or the name of a saved channel on that frequency. Short messages appear here in orange for a moment; red while you transmit, with the power and the time left.
6. **Dot**: green while a signal is heard, red while you transmit.
7. **Frequency** in MHz.
8. **CH 002**, **VFO** or **FM RADIO** (blue).
9. **SQ 2**: the squelch level, 0 to 9, or **MON** while the squelch is held open (orange). On a channel that waits for a tone or code, squelch 0 says **Sq 0 needs tone**: the tone is still needed; hold the lower side key for Monitor.
10. **A** or **B**: the side in use. In its place: **LOCK** (red) when the keys are locked, **SCAN** while scanning, **REV** in reverse, **DUAL** with dual watch on.
11. **S-meter**: S1 to S9, then S9+10 to S9+40.
12. **S reading**: S0 to S9, then S9+10 and up.
13. **Detail line**: the mode (FM, NFM, AM, USB), the repeater offset (+0.6, -5.0), the tone: T100.0 is a tone you set, A and a tone is the tone measured from the repeater, D023 a DCS code. TSQ: the squelch waits for a tone or code. "skip" (left out of scans), "listen only", or VHF / UHF on the VFO.
14. **The other side**: what side B (or A) is on. <kbd>&#42;</kbd> swaps.
15. **GPS line**: speed and time, while the GPS is on.

Settings \> Channel \> Display switches between **2VFO** (default: the radio readout above and the other side below) and **1VFO** (one full-height card: name, large frequency, chips, a larger meter and the detail line, with no other-side card). The S-meter is always on: 36 segments from S1 to S9+40, with the S values above and dBm below, and the S reading (`S9+20`) at the bottom left. In FM radio it follows the FM signal. A red bar in the meter shows the voice audio level while receive audio is open. Settings \> Look & sound \> S-meter sets the noise-floor offset.

<a id="howto"></a>

## How do I ...

| To | Do this |
|---|---||
| Switch between channels and the VFO | Press the upper side key. |
| Go to the next channel | <kbd>Up</kbd> or <kbd>Down</kbd>, or turn the top knob. |
| Show another zone | Hold the upper side key, pick **Show zone**, then <kbd>OK</kbd>, <kbd>P1</kbd> or <kbd>P2</kbd> changes it. Or set Settings \> Keys & knob \> Knob = Zones and turn the knob. |
| Edit a channel | Hold the upper side key on it, **Edit channel**, change the rows, <kbd>Back</kbd> saves. |
| Make a zone | <kbd>OK</kbd>, **ZONES**, <kbd>&#35;</kbd>, type a name, <kbd>OK</kbd>; then <kbd>OK</kbd> on it, **+ Add channels**. |
| Swap sides A and B | Press <kbd>&#42;</kbd>. |
| Type a frequency | On the VFO, type six digits: <kbd>1</kbd><kbd>4</kbd><kbd>6</kbd><kbd>5</kbd><kbd>2</kbd><kbd>0</kbd> is 146.520 MHz. |
| Type a channel number | On channels, type three digits: <kbd>0</kbd><kbd>0</kbd><kbd>2</kbd> is channel 2. |
| Scan | <kbd>&#35;</kbd> starts and stops. While scanning, <kbd>Back</kbd> leaves a channel out. |
| Change the squelch | <kbd>P1</kbd> lower, <kbd>P2</kbd> higher. |
| Monitor (open the squelch) | Hold the lower side key (MON); again to stop. Or Settings \> Monitor = On. |
| Lock the keys | Hold <kbd>&#42;</kbd>. Hold it again to unlock. |
| Change transmit power | Hold <kbd>P2</kbd>: Low, Mid, High. Or Settings \> Channel \> TX power. Side A and side B each keep their own (9.4). |
| Listen to FM broadcast radio | Press the lower side key. Press it again to leave. |
| Open the apps | <kbd>OK</kbd>. |
| Open Settings | <kbd>OK</kbd>, then <kbd>Down</kbd> to the row of four icons at the bottom, <kbd>P2</kbd> to the gear (SETUP), <kbd>OK</kbd>. |
| Turn dual watch on or off | Hold <kbd>P1</kbd>, or the DUAL app. |
| Set a repeater offset | Hold <kbd>&#35;</kbd>, type the offset in kHz, <kbd>Up</kbd> for +, <kbd>Down</kbd> for -, <kbd>OK</kbd> saves. <kbd>0</kbd> is Off, <kbd>&#35;</kbd> is automatic. |
| Set a CTCSS tone or DCS code | Settings \> FM \> CTCSS or DCS: on the VFO it sets the VFO, on a channel it opens that channel's editor on the tone. |
| Listen on a repeater's input | Hold <kbd>Back</kbd> (reverse). Again to stop. |
| Change the VFO step | Press <kbd>Back</kbd> on the VFO. |
| Save the VFO as a channel | Hold the upper side key, pick **Save as channel**: the editor opens with the VFO's frequency, offset and tone; give it a name, <kbd>Back</kbd> saves. |

<a id="channels"></a>

## Channels, zones and the VFO

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/chmenu.png" width="200" alt="The channel menu (hold the upper side key)."><br><sub>The channel menu (hold the upper side key).</sub></td><td align="center" valign="top" width="220"><img src="guide/find.png" width="200" alt="Find: 2 then 6 finds every name with &quot;2M&quot; or &quot;CM&quot; in it."><br><sub>Find: 2 then 6 finds every name with &quot;2M&quot; or &quot;CM&quot; in it.</sub></td></tr>
<tr><td align="center" valign="top" width="220"><img src="guide/editor.png" width="200" alt="Edit channel (new in 9.2)."><br><sub>Edit channel (new in 9.2).</sub></td><td align="center" valign="top" width="220"><img src="guide/zones.png" width="200" alt="Zones on the radio (new in 9.2)."><br><sub>Zones on the radio (new in 9.2).</sub></td></tr>
</table>

**Channels.** WaveX starts with a short built-in list (calling frequencies, GMRS, MURS, weather and a few more). Your own list of up to 1000 channels goes on from the [WaveX CPS](https://wavexradio.com/uv32/cps/) over the cable or Bluetooth, or from [CHIRP](https://wavexradio.com/uv32/cps/#Chirp) with our driver. It stays through firmware updates.

**Zones.** A channel can be in one of 15 zones. The channel menu shows one zone at a time, or all channels; the ZONES app makes and fills them ([Zones](#zones)).

**The VFO** tunes any frequency. Type it with six digits, or step with <kbd>Up</kbd> and <kbd>Down</kbd>. <kbd>Back</kbd> changes the step: 5, 6.25, 12.5, 25 or 100 kHz. Without Wide RX the VFO covers 100 to 600 MHz.

### The channel menu

Hold the upper side key on the home screen. <kbd>Up</kbd> and <kbd>Down</kbd> pick a row, <kbd>OK</kbd> opens it, <kbd>Back</kbd> leaves.

- **Find by name**: type part of the name on the keys, one press per letter, as on a phone keypad (<kbd>2</kbd> = A, B or C). <kbd>Up</kbd> / <kbd>Down</kbd> pick from what is found, <kbd>OK</kbd> goes there, <kbd>&#35;</kbd> deletes a key.
- **Edit channel** (on a channel) or **Save as channel** (on the VFO): the channel editor, below.
- **Copy as new**: a copy of this channel at the end of the list (or the first empty place), and the radio goes to it.
- **Zones**: the zone list, as the ZONES app.
- **Delete channel**: <kbd>OK</kbd>, then <kbd>OK</kbd> again at "Sure? OK again".
- **Show zone**: the zone the home screen goes through, or All channels.

On the VFO, Copy as new and Delete channel are grey.

### Edit channel

<kbd>Up</kbd> / <kbd>Down</kbd> pick a row; <kbd>OK</kbd>, <kbd>P1</kbd> and <kbd>P2</kbd> change it; the digit keys type; <kbd>Back</kbd> saves ("Saving..."); <kbd>&#42;</kbd> on a row with no other job for it leaves without saving.

- **Name**: <kbd>OK</kbd>, then <kbd>2</kbd>-<kbd>9</kbd> letters (press again for the next letter), <kbd>0</kbd> a space, <kbd>&#35;</kbd> deletes, <kbd>OK</kbd>. With no name the frequency becomes the name.
- **Receive**: type the frequency, <kbd>&#42;</kbd> is the point (<kbd>1</kbd><kbd>4</kbd><kbd>6</kbd><kbd>&#42;</kbd><kbd>5</kbd><kbd>2</kbd> = 146.5200); <kbd>P1</kbd> / <kbd>P2</kbd> step it.
- **Transmit**: a split frequency typed the same way; <kbd>&#35;</kbd> makes the channel receive only, <kbd>&#35;</kbd> again sends again.
- **Offset**: <kbd>OK</kbd> goes through the band's + and - offset and Simplex; or type it in kHz, <kbd>&#42;</kbd> the sign.
- **Mode**: Auto, FM, FM narrow, AM.
- **RX tone** and **TX tone**: Off (<kbd>&#35;</kbd>), every CTCSS tone (67.0 to 254.1) and DCS code (D023N to D754N). <kbd>P1</kbd> / <kbd>P2</kbd> step, or type (885 = 88.5, 023 = D023); on a code <kbd>&#42;</kbd> switches N and I. RX tone can also be **Ch squelch**: Settings \> FM \> CTCSS \> Ch squelch decides. A channel keeps one DCS code: when both sides use a code, they follow each other (the screen says so); N and I can differ.
- **Power**: Radio (the radio's setting), Low, Mid, High. **Scan**: in or Skip. **Zone**: No zone or one of yours.

<a id="zones"></a>

### Zones

<kbd>OK</kbd> on the home screen, **ZONES** (or the channel menu's Zones). The list: No zone first, then your zones with how many channels each, and a box on the left (green = ticked).

- <kbd>&#35;</kbd>: a new zone (up to 15): type its name, <kbd>OK</kbd>.
- <kbd>7</kbd>: rename. <kbd>&#42;</kbd> twice: delete (its channels go to No zone).
- <kbd>0</kbd>: tick or untick. In All channels, <kbd>Up</kbd> / <kbd>Down</kbd> and scan skip the channels of unticked zones; with every zone unticked, all channels are used.
- <kbd>OK</kbd> on a zone: its channels. **+ Add channels** (<kbd>OK</kbd> on each, <kbd>Back</kbd>); on a channel <kbd>OK</kbd> listens, <kbd>&#35;</kbd> edits, <kbd>&#42;</kbd> takes it out; <kbd>P1</kbd> / <kbd>P2</kbd> the zone before or after.

Zone names made here show on the website's channel editor and My radio. Each side keeps its own zone after power off.

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/savevfo.png" width="200" alt="On the VFO the menu offers Save as channel."><br><sub>On the VFO the menu offers Save as channel.</sub></td><td align="center" valign="top" width="220"><img src="guide/savename.png" width="200" alt="Typing the name of the new channel."><br><sub>Typing the name of the new channel.</sub></td></tr>
</table>

<a id="scan"></a>

## Scanning

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/scan.png" width="200" alt="Scanning: the SCAN pill."><br><sub>Scanning: the SCAN pill.</sub></td></tr>
</table>

<kbd>&#35;</kbd> on the home screen starts the scan, or the SCAN app. On channels it goes through the channels of the zone shown; on the VFO it steps through frequencies. A scan uses a prebuilt list and looks every 4 passes (8 ms) on Normal, or 2 passes (4 ms) on Fast (Settings \> Speed). While it hops the home screen says **SCANNING**; on a signal it shows the channel readout and S-meter, and goes on three seconds after the signal ends.

- <kbd>Up</kbd> / <kbd>Down</kbd>: on to the next one now.
- <kbd>Back</kbd>: leave this channel out of scans ("Skipped"). Settings \> Skips shows how many are left out; <kbd>OK</kbd> there puts them all back.
- <kbd>&#35;</kbd> or any other key: stop.
- Settings \> Speed: Normal or Fast scan.
- Settings \> Scan: only some channels: All, Ham, GMRS, Air or Other.
- Settings \> Prio: the channel you are on becomes the priority channel; the scan looks at it often. Again turns it off.

<a id="ab"></a>

## Sides A and B, dual watch

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/sideb.png" width="200" alt="Side B in use: the VFO, with side A (2M CALL) in the lower card."><br><sub>Side B in use: the VFO, with side A (2M CALL) in the lower card.</sub></td><td align="center" valign="top" width="220"><img src="guide/dual.png" width="200" alt="Dual watch on: the DUAL pill."><br><sub>Dual watch on: the DUAL pill.</sub></td></tr>
</table>

The radio has two sides, A and B. Each keeps its own channel or VFO frequency. <kbd>&#42;</kbd> swaps them; the lower card shows the side you are not on.

**Dual watch** (hold <kbd>P1</kbd>, or the DUAL app) listens to the other side between looks at yours. When a call comes on the other side the radio goes there, and comes back about 5 seconds after it ends. Press any key there to stay on that side. The side you pick with <kbd>&#42;</kbd> stays. It needs a squelch above 0, and the two sides on different frequencies.

**FM watch** (Settings \> FM watch): while the FM radio plays, the radio keeps listening on your other side. When someone talks there, the music stops and you hear them; it comes back about 2.5 seconds after they stop.

<a id="talk"></a>

## Talking

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/tx.png" width="200" alt="Transmitting: power and the time left."><br><sub>Transmitting: power and the time left.</sub></td><td align="center" valign="top" width="220"><img src="guide/notx.png" width="200" alt="PTT outside the transmit bands: No TX here."><br><sub>PTT outside the transmit bands: No TX here.</sub></td></tr>
</table>

Hold <kbd>PTT</kbd> and talk; let go to listen. The name line turns red and shows the power and the time left: one press can last 3 minutes, then the radio stops and shows "3 min limit". Let go and press again.

**Where it transmits** (the standard build): 144-148 MHz, 222-225 MHz (experimental), 420-450 MHz, GMRS channels 1-7 and 15-22, and the GMRS repeater inputs 467.550-467.725 MHz. GMRS 8-14, MURS, CB and everything else are receive only. The check is made on the frequency really sent, after the offset. Anywhere else <kbd>PTT</kbd> shows "No TX here". [Build your radio](https://wavexradio.com/build) can make a listen-only radio instead.

> You need the licence for the band you transmit on: an amateur licence for the ham bands, a GMRS licence for GMRS.

- **Power**: hold <kbd>P2</kbd> or Settings \> TX power: Low, Mid, High. GMRS 1-7 always use Low, and so does a nearly empty battery.
- **Repeater offset**: hold <kbd>&#35;</kbd>. Type the offset in kHz (600, 5000), <kbd>Up</kbd> = +, <kbd>Down</kbd> = -, <kbd>OK</kbd> saves, <kbd>&#35;</kbd> goes back to the list's value (on the VFO: automatic), <kbd>Back</kbd> deletes a digit or leaves; with 0 typed it keeps Off (9.4). The screen shows the receive and transmit frequency. Each channel keeps its own offset; on the VFO, with nothing typed, the band plan sets it (2 m: 600 kHz, 440-445 MHz: +5 MHz). To talk straight to another radio on 440-445 MHz, set it to Off.
- **CTCSS and DCS**: Settings \> FM \> CTCSS or DCS. Receive (the squelch opens only for that tone or code) and Transmit are separate rows. <kbd>OK</kbd>, <kbd>P1</kbd> and <kbd>P2</kbd> change, <kbd>&#35;</kbd> turns it off, digits type it: <kbd>8</kbd><kbd>8</kbd><kbd>5</kbd> is 88.5, <kbd>1</kbd><kbd>0</kbd><kbd>0</kbd><kbd>0</kbd> is 100.0, a DCS code by its three digits. On the DCS page <kbd>&#42;</kbd> switches normal and inverted codes. On a channel the page shows the channel's own, and a key on either row opens its editor there; **Ch squelch** says whether channels listen for theirs. **Auto detect** measures the tone a repeater sends.
- **1750 Hz**: Settings \> 1750 Hz = On sends a half-second 1750 Hz tone at the start of each transmission.
- **DTMF**: while you hold <kbd>PTT</kbd>, <kbd>0</kbd>-<kbd>9</kbd>, <kbd>&#42;</kbd> and <kbd>&#35;</kbd> send their tones. The DTMF app sends a whole string.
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
- <kbd>&#42;</kbd>: leave the FM radio and swap sides. The lower side key again: back where you were.

With FM watch on, a call on your other side stops the music while it lasts.

<a id="apps"></a>

## The apps

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/apps1.png" width="200" alt="Apps, page 1."><br><sub>Apps, page 1.</sub></td><td align="center" valign="top" width="220"><img src="guide/apps3.png" width="200" alt="Apps, page 2, and the four in the row at the bottom."><br><sub>Apps, page 2, and the four in the row at the bottom.</sub></td></tr>
</table>

<kbd>OK</kbd> on the home screen opens the apps: two pages of nine, and a row of four at the bottom (RADIO, TEXT, GPS, SETUP). 9.2 groups them as on the DM-32, with ZONES.

- <kbd>1</kbd>-<kbd>9</kbd>: open that app on this page. <kbd>0</kbd>: the next page.
- <kbd>Up</kbd> / <kbd>Down</kbd> / <kbd>P1</kbd> / <kbd>P2</kbd>: move; <kbd>OK</kbd> opens; <kbd>Back</kbd>: home.
- Page 1, the radio: SCOPE, SCAN, HUNT, REPEAT, ZONES, DUAL, FM, RANGE, SMETER.
- Page 2, data and tools: APRS, SAT, DTMF, COMPASS, WAYPT, CLOCK, COUNTER, TOOLS.
- **ZONES**: your zones ([Zones](#zones)); <kbd>Back</kbd>: home.

[Build your radio](https://wavexradio.com/build) can leave apps out, so your pages may hold fewer. <kbd>Back</kbd> leaves any app.

### SCOPE

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/scope.png" width="200" alt="SCOPE around 146.520 MHz."><br><sub>SCOPE around 146.520 MHz.</sub></td></tr>
</table>

The band around the frequency you are on, as bars and a waterfall.

- <kbd>Up</kbd> / <kbd>Down</kbd>: move a quarter of the width.
- <kbd>P1</kbd> / <kbd>P2</kbd>: narrower or wider (kHz per bar).
- <kbd>OK</kbd>: go and listen to the strongest bar, on the VFO.

### HUNT

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/hunt.png" width="200" alt="HUNT: one frequency, big and live."><br><sub>HUNT: one frequency, big and live.</sub></td></tr>
</table>

The strength of one frequency in dBm, big, with the peak, for finding a transmitter.

- <kbd>Up</kbd> / <kbd>Down</kbd>: tune.
- <kbd>OK</kbd>: reset the peak.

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

### APRS

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/aprs.png" width="200" alt="APRS before a call sign is set."><br><sub>APRS before a call sign is set.</sub></td></tr>
</table>

Sends your GPS position as an APRS beacon. It transmits: you need a licence and your call sign.

- <kbd>&#35;</kbd>: type your call sign (keys like a phone keypad, <kbd>&#42;</kbd> deletes, <kbd>OK</kbd> keeps it).
- <kbd>P1</kbd> / <kbd>P2</kbd>: the SSID.
- <kbd>OK</kbd>: send a beacon now.
- <kbd>Up</kbd> / <kbd>Down</kbd>: how often it sends by itself (Off, or 1 to 30 minutes).
- <kbd>&#42;</kbd>: the frequency for your region.

It needs a GPS fix, or a position typed in the GPS app (<kbd>P2</kbd> there). Messages: "Set a callsign first", "No fix, no position".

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
- <kbd>P2</kbd>: type **My position** (used by APRS, REPEAT and TEXT when there is no fix).

The GPS is on while these apps are open. Settings \> GPS = Always keeps it on (the clock and the GPS line on the home screen need it).

### SMETER

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/smeter.png" width="200" alt="SMETER with a needle and peak."><br><sub>SMETER with a needle and peak.</sub></td></tr>
</table>

A needle S-meter with the peak and the reading in dBm, using the same calibration as the home meter (Settings \> Look & sound \> S-meter sets the noise-floor offset).

- <kbd>Up</kbd> / <kbd>Down</kbd>: tune.
- <kbd>OK</kbd>: save this reading as antenna A, then compare another antenna with it.
- Any other key: clear the peak.

### RANGE

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/range.png" width="200" alt="RANGE on the 2 m band."><br><sub>RANGE on the 2 m band.</sub></td></tr>
</table>

Sweeps a whole band again and again and lists where signals were found.

- <kbd>P1</kbd> / <kbd>P2</kbd>: the band.
- <kbd>OK</kbd>: clear the list.
- <kbd>1</kbd>-<kbd>8</kbd>: listen to that one, on the VFO.

### WAYPT

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/waypt.png" width="200" alt="WAYPT: six places."><br><sub>WAYPT: six places.</sub></td></tr>
</table>

Six saved places with the distance and direction from where you are.

- <kbd>Up</kbd> / <kbd>Down</kbd>: choose.
- <kbd>P2</kbd>: save where you are now (needs a fix).
- <kbd>P1</kbd>: delete.

### DTMF

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/dtmf.png" width="200" alt="DTMF on 146.520."><br><sub>DTMF on 146.520.</sub></td></tr>
</table>

Type the digits, <kbd>OK</kbd> sends them; <kbd>P1</kbd> deletes the last one, <kbd>P2</kbd> all of them. Digits heard from other stations show below as they come in.

- <kbd>0</kbd>-<kbd>9</kbd>, <kbd>&#42;</kbd>, <kbd>&#35;</kbd>: type.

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

- <kbd>OK</kbd>: start or stop the stopwatch. <kbd>&#42;</kbd>: reset it.
- <kbd>&#35;</kbd>: start or stop the timer. <kbd>Up</kbd> / <kbd>Down</kbd>: its minutes. <kbd>P1</kbd>: reset it to 5:00.

Both keep going when you leave. The timer rings on any screen; any key stops it.

### TOOLS

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/tools.png" width="200" alt="TOOLS."><br><sub>TOOLS.</sub></td></tr>
</table>

<kbd>Up</kbd> / <kbd>Down</kbd> pick, <kbd>OK</kbd> opens, <kbd>Back</kbd> leaves.

- **Heard log**: every signal that held the squelch open for a second or more. <kbd>Up</kbd> / <kbd>Down</kbd>: older or newer.
- **Morse**: practice by ear. <kbd>OK</kbd> plays five letters and then shows them; <kbd>&#35;</kbd> plays your APRS call sign; <kbd>&#42;</kbd> the speed. Nothing is transmitted.
- **Registers**: the radio chip's registers, read only. <kbd>Up</kbd> / <kbd>Down</kbd>: eight at a time.
- **Diagnostics**: live numbers for a fault report, read only. Firmware and radio chip version, frequency, mode and side, raw and calibrated signal readings, S level and dBm, noise, glitch and battery ADC, squelch state and threshold, RX tone or code read and TX tone or code set, chip registers (four rows of three), and the scan hop rate and main-loop pass time (`HOP x.x/s PASS xx.xxms`; green while scanning). <kbd>OK</kbd> or <kbd>Back</kbd>: back to TOOLS.
- **Radio check**: with the cable in, it sends a hardware report to the [Radio check](https://wavexradio.com/check) page.
- **Website link**: connects to the [WaveX CPS](https://wavexradio.com/uv32/cps/) over the cable.

### TEXT

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/text.png" width="200" alt="TEXT with no messages yet."><br><sub>TEXT with no messages yet.</sub></td></tr>
</table>

Short messages between radios running WaveX, on the frequency you are on. Bubbles show delivered or "Not Delivered"; it tries up to 8 times.

- <kbd>2</kbd>-<kbd>9</kbd>: letters, as on a phone keypad (press again for the next letter).
- <kbd>&#35;</kbd>: delete a letter. <kbd>P1</kbd>: clear.
- <kbd>OK</kbd>: send. With nothing typed, <kbd>OK</kbd> sends your position; the other radios show how far and which way.
- <kbd>&#42;</kbd>: send a PING.
- <kbd>P2</kbd>: read aloud what is typed, or the last message received.

With Settings \> Caller ID on, messages are received only while TEXT is open. Settings \> Speak reads new messages aloud.

<a id="settings"></a>

## Settings

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/set1.png" width="200" alt="Settings, the first rows."><br><sub>Settings, the first rows.</sub></td></tr>
</table>

Open: <kbd>OK</kbd>, <kbd>Down</kbd> to the bottom row, <kbd>P2</kbd> to the gear, <kbd>OK</kbd>.

Since 9.2 Settings opens on Bluetooth and the groups, as on the DM-32: **Channel** (Mode, Display, Squelch, Sq, Step, RX mode, Offset, TX power, TX, Busy lock, Monitor, Prio, Wide RX), **FM** (CTCSS, DCS, DCS TX, Roger, 1750 Hz, Tail cut, VOX, Mic, Sound, Audio, MDC ID, Caller ID, DTMF RX, Chip), **Look & sound** (Colour, Brightness, Light, Size, Big line, S-meter, Beep, Speak, Start-up), **Scan & more** (Scan, Speed, Skips, WX alert, FM watch, Saver), **GPS & time** (GPS, Zone, Units) and **Keys & knob** (Keys, Knob). <kbd>OK</kbd> opens a group, <kbd>Back</kbd> returns to the groups. Every setting keeps its value through the update.

In a group, <kbd>Up</kbd> / <kbd>Down</kbd> (or the knob) pick a row; <kbd>OK</kbd> or <kbd>P2</kbd> the next value, <kbd>P1</kbd> the one before; <kbd>Back</kbd> saves and goes home. Settings are kept when the radio is off.

| Row | What it does |
|---|---||
| Bluetooth | Its own page: Bluetooth on or off, its status and name, and a check of the module. For the [Link app](https://wavexradio.com/link) and the website on a phone. |
| Mode | Channels, VFO or FM radio. |
| Display | 2VFO (default) or 1VFO: one full-height card with the large frequency, chips, larger meter and detail line, and no other-side card. |
| Offset | Opens the offset screen (as holding <kbd>&#35;</kbd>). |
| Squelch | 0 (open) to 9. |
| Step | The VFO step: 5, 6.25, 12.5, 25, 100 kHz, 8.33 kHz (air band). |
| RX mode | Auto (AM in the air bands, FM elsewhere), FM, NFM (narrow, transmit too), AM, USB. Called Modulation up to 9.1. |
| FM watch | On: a call on your other side stops the FM radio while it lasts. |
| Monitor | On: the squelch stays open. |
| Size | Normal or Large text. |
| Colour | The colour theme: Cyan, Green, Yellow, White, Blue, AU Light, or Studio when you sent one. |
| TX power | Low, Mid, High. |
| GPS | App only (on while a GPS app is open) or Always. |
| Zone | Your time zone (US zones switch daylight saving by themselves). |
| Units | mi and mph, or km and km/h: the GPS line, the GPS app, repeaters nearby, waypoints, positions in messages. |
| Saver | Battery saver: after ten quiet seconds the receiver naps between short looks, and the processor sleeps with it (9.4). The start of a call can be cut, by up to about 0.7 seconds after two quiet minutes. |
| Prio | Makes the channel you are on the priority channel for scans, or Off. |
| CTCSS, DCS | Their own pages: the VFO's receive and transmit tone or code, Ch squelch, Auto detect. |
| Light | How long the screen stays lit: 15 s, 30 s, 60 s, Always. |
| Speak | Read new TEXT messages aloud. |
| Scan | Which channels a scan visits: All, Ham, GMRS, Air, Other. |
| Speed | Scan look every 4 passes (8 ms, Normal) or 2 passes (4 ms, Fast). |
| Skips | How many channels are left out of scans. <kbd>OK</kbd> puts them all back. |
| WX alert | Listens now and then for the alert tone on the strongest NOAA weather channel. |
| Sq | The kind of squelch: Factory (as the stock radio) or Classic (signal strength only). |
| Roger | Off, Beep, MDC (your MDC1200 ID) when you let go of PTT, or Both (a beep when you press PTT and when you let go). |
| MDC ID | Your MDC1200 ID: type it with the digit keys on this row. |
| Caller ID | Off or MDC: show the MDC1200 IDs of stations heard. |
| DTMF RX | Show or Off: DTMF digits heard pop up on the home screen, or not. |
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
| Knob | The top knob changes Channels or Zones (Top knob up to 9.1). |
| Keys | Its own page: each side key's press and hold (Studio's jobs, plus ZONES); <kbd>&#35;</kbd> the default. |
| Big line | Freq, or Name: a channel's name large, its frequency on the line above. |
| S-meter | Its own page: the S-meter noise-floor offset 0 to 60 dB (default 42), with a live S and dBm reading for an empty channel; Up/Down or the knob change 1 dB, P1/P2 less or more, OK or Back saves. The squelch is not changed. |
| Beep | Off, Keys (a beep per key), Talk (a chirp before you transmit), Both. |
| DCS TX | DCS codes sent Normal or Invert. |
| Brightness | Its own page: 5 to 100 % with the knob, <kbd>Up</kbd> / <kbd>Down</kbd> or <kbd>P1</kbd> / <kbd>P2</kbd>. |
| Start-up | Only after a Studio start-up picture was sent: back to the WaveX start-up screen (press twice). |

<table>
<tr><td align="center" valign="top" width="220"><img src="guide/set2.png" width="200" alt="Settings &gt; FM, one of the groups."><br><sub>Settings &gt; FM, one of the groups.</sub></td><td align="center" valign="top" width="220"><img src="guide/set5.png" width="200" alt="Settings: transmit rows."><br><sub>Settings: transmit rows.</sub></td><td align="center" valign="top" width="220"><img src="guide/set8.png" width="200" alt="Settings: the last rows."><br><sub>Settings: the last rows.</sub></td></tr>
<tr><td align="center" valign="top" width="220"><img src="guide/bt.png" width="200" alt="Settings &gt; Bluetooth."><br><sub>Settings &gt; Bluetooth.</sub></td></tr>
</table>

<a id="pc"></a>

## The PC pages

These pages on wavexradio.com talk to the radio. You need the programming cable (the Baofeng two-pin K-plug USB cable, the one CHIRP uses), and Chrome or Edge on a computer. Close CHIRP first. Turn the radio on normally and leave it on the home screen: it answers the website by itself. While a page or CHIRP reads or writes, the radio shows what is going over and how far it is (9.4). The speaker is silent while the cable is in. On an Android phone, Chrome can use Bluetooth instead (Settings \> Bluetooth on).

| Page | What it is for |
|---|---||
| [Web flasher](https://wavexradio.com/flash) | Install or update WaveX. See the [install guide](https://wavexradio.com/install). |
| [Build your radio](https://wavexradio.com/build) | Choose the apps and the transmit range of your build. |
| [**WaveX CPS**](https://wavexradio.com/uv32/cps/) | Everything on the radio in one place: channels and zones, repeaters, satellites, Studio, backups and undo. Start here. |
| [CHIRP](https://wavexradio.com/uv32/cps/#Chirp) | Our CHIRP driver and the steps. |
| [Channel editor](https://wavexradio.com/uv32/channels) (classic) | Make or import a channel list (CHIRP CSV) and send it to the radio. |
| [My radio](https://wavexradio.com/uv32/radio) (classic) | What is on the radio, the channel list read back, the Heard log, a backup of the memory chip. |
| [Repeaters](https://wavexradio.com/repeaters) | Send a repeater list for REPEAT. |
| [Satellites](https://wavexradio.com/satellites) | Send satellite passes for SAT. |
| [Studio](https://wavexradio.com/studio) | Start-up picture, colours, sounds, call sign, side keys. |
| [Radio check](https://wavexradio.com/check) | A hardware report and the known issues for your radio. |
| [UV-32 Link](https://wavexradio.com/link) | The radio over Bluetooth from a PC: live status, keypad, channels, TEXT, update. |
| [Try it](https://wavexradio.com/try) | The emulator: this firmware in your browser. |

<a id="trouble"></a>

## Troubleshooting

Find what you see. For live readings, open TOOLS \> Diagnostics. For anything else, open TOOLS \> Radio check with the cable in and the [Radio check](https://wavexradio.com/check) page, and post its report in a [GitHub issue](https://github.com/uv32-wavex/wavex-uv32/issues/new/choose).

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

The keys are locked. Hold <kbd>&#42;</kbd> to unlock. PTT still works while locked.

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

Channels left out with <kbd>Back</kbd> stay out: Settings \> Skips, <kbd>OK</kbd> puts them back. Also check Settings \> Scan (the group) and the zone shown.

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
<summary>APRS: &quot;Set a callsign first&quot; or &quot;No fix, no position&quot;</summary>

Press <kbd>&#35;</kbd> in APRS and type your call sign. Go outside for a GPS fix, or type My position in the GPS app (<kbd>P2</kbd>).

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

Turn the radio off and on and run the [web flasher](https://wavexradio.com/flash) again. The update loader is never overwritten, so a new load always starts cleanly.

</details>

<details>
<summary>Can I go back to the original firmware?</summary>

No. The UV-32 cannot give a copy of its original firmware, so there is no way back to stock. You can always load any WaveX version again.

</details>

---

WaveX is free, open-source firmware (GPL-3.0). Not affiliated with Baofeng. Transmit only where you are licensed to.
