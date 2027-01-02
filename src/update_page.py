"""Write the built firmware image into the flasher page, or check that the page matches.

    python3 update_page.py            update ../index.html from the built image
    python3 update_page.py --check    exit 1 if ../index.html does not match

The image is wavex-uv32.bin (WaveX Scanner), built by build.sh.
The version comes from the version strings inside the built binary, so
changing FW_VER or FW_TAG in main.c and running build.sh is enough.  The
script writes PROGRAMS.scan (image, len, crc, sha256), the version
heading and the saved-firmware file name.
"""
import argparse
import base64
import hashlib
import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parent
DEFAULT_PAGE = SRC.parent / "index.html"
KEY = "scan"
BIN_NAME = "wavex-uv32.bin"

# The version (FW_VER + FW_TAG) appears in these two strings in the firmware.
VERSION_RES = (
    re.compile(rb"FW ([0-9][0-9.]*[A-Za-z0-9]*)  chip "),
    re.compile(rb"WaveX ([0-9][0-9.]*[A-Za-z0-9]*)  wavexradio\.com"),
)
PROGRAMS_RE = re.compile(r"const PROGRAMS = \{(.*?)\};", re.S)
PROGRAM_ENTRY_RE = re.compile(
    r'scan: \{ b64: "([^"]*)", len: (\d+), crc: 0x([0-9A-Fa-f]{4}), sha256: "([0-9a-f]{64})" \}'
)
H1_RE = re.compile(r"<h1>WaveX firmware [^<]* for the Baofeng UV-32</h1>")
H1_VER_RE = re.compile(r"<h1>WaveX firmware ([^<]*) for the Baofeng UV-32</h1>")
NAME_RE = re.compile(r"wavex-uv32-[0-9A-Za-z.]+-with-my-choices\.bin")


def crc16(data):
    """CRC-16/XMODEM, the check the page runs on PROGRAM."""
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def binary_version(image, name):
    found = set()
    for rx in VERSION_RES:
        for m in rx.finditer(image):
            found.add(m.group(1).decode("ascii"))
    if not found:
        raise ValueError(f"no firmware version string found in {name}")
    if len(found) > 1:
        raise ValueError(f"{name} has different version strings: " + ", ".join(sorted(found)))
    return found.pop()


def image_want(image):
    version = binary_version(image, BIN_NAME)
    return {
        "version": version,
        "image": {
            "b64": base64.b64encode(image).decode("ascii"),
            "len": len(image),
            "crc": crc16(image),
            "sha256": hashlib.sha256(image).hexdigest(),
        },
    }


def page_problems(text, image):
    """Return (problems, expected). Each problem is one line of text."""
    want = image_want(image)
    w = want["image"]
    want["name"] = f"wavex-uv32-{want['version']}-with-my-choices.bin"
    out = []
    blocks = PROGRAMS_RE.findall(text)
    if len(blocks) != 1:
        out.append(f"expected one PROGRAMS block, found {len(blocks)}")
    else:
        entries = PROGRAM_ENTRY_RE.findall(blocks[0])
        if len(entries) != 1:
            out.append(f"PROGRAMS.{KEY}: expected one entry, found {len(entries)}")
        else:
            b64, ln, crc, sha = entries[0]
            ln, crc = int(ln), int(crc, 16)
            if b64 != w["b64"]:
                try:
                    img = base64.b64decode(b64, validate=True)
                except Exception:
                    out.append(f"PROGRAMS.{KEY} b64 is not valid base64")
                else:
                    if len(img) != w["len"]:
                        out.append(f"PROGRAMS.{KEY} image is {len(img)} bytes, the binary is {w['len']} bytes")
                    else:
                        out.append(f"PROGRAMS.{KEY} image bytes differ from {BIN_NAME}")
            if ln != w["len"]:
                out.append(f"PROGRAMS.{KEY} len is {ln}, expected {w['len']}")
            if crc != w["crc"]:
                out.append(f"PROGRAMS.{KEY} crc is 0x{crc:04X}, expected 0x{w['crc']:04X}")
            if sha != w["sha256"]:
                out.append(f"PROGRAMS.{KEY} sha256 is {sha}, expected {w['sha256']}")
        for key in sorted(set(re.findall(r"(\w+): \{ b64:", blocks[0])) - {KEY}):
            out.append(f"PROGRAMS has an unknown entry: {key}")
    heads = H1_VER_RE.findall(text)
    if heads != [want["version"]]:
        got = ", ".join(heads) if heads else "not found"
        out.append(f"heading says firmware {got}, expected {want['version']}")
    names = NAME_RE.findall(text)
    if not names:
        out.append("no saved-firmware file name found")
    for n in sorted(set(names)):
        if n != want["name"]:
            out.append(f"file name is {n}, expected {want['name']}")
    return out, want


def rewrite(text, want):
    w = want["image"]
    block = ('const PROGRAMS = {\n  %s: { b64: "%s", len: %d, crc: 0x%04X, sha256: "%s" }\n};' % (
        KEY, w["b64"], w["len"], w["crc"], w["sha256"]))
    text, n = PROGRAMS_RE.subn(lambda m: block, text, count=1)
    if n != 1:
        raise ValueError(f"expected one PROGRAMS block, found {n}")
    h1 = f"<h1>WaveX firmware {want['version']} for the Baofeng UV-32</h1>"
    text, n = H1_RE.subn(lambda m: h1, text)
    if n != 1:
        raise ValueError(f"expected one version heading, found {n}")
    text, n = NAME_RE.subn(lambda m: want["name"], text)
    if n < 1:
        raise ValueError("no saved-firmware file name found")
    return text


def summary(want):
    w = want["image"]
    return (f"firmware {want['version']}\n  {KEY}: {w['len']} bytes, CRC 0x{w['crc']:04X}, "
            f"sha256 {w['sha256']}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="check only; do not write the page")
    ap.add_argument("--dir", default=str(SRC), help="folder with the built image (default: src/)")
    ap.add_argument("page", nargs="?", default=str(DEFAULT_PAGE), help="flasher page (default: ../index.html)")
    args = ap.parse_args()
    bin_dir, page_path = Path(args.dir), Path(args.page)
    try:
        path = bin_dir / BIN_NAME
        image = path.read_bytes()
        if not image:
            raise ValueError(f"{path.name} is empty")
        with open(page_path, "r", encoding="utf-8", newline="") as f:
            text = f.read()
        probs, want = page_problems(text, image)
        if args.check:
            if probs:
                print(f"{page_path.name} does not match the built image:", file=sys.stderr)
                for p in probs:
                    print("  - " + p, file=sys.stderr)
                return 1
            print(f"{page_path.name} matches the built image:\n{summary(want)}")
            return 0
        if probs:
            new = rewrite(text, want)
            left, _ = page_problems(new, image)
            if left:
                print(f"{page_path.name} is still wrong after the update:", file=sys.stderr)
                for p in left:
                    print("  - " + p, file=sys.stderr)
                return 1
            if new != text:
                with open(page_path, "w", encoding="utf-8", newline="") as f:
                    f.write(new)
                print(f"{page_path.name} updated:\n{summary(want)}")
            else:
                print(f"{page_path.name} already matches the built image:\n{summary(want)}")
        else:
            print(f"{page_path.name} already matches the built image:\n{summary(want)}")
    except (ValueError, OSError) as e:
        print(f"update_page.py: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
