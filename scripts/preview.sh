#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p out/reference
gcc -std=c11 -O2 -DFIELD_HOST -Iapp/input -Iapp/game -Iapp/firmware -Iapp/desk sim/frames.c app/game/game.c -o out/picture
out/picture >outputs/timeline.csv
printf '%s\n' out/reference/*.gpu | xargs -P 6 -n 1 out/emulate > outputs/raster.csv
