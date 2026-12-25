#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/viz
python3 scripts/cases.py
gcc -std=c11 -fno-strict-aliasing -DFIELD_HOST -O2 -Wall -Wextra -Werror -Wno-int-to-pointer-cast -Iapp/desk -Iapp/firmware -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie sim/lab_host.c app/desk/{hello,crc,fib,sort}.c -o out/lab
out/lab | tee outputs/model.log
printf '%s\n' out/viz/{anim*,menu*,edit*,gen*,hello*,max*,err*,idle*}.gpu | xargs -P 4 -n 1 out/emulate > out/first.csv
printf '%s\n' out/viz/{fib*,sort*}.gpu | xargs -P 5 -n 1 out/emulate > out/lists.csv
cat out/first.csv out/lists.csv | sort -u > outputs/viz.csv
