"""Check GPU command bounds and convert the RTL framebuffer to RGB PNGs."""
import csv
from pathlib import Path
import struct
from preview import rgb

out=Path('outputs/desk9')
src=Path('out/desk9')
rows=[]
with (out/'frames.csv').open() as f:
    for path,count,reads,writes,cycles in csv.reader(f):
        name=Path(path).stem
        data=(src/(name+'.gpu')).read_bytes()
        xy=wh=ink=n=0
        for addr,val in struct.iter_unpack('<II',data):
            if addr==4:xy=val
            if addr==8:wh=val
            if addr==12:ink=val
            if addr!=56:continue
            n+=1
            x,y=struct.unpack('<hh',struct.pack('<I',xy))
            w,h=wh&1023,wh>>16&1023
            assert w and h
            if val&3==1:
                z=h//7
                assert 2<=z<=5 and z*7==h and w%(6*z)==0 and 1<=w//(6*z)<=4
                assert x>=0 and y>=0 and x+w<=800 and y+h<=600
                for ch in int.to_bytes(ink,4,'little')[:w//(6*z)]:assert 32<=ch<=126
        assert n==int(count) and 0<n<=256 and int(writes)==960000
        raw=src/(name+'.gpu.raw')
        assert raw.stat().st_size==960000
        rgb(raw).save(out/(name+'.png'))
        rows.append((name,n))
assert {'desktop','files','welcome','mouse_edit','full','calc','settings','gallery','monitor','save','filename'}<=dict(rows).keys()
font=[int(s,16) for s in Path('rtl/field_font.hex').read_text().split()]
assert all(any(font[i*8:i*8+7]) for i in range(33,127))
print(f'PASS {len(rows)} RTL frames, 800x600, {sum(n for _,n in rows)} commands, max {max(n for _,n in rows)}/256, printable glyphs, in-bounds size >= 2')
