"""Keyboard validation, repeat suppression, cancel, live settings and wake-up."""
from lab_board import *
from reference import mix
def walk(w):
    home=enter(w)
    timings={}
    def timed(k,led,label):
        w.s.reset_input_buffer();w.buf.clear()
        now=time.perf_counter();w.tap(k,.012)
        w.wait(label,0,led,secs=4)
        timings[label]=round((time.perf_counter()-now)*1000,2)
    def check(text,id,err,label):
        led=0x670+id*16+8*bool(err)
        h=err
        for c in text:h=mix(h,ord(c))
        status(w,label+'hash',0,led,.13,test=lambda f:f['seq']%4==3 and int(f['pc'],16)==h)
        w.wait(label,0,led,test=lambda f:f['seq']%4 in [1,2] and f['cursor']==len(text),secs=2)
    timed(22,0x670,'sortEdit')
    w.tap(33);w.tap(90);check('',0,1,'empty')
    for _ in range(18):w.send(49,22);time.sleep(.02)
    w.send(50,22);check('1',0,5,'oneMake')
    typekeys(w,',,5');w.tap(90);check('1,,5',0,4,'emptyItem')
    w.tap(241);w.tap(102);typekeys(w,'-4 7');check('1,-4 7',0,0,'corrected')
    timed(90,0x610,'sortStart')
    w.wait('sorted',0,0x612)
    a=stable(w,'sortedCustom',0x612)
    assert a['step']==3
    w.tap(36);check('1 -4 7',0,0,'saved')
    for k,(v,e) in enumerate([('-1000 1',7),('2 x',3),('2 -',2),('1,'*32+'2',6),('-999,'*31+'-9990',9)]):
        w.tap(33);typekeys(w,v);w.tap(90);check(v[:159],0,e,'invalid'+str(k))
    w.tap(118);w.wait('cancel',0,0x600)
    w.tap(90);check('1 -4 7',0,0,'cancelKept')
    menu(w,0,'cancel2')
    timed(30,0x680,'fibEdit')
    for k,(v,e) in enumerate([('100',8),('-1',8),('2x',3)]):
        w.tap(33);typekeys(w,v);w.tap(90);check(v,1,e,'badFib'+str(k))
    for n in (0,1,2,10,24,46,47,99):
        w.tap(33);typekeys(w,str(n))
        timed(90,0x620 if n else 0x622,'fibStart'+str(n))
        if n>2:w.tap(85)
        a=stable(w,'fib%d'%n,0x622,False) if not n else None
        if n:
            w.wait('finish%d'%n,0,0x622,secs=12)
            a=stable(w,'fib%d'%n,0x622,False)
        assert a['step']==n
        w.tap(36);check(str(n),1,0,'edit%d'%n)
    menu(w,1,'backFib')
    for i in range(6):
        name=names[i];led=0x610+16*i
        if i<2:
            w.tap(scans[i+1]);w.wait(name+'edit',0,0x670+i*16)
            if i==0:w.tap(44)
            else:typekeys(w,'47')
            k=90
        else:k=scans[i+1]
        timed(k,led,name+'Live')
        w.tap(41,.02)
        a=stable(w,name+'Pause',led+1,False)
        if i<3:
            w.tap(244);b=stable(w,name+'Step',led+1,False)
            assert b['step']==a['step']+1 and b['hash']!=a['hash']
            w.tap(78);w.tap(85)
        else:
            for j in range(3):
                w.tap(244);status(w,name+'plus%d'%j,0,led+1,.07)
                w.tap(242)
        w.tap(41);w.wait(name+'Resume',0,led);time.sleep(.23)
        w.tap(45);status(w,name+'Replay',0,led,.10)
        if i>=3:
            w.tap(41);stable(w,name+'Changed',led+1)
            w.tap(44);status(w,name+'Default',0,led,.14)
            if i==4:w.tap(35)
            if i==3:w.tap(28);w.tap(35)
        timed(118,0x600+i,name+'Back')
        t=time.perf_counter()
        w.wait(name+'Idle',0,0x690+i,secs=3)
        timings[name+'IdleAfterMenu']=round((time.perf_counter()-t)*1000,2)
        time.sleep(.6)
        w.wait(name+'IdleMove',0,0x690+i)
        timed(242,0x601+i,name+'Wake')
    for j in range(3):
        for i in (2,0,5,1):
            w.tap(scans[i+1],.012);w.tap(118,.012)
            w.wait('quick%d_%d'%(j,i),0,0x600+i,secs=3)
    timed(118,0x342,'leave');timed(38,0x601,'restoreFocus')
    exit_lab(w,home['reads'])
    (w.path/'timings.json').write_text(json.dumps(timings,indent=1))
    print('PASS keyboard, errors, stepping, idle, quick switches, all nine settings',timings)
if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));timer=heartbeat(w)
        try:walk(w)
        finally:
            timer.set()
            if w.ok:w.send(56,0);w.send(52)
