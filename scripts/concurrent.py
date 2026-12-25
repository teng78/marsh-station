from pathlib import Path as P
import struct
def beats(src,dst):
 data=P(src).read_bytes()
 P('boot/'+dst+'.hex').write_text(''.join(('%032x\n'%int.from_bytes(data[i:i+16],'little')) for i in range(0,len(data),16)))
beats('generated/atlas.bin','art')
beats('out/reference/stress000.gpu.raw','picture')
ops=list(struct.iter_unpack('<II',P('out/reference/stress000.gpu').read_bytes()))
assert len(ops)<1024
P('boot/ops.hex').write_text('%016x\n'%len(ops)+''.join('%08x%08x\n'%(a,v)for a,v in ops))
