#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/{reference,viz}
gcc -O2 -DFIELD_HOST -Iapp/input -Iapp/game -Iapp/firmware -Iapp/desk sim/r6edges.c app/game/game.c -o out/edge6
out/edge6
gcc -O2 -DFIELD_HOST -fno-strict-aliasing -Wno-int-to-pointer-cast -Iapp/desk -Iapp/firmware sim/r6edit.c app/desk/{hello,crc,fib,sort}.c -o out/edit6
out/edit6
if [[ $1 == pre ]];then
 cp out/reference/*.gpu out/viz/*.gpu out/pre/
 find out/pre -name '*.gpu' | xargs -P 6 -n1 out/r5emu >out/raster5.txt
else
 find out/reference out/viz -name '*.gpu' | xargs -P 6 -n1 out/emulate >out/raster6.txt
fi
