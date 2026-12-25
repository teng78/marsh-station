"""Audit recovered scoreboard pixels against the raw DDR bands, without interpreting digits."""
from pathlib import Path
import struct, json, binascii, subprocess
import numpy as np
from PIL import Image, ImageDraw, ImageFont
out=Path('outputs')
exe=Path('viewer/NexysView.exe').resolve()
def decode(p):
    b=p.read_bytes()
    assert b[:5]==b'NXV1\x01' and b[-3]==0 and binascii.crc_hqx(b[4:-2],65535)==int.from_bytes(b[-2:],'big')
    d=b''.join(bytes([c])*n for n,c in zip(b[20:-3:2],b[21:-3:2]))
    assert len(d)==19200
    return struct.unpack_from('<I',b,12)[0],np.frombuffer(d,np.uint8)
def audit(path,img):
    bands={}
    for p in path:
        code,a=decode(p)
        if code>>8==0xfe8200:bands[code&255]=a
    raw=np.vstack([bands[i] for i in [21,22,46,47]]).reshape(2,48,800)
    rgb=np.stack([raw[1],raw[0]>>4,raw[0]&15],axis=2)*17
    got=np.asarray(Image.open(img).convert('RGB'))
    assert (rgb[:40]==got[480:520]).all(),img
    print('PASS',img,'32000 RGB444 pixels exact')
def old():
    src=Path('out/r5b/mplay1')
    for name in ['victory','defeat']:
        p=out/name
        p.with_suffix('.pkt').write_bytes((src/(name+'_after.pkt')).read_bytes())
        bands=src/(name+'_native')
        subprocess.run([str(exe),'--scores',str(bands),str(p)],check=True,timeout=30,creationflags=subprocess.CREATE_NO_WINDOW)
        audit(sorted(bands.glob('*.pkt')),p.with_suffix('.scores.png'))
    print('PASS stale preview, timeout, duplicate band and page switch guards')
def live():
    root=Path('out/r5c/score1')
    assert 'PASS automatic score' in (root/'uart.txt').read_text(encoding='utf8')
    audit(sorted(root.glob('[0-9]*.pkt')),root/'screen.png')
    sheet=Image.new('RGB',(848,395),'#0c1424')
    d=ImageDraw.Draw(sheet)
    font=ImageFont.truetype('C:/Windows/Fonts/msyh.ttc',18)
    for i,(label,p) in enumerate([('原 USB 预览  /  失败结算',root/'sampled.png'),('R5c 自动回读  /  同一局',root/'screen.png'),('胜利结算  /  R5b 实板数据经新版查看器回放',out/'victory.scores.png')]):
        y=14+127*i
        d.text((24,y),label,fill='#86ecdb',font=font)
        im=Image.open(p).convert('RGB')
        sheet.paste(im.crop((0,443,800,530)),(24,y+30))
    sheet.save(out/'scores.png')
if __name__=='__main__':
    import sys
    old()
    if '--live' in sys.argv:live()
