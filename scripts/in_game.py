"""Follow the game's actual 0x300068 snapshots. No simulated accelerometer samples."""
from r1_io import *
from game_monitor import signed10
import csv
def track(w,timeout):
    s=w.wait('arrive',1,0x1520)
    w.tap(118)
    status(w,'ready_first',1,4096,.37)
    leave(w,False)
    setmode(w,True)
    game(w,True)
    w.send(56,137)
    for _ in range(3):
        while w.get(time.monotonic()+2)[0]['seq']%4!=3:pass
    print('READY / CPU snapshot, waiting for SW2',flush=True)
    start=time.monotonic()
    rows=[];t=0;play=None;on=None;last=None
    with (w.path/'snapshot.csv').open('w',newline='') as fp:
        file=csv.writer(fp)
        file.writerow(['ms','seq','led','state','yaw','pitch','held_urd','edge_urd','mouse_dx'])
        while t<timeout:
            f,q,_=w.get(time.monotonic()+2)
            if f['seq']%4!=3:continue
            t=time.monotonic()-start
            a=int(f['pc'],16)
            assert f['page']==1 and not(a&0xc00000c0)
            state=(a>>8)&3
            mode=f['led']>>8
            row=[round(t*1000),f['seq'],hex(f['led']),state,signed10(a>>10),signed10(a>>20),a&7,(a>>3)&7,0]
            if mode==16:
                if state!=2:on=None
                elif on==None:on=t
                elif t-on>1.2:click(w);on=None
            if mode==17 and play==None:play=t
            if mode==17 and play!=None and 4<t-play<9:
                row[-1]=12 if t-play<6.5 else -12
                motion(w,row[-1],0)
            (w.path/('%04d.pkt'%len(rows))).write_bytes(q)
            file.writerow(row);fp.flush();rows.append(row)
            if last!=(mode,state) or len(rows)%20==0:print(row,flush=True)
            last=mode,state
            if mode in (20,21):break
            if play!=None and t-play>31:break
    w.send(56,0)
    active=[r for r in rows if int(r[2],16)>>8==17 and r[3]==2]
    result=dict(records=len(rows),active=len(active),nonzero=sum(bool(r[4] or r[5])for r in active),
        mixed=sum(bool((r[4] or r[5]) and r[8])for r in active),crc=w.bad,
        bounds=[[min(r[k] for r in active),max(r[k] for r in active)]for k in (4,5)] if active else [])
    (w.path/'result.json').write_text(json.dumps(result,indent=2))
    print(result,flush=True)
    assert not w.bad
    if mode==17:click(w,4);time.sleep(.32);mode=18
    if mode==18:click(w,2);time.sleep(.37)
    if mode in (20,21):click(w);time.sleep(.37)
    w.wait('ready_end',1,4096)
    leave(w,True);setmode(w,False)
    print('PASS CPU observation channel only')
if __name__=='__main__':
    with connect() as dev:
        w=Watch(dev,Path(sys.argv[1]));timer=heartbeat(w)
        try:track(w,float(sys.argv[2]))
        finally:
            timer.set()
            if w.ok:w.send(56,0);w.send(52)
