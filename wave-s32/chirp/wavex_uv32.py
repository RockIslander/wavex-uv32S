# WaveX firmware for the Baofeng UV-32 (and GM-32): a CHIRP driver.
# Copyright 2026 WaveX <wavexradio.com>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.
"""WaveX 9.0 or newer on the Baofeng UV-32, in CHIRP.

Use: CHIRP > Help > Developer Mode (once), then File > Load Module and pick
this file. The radio is then under Baofeng, "UV-32 WaveX". Leave the radio on
its home screen, the programming cable in.

Only the channel list and the zone names are read and written (memory chip
1F0000 to 1F8FFF). The radio's calibration, its firmware and everything else
are never written. Baofeng's own firmware is not supported here: use CHIRP's
own UV-32 driver for that.
"""

import logging
import struct
import time

from chirp import bitwise, chirp_common, directory, errors, memmap
from chirp.settings import (RadioSetting, RadioSettingGroup, RadioSettings,
                            RadioSettingValueBoolean, RadioSettingValueList,
                            RadioSettingValueString)

LOG = logging.getLogger(__name__)

SECTOR = 4096
CHAN_AT = 0x1F0000          # "CHXB", the count, 8 spare bytes, the channels
CHAN_LEN = 0x7000
ZONE_AT = 0x1F8000          # "WXZN", 15 names of 12 bytes
ZONE_LEN = 184
PROGRAM_AT = 0x801000       # the firmware, to read its built-in list
PROGRAM_LEN = 0x1E000
REC = 28
SLOTS = 1000
ZONES = 15
IMAGE_LEN = CHAN_LEN + 256 + 16

ACK, NAK = 0x06, 0x15
REASONS = {"A": "that part of the memory can't be written",
           "T": "the memory chip did not answer in time",
           "V": "what was written did not read back the same",
           "F": "the firmware does not know that command"}

MEM_FORMAT = """
#seekto 0x0000;
struct {
  char magic[4];
  ul32 count;
  u8 spare[8];
} head;
struct {
  ul32 freq;
  ul32 shift;
  ul16 number;
  ul16 code;
  u8 tone;
  u8 unused:1,
     rxinv:1,
     txinv:1,
     rxdcs:1,
     rxown:1,
     txdcs:1,
     notx:1,
     skip:1;
  char name[12];
  u8 zone;
  u8 unused2:3,
     mode:3,
     power:2;
} chan[1000];
#seekto 0x7000;
char zmagic[4];
struct {
  char name[12];
} zone[15];
#seekto 0x7100;
u8 fw_major;
u8 fw_minor;
"""

MODES = ["Auto", "FM", "NFM", "AM", "USB"]
P_SET, P_LOW, P_MID, P_HIGH = (
    chirp_common.PowerLevel("Radio's setting", watts=8),
    chirp_common.PowerLevel("Low", watts=1),
    chirp_common.PowerLevel("Mid", watts=5),
    chirp_common.PowerLevel("High", watts=10))
POWERS = [P_SET, P_LOW, P_MID, P_HIGH]          # as the radio counts them
CHARSET = "".join(chr(x) for x in range(0x20, 0x7F) if chr(x) != ";")


def crc16(data):
    """CRC-16/XMODEM"""
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


# what the radio shows meanwhile (9.4): the number of an app's icon, a colour
TILES = {"channels": (4, 8), "names": (4, 6)}


class Link:
    """The WaveX link: 5A A5, a command letter, address, length, data, CRC."""

    def __init__(self, pipe):
        self.pipe = pipe
        self.pipe.baudrate = 115200
        self.pipe.timeout = 0.05
        self.version = (0, 0)
        self.shows = False
        self._shown = None

    def _byte(self, until):
        while time.time() < until:
            b = self.pipe.read(1)
            if b:
                return b[0]
        return None

    def _answer(self, wait):
        """06 or 15. On its home screen the radio also prints a line of text
        about once a second; that is passed over."""
        until = time.time() + wait
        while True:
            b = self._byte(until)
            if b is None or b in (ACK, NAK):
                return b

    def _take(self, count, wait=1.0):
        out = b""
        until = time.time() + wait
        while len(out) < count and time.time() < until:
            out += self.pipe.read(count - len(out))
        return out if len(out) == count else None

    def _hush(self):
        """until nothing has come for a while: late answers"""
        quiet = 0
        until = time.time() + 3
        while quiet < 6 and time.time() < until:
            quiet = 0 if self.pipe.read(256) else quiet + 1

    @staticmethod
    def frame(cmd, addr=0, data=b""):
        body = cmd.encode() + struct.pack(">I", addr)[1:] + \
            struct.pack(">H", len(data)) + data
        return b"\x5a\xa5" + body + struct.pack(">H", crc16(body))

    def ask(self, cmd, addr=0, data=b"", wait=1.0, more=0):
        """one command, three tries; the bytes after the 06, or None"""
        for _ in range(3):
            self.pipe.reset_input_buffer()
            self.pipe.write(self.frame(cmd, addr, data))
            a = self._answer(wait)
            if a == ACK:
                if not more:
                    return b""
                rest = self._take(more)
                if rest is not None:
                    return rest
            elif a == NAK:
                why = self._byte(time.time() + 0.3)
                why = chr(why) if why else "?"
                if why == "C":
                    continue
                raise errors.RadioError("The radio refused: %s."
                                        % REASONS.get(why, why))
        return None

    def open(self, say=None):
        hello = None
        for i in range(12):
            if say:
                say(i)
            self.pipe.reset_input_buffer()
            self.pipe.write(b"\xff" * 2048)      # the knock: it opens the link
            self.pipe.write(self.frame("H"))
            if self._answer(1.4) == ACK:
                hello = self._take(4, 0.5)
                if hello:
                    break
        if not hello:
            raise errors.RadioNoContactLikelyK1()
        for _ in range(5):
            self._hush()
            v = self.ask("V", more=7)
            # a late hello answer here is not a version: ask again
            if v and 8 <= v[0] < 30 and v[1] < 100 and not v[5] and not v[6]:
                self.version = (v[0], v[1])
                self.shows = bool(v[2] & 4)
                break
        if self.version == (0, 0):
            self.close()
            raise errors.RadioError(
                "Something answered, but not clearly. Plug the cable in "
                "fully, leave the radio on its home screen, try again.")
        LOG.info("WaveX %i.%i, memory chip %s", *self.version,
                 hello[:3].hex())
        if self.version < (9, 0):
            self.close()
            raise errors.RadioError(
                "This needs WaveX 9.0 or newer on the radio. Update it at "
                "wavexradio.com/flash first.")

    def read(self, addr, count):
        for _ in range(4):
            r = self.ask("R", addr, struct.pack(">H", count), more=count + 2)
            if r and crc16(r[:count]) == struct.unpack(">H", r[count:])[0]:
                return r[:count]
        raise errors.RadioError("Reading stopped. Check the cable, try again.")

    def erase(self, addr):
        if self.ask("E", addr, wait=4) is None:
            raise errors.RadioError("The radio stopped answering. Leave it "
                                    "on, plug the cable in fully, try again.")

    def write(self, addr, data):
        if self.ask("W", addr, data, wait=2) is None:
            raise errors.RadioError("Sending stopped. Leave the radio on, "
                                    "plug the cable in fully, try again.")

    def show(self, msg, cur, top):
        """9.4: an app tile, a few words and a bar on the radio's own screen"""
        pct = min(100, 100 * cur // max(1, top))
        new = not self._shown or self._shown[0] != msg
        if not self.shows or (not new and time.time() - self._shown[1] < 0.45):
            return
        data = bytes([pct])
        if new:
            icon, colour = TILES.get(msg.split(" ")[-1], (24, 6))
            data += bytes([icon, colour]) + msg[:21].encode("ascii", "replace")
        try:
            self.ask("P", data=data)
        except errors.RadioError:
            LOG.debug("The radio does not show the progress")
        self._shown = (msg, time.time())

    def close(self, good=False):
        """Q: the radio leaves the link, and restarts if anything changed;
        with a byte of data (9.4) what it shows stays for a moment"""
        if good:
            self.show(good, 1, 1)
        try:
            self.ask("Q", data=b"\x01" if good and self.shows else b"",
                     wait=0.6)
        except Exception:
            LOG.debug("No answer to Q")


def _writable(addr, length):
    return (CHAN_AT <= addr and addr + length <= CHAN_AT + CHAN_LEN) or \
        (ZONE_AT <= addr and addr + length <= ZONE_AT + SECTOR)


@directory.register
class WaveXUV32Radio(chirp_common.CloneModeRadio):
    """WaveX firmware on the Baofeng UV-32"""
    VENDOR = "Baofeng"
    MODEL = "UV-32 WaveX"
    BAUD_RATE = 115200
    NEEDS_COMPAT_SERIAL = False
    _memsize = IMAGE_LEN
    _link = None

    @classmethod
    def get_prompts(cls):
        rp = chirp_common.RadioPrompts()
        rp.experimental = (
            "This driver is for the WaveX firmware (9.0 or newer, "
            "wavexradio.com), not for Baofeng's own. It is new: export a CSV "
            "of your channels first.")
        rp.pre_download = rp.pre_upload = (
            "1. Turn the radio on and leave it on its home screen "
            "(press Back).\n"
            "2. Plug the programming cable in all the way.\n"
            "3. Close wavexradio.com pages that use the cable.\n"
            "4. Click OK. The radio shows what it is doing.\n"
            "Help: wavexradio.com/uv32/cps, Use CHIRP.")
        return rp

    @classmethod
    def match_model(cls, filedata, filename):
        return len(filedata) == IMAGE_LEN and filedata[:4] == b"CHXB" and \
            filedata[CHAN_LEN + 0x104:CHAN_LEN + 0x108] == b"UV32"

    def get_features(self):
        rf = chirp_common.RadioFeatures()
        rf.memory_bounds = (1, SLOTS)
        rf.has_bank = False
        rf.has_ctone = rf.has_cross = rf.has_rx_dtcs = True
        rf.has_dtcs_polarity = True
        rf.has_tuning_step = False
        rf.has_settings = True
        rf.can_odd_split = True
        rf.valid_modes = MODES
        rf.valid_tmodes = ["", "Tone", "TSQL", "DTCS", "Cross"]
        rf.valid_cross_modes = ["Tone->Tone", "Tone->DTCS", "DTCS->Tone",
                                "DTCS->", "->Tone", "->DTCS", "DTCS->DTCS"]
        rf.valid_dtcs_codes = chirp_common.DTCS_CODES
        rf.valid_duplexes = ["", "-", "+", "split", "off"]
        rf.valid_skips = ["", "S"]
        rf.valid_bands = [(100000000, 600000000)]
        rf.valid_tuning_steps = [5.0, 6.25, 8.33, 10.0, 12.5, 2.5, 1.0,
                                 0.5, 0.25]
        rf.valid_name_length = 11
        rf.valid_characters = CHARSET
        rf.valid_power_levels = POWERS
        return rf

    # ---- the cable ------------------------------------------------------
    def _say(self, msg, cur, top):
        status = chirp_common.Status()
        status.msg, status.cur, status.max = msg, cur, top
        self.status_fn(status)
        if self._link:           # the radio says it on its screen as well
            self._link.show(msg, cur, top)

    def _connect(self):
        self._link = None
        link = Link(self.pipe)
        link.open(lambda i: self._say("Looking for the radio", i, 12))
        self._link = link
        return link

    def _read_all(self, link):
        img = bytearray(b"\xff" * IMAGE_LEN)
        head = link.read(CHAN_AT, 16)
        count = struct.unpack("<I", head[4:8])[0]
        if head[:4] == b"CHXB" and 1 <= count <= SLOTS:
            size = 16 + count * REC
            img[:16] = head
            for at in range(16, size, 256):
                n = min(256, size - at)
                img[at:at + n] = link.read(CHAN_AT + at, n)
                self._say("Reading channels", at, size)
        else:                    # the radio is on the list in its firmware
            old = b""
            found = None
            for at in range(0, PROGRAM_LEN, 256):
                block = link.read(PROGRAM_AT + at, 256)
                self._say("Reading channels", at, PROGRAM_LEN)
                if found is None:
                    k = (old[-4:] + block).find(b"CHTB")
                    if k >= 0:
                        found = at + k - len(old[-4:])
                old += block
                if found is not None and len(old) >= found + 8:
                    count = min(128, struct.unpack(
                        "<I", old[found + 4:found + 8])[0])
                    if len(old) >= found + 8 + count * REC:
                        break
            if found is None:
                raise errors.RadioError("No channel list found on the radio.")
            img[:16] = b"CHXB" + struct.pack("<I", count) + bytes(8)
            img[16:16 + count * REC] = old[found + 8:found + 8 + count * REC]
        names = link.read(ZONE_AT, ZONE_LEN)
        if names[:4] != b"WXZN":
            names = b"WXZN" + bytes(ZONE_LEN - 4)
        img[CHAN_LEN:CHAN_LEN + ZONE_LEN] = names
        img[CHAN_LEN + 0x100:CHAN_LEN + 0x110] = \
            bytes(link.version) + bytes(2) + b"UV32" + bytes(8)
        return bytes(img)

    def sync_in(self):
        try:
            link = self._connect()
            good = False
            try:
                img = self._read_all(link)
                good = "All read"
            finally:
                self._link = None
                link.close(good)
        except errors.RadioError:
            raise
        except Exception as e:
            LOG.exception("Reading failed")
            raise errors.RadioError("Reading failed: %s" % e)
        self._mmap = memmap.MemoryMapBytes(img)
        self.process_mmap()

    def _list_image(self):
        """the list as it is sent: the head and the places up to the last
        channel, numbered"""
        last = 0
        for i in range(SLOTS):
            if self._used(self._memobj.chan[i]):
                last = i + 1
        if not last:
            raise errors.RadioError("There are no channels to send.")
        raw = bytearray(self._mmap.get_packed()[:16 + last * REC])
        raw[:16] = b"CHXB" + struct.pack("<I", last) + bytes(8)
        for i in range(last):
            at = 16 + i * REC
            if not self._used(self._memobj.chan[i]):
                raw[at:at + REC] = bytes(REC)
            raw[at + 8:at + 10] = struct.pack("<H", i + 1)
        return bytes(raw)

    def _send(self, link, base, data, msg, start, top):
        """wipe the sectors, write the pages, the first 16 bytes last: a
        transfer cut short leaves no half list that looks like a whole one"""
        if not _writable(base, len(data)):
            raise errors.RadioError("Refusing to write at %06X" % base)
        for at in range(0, len(data), SECTOR):
            link.erase(base + at)
        for at in range(0, len(data), 256):
            part = data[max(at, 16):at + 256]
            if part:
                link.write(base + max(at, 16), part)
            self._say(msg, start + at, top)
        link.write(base, data[:16])
        for at in range(0, len(data), 256):
            n = min(256, len(data) - at)
            if link.read(base + at, n) != data[at:at + n]:
                raise errors.RadioError("What the radio kept is not what was "
                                        "sent. Please send it again.")

    def sync_out(self):
        try:
            link = self._connect()
            good = False
            try:
                data = self._list_image()
                zones = self._mmap.get_packed()[CHAN_LEN:CHAN_LEN + ZONE_LEN]
                for base, magic in ((CHAN_AT, b"CHXB"), (ZONE_AT, b"WXZN")):
                    head = link.read(base, 16)
                    if head != b"\xff" * 16 and head[:4] != magic:
                        raise errors.RadioError(
                            "The radio's memory holds something at %06X that "
                            "WaveX did not put there. Nothing was changed. "
                            "Send the list once from wavexradio.com, which "
                            "asks about it." % base)
                self._send(link, CHAN_AT, data, "Writing channels", 0,
                           len(data) + 256)
                if zones[:4] == b"WXZN" and \
                        link.read(ZONE_AT, ZONE_LEN) != zones:
                    self._send(link, ZONE_AT, zones, "Writing zone names",
                               len(data), len(data) + 256)
                good = "All written"
            finally:
                self._link = None
                link.close(good)
        except errors.RadioError:
            raise
        except Exception as e:
            LOG.exception("Sending failed")
            raise errors.RadioError("Sending failed: %s" % e)

    # ---- the channels ---------------------------------------------------
    def process_mmap(self):
        self._memobj = bitwise.parse(MEM_FORMAT, self._mmap)

    def get_raw_memory(self, number):
        return repr(self._memobj.chan[number - 1])

    @staticmethod
    def _used(ch):
        return int(ch.freq) not in (0, 0xFFFFFFFF)

    @staticmethod
    def _text(chars):
        out = ""
        for c in chars:
            if str(c) in ("\x00", "\xff"):
                break
            out += str(c)
        return out.rstrip()

    def _zones(self):
        return ["None"] + ["%i%s" % (i + 1, ": " + n if n else "")
                           for i, n in enumerate(self._text(z.name) for z in
                                                 self._memobj.zone)]

    def _extra(self, mem, zone, own):
        mem.extra = RadioSettingGroup("extra", "Extra")
        names = self._zones()
        rs = RadioSetting("zone", "Zone", RadioSettingValueList(
            names, current_index=zone if zone < len(names) else 0))
        rs.set_doc("The WaveX zone this channel is in")
        mem.extra.append(rs)
        rs = RadioSetting("follow", "RX tone from Ch squelch",
                          RadioSettingValueBoolean(not own))
        rs.set_doc("On: the radio's own setting (Settings > Ch squelch) "
                   "decides whether this channel listens for its tone. "
                   "It counts for Tone Mode (None), Tone and DTCS")
        mem.extra.append(rs)

    def get_memory(self, number):
        ch = self._memobj.chan[number - 1]
        mem = chirp_common.Memory()
        mem.number = number
        if not self._used(ch):
            mem.empty = True
            return mem
        mem.freq = int(ch.freq) * 10
        shift = int(ch.shift)              # signed
        shift = (shift - (1 << 32) if shift >> 31 else shift) * 10
        if ch.notx:
            mem.duplex, mem.offset = "off", 0
        elif not shift:
            mem.duplex, mem.offset = "", 0
        elif abs(shift) > 70000000:
            mem.duplex, mem.offset = "split", mem.freq + shift
        else:
            mem.duplex = "+" if shift > 0 else "-"
            mem.offset = abs(shift)
        mem.name = self._text(ch.name)
        mem.mode = MODES[int(ch.mode) if int(ch.mode) < len(MODES) else 0]
        mem.power = POWERS[int(ch.power)]
        mem.skip = "S" if ch.skip else ""

        code = int("%o" % (int(ch.code) & 0x1FF))
        rxt = int(ch.code) >> 9 & 63
        own = bool(ch.rxown)
        tx, rx = ("", None, "N"), ("", None, "N")
        if ch.txdcs and code in chirp_common.DTCS_CODES:
            tx = ("DTCS", code, "R" if ch.txinv else "N")
        elif 1 <= int(ch.tone) <= 50:
            tx = ("Tone", chirp_common.TONES[int(ch.tone) - 1], "N")
        if own and ch.rxdcs and code in chirp_common.DTCS_CODES:
            rx = ("DTCS", code, "R" if ch.rxinv else "N")
        elif own and 1 <= rxt <= 50:
            rx = ("Tone", chirp_common.TONES[rxt - 1], "N")
        elif not own and tx[0] == "DTCS":
            rx = tx
        chirp_common.split_tone_decode(mem, tx, rx)
        self._extra(mem, int(ch.zone) & 15, own)
        return mem

    def validate_memory(self, mem):
        msgs = super().validate_memory(mem)
        if mem.empty:
            return msgs
        tx, rx = chirp_common.split_tone_encode(mem)
        if tx[0] == "DTCS" and rx[0] == "DTCS" and tx[1] != rx[1]:
            msgs.append(chirp_common.ValidationError(
                "WaveX keeps one DCS code per channel: use the same code to "
                "send and to receive"))
        if mem.duplex in ("+", "-", "split"):
            to = mem.offset if mem.duplex == "split" else \
                mem.freq + mem.offset * (1 if mem.duplex == "+" else -1)
            if not 100000000 <= to < 600000000:
                msgs.append(chirp_common.ValidationError(
                    "The transmit frequency must be between 100 and 600 MHz"))
        return msgs

    def set_memory(self, mem):
        ch = self._memobj.chan[mem.number - 1]
        if mem.empty:
            ch.set_raw(b"\x00" * REC)
            return
        fresh = not self._used(ch)
        zone = 0 if fresh else int(ch.zone) & 15
        follow = mem.tmode == "" if fresh else not ch.rxown
        for s in mem.extra or []:
            if s.get_name() == "zone":
                names = self._zones()
                if str(s.value) in names:
                    zone = names.index(str(s.value))
            elif s.get_name() == "follow":
                follow = bool(s.value)
        ch.set_raw(b"\x00" * REC)
        ch.freq = mem.freq // 10
        if mem.duplex == "split":
            ch.shift = (mem.offset - mem.freq) // 10 & 0xFFFFFFFF
        elif mem.duplex in ("+", "-"):
            ch.shift = mem.offset // 10 * \
                (1 if mem.duplex == "+" else -1) & 0xFFFFFFFF
        ch.notx = mem.duplex == "off"
        ch.number = mem.number
        ch.skip = mem.skip == "S"
        name = mem.name.rstrip()[:11]
        ch.name = name.ljust(12, "\x00")
        ch.zone = zone
        ch.mode = MODES.index(mem.mode)
        power = mem.power or P_SET
        ch.power = min(range(4), key=lambda i: abs(int(POWERS[i]) - int(power))
                       ) if power not in POWERS else POWERS.index(power)

        (txm, txv, txp), (rxm, rxv, rxp) = chirp_common.split_tone_encode(mem)
        code = 0
        if txm == "Tone":
            ch.tone = chirp_common.TONES.index(txv) + 1
        elif txm == "DTCS":
            ch.txdcs = 1
            ch.txinv = txp == "R"
            code = int(str(txv), 8)
        own = not (follow and mem.tmode in ("", "Tone", "DTCS"))
        if own:
            ch.rxown = 1
            if rxm == "DTCS":
                ch.rxdcs = 1
                ch.rxinv = rxp == "R"
                code = int(str(rxv), 8)
            elif rxm == "Tone":
                code |= (chirp_common.TONES.index(rxv) + 1) << 9
        ch.code = code

    # ---- the zone names -------------------------------------------------
    def get_settings(self):
        group = RadioSettingGroup("zones", "Zone names")
        for i in range(ZONES):
            group.append(RadioSetting(
                "zone%i" % i, "Zone %i" % (i + 1), RadioSettingValueString(
                    0, 11, self._text(self._memobj.zone[i].name), False,
                    CHARSET)))
        return RadioSettings(group)

    def set_settings(self, settings):
        for el in settings:
            if not isinstance(el, RadioSetting):
                self.set_settings(el)
            elif el.get_name().startswith("zone") and el.changed():
                text = str(el.value).rstrip()[:11]
                self._memobj.zone[int(el.get_name()[4:])].name = \
                    text.ljust(12, "\x00")
                self._memobj.zmagic = "WXZN"
