"""Mouse-only Lab flow. Set 2 compatibility via relative packets; no app keyboard injection."""
from lab_board import *
def absolute(w,x,y):
    motion(w,-256,255);motion(w,-256,255);time.sleep(.075)
    for _ in range(2):
        dx=min(225,x//2);dy=min(225,y//2)
        if dx or dy:motion(w,dx,-dy)
        x-=dx*2;y-=dy*2
        time.sleep(.046)
def run(w):
    first=w.wait('start',0,0x340);setmode(w,True)
    motion(w,-256,255);motion(w,-256,255);time.sleep(.08)
    motion(w,84,-158);status(w,'deskC',0,0x342,.23);click(w)
    w.wait('lab',0,test=lambda f:0x600<=f['led']<=0x606)
    times={}
    def button(x,y):
        absolute(w,x,y);click(w,1,.038)
    def pad(i):
        absolute(w,120+185*(i%4),328+57*(i//4))
        click(w,1,.039)
    for i in range(6):
        name=names[i];led=0x610+i*16
        absolute(w,160,118+62*i);status(w,name+'Hover',0,0x600+i,.13)
        click(w)
        if i<=1:
            base=0x670+i*16
            status(w,name+'Entry',0,base)
            pad(7);pad(15);status(w,name+'Empty',0,base+8)
            absolute(w,120,328);click(w,1,.52)
            status(w,name+'HeldOnce',0,base+(8 if i==0 else 0),.12,test=lambda f:f['seq']%4 in (1,2) and f['cursor']==1)
            pad(3);status(w,name+'Delete',0,base+8)
            text='3,-2,0,3' if not i else '24'
            for k in text:pad('789b456c123,-0tr'.index(k))
            status(w,name+'Input',0,base,.14,test=lambda f:f['seq']%4 in (1,2) and f['cursor']==len(text))
            absolute(w,680,496);start=time.monotonic()
            click(w,1,.02);w.wait(name+'Go',0,led,secs=3)
            times[name]=round((time.monotonic()-start)*1000,2)
        else:w.wait(name+'Go',0,led)
        button(110,566)
        a=stable(w,name+'Paused',led+1,False)
        if i<3:
            button(380,185)
            b=stable(w,name+'Step',led+1,False)
            assert b['step']==a['step']+1
            button(220,515)
        else:
            for j in range(3):
                button(730,384+j*47);status(w,name+'Plus'+str(j),0,led+1,.08)
                button(531,384+j*47);status(w,name+'Minus'+str(j),0,led+1,.08)
            button(730,384)
            button(440,568);w.wait(name+'Defaults',0,led)
            if i==3:button(230,200);button(560,200)
            if i==4:button(450,200)
            button(110,566);w.wait(name+'Pause2',0,led+1)
        button(110,566)
        if i<2:
            w.wait(name+'Done',0,led+2,secs=8)
            d=stable(w,name+'Final',led+2,True)
            assert d['step']==(6 if i==0 else 24)
        else:w.wait(name+'Play',0,led)
        button(300,566);w.wait(name+'Replay',0,led)
        if i<2:
            button(484,562);status(w,name+'Edit',0,base)
            pad(7);click(w,2)
        elif i%2:button(667,563)
        else:click(w,2)
        status(w,name+'Return',0,0x600+i,.10)
    absolute(w,180,485);click(w);w.wait('tests',3,0x400)
    click(w,4);status(w,'three',3,0x403,phrase='-9 -4 0 3 7 7 12 19')
    click(w,2);w.wait('labBack',0,0x606)
    click(w,2);status(w,'deskBack',0,0x342,.29)
    motion(w,-256,255);motion(w,-256,255);time.sleep(.08);motion(w,84,-72)
    status(w,'end',0,0x340,.25);setmode(w,False)
    assert not w.bad and all(f['reads']==first['reads'] and f['flags']==192 for f in w.marks)
    (w.path/'timings.json').write_text(json.dumps(times))
    print('PASS mouse-only six labs, keypad signed array and target, delete, hold, all nine controls, tests',times)
if __name__=='__main__':
    with connect() as s:
        w=Watch(s,Path(sys.argv[1]));timer=heartbeat(w)
        try:run(w)
        finally:
            timer.set()
            if w.ok:w.send(56,0);w.send(52)
