"""Offline board stream analysis. VGA counters are independent of USB packet spacing."""
from pathlib import Path as P
import binascii,struct,json,csv,sys
from PIL import Image,ImageDraw,ImageFont
import numpy as np
directory=P(sys.argv[1])
def inspect_packet(p):
 b=p.read_bytes();assert b[:4]==b'NXV1' and b[-3]==0
 assert binascii.crc_hqx(b[4:-2],65535)==int.from_bytes(b[-2:],'big')
 raw=b''.join(bytes([v])*n for n,v in zip(b[20:-3:2],b[21:-3:2]))
 assert len(raw)==(19200 if b[4]<2 else 2400)
 return raw
def preview(p):
 q=np.frombuffer(inspect_packet(p),'u1').reshape(120,160).astype('uint16')
 return Image.fromarray(np.stack([np.rint((q>>5)*15/7)*17,np.rint(((q>>2)&7)*15/7)*17,(q&3)*85],axis=2).astype('uint8'))
def montage(f,pairs):
 im=Image.new('RGB',(1050,42+304*((len(pairs)+2)//3)),'#0d1727');d=ImageDraw.Draw(im)
 font=ImageFont.truetype('C:/Windows/Fonts/consolab.ttf',17)
 d.text((16,8),'R2   /   USB 160 x 120   /   PHYSICAL BOARD   /   '+f.upper(),font=font,fill='#ffda86')
 for i,(title,p) in enumerate(pairs):
    x=16+348*(i%3);y=44+304*(i//3)
    im.paste(preview(p).resize((320,240),Image.Resampling.NEAREST),(x,y))
    d.text((x,y+250),title,font=font,fill='#83dfcf')
 im.save('outputs/hw_'+f+'.png')
def intervals(rows):
    # First-to-last counter readings inside each phase. Never estimate VGA rate with UART arrivals.
    for phase,choose in [('action',lambda r:r['led']>>8 in (17,19)),('win',lambda r:r['led']>>8==20),
                         ('loss',lambda r:r['led']>>8==21)]:
        active=[r for r in rows if choose(r)]
        q=[r for r in active if 'flips' in r]
        if len(q)<2:continue
        v=(q[-1]['vga']-q[0]['vga'])%65536
        f=(q[-1]['flips']-q[0]['flips'])%65536
        if not v:continue
        hz=40e6/(1056*628)
        local=[]
        for i,a in enumerate(q):
            for j in range(i+1,len(q)):
                dv=(q[j]['vga']-a['vga'])%65536
                if dv>=61:
                    local.append(hz*((q[j]['flips']-a['flips'])%65536)/dv)
                    break
        yield dict(phase=phase,vblank=v,flips=f,mean=round(hz*f/v,3),min_61plus=round(min(local),3) if local else '',
                   intervals=len(local),max_audio_bytes=max(r.get('bytes_read',0) for r in active) if phase!='action' else 0)
def analyze(p):
 rows=json.loads(p.read_text())
 assert all(not r['status']&192 and not r['under'] if 'under' in r else not r['status']&192 for r in rows)
 q=[r for r in rows if 'vga' in r]
 counter=lambda k,a,b:(b[k]-a[k])%65536
 v,f=[sum(counter(k,a,b) for a,b in zip(q,q[1:])) for k in ('vga','flips')]
 rate=40e6/(1056*628)
 track=[r for r in rows if r['led']>>8 in (20,21) and r.get('high',0)]
 low=[r['low'] for r in track]
 tag=p.parent.parent.name+'/'+p.parent.name
 data=dict(run=tag,usb_frames=len(rows),vblank=v,flips=f,fps=round(rate*f/v,3),
     worst=max(r.get('worst',0) for r in rows),max_cycles=max(r.get('peak',0) for r in rows),
     dma_bytes=max((r['bytes_read'] for r in track),default=0),fifo_min=min(low,default=0),
     fifo_max=max((r['high'] for r in track),default=0),crc=rows[-1]['crc_errors'],
     sound_starve=max(r.get('under',0) for r in rows),reads=rows[-1]['reads'])
 phases.extend(dict(run=tag,**z) for z in intervals(rows))
 print(tag,data)
 frames=sorted(p.parent.glob('*.pkt'))
 if len(frames)==len(rows) and v>0:
    for r,b in zip(rows,frames):
       inspect_packet(b)
       assert struct.unpack_from('<H',b.read_bytes(),8)[0]==r['led']
    idx=[round(i*(len(rows)-1)/11)for i in range(12)]
    if p.parent.name in ('win','loss'):
       end=next((r['ms'] for r in rows if r['led']>>8 in (20,21)),rows[-1]['ms'])
       idx=[min(range(len(rows)),key=lambda j:abs(rows[j]['ms']-end-dt))for dt in [-300,0,220,780,1340,1960,2530,3180,3970,4690,5750,6930]]
    montage(tag.replace('/','_'),[('%.2fs   LED %04X'%(rows[i]['ms']/1000,rows[i]['led']),frames[i])for i in idx])
 return data
data=[];phases=[]
for p in sorted(directory.glob('*/*/stream.json')):
 if (p.parent/'metrics.json').exists() and not (p.parent.parent/'earlier_failure').exists():data.append(analyze(p))
if data:
 with open('outputs/board.csv','w',newline='')as f:
    w=csv.DictWriter(f,data[0].keys());w.writeheader();w.writerows(data)
if phases:
 with open('outputs/intervals.csv','w',newline='')as f:
    w=csv.DictWriter(f,phases[0].keys());w.writeheader();w.writerows(phases)
for test in sorted(directory.glob('test[0-9]*')):
 files=[(k,test/(k+'.pkt')) for k in ['desktop','right','down','left','1fromC','1fromCPU','1fromShell','1ready','1play','1fire','1pause','end']]
 if all(p.exists() for k,p in files):montage(test.name,files)
for test in sorted(directory.glob('pose*')):
 files=[(k,test/(k+'.pkt'))for k in ['yaw000','yaw045','yaw090','yaw180','yaw270','yaw359','yaw360','sky','ground']]
 if all(p.exists()for k,p in files):montage(test.name,files)
