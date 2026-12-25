#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ];then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
o=/tmp/rr9spi
mkdir -p "$o"
verilator -cc --top-module boot_port -Wno-WIDTH -Wno-PINMISSING -Igenerated -Mdir "$o" boot/source.sv boot/boot_reader.v --exe "$PWD/sim/spi9.cpp"
make -C "$o" -f Vboot_port.mk -j2 OPT_FAST=-O3
"$o/Vboot_port" | tee outputs/spi9.log
