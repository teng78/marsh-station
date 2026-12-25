from pathlib import Path
import sys
sys.path.insert(0,'boot')
from image import make,save
def asset(name):return bytes.fromhex(Path('rtl/'+name+'.hex').read_text())
src=Path('out/app')
code=(src/'code.bin').read_bytes()
data=(src/'data.bin').read_bytes()
ring=art=Path('generated/atlas.bin').read_bytes()
score=Path('generated/score.bin').read_bytes()
pcm=asset("r1pcm")
assert len(pcm)==1080+8400
reload_pcm=pcm[1080+256:]+bytes([128])*48
assert len(reload_pcm)==8192
Path('boot/immediate.hex').write_text(''.join('%02x\n'%b for b in pcm[:1336]))
assert len(score)==0x27b00 and len(art)==47*8192 and len(art)<=0x80000
assert len(code)<=0x200000 and len(data)<=16384 and 0x80a00000+len(art)<=0x81000000
nm={t[2]:int(t[0],16) for t in (l.split() for l in (src/'main.nm').read_text().splitlines()) if len(t)==3}
for n in ['enter_store','leave_store','lab_store']:
    assert code[nm[n]-0x80000000+0:nm[n]-0x80000000+4][0]&127==35
Path('generated/stores.vh').write_text(''.join("`define %s 32'h%08x\n"%(n.upper(),nm[n]+4) for n in ('enter_store','leave_store','lab_store')))
save(make([(0x80000000,code,(len(code)+15)&~15,5),(0x80200000,data,(len(data)+15)&~15,6),
           (0x80ab0000,reload_pcm,len(reload_pcm),4),(0x80a80000,score,len(score),4),(0x80a00000,art,len(art),4)],0xc01))

import re
dump=(src/'main.dump').read_text()
with open('generated/stores.vh','a') as out:
    for name,offset,num in [('READ_CTRL','700000',1),('SERVICE','70001c',3)]:
        stores=re.findall(r'^([a-f0-9]+):.*?\bsw\s+[^\n]+?# '+offset+r'\b',dump,re.M)
        assert len(stores)==num, stores
        for n,v in enumerate(stores):
            out.write("`define %s%d 32'h%08x\n"%(name,n,int(v,16)+4))

# Factor only the ROM emulator. SPI pages, loader, sealed DDR and CRC see raw bytes.
import struct
raw=Path('boot/image.bin').read_bytes()
head=raw[:-len(ring)]
assert raw[len(head):]==ring and len(head)%16==0 and len(head)<=131072+len(score)
# Retain the SPI byte stream. A 72-bit ROM carries nine bytes per row,
# including parity bits. Place the variable firmware tail in logic ROM.
firm=head[:-len(score)]
assert head[len(firm):]==score and 65536<len(firm)<=131072
for name,s in [('prefix',firm[:65536]),('extension',firm[65536:])]:
    Path('boot/'+name+'.hex').write_text(''.join('%08x\n'%q for q, in struct.iter_unpack('<I',s)))
padded=score.ljust(18432*9,b'\0')
for n,buf in [('base',padded[:16384*9]),('tail',padded[16384*9:])]:
    Path('boot/music_'+n+'.hex').write_text(''.join(buf[i:i+9][::-1].hex()+'\n' for i in range(0,len(buf),9)))
defs={'PREFIX':len(head),'MUSIC_OFFSET':len(firm)}
def pack(t,n):
    lookup={}
    indices=[lookup.setdefault(t[j:j+n],len(lookup)) for j in range(0,len(t),n)]
    assert len(lookup)<=4096 and len(t)%n==0
    defs['MAP%d'%n]=len(indices)
    Path('boot/r%d.hex'%n).write_text(''.join('%03x\n'%p for p in indices))
    flat=b''.join(lookup)
    assert b''.join(flat[j*n:j*n+n] for j in indices)==t
    return flat
words=pack(pack(pack(ring,64),16),4)
defs['WORDS']=len(words)//4
Path('boot/rwords.hex').write_text(''.join('%08x\n'%q for q, in struct.iter_unpack('<I',words)))
with open('generated/image.vh','a') as f:
    for k,v in defs.items():f.write('`define %s %d\n'%(k,v))
print('ROM map',defs,'bytes',len(words)+sum(v*12//8 for k,v in defs.items() if k.startswith('MAP')))
