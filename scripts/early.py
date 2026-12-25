"""Escape a live DDR loss cue before the character finishes entering. No memory injection."""
from r1_io import *

def exercise(w):
    start=w.wait('home',0,0x340)
    setmode(w,False)
    game(w,False)
    w.tap(90)
    status(w,'play',1,0x1120)
    f=w.wait('loss_started',1,0x1520,test=lambda f:f['flags']&0x38==0x30,secs=28)
    t=time.monotonic()
    w.tap(118)
    ready=status(w,'skip',1,4096,.13)
    skipped=time.monotonic()-t
    assert skipped<2 and ready['flags']==193
    w.tap(90)
    active=status(w,'new_game',1,0x1120,.34)
    assert active['flags']==193
    for i in range(8):
        u,_,_=w.get(time.monotonic()+2)
        assert u['flags']==193 and u['led']==0x1120
        if u['seq']%4==1:assert u['cursor']==30<<11
        if u['seq']%4==2:assert u['cursor']==0
    w.tap(118)
    assert status(w,'ready2',1,4096)['flags']==193
    end=leave(w,False)
    assert not w.bad and end['flags']==192 and end['reads']==f['reads']==start['reads']
    print('PASS early Esc and silent fresh game, observed READY after',round(skipped,3),'s including test wait')

if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));timer=heartbeat(w)
        try:exercise(w)
        finally:
            timer.set()
            if w.ok:w.send(52)
