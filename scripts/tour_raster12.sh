#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -x out/emulate ]; then bash scripts/veri.sh; fi
printf "%s\n" out/tour12_rv/*.gpu | xargs -P3 -n1 out/emulate | sort >outputs/tour12_rv/raster.csv
test "$(wc -l <outputs/tour12_rv/raster.csv)" -eq 17
echo 'PASS 17 RTL raster snapshots'
