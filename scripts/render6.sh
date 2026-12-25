#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
bash scripts/veri.sh
mkdir -p out/reference
gcc -std=c11 -O2 -DFIELD_HOST -Iapp/input -Iapp/game -Iapp/firmware -Iapp/desk sim/frames.c app/game/game.c -o out/picture
out/picture >outputs/timeline.csv
#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/viz
python3 scripts/cases.py
gcc -std=c11 -fno-strict-aliasing -DFIELD_HOST -O2 -Wall -Wextra -Werror -Wno-int-to-pointer-cast -Iapp/desk -Iapp/firmware -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie sim/lab_host.c app/desk/{hello,crc,fib,sort}.c -o out/lab
out/lab | tee outputs/model.log
bash scripts/edge6.sh post
grep '^out/viz/' out/raster6.txt|sort >outputs/viz.csv
grep '^out/reference/' out/raster6.txt|sort >outputs/raster.csv
