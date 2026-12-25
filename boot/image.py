"""HX31, little-endian, 256-byte manifest and 16-byte-aligned segments."""
from pathlib import Path
import struct,zlib,json,hashlib
MAGIC=0x31335848
def make(segments,build,entry=0x80000000):
    b=bytearray(256)
    assert 1<=len(segments)<=7
    for i,(target,source,mem,flags) in enumerate(segments):
        data=source+bytes((-len(source))%16)
        assert target%16==mem%16==0 and len(data)<=mem
        struct.pack_into('<8I',b,32+i*32,len(b),target,len(data),mem,flags,zlib.crc32(data),0,0)
        b.extend(data)
    struct.pack_into('<8I',b,0,MAGIC,1,len(segments),len(b),entry,build,0,0)
    struct.pack_into('<I',b,24,zlib.crc32(b[:256]))
    return b
def inspect(b):
    hdr=struct.unpack_from('<8I',b)
    return dict(zip('magic version count total entry build crc reserved'.split(),hdr),
        segments=[dict(zip('offset addr file mem flags crc pad0 pad1'.split(),struct.unpack_from('<8I',b,32+i*32))) for i in range(hdr[2])],
        sha256=hashlib.sha256(b).hexdigest())
def save(b):
    Path('boot/image.bin').write_bytes(b)
    Path('boot/manifest.json').write_text(json.dumps(inspect(b),indent=2))
    b.extend(bytes((-len(b))%256))
    Path('boot/image.hex').write_text(''.join('%08x\n'%i for i, in struct.iter_unpack('<I',b)))
    Path('generated/image.vh').write_text('`define IMAGE_SIZE %d\n'%len(b))
if __name__=='__main__':
    save(make([(0x80000000,Path('boot/hello.bin').read_bytes(),1024,5),
               (0x80200000,b'Hello DDR2\0',64,6)],0x0301))
