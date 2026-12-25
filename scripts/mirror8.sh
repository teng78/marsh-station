#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ];then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
o=/tmp/rr9_wire8
mkdir -p "$o"
verilator -cc --top-module mirror_stream -Wno-WIDTH -Mdir "$o" rtl/mirror_stream.v --exe "$PWD/sim/mirror8.cpp"
make -C "$o" -f Vmirror_stream.mk -j4 OPT_FAST=-O3
"$o/Vmirror_stream"
