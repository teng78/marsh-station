"""Inspect continuous real wire captures; no use of telemetry to draw text."""
from pathlib import Path as P
import json,csv,re,struct,statistics
from wire6 import split
from viewer6 import do
def read(f):return json.loads(f.read_bytes())
def inspect(folder,id):
    files=sorted(folder.glob('*.pkt'));rows=read(folder/'stream.json')
    assert len(rows)==len(files)>25
    prev=None;byid=[];samples=[];aux=[];size=[];hud=[];seq=[];updates=0
    for b,r in zip(files,rows):
        w=b.read_bytes()
        assert w[:4]==b'NXV2' and w[10]==r['seq'] and not r['crc_errors']
        body,m=split(w)
        epoch=int.from_bytes(m[:4],'little')>>12&2047
        assert epoch==r['epoch'] and len(m)==r['side']
        if prev:
            delta=(epoch-prev[0])%2048
            assert 0<((r['seq']-prev[1])&255)<128 and delta<1024
            if not delta:assert (body,m)==prev[2:]
            else:updates+=1
        prev=epoch,r['seq'],body,m
        raw=[]
        for op,xy,wh,ink in struct.iter_unpack('<4I',m):
            if op%4!=1:continue
            z=(wh>>16&1023)//7;n=(wh&1023)//(6*z)
            raw.append(ink.to_bytes(4,'little')[:n].decode('ascii'))
        s=''.join(raw)
        if id in ('keys','mouse'):
            ammo=int(re.search(r'S(\d\d)/30',s)[1])
            score=int(re.search(r'PTS(-?\d+)X',s)[1])
            hud.append((ammo,score))
        size.append(len(w));aux.append(len(m));samples.append(s)
        byid.append([id,b.name,r['ms'],r['seq'],epoch,len(w),len(m),s])
    if hud:
        assert hud[0][0]==30 and hud[-1][0]==0
        assert all(a[0]>=b[0]for a,b in zip(hud,hud[1:]))
        assert len(set(hud))>20
    dur=(rows[-1]['ms']-rows[0]['ms'])/1000
    return byid,dict(n=len(rows),text_states=len(set(samples)),flips_seen=updates,uart_fps=round((len(rows)-1)/dur,3),mean_side_B=round(statistics.mean(aux)),mean_B=round(statistics.mean(size)),peak_B=max(size),line_percent=round(sum(size[1:])/dur/2000,2),crc=0)
if __name__=='__main__':
    info=read(P('outputs/board.json'));base=P('out')/info['tag'];lookup=info['folders']
    result={}
    with open('outputs/live.csv','w',newline='')as f:
        w=csv.writer(f);w.writerow(['series','record','ms','seq','epoch','bytes','side','ordered text'])
        for k in ['keys','mouse','fire','water','stars','sort','fib','hello']:
            src=base/lookup[k]/'auto' if k in ('keys','mouse') else base/lookup['labs']/(k+'_series')
            rows,result[k]=inspect(src,k);w.writerows(rows)
            print(k,result[k])
    P('outputs/live.json').write_text(json.dumps(result,indent=1))
