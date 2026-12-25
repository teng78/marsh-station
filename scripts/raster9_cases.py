"""Deterministic native-GPU vectors for all renderer modes. Run via WSL after scripts/veri.sh."""
from pathlib import Path
from random import Random
from struct import pack
import subprocess

def emit(n, cam, env):
    rnd=Random(0x732c0+n)
    ops=[(28,0x52455354),(48,cam),(52,env)]
    def shape(x,y,w,h,kind,rate,arg):
        c=rnd.randrange(4096)
        xy=(x&0xffff)|((y&0xffff)<<16)
        wh=w|((c&63)<<10)|(h<<16)|((c>>6)<<26)
        ops.extend([(4,xy),(8,wh),(12,arg),(56,(rate<<2)|kind)])
    if n in (20,21):
        ops.append((72,n&1))
        ops.extend((76,rnd.getrandbits(32)) for _ in range(2304))
        # Include both clamped edges and a non-integral sampling rate.
        shape(-17,19,823,396,2,31,47)
    if 22<=n<30:
        for i in range(47):
            w=48+((i*7+n*17)%48)
            shape((i%8)*100-13,(i//8)*100-21,w,w*5//4,2,16384//w,
                  i|(((n^i)&1)<<6)|((n-22)<<7))
    if n==30:
        for k in range(8):
            for opacity in range(16):
                shape(opacity*50,k*37,39,32,3,64,k|(opacity<<4))
                shape(opacity*50,300+k*37,39,32,3,98,256|(k&3)|(opacity<<4))
    if n==31:
        for i in range(256):
            z=1+i%6
            shape((i%16)*51-8,(i//16)*38-9,z*6,z*7,1,(256+z//2)//z,32+i%95)
    ops.append((16,4))
    name=Path("out/raster9_cases")/("test%02d.gpu"%n)
    name.parent.mkdir(parents=True,exist_ok=True)
    name.write_bytes(b"".join(pack("<II",a,b) for a,b in ops))
    subprocess.run(["out/emulate",name],check=True)

if __name__=="__main__":
    for i in range(32):
        # Panorama wrap, daylight, night, sunset, individual layer masks, test pattern and solid.
        a=(487*i+203)&4095
        y=(0,1050,1175,1335,1601,4020)[i%6]
        mode=((i&15)<<24)|((i%3)<<16)|(((i*7)&15)<<20)
        if i==16: mode=0x80000000
        if i==17: mode=0x45fa0000
        if i==18: mode=0x41120000
        if i==19: mode=0x00010000
        emit(i,(y<<16)|a,mode|((65535-i*829)&65535))
