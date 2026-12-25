from pathlib import Path as P
from PIL import Image,ImageDraw,ImageFont
import json,hashlib,csv
import numpy as np
from preview import rgb
root=P('outputs');folder=root/'native'
def font(size):
 for p in ('C:/Windows/Fonts/consolab.ttf','/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf'):
    if P(p).exists():return ImageFont.truetype(p,size)
 return ImageFont.load_default()
bold=font(21);normal=font(16)
def frame(key):return Image.open(folder/(key+'.png')).convert('RGB')
def seq(n,*a):return [n+('%03d'%i) for i in a]
def sheet(name,title,keys,columns=3):
 rows=(len(keys)+columns-1)//columns;w=400
 im=Image.new('RGB',(columns*420+20,rows*350+80),'#0d1727');d=ImageDraw.Draw(im)
 d.text((20,20),title,font=bold,fill='#fec982')
 for i,k in enumerate(keys):
    x=20+i%columns*420;y=62+i//columns*350
    im.paste(frame(k).resize((400,300),Image.Resampling.NEAREST),(x,y))
    d.text((x+1,y+307),k.upper(),font=normal,fill='#87e9d1')
 im.save(root/(name+'.png'))
def identity():
 frames=json.loads(P('generated/atlas.json').read_text());atlas=P('generated/atlas.bin').read_bytes()
 tiles=bytes.fromhex(''.join(P('rtl/'+p+'.hex').read_text() for p in ['sprites','desktop']))
 pal=[int(s,16) for s in P('rtl/palette.hex').read_text().split()]
 for a,b in [(0,10),(10,33),(33,41),(41,47)]:
    im=Image.new('RGB',(1320,80+((b-a+2)//3)*244),'#0d1727');d=ImageDraw.Draw(im)
    d.text((16,20),'R1     /     R2      TILE COMPARISON      +      ALPHA 255',font=bold,fill='#fec982')
    for j,t in enumerate(frames[a:b]):
        x=20+440*(j%3);y=64+244*(j//3);w,h=t['old'];id=t['source'];k=t['frame']
        old=bytes(tiles[(id+(w+15)//16*(v//16)+u//16)*256+16*(v%16)+u%16] for v in range(h) for u in range(w))
        new=atlas[k*8192:k*8192+t['bytes']]
        assert hashlib.sha256(old).hexdigest()==t['original'] and hashlib.sha256(new).hexdigest()==t['sha256']
        for n,data,width,height,pitch in [(0,old,w,h,w),(1,new,t['width'],t['height'],64)]:
            z=min(184//width,190//height)
            def pixel(u,v):
                idx=data[v*pitch+u]
                return tuple(17*(pal[idx]>>i&15)for i in (8,4,0)) if idx!=255 else (36,54,78)
            tile=Image.new('RGB',(width,height))
            tile.putdata([pixel(u,v) for v in range(height) for u in range(width)])
            im.paste(tile.resize((width*z,height*z),Image.Resampling.NEAREST),(x+201*n+(195-width*z)//2,y+(198-height*z)//2))
        d.text((x+9,y+201),'%02d   %-13s  %dx%d   /   %dx%d'%(k,t['name'],w,h,t['width'],t['height']),font=normal,fill='#87e9d1')
    im.save(root/('tiles%02d.png'%a))
def validate():
 def rgb444(key):
    a=np.asarray(frame(key)).astype(np.int32)//17
    return a[:,:,0]*256+a[:,:,1]*16+a[:,:,2]
 p=rgb444('test000')
 y,x=np.indices((600,800))
 ref=np.where(x<200,((x^y)&1)*4095,np.where(x<400,np.where(((x&15)==3)|((y&15)==4),249,292),
     np.where(x<600,((x>>4)&15)*256+((y>>4)&15)*16+((x^y)&1)*8+(y&1)*4+((x^y)&2)*1+1,(x*13+y*337+(x^y))&4095)))
 # y[0] goes in bit 2, x[1] xor y[1] in bit 1.
 outside=(x<204)|(x>=312)|(y<15)|(y>=29)
 assert np.all(p[outside]==ref[outside])
 print('PASS checker gradient 1px and hash',int(np.sum(outside)),'pixels. Additional text pixels',np.sum(~outside & (p!=ref)))
 p1=rgb444('test001')
 t=np.frombuffer(P('generated/atlas.bin').read_bytes()[:4096],dtype='u1').reshape(64,64)
 pal=np.array([int(s,16) for s in P('rtl/palette.hex').read_text().split()])
 expected=p.copy()
 for ox,oy,w,flip in [(-19,-43,86,0),(775,563,86,1),(231,202,128,0),(441,202,128,1)]:
    ax,ay=(x-ox)*(16384//w)//256,(y-oy)*(16384//w)//256
    m=(x>=ox)&(x<ox+w)&(y>=oy)&(y<oy+w)
    k=t[ay[m],63-ax[m] if flip else ax[m]];expected[m]=np.where(k==255,expected[m],pal[k])
 expected[~outside]=ref[~outside]
 assert np.array_equal(p1,expected)
 print('PASS all 480000 reference pixels incl transparent edges, mirrored sprite, two scales and four-sided clipping')
 for a,b in [('yaw000','yaw360'),('freeze000','freeze010'),('clear000','clear001')]:
    assert np.array_equal(rgb444(a),rgb444(b));print('PASS match',a,b)
 for tag,count in [('win',205),('loss',205),('auto',121),('gold',40),('overlap',40),('armor',40),('reload',21)]:
    f=sorted(folder.glob(tag+'*.png'));assert len(f)==count and all(k.name==tag+'%03d.png'%j for j,k in enumerate(f))
    print(tag,len(f),'unique',len({hashlib.sha256(k.read_bytes()).hexdigest() for k in f}))
 for j in range(4):assert not np.array_equal(rgb444('layer%03d'%j),rgb444('play000'))
 print('PASS four layer masks and steady desk movement')
 metrics={P(r[0]).stem:list(map(int,r[1:])) for r in csv.reader((root/'raster.csv').open())}
 for tag in ('desk','win','loss','auto','reload','stress','overlap','armor','gold','freeze','mouse'):
    rows=[v for k,v in metrics.items()if k.startswith(tag)]
    assert all(r[2]==960000 and r[0]<=256 and r[3]<1650000 for r in rows)
    print(tag,'list_max,texture_B_max,frame_B,model_max_cycles',list(map(max,zip(*rows))))
 print('PASS native pages',len(metrics))
if __name__=='__main__':
 validate();identity()
 sheet('A','A   /   RGB444     SINGLE PIXEL     SCALE + MIRROR',seq('test',0,1),2)
 sheet('C','C   /   MARSH STATION     ENTRANCE   /   FOCUS   /   RETURN',seq('intro',*range(5))+seq('desk',*range(4))+seq('mouse',*range(4))+['open002','return000'])
 sheet('D','D   /   VIEWPORT     FULL TURN   +   TARGET TYPES',seq('yaw',0,90,180,270,359,360)+seq('pitch',0,1,2)+seq('type',0,1,2,3,4)+['edge003','edge005','edge009','edge010'])
 sheet('particles','D   /   FIRE   +   FEATHERS   +   BRASS   +   SMOKE',seq('auto',0,1,2,14,30,41,71,87,118)+seq('armor',0,4,7)+seq('gold',2,7,13)+['overlap002','stress000','clear000'])
 sheet('E','E   /   LAST SHOT    TO    CURTAIN CALL', ['last000']+seq('win',0,9,23,42,62,82,99,120,144,168,204)+seq('loss',0,34,64,88,120,204))
