"""Read only the serial output of the separate six-pin diagnostic SRAM bitstream."""
from serial_port import connect
import struct,json,sys,time
from pathlib import Path as P
def parse(raw):
    records=[];fields=[[] for _ in range(10)]
    for i in range(len(raw)-7):
        if raw[i:i+2]!=b'R5' or not 192<=raw[i+2]<202:continue
        x=0
        for b in raw[i+2:i+8]:x^=b
        if x:continue
        k=raw[i+2]-192
        n=int.from_bytes(raw[i+3:i+7],'little')
        fields[k].append(n);records.append((k,n))
    assert len(records)>600 and all(len(v)>50 for v in fields),len(records)
    pair=lambda n:struct.unpack('<hh',n.to_bytes(4,'little'))
    return dict(records=len(records),identity=[hex(v) for v in sorted(set(fields[0]))],
        status=[hex(v) for v in sorted(set(fields[1]))],timeouts=[hex(v) for v in sorted(set(fields[4]))],
        first=fields[3][0]>>16,last=fields[3][-1]>>16,updates=len(set(v>>16 for v in fields[3])),
        x_y=[pair(n) for n in fields[2][:10]],z=[pair(n)[0] for n in fields[3][:10]])
if __name__=='__main__':
    root=P(sys.argv[1])
    if len(sys.argv)==3 and sys.argv[2]=='capture':
        assert (root/'bench.bit').is_file()
        with connect() as s:
            raw=s.read(16384)
            for _ in range(5):raw+=s.read(16384)
        (root/'uart.bin').write_bytes(raw)
    result=parse((root/'uart.bin').read_bytes())
    print(json.dumps(result))
    if 'capture' in sys.argv:
        (root/'readback.json').write_text(json.dumps(result,indent=2))
    else:
        assert json.loads(json.dumps(result))==json.loads((root/'readback.json').read_bytes())
