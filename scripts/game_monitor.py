"""Observe board controls in READY and play. The observation window sends no game commands."""
from sensor_board import read
from r1_io import *
import csv

def signed10(x):
    return ((x & 1023)+512)%1024-512
def run(w,seconds):
    w.wait('start',0,0x340)
    setmode(w,False)
    game(w,False)
    def probe(n):
        # Retain both the initial and the final data. Allow for slot latency.
        return read(w,n)[0]
    def probes(name):
        previous=w.path
        w.path=previous/name
        w.path.mkdir()
        try:return {str(n):probe(n) for n in [0,1,8,3]}
        finally:w.path=previous
    first=probes('begin')
    assert first['0']==0xa5ad1df2 and first['8']>>24==0xb5
    w.send(56,135)
    for _ in range(3):
        while w.get(time.monotonic()+2)[0]['seq']%4!=3:pass
    print('READY for board controls',flush=True)
    start=time.monotonic()
    t=0
    rows=[];modes=set();shots=audio=0
    with (w.path/'live.csv').open('w',newline='') as out:
        csvout=csv.writer(out)
        csvout.writerow(['ms','seq','led','state','yaw','pitch','held_urd','edge_urd','shots','audio'])
        while t<seconds:
            f,q,_=w.get(time.monotonic()+2)
            t=time.monotonic()-start
            assert f['page']==1
            modes.add(f['led']>>8)
            slot=f['seq']%4
            if slot==1:shots=f['cursor']&2047
            if slot==2:audio=f['cursor']
            if slot!=3:continue
            action=int(f['pc'],16)
            assert not (action & 0xc00000c0)
            r=[round(1000*t),f['seq'],hex(f['led']),(action>>8)&3,signed10(action>>10),signed10(action>>20),action&7,(action>>3)&7,shots,audio]
            (w.path/('%04d.pkt'%len(rows))).write_bytes(q)
            rows.append(r);csvout.writerow(r)
            if len(rows)%25==0:
                out.flush()
                print(r,flush=True)
    last=probes('end')
    w.send(56,0)
    assert last['0']==0xa5ad1df2 and last['8']>>24==0xb5
    delta=[((last['8']>>n)-(first['8']>>n))&255 for n in (0,8,16)]
    summary=dict(first=first,last=last,elapsed=t,observations=len(rows),modes=sorted(modes),
        count_urd=delta,states=sorted(set(a[3] for a in rows)),crc=w.bad,
        bounds=[[min(a[k] for a in rows),max(a[k] for a in rows)] for k in (4,5)],
        peak_shots=max(a[8] for a in rows),peak_audio=max(a[9] for a in rows))
    (w.path/'summary.json').write_text(json.dumps(summary,indent=2))
    print(summary,flush=True)
    assert not w.bad
    if modes=={16}:
        leave(w,False)
    print('PASS observation channel only')
if __name__=='__main__':
    with connect() as s:
        w=Watch(s,Path(sys.argv[1]));timer=heartbeat(w)
        try:run(w,float(sys.argv[2]))
        finally:
            timer.set()
            if w.ok:w.send(56,0);w.send(52)
