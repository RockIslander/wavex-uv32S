#!/bin/sh
# Build WaveX Scanner (wavex_scanner branch) for the Baofeng UV-32.  Receive only.
# Needs: clang, lld, llvm (llvm-objcopy, llvm-nm or GNU nm), python3.
#   Debian/Ubuntu:  sudo apt install clang lld llvm
#   macOS:          brew install llvm lld   (then put $(brew --prefix llvm)/bin first in PATH)
#   WX_PAGER=1      adds the POCSAG pager app (receive only)
#   WX_NO_PAGE=1    skips rewriting the flasher page (CI checks the committed page instead)
set -e
cd "$(dirname "$0")"
CF="-DWX_PAGER=${WX_PAGER:-0} --target=thumbv6m-none-eabi -mcpu=cortex-m0 -mthumb -Oz -ffreestanding -nostdlib -fno-builtin -fno-jump-tables -fno-unwind-tables -fno-asynchronous-unwind-tables -fomit-frame-pointer -Wall -Wextra -Werror"
clang $CF -c start.S -o start.o
clang $CF -c main.c -o main.o
ld.lld -T link.ld --gc-sections -Map=fw.map -o fw.elf start.o main.o
NM=nm
if command -v llvm-nm >/dev/null 2>&1; then NM=llvm-nm; fi
syms=$("$NM" fw.elf)
if printf '%s\n' "$syms" | grep -Eq '(^|[[:space:]])__aeabi_uidiv(mod)?$'; then
    echo "error: fw.elf links a software divide symbol:" >&2
    printf '%s\n' "$syms" | grep -E '__aeabi_uidiv' >&2
    exit 1
fi
llvm-objcopy -O binary fw.elf wavex-uv32.bin
n=$(wc -c < wavex-uv32.bin)
echo "wavex-uv32.bin: $n bytes, $(( (n + 1023) / 1024 )) of 120 blocks, $(( 122880 - n )) free"
[ "$n" -le 122880 ] || { echo "too big for the radio"; exit 1; }
if [ "${WX_PAGER:-0}" = 0 ] && [ "${WX_NO_PAGE:-0}" = 0 ]; then
    python3 update_page.py
fi
