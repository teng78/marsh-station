#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/host evidence
flags=(-std=c11 -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie -DHOST -Ib11/b10/shell -Ib11/snap -Ifw)
core=(fw/codec.c b11/b10/shell/{vfs,libc_min}.c)
gcc "${flags[@]}" b11/tests/codec.c "${core[@]}" -o out/host/codec
gcc "${flags[@]}" tests/adapter.c fw/flash.c "${core[@]}" -o out/host/adapter
cd out/host
./codec | tee ../../evidence/codec.log
for i in {0..10};do
  ./adapter "$i"
  python3 -B ../../tests/adapter_check.py "$i"
done | tee ../../evidence/adapter.log
