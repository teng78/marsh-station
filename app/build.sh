#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 -B app/catalog.py
mkdir -p out/app
cd out/app
cc=riscv64-unknown-elf
f=../../app
common=(-DTOUR_RUNTIME -march=rv32i -mabi=ilp32 -ffreestanding -fno-builtin -fno-pic -fno-stack-protector -fno-jump-tables -msmall-data-limit=0 -Wall -Wextra -Werror -fstack-usage -I$f/desk)
game=(-O2 -fno-inline -fno-ipa-cp -fno-ipa-sra -I$f/input -I$f/game -I$f/firmware)
objects=(start.o)
for src in "$f/input/actions.c" "$f/input/mmio.c" "$f/game/game.c" "$f/old/game_run.c";do
    name=g_$(basename "$src" .c).o
    $cc-gcc "${common[@]}" "${game[@]}" -c "$src" -o "$name"
    objects+=("$name")
done
$cc-gcc "${common[@]}" -Os -c $f/start.S $f/desk/bridge.S $f/art.c -I$f/firmware $f/desk/{desktop,run,hello,fib,sort,crc,tour}.c $f/desk/sandbox.S
$cc-gcc "${common[@]}" -Os -fno-strict-aliasing -I$f/firmware -c $f/desk/lab.c -o lab.o
s=$f/storage
$cc-gcc "${common[@]}" -Os -I$s/b11/b10/shell -I$s/b11/snap -I$s/fw -c $s/b11/b10/shell/vfs.c $s/fw/codec.c $s/fw/flash.c $f/old/console.c $f/desk/shell.c $f/old/libc_min.c -I$f/firmware $f/desk/workspace.c
objects+=(bridge.o workspace.o lab.o art.o desktop.o tour.o run.o hello.o fib.o sort.o crc.o sandbox.o console.o flash.o libc_min.o codec.o shell.o vfs.o)
$cc-gcc -march=rv32i -mabi=ilp32 -nostdlib -nostartfiles -Wl,--no-relax,-T,$f/link.ld,-Map,main.map "${objects[@]}" -lgcc -o main.elf
cat *.su > stack.txt
$cc-objdump -d -M no-aliases main.elf > main.dump
$cc-nm -n main.elf > main.nm
$cc-size -A main.elf
$cc-objcopy -O binary -j .text main.elf code.bin
$cc-objcopy -O binary -j .rodata main.elf data.bin
cd ../..
python3 -B app/package.py
