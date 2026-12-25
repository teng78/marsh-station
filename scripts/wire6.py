"""Independent serial line and scanout check. No access to simulator internals."""
from pathlib import Path as P
import re,binascii,struct
from pages6 import sample
import numpy as np
def sample8(b):
    """Slow, independent PC raster probe for F10 cross-checks. Never used by Watch."""
    if b[:4]!=b'NXV3':return split(b)[0]
    import tempfile,subprocess
    with tempfile.TemporaryDirectory() as temp:
        pkt=P(temp)/'frame.pkt'
        pkt.write_bytes(b)
        subprocess.run([str(P(__file__).resolve().parents[1]/'viewer/NexysView.exe'),'--sample',str(pkt)],check=True)
        raw=P(str(pkt)+'.rgb332').read_bytes()
        assert len(raw)==19200
        return raw
def split(b):
    if b[:4]==b'NXV3':
        from nxv8 import replay
        return b'',replay(b)['commands']
    assert b[:4] in (b'NXV1',b'NXV2')
    assert binascii.crc_hqx(b[4:-2],65535)==int.from_bytes(b[-2:],'big')
    i=20;body=bytearray()
    while b[i]:
        body+=bytes([b[i+1]])*b[i];i+=2
    assert len(body)==(19200 if b[4]<2 else 2400)
    result=b[i+1:-2]
    if b[3]==50:
        header=int.from_bytes(result[:4],'little')
        assert len(result)==max(4,(header>>23)*16)<=4096
        assert all(int.from_bytes(result[j:j+4],'little')>>12==header>>12 for j in range(0,len(result),16))
        assert not header or ((b[11]>>4)^(header>>12))&1
    else:assert not result
    return bytes(body),result
def check():
    wire=P('out/wire6.bin').read_bytes()
    starts=[m.start()for m in re.finditer(b'NXV[12]',wire)]
    packets=[wire[a:b] for a,b in zip(starts,starts[1:]+[len(wire)])]
    src='out/viz/maxedit.gpu'
    native=np.fromfile(src+'.raw','<u2').reshape(600,800)
    path=P('outputs/wire');path.mkdir(exist_ok=True)
    seq=[];modes=set()
    for i,b in enumerate(packets):
        if i==len(packets)-1 and binascii.crc_hqx(b[4:-2],65535)!=int.from_bytes(b[-2:],'big'):break
        data,extra=split(b);seq.append(b[10])
        if b[3]==50:
            assert data==sample(native) and extra==P(src+'.meta').read_bytes()
            modes.add('graphics')
        elif b[4]>=2:
            k=b[4]-1;row=31 if k==2 else 0
            def cell(a):return (ord('H') if k==1 else ord('Z')) if a==0 else 33 if a==79 else 0 if a==5 else 32+(k*23+a)%95
            assert data==bytes(cell((y+row)%32*128+x)for y in range(30)for x in range(80))
            cursor=struct.unpack_from('<H',b,6)[0]
            assert cursor&4095==79+(128 if k==2 else 0)
            modes.add('blink' if cursor>>15 else 'cursor')
        else:assert data==bytes(19200)
        (path/('%02d.pkt'%i)).write_bytes(b)
    assert seq==list(range(len(seq))) and len(seq)>=10 and len(modes)==3
    print('PASS physical UART model, bytes',len(wire),'complete packets',len(seq),'CCITT, both versions, center samples, text cells, cursor, generation, full drawing list')
if __name__=='__main__':check()
