"""Independent integers, events, model state and RTL raster checks for R5."""
import csv,json,itertools,hashlib,functools,re
from pathlib import Path as P
import numpy as np
from preview import rgb
out=P('outputs')
viz=out/'viz'
viz.mkdir(exist_ok=True)
mask=2**32-1
def mix(a,b):return (((a<<5)|(a>>27))^b)&mask
def raw(name):
    p=P('out/viz/'+name+'.gpu.raw')
    return np.fromfile(p,'<u2').reshape(600,800)
font=np.array([int(v,16)for v in P('rtl/field_font.hex').read_text().split()])
def text_check(src,x,y,z,s,c):
    if not s:return
    yy,xx=np.indices((7*z,len(s)*6*z))
    d=round(256/z)
    u=xx%(24*z)*d//256
    pos=xx//(24*z)*4+np.minimum(3,u//6)
    glyph=np.array([ord(k) for k in s])[pos]
    a=(u<24)&(u%6<5)&((font[glyph*8+yy*d//256]&(16>>(u%6)))!=0)
    assert np.array_equal(src[y:y+7*z,x:x+len(s)*6*z]==c,a),(s,x,y)
def sequences():
    word="hello from RV32I C"
    letters=list(csv.reader((out/'letters.csv').open()))
    assert len(letters)==19
    for n,(step,h,w,offset,s) in enumerate(letters):
        assert int(step)==n and s==word[:n] and int(h,16)==functools.reduce(mix,map(ord,s),0)
        src=raw('hello%02d'%n)
        text_check(src,85,252,6,s,0xffe)
        assert not (src[252:294,85+n*36:750]==0xffe).any()
    f=[0,1]
    for i in range(2,100):f.append(f[-2]+f[-1])
    assert f[99]==218922995834555169026
    rows=iter(csv.reader((out/'fib.csv').open()))
    pages=0
    for n in range(100):
        for k in range(n+1):
            a,b,h,*terms=next(rows)
            first=max(0,k-4)
            assert (int(a),int(b),terms)==(n,k,list(map(str,f[first:k+1])))
            assert int(h,16)==functools.reduce(mix,map(int,str(f[k]).zfill(24)),k)
            if n in (0,1,2,10,24,46,47,99):
                src=raw('fib%d_%02d'%(n,k));pages+=1
                for i,v in enumerate(terms):
                    age=len(terms)-1-i
                    text_check(src,239,134+i*62,4,v,[0xfc6,0x6ed,0x9cf,0xace,0xace][age])
    assert next(rows,None) is None
    print('PASS Hello 0..18 real prefixes + pixels, Fibonacci 5050 windows, 100 targets, %d rendered pages'%pages)
def bars(a,src,i,swapped,last):
    n=len(a);p=704//n;xm=400-p*n//2+p//2
    span=max(1,max(map(abs,a)))
    for j,v in enumerate(a):
        c=0xfc6 if not last else (0xf75 if swapped else 0xfe7) if j in (i,i+1) else 0x6f9 if j>last else [0x8bf,0x69e][j%2]
        height=3+abs(v)*94//span if v else 2
        top=238-height if v>0 else 240 if v<0 else 238
        line=src[120:356,xm+p*j]
        assert np.all(line[top-120:top-120+height]==c) and np.count_nonzero(line==c)==height
        assert v==0 or all(line[118:120]==0x79b)
def arrays():
    cases=[list(map(int,t.replace(',',' ').split()))for t in (out/'arrays.txt').read_text().splitlines()]
    rows=csv.reader((out/'events.csv').open());next(rows)
    count=checked=centers=0;results=[]
    for test,start in enumerate(cases):
        a=start.copy();n=len(a);step=swaps=0
        def check(pair,left,right,swapped,last):
            nonlocal checked,centers
            case,k,h,*rest=next(rows)
            assert (int(case),int(k))==(test,step)
            assert [pair,left,right,int(swapped),last,swaps]+a==list(map(int,rest))
            assert int(h,16)==functools.reduce(mix,(v+64*i for i,v in enumerate(a)),swaps)
            if test<6:
                src=raw('sort%d_%03d'%(test,step))
                bars(a,src,pair,swapped,last);checked+=1;centers+=n
                for j,v in enumerate(start):
                    x=39+j%6*59;y=397+j//6*18
                    text_check(src,x,y,2,str(v),0xace)
                    text_check(src,x+371,y,2,str(a[j]),0xffe)
        check(32,0,0,0,n-1)
        for tail in reversed(range(1,n)):
            for j in range(tail):
                left,right=a[j:j+2];change=left>right
                if change:a[j],a[j+1]=right,left;swaps+=1
                step+=1;check(j,left,right,change,tail-(j+1==tail))
        assert a==sorted(start) and step==n*(n-1)//2
        count+=step;results.append(dict(case=test,input=start,result=a,comparisons=step,swaps=swaps))
    assert next(rows,None) is None and len(cases)==136
    (out/'sort.json').write_text(json.dumps(results,indent=1))
    print('PASS Sort %d cases %d events %d rendered states %d bar centres, baseline, colours and two arrays'%(len(cases),count,checked,centers))
def simulate(app,p,steps,pulse=()):
    rng=0x6d2b79f5^65537
    def random():
        nonlocal rng
        rng^=(rng<<13)&mask;rng^=rng>>17;rng^=(rng<<5)&mask
        return rng
    grid=np.zeros((48,96),np.int64);old=grid.copy()
    stars=[];drops=0;travel=0;respawn=0
    a,b,c=p
    turns=(np.arange(48)*5)%32
    for t in range(steps):
        h=0
        if app==3:
            grid[-1]=0
            for i in range(6):
                r=random()
                phase=(t*(1+i%2)+47*i)%128
                drift=(3*t+23*i)%128
                x0=4+16*i+min(drift,127-drift)//8+r%2
                peak=19+22*b+2*min(phase,127-phase)+r//16%32
                dist=np.abs(np.arange(96)-x0)
                shape=peak-np.maximum(dist-b//2,0)*(39-2*b)
                grid[-1]=np.maximum(grid[-1],np.where(dist<=12,np.clip(shape,0,255),0))
            q=np.roll(grid[1:],a,1)
            heat=(2*q+np.roll(q,-1,1)+np.roll(q,1,1))//4
            seeds=np.array([random() for _ in range(47)],dtype=np.int64)[:,None]
            pairs=(seeds<<turns)|(seeds>>(32-turns))
            noise=np.stack((pairs&3,(pairs>>16)&3),axis=-1).reshape(47,96)
            grid[:-1]=np.maximum(0,heat-(c+(np.arange(47)[:,None]&1))//2-noise)
            assert 0<=grid.min()<=grid.max()<=255
            h=functools.reduce(mix,map(int,(grid[:,::2]+65536*grid[:,1::2]).flat),0)
            stats=dict(total=int(grid.sum()),height=round(float((grid>=48).sum()/96),2),peak=int((48-np.nonzero(grid>=48)[0].min())),wind=a,max=int(grid.max()))
        elif app==4:
            if t%(64>>b)==0 or t+1 in pulse:
                r=random();y=7+(r>>8)%32;x=8+r%64+(r>>16)%16;drops+=1
                for i,j in itertools.product(range(-2,3),repeat=2):grid[y+j,x+i]=c*28*(9-i*i-j*j)
            u=(grid[1:-1,2:]+grid[1:-1,:-2]+grid[2:,1:-1]+grid[:-2,1:-1])//2-old[1:-1,1:-1]
            old[1:-1,1:-1]=np.clip(np.sign(u)*(np.abs(u)*(64//2**a-1)//(64//2**a)),-2047,2047)
            grid,old=old,grid
            assert not grid[[0,-1]].any() and not grid[:,[0,-1]].any() and abs(grid).max()<=2047
            h=functools.reduce(mix,map(int,grid[1:-1,1:-1].flat),0)
            stats=dict(drops=drops,peak=int(abs(grid).max()),energy=int((grid**2).sum()))
        else:
            def birth(first):
                r=random()
                return [r%1024*11 if first else 11263,(r>>10)%512*11,12+(r>>19)%64,112+(r>>25)]
            if t==0:stars=[birth(True) for _ in range(b)]
            light=0
            for i,(x,y,v,life) in enumerate(stars):
                dx=v*a//2;travel+=dx
                if x<dx or life==1:x,y,v,life=birth(False);respawn+=1
                else:x-=dx;y=(y+dx//4)%5632;life-=1
                stars[i]=[x,y,v,life]
                g=min(15,(v+min(life%32,31-life%32)*c)//8);light+=g
                assert 0<=g<=15 and 0<=x<11264 and 0<=y<5632
                h=mix(mix(h,x*65536+y),g*65536+life*256+v)
            stats=dict(count=len(stars),travel=travel,glow=light,respawn=respawn)
        yield h,rng,stats,grid if app!=5 else np.array(stars)
def expected(app,grid,p):
    if app==5:
        page=np.full((272,528),0x112,dtype=int)
        lut=np.array([int(v,16)for v in P('rtl/glow.hex').read_text().split()]).reshape(16,16,16)
        for x,y,v,life in grid:
            k=min(15,(v+min(life%32,31-life%32)*p[2])//8)
            u=x//22+3;w=y//22+3
            i=abs(np.arange(-10,11,2)-(x%22>=11));j=abs(np.arange(-10,11,2)-(y%22>=11))
            tile=lut[k,i,j[:,None]]
            view=page[w:w+11,u:u+11]
            view[tile!=0]=tile[tile!=0]
        return page[8:-8,8:-8]
    if app==4:
        gx=np.diff(grid,axis=1,prepend=grid[:,0:1])
        gy=np.diff(grid,axis=0,prepend=grid[0:1,:])
        grid=np.clip(80+(grid+4*gx+3*gy)//8,0,255)
    def expand(t):
        i,w=np.divmod(np.arange(t.shape[1]*16//3)*3,16)
        return (t[:,i]*(16-w)+t[:,np.minimum(t.shape[1]-1,i+1)]*w+8)//16
    l=expand(expand(grid).T).T
    ramp=np.array([int(v,16)for v in P('rtl/ramp.hex').read_text().split()])
    color=ramp[l+256*(app==4)]
    threshold=np.tile([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]],(64,128))
    def ch(x):return (x>>4)+((x&15)>threshold)
    return ch(color>>16)*256+ch((color>>8)&255)*16+ch(color&255)
def fields():
    rows=csv.reader((out/'fields.csv').open())
    names=['WIND','FUEL','COOLING','DAMPING','RAIN','POWER','SPEED','COUNT','SHIMMER']
    result=[]
    for key,group in itertools.groupby(rows,lambda r:tuple(map(int,r[:3]))):
        app,j,v=key;group=list(group);p=list(map(int,group[0][3:6]))
        assert len(group)==80
        for k,(h,rng,data,grid) in enumerate(simulate(app,p,80),1):
            t,h1,r1=group[k-1][-3:]
            assert (k,h,rng)==(int(t),int(h1,16),int(r1)),(key,t,h,h1,rng,r1)
        name='gen%d_%d_%d'%key
        field=raw(name)[88:344,144:656]
        want=expected(app,grid,p)
        assert np.array_equal(field,want),(name,(field!=want).sum(),np.argwhere(field!=want)[:4])
        data['rgb444']=len(np.unique(field))
        result.append(dict(id=name,parameter=names[(app-3)*3+j],value=p[j],values=p,state=h1,field_sha=hashlib.sha256(field.tobytes()).hexdigest(),metrics=data))
    assert len(result)==27
    for i in range(0,27,3):
        for k in ('state','field_sha'):assert len({r[k]for r in result[i:i+3]})==3
    (out/'reference.json').write_text(json.dumps(result,indent=2))
    print('PASS 27 parameter cases, 2160 states, 18 bilinear surfaces + 9 subpixel star fields, 27 distinct intra-sweep frame crops')
if __name__=='__main__':
    assert __debug__
    sequences();arrays();fields()
