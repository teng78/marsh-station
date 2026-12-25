"""Listen through JTAG configuration. Capture only after this CPU starts Boot."""
from pathlib import Path
from serial_port import connect
from view import Watch
import json,sys,time
def acquire(w,skip):
    begun=False
    labels=set();rows=[]
    end=time.monotonic()+75
    while time.monotonic()<end:
        f,wire,_=w.get(end)
        if f['page']!=0 or f['reads']!=0:continue
        code=f['led']
        if not begun and code in (0x30,0x31) and f['flags']==0:
            # Previous bitstream may stop halfway through a packet at PROG.
            print('CRC errors before first boot frame',w.bad,flush=True)
            baseline=w.bad
            begun=True
            w.send(55,167) # single-use diagnostic strap during SPI copy only
        if not begun:continue
        rows.append(f)
        if code not in labels:
            print(hex(code),f['seq'],f['flags'],f['sha'][:16],flush=True)
            (w.path/('%04x.pkt'%code)).write_bytes(wire)
            labels.add(code)
            if skip and code==0x300:w.tap(41)
        if code==0x340 and f['status']&8:break
    (w.path/'frames.json').write_text(json.dumps(rows,indent=1))
    assert begun and {0x300,0x340}<=labels and w.bad==baseline
    if skip:assert not labels.intersection({0x310,0x320,0x330})
    else:assert {0x310,0x320,0x330}<=labels
    print('PASS R2 entrance','skip' if skip else 'animation',len(rows))
if __name__=='__main__':
    p=Path(sys.argv[1])
    result='failed'
    try:
        with connect() as port:acquire(Watch(port,p),'skip' in sys.argv)
        result='pass'
    finally:
        tmp=p.with_suffix('.tmp')
        tmp.write_text(result)
        tmp.replace(p.with_suffix('.closed'))
