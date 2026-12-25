"""Compile indexed FPGA tiles. No external pictures or runtime file dependencies."""
from pathlib import Path as P
import math,struct,hashlib,json
def sha(b):return hashlib.sha256(b).hexdigest()
def src(s):return bytes.fromhex(P('rtl/'+s+'.hex').read_text())
tiles=src('sprites')+src('desktop')
frames=[];atlas=bytearray();sources={}
def crop(id,w,h):
 return [[tiles[(id+x//16+y//16*((w+15)//16))*256+y%16*16+x%16] for x in range(w)] for y in range(h)]
def epx(a):
 h,w=len(a),len(a[0])
 r=[[255]*(2*w)for _ in range(h*2)]
 for y,row in enumerate(a):
  for x,c in enumerate(row):
   n,s,l,b=a[max(y-1,0)][x],a[min(y+1,h-1)][x],row[max(x-1,0)],row[min(x+1,w-1)]
   for j,u in enumerate((n,s)):
    for i,v in enumerate((l,b)):
     r[2*y+j][2*x+i]=u if u==v and n!=s and l!=b else c
 return r
def pad(a,w=64):
 return [row+[255]*(w-len(row)) for row in a]
def spot(a,x,y,c,w=1,h=1):
 for yy in range(y,y+h):
  for xx in range(x,x+w):
   if 0<=xx<len(a[0]) and 0<=yy<len(a):a[yy][xx]=c
def commit(a,id,w,h,label,pivot,detail=None):
 raw=bytes(sum(crop(id,w,h),[]));b=bytes(sum(pad(a),[]))
 assert len(a)<=128 and len(b)==64*len(a)
 off=len(atlas)
 frames.append(dict(frame=len(frames),source=id,old=[w,h],original=sha(raw),name=label,width=len(a[0]),height=len(a),pitch=64,bytes=len(b),address=hex(0x80a00000+off),sha256=sha(b),anchor=pivot,detail=detail))
 atlas.extend(b+bytes([255])*(8192-len(b)))
# Flight. Articulate the leading edge and tips separately, keep the chest fixed.
for i,lift in enumerate([0,4,10,17,23,16,8,2,12,0]):
 id=1 if i in (3,4,5) else 2 if i==9 else 0
 a=epx(epx(crop(id,16,16)))
 if i!=9:
  b=[[255]*64 for _ in range(64)]
  for y in range(64):
   for x in range(64):
    # Compress only the outer wing relative to its hinge.
    yy=y
    if y<24 and x<36:yy=23-((23-y)*(24-lift)//24)
    elif y>=36 and 20<=x<40:yy=36+(y-36)*lift//23
    if a[y][x]!=255:b[yy][x]=a[y][x]
  a=b
  if i==8:
   for y in range(17,25):
    for x in range(8+(24-y)*2,34):
     a[y][x]=0 if y in (17,24) or x==8+(24-y)*2 else 6 if y>20 else 7
  for y in range(64):
   for x in range(64):
    if a[y][x]==6 and (x+2*y)%14 in (1,2) and y>29:a[y][x]=159
    if a[y][x]==11 and y>32:a[y][x]=21
  spot(a,45,22,0,5,5);spot(a,46,22,7,2,2)
  spot(a,51,31,10,8,1);spot(a,53,33,2,2)
  for k in range(3):spot(a,20+k*4,29+k%2,159,3)
  for k in range(3):
   y=19-(20-k*3)*(24-lift)//26+4 if lift<12 else 37+(16-k*3)*lift//23
   for x in range(24+k*2,28+k*2):
    if a[y][x] in (6,7):a[y][x]=5 if k==0 else 159
 commit(a,id,16,16,'wing' if i<8 else 'glide' if i==8 else 'fall',[32,32])
# Original muzzle flash is replaced by emitter sprites so the barrel stays registered.
for i in range(23):
 id=9+4*(0 if i==1 else i)
 a=epx(crop(id,32,20))
 for y,row in enumerate(a):
  for x,c in enumerate(row):
   if c==255:continue
   if y and a[y-1][x]==255 and c in (0,36,37,69,73,109):a[y][x]=145
   elif x and row[x-1]==255 and c in (1,2,68,69):a[y][x]=133
 if i in (0,1,2,22):
  spot(a,12,3,0,1,6);spot(a,13,4,141,1,4);spot(a,14,7,0,5)
  spot(a,18,7,177,3);spot(a,22,9,141,2)
  for k in range(8):
   spot(a,22+k*3,12+k*2,173 if k%2 else 145,2)
   spot(a,21+k*3,14+k*2,37,2)
  spot(a,37,23,9,2);spot(a,42,29,141,3)
  if i==1:spot(a,27,18,0,7,2);spot(a,30,17,177,3)
 commit(a,id,32,20,'AK '+('idle' if not i else 'bolt' if i==1 else 'reload %02d'%(i-2)),[13,3] if i<2 else [32,39],{'eject':[34,18]} if i<2 else None)
for i,(pose,ex,dy,mood) in enumerate([(0,18,0,'enter'),(0,18,-2,'look'),(1,24,0,'surprise'),(1,24,1,'stats'),(2,26,0,'cheer'),(2,26,-3,'wave'),(2,26,2,'laugh'),(1,24,3,'loss')]):
 id=101+6*pose
 a=epx(crop(id,24,48))
 b=[[255]*48 for _ in range(96)]
 for y in range(96):
  for x in range(48):
   if a[y][x]==255:continue
   Y=max(0,y+(dy*max(0,38-y)//38 if pose!=2 or x>15 else dy*max(0,30-y)//24))
   X=x+(dy*(28-y)//19 if pose==2 and x<16 and y<28 else 0)
   if X>=0:b[Y][X]=a[y][x]
 a=b
 y=[9,6,6,8,8,6,9,9][i];x=ex-3
 spot(a,x-1,y-1,1,9,7);spot(a,x,y,213,8,6)
 spot(a,x,y,173,1,5);spot(a,x+2,y,250,5);spot(a,x-1,y+3,213,2,2)
 for u in (0,4):
  spot(a,x+u,y+1,36,3,2 if mood in ('surprise','enter') else 1)
  if mood not in ('laugh','loss'):spot(a,x+u+1,y+1+(mood=='stats'),7)
 spot(a,x+1,y+4,1,4,1 if mood!='surprise' else 2)
 if i in (4,5,6):spot(a,x+2,y+4,7,3)
 if mood=='loss':spot(a,x+2,y+3,2,2);spot(a,x,y+2,6,1,2)
 for j in range(4):
  for u in range(20,34):
   if a[39+j][u]!=255:a[39+j][u]=36 if j==2 else 109 if u in (23,24,29) else a[39+j][u]
 commit(a,id,24,48,mood,[24,95],[x,y])
for i in range(4):
 a=epx(epx(crop(127+i,16,16)))
 for y,row in enumerate(a):
  for x,c in enumerate(row):
   if c not in (0,255) and y and a[y-1][x]==0:a[y][x]=7
 commit(a,127+i,16,16,'S4 '+str(i+1),[32,32])
for i in range(2):
 a=epx(crop(119+2*i,20,16))
 commit(a,119+2*i,20,16,'flock'+str(i),[20,16])
P('generated/atlas.bin').write_bytes(atlas)
P('generated/atlas.json').write_text(json.dumps(frames,indent=1))
pcm=b''.join(src('music%d'%i)for i in range(5))
assert len(pcm)==163840
n=0x48f60//2;m=0x65f4//2
P('generated/score.bin').write_bytes(pcm[:n]+bytes((-n)%256)+pcm[n:n+m]+bytes((-m)%256))
print(len(atlas),len(frames),n,m,hex(n+(-n)%256))
for k in (32,16,8,4):
 s=set(bytes(atlas[p:p+k]) for p in range(0,len(atlas),k))
 print(k,len(s),len(s)*k+len(atlas)//k*2)
# Per-column and per-line lookup use the same 136-pixel focal length at 5x.
for w,nm in [(800,'az'),(600,'el')]:
 P('rtl/'+nm+'.hex').write_text(''.join('%04x\n'%(round(4096*math.atan((i-(w-1)/2)/680)/(2*math.pi))&4095) for i in range(w)))
