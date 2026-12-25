"""Recover each distinct window size from actual NXV3 commands during repeated launches."""
from workbench9 import Watch,connect,Path,heartbeat,setmode,replay
import struct,sys,time,json
def stage(b):
    for op,xy,wh,v in struct.iter_unpack('<IIII',replay(b)['commands']):
        if op&3:continue
        for z in range(5):
            if (xy&2047,xy>>16,wh&1023,wh>>16&1023)==(42+55*z,25+44*z,716-110*z,486-88*z):
                return z
    return -1

def run(w):
    a=w.wait('home',0,0x340)
    setmode(w,False)
    w.tap(22);w.wait('ready',1,4096);w.tap(118)
    w.wait('desk',0,0x340)
    results=[]
    def measure(key,code,label):
        # Read live while the window animates. Archive a key or key+delta for
        # each observed transition. Missing source frames are never synthesized.
        w.tap(key,.035)
        seen=[];t=time.monotonic()
        while True:
            f,b,_=w.get(t+5)
            assert f['page']==0 and f['reads']==a['reads'] and f['flags']==192
            z=stage(b)
            if z>=0 and (not seen or z!=seen[-1]):
                (w.path/(label+'_'+str(z)+'.pkt')).write_bytes(b)
                seen.append(z)
            if f['led']==code and z in (-1,0):return seen
    for n in range(8):
        time.sleep(.18)
        w.wait('start'+str(n),0,0x340,test=lambda f:f.get('key',False))
        time.sleep(.008*(n%4))
        opening=measure(61,0x970,'open'+str(n))
        w.wait('calc'+str(n),0,0x970,test=lambda f:f.get('key',False))
        time.sleep(.008*(n%4))
        closing=measure(118,0x340,'close'+str(n))
        assert sorted(set(opening),reverse=True)==opening and sorted(set(closing))==closing,(opening,closing)
        results.append(dict(open=opening,close=closing))
        print(n,results[-1],flush=True)
        if n>=2 and any(r['open']==[4,3,2,1,0] for r in results) and any(r['close'][-4:]==[1,2,3,4] for r in results):break
    assert any(r['open']==[4,3,2,1,0] for r in results) and any(r['close'][-4:]==[1,2,3,4] for r in results)
    # Regression for re-entry and focus after a full set of C applications.
    for i in range(8):
        w.tap(38);w.wait('enter'+str(i),0,test=lambda f:0x600<=f['led']<=0x606)
        w.tap(118);w.wait('leave'+str(i),0,0x342)
        w.tap(29);w.wait('return'+str(i),0,0x340)
    assert not w.bad
    (w.path/'summary.json').write_text(json.dumps(results,indent=2))
    print('PASS four opening and closing stages, ordered; C menu re-entry 8/8, crc=0')
if __name__=='__main__':
    with connect() as s:
        w=Watch(s,Path(sys.argv[1]));stop=heartbeat(w)
        try:run(w)
        finally:
            stop.set()
            if w.ok:w.send(52)
