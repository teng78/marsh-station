"""Compare native command raster, 1:5 preview and actual NexysView output."""
from pathlib import Path as P
from PIL import Image
import numpy as np,sys,struct,json,binascii,itertools,subprocess,collections
from preview import rgb
def decode(f):
    xy=wh=ink=env=0
    for a,d in struct.iter_unpack('<II',f.read_bytes()):
        if a==4:xy=d
        if a==8:wh=d
        if a==12:ink=d
        if a==52:env=d
        if a==56:
            yield d,xy,wh,ink,env
def pack(data,page,led,meta=None,seq=0,cursor=0):
    b=bytearray(struct.pack('<BBHHBBIHBB',page,16,cursor,led,seq,56 if meta is not None else 40,0,0,192,72))
    for c,g in itertools.groupby(data):
        n=len(list(g))
        while n:b.extend([min(n,255),c]);n-=min(n,255)
    b.append(0)
    if meta is not None:b+=meta
    return (b'NXV1' if meta is None else b'NXV2')+b+struct.pack('>H',binascii.crc_hqx(b,65535))
def pixels(im):
    a=np.asarray(im.convert('RGB'))//17
    return (a[:,:,0].astype('u2')<<8)+(a[:,:,1].astype('u2')<<4)+a[:,:,2]
def sample(a):
    x=a[2::5,2::5]
    return (((x>>9)<<5)|((x>>5&7)<<2)|(x>>2&3)).astype('u1').tobytes()
def render(p):
    return Image.fromarray(np.stack([((p>>n)&15)*17 for n in (8,4,0)],axis=2).astype('uint8'))
def cells(pkt):
    text=b''.join(bytes([v])*n for n,v in zip(pkt[20:-3:2],pkt[21:-3:2]))
    assert len(text)==2400
    a=np.zeros((600,800),'u2')
    font=np.loadtxt('rtl/display_font.hex',dtype=str)
    v=np.array([int(z,16)for z in font[2048:]],dtype=np.uint8).reshape(128,16)
    b=v[np.frombuffer(text,'u1').reshape(30,80)&127]
    pix=np.unpackbits(b[:,:,:,None],axis=3)
    cur=struct.unpack_from('<H',pkt,6)[0]
    if cur&32768 and (cur>>7&31)<30 and (cur&127)<80:pix[cur>>7&31,cur&127,13:15]=1
    pix[:,:,:,7]=0;pix[:,:,15,:]=0
    a[60:540,80:720]=pix.transpose(0,2,1,3).reshape(480,640).astype('u2')*0xbfc
    return a,[text[i:i+80].decode('ascii').replace('\0',' ').rstrip()for i in range(0,2400,80)]
def cases():
    for t in 'intro desk mouse open'.split():
        for i in range(5 if t=='intro' else 4):yield '桌面',t+('%03d'%i),0,0x340+(0 if t=='intro' else i)
    for n in 'ready000 play000 freeze000 wave000 last000 shot000 reload002 stress000'.split()+[s+'%03d'%i for i in range(4)for s in ('acc','aim')]+['auto%03d'%i for i in [0,3,8,17,22,33,57,88,109]]:
        yield '游戏',n,1,0x1000 if n.startswith(('ready','acc')) else 0x1220 if 'freeze' in n else 0x1320 if 'wave' in n else 0x1120
    for n in ['win','loss']:
        for i in [19,20,32,48,56,64,72,88,125,204]:yield '结算',n+'%03d'%i,1,0x147e if n=='win' else 0x1520
    yield '结算','negative000',1,0x1520
    yield '诊断','fault000',1,0x1000
    for t,k in [('menu',7),('idle',6),('hover',7),('wipe',6)]:
        for i in range(int(t=='wipe'),k):yield '实验首页',t+str(i),0,0x600+i
    for n in ['short','punct','maxedit','edit0','edit1']+[p.stem for p in sorted(P('r5/out/viz').glob('err*.gpu'))]:
        yield '编辑',n,0,0x670+16*int(n.startswith(('err1','edit1')))+8*int(n.startswith(('err','punct')))
    for n in ['sort0_000','sort0_001','sort0_017','sort0_028','sort4_000','sort4_001','sort4_496']:yield '排序',n,0,0x610
    for i in [0,1,10,24,99]:
        for j in sorted({0,i//2,i}):yield '递推','fib%d_%02d'%(i,j),0,0x620
    for i in range(19):yield '逐字','hello%02d'%i,0,0x630
    for k in range(3,6):
        yield '参数','pause%d'%k,0,0x611+16*k
        for j in range(3):
            for i in range(3):yield '参数','gen%d_%d_%d'%(k,j,i),0,0x610+16*k
def labels(path):
    runs=[]
    for op,xy,wh,v,env in decode(path):
        if op%4!=1:continue
        h=wh>>16&1023;w=wh&1023;z=h//7
        c=(wh>>26)*64+(wh>>10&63)
        x,y=struct.unpack('<hh',struct.pack('<I',xy))
        n=w//(z*6)
        assert n in range(1,5) and h==7*z and w==n*6*z
        s=struct.pack('<I',v)[:n].decode('ascii')
        runs.append([x,y,w,h,z,'%03x'%c,s])
    return runs
def do(post):
    base=P('outputs')/('after' if post else 'before')
    base.mkdir(parents=True,exist_ok=True)
    exe=(P('viewer' if post else 'r5/viewer')/'NexysView.exe').resolve()
    records=[]
    for kind,name,page,led in cases():
        f=next((p for p in [(P(dir)/(name+'.gpu')) for dir in (('out/viz','out/reference') if post else ('out/pre','r5/out/viz'))] if p.exists()),None)
        assert f,name
        raw=P(str(f)+'.raw')
        img=rgb(raw) if raw.exists() else Image.open('r5/outputs/viz/'+name+'.png')
        img.save(base/(name+'.native.png'))
        v=pixels(img)
        side=P(str(f)+'.meta').read_bytes() if post else None
        pkt=pack(sample(v),page,led,side)
        (base/(name+'.pkt')).write_bytes(pkt)
        records.append(dict(group=kind,id=name,bytes=len(pkt),runs=labels(f)))
    for name in ['1C','1results','1cpu','1bench','mounted','note','pipe','discard','list','history','error','stat','df','help','guard','failed','longline']:
        if name in ('guard','failed','longline'):
            title={'guard':'LAB12   /   LAB GUARD / GPU FAILURE','failed':'FAIL STACK   -999  +999   0.1%  00:59   Il1O0B8','longline':'s2> echo '+('0123456789'*15)}[name]
            wire=pack((b' '*160+title.encode()).ljust(2400),2 if name=='longline' else 3,0x6ff)
        else:
            p=P('r5/out/r5d/test3')/(name+'.pkt')
            if not p.exists():p=P('r5/out/r5b/commands1')/(name+'.pkt')
            wire=p.read_bytes()
        (base/(name+'.pkt')).write_bytes(wire)
        a,lines=cells(wire);render(a).save(base/(name+'.native.png'))
        records.append(dict(group='Shell' if wire[4]==2 else 'Tests' if name in ('1C','1results') else '诊断' if name in ('guard','failed') else 'System',id=name,bytes=len(wire),cells=lines))
    for op in ['--decode','--assist']:
        subprocess.run([str(exe),op,str(base)],check=True,timeout=170,creationflags=0x8000000)
    for r in records:
        n=r['id']
        ref=pixels(Image.open(base/(n+'.native.png')))
        got=pixels(Image.open(base/(n+'.ui.png')))
        raw=pixels(Image.open(base/(n+'.png')))
        area=np.zeros_like(ref,bool)
        if 'cells'in r:area[:]=1
        for x,y,w,h,*_ in r.get('runs',[]):area[max(0,y):y+h,max(0,x):x+w]=1
        r.update(raw_diff=int(((ref!=raw)&area).sum()),ui_diff=int(((ref!=got)&area).sum()),area=int(area.sum()))
    (base/'pages.json').write_text(json.dumps(records,ensure_ascii=False,indent=1),encoding='utf8')
    print(len(records),'raw',sum(r['raw_diff']!=0 for r in records),'enhanced',sum(r['ui_diff']!=0 for r in records),collections.Counter(r['group'] for r in records if r['ui_diff']))
    if post:print('mismatch',[(r['id'],r['ui_diff'])for r in records if r['ui_diff']][:30])
if __name__=='__main__':do('after' in sys.argv)
