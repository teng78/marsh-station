"""R12 actual board end-to-end. Only USB keyboard packets, never a save."""
import sys,time,json,struct
from pathlib import Path
from serial_port import connect
from view import Watch
from nxv8 import replay

def lettering(path,y):
    """Read text from submitted NXV3 commands, independent of animation."""
    cmds=replay(path.read_bytes())['commands']
    return b''.join(arg.to_bytes(4,'little').rstrip(b'\0')
                    for op,xy,_,arg in struct.iter_unpack('<IIII',cmds)
                    if op&3==1 and xy>>16==y)

def capture(w):
    ready=lambda f: bool(f['status']&8 and f['dim']==16)
    w.wait('detect',0,0x340,test=ready,secs=25)
    w.send(55);time.sleep(.38)
    boot=w.wait('desktop',0,0x340,test=ready,secs=25)
    assert boot['reads']==0 and boot['flags']==192 and boot['status']&8
    assert lettering(w.path/'desktop.pkt',14).startswith(b'R12')
    def metrics(label):
        meta={}
        for i in range(8):
            f,wire,_=w.get(time.monotonic()+5)
            assert f['led']==0x340 and f['page']==0 and ready(f)
            f.update(label=label+str(i))
            (w.path/(f['label']+'.pkt')).write_bytes(wire)
            w.marks.append(f)
            meta[f['seq']%4]=f['cursor']
            if len(meta)==4:break
        assert len(meta)==4
        cycles=(meta[2]<<16)+meta[1]
        worst=max(meta[0],meta[3])
        assert 0<worst<1056 and cycles>0
        return dict(ticks=cycles,ms=cycles/50000,worst=worst,margin_us=(1056-worst)/40)
    m1=metrics('first')
    def menu(label,n):
        return w.wait(label,0,0x340+n,test=ready)
    # Mixed Set 2 extended and plain keys with Enter activation.
    w.tap(244);a=menu('right',1)
    w.tap(27);b=menu('down',3)
    w.tap(235);c=menu('left',2)
    assert len({f['sha'] for f in (boot,a,b,c)})==4
    for i in (1,2):
        p=str(i)
        start=time.perf_counter()
        w.tap(90 if i==1 else 38)
        opening=w.wait(p+'Lab',0,0x600 if i==1 else 0x606)
        opening['enter_ms']=round((time.perf_counter()-start)*1000,2)
        w.tap(61)
        w.wait(p+'C',3,0x400,'C PROGRAMS')
        w.tap(45)
        w.wait(p+'results',3,0x403,'-9 -4 0 3 7 7 12 19')
        t=(w.path/(p+'results.txt')).read_text()
        assert 'CRC' not in t and t.count('PASS')==4 and all(k in t for k in ('hello from RV32I C','F(24) = 46368','-9 -4 0 3 7 7 12 19'))
        w.tap(118);w.wait(p+'LabBack',0,0x606)
        w.tap(118);assert menu(p+'fromC',2)['flags']==192
        w.tap(37);w.wait(p+'cpu',3,0x500,'128 MiB DDR2')
        assert '8 KiB I + 8 KiB D' in (w.path/(p+'cpu.txt')).read_text()
        w.tap(50 if i==1 else 90)
        w.wait(p+'bench',3,0x501,'0000003F   PASS')
        t=(w.path/(p+'bench.txt')).read_text()
        assert t.count('03BC50AC')==2 and t.count('PASS')==2
        w.tap(118);assert menu(p+'fromCPU',3)['flags']==192
        w.tap(22);time.sleep(.3)
        r=w.wait(p+'ready',1,4096,test=ready)
        assert not r['flags']&0x36 and r['flags']&1
        packet=w.path/(p+'ready.pkt')
        assert lettering(packet,285)==b'NORMALAIM 100%'
        assert b'GOAL 28' in lettering(packet,330)
        assert b'ENTER START' in lettering(packet,369)
        w.tap(90)
        w.wait(p+'play',1,test=lambda f:f['led']>>8==17)
        w.tap(244,.24);w.tap(41)
        w.wait(p+'fire',1,test=lambda f:f['flags']&4)
        w.tap(45)
        w.wait(p+'reload',1,test=lambda f:f['flags']&2 and f['flags']&32 and f['led']&128)
        w.tap(77);w.wait(p+'pause',1,test=lambda f:f['led']>>8==18)
        w.tap(77);w.wait(p+'resume',1,test=lambda f:f['led']>>8==17 and not f['led']&128)
        w.tap(118);w.wait(p+'reset',1,4096)
        w.tap(118);assert menu(p+'fromGame',0)['flags']==192
        w.tap(30)
        h=w.shell(first=i==1)
        if i==1:count=h['reads']
        assert h['reads']==i*count
        back=menu(p+'fromShell',1)
        assert back['reads']==h['reads'] and back['flags']==192
    w.tap(28);assert menu('end',0)['flags']==192
    m2=metrics('last')
    assert m1['ticks']==m2['ticks'] and m2['worst']>=m1['worst']
    prior=0
    for f in w.marks:
        if f['page']!=2:assert f['reads']==prior,f
        if f['page']!=1:assert f['flags']==192,f
        assert f['flags']&192==192
        prior=f['reads']
    assert not w.bad
    (w.path/'records.json').write_text(json.dumps(w.marks,indent=2))
    proof=dict(start=m1,finish=m2,samples=len(w.marks),crc_errors=w.bad,per_mount=count)
    (w.path/'summary.json').write_text(json.dumps(proof,indent=2))
    print('PASS R12 two complete application loops',proof)
if __name__=='__main__':
    with connect() as port:
        watch=Watch(port,Path(sys.argv[1]))
        try:capture(watch)
        finally:
            if watch.ok:watch.send(52)
