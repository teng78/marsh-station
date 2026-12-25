"""Physical R9 GUI acceptance. Only drive Set 2 input. Scratch files in a new DDR2 directory."""
from r1_io import Watch,Path,connect,heartbeat,setmode,motion,click
from nxv8 import replay
from native_capture import full
import time,struct,sys,json,subprocess
from verify8 import audit_series

def strings(pkt):
    data=replay(pkt)['commands']
    return ''.join(v.to_bytes(4,'little').rstrip(b'\0').decode('ascii') for op,xy,wh,v in
        struct.iter_unpack('<4I',data) if op&3==1)

def series(w,name,seconds=3):
    d=w.path/name
    d.mkdir()
    w.s.reset_input_buffer();w.buf.clear()
    a=time.perf_counter()
    rows=[]
    while time.perf_counter()-a<seconds:
        f,b,_=w.get(time.monotonic()+3)
        f['ms']=round((time.perf_counter()-a)*1000,3)
        assert 'epoch' in f and f['page']==0 and not w.bad
        rows.append(f);(d/('%04d.pkt'%len(rows))).write_bytes(b)
    (d/'stream.json').write_text(json.dumps(rows,indent=1))
    metrics=audit_series(d)
    print('stream',name,metrics,flush=True)
    assert metrics['uart_fps']>=20 and metrics['savings_percent']>0
    return metrics
def test(w):
    start=w.wait('initial',0,test=lambda f:'epoch' in f and 0x340<=f['led']<=0x344)
    setmode(w,False)
    # Tools return to the last launched main application. Changing the highlight
    # alone does not change the last launch. Normalize both before testing.
    w.tap(22);w.wait('initialReady',1,4096);w.tap(118)
    w.wait('home',0,0x340)
    stats={}
    def mark(name,code,value=None,contains='',delay=.23):
        time.sleep(delay)
        r=w.wait(name,0,code,test=lambda f:'epoch' in f and
            (value==None or (f['seq']&3)==3 and int(f['pc'],16)==value),secs=8)
        assert r['reads']==start['reads'] and r['flags']==192
        screen=strings((w.path/(name+'.pkt')).read_bytes())
        assert contains in screen,(name,contains,screen)
        (w.path/(name+'.txt')).write_text(screen)
        return r
    def key(scan):w.tap(scan,.045)
    def shifted(scan):
        w.send(49,18);time.sleep(.033);key(scan);w.send(50,18);time.sleep(.045)
    def commands(name):
        return list(struct.iter_unpack('<4I',replay((w.path/(name+'.pkt')).read_bytes())['commands']))
    def row(name,x,y,limit=730):
        return ''.join(v.to_bytes(4,'little').rstrip(b'\x00').decode('ascii')
             for op,xy,wh,v in commands(name) if op&3==1 and xy>>16==y and x<=(xy&2047)<limit)
    def selected(label):
        found=[(xy>>16)+11 for op,xy,wh,v in commands(label)
              if (op&3)==0 and (xy&2047)==73 and (wh&1023)==438]
        assert len(found)==1,(label,found)
        return row(label,139,found[0],430)
    def sprite(name):
        return [(wh&1023,v&127) for op,xy,wh,v in commands(name) if op&3==2]
    def back(name):
        key(118);mark(name,0x340)
    mark('desktop',0x340,None,'GALLERY')
    stats['desktop']=series(w,'desktop_fast')
    key(62);mark('monitor',0x980,1,'112 MIB PROBE OK',1.5)
    stats['monitor']=series(w,'monitor_fast')
    mark('history',0x980,1,'GPU MS',4)
    # Validate the newest bar numerically against its label. Hardware rates are
    # high enough to saturate both of these if the obsolete 32 K/s scale returns.
    def rate_bar(name,x):
        val=int(row(name,x,173,x+182))
        newest=[wh>>16&1023 for op,xy,wh,col in commands(name)
                if op&3==0 and (xy&2047)==x+186 and wh&1023==5 and (xy>>16)+(wh>>16&1023)==293]
        assert 0<val<86*64 and newest==[max(1,val//64)],(name,val,newest)
        return dict(rate=val,height=newest[0])
    assert row('history',80,151,280)=='CPU KIPS'
    scale=dict(cpu=rate_bar('history',80))
    key(244);mark('cache',0x980,1,'2/3  CACHE')
    assert row('cache',80,151,280)=='I HIT %'
    key(90);mark('frames',0x980,1,'3/3  FRAMES')
    assert row('frames',80,151,280)=='FLIPS/S'
    scale['issue']=rate_bar('frames',528)
    (w.path/'scale.json').write_text(json.dumps(scale,indent=2))
    print('PASS monitor scale',scale)
    key(235);mark('cacheBack',0x980,1,'2/3  CACHE')
    back('back1')
    # Signed arithmetic, entry correction, all operations, binary and hex, error recovery.
    key(61);mark('calc',0x970,0,'DEC')
    key(22);key(30);shifted(85);key(38);key(90)
    mark('add',0x970,15,'0000000F')
    shifted(62);key(37);key(90);mark('multiply',0x970,60,'0000003C')
    key(74);key(46);key(90);mark('divide',0x970,12,'0000000C')
    key(78);key(22);key(70);key(90);mark('subtract',0x970,0xfffffff9,'FFFFFFF9')
    key(74);key(69);key(90);mark('div0',0x970,None,'DIVIDE BY ZERO')
    key(33);mark('cleared',0x970,0,'00000000')
    back('back2')
    key(70);mark('settings',0x990,4,'MIDNIGHT')
    key(244);mark('sunset',0x990,20,'SUNSET')
    key(244);mark('daylight',0x990,36,'DAYLIGHT')
    key(244);key(242);key(244);mark('accent',0x990,0x104,'HONEY')
    key(235);key(242);key(244);mark('mute',0x990,0,'MUTE')
    key(235);key(242);key(244);mark('contrast',0x990,0x1004,'BRIGHT EDGES')
    key(235);key(242);key(244);mark('still',0x990,0x10004,'REDUCED')
    back('back3')
    key(69);mark('gallery',0x9a0,0,'DDR2 ATLAS')
    key(235);mark('gallery47',0x9a0,46,'DDR2 ATLAS')
    key(244);key(90);a=mark('zoom',0x9a0,0)
    key(43);b=mark('flip',0x9a0,0)
    assert a['sha']!=b['sha']
    assert sprite('gallery')==[(128,0)] and sprite('zoom')==[(320,0)] and sprite('flip')==[(320,64)]
    full(w,'gallery_native',0)
    mark('gallery_after',0x9a0,0)
    from wire6 import sample8,split
    try:
        w.send(56,51)
        w.wait('gallery_raw',0,0x9a0,test=lambda f:'epoch' not in f and int(f['pc'],16)>>8!=0xfe8200)
    finally:w.send(56,0)
    assert split((w.path/'gallery_raw.pkt').read_bytes())[0]==sample8((w.path/'gallery_after.pkt').read_bytes())
    (w.path/'gallery_raw.pkt').rename(w.path/'gallery_raw.bin')
    back('back4')
    key(70);mark('retained',0x990,0x10004,'REDUCED')
    for i in range(4):key(242)
    key(244);mark('defaults',0x990,4,'FULL')
    back('back5')
    key(54);mark('editor',0x960,0,'Untitled')
    key(28);key(33);key(235);key(50);mark('insert',0x960,3,'abc')
    key(102);key(244);key(90);key(34);mark('twoLines',0x960,4,'acx')
    assert row('twoLines',84,139)=='ac' and row('twoLines',84,162)=='x'
    key(118);mark('confirm',0x966,4,'UNSAVED')
    key(90);mark('saveAs',0x965,4,'SAVE AS')
    token='r'+str(time.time_ns()%10000000)
    w.line(token);mark('stored',0x340)
    key(46);mark('files',0x950,None,'FILES')
    key(58);mark('mkdir',0x952,None,'NEW FOLDER')
    folder='d'+token;w.line(folder);mark('created',0x950,None,folder)
    key(90);mark('empty',0x950,0,'EMPTY')
    key(49);mark('newfile',0x951,0,'NEW FILE')
    w.line('note');mark('one',0x950,1,'note')
    key(90);mark('open',0x960,0,'note')
    for c in (51,36,75,75,68):key(c)
    mark('hello',0x960,5,'hello')
    key(118);mark('dirty',0x966,5,'UNSAVED')
    key(90);mark('saved',0x340)
    def locate(prefix):
        key(46)
        for i in range(24):
            label=prefix+str(i)
            mark(label,0x950,None,'FILES')
            if selected(label)==folder:return
            key(242)
        raise AssertionError(folder)
    locate('select')
    key(90);mark('reloadFolder',0x950,1,'note')
    key(33);mark('copyAs',0x953,1,'COPY AS')
    w.line('dup');mark('copy',0x950,2,'dup')
    key(90);mark('copyText',0x960,5,'hello')
    key(118);mark('back6',0x340)
    locate('cleanup')
    key(90);mark('reopen',0x950,2,'note')
    assert row('reopen',142,103)=='/'+folder and selected('reopen')=='note'
    assert 'dup' in strings((w.path/'reopen.pkt').read_bytes())
    key(35);mark('askDelete',0x954,2,'DELETE THIS ITEM?')
    assert row('askDelete',0,217)=='note'
    key(90);mark('deleted',0x950,1,'dup')
    key(102);mark('parent',0x950,None,'FILES')
    assert row('parent',142,103)=='/'
    back('back7')
    setmode(w,True)
    motion(w,-220,220);time.sleep(.25)
    motion(w,132,-224);time.sleep(.22);click(w)
    mark('mouseCalc',0x970,0,'DEC')
    click(w,2);mark('mouseExit',0x340,None,'FILES')
    setmode(w,False);key(22);w.wait('ready',1,4096)
    key(118);mark('finished',0x340)
    assert not w.bad
    (w.path/'summary.json').write_text(json.dumps(dict(crc=w.bad,samples=len(w.marks),reads=start['reads'],stream=stats),indent=2))
    print('PASS six new applications, DDR2, Set 2, mouse and 0 additional SPI reads',flush=True)

if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));beat=heartbeat(w)
        try:test(w)
        finally:
            beat.set()
            if w.ok:w.send(52)
    subprocess.run(['viewer/NexysView.exe','--native',str(w.path.resolve())],check=True)
