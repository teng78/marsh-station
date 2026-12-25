"""Standalone behavioral model tests only. No device or serial dependencies."""
from pathlib import Path
import os
import subprocess,sys,hashlib
v=Path(os.environ["XILINX_VIVADO"]) / "bin"
root=Path(__file__).resolve().parents[1]
def test(top):
    out=root/'out'/('sim_'+top+sys.argv[1])
    out.mkdir()
    def run(name,*args):
        with (out/(name+'.stdout')).open('wb') as f:
            subprocess.run([v/(name+'.bat'),*args],cwd=out,check=True,stdout=f,stderr=subprocess.STDOUT)
    run('xvlog','--sv','-i','../../rtl','../../rtl/write_wire.v','../../rtl/mmio.v','../../rtl/reader.v','../../sim/nor.sv','../../sim/tb_'+top+'.sv')
    run('xelab','tb_'+top,'-s',top)
    run('xsim',top,'-runall')
    log=(out/'xsim.log').read_text()
    assert 'PASS' in log and 'Fatal:' not in log and 'Error:' not in log
    print(next(l for l in log.splitlines() if 'PASS' in l))
for top in ('writer','gate'):test(top)
# The model maps only A/B. Reconstruct full synthetic NOR with outside sentinels.
slots=(root/'app/storage/out/host/last.bin').read_bytes()
assert len(slots)==0x40000
chip=bytearray(bytes(range(256))*65536)
def outside():return hashlib.sha256(chip[:0xfa0000]+chip[0xfe0000:]).hexdigest()
a=outside()
chip[0xfa0000:0xfe0000]=slots
assert outside()==a
print('Synthetic model only, pre/post outside SHA-256',a,outside())
