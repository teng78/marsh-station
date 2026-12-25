#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ];then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
o=/tmp/rr9desk_cpu
mkdir -p "$o" out/desk9 outputs/desk9
python3 - <<'PY'
from pathlib import Path
from struct import unpack_from
import zlib
raw=Path('boot/image.bin').read_bytes()
for i,name in enumerate(['code','data']):
    off,addr,n,mem,flags,crc=unpack_from('<6I',raw,32+32*i)
    v=Path('out/app/'+name+'.bin').read_bytes()
    assert addr==0x80000000+0x200000*i and v==raw[off:off+len(v)] and 0<=n-len(v)<16 and zlib.crc32(raw[off:off+n])==crc
PY
verilator -cc --top-module rv32_core -Wno-WIDTH -Mdir "$o" rtl/rv32_core.v --exe "$PWD/sim/desk9_rv.cpp"
make -C "$o" -f Vrv32_core.mk -j3 OPT_FAST=-O3
"$o/Vrv32_core" >outputs/desk9/rv.csv 2>outputs/desk9/rv.txt
cat outputs/desk9/rv.txt
