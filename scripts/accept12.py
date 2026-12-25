"""Real board handoffs. Input packets only. No write-capable flash commands."""
from r1_io import Watch,Path,connect,heartbeat,setmode,motion,click
from nxv8 import replay
import time,struct,sys,json

APPS='sort fib hello fire water stars'.split()
ESC,ENTER,UP,DOWN,LEFT,RIGHT=118,90,245,242,235,244
def glyphs(wire):
    return [(xy&2047,(xy>>16)&2047,int.to_bytes(v,4,'little').rstrip(b'\0').decode('ascii'))
      for op,xy,wh,v in struct.iter_unpack('<4I',replay(wire)['commands']) if op&3==1]
def strings(wire):
    return ''.join(t for _,_,t in glyphs(wire))
def validate(w,name,labels):
    s=strings((w.path/(name+'.pkt')).read_bytes())
    assert all(label in s for label in labels),(name,labels,s)
    return s
def home(w,name):
    return w.wait(name,0,test=lambda f:0x340<=f['led']<=0x344 and 'epoch' in f)
def ready(w,name,diff=0,gain=0,mouse=False):
    time.sleep(.25)
    f=w.wait(name,1,4096,test=lambda f:'epoch' in f)
    validate(w,name,[['NORMAL','EASY','HARD'][diff],['AIM 100%','AIM 50%','AIM 150%'][gain],
      '3 WAVES X '+['10','6','14'][diff],'GOAL '+['28','16','40'][diff],'HOLD MIDDLE' if mouse else 'ARROW KEYS'])
    return f
def prove(w):
    f=home(w,'initial')
    setmode(w,False)
    key=w.tap
    key(22);ready(w,'default')
    key(LEFT,.52);ready(w,'easy',1)
    key(DOWN);ready(w,'half',1,1)
    key(RIGHT);key(RIGHT);key(UP);key(UP);ready(w,'hard',2,2)
    key(ENTER);w.wait('hard_live',1,test=lambda f:f['led']>>8==17)
    key(ESC);ready(w,'hard_retry',2,2)
    key(ESC);home(w,'fromGame')
    key(46)
    def files(tag,n=6):
        time.sleep(.19)
        w.wait(tag,0,0x950,test=lambda f:'epoch' in f and f['seq']%4==3 and int(f['pc'],16)==n)
    files('root',3);validate(w,'root',['programs','Welcome.txt'])
    key(DOWN);key(DOWN);key(ENTER)
    files('programs');validate(w,'programs',[s+'.c' for s in APPS]+['ENTER  /  RUN'])
    key(42);files('source',Path('generated/programs/sort.c').stat().st_size)
    validate(w,'source',['READ ONLY','bubble'])
    for i in range(10):key(DOWN,.032)
    files('scroll',Path('generated/programs/sort.c').stat().st_size)
    assert strings((w.path/'source.pkt').read_bytes())!=strings((w.path/'scroll.pkt').read_bytes())
    key(ESC);files('backToFiles')
    def lab(i,src):
        w.wait(src+APPS[i],0,test=lambda f:f['led']&0xff0==0x610+16*i and 'epoch' in f)
    for i,s in enumerate(APPS):
        if i:key(DOWN)
        key(ENTER);lab(i,'files_')
        key(ESC);files('list_'+s)
    key(ESC);home(w,'fromFiles')
    key(30)
    mount=w.wait('mount',2,4096,'restored A g3',secs=25)
    assert mount['reads']>f['reads']
    def line(cmd,tag,expect='',code=4096):
        w.line(cmd)
        w.wait(tag,2,code,cmd+'\n'+expect+'s2>')
    line('cd work','work')
    line('echo keepme > r12tmp','scratch')
    line('ls /programs','ls',''.join(s+'.c\n' for s in APPS))
    line('cd /programs','program_cd')
    line('pwd','here','/programs\n')
    line('cat sort.c','cat',Path('generated/programs/sort.c').read_text())
    for i,s in enumerate(APPS):
        cmd=['run sort.c','run fib','hello.c','run /programs/fire.c','run water.c','run stars.c'][i]
        w.line(cmd);lab(i,'shell_');key(ESC)
        w.wait('shellBack_'+s,2,4096,cmd+'\ns2>')
    line('pwd','afterPrograms','/programs\n')
    w.line('game');ready(w,'cmd_game',2,2)
    key(ENTER);w.wait('cmd_play',1,test=lambda f:f['led']>>8==17)
    key(41);w.wait('cmd_fire',1,test=lambda f:f['flags']&4)
    key(ESC);ready(w,'cmd_reset',2,2)
    key(ESC);w.wait('afterGame',2,4096,'game\ns2>')
    line('pwd','afterPwd','/programs\n')
    w.line('history');w.wait('history',2,4096,'8 history\ns2>')
    hist=(w.path/'history.txt').read_text().split('s2> history')[-1]
    assert 'game' in hist and 'run stars.c' in hist,hist
    line('cd ../work','cdBack')
    line('cat r12tmp','kept','keepme\n')
    line('cat note','old','hello\nworld\nthird\n')
    w.line('exit');home(w,'exit')
    setmode(w,True)
    # Desktop returns to the top-right card. Move relative to the known origin.
    motion(w,-148,0);time.sleep(.2);click(w)
    ready(w,'pointer',2,2,True)
    for x,y in [(-51,0),(0,-51)]:
        motion(w,buttons=4);time.sleep(.07);motion(w,x,y,4);time.sleep(.14);motion(w);time.sleep(.1)
    ready(w,'mouseDefault',0,0,True);click(w,2)
    home(w,'pointerBack')
    setmode(w,False);key(22);ready(w,'restored')
    key(ESC);home(w,'finished')
    for row in w.marks:
        assert row['flags']&192==192
        assert row['reads']==(mount['reads'] if w.marks.index(row)>=w.marks.index(mount) else f['reads'])
    assert not w.bad
    report=dict(records=len(w.marks),crc_errors=w.bad,files=6,terminal=6,game=1,reads=mount['reads']-f['reads'])
    (w.path/'summary.json').write_text(json.dumps(report,indent=2))
    print('PASS R12 programs and R11 controls',report)
def run(dest,fn,beat=True):
    assert __debug__
    with connect() as port:
        w=Watch(port,Path(dest))
        stop=heartbeat(w) if beat else None
        try:fn(w)
        finally:
            if stop:stop.set()
            if w.ok:w.send(52)
if __name__=='__main__':run(sys.argv[1],prove)
