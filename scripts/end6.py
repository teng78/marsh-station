"""Read a result. start initiates a round, miss attempts a short burst before waiting for expiry."""
from native_capture import *
def scan(w):
    f=w.wait('score',1,test=lambda f:f['led']>>8 in (20,21),secs=45)
    settle=time.monotonic()+8
    while time.monotonic()<settle:
        w.get(settle+2)
    f=w.wait('still',1,f['led'])
    a=full(w,'original')
    b=w.wait('after',1,f['led'])
    assert f['reads']==b['reads'] and f['sha']==b['sha'] and not w.bad
    px=a[2::5,2::5]
    assert payload((w.path/'after.pkt').read_bytes())==(((px>>9)<<5)|((px>>5&7)<<2)|(px>>2&3)).astype('uint8').tobytes()
    print('PASS 50 bands stable result, 19200 center samples and CRC')
if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));timer=heartbeat(w)
        try:
            if 'start' in sys.argv:
                w.wait('home',0,0x340);setmode(w,False);game(w,False)
                w.tap(90);status(w,'playing',1,test=lambda f:f['led']>>8==17)
            if 'miss' in sys.argv:
                w.tap(245,.93)
                w.tap(41,.56)
                w.wait('burst',1,test=lambda f:f['led']>>8==17)
            scan(w)
            if 'start' in sys.argv:
                w.tap(118);status(w,'reset',1,4096);leave(w,False)
        finally:
            timer.set()
            if w.ok:w.send(56,0);w.send(52)
