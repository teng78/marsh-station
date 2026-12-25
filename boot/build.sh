#!/bin/bash
set -euo pipefail
p=riscv64-unknown-elf
cc=($p-gcc -Os -march=rv32i -mabi=ilp32 -fno-pic -ffreestanding -fno-strict-aliasing -fno-builtin -nostdlib -nostartfiles -mno-relax -msmall-data-limit=0 -Wall -Wextra -Werror)
"${cc[@]}" -Wl,-T,h12/fw/link.ld,-Map,boot/loader.map boot/start.S boot/loader.c -o boot/loader.elf
"${cc[@]}" -Wl,-T,h13/fw/app.ld,-Map,boot/hello.map boot/hello.S -o boot/hello.elf
for n in hello loader;do
    $p-objcopy -O binary boot/$n.elf boot/$n.bin
    $p-objdump -d boot/$n.elf > boot/$n.dis
done
python3 - <<'PY'
import struct
from pathlib import Path
b=Path('boot/loader.bin').read_bytes()
assert len(b)<=16384
Path('boot/rom.hex').write_text(''.join('%08x\n'%n for n in struct.unpack('<4096I',b.ljust(16384,b'\0'))))
print(len(b),'boot bytes')
PY
python3 -B boot/image.py
gcc -Wall -Wextra -Werror -fno-strict-aliasing -DHOST -O2 -fsanitize=undefined -fno-sanitize-recover=all -o boot/parser boot/loader.c
python3 -B boot/bad.py
