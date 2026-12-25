"""Real RV32I, NXV1 input only. Capture six 30-second streams including finite replays."""
from r1_io import *
from native_capture import full,payload
import numpy as np
from collections import defaultdict
names=['sort','fib','hello','fire','water','stars']
scans=[69,22,30,38,37,46,54,61,62,70]
def enter(w):
    home=w.wait('home',0,test=lambda f:0x340<=f['led']<=0x344)
    setmode(w,False);w.tap(38,.022)
    w.wait('open',0,test=lambda f:0x600<=f['led']<=0x606,secs=4)
    return home
def typekeys(w,s):
    for j,c in enumerate(s):
        w.tap(scans[int(c)] if c.isdecimal() else {',':65,'-':78,' ':41,'x':34}[c],.012)
        # Service the continuous RX stream during long edits as well.
        if j%4==3:
            while w.s.in_waiting+len(w.buf)>16384:
                w.get(time.monotonic()+2)
def menu(w,i,label):
    w.tap(118,.018);return w.wait(label,0,0x600+i,secs=4)
def exit_lab(w,reads):
    w.tap(118);w.wait('back',0,0x342,secs=5);w.tap(29)
    b=w.wait('desktop',0,0x340,secs=4)
    assert all(f['reads']==reads and f['flags']==192 for f in w.marks)
    assert b['status']&8 and not w.bad
def stable(w,label,led,native=True):
    f=status(w,label,0,led,.27)
    packets=[]
    for j in range(7):
        g,b,_=w.get(time.monotonic()+2)
        assert g['sha']==f['sha'] and g['led']==led,(f,g)
        packets.append(g);(w.path/(label+'_s%d.pkt'%j)).write_bytes(b)
    steps={g['cursor'] for g in packets if g['seq']%4 in (1,2)}
    hashes={int(g['pc'],16) for g in packets if g['seq']%4==3}
    assert len(steps)==len(hashes)==1
    d=dict(label=label,step=steps.pop(),hash='%08x'%hashes.pop(),led=hex(led))
    print('STABLE',d,flush=True)
    (w.path/(label+'.json')).write_text(json.dumps(d))
    if native:
        img=full(w,label+'_native',0)
        b=status(w,label+'_after',0,led,.21)
        assert f['sha']==b['sha']
        px=img[2::5,2::5]
        assert payload((w.path/(label+'.pkt')).read_bytes())==(((px>>9)<<5)|((px>>5&7)<<2)|(px>>2&3)).astype('uint8').tobytes()
    return d
def stream(w,i):
    name=names[i];base=0x610+i*16;d=w.path/(name+'_series');d.mkdir()
    rows=[];clock=time.monotonic();w.s.reset_input_buffer();w.buf.clear()
    last=-10
    while True:
        f,b,_=w.get(time.monotonic()+2);sec=time.monotonic()-clock
        f['ms']=round(sec*1000,3)
        assert f['page']==0 and f['led'] in [base,base+2] and f['status']&8 and f['flags']==192 and f['reads']==w.marks[0]['reads'] and not f.get('under',0),f
        rows.append(f);(d/('%04d.pkt'%len(rows))).write_bytes(b)
        if sec>=30.4:break
        if f['led']==base+2 and sec-last>.6:
            w.tap(45,.012);last=sec
    (d/'stream.json').write_text(json.dumps(rows,indent=1))
    count=[f for f in rows if f['seq']%4 in [1,2]]
    flips=[f for f in rows if 'flips' in f]
    assert len(count)>80 and len(flips)>40 and not w.bad
    steps=sum(max(0,b['cursor']-a['cursor'])for a,b in zip(count,count[1:]))
    flip=lambda k:(flips[-1][k]-flips[0][k])%65536
    metrics=dict(app=name,ms=rows[-1]['ms'],frames=len(rows),steps=steps,logic_fps=round(steps*1000/(count[-1]['ms']-count[0]['ms']),3),
        flip_hz=round(flip('flips')*60.31654/flip('vga'),3),crc=w.bad,worst_line=max(f['cursor']for f in rows if f['seq']%4 in (0,3)),
        replays=sum(a['cursor']>b['cursor'] for a,b in zip(count,count[1:])),max_packet_gap=max(round(b['ms']-a['ms'],2) for a,b in zip(rows,rows[1:])))
    for k in ['compute','submit','wait']:
        v=[r[k]*.02048 for r in rows if k in r]
        metrics[k]={'avg_ms':round(statistics.mean(v),4),'max_ms':round(max(v),4)}
    assert steps>100 and metrics['flip_hz']>4
    (d/'stats.json').write_text(json.dumps(metrics,indent=1))
    print('PASS 30s',metrics,flush=True)
    return metrics
def run(w,indices):
    home=enter(w);results={}
    for i in indices:
        name=names[i];led=0x610+i*16
        w.tap(scans[i+1],.022)
        if i<2:
            w.wait(name+'_edit',0,0x670+i*16)
            value=Path('outputs/arrays.txt').read_text().splitlines()[4] if i==0 else '99'
            typekeys(w,value)
            a=status(w,name+'_input',0,0x670+i*16,.2,test=lambda f:f['seq']%4 in (1,2) and f['cursor']==len(value))
            w.tap(90,.012)
        w.wait(name+'_run',0,led,secs=4)
        metrics=stream(w,i)
        if i>=3:w.tap(41,.02)
        elif i==0:
            w.tap(85,.018)
        w.wait(name+'_hold',0,led+(1 if i>=3 else 2),secs=36)
        state=stable(w,name,led+(1 if i>=3 else 2))
        results[name]=dict(stats=metrics,stable=state)
        (w.path/'summary.json').write_text(json.dumps(results,indent=1))
        w.tap(45,.014);w.wait(name+'_replay',0,led,secs=4)
        menu(w,i,name+'_return')
    exit_lab(w,home['reads'])
    print('PASS board streams and native captures',indices)
if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));timer=heartbeat(w)
        try:run(w,[int(i) for i in sys.argv[2:]] or list(range(6)))
        finally:
            timer.set()
            if w.ok:w.send(56,0);w.send(52)
