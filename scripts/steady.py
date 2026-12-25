"""Read status and XYZ on the desktop, with no game input."""
from sensor_board import *
from collections import Counter
def check(w,seconds):
    w.wait('home',0,0x340)
    time.sleep(.3)
    result={}
    def collect(name,n,total):
        w.s.reset_input_buffer();w.buf.clear()
        w.send(56,128+n)
        dst=w.path/name;dst.mkdir()
        values=[];count=0
        while len(values)<total:
            f,q,_=w.get(time.monotonic()+2)
            assert f['led']==0x340
            if f['seq']%4!=3:continue
            count+=1
            if count<4:continue
            val=int(f['pc'],16)
            (dst/('%04d.pkt'%len(values))).write_bytes(q)
            values.append(val)
        return values
    for pass_id in range(2):
        if pass_id==1:
            before=time.monotonic()
            flags=collect('status',1,seconds*5)
            result['duration']=round(time.monotonic()-before,3)
            result['status']={hex(k):v for k,v in Counter(flags).items()}
            assert all(v>>16==0x1412 for v in flags)
        name=('before','after')[pass_id]
        assert collect(name+'_id',0,1)==[0xa5ad1df2]
        xy=collect(name+'_xy',2,8);nz=collect(name+'_nz',3,8)
        result[name]={'xy':list(map(pair,xy)),'z':[pair(v)[0]for v in nz],'samples':[v>>16 for v in nz]}
    result['crc']=w.bad
    (w.path/'summary.json').write_text(json.dumps(result,indent=1))
    print(result,flush=True)
    assert not w.bad
    print('PASS diagnostic data capture')
if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));t=heartbeat(w)
        try:check(w,int(sys.argv[2]))
        finally:
            t.set()
            if w.ok:w.send(56,0)
