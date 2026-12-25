#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
binary=$(mktemp)
trap 'rm -f -- "$binary"' EXIT
s=app/storage
gcc -std=c11 -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable -Wno-unused-const-variable \
    -Wno-int-to-pointer-cast -Wno-sign-compare -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DHOST -DFIELD_HOST -Iapp/desk -Iapp/firmware -I$s/b11/b10/shell -I$s/fw \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    sim/shell12.c app/desk/shell.c app/old/console.c app/old/libc_min.c $s/b11/b10/shell/vfs.c $s/fw/ramfs.c -o "$binary"
"$binary"
