"""Read a stationary front page through 50 CRC-protected 24-line windows."""
from r1_io import *
import numpy as np
from PIL import Image
from wire6 import sample8
def payload(q):return sample8(q)
def full(w,name,page=1):
    out=w.path/name;out.mkdir()
    planes=bytearray()
    try:
        for i in range(1,51):
            # A lost request must not splice the previous band into this picture.
            # Retransmit the identical read only. Never ignore a checksum failure.
            for trial in range(3):
                w.send(56,i)
                limit=time.monotonic()+3
                try:
                    while True:
                        f,q,_=w.get(limit)
                        if int(f['pc'],16)==0xfe820000+i:break
                    break
                except RuntimeError as e:
                    if str(e)!='no valid frame' or trial==2:raise
                    with (out/'retry.txt').open('a') as t:t.write(f'band {i}, timeout {trial+1}\n')
            assert f['page']==page and f['status']&8
            (out/('%02d.pkt'%i)).write_bytes(q);planes.extend(payload(q))
    finally:w.send(56,0)
    x=np.frombuffer(planes,'u1').reshape(2,600,800).astype(np.uint16)
    assert x[1].max()<=15
    data=x[0]+(x[1]<<8)
    img=Image.fromarray(np.stack([((data>>i)&15)*17 for i in [8,4,0]],2).astype('uint8'))
    img.save(w.path/(name+'.png'))
    return data
def shoot(w):
    w.wait('begin',0,0x340);setmode(w,False);game(w,False)
    w.tap(90);status(w,'moving',1,0x1120,.42)
    w.tap(77);a=status(w,'paused',1,test=lambda f:f['led']>>8==18,delay=.41)
    front=full(w,'live')
    back=full(w,'repeat')
    assert np.array_equal(front,back)
    b=status(w,'after',1,a['led'],.32)
    assert b['reads']==a['reads'] and b['sha']==a['sha']
    # Check RGB332 centre samples from each 5x5 square against the same scene.
    px=front[2::5,2::5]
    quant=(((px>>9)<<5)|((px>>5&7)<<2)|(px>>2&3)).astype('uint8')
    assert payload((w.path/'after.pkt').read_bytes())==quant.tobytes()
    assert np.count_nonzero(front[:,1:]!=front[:,:-1])>4000
    assert not w.bad
    print("PASS 480000 identical pixels on repeated scans, RGB332 matches 19200, CRC 0, unique RGB444",len(np.unique(front)))
    w.tap(77);status(w,'resume',1,test=lambda f:f['led']>>8==17)
    w.tap(118);status(w,'cleared',1,4096);leave(w,False)
if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));timer=heartbeat(w)
        try:shoot(w)
        finally:
            timer.set()
            if w.ok:w.send(56,0);w.send(52)
