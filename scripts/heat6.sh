#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
for rev in 5 6; do
  prefix=
  if [[ $rev == 5 ]];then prefix=r5/;fi
  gcc -O2 -fno-strict-aliasing -Wno-int-to-pointer-cast -DFIELD_HOST -I${prefix}app/desk -I${prefix}app/firmware sim/heat6.c ${prefix}app/desk/{crc,hello,sort,fib}.c -o out/heat$rev
  out/heat$rev out/heat$rev.bin
done
