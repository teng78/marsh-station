#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../out/prev"
mkdir -p out/viz
sed 's@/tmp/rr4sim@/tmp/rr5prev@' scripts/veri.sh > scripts/old.sh
bash scripts/old.sh
sed -n '/^gcc /p' scripts/lab_host.sh | bash
for id in 3 4 5; do
    case $id in 3) params=0,5,6;;4) params=1,2,5;;5) params=2,96,2;;esac
    for k in {57..104}; do
        out/lab $id "$params" $k 0 1 "$(printf 'anim%d_%03d' "$id" "$k")"
    done
done
printf '%s\n' out/viz/anim*.gpu |xargs -P4 -n1 out/emulate
