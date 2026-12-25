"""Loop back synthesized NXV1 packets from RTL raster results. No COM or board access."""
from pathlib import Path as P
import struct,itertools,binascii,subprocess
import numpy as np
from PIL import Image
from reference import raw
root=P('out/ui_samples')
root.mkdir(exist_ok=True)
exe=P('viewer/NexysView.exe').resolve()
def packet(dst,data,led,part=0):
    p=bytearray(struct.pack('<BBHHBBIHBB',0,16,0,led,0,40,0xfe820000+part if part else 0,0,192,72))
    for c,g in itertools.groupby(data):
        n=len(list(g))
        while n:p.extend([min(255,n),c]);n-=min(255,n)
    p.append(0);p.extend(struct.pack('>H',binascii.crc_hqx(p,65535)))
    dst.write_bytes(b'NXV1'+p)
def viewer(*a):
    subprocess.run([exe,*a],creationflags=subprocess.CREATE_NO_WINDOW,check=True,timeout=60)
for i,name in enumerate('menu0 menu6 edit0 edit1 err0_4 sort3_017 fib99_99 hello18 gen3_0_1 gen4_2_1 gen5_2_0 sort4_496'.split()):
    src=raw(name);a=src[2::5,2::5]
    data=(((a>>9)<<5)|((a>>5&7)<<2)|(a>>2&3)).astype('uint8').tobytes()
    led=[0x600,0x606,0x670,0x680,0x678,0x610,0x622,0x632,0x640,0x650,0x660,0x612][i]
    packet(root/(name+'.pkt'),data,led)
    if led in [0x622,0x632,0x612]:
        bands=root/(name+'_bands');bands.mkdir(exist_ok=True)
        packed=src.astype('u1').tobytes()+(src>>8).astype('u1').tobytes()
        for j in range(50):packet(bands/('%02d.pkt'%(j+1)),packed[j*19200:(j+1)*19200],led,j+1)
        viewer('--bands',bands,root/name)
        actual=np.asarray(Image.open(root/(name+'.full.png')).convert('RGB'))
        expected=np.asarray(Image.open('outputs/viz/'+name+'.png').convert('RGB'))
        assert np.array_equal(actual,expected)
        print('PASS synthetic 50-band restore and wrong-preview rejection',name,'480000 exact')
viewer('--assist',root)
a=np.asarray(Image.open(root/'edit0.ui.png').convert('RGB'))
assert not (a[125:240,415:744].max(axis=2)>150).any()
assert len(list(root.glob('*.ui.png')))==12
print('PASS enhanced preview, blank editor tail, 12 screens')
