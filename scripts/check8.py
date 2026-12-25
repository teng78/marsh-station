"""End-to-end checks of UART pin simulation, resync and Windows rendering."""
import argparse,tempfile,time,json,subprocess,struct
from pathlib import Path
import numpy as np
from nxv8 import packet_size,crc_ok,replay
from view import Watch
from wire6 import split
from pages6 import pack,sample
from verify8 import ROOT,pixels

def records(b):
    while b:
        n=packet_size(b)
        assert n and n<=len(b)
        v,b=b[:n],b[n:]
        assert crc_ok(v)
        yield v

class Port:
    def __init__(self,b):self.buf=b
    @property
    def in_waiting(self):return len(self.buf)
    def read(self,n):
        n=min(n,71)
        part,self.buf=self.buf[:n],self.buf[n:]
        return part

def replay_port(stream):
    with tempfile.TemporaryDirectory() as temp:
        w=Watch(Port(stream),Path(temp)/'record')
        for i,b in enumerate(records(stream)):
            info,pkt,txt=w.get(time.monotonic()+2)
            assert info['seq']==b[10]==i and not w.bad and not w.awaiting
            if b[:4]==b'NXV3':
                f=replay(pkt)
                assert f['wire']==b and info['epoch']==f['epoch']
            else:assert pkt==b
            yield b,pkt

def edge_cases(tmp,log):
    wire=Path('out/wire8.bin').read_bytes()
    aux=Path('out/wire8.aux').read_bytes()
    (tmp/'clean.bin').write_bytes(wire)
    count=0;sizes=set();raw=set()
    for b,pkt in replay_port(wire):
        count+=1;sizes.add(len(b))
        f=b[8]
        if b[:4]==b'NXV1':
            data,side=split(b);assert not side
            band=struct.unpack_from('<I',b,12)[0]==0xfe820001
            raw.add(band)
            assert data==bytes((y//5+x//100)&255 for y in (range(24) if band else range(2,600,5))
                               for x in (range(800) if band else range(2,800,5)))
            continue
        a=replay(pkt)
        t=aux[f*8720:(f+1)*8720]
        assert t[4096:4112]==b[20:36] and a['commands']==t[:16*a['ops']]
        if a['surface']:assert a['surface']==t[4112:]
    assert count==42 and {110,126,158,8814}.issubset(sizes) and len(raw)==2
    subprocess.run([str(ROOT/'viewer/NexysView.exe'),'--wire8',str(tmp)],check=True)
    result=(tmp/'dotnet.log').read_text()
    assert 'PASS 42' in result and 'PASS missing' in result
    (log/'transport.txt').write_text(result)
    print(result)
    return dict(packets=count,sizes=sorted(sizes),serial_bytes=len(wire),pixel_clocks=49*628*1056)

def execute(source,out):
    assert __debug__
    out.mkdir(exist_ok=True,parents=True)
    files=('maxedit','actual_fire','actual_water','stress000','loss204')
    with tempfile.TemporaryDirectory() as temp:
        tmp=Path(temp)
        result=dict(uart=edge_cases(tmp,out),scanout={},rgb444=0)
        raw={};legacy={}
        for name in files:
            base=source/(name+'.gpu')
            expected=Path(str(base)+'.aux').read_bytes()
            frame=np.fromfile(str(base)+'.raw','<u2').reshape(600,800)
            data=Path('out/scan8-'+name+'.bin').read_bytes()
            stats=[];mode=set()
            for b,pkt in replay_port(data):
                if b[3]==51:
                    a=replay(pkt)
                    assert b[20:36]==expected[4096:4112]
                    assert a['commands']==expected[:16*a['ops']]
                    if a['surface']:assert a['surface']==expected[4112:]
                    assert a['key'] or len(b)==110
                    stats.append(len(b));mode.add('key' if a['key'] else 'delta')
                    path=name+'_'+str(a['seq'])
                    (tmp/(path+'.pkt')).write_bytes(pkt)
                    raw[path]=frame
                elif b[4]>=2:
                    v,side=split(b);assert not side
                    k=b[4]-1;row=31 if k==2 else 0
                    def ch(a):
                        return (ord('H') if k==1 else ord('Z')) if a==0 else 33 if a==79 else 0 if a==5 else 32+(k*23+a)%95
                    assert v==bytes(ch((y+row)%32*128+x) for y in range(30) for x in range(80))
                    cursor=struct.unpack_from('<H',b,6)[0]
                    assert cursor&4095==79+(128 if k==2 else 0)
                    label='blink' if cursor>>15 else 'cursor'
                    mode.add(label);legacy[label]=pkt
                else:assert split(b)[0]==bytes(19200)
            assert mode=={'key','delta','cursor','blink'}
            result['scanout'][name]=dict(vga_frames=34,active_pixels=34*800*600,
                uart_bytes=len(data),decoded_graphics_B=stats)
            legacy[name]=pack(sample(frame),0,0,expected[:(int.from_bytes(expected[:4],"little")>>23)*16])
        exe=str(ROOT/'viewer/NexysView.exe')
        subprocess.run([exe,'--native',str(tmp)],check=True)
        for key,frame in raw.items():
            got=pixels(tmp/(key+'.native.png'))
            assert np.array_equal(frame,got),(key,np.count_nonzero(frame!=got))
            result['rgb444']+=frame.size
        old=tmp/'previous';old.mkdir()
        for key,b in legacy.items():(old/(key+'.pkt')).write_bytes(b)
        subprocess.run([exe,'--assist',str(old)],check=True)
        for key in legacy:assert pixels(old/(key+'.ui.png')).shape==(600,800)
        result.update(legacy_windows_images=len(legacy),wrong=0)
        (out/'evidence.json').write_text(json.dumps(result,indent=2))
        print('PASS pin-accurate observer, masked replay, Windows raster, legacy compatibility',
            result['rgb444'],'native RGB pixel comparisons')
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('source',type=Path,nargs='?',default=Path('sim/scan8'))
    parser.add_argument('--out',type=Path,default=Path('outputs/wire8'))
    opts=parser.parse_args()
    execute(opts.source,opts.out)
