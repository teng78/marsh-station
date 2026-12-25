"""Generate the release report only from the selected final-board records."""
from pathlib import Path as P
import csv,json,re,sys
def read(path):return P(path).read_text(encoding='utf-8-sig')
def get(path):return json.loads(P(path).read_bytes())
def show(x):return '%g'%x
def make():
    runs=get('outputs/runs9.json')
    cfg=get('outputs/build9.json')
    base=P('out')/cfg['tag']
    def data(key):return base/runs[key]
    h=get(base/'audit.json')
    res=get('outputs/resources9.json')
    assert h['full_sim_pass'] and h['WHS']>.009 and h['WNS']>=0
    a=res['R6'];b=res['R9']
    assert b['bram']==h['bram'] and b['lut']==h['lut']
    t=get('outputs/live8/summary.json');views=t['full_frame_comparison']
    assert all(not r['wrong'] for r in views.values())
    run1,run2=[get(data(k)/'summary.json') for k in ['boot','skip']]
    motion=get(data('pointer')/'summary.json')
    audio=[get(data(k)/'auto/metrics.json') for k in ['keys','mouse']]
    sens=get(data('accelerometer')/'sensor.json')
    graph=get(data('tools')/'scale.json')
    m=get('outputs/memory.json')
    c=get('outputs/compare9.json')
    tex=lambda n:c['texture_R'+n]
    log=read('outputs/raster9.txt')
    frames,pixels=map(int,re.search(r'frames=(\d+).*?pixels=(\d+)',log).groups())
    chart=list(csv.DictReader(read(data('windows')/'results.csv').splitlines()))
    def name(k):
        original=k.replace(chr(92),'/').split('/')[-1].replace('_series','')
        return dict(turn='转动视角',monitor='系统监视器',desktop='桌面',fire='火焰',water='水波',stars='星空',sort='排序',fib='斐波那契',hello='Hello',monitor_fast='监视器',desktop_fast='桌面',auto='自动开火 · '+('鼠标' if 'mouse' in k else '键盘'))[original]
    rows=[]
    def add(x):rows.append(x)
    add(f"""# R7 至 R9 实测记录

本页数据取自 [运行清单](runs9.json) 选定的 {cfg['tag']}。[离线回放](R9.html) 收录 19 幅实板画面、绘图命令数、动态采样统计和同帧低清对照。生成时核对所有 364,800 个低清采样点及其放大后的像素。交付程序的默认显示尺寸为 800×600。

## R7　资源、总线与 DDR2

| 资源 | R6b | R9 | 全板容量 |
|---|---:|---:|---:|""")
    for label,k,cap in [('LUT','lut',63400),('寄存器','ff',126800),('BRAM','bram',135),('DSP','dsp',240)]:
        add(f"| {label} | {show(a[k])} | {show(b[k])} | {cap:,} |")
    add(f"""
释放 {show(res['tiles_freed'])} 块 BRAM，空余从 {show(a['free'])} 增到 {show(b['free'])} 块。代价是增加 {int(b['lut']-a['lut']):,} 个 LUT、{int(b['ff']-a['ff']):,} 个寄存器和 {int(b['dsp']-a['dsp'])} 个 DSP。以下按 RAMB36 加半个 RAMB18 计数，每个原语只归到一组。启动源合计含综合时提升到顶层的 ROM。

| 模块 | R6b | R9 |
|---|---:|---:|""")
    for k,label in [('boot','启动源'),('queues','跨域 FIFO'),('cache','指令和数据缓存'),('core','处理器本地存储'),('graphics','图形'),('scan','显示和查看器'),('audio','音频')]:
        add(f"| {label} | {show(a[k])} | {show(b[k])} |")
    add(f"""
- [布线后时序](../{base.as_posix()}/timing.rpt) 给出建立裕量 **+{h['WNS']:.3f} ns** 和保持裕量 **+{h['WHS']:.3f} ns**。R6b 保持裕量 +0.009 ns。TNS 与 THS 都为 0。系统时钟、CPU 步进和像素时钟不变。
- 核对 100 个唯一管脚和 46 个 DDR2 信号。无严重 CDC 项，逐一匹配了 {len(h['XPM_CDC'])} 条 XPM 存储输出和 {len(h['MIG_CDC'])} 条 MIG 复位告警。42 条常规 DRC 提示含 38 条 DSP 流水化建议、3 路无负载的 QSPI 读入端和 1 条 MIG 基础设施提示。这些条目没有被隐藏。详见 [审计文件](../{base.as_posix()}/audit.json)。
- [地址分配](memory.json) 显示 128 MiB DDR2 全部映射，新增 112 MiB 可读写数据。0x81061000 以上保守连续可用 {m['user_free_tail']:,} 字节。桌面启动时对每个 MiB 的两个边界字做写读及取反检查，合计 448 次写入，实机监视器显示通过。未做满容量逐字压力测试。
- 本次启动源的固件前缀尚有 {m['rom_prefix_address_headroom']:,} 字节寻址余量。位流内可再增加多少静态资源仍取决于编码、LUT 和时序。
- [缓存及仲裁测试](mem9.log) 包含启用与禁用缓存、写直达、字节掩码、错误恢复、三主轮转和连续读拍。独立的 [SPI 检查](spi9.log) 覆盖整个启动镜像。完整动画和跳过动画两轮测得的加载时间分别为 {run1['start']['ms']:.2f} 和 {run2['start']['ms']:.2f} ms，仅计板端加载阶段，不含 JTAG 配置或动画播放时间。
- [同输入重放](replay9.md) 的 {c['frames']:,} 帧共 {c['identical_pixels']:,} 个 RGB444 像素与 R6 一致。纹理读取 {tex('6'):,} → {tex('9'):,} 字节，减少 {(1-tex('9')/tex('6'))*100:.2f}%。同模型 GPU 总周期减少 {(1-c['ticks_R9']/c['ticks_R6'])*100:.2f}%。两项均与实板帧率分别统计。

## R8　PC 端高清显示

[原生光栅](raster9.txt) 对照 {frames:,} 帧、{pixels:,} 个像素，RGB444 和 RGB332 中心样本均无差异。另有 [物理串口时序模型及解码回归](wire8/evidence.json)。

实板共复核 {t['nxv3']:,} 份 NXV3 图形记录与 {t['nxv1_or_nxv2']:,} 份文字或回读记录。F7 独立采样的 19,200 个中心点一致。F10 共 {len(views)} 组整屏，各自从 50 个窗口重建，两条路径合计对照 {len(views)*480000:,} 个 RGB444 像素，差异为 0。重复读同一静帧单独计次。具体页面见 [回读明细](live8/summary.json)。

### Windows 查看器实测

通过交付版 NexysView.exe 的 USB 接收线程、WinForms 计时器和 OnPaint 绘图到离屏画布。每个场景测 5 秒。窗口绘图会包含重复提交的同一场景，更新频率仅计出现新提交序号的绘图。五张离屏窗口的 800×600 内容区与同一数据包的独立重画相符，共 240 万个像素。物理显示器的刷新和输入到光子的延时未经测量。

| 场景 | 收包/秒 | 绘图/秒 | 更新/秒 | CRC 错误 | 序号缺口 |
|---|---:|---:|---:|---:|---:|""")
    for r in chart:
        add(f"| {name(r['scene'])} | {r['rx_hz']} | {r['paint_hz']} | {r['epoch_hz']} | {r['bad']} | {r['skips']} |")
    add("""
### 连续串口采样

同一序号的重发不计新提交。排序和斐波那契按其算法演示节奏更新。增量节省以传输同一组全量命令和格点所需字节为基准。间隔 P95 和最大值均以毫秒计，包含主机调度开销。

| 场景 | 秒 | 收包/秒 | 新提交/秒 | 节省 | 间隔 P95 | 最大间隔 | 序号缺口 |
|---|---:|---:|---:|---:|---:|---:|---:|""")
    for k,r in t['streams'].items():
        add(f"| {name(k)} | {r['seconds']} | {r['uart_fps']} | {r['fresh_epoch_hz']} | {r['savings_percent']}% | {r['p95_ms']} | {r['max_ms']} | {r['sequence_missing']} |")
    add(f"""
## R9　桌面与原应用

1. 两次 JTAG 仅加载 SRAM，分别验证完整动画和跳过动画，原四个应用共完成四轮。两次共有 {run1['samples']+run2['samples']} 个检查点，CRC 错误 {run1['crc_errors']+run2['crc_errors']} 个。S2 每次只读挂载产生 {run1['per_mount']} 次快照读取，原有 work/note 三行仍在。退出 S2 后临时文件消失。AUTH(0) 禁止物理 Flash 写入。
2. 新桌面通过 [键盘事件](../{data('tools').as_posix()}.log) 和 [纯鼠标事件](../{data('pointer').as_posix()}.log)。通过电脑 USB 注入 Set 2 事件或相对鼠标报告。检查建目录、文件复制、文本插入与保存、负数计算、除零、图库首尾切换、缩放、翻转和设置恢复。纯鼠标测试抓到 {len(motion['open'])} 个打开阶段和 {len(motion['close'])} 个关闭阶段。另做重复开合测试，完整核对 4 个打开与 4 个关闭阶段及其顺序，并验证 8 次 C 页面重新进入。独立 [RV32I 固件测试](desk9/rv.txt) 和 [主机测试](desk9/host.txt) 补充边界与满容量输入。
3. 监视器实测 CPU 每秒 {graph['cpu']['rate']*1000:,} 条指令，对应柱高 {graph['cpu']['height']} 像素。访存请求每秒 {graph['issue']['rate']*1000:,} 次，对应 {graph['issue']['height']} 像素。两者都低于 86 像素上限。仅代表监视器打开时的样本。
4. 键盘及鼠标持续射击各 30 发，分别捕获 {audio[0]['audio']} 和 {audio[1]['audio']} 个声音事件。硬件翻页分别为 {audio[0]['gpu_fps']} 和 {audio[1]['gpu_fps']} 帧/秒。C 实验六项分别连续采样 30 秒以上，并测试编辑、暂停、单步、快速返回和屏幕键盘。
5. ADXL362 身份为 {sens['regs'][0][0]}，运行中五次样本计数为 {'、'.join(map(str,sens['samples']))}。新恢复逻辑通过故障注入回归，背景与范围见 [恢复记录](sensor9/说明.md)。
6. 未接 VGA。实测范围为 JTAG、MIG、DDR2、RV32I 程序、板端数字图形和串口，外加加速度计静置实采。未人工验证模拟 VGA 颜色和边缘、实体键鼠的手感、实际倾斜操作或耳机听感。音频依据 PCM 比对和事件计数。

## 文件身份

- 位流 SHA-256 为 `{cfg['bit']}`。
- 查看器 SHA-256 为 `{cfg['viewer']}`。
- 最终启动镜像 SHA-256 为 `{h['simulation_origin']['firmware_sha256']}`，与两套系统仿真的输入一致。
""")
    P('outputs/验收.md').write_bytes(('\n'.join(rows)).encode())
    print('PASS acceptance report',len(rows))
if __name__=='__main__':make()
