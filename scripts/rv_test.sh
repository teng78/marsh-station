#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ];then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
python3 scripts/rv_test.py
o=/tmp/rr9_cpu
mkdir -p "$o"
verilator -cc --top-module rv32_core -Wno-WIDTH -Mdir "$o" rtl/rv32_core.v --exe "$PWD/sim/rv_lab.cpp"
make -C "$o" -f Vrv32_core.mk -j8 OPT_FAST=-O3
cp "$o/Vrv32_core" out/rvcore
printf '%s\n' key{0..5} mouse invalid |xargs -P 5 -I@ bash -ec 'm=0; if [ "@" = mouse ];then m=1;fi;out/rvcore @ $m <out/rv/@.in >outputs/rv/@.csv'
printf '10 53 0 0\n90 32 0 0\n105 32 0 0\n151 27 0 0\n168 27 0 0\n' >out/rv/overlap.in
out/rvcore overlap 0 <out/rv/overlap.in >outputs/rv/overlap.csv
printf '%s\n' out/rv/*.gpu |xargs -P 5 -n1 out/emulate >outputs/rv/pages.csv
