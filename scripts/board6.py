"""Compare replay from actual UART with actual F10, including the ink surroundings."""
from pathlib import Path as P
import json,struct,binascii,csv,statistics,sys
import numpy as np
from PIL import Image
from wire6 import split
from viewer6 import do
from pages6 import pixels,sample,cells,render
def read(f):return json.loads(f.read_bytes())
def digest(folder):
    result=[]
    for q in folder.rglob('*.pkt'):
        b=q.read_bytes()
        data,side=split(b)
        if side:result.append((len(b),len(side)))
    return dict(n=len(result),bytes=round(statistics.mean(i[0]for i in result)),max=max(i[0] for i in result),aux=round(statistics.mean(i[1] for i in result)),maxaux=max(i[1] for i in result)) if result else dict(n=0)
def archive(path,names):
    dst=P('outputs/board6')
    dst.mkdir(exist_ok=True)
    jobs={}
    for a,k in names.items():
        root=path/k
        for p in root.glob('*.pkt'):
            if p.stem.startswith('diag_') or '_s' in p.stem and p.stem[-1].isdigit():continue
            if a in ('input','pad') and p.stem not in ('sortedCustom','fib99','fibFinal','sortFinal','fireChanged','waterChanged','starsChanged','error0','max'):continue
            side=split(p.read_bytes())[1]
            if p.read_bytes()[4]<2 and not side:continue
            key=a+'_'+p.stem
            (dst/(key+'.pkt')).write_bytes(p.read_bytes())
            if a=='pause' and p.stem=='after':jobs[key]=root/'live.png'
            if a in ('negative','loss') and p.stem=='after':jobs[key]=root/'original.png'
            if a in ('labs','input','pad') and (root/(p.stem+'_native.png')).is_file():jobs[key]=root/(p.stem+'_native.png')
    do('--decode',str(dst));do('--assist',str(dst))
    counts={};textpages=0
    for file in dst.glob('*.pkt'):
        k=file.stem;b=file.read_bytes()
        if b[4]>=2:
            a,_=cells(b)
            assert np.array_equal(a,pixels(Image.open(dst/(k+'.ui.png'))))
            textpages+=1
        elif k in jobs:
            src=jobs[k];native=pixels(Image.open(src));body,side=split(b)
            # Reassemble all 50 physical planes independently of saved PNG.
            bands=[(src.parent/src.stem/('%02d.pkt'%j)).read_bytes() for j in range(1,51)]
            for j,p in enumerate(bands,1):assert int.from_bytes(p[12:16],'little')==0xfe820000+j
            lo,hi=np.frombuffer(b''.join(split(q)[0] for q in bands),'u1').reshape(2,600,800).astype('u2')
            assert np.array_equal(native,lo+hi*256) and sample(native)==body
            do('--bands',str(src.parent/src.stem),str(dst/k))
            assert np.array_equal(native,pixels(Image.open(dst/(k+'.full.png'))))
            (dst/(k+'.f10.png')).write_bytes(src.read_bytes())
            mark=np.zeros((600,800),bool);letters=[]
            for op,xy,wh,ink in struct.iter_unpack('<4I',side):
                if op%4==1:
                    x,y,w,h=xy&2047,xy>>16&2047,wh&1023,wh>>16&1023
                    assert x+w<=800 and y+h<=600
                    mark[y:y+h,x:x+w]=True
                    letters.append(ink.to_bytes(4,'little')[:w*7//(h*6)].decode('ascii'))
            ui=pixels(Image.open(dst/(k+'.ui.png')))
            raw=pixels(Image.open(dst/(k+'.png')))
            bad=int(((native!=ui)&mark).sum())
            counts[k]=dict(area=int(mark.sum()),wrong=bad,raw_wrong=int(((raw!=native)&mark).sum()),ops=len(side)//16,letters=''.join(letters))
            assert bad==0 and mark.any(),(k,counts[k])
    packet={k:digest(path/v)for k,v in names.items()}
    summary=dict(textpages=textpages,band_matches=counts,actual_packets=packet)
    (dst/'evidence.json').write_text(json.dumps(summary,indent=1))
    print('PASS live UART vs F10 pages',len(counts),'text cells pages',textpages,'text ROI',sum(a['area']for a in counts.values()))
if __name__=='__main__':
    args=read(P('outputs/board.json'))
    archive(P('out')/args['tag'],args['folders'])
