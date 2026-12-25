#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/desk9 outputs/desk9
gcc -DFIELD_HOST -DHOST -Wall -Wextra -Werror -Wno-int-to-pointer-cast -std=c11 -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Iapp/desk -Iapp/firmware -Iapp/storage/b11/b10/shell sim/desk9.c app/storage/b11/b10/shell/vfs.c app/old/libc_min.c -o out/d9
out/d9 | tee outputs/desk9/host.txt
if [ ! -x out/emulate ];then bash scripts/veri.sh;fi
printf "%s\n" out/desk9/*.gpu | xargs -P4 -n1 out/emulate | sort >outputs/desk9/frames.csv
