#!/bin/sh
# Build WaveX for the Baofeng UV-32.  Needs: clang, lld, llvm (llvm-objcopy), python3.
#   Debian/Ubuntu:  sudo apt install clang lld llvm
#   macOS:          brew install llvm lld   (then put $(brew --prefix llvm)/bin first in PATH)
set -e
cd "$(dirname "$0")"
CF="-DWX_AU_CB=${WX_AU_CB:-0} -DWX_PAGER=${WX_PAGER:-0} --target=thumbv6m-none-eabi -mcpu=cortex-m0 -mthumb -Oz -ffreestanding -nostdlib -fno-builtin -fno-jump-tables -fno-unwind-tables -fno-asynchronous-unwind-tables -fomit-frame-pointer -Wall -Wextra -Werror"
clang $CF -c start.S -o start.o
build_one() {                                       # preset number, output image, elf, map
    clang $CF -DWX_PRESET=$1 -c main.c -o main.o
    ld.lld -T link.ld --gc-sections -Map=$4 -o "$3" start.o main.o
    llvm-objcopy -O binary "$3" "$2"
    n=$(wc -c < "$2")
    echo "$2: $n bytes, $(( (n + 1023) / 1024 )) of 120 blocks, $(( 122880 - n )) free"
    [ "$n" -le 122880 ] || { echo "too big for the radio"; exit 1; }
}
if [ "${WX_AU_CB:-0}" != 0 ] || [ "${WX_PAGER:-0}" != 0 ]; then
    # Variant builds (pager, AU CB): one full image with that option compiled in, page untouched.
    build_one 0 wavex-uv32.bin fw.elf fw.map
else
    build_one 0 wavex-uv32.bin fw.elf fw.map
    build_one 1 wavex-uv32-listen.bin fw-listen.elf fw-listen.map
    build_one 2 wavex-uv32-lite.bin fw-lite.elf fw-lite.map
    # The flasher page embeds all three images: write PROGRAMS, the version text
    # and the file names into ../index.html.  WX_NO_PAGE=1 skips the update
    # (CI checks the committed page instead).
    if [ "${WX_NO_PAGE:-0}" = 0 ]; then
        python3 update_page.py
    fi
fi
