"""Offline, self-contained evidence index from hardware captures. No serial access."""
import csv,json,sys,base64,subprocess,tempfile,struct
import numpy as np
from pathlib import Path as P
from nxv8 import replay
from PIL import Image
from io import BytesIO
def png(p):
    b=p.read_bytes()
    with Image.open(BytesIO(b)) as im:
        assert im.size==(800,600) or im.size==(160,120),im.size
    return 'data:image/png;base64,'+base64.b64encode(b).decode()
def make(tag,dirs):
    root=P('out')/tag
    dst=P('outputs')
    def j(p):return json.loads(p.read_bytes())
    data=j(dst/'live8/summary.json')
    tools=root/dirs['tools']
    audit=j(root/'audit.json')
    rows=[
        (tools,'desktop','桌面','1 到 4 打开原有应用。5 到 0 进入新工具，也可直接点击底栏。'),
        (tools,'files','文件管理','↑↓ 选中，Enter 打开，退格返回上级。N 新建文件，M 新建文件夹，C 复制，D 删除。'),
        (tools,'copyText','编辑器','方向键移动光标，Enter 换行。按 Esc 再按 Enter 保存到 DDR2。图中是新建文件复制后再打开的内容。'),
        (root/dirs['pointer'],'typed','屏幕键盘','只用鼠标点按屏幕键盘输入大写字母。切换工具前会询问是否保存。'),
        (tools,'subtract','计算器','数字和四则运算按输入顺序执行。N 取反，C 清空，Enter 求值。负数以 32 位补码显示。'),
        (tools,'history','系统监视','实际板上计数器。三条历史图分别追踪 CPU 指令速率、DDR2 读写总带宽和最近一帧 GPU 用时。'),
        (tools,'cache','缓存曲线','←→ 或 Enter 切换曲线。三条图显示指令、数据与纹理的命中率。没有样本时显示 0。'),
        (tools,'frames','帧率曲线','三条图显示每秒翻页数、CPU 等待占比和每秒访存请求千次。九项指标共享同一时间轴。'),
        (tools,'settings','设置','↑↓ 选择，←→ 调整。可换壁纸和配色，控制音量、边框对比度和动画。'),
        (tools,'gallery_after','图库','←→ 切换 47 幅 DDR2 素材，Enter 缩放，F 水平翻转。本页同时有独立 F7 采样与 F10 回读。'),
        (root/dirs['pause'],'after','暂停','游戏中 P 暂停或继续。空格开火，R 换弹，Esc 返回。'),
        (root/dirs['negative'],'after','负分结算','在本轮中按住开火后等待结算，检查射击数、负号与各项数字。'),
        (root/dirs['loss'],'after','结算','结算数字与背景一起按板端命令还原，支持原生静帧回读。')]
    if 'labs' in dirs:
        for idx,label in [('sort','排序'),('fib','斐波那契'),('hello','Hello'),('fire','火焰'),('water','水波'),('stars','星空')]:
            rows.append((root/dirs['labs'],idx+'_after',label,'来自板上 C 实验。按空格暂停演示，Esc 返回。'))
    pages=[]
    palette=np.array([int(x,16) for x in P('viewer/fpga/palette.hex').read_text().split()])
    assert len(palette)==256
    with tempfile.TemporaryDirectory() as d:
        tmp=P(d)
        for i,(folder,name,label,hint) in enumerate(rows):
            src=folder/(name+'.pkt')
            (tmp/(str(i)+'.pkt')).write_bytes(src.read_bytes())
        for mode in ('--native','--decode'):
            subprocess.run(['viewer/NexysView.exe',mode,str(tmp)],check=True)
        for i,(folder,name,label,hint) in enumerate(rows):
            f=replay((folder/(name+'.pkt')).read_bytes())
            hires=tmp/(str(i)+'.native.png')
            low=tmp/(str(i)+'.png')
            # The viewer exports both modes on a 800x600 canvas. Check each
            # 5x5 block against its RGB332 centre and the bundled palette.
            with Image.open(hires) as a, Image.open(low) as b:
                assert a.size==b.size==(800,600)
                rgb=np.asarray(a.convert('RGB'))[2::5,2::5]//17
                code=((rgb[:,:,0]&14)<<4)|((rgb[:,:,1]&14)<<1)|(rgb[:,:,2]>>2)
                expected=((palette[code][:,None,:,None,None]>>[8,4,0])&15)*17
                assert np.all(np.asarray(b.convert('RGB')).reshape(120,5,160,5,3)==expected),name
            pages.append(dict(title=label,hint=hint,packet=len(f['wire']),key=f['key'],seq=f['seq'],ops=f['ops'],epoch=f['epoch'],dirty=f['dirty'],image=png(hires),low=png(low)))
    assert not any(v['wrong'] for v in data['full_frame_comparison'].values())
    snapshots=len(data['full_frame_comparison'])
    stats=dict(remaining=135-audit['bram'],snapshots=snapshots,frames=data['nxv3'],bram=audit['bram'],wns=audit['WNS'],whs=audit['WHS'])
    win=list(csv.DictReader((root/dirs['windows']/'results.csv').read_text().splitlines()))
    html=P('scripts/guide9.html').read_text(encoding='utf8').replace('@DATA@',json.dumps(dict(pages=pages,stats=stats,win=win,streams=data['streams']),ensure_ascii=False))
    (dst/'R9.html').write_text(html,encoding='utf8')
    print('PASS standalone HTML',len(pages),'pages',snapshots,'full readbacks',19200*len(pages),'RGB332 centres')
if __name__=='__main__':make(sys.argv[1],json.loads(P('outputs/runs9.json').read_bytes()))
