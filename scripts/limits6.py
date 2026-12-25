"""Exercise exact record-count edges through GPU -> simulated DDR -> pins -> UART -> viewer."""
from wire6 import *
from viewer6 import do
from pages6 import pack,render,pixels
from PIL import Image
import subprocess
def run(count):
    d=P('outputs/limits');d.mkdir(exist_ok=True)
    file=P('out/limit%d.gpu'%count);lines=P('out/limit%d.bin'%count)
    ops=[(28,0x52455354),(48,0),(52,0x41120000)]
    for i in range(count):
        c=0x9ef if i%2 else 0xfd8
        z=2+i%3;x=10+(i%16)*48;y=9+i//16*36
        ops.extend([(4,x+(y<<16)),(8,6*z+((c&63)<<10)+(7*z<<16)+(c//64<<26)),(12,32+i%95),(56,1+4*((256+z//2)//z))])
    ops.append((16,4))
    file.write_bytes(b''.join(struct.pack('<II',*op) for op in ops))
    for cmd in [['out/emulate',file.as_posix()],['/tmp/scan6/Vscanout',file.as_posix(),lines.as_posix()]]:
        subprocess.run(['wsl.exe','-e',*cmd],check=True)
    wire=lines.read_bytes()
    starts=[m.start()for m in re.finditer(b'NXV[12]',wire)]
    b=next(wire[a:e]for a,e in zip(starts,starts[1:]) if wire[a+3]==50)
    body,m=split(b)
    image=np.fromfile(str(file)+'.raw','<u2').reshape(600,800)
    assert m==P(str(file)+'.meta').read_bytes() and len(m)==max(4,16*count) and body==sample(image)
    (d/('real%d.pkt'%count)).write_bytes(b)
    if count:
        for dim in (0,1,4,8,13,16):
            q=bytearray(pack(body,0,0x600,m));q[5]=dim
            q[-2:]=binascii.crc_hqx(q[4:-2],65535).to_bytes(2,'big')
            (d/('%d-%d.pkt'%(count,dim))).write_bytes(q)
    print('PASS count',count,'tail',len(m),'bytes',flush=True)
    return image
if __name__=='__main__':
    images={c:run(c)for c in (0,1,255,256)}
    do('--assist','outputs/limits')
    for n,buf in images.items():
        if not n:
            assert P('outputs/limits/real0.ui.png').is_file()
            continue
        for dim in (0,1,4,8,13,16):
            v=sum((((buf>>q)&15)*dim>>4)<<q for q in [0,4,8])
            a=pixels(Image.open('outputs/limits/%d-%d.ui.png'%(n,dim)))
            assert np.array_equal(v,a),(n,dim,int((v!=a).sum()))
    print('PASS all 18 complete 800x600 renders at dim 0/1/4/8/13/16')
