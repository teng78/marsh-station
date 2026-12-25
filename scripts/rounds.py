"""Apply ordinary keyboard or relative mouse input to the board for three complete waves."""
from r1_io import *
def final_picture(w,tag,led):
    # After the final logical tick, the RGB444 image is constant even while music continues.
    from native_capture import full,payload
    import numpy as np
    first=status(w,tag+'_before',1,led,.20)
    a=full(w,tag+'_native')
    b=full(w,tag+'_repeat')
    last=status(w,tag+'_after',1,led,.24)
    assert first['sha']==last['sha'] and first['reads']==last['reads']
    assert np.array_equal(a,b) and not w.bad
    p=a[2::5,2::5]
    assert payload((w.path/(tag+'_after.pkt')).read_bytes())==(((p>>9)<<5)|((p>>5&7)<<2)|(p>>2&3)).astype('uint8').tobytes()
    print('PASS stationary ending 480000 px and centre samples',tag,flush=True)
def play(w,mouse,loss=False):
    w.wait('start',0,0x340)
    setmode(w,mouse)
    a=status(w,'menu',0,0x340)
    game(w,mouse)
    plan=[[int(a) for a in row.split()] for row in Path('outputs/plan%d.txt'%int(mouse)).read_text().splitlines()]
    def drive(wait):
        if mouse:motion(w,buttons=1);wait(35);motion(w)
        else:w.send(49,90);wait(35);w.send(50,90)
        for ms,old,new,dx,dy,fire,wave,kills,kind in plan:
            wait(ms)
            if mouse:
                motion(w,dx,dy,fire)
                if fire:wait(ms+9);motion(w)
            else:
                # Complete make/break packets. Adjacent direction changes only.
                for j,key in enumerate((245,242,235,244)):
                    if (old^new)&(1<<j):w.send(49 if new&(1<<j) else 50,key)
                if fire:w.send(49,41);wait(ms+10);w.send(50,41)
    rows,m=record(w,'win',plan[-1][0]+ (7800 if mouse else 55700),drive)
    won=rows[-1]
    if won['led']>>8==20:
        status(w,'victory',1,won['led'])
        if mouse and loss:final_picture(w,'victory',won['led'])
        if mouse:click(w)
        else:w.tap(90)
    else:
        if mouse:click(w,4);time.sleep(.18);click(w,2)
        else:w.tap(118)
    status(w,'ready_again',1,4096,.33)
    if loss:
        if mouse:click(w)
        else:w.tap(90)
        loss_rows,_=record(w,'loss',24600,lambda wait:None)
        lose=status(w,'defeat',1,0x1520,.16)
        assert any(f['flags']&0x18==0x10 for f in loss_rows) and not lose['flags']&0x30
        if mouse:
            time.sleep(3.2)
            final_picture(w,'defeat',0x1520)
            click(w,2)
        else:w.tap(118);time.sleep(.27);w.tap(118)
        end=status(w,'exit_over',0,0x340,.35)
    else:end=leave(w,mouse)
    assert end['flags']==192 and end['status']&8 and end['reads']==a['reads']
    if mouse:setmode(w,False)
    assert not w.bad
    assert won['led']==0x147e and won['flags']&0x38==0x38 and m['audio']==m['shots']==40
    assert all(any((f['led']>>5)&3==wave for f in rows) for wave in (1,2,3))
    print('PASS R2 30 kills, 40 shots/audio, three waves, victory, return and silence',mouse,loss)
if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));timer=heartbeat(w)
        try:play(w,bool(int(sys.argv[2])),'loss' in sys.argv)
        finally:
            timer.set()
            if w.ok:w.send(52)
