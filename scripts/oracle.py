"""Decode the exact independent IMA reference, including loop endpoints and signed envelope."""
from pathlib import Path
import hashlib
directory=Path("boot")
data=Path("generated/score.bin").read_bytes()
step=[int(x,16) for x in Path('rtl/step.hex').read_text().split()]
file=(directory/'dma.hex')
file.write_text(''.join(('%032x\n'%int.from_bytes(data[i:i+16],'little')) for i in range(0,len(data),16)))
all_samples=bytearray()
for name,start,n in [('win',0,298848),('loss',0x24800,26100)]:
 pred=idx=0;raw=bytearray()
 for i in range(n):
    code=(data[start+i//2]>>(4*(i%2)))&15
    if i:
        u=step[idx]
        diff=(u>>3)+(u if code&4 else 0)+(u//2 if code&2 else 0)+(u//4 if code&1 else 0)
        pred=max(-32768,min(32767,pred+(-diff if code&8 else diff)))
        idx=max(0,min(88,idx+[-1,-1,-1,-1,2,4,6,8][code&7]))
    raw.append(128 if i==n-1 else 128+((pred*min(255,i,n-i))>>16))
 print(name,n,hashlib.sha256(raw).hexdigest())
 all_samples+=raw
(directory/'expect.hex').write_text(''.join('%02x\n'%i for i in all_samples))
