"""Final-image passive board probes. Reads are multiplexed on NXV1 slot 3."""
from r1_io import *
from struct import unpack,pack
def pair(v):return unpack('<hh',pack('<I',v))
def read(w,n,repeat=1):
    w.s.reset_input_buffer();w.buf.clear()
    w.send(56,128+n)
    readings=[]
    for j in range(2+repeat):
        end=time.monotonic()+2
        while True:
            f,p,_=w.get(end)
            if f['seq']%4==3:break
        if j>=2:
            (w.path/('diag_%02d_%03d.pkt'%(n,j))).write_bytes(p)
            readings.append(int(f['pc'],16))
    return readings
def test(w):
    w.wait('home',0,0x340)
    setmode(w,False)
    game(w,False)
    regs=[read(w,n,5 if n in (2,3) else 1) for n in range(10)]
    w.send(56,0)
    leave(w,False)
    raw=dict(regs=[[f'{i:08x}' for i in a] for a in regs],xy=[pair(i)for i in regs[2]],
        z=[pair(i)[0]for i in regs[3]],samples=[i>>16 for i in regs[3]],crc=w.bad)
    (w.path/'sensor.json').write_text(json.dumps(raw,indent=1))
    print(raw,flush=True)
    assert regs[0]==[0xa5ad1df2] and (regs[1][0]&0xffff00f1)==0x14120001
    assert regs[8][0]>>24==0xb5 and len(set(raw['samples']))==5
    assert all(abs(n)<1901 for n in raw['z']) and not w.bad
    print('PASS R5 SRAM game, ADXL362 ID, filter and power readback, live XYZ and counters')
if __name__=='__main__':
 with connect() as s:
    w=Watch(s,Path(sys.argv[1]));t=heartbeat(w)
    try:test(w)
    finally:
        t.set()
        if w.ok:w.send(56,0);w.send(52)
