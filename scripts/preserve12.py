'''Set a non-default player preference before a tour. Verify and restore it afterwards.'''
from accept12 import *
def profile(w):
    initial=home(w,'before')
    setmode(w,False)
    w.tap(22)
    if 'setup' in sys.argv:
        ready(w,'default')
        w.tap(LEFT);w.tap(DOWN)
        ready(w,'easy_half',1,1)
    else:
        ready(w,'kept',1,1)
        w.tap(RIGHT);w.tap(UP)
        ready(w,'default')
    w.tap(ESC)
    home(w,'finished')
    assert all(f['reads']==initial['reads'] and not f['crc_errors'] for f in w.marks)
    print('PASS profile','setup' if 'setup' in sys.argv else 'retained after tour and reset to default')
if __name__=='__main__':run(sys.argv[1],profile)
