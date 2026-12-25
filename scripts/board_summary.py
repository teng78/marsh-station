"""Build a board report strictly from the named capture folders."""
from pathlib import Path as P
import json,sys,struct,hashlib,binascii
from PIL import Image,ImageDraw,ImageFont
sys.path=[p for p in sys.path if P(p).resolve()!=P(__file__).resolve().parent]
from concurrent.futures import ThreadPoolExecutor
base=P('out/r5b')
out=P('outputs')
def get(path):return json.loads(path.read_bytes())
def log(name):
    raw=(base/(name+'.log')).read_bytes()
    return raw.decode('utf-16' if raw.startswith(b'\xff\xfe') else 'utf8',errors='replace')
def summary():
    names=get(out/'board_folders.json')
    def one(name,path):return get(base/names[name]/path)
    audit={}
    for key,name in names.items():
        if key!='boot':
            assert 'PASS' in log(name),(name,log(name)[-170:])
        def examine(f):
            data=f.read_bytes()
            assert data[:4]==b'NXV1' and binascii.crc_hqx(data[4:-2],65535)==int.from_bytes(data[-2:],'big')
            assert sum(data[20:-3:2])==(19200 if data[4]<2 else 2400)
            return 1
        with ThreadPoolExecutor(6) as pool:
            count=sum(pool.map(examine,(base/name).rglob('*.pkt')))
        assert count>0
        audit[key]=dict(dir=name,valid_packets=count)
    for mode in ('kbd','mouse'):
        v=one(mode,'auto/metrics.json')
        assert v['audio']==v['shots']==30 and not (v['under_flags'] or v['starved'] or v['crc'])
        audit[mode].update(v)
    for mode in ('kplay','mplay'):
        v=one(mode,'win/metrics.json')
        assert v['audio']==v['shots']==40 and v['last_led']=='0x147e' and not (v['under_flags'] or v['starved'] or v['crc'])
        audit[mode].update(v)
    assert one('mplay','loss/metrics.json')['last_led']=='0x1520'
    assert one('sensor','sensor.json')['regs'][0]==['a5ad1df2']
    vals=one('lab','summary.json')
    before=get(P('r4/out/r4a/capture5/summary.json'))
    initial=get(P('outputs/trial/lab1/summary.json'))
    rows=['# R5b 原灵敏度实板数字链路记录','','[最终 R5c 单独复验](R5c.md)。本页保留 R5b 实板上的完整长录数据。','',
        '实机使用 USB PROG 和 板载串口，NXV1 的键盘与相对鼠标测试路径。记录的是板端运行结果。USB 小图的接收率和 VGA 扫描率分别统计。','',
        '|页面|观测秒数|逻辑步/秒|换页/秒|USB 接收帧/秒|计算 ms|提交 ms|确认换页 ms|最坏行周期|串口校验错误|',
        '|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|']
    for label in ('fire','water','stars','sort','fib','hello'):
        d=vals[label]['stats']
        assert d['ms']>=30000 and d['crc']==0 and d['worst_line']<1056
        rows.append('|[%s](../%s/%s/%s_series/stats.json)|%.2f|%.3f|%.3f|%.2f|%.3f|%.3f|%.3f|%d|%d|'%(label.title(),base.as_posix(),names['lab'],label,d['ms']/1000,d['logic_fps'],d['flip_hz'],d['frames']*1000/d['ms'],d['compute']['avg_ms'],d['submit']['avg_ms'],d['wait']['avg_ms'],d['worst_line'],d['crc']))
    rows+=['','USB 接收帧率按有效小图数除以采集时长估算。取 50 MHz 计数器的 1024 周期为一档，分辨率为 20.48 µs。计算与提交列是采样点平均值，等待为提交后直到软件观察到换页。Water 在等待期间可以计算下一步。有限算法包含重复播放和完成等待，逻辑速率只累计正向进度。最坏行周期与 1056 个像素时钟的行预算比较。','','|默认实验|R4 实测|R5a 初测|R5b 复测|','|---|---:|---:|---:|']
    for label in ['fire','water','stars']:
        rows.append('|%s|%.3f|%.3f|%.3f|'%(label.title(),*(x[label]['stats']['logic_fps'] for x in [before,initial,vals])))
    rows+=['','[原生回读与逐点核对](matches.json) · [板端传感器回读](../out/r5b/'+names['sensor']+'/sensor.json) · [整机启动与应用循环](../out/r5b/test1/summary.json)','','## 键鼠和游戏','',
           '|输入源|按住开火与音频事件|通关开火与音频事件|终局代码|音频耗尽|扫描欠载|','|---|---|---|---|---:|---:|']
    for mode,label in [('kplay','kbd'),('mplay','mouse')]:
        a=audit[label];b=audit[mode]
        rows.append('|%s|%d / %d|%d / %d|%s|%d|%d|'%(label,a['shots'],a['audio'],b['shots'],b['audio'],b['last_led'],b['starved'],b['under_flags']))
    rows+=['','终局 0x147e 表示 WON、第三波、30 击杀。分数 590 由主机同规则回放与游戏结算画面核对。0x1520 为无操作失败。音频计数代表事件，未通过耳机试听。','',
           '以下表格给出本次采用的记录目录。测试脚本的历史阶段标签沿用源文件，实际运行版本以 JTAG 位流摘要及所在目录为准。','','|范围|路径|有效报文数|','|---|---|---:|']
    for k,d in audit.items():rows.append('|%s|[%s](../%s/%s/)|%d|'%(k,d['dir'],base.as_posix(),d['dir'],d['valid_packets']))
    rows+=['','[键盘边界](../out/r5b/'+names['edge']+'/timings.json) · [纯鼠标](../out/r5b/'+names['pad']+'/timings.json) · [游戏暂停](../out/r5b/'+names['capture']+'/live.png) · [胜利](../out/r5b/'+names['mplay']+'/victory_native.png) · [失败](../out/r5b/'+names['mplay']+'/defeat_native.png)']
    (out/'实板联调.md').write_text('\n'.join(rows)+'\n',encoding='utf8')
    (out/'board_audit.json').write_text(json.dumps(audit,indent=2))
    print('PASS',len(audit),'directories',sum(a['valid_packets'] for a in audit.values()),'valid packets')
    sheet=Image.new('RGB',(1248,702),'#0c1526')
    d=ImageDraw.Draw(sheet)
    for idx,(folder,file,txt) in enumerate([('lab','fire_native','Fire'),('lab','water_native','Water'),('lab','stars_native','Stars'),('capture','live','Paused'),('mplay','victory_native','Victory'),('mplay','defeat_native','Game over')]):
        x=16+408*(idx%3);y=16+344*(idx//3)
        im=Image.open(base/names[folder]/(file+'.png'))
        assert im.size==(800,600)
        sheet.paste(im.resize((400,300),Image.Resampling.LANCZOS),(x,y))
        d.text((x,y+302),txt+'   /   FPGA',fill='#85edde',font=ImageFont.truetype('C:/Windows/Fonts/msyh.ttc',18))
    sheet.save(out/'board.png')
if __name__=='__main__':summary()
