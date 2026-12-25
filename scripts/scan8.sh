#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ];then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
o=/tmp/rr9_scan8
mkdir -p "$o"
verilator -cc --top-module scanout -Wno-WIDTH -Mdir "$o" rtl/display.sv rtl/mirror_stream.v --exe "$PWD/sim/scan8.cpp"
make -C "$o" -f Vscanout.mk -j6 OPT_FAST=-O3
for name in maxedit actual_fire actual_water stress000 loss204;do
 "$o/Vscanout" "${1:-sim/scan8}/$name.gpu" "out/scan8-$name.bin"
done
