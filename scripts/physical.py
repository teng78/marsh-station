"""Read-only control diagnostics on the loaded R5 image. Never inject PS/2 keys."""
from r1_io import *
from sensor_board import pair
from datetime import datetime
import csv
def monitor(w):
    def read(n):
        w.s.reset_input_buffer();w.buf.clear()
        w.send(56,128+n)
        end=time.monotonic()+3
        got=0
        while True:
            f,b,_=w.get(end)
            if f['page']>=2:raise RuntimeError('Return to desktop')
            if f['seq']%4==3:
                got+=1
                if got==3:
                    v=int(f['pc'],16)
                    break
        w.send(56,0)
        return v
    w.wait('desktop',0,test=lambda f:0x340<=f['led']<=0x343)
    assert read(0)==0xa5ad1df2
    first=read(8)
    assert first>>24==0xb5
    print('已读到 ADXL362。请保持桌面，不要切应用。')
    input('SW2 拨下，按回车开始。')
    assert (read(7)&0x3fffff00)==0
    input('开关朝自己。将 SW2 拨起，保持当前姿势一秒，再按回车。')
    assert (read(1)&0xf7)==7
    rows=[]
    with (w.path/'live.csv').open('w',newline='',encoding='utf-8-sig') as fp:
        dest=csv.writer(fp)
        dest.writerow(['操作','秒','标称X','标称Y','标称Z','状态','横向速率码','纵向速率码'])
        seq=('保持中立','压低右边','回到中立','压低左边','回到中立','抬高远端','回到中立','抬高近端','回到中立')
        for label in seq:
            print('请'+label+'，保持到下一项提示。',flush=True)
            time.sleep(1)
            x,y=pair(read(2));z=pair(read(3))[0]
            a=read(7)
            rate=lambda n:((a>>n&1023)+512)%1024-512
            row=[label,round(time.monotonic(),2),x,y,z,(a>>8)&3,rate(10),rate(20)]
            rows.append(row);dest.writerow(row);fp.flush()
            print(row,flush=True)
    input('拨下 SW2，依次按一下 BTNU、BTND、BTNR，全部松开后回车。')
    assert (read(7)&0x3fffff00)==0
    last=read(8)
    assert last>>24==0xb5
    diffs=[((last>>n)-(first>>n))&255 for n in [0,8,16]]
    print('U/R/D 新增计数',diffs)
    ok=all(a[5]==2 for a in rows) and all(a[5:]==[2,0,0] for a in rows[::2]) and rows[1][6]>0>rows[3][6] and rows[5][7]>0>rows[7][7]
    print('中立与两轴反向',ok,'串口校验错误',w.bad)
    (w.path/'result.json').write_text(json.dumps(dict(counts=diffs,neutral_and_reverse=ok,crc_errors=w.bad),indent=2))
    print('记录位置',w.path)
    assert ok and diffs==[1,1,1] and not w.bad
if __name__=='__main__':
 with connect() as s:
    w=Watch(s,Path('out')/datetime.now().strftime('physical_%Y%m%d_%H%M%S'))
    t=heartbeat(w)
    try:monitor(w)
    finally:
        t.set()
        if w.ok:w.send(56,0)
