"""Rebuild the unpadded byte stream from the synthesizable memories, independently of app/package.py."""
from pathlib import Path as P
import json,hashlib,re,struct,zlib,sys
def inspect():
    assert __debug__
    root=P(__file__).resolve().parents[1]
    def words(name):
        return [int(i,16) for i in (root/'boot'/(name+'.hex')).read_text().split()]
    def data(name,n=4):
        return b''.join(k.to_bytes(n,'little') for k in words(name))
    def expand(name,size,blob):
        table=words(name)
        assert all(0<=(k+1)*size<=len(blob) and k<4096 for k in table)
        return b''.join(blob[k*size:(k+1)*size] for k in table)
    image=(root/'boot/image.bin').read_bytes()
    meta=json.loads((root/'boot/manifest.json').read_bytes())
    defines=dict((k,int(v)) for k,v in re.findall(r'define (\w+) (\d+)',(root/'generated/image.vh').read_text()))
    fw=data('prefix')+data('extension')
    sound=data('music_base',9)+data('music_tail',9)
    assert len(fw)==defines['MUSIC_OFFSET'] and len(data('prefix'))==65536 and len(fw)<=131072
    assert len(sound)==9*18432 and sound[162560:]==bytes(len(sound)-162560)
    for a in range(162560):
        q=(a*233017)>>21
        n=(a-q*9)&15
        assert q<18432 and n<9 and q*9+n==a
    pool=expand('r64',64,expand('r16',16,expand('r4',4,data('rwords'))))
    assert pool==(root/'generated/atlas.bin').read_bytes()
    assert image==fw+sound[:162560]+pool and defines['PREFIX']==len(fw)+162560
    assert data('image')==image.ljust(defines['IMAGE_SIZE'],b'\0')
    assert meta['sha256']==hashlib.sha256(image).hexdigest()
    header=bytearray(image[:256])
    magic,vers,count,size,jump,build,check,_=struct.unpack_from('<8I',header)
    header[24:28]=b'\0'*4
    assert zlib.crc32(header)==check and magic==0x31335848 and count==5 and vers==1
    assert size==len(image) and jump==0x80000000 and build==0xc01
    pcm=bytes.fromhex((root/'rtl/r1pcm.hex').read_text())
    assert data('immediate',1)==pcm[:1336]
    blobs=[(root/'out/app/code.bin').read_bytes(),(root/'out/app/data.bin').read_bytes(),
           pcm[1336:]+bytes([128])*48,(root/'generated/score.bin').read_bytes(),pool]
    off=256
    for i,(addr,flags,blob) in enumerate(zip([jump,0x80200000,0x80ab0000,0x80a80000,0x80a00000],[5,6,4,4,4],blobs)):
        pad=blob.ljust((len(blob)+15)&~15,b'\0')
        assert struct.unpack_from('<8I',header,32+i*32)==(off,addr,len(pad),len(pad),flags,zlib.crc32(pad),0,0)
        assert image[off:off+len(pad)]==pad
        off+=len(pad)
    assert off==size
    assert b'8 KiB I + 8 KiB D' in blobs[1]
    assert not re.search(rb'4 KiB I \+ 4 KiB D',blobs[1])
    print('PASS HX31 manifest + 5 independent segments, byte-exact flash model',len(image),
          'bytes; 162560 music byte addresses; atlas',len(pool),'bytes; reload',len(blobs[2]),'bytes')
if __name__=='__main__':inspect()
