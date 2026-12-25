"""Direct C temperature dumps; verify independent integer model and RTL colours."""
import numpy as np,csv,json
from pathlib import Path as P
from reference import simulate,expected,raw
from preview import rgb
from PIL import Image,ImageFont,ImageDraw
def data(rev):
    return np.memmap('out/heat%d.bin'%rev,dtype='<i2',mode='r',shape=(24,180,48,96))
def params(i):return [-1 if i==20 else 1 if i==21 else 0,i+1 if i<9 else 5,i-8 if 9<=i<20 else 6]
def count(a,h):
    on=a>=h
    return (on & ~np.roll(on,1,axis=1)).sum(axis=1)
ramp=np.loadtxt('rtl/ramp.hex',dtype=str)[:256]
r=np.array([int(t,16)for t in ramp])
brightness=0.2126*(r>>16)+0.7152*(r>>8&255)+0.0722*(r&255)
old=data(5);new=data(6)
def signals(d):
    rows=[]
    for i,g in enumerate(d):
        assert g.min()>=0 and g.max()<=255
        w=g[52:];bed=w[:,-1];mid=w[:,31]
        peaks=count(mid,90);low=count(w[:,41],55);high=count(mid,154)
        row=dict(param=params(i),mean=round(float(w.mean()),2),bed48=round(float((bed>=48).mean()),3),
            bedL=round(float(brightness[bed].mean()),2),white=round(float((bed>225).mean()),3),
            height=round(float((w>=48).sum()/(128*96)),3),bed_peaks=round(float(count(bed,55).mean()),2),near_peaks=round(float(count(w[:,43],55).mean()),2),lower_peaks=round(float(low.mean()),2),
            mid_peaks=round(float(peaks.mean()),2),hot_peaks=round(float(high.mean()),2),
            mid_ge3=int((peaks>=3).sum()),top20=round(float((w[:,:8]>=20).mean()),4))
        rows.append(row)
    return rows
def check():
    for i in range(23):
        for j,(_,__,___,grid) in enumerate(simulate(3,params(i),180)):
            assert np.array_equal(grid,new[i,j]),(i,j)
    assert not np.array_equal(new[22],new[23])
    print('PASS direct C vs independent reference, 4140 x 4608 cells; second seed differs')
    stats=signals(new);base=signals(old)
    for i in (0,2,4,8,9,19):print(i,stats[i])
    print('R5',base[4])
    out=dict(R5=base,R6=stats)
    with open('outputs/heights.csv','w',newline='')as f:
        writer=csv.writer(f);writer.writerow('revision case wind fuel cooling fromBed hot48 mean peak meanLight black0'.split())
        for rev,d in [(5,old),(6,new)]:
            for i,g in enumerate(d):
                for h in range(48):
                    a=g[52:,47-h,:];writer.writerow([rev,i,*params(i),h,*[round(float(x),5)for x in [(a>=48).mean(),a.mean(),a.max(axis=1).mean(),brightness[a].mean(),(a==0).mean()]]])
    assert stats[0]['bed_peaks']>=4 and stats[0]['near_peaks']>=3 and stats[0]['lower_peaks']>=2 and stats[4]['mid_ge3']>=60 and stats[8]['hot_peaks']>1.2
    assert stats[4]['top20']<.20
    for key in ['mean','bedL','height']:
        assert all(stats[i][key]<stats[i+1][key] for i in range(8))
    for key in ['mean','height']:
        assert all(stats[i][key]>stats[i+1][key] for i in range(9,19))
    for k in [0,4,8]:
        layers=np.split(new[k,52:],3,axis=1)
        for fn in [lambda a:(a>=48).mean(),lambda a:a.mean(),lambda a:brightness[a].mean(),lambda a:a.max(axis=2).mean()]:
            z=list(map(fn,layers))
            # At minimum fuel both upper bands have no cells at 48.
            assert (z[0]<z[1] or (k==0 and z[0]==z[1]==0)) and z[1]<z[2]
    # Remove horizontal advection only when measuring; the noise field is fixed.
    wind={}
    for i in [20,21]:
        w=params(i)[0];rows=[]
        for h in (3,8,16,24):
            a=new[4,52:,47-h].astype('i4');b=new[i,52:,47-h].astype('i4')
            best=min(range(-32,33),key=lambda off:np.mean((np.roll(a,off,1)-b)**2))
            assert best==w*h,(best,w,h)
            rows.append([h,best])
        wind[w]=rows
        assert abs(stats[i]['mean']/stats[4]['mean']-1)<.03
    out['wind_offset']=wind
    with open('outputs/peaks.csv','w',newline='')as f:
        writer=csv.writer(f);writer.writerow(['step','positions90','peak_temperature'])
        for j,g in enumerate(new[4,52:]):
            y=g[31];on=y>=90
            starts=np.where(on & ~np.roll(on,1))[0];pos=[]
            for x in starts:
                v=np.roll(y,-x);end=np.argmax(v<90)
                pos.append(int((x+np.argmax(v[:end]))%96))
            writer.writerow([j+53,' '.join(map(str,pos)),int(y.max())])
    P('outputs/heat6.json').write_text(json.dumps(out,indent=1))
    print('PASS 9 fuel, 11 cooling, 3 wind, range, lobes, layers and displacement',wind)
def render():
    frames=[]
    ft=ImageFont.truetype('C:/Windows/Fonts/consolab.ttf',21)
    for j in range(57,105):
        p='anim3_%03d'%j
        assert np.array_equal(expected(3,new[4,j-1],params(4)),raw(p)[88:344,144:656])
        a=Image.open('r5/outputs/viz/'+p+'.png').convert('RGB').crop((144,88,656,344))
        b=rgb('out/viz/'+p+'.gpu.raw').crop((144,88,656,344))
        im=Image.new('RGB',(1072,348),'#0c1322');d=ImageDraw.Draw(im)
        d.text((16,12),'R5   /   UNIFORM BED',font=ft,fill='#ccd6e5')
        d.text((544,12),'R6   /   SIX MOVING SOURCES',font=ft,fill='#ffd096')
        d.text((16,311),'WIND  0      FUEL  5      COOLING  6',font=ft,fill='#93bfc9')
        d.text((902,311),'STEP   %03d'%j,font=ft,fill='#93bfc9')
        im.paste(a,(16,45));im.paste(b,(544,45));frames.append(im)
    frames[23].save('outputs/fire6.png')
    frames[0].save('outputs/fire6.gif',save_all=True,append_images=frames[1:],duration=[30,30,40]*16,loop=0,disposal=2)
    assert Image.open('outputs/fire6.gif').n_frames==48
    print('PASS 48 matching RTL frames and GIF')
if __name__=='__main__':check();render()
