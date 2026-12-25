#!/bin/bash
# No FPGA or driver required. Build only the Verilated CPU and test adapter.
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -e /tmp/rr2dep/usr/bin/verilator ]; then
    export VERILATOR_ROOT=/tmp/rr2dep/usr/share/verilator
    export PATH=/tmp/rr2dep/usr/bin:$PATH
fi
o=/tmp/r12_tour_cpu/vb
out=outputs/tour12_rv
mkdir -p "$o" "$out" out/tour12_rv
ulimit -c 0
python3 -B - <<'PY' > "$out/inputs.sha256"
from pathlib import Path
from struct import unpack_from
from hashlib import sha256
import re,zlib
assert __debug__
raw=Path("boot/image.bin").read_bytes()
for index,name in enumerate(("code","data")):
    off,addr,n,mem,flags,crc=unpack_from("<6I",raw,32+32*index)
    section=Path("out/app/"+name+".bin").read_bytes()
    assert addr==0x80000000+(index<<21) and 0<=n-len(section)<16
    assert raw[off:off+n]==section.ljust(n,b"\0") and zlib.crc32(raw[off:off+n])==crc
symbols={n:int(t,16) for t,n in re.findall(r"^([0-9a-f]+) \w (.+)$",Path("out/app/main.nm").read_text(),re.M)}
stores=Path("generated/stores.vh").read_text()
for key in ("enter_store","leave_store","lab_store"):
    assert int(re.search(key.upper()+r"\s+32'h([a-f0-9A-F]+)",stores)[1],16)==symbols[key]+4
for fn in ("boot/image.bin","out/app/code.bin","out/app/data.bin","out/app/main.nm","generated/stores.vh","rtl/rv32_core.v","sim/tour12_rv.cpp","scripts/tour12_rv.sh"):
    print(sha256(Path(fn).read_bytes()).hexdigest()+"  "+fn)
PY
verilator -cc --top-module rv32_core -Wno-WIDTH -Mdir "$o" rtl/rv32_core.v --exe "$PWD/sim/tour12_rv.cpp"
make -C "$o" -f Vrv32_core.mk -j2 OPT_FAST=-O3 > out/tour12_rv/build.log
"$o/Vrv32_core" > "$out/stages.csv" 2> "$out/run.log"
sha256sum --check "$out/inputs.sha256" >> "$out/run.log"
cat "$out/run.log"
