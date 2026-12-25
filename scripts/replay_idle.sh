#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ];then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
obj=$(mktemp -d)
# This version of Verilator needs stand-alone roots before elaboration.
sed '/^module board_controls/,$d' rtl/tilt.sv > "$obj/filters.sv"
build_one() {
  verilator -cc --top-module "$1" -Wno-WIDTH -Mdir "$obj" "$obj/filters.sv" --exe "$PWD/sim/$2.cpp"
  make -C "$obj" -f "V$1.mk" -j2 OPT_FAST=-O2
}
build_one tilt_filter noise
build_one stable_input debounce
"$obj/Vtilt_filter" <outputs/bench/motion1.csv | tee outputs/bench/replay.log
"$obj/Vstable_input" | tee -a outputs/bench/replay.log
