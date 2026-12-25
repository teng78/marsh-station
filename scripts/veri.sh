#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ];then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
o=/tmp/rr9sim
mkdir -p "$o"
verilator -cc --top-module native_gpu -Wno-WIDTH -Mdir "$o" rtl/native.sv rtl/fine.sv rtl/wetland.sv --exe "$PWD/sim/native.cpp"
make -C "$o" -f Vnative_gpu.mk -j8 OPT_FAST=-O3
cp "$o/Vnative_gpu" out/emulate
