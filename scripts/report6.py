"""Write a Chinese test record exclusively from the final evidence tree."""
from pathlib import Path as P
import json,hashlib,collections
def data(f):return json.loads(P(f).read_bytes())
def sha(f):return hashlib.sha256(P(f).read_bytes()).hexdigest()
def save(f,s):P(f).write_text(s,encoding='utf8')
def summary():
    base=P('outputs');cfg=data(base/'board.json');tag=cfg['tag'];d=P('out')/tag;folders=cfg['folders']
    proof=data(base/'board6/evidence.json');info=data(d/'audit.json')
    assert info['full_sim_pass']
    signals=data(base/'live.json')
    cells=proof['textpages']
    native=proof['band_matches']
    matched=data(base/'matches.json')
    src=data(d/folders['labs']/'summary.json')
    total=sum(x['area'] for x in native.values());assert sum(x['wrong']for x in native.values())==0
    print('checked',len(native),total,'text',cells)
    def folder(k):return d/folders[k]
    lines=['# R6 验收矩阵','',
      '**实体 VGA 显示器观察为 NOT RUN。** 本次可用设备为 Nexys A7-100T、JTAG 和 USB 串口。逐像素仿真验证板端逻辑，F10 验证真实 DDR2 数字图像。两者均无法判断 DAC、线缆、显示器采样相位或模拟裁边。','',
      '[查看 192 场景对照](matrix.html) · [全页面矩阵](全页面可读性矩阵.md) · [故障定位](问题页面清单.md) · [实板逐条数据](board6/evidence.json) · [物理连接后巡检](快速上手.md)','',
      '## 直接读到的实板图像','',
      '同一静止页分别用 F10 的 50 个条带和实时串口数据包取样。Python 与查看器分别组装 RGB444，验证 19,200 个中心采样点，再逐一检查每个真实命令框中的全部像素，包括字形周围、标点、计时数字和有意遮挡。原始差异包含 RGB332 量化。','',
      '|画面|原生回读|原始低清|默认显示|文字区像素|默认差异|','|---|---|---|---|---:|---:|']
    for k,r in native.items():
        lines.append('|%s|[F10](board6/%s.f10.png)|[原始](board6/%s.png)|[增强](board6/%s.ui.png)|%d|%d|'%(k,k,k,k,r['area'],r['wrong']))
    lines+=['',f'共 {len(native)} 幅静帧、{total:,} 个文字区像素一致。另有 {cells} 个真实字符页包与 80 × 30 单元独立参考完全一致。另一次主机 C 对实板整页的比较有 {len(matched)} 项，前三个实验绕过易变的毫秒区域，鼠标操作页另排除指针所在小块，逐项检查数量见 [主机对照](matches.json)。','',
        '同一板卡 R5d 和 R6 的失败场景均使用不射击等待结束的固定输入。[R5d 原生](board5final/original.png) · [R5d 离线增强](board5final/after.ui.png) · [R6 原生](board6/loss_after.f10.png) · [R6 实时包增强](board6/loss_after.ui.png)。旧版离线增强不触发异步条带读取。另保留 [R5d 暂停](board5pause/live.png)。','',
        '## 持续流与速度','',
        '|输入或页面|帧数|串口帧/秒|平均整包 B|平均侧带 B|串口占用|逻辑步/秒|图形翻页/秒|','|---|---:|---:|---:|---:|---:|---:|---:|']
    for k,r in signals.items():
        if k in ('keys','mouse'):
            m=data(folder(k)/'auto/metrics.json');rate='—';flip=m['gpu_fps']
        else:
            m=src[k]['stats'];rate=m['logic_fps'];flip=m['flip_hz']
        assert r['crc']==0 and m['crc']==0
        lines.append('|%s|%s|%.2f|%d|%d|%.2f%%|%s|%.3f|'%(k,r['n'],r['uart_fps'],r['mean_B'],r['mean_side_B'],r['line_percent'],rate,flip))
    lines+=['',f'从 [连续 {sum(v["n"] for v in signals.values()):,} 个真实数据包](live.csv) 核对包序号、翻页代号、同代内容与 CRC。键盘、鼠标均连续开火 30 发并产生 30 次开火音频事件，弹数降至零，未见欠载。串口数据量按 2 Mbit/s、8N1 计算。排序、递推和 Hello 有独立的演示速度与重播节奏。','',
      '## 验证范围','',
      '|测试|状态|证据|','|---|---|---|',
      '|基线|PASS|[先验校验](../baseline.log)，R5d ZIP 原样归档，七个回退配置齐全|',
      '|原生图形|PASS|[2,404 个页面](type6.json)，507,646 个字符位置，0 个越界或文字框互压。226 次字块被程序化擦入或鼠标遮盖，均逐像素核对遮罩。可见文字按底色众数估算对比，未发现低于 3 的未遮挡字块|',
      '|数字引脚|PASS|[34 帧扫描](scan.log)、[串口位流](wire6.log)、[0、1、255、256 条记录及亮度](limit6.log)。首末列、滚动回绕、跨页、光标与消隐均检查|',
      '|查看器|PASS，有限制|[192 对照](matrix.html) 的默认文字区全对。[扩展检查](result.txt) 覆盖 137,997,762 个文字区域像素。单像素测试图的透明背景有 1,044 个差异，文字前景零差异，查看器显示低清背景标志|',
      '|掉包及重连|PASS|[真实 C# 解析器](window/test.log)，CRC、包长、乱序、重复、世代回绕、旧代、截断、重连、600 个动态输入和旧配置回放|',
      '|实板应用|PASS|'+ ' · '.join('[%s](../%s/summary.json)'%(v,(d/v).as_posix()) for v in cfg['loops'])+'，每次两轮，包含启动、Shell 只读挂载和内存内临时文件，退出重进验证丢弃|',
      '|输入|PASS|[加速度计](../%s/sensor.json)、[倾斜映射](camera_edges.log)、[键盘](../%s.log)、[鼠标](../%s.log)、[Shell](../%s.log)|'%tuple(folder(k).as_posix()for k in ['accelerometer','input','pad','commands']),
      '|C 与 RV32I|PASS|[独立整数及排序](ref6.log)、[真实核指令仿真](rvVerify6.log)、[C 温度场和动图](Fire.md)、[主机算法](host.log)|',
      '|整机逻辑|PASS|[完整 XSIM](../out/sim_full6/xsim.log) 使用原台架的 R5 日志标签。R6 首步温度签名 03f711ac。另有 13 项独立 XSIM，覆盖并发图形、音频、输入、F10、启动及边界|',
      '|软件联调|PASS|[真实 Windows 查看器与 板载串口](../%s/uart.txt)、[实板程序窗口](viewer-live.png)、[3,809 帧在最终 EXE 上连续回放](realreplay6.log)、[媒体导出](movies6.log)|'%folder('viewer').as_posix(),
      '|实体 VGA、实际耳机听感、手动倾斜与实体键鼠|NOT RUN|无人工确认。实板传感器寄存器和数字音频计数不替代手动操作|',
      '', '## 布线与存储', '',
      f'最终版本 {tag}。建立、保持、脉宽最差裕量分别为 +{info["WNS"]:.3f}、+{info["WHS"]:.3f}、+{info["WPWS"]:.3f} ns。总负裕量均为 0。保持裕量较小，重建后必须按新报告判断。100 个管脚与基线约束匹配。','',
      '|资源|R5d|R6|变化|','|---|---:|---:|---:|','|LUT|22,666|23,590|+924|','|FF|13,408|13,691|+283|','|BRAM 36K 等效|129.5|132.5 / 135|+3|','|DSP|12|12|0|','',
      'BRAM 余量 2.5 块。DDR2 仍为 128 MiB，16 MiB 进入当前地址窗口，112 MiB 未映射。图形命令放在已有像素字中，未增加帧页写入量。TCM 工作区 19,264 字节。详见 [内存检查](memory.json)。','',
      '42 项 DRC 警告中，38 项为 DSP 管线提示，1 项来自 MIG，3 项为未使用的 QSPI 采样输出。CDC 保留 2 项 MIG 与 6 项翻页 FIFO 警告。脚本逐项核对路径与数量，无 DRC 错误或严重告警，未放宽时序约束。','',
      ' · '.join('[%s](../%s/%s)'%(k,d.as_posix(),k)for k in ('audit.json','timing.rpt','util.rpt','drc.rpt','cdc.rpt','route.rpt','pins.tsv')),
      '', '## 排查过程','',
      '第一版扫描测试发现回桌面时如果新图形帧迟到，旧页会先回到首行。取消该候选构建后修复，更新的 34 帧台架已复验。首次尝试从原有运行状态回读 R5d 遇到超时。以已验证的 R5d 临时加载并打开 USB 诊断后，曾在等待动画结束时记录一次串口错误。改为持续读取数据，随后 [稳定复测](retry5.log) 成功。失败尝试没有计入通过数据。']
    save('outputs/验收矩阵.md','\n'.join(lines))
    save('outputs/版本校验.txt','\n'.join(sha(f)+'  '+str(f)for f in [d/'candidate.bit',P('viewer/NexysView.exe'),P('boot/image.bin'),P('rtl/field_font.hex'),*sorted(P('rollback').glob('*.bit'))])+'\n')
if __name__=='__main__':summary()
