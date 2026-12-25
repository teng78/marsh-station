import sys,struct,time,operator,functools
from serial_port import connect,root
folder=root/'outputs/bench'
folder.mkdir(exist_ok=True,parents=True)
stop=root/'out/stop'
t0=time.monotonic()
buf=b''
v=[]
bad=0
count=0
with connect() as dev,(folder/(sys.argv[1]+'.csv')).open('x') as f:
 f.write('seconds,id,flags,xy,nz,fxy,bxy,bzf,now,button,snapshot\n')
 last=0
 while not stop.exists() and time.monotonic()-t0<float(sys.argv[2]):
  buf+=dev.read(1600)
  while len(buf)>=8:
   if buf[:2]!=b'R5':buf=buf[1:];continue
   if functools.reduce(operator.xor,buf[2:8]) or not 192<=buf[2]<=201:bad+=1;buf=buf[1:];continue
   tag=buf[2]-192
   if not tag:v=[]
   if tag==len(v):v.append(struct.unpack_from('<I',buf,3)[0])
   buf=buf[8:]
   if tag==9 and len(v)==10:
    count+=1
    t=time.monotonic()-t0
    s=f'{t:.4f},'+','.join(f'{i:08x}' for i in v)
    f.write(s+'\n')
    if t-last>1:
     print(s,flush=True);last=t;f.flush()
print('packets',count,'xor_errors',bad)
assert count>200
