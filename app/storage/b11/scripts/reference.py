"""Independent v1 reader, Python stdlib only. Never writes to a board."""
from pathlib import Path
import struct,zlib,sys
if not __debug__:raise SystemExit("Do not disable validation")
def parse(buf,expected):
    assert expected in (0,1) and len(buf)==131072
    a,b=bytes(buf[:256]),bytes(buf[256:512])
    assert a[:8]==b'S2FS'+bytes([1,expected,0,0]) and not any(a[28:252])
    g,n,k,u,c,inv=struct.unpack_from('<IIHHII',a,8)
    h=zlib.crc32(a[:252])
    assert g and inv==g^0xffffffff and h==int.from_bytes(a[252:],'little')
    assert b[:20]==struct.pack('<4sIIII',b'S2OK',g,h,c,expected)
    assert not any(b[20:252]) and int.from_bytes(b[252:],'little')==zlib.crc32(b[:252])
    q=(k+3)//4
    assert 0<k<=64 and u<=256 and n==256*(q+u)
    d=bytes(buf[512:512+n])
    assert zlib.crc32(d)==c and not any(d[k*64:q*256])
    entries={};live=set();pos=q*256
    for i in range(k):
        r=d[64*i:64*i+64]
        node,parent,kind,size_name,size,blocks,reserved=struct.unpack_from('<4BHBB',r)
        assert max(entries,default=-1)<node<64 and parent<64 and kind in (1,2) and 0<size_name<=23
        assert not reserved and size<=4096 and blocks==(size+255)//256
        name=r[8:8+size_name].decode('ascii')
        assert not any(r[8+size_name:32]) and (kind==1 or not size)
        if i==0:assert (node,parent,kind,name)==(0,0,2,'/')
        else:assert all(32<=ord(x)<=126 and x!='/' for x in name) and name not in ['.','..']
        ids=struct.unpack_from('<16H',r,32)
        assert not any(ids[blocks:])
        for j in ids[:blocks]:assert j<256 and j not in live;live.add(j)
        end=pos+blocks*256
        assert end<=n and not any(d[pos+size:end])
        entries[node]=(parent,name,None if kind==2 else d[pos:pos+size])
        pos=end
    assert pos==n and len(live)==u
    tree={};counts={}
    for node,(parent,name,content) in entries.items():
        if node:
            counts[parent]=counts.get(parent,0)+1
            assert counts[parent]<=24
        path=[];seen=set()
        while node:
            assert node not in seen;seen.add(node)
            node,name,_=entries[node];path.insert(0,name)
            assert node in entries and entries[node][2] is None
        key='/'+'/'.join(path)
        assert len(key)<=95 and key not in tree
        tree[key]=content
    return g,tree
if __name__=='__main__':
    p=Path(__file__).resolve().parents[1]/'evidence/codec'
    g,a=parse((p/'example.s2').read_bytes(),1)
    assert g==2 and a=={'/':None,'/a':None,'/a/b':None,'/a/empty':b'','/a/b/abcdefghijklmnopqrstuvw':(bytes(range(256))*16)[:-1],'/f':b'XY'}
    g,a=parse((p/'full.s2').read_bytes(),0)
    assert g==1 and len(a)==64
    assert all(a[k] is None for k in ['/','/d0','/d1','/d2'])
    for i in range(60):
        assert a[f'/d{i%3}/file{i}']==(bytes((j+i)&255 for j in range(4096)) if i<16 else b'')
    print('PASS independent Python reader, 70 nodes, 69633 file bytes')
