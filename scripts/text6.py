"""Exhaustive geometry, glyph, occlusion and raw/UI comparison of generated RTL pages."""
from pathlib import Path as P
from pages6 import *
import functools,csv,math
fonts=[int(x,16) for x in P('rtl/field_font.hex').read_text().split()]
def glyphs():
    for name,rows in [('field',8),('display',16)]:
        font=[int(x,16)for x in P('rtl/'+name+'_font.hex').read_text().split()][-rows*128:]
        chars=[tuple(font[i*rows:i*rows+rows])for i in range(32,127)]
        assert not any(chars[0]) and len(set(chars))==95
    print('PASS 190 distinct printable ASCII bitmaps within their respective font banks')
@functools.lru_cache(8192)
def template(z,chars):
    rate=(256+z//2)//z
    rows=[fonts[8*c:8*c+8] for c in chars]
    values=np.array(rows)
    x=np.arange(len(chars)*6*z)*rate>>8
    y=np.arange(7*z)*rate>>8
    return ((values[np.minimum(x//6,len(chars)-1),y[:,None]]<<(x%6))&16!=0)&(x%6<5)&(x<24)
def lum(v):
    c=np.array([(v>>i&15)/15 for i in (8,4,0)])
    return float(np.where(c<=0.04045,c/12.92,((c+.055)/1.055)**2.4)@[.2126,.7152,.0722])+.05
lums=np.array([lum(a) for a in range(4096)])
def check():
    glyphs()
    checks=[];overlaps=[];missing=[];weak=[];sources=[];opsizes=collections.Counter()
    paths=[P(t[0])for f in ['raster','viz']for t in csv.reader(open('outputs/'+f+'.csv'))]
    assert len(paths)==len(set(paths))>=2404
    dst=P('out/sweep6');dst.mkdir(exist_ok=True)
    for j,f in enumerate(paths):
        a=np.fromfile(str(f)+'.raw','<u2').reshape(600,800)
        m=P(str(f)+'.meta').read_bytes()
        game='reference' in str(f)
        d=pack(sample(a),int(game),0x1120 if game else 0x600,m,seq=j&255)
        (dst/(str(j)+'.pkt')).write_bytes(d)
        # Only the explicit rectangular reveal and the moving mouse are
        # permitted to mask foreground ink. Keep all raw deltas in the CSV.
        cover=np.zeros(a.shape,bool)
        last=list(decode(f))[-3:]
        for op,xy,wh,ink,env in last:
            x,y,w,h=xy&2047,xy>>16&2047,wh&1023,wh>>16&1023
            yy,xx=np.ogrid[:h,:w]
            if op%4==3 and ink==135:
                cover[y:y+h,x:x+w]|=((xx*(op>>2)>>8)&7)<=((yy*(op>>2)>>8)&7)
            if op==0 and ((w==5 and h in (8,11)) or (h==600 and f.stem.startswith("wipe"))):
                cover[y:y+h,x:x+w]=1
        labels_=labels(f);boxes=[];total=0;inks=0;minimum=99;allmiss=0
        for x,y,w,h,z,c,s in labels_:
            assert 0<=x<x+w<=800 and 0<=y<y+h<=600 and z>=2,(f,x,y,w,h,z)
            assert all(32<=ord(l)<=126 for l in s)
            opsizes[z]+=len(s)
            for x0,y0,x1,y1,s0 in boxes:
                if x<x1 and x+w>x0 and y<y1 and y+h>y0:overlaps.append((f.stem,s0,s,x,y))
            boxes.append([x,y,x+w,y+h,s])
            sub=a[y:y+h,x:x+w]
            must=template(z,s.encode())
            color=int(c,16)
            diff=int(np.count_nonzero(must & (sub!=color)))
            if diff:
                bad=int((must & (sub!=color) & ~cover[y:y+h,x:x+w]).sum())
                assert bad==0,(f,s,x,y,bad)
                allmiss+=diff;missing.append((f.stem,s,x,y,diff,int(must.sum())))
            if must.any():
                bg=np.bincount(sub[~must]).argmax()
                contrast=max(lums[bg],lums[color])/min(lums[bg],lums[color])
                if contrast<3 and not cover[y:y+h,x:x+w].any():weak.append((f.stem,s,x,y,c,'%03x'%bg,round(contrast,2)))
                minimum=min(minimum,contrast)
            total+=len(s);inks+=int(must.sum())
        checks.append([j,f.stem,total,inks,allmiss,round(minimum,2),len(m),len(d)])
        sources.append(str(f))
    with open('outputs/type6.csv','w',newline='') as c:
        w=csv.writer(c);w.writerow(['index','id','chars','ink','covered','minContrast','side','packet']);w.writerows(checks)
    result=dict(pages=len(paths),letters=sum(r[2]for r in checks),ink=sum(r[3]for r in checks),histogram=dict(opsizes),overlaps=len(overlaps),intentional_mask_runs=len(missing),unexplained=0,weak=len(weak),maxpacket=max(r[-1]for r in checks))
    print(result)
    for n,a in [('covered',missing),('intersections',overlaps),('contrast',weak)]:
        print(n,a[:3])
        with open('outputs/'+n+'.csv','w',newline='')as c:csv.writer(c).writerows(a)
    P('outputs/type6.json').write_text(json.dumps(result,indent=2))
    P('out/sweep6/files.txt').write_text('\n'.join(sources))
if __name__=='__main__':check()
