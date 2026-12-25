#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ];then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
o=/tmp/scan6
mkdir -p "$o"
verilator -cc --top-module scanout -Wno-WIDTH -Mdir "$o" rtl/display.sv rtl/mirror_stream.v --exe "$PWD/sim/scan6.cpp"
make -C "$o" -f Vscanout.mk -j6 OPT_FAST=-O3
"$o/Vscanout" out/viz/maxedit.gpu | tee outputs/scan.log
test "${PIPESTATUS[0]}" = 0
