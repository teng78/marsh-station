#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/h13fw
p=riscv64-unknown-elf
for name in app entry; do
    f=out/h13fw/$name
    ld=h13/fw/app.ld
    if [[ "$name" = entry ]]; then ld=h12/fw/link.ld; fi
    $p-gcc -nostdlib -march=rv32i -mabi=ilp32 -mno-relax -fno-pic -Wl,-T,$ld -o "$f.elf" "h13/fw/$name.S"
    $p-objdump -d "$f.elf" > "$f.dis"
    $p-objcopy -O binary "$f.elf" "$f.bin"
done
python3 - <<'PY'
from pathlib import Path
import struct
b=Path("out/h13fw/entry.bin").read_bytes()
assert len(b)<=16384 and len(b)%4==0
Path("h13/fw/rom.hex").write_text(''.join("%08x\n"%a for a in struct.unpack('<4096I',b.ljust(16384,b'\0'))))
print("H13 total ROM",len(b),"bytes")
PY
