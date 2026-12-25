"""Synthetic VBlank/ideal memory harness input, no hardware or serial access."""
from pathlib import Path as P
import struct
def make():
    d=P('out/rv');d.mkdir(exist_ok=True);P('outputs/rv').mkdir(exist_ok=True)
    raw=P('boot/image.bin').read_bytes()
    for i,name in enumerate(['code','data']):
        off,addr,n=struct.unpack_from('<3I',raw,32+32*i)
        v=P('out/app/'+name+'.bin').read_bytes()
        assert v==raw[off:off+len(v)] and n-len(v)<16
    for i in range(6):
        s=chr(49+i)
        if i==0:s+=P('outputs/arrays.txt').read_text().splitlines()[4]+'\n+'
        if i==1:s+='99\n'
        events={10+j:ord(k) for j,k in enumerate(s)}
        first=max(events)+1
        if i==1:
            for t in range(first+620,first+1820,620):events[t]=ord('r')
        if i==2:
            for t in range(first+150,first+1820,150):events[t]=ord('r')
        end=first+1825
        if i>=3:
            events[end]=32
            for j,a in enumerate([131,129,131,129,131,32,ord('r'),32,ord('t')]):events[end+5+5*j]=a
        events[end+58]=27;events[end+160]=27
        (d/('key%d.in'%i)).write_text(''.join('%s %s 0 0\n'%q for q in events.items()))
    trials=[(0,"",1),(0,"-",2),(0,"3 -",2),(0,"3 2x",3),(0,"7,,2",4),(0,"5",5),(0,"1,"*32+"3",6),(0,"-1000 5",7),(0,"-999,"*31+"-9990",9),(1,"-1",8),(1,"100",8),(1,"1a",3),(1,"",1)]
    events={};expect=[];t=10
    for id,s,err in trials:
        for ch in (str(id+1)+'c'+s+'\n'):
            events[t]=ord(ch);t+=1
        expect.append([t,id,s[:159],err])
        events[t+1]=8;events[t+3]=27;t+=6
    for j in range(12):
        events[t]=ord(str(j%6+1));events[t+1]=27;t+=3
    events[t+110]=27
    (d/'invalid.in').write_text(''.join('%s %s 0 0\n'%q for q in events.items()))
    import json
    P('outputs/rv/rejections.json').write_text(json.dumps(expect))
    seq=[];x=220;y=130
    def click(t,u,v,k=1):
        nonlocal x,y
        dx=(u-x)//2;dy=(y-v)//2
        if abs(dx)>255 or abs(dy)>255:
            seq.append((t-1,dx//2,dy//2,0));dx-=dx//2;dy-=dy//2
        x,y=u,v;seq.append((t,dx,dy,k))
    def pad(t,n):click(t,120+184*(n%4),328+56*(n//4))
    for i in range(6):
        t=10+i*360
        click(t,140,118+62*i)
        if i<2:
            pad(t+4,7);pad(t+7,15)
            for j,k in enumerate(['3,-2,0,3','24'][i]):pad(t+12+4*j,'789b456c123,-0tr'.index(k))
            pad(t+55,15)
        click(t+58,110,566)
        if i<3:click(t+63,350,202)
        else:
            for j in range(3):click(t+62+4*j,730,384+46*j)
        click(t+78,110,566)
        click(t+246,300,566)
        if i<2:click(t+254,488,566)
        if i>=3:click(t+255,488,566)
        click(t+260,410,338,2)
    click(2171,0,0,2)
    (d/'mouse.in').write_text(''.join('%d %d %d %d\n'%p for p in seq))
if __name__=='__main__':make()
