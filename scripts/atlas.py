"""Integer texture generator and projection tables for the R1 blitter."""
import math,random
from pathlib import Path
from math import sin,cos,pi,atan,tan
W,H,F=1024,576,136
rng=random.Random(0x248)
pal=[37,78,5,6,159,7,10,9,86,49,12,13,14,15,0,3]
T=[bytearray(W) for _ in range(H)]
def span(y,x,n,k):
    for i in range(n):T[y][(x+i)&1023]=k
def oval(x,y,w,h,k):
    for j in range(-h,h+1):
        dx=round(w*math.sqrt(1-(j/h)**2))
        span(y+j,x-dx,2*dx+1,k)
def wave(x,n):return sin(x*n*pi/512)
def marsh():
    for y in range(H):
        k=1 if y<113 else 2 if y<209 else 3 if y<263 else 4 if y<285 else 8 if y<303 else 2 if y<357 else 1 if y<411 else 10 if y<484 else 14
        span(y,0,W,k)
    for _ in range(70):span(rng.randrange(62,196),rng.randrange(W),rng.randrange(2,9),3)
    oval(32,244,19,19,6);oval(32,244,15,15,5)
    for x in range(0,1024,128):
        y=rng.randrange(186,253)
        for dx,w,h in [(-21,15,5),(-4,19,11),(14,15,8),(25,12,4)]:
            oval(x+dx,y,w,h,4)
        span(y+3,x-41,92,4);span(y+4,x-33,71,3);span(y+7,x-20,52,4)
    for x in range(W):
        r=round(267+8*wave(x,4)+9*wave(x,9)+2*wave(x,37))
        s=round(279+5*wave(x,5)+4*wave(x,11)+2*wave(x,57))
        for y in range(r,289):T[y][x]=8
        for y in range(s,290):T[y][x]=1
    for x in range(0,W,8):
        h=rng.randrange(5,18);base=290+rng.randrange(3)
        for j in range(h):span(base-j,x-((h-j)//3),1+2*((h-j)//3),10)
    for cx,h in [(78,43),(102,28),(248,53),(329,20),(475,49),(581,37),(707,43),(851,55),(935,28)]:
        for j in range(h):span(294-j,cx-(j//12),4,14)
        for i in range(6):
            x=cx+rng.randrange(-14,13);y=294-h+rng.randrange(-6,15)
            oval(x,y,10,9,10);oval(x,y-3,10,7,11);oval(x-3,y-7,6,3,12)
    for x in range(W):
        for j in range(5):T[292+j+round(2*wave(x,6))][x]=[11,11,12,10,14][j]
    for _ in range(360):
        x=rng.randrange(W);y=rng.randrange(299,411)
        span(y,x,rng.randrange(3,25),rng.choice([8,3,1,8]) if y<359 else 8)
    for _ in range(47):
        y=rng.randrange(300,368);span(y,rng.randrange(-10,66),rng.randrange(2,12),rng.choice([6,5]))
    for x in range(0,W,4):
        y=398+round(18*wave(x,5)+9*wave(x,7))
        for j in range(y,484):span(j,x,4,10)
        if rng.random()<.56:
            h=rng.randrange(15,58);dx=rng.choice([-1,1])
            for j in range(h):span(y+3-j,x+dx*(j//9),2,11)
            if rng.random()<.35:oval(x+dx*(h//9),y+4-h,2,6,15)
            for j in range(14):span(y+5-j,x-dx*(j//2),2,12)
    for i in range(90):
        x=rng.randrange(W);y=rng.randrange(418,514)
        for j in range(6):span(y-j,x+j,3,11);span(y-j,x-j,2,10)
def off(i,c):return round(atan((i-c)/F)*W/(2*pi))
u=[off(i,79.5) for i in range(160)]
v=[off(i,59.5) for i in range(120)]
def table(name,t,n=3):Path('rtl/'+name+'.hex').write_text(''.join(('%0*x\n'%(n,q&((1<<(4*n))-1))) for q in t))
def main():
    marsh()
    tex=bytes(a+16*b for row in T for a,b in zip(row[::2],row[1::2]))
    d={};keys=[]
    for pos in range(0,len(tex),32):
        b=tex[pos:pos+32];keys.append(d.setdefault(b,len(d)))
    print('raw',len(tex),'distinct',len(d),'dict',32*len(d),'indices',len(keys),'max angle offsets',max(u),max(v))
    Path('generated/ring.bin').write_bytes(tex)
    table('pano_u',u);table('pano_v',v);table('pano_pal',pal,2)
    def arr(name,a):return 'static const short '+name+'[]={'+','.join(map(str,a))+'};\n'
    Path('app/game/angles.h').write_text(arr('slope',[round(2*F*tan(i*2*pi/W)) for i in range(128)])+
        arr('circle',[round(9*sin(i*2*pi/W)) for i in range(257)]))
    from PIL import Image
    rgb=[tuple(int(k,16)*17 for k in s) for s in Path('rtl/palette.hex').read_text().split()]
    def render(a,b):
        cy=288-min(170,max(-170,b))
        assert 0<=cy+min(v) and cy+max(v)<H
        return bytes(pal[T[cy+j][(a+i)%W]] for j in v for i in u)
    assert u==[-a for a in u[::-1]] and v==[-a for a in v[::-1]]
    for i in range(-170,171):assert 0<=288-i+min(v)<=288-i+max(v)<H
    for i in range(1024):assert all(0<=((i+j)&1023)<1024 for j in u)
    angles=[0,45,90,179,180,181,270,359,360]
    out=Path('outputs/A');out.mkdir(parents=True,exist_ok=True)
    sheet=Image.new('RGB',(160*len(angles),360))
    for k,p in enumerate([170,0,-170]):
        for n,deg in enumerate(angles):
            a=round(W*deg/360);r=render(a,p)
            assert render(a-10240,p)==r==render(a+10240,p)
            assert r==render(a,p*9)
            im=Image.new('RGB',(160,120));im.putdata([rgb[c] for c in r])
            im.save(out/('a%03dp%d.png'%(deg,p)));sheet.paste(im,(160*n,k*120))
    sheet.save(out/'contact.png')
    print('PASS 27 poses, +/-10 turns, seam, clamp, Y extent, inverse symmetry, FOV',*[math.degrees(2*atan(i/F)) for i in (80,60)])
if __name__=='__main__':main()
