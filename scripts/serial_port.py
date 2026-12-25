from pathlib import Path
import time,sys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'out/vendor'))
def connect():
    import serial
    from serial.tools import list_ports
    import os, re
    target = os.environ.get('NEXYS_SERIAL', '')
    if not re.fullmatch(r'[A-Za-z0-9]+A', target):
        raise SystemExit('Set NEXYS_SERIAL to the full JTAG serial ending in A')
    expected = target[:-1] + 'B'
    hits = [p for p in list_ports.comports() if p.vid == 0x0403 and
            p.pid == 0x6010 and p.serial_number == expected]
    if len(hits) != 1:
        raise SystemExit('Expected one matching Nexys UART')
    s = serial.Serial(hits[0].device, 2000000, timeout=.25)
    s.set_buffer_size(rx_size=524288);s.reset_input_buffer()
    return s
def expected_menu():
    import re
    data=bytearray(4096)
    for row,line in re.findall(r'row\((\d+),\s*"([^"]+)"\);',(root/'fw/menu.c').read_text()):
        n=int(row)*128+8;data[n:n+len(line)]=line.encode()
    assert data.count(b'REED RUN')==1 and b'S2 SHELL' in data and b'exit discards unsaved' in data
    return bytes(data)
def check(data,app):
    want=expected_menu() if app=='menu' else bytes.fromhex((root/'b12/evidence/sim_boot.hex').read_text())[:1024]
    frames=data.split(b'\xff')[1:-1]
    assert len(frames)>=4 and all(x==want for x in frames),[len(x) for x in frames]
    print('PASS',app,len(frames),'frames',len(want),'bytes/frame')
if __name__=='__main__':
    if not __debug__:raise SystemExit('no -O')
    dst,app=sys.argv[1:]
    assert app in ('menu','fallback')
    with connect() as s:
        b=s.read(22000 if app=='menu' else 8192)
    (Path(dst)/(app+'.uart')).write_bytes(b)
    check(b,app)
