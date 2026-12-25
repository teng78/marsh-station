"""R2 NXV1 test input. No register read/write protocol."""
import time,sys,json,threading,statistics
from pathlib import Path
from serial_port import connect
from view import Watch
def heartbeat(w):
    stop=threading.Event()
    def beat():
        while not stop.wait(.13):
            if w.ok:w.send(51)
    t=threading.Thread(target=beat,daemon=True);t.start()
    return stop
def motion(w,x=0,y=0,buttons=0):
    assert -256<=x<=255 and -256<=y<=255 and 0<=buttons<8
    cmd=bytearray()
    for b in (8|buttons|(16 if x<0 else 0)|(32 if y<0 else 0),x&255,y&255):
        cmd+=bytes([213,54,b,201,255-b])
    assert w.ok
    with w.lock:w.s.write(cmd)
def click(w,b=1,period=.055):
    motion(w,buttons=b);time.sleep(period);motion(w);time.sleep(.05)
def setmode(w,mouse):
    w.send(53 if mouse else 55)
    time.sleep(.045)
    if mouse:motion(w)
    time.sleep(.28)
def status(w,name,page,led=None,delay=.14,test=lambda f:True,phrase=''):
    time.sleep(delay)
    return w.wait(name,page,led,phrase,test=test,secs=5)
def record(w,name,duration,driver):
    start=time.perf_counter()
    stop=threading.Event()
    rows=[];errors=[]
    dst=w.path/name;dst.mkdir()
    def read():
        last=-1
        try:
            while not stop.is_set():
                f,b,_=w.get(time.monotonic()+2)
                f['ms']=round((time.perf_counter()-start)*1000,2)
                if f['page']==1:
                    n=f['seq']%4
                    if n==1:f.update(shots=f['cursor']&2047,ammo=f['cursor']>>11)
                    elif n==2:f.update(audio=f['cursor'])
                    else:f.update(worst=f['cursor'])
                rows.append(f)
                if True:
                    (dst/('%04d_%04x.pkt'%(len(rows),f['led']))).write_bytes(b)
                last=f['led']
        except Exception as e:errors.append(repr(e))
    w.s.reset_input_buffer();w.buf.clear()
    thread=threading.Thread(target=read);thread.start()
    start=time.perf_counter();ping=start
    def wait(ms):
        nonlocal ping
        while True:
            now=time.perf_counter()
            dt=ms/1000+start-now
            if dt<=0:return
            if now-ping>.12:w.send(51);ping=now
            if dt>.003:time.sleep(.001)
    try:
        driver(wait)
        wait(duration)
    finally:
        stop.set();thread.join(4)
        (dst/'stream.json').write_text(json.dumps(rows,indent=1))
    assert not errors and len(rows)>8 and not w.bad,(errors,len(rows),w.bad)
    assert all(f['page']==1 and f['reads']==rows[0]['reads'] and f['flags']&193==193 for f in rows)
    delta=[b['ms']-a['ms'] for a,b in zip(rows,rows[1:])]
    reps=sum(a['sha']==b['sha'] for a,b in zip(rows,rows[1:]))
    flips=sum(bool((a['status']^b['status'])&16) for a,b in zip(rows,rows[1:]))
    m=dict(frames=len(rows),time=rows[-1]['ms'],fps=round((len(rows)-1)*1000/(rows[-1]['ms']-rows[0]['ms']),2),
        worst_pix=max(r.get('worst',0) for r in rows),under_flags=sum(1 for r in rows if r['status']&192),
        last_led=hex(rows[-1]['led']),last_flags=hex(rows[-1]['flags']),reads=rows[-1]['reads'],sampled_front_changes=flips,
        median_ms=round(statistics.median(delta),2),max_ms=max(delta),copies=reps,crc=w.bad,
        shots=max(r.get('shots',0) for r in rows),audio=max(r.get('audio',0) for r in rows))
    sample=[f for f in rows if 'flips' in f]
    if len(sample)>1:
        df=(sample[-1]['flips']-sample[0]['flips'])%65536
        dv=(sample[-1]['vga']-sample[0]['vga'])%65536
        m.update(d_frames=dv,d_flips=df,gpu_fps=round(40e6*df/(1056*628*dv),3))
    audio=[r for r in rows if r.get('high',0)>0]
    m.update(peak_cycles=max(r.get('peak',0) for r in rows),starved=max(r.get('under',0) for r in rows),
        low=min((r['low'] for r in audio),default=None),high=max((r['high'] for r in audio),default=None),
        ddr_total=max((r['bytes_read'] for r in audio),default=None))
    print(name,m,flush=True)
    (dst/'metrics.json').write_text(json.dumps(m,indent=2))
    assert m['worst_pix']<1056
    return rows,m
def game(w,mouse):
    if mouse:click(w)
    else:w.tap(22)
    return status(w,'ready',1,4096,.32)
def leave(w,mouse):
    if mouse:click(w,2)
    else:w.tap(118)
    return status(w,'desktop_end',0,0x340,.33)
def auto(w,mouse):
    if mouse:click(w)
    else:w.tap(90)
    status(w,'playing',1,0x1120)
    def train(wait):
        if mouse:motion(w,buttons=1)
        else:w.send(49,41);w.send(49,244)
        for i in range(1,83):
            wait(i*40)
            if mouse:motion(w,64,0,1)
        if mouse:motion(w)
        else:w.send(50,41);w.send(50,244)
    rows,m=record(w,'auto',3750,train)
    assert m['audio']==30 and m['shots']==30 and m['gpu_fps']>=29.9
    samples=[r for r in rows if 'ammo' in r and r['ms']>100]
    assert all(r['shots']+r['ammo']==30 for r in samples)
    assert samples[-1]['ammo']==0 and samples[-1]['shots']==30
    assert max(r['ms'] for r in samples if r['ammo'])<3300
    if mouse:click(w,2)
    else:w.tap(45)
    status(w,'loading',1,delay=.04,test=lambda f:f['led']&128 and f['flags']&34==34)
    if mouse:click(w,4)
    else:w.tap(77)
    status(w,'paused',1,delay=.06,test=lambda f:f['led']>>8==18)
    if mouse:click(w,4)
    else:w.tap(77)
    status(w,'resumed',1,delay=.68,test=lambda f:f['led']>>8==17 and not f['led']&128)
    if mouse:click(w,4);time.sleep(.13);click(w,2)
    else:w.tap(118)
    status(w,'reset',1,4096,.28)
def mouse_desk(w):
    # Absolute bounds by relative saturation, then finite tile-center moves.
    def tile(num):
        motion(w,-256,255);motion(w,-256,255);time.sleep(.06)
        xx=84+148*(num&1);yy=-72-86*(num>>1)
        motion(w,xx,yy)
        status(w,'tile'+str(num),0,0x340+num,.23)
        click(w)
    w.tap(37)
    status(w,'keyboard_blocked',0,0x340,.18)
    for n,led,word in [(1,0x520,'KEYBOARD REQUIRED'),(2,0x400,'C PROGRAMS'),(3,0x500,'SYSTEM / CPU')]:
        tile(n)
        if n==2:
            status(w,'lab',0,0x606,.3)
            motion(w,-256,255);motion(w,-256,255);time.sleep(.08)
            motion(w,80,-238);status(w,'hoverClassic',0,0x606,.16);click(w)
        a=status(w,'open'+str(n),3,led,phrase=word)
        if n==2:
            click(w,4);status(w,'call',3,0x403,phrase='-9 -4 0 3 7 7 12 19')
        if n==3:
            click(w);status(w,'check',3,0x501,phrase='0000003F   PASS')
        if n==2:
            click(w,2);status(w,'backLab',0,0x606)
        click(w,2);b=status(w,'return'+str(n),0,0x340+n,.3)
        assert b['reads']==a['reads']
    motion(w,-256,255);motion(w,-256,255);time.sleep(.06);motion(w,84,-72)
    status(w,'home',0,0x340,.28)
def exercise(w,mouse):
    a=w.wait('menu',0,0x340);setmode(w,mouse)
    start=status(w,'test_mode',0,0x340)
    if mouse:mouse_desk(w)
    else:
        motion(w,148,-86,1);motion(w)
        assert status(w,'mouse_blocked',0,0x340)['flags']==192
    game(w,mouse)
    auto(w,mouse)
    end=leave(w,mouse)
    assert end['reads']==a['reads'] and end['flags']==192 and end['status']&8
    if mouse:setmode(w,False)
    print('PASS R2 test', 'mouse' if mouse else 'keys', 'no cross injection, 30 shots, reload, pause, desktop')
if __name__=='__main__':
    with connect() as s:
        w=Watch(s,Path(sys.argv[1]))
        timer=heartbeat(w)
        try:exercise(w,bool(int(sys.argv[2])))
        finally:
            timer.set()
            if w.ok:w.send(52)
