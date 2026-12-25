"""Periodic, screen-independent height profiles for the native shader."""
import random,math
from pathlib import Path
r=random.Random(0x248)
def noise(n,amp):
 a=[r.uniform(-amp,amp) for _ in range(n)]
 def f(x):
  t=x*n/4096;i=int(t);d=t-i
  return a[i]*(1-d)+a[(i+1)%n]*d
 return f
def ridge(base,*pairs):
 a=[noise(*p) for p in pairs]
 return lambda x:max(1,min(255,round(base+sum(g(x)for g in a))))
far=ridge(116,(12,39),(41,26),(121,13),(357,5),(920,2))
near=ridge(66,(19,25),(53,15),(180,8),(376,3))
trees=ridge(25,(44,12),(121,7),(477,4))
front=ridge(36,(18,27),(45,21),(149,10))
a=[]
for x in range(4096):
 b=x//16;v=((b*12345)^(b*23))&31
 pine=max(0,12+v-abs(x%16-8)*5+(x%3))
 a.append((far(x)<<24)|(near(x)<<16)|((trees(x)+pine)<<8)|front(x))
Path('rtl/ridges.hex').write_text(''.join('%08x\n'%i for i in a))
# Long overlapping ellipses, wind-blown cloud silhouettes
sky=[(0,0)]*4096
for i in range(32):
 x=i*128+r.randrange(128);y=r.randrange(27,255)
 for j in range(6):
  s=r.randrange(12,44);h=r.randrange(3,17);p=x+r.randrange(-58,59)
  for d in range(-s,s+1):
   l=round(h*math.sqrt(1-(d/s)**2));k=(p+d)%4096
   t,b=sky[k]
   sky[k]=(max(y+l,t if abs(t-y)<24 else 0),max(1,y-l//4))
Path('rtl/clouds.hex').write_text(''.join('%05x\n'%((t<<9)|b)for t,b in sky))
