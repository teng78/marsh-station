from pathlib import Path as P
import struct
def beats(src,dst):
 data=P(src).read_bytes()
 P('boot/'+dst+'.hex').write_text(''.join(('%032x\n'%int.from_bytes(data[i:i+16],'little')) for i in range(0,len(data),16)))

beats('out/viz/gen3_0_1.gpu.raw','heat')
ops=list(struct.iter_unpack('<II',P('out/viz/gen3_0_1.gpu').read_bytes()))
assert len(ops)<4096
P('boot/heat_ops.hex').write_text('%016x\n'%len(ops)+''.join('%08x%08x\n'%(a,v)for a,v in ops))
