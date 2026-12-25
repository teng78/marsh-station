from pathlib import Path
from math import exp
root=Path(__file__).resolve().parents[1]
fire=[(0,7,3,14),(18,38,4,20),(50,112,11,25),(90,195,29,13),(126,232,66,9),(165,240,136,18),(197,240,191,62),(232,240,228,148),(255,240,240,231)]
water=[(0,3,12,40),(35,4,36,81),(76,8,69,124),(112,10,105,151),(153,22,159,177),(199,106,214,217),(234,205,239,236),(255,240,240,240)]
def ramp(knots,n):
 for a,b in zip(knots,knots[1:]):
    if n<=b[0]:
        return ''.join('%02x'%round(x+(y-x)*(n-a[0])/(b[0]-a[0])) for x,y in zip(a[1:],b[1:]))
def glow(k,x,y):
    r=x*x+y*y
    t=k/15
    halo=(.09+.21*t)*exp(-r/(7+14*t))
    cross=t*t*.55*exp(-min(x,y)**2/1.25-max(x,y)/5.5)
    v=(.27+.8*t)*exp(-r/(2.6+2.2*t))+halo+cross
    if v<.055:return '000'
    return ''.join('%x'%min(15,round(b+v*c)) for b,c in ((1,10+3*t),(1,13),(2,17)))
if __name__=='__main__':
 (root/'rtl/ramp.hex').write_bytes(('\n'.join(ramp(p,i)for p in (fire,water)for i in range(256))+'\n').encode())
 (root/'rtl/glow.hex').write_bytes(('\n'.join(glow(k,x,y)for k in range(16)for x in range(16)for y in range(16))+'\n').encode())
