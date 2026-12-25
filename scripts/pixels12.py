"""Compare a static Files listing from physical DDR2 to the Windows packet decoder."""
from accept12 import run,home,setmode,Path,ESC,ENTER,DOWN,RIGHT,validate,time,json,sys
from native_capture import full
from verify8 import bands,pixels
import subprocess,numpy as np

def check(out):
    front=pixels(out/'files.ui.png')
    a=bands(out/'first')
    b=bands(out/'second')
    assert a.shape==b.shape==front.shape==(600,800)
    assert np.array_equal(a,b) and np.array_equal(b,front)
    assert np.count_nonzero(front[:,1:]!=front[:,:-1])>4000
    print('PASS 480000 pixels, two reads, 100 bands, RGB444 Files matches viewer')
def capture(w):
    initial=home(w,'initial')
    setmode(w,False)
    def motion_options(name,current,target):
        w.tap(70);w.wait('settings_'+name,0,0x990,test=lambda f:f['seq']%4==3 and int(f['pc'],16)==current)
        for _ in range(4):w.tap(DOWN)
        w.tap(RIGHT)
        w.wait('apply_'+name,0,0x990,test=lambda f:f['seq']%4==3 and int(f['pc'],16)==target)
        w.tap(ESC);home(w,'home_'+name)
    motion_options('still',4,65540)
    w.tap(46);w.wait('listing',0,0x950)
    w.tap(DOWN);w.tap(DOWN);w.tap(ENTER);time.sleep(.5)
    w.wait('files',0,0x950,test=lambda f:f['seq']%4==3 and int(f['pc'],16)==6)
    validate(w,'files',['/programs','sort.c','stars.c'])
    try:
        full(w,'first',0)
        full(w,'second',0)
    finally:
        w.tap(ESC);home(w,'back')
        motion_options('full',65540,4)
    assert initial['reads']==w.marks[-1]['reads'] and not w.bad
    subprocess.run(['viewer/NexysView.exe','--assist',str(w.path.resolve())],check=True)
    check(w.path)
    (w.path/'summary.json').write_text(json.dumps(dict(bands=100,passes=2,matching=480000,errors=0,crc_errors=w.bad)))
if __name__=='__main__':
    if 'verify' in sys.argv:check(Path(sys.argv[1]))
    else:run(sys.argv[1],capture)
