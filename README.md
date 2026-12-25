<p align="center">
  <img src="docs/media/banner.svg" width="100%" alt="Marsh Station · RV32I on Nexys A7-100T">
</p>

<h3 align="center">从 RV32I 软核到图形桌面</h3>

<p align="center">
  <a href="https://github.com/teng78/marsh-station/releases/latest/download/Marsh-Station-Tour.mp4"><strong>录像 02:46</strong></a> ·
  <a href="https://github.com/teng78/marsh-station/releases/latest/download/MarshStation-R12b-Nexys-A7-100T.bit"><strong>上板位流</strong></a> ·
  <a href="docs/Marsh-Station-R12b.pdf"><strong>实验报告</strong></a> ·
  <a href="docs/BUILD.md"><strong>构建指南</strong></a>
</p>

**Marsh Station** 是我们在 FPGA 上搭建的 RISC-V 计算机。在终端里输入 `run fire.c`，屏幕就会从一行命令切换到随风摆动的火焰。按 **A** 或 **D** 改变风向，火焰就跟着转向。回到桌面再按 **1**，同一块开发板就成了能用倾斜动作瞄准的游戏机。

我们用 Verilog 和 SystemVerilog 实现了多周期 RV32I 处理器、缓存、总线和图形硬件，用 C 编写桌面与应用。开发板负责执行程序、计算每一帧并输出 VGA 信号。电脑上的 NexysView 可以通过 USB 同步显示板端画面。

| REED RUN · 湿地射击 | C 实验室 · 火焰与水波 |
|:---:|:---:|
| ![湿地中的实时瞄准、开火与得分](docs/media/reed-run.gif) | ![火焰向上扩散，水波相遇并叠加](docs/media/surfaces.gif) |

<p align="center"><sub>实板 USB 回传录像节选，画面由 NexysView 重绘。<a href="docs/TOUR.md">按时间浏览全部 18 个演示页面 →</a></sub></p>

## 第一次上板

准备 **Nexys A7-100T**、一根 USB 数据线和一台 VGA 显示器。只看演示时，板上的按键就够了。

1. 连接开发板的 PROG 接口和 VGA，打开电源。使用实体键盘时，将键盘接入 J5，设置 `SW1=0`、`SW0=1`，先关闭 `SW2`。
2. 在 Vivado Hardware Manager 中选择 **Open Target → Auto Connect → Program Device**。选中 XC7A100T，加载[上板位流](out/r12b/candidate.bit?raw=true)。
3. 等待 DDR2 校准和桌面出现。按板上 **BTNU** 或键盘 **T** 观看一轮演示，按 **L** 循环播放，按 **Esc** 退出。位流加载到 SRAM，断电后需重新下载。

| 桌面入口 | 进入后可以做什么 |
|:---|:---|
| **1**　REED RUN | 选择难度和灵敏度，进入三波湿地挑战 |
| **2**　S2 Shell | 浏览文件、重定向输出、查看源码并启动程序 |
| **3**　C 实验室 | 观察排序与递推，调节火焰、水波、星空参数 |
| **4**　系统自检 | 检查指令、访存、跳转、外设与 CRC32 |
| **5 / 6 / 7**　桌面工具 | 管理文件、编辑文本、对照十进制和十六进制运算结果 |
| **8 / 9 / 0**　系统工具 | 监视性能、切换主题、浏览 47 项图集素材 |

<details>
<summary><strong>切换实体键鼠、电脑转发和板载倾斜控制</strong></summary>

J5 每次接一种设备。调整拨码开关后按 **BTNC** 复位，重新初始化输入设备。

| SW1 | SW0 | 输入方式 |
|:---:|:---:|---|
| 0 | 0 | 自动探测键盘或鼠标 |
| 0 | 1 | 实体键盘，接收 Set 2 扫描码 |
| 1 | 0 | 实体鼠标，设备需要完成协议应答 |
| 1 | 1 | 电脑串口转发，在桌面按 F9 切换键盘与鼠标 |

自动探测只接收标准鼠标 ID。若桌面显示 `NO PS2`，可改用基础有线设备或按 [NexysView 配置说明](viewer/README.md)开启电脑转发。实板演示录像使用串口转发。

倾斜控制使用板载 ADXL362 三轴加速度计。先将开发板放平，再打开 **SW2**。硬件采集 32 个稳定样本建立中心基准，经过中值滤波、平滑与中心死区处理后输出瞄准量。该路径已通过[逻辑仿真](outputs/logs/sim_tilt12/xsim.log)。

</details>

## 从一行命令到一帧火焰

按 **2** 进入终端，依次输入以下命令。也可以按 **5** 打开 Files，进入 `programs` 目录，用 **V** 查看源码，用 **Enter** 运行。

```sh
ls /programs
cat /programs/fire.c
run fire.c
```

| 程序目录 | 排序实验 |
|:---:|:---:|
| ![DDR2 中六个可浏览的 C 程序](outputs/chapters/04_files.ui.png) | ![八个有符号整数完成 28 次比较和 16 次交换](outputs/chapters/08_sort.ui.png) |

**第一步，找到程序。** 终端和 Files 共享 DDR2 中的只读程序目录。`cat` 读出源码文本，[命令解析器](app/desk/shell.c#L176-L191)把 `run` 的目标转换成程序编号，调用编进固件的函数。新建同名文本不会替换可执行程序。

**第二步，计算热量。** [火焰模型](app/desk/lab_model.h#L87-L133)在 96 × 48 的网格底部设置六处移动热源。每个格点取下一行的三个相邻温度，按 1∶2∶1 加权，再减去冷却量和随机扰动。按 **A / D** 改变取样位置，热量就会向一侧传播。

**第三步，把 4,608 个格点变成连续画面。** CPU 每次把两个格点装进一个 32 位字，提交整张温度场只需 2,304 次数据写入。[图形硬件](rtl/fine.sv)读取相邻四点做双线性插值，再用调色和抖动生成亮度层次。应用不必逐个计算屏幕上的 480,000 个像素。

<details>
<summary><strong>再试五个 C 程序</strong></summary>

| 命令 | 值得观察的细节 |
|---|---|
| `run sort.c` | 有符号数在零线两侧显示，比较与交换分别计数 |
| `run fib.c` | 将目标设为 24，观察 17,711 与 28,657 如何得到 46,368 |
| `run hello.c` | 逐字输出 18 个字符，空格也参与计数 |
| `run water.c` | 按 **D** 增加扰动，两张高度表交替更新，波面相遇时叠加 |
| `run stars.c` | 在 32 至 128 颗星之间调整数量，观察速度与闪烁强度 |

**空格**暂停实验。动态特效中按 **T** 恢复默认参数。按 **Esc** 回到启动入口。

</details>

## REED RUN · 把开发板当作控制器

| 选择难度 | 进入对局 |
|:---:|:---:|
| ![困难模式和 150% 瞄准灵敏度](out/r12b/programs1/hard.ui.png) | ![困难模式第一波，目标为 40 个](out/r12b/programs1/hard_live.ui.png) |

准备页用 **← / →** 切换难度，**↑ / ↓** 选择 50%、100% 或 150% 灵敏度。三档难度各有三波，分别需要击落 **16 / 18**、**28 / 30**、**40 / 42** 个目标。

| 操作 | 键盘 | 板载控制 |
|---|---|---|
| 开始 / 开火 | Enter / 空格 | BTNU |
| 瞄准 | 方向键 | 放平后打开 SW2，再倾斜开发板 |
| 换弹 / 暂停 | R / P | BTNR / BTND |
| 返回 | Esc 回到准备页，再按一次退出 | — |

**准星固定在中心，移动的是相机。** 当相机朝向 359°、目标位于 1° 时，[角度计算](app/game/game.c#L10-L27)取最短的 2° 差值。雷达和主画面共用这套坐标，目标越过角度边界时仍会平滑移动。

**两只目标重叠，命中哪一只？** [命中判定](app/game/game.c#L28-L40)先用外接框排除远离准星的目标，再检查椭圆范围 `2x² + 5y² ≤ w²`。多个候选同时满足条件时，只保留离相机最近的一个。开火还会触发粒子和音效，一次音效由 8,400 个 12 kHz PCM 采样组成，时长 0.7 秒。

## 三路设备如何共用一片 DDR2

![处理器缓存、图形与音频 DMA、VGA 预取分别通过异步 FIFO 接入轮转仲裁器，最终访问 128 MiB DDR2](docs/media/architecture.svg)

[RV32I 内核](rtl/rv32_core.v)从片内 ROM 开始取指。[启动程序](boot/loader.c)等待 DDR2 校准，搬运并校验各段，再跳转到桌面程序。CPU 用 32 位 AXI4-Lite 访问外设寄存器，容量为 128 MiB 的 DDR2 则由三路主设备共享。

- **P0 · 处理器**　指令与数据各有 8 KiB [直接映射缓存](h13/rtl/cache.sv)。一次缺失取回四拍，共 64 字节。写穿操作等写响应成功后，才按字节掩码更新命中的数据行。
- **P1 · 图形与音频**　图形硬件接收最多 256 条绘图命令，按行合成像素。音频 DMA 提前把采样送入缓冲，减少绘图流量对播放的影响。
- **P2 · 显示扫描**　VGA 每 26.4 微秒开始新的一行。扫描当前行时，[预取器](rtl/display.sv#L28-L51)把下一行装入另一个缓冲，收到末拍后才更新行标签。

### 一笔写入为什么有四个完成时刻？

下面是[总线测试平台](sim/mem9_bus.sv)对端口 2 注入的写事务。测试时钟周期为 10 ns。图中圆点表示握手发生的上升沿，完整信号可在[原始 VCD](outputs/logs/bus.vcd)中查看。

![XSim 时序图，235 ns 地址接收，265 ns 数据接收，285 ns 响应接收，295 ns 应答取走](docs/media/timing.svg)

地址先在 **235 ns** 被接收，数据却要等到 **265 ns**。这 30 ns 内，[仲裁器](h12/rtl/fabric.sv#L68-L104)记住地址已经发过，继续保持写数据有效。**285 ns** 收到内存响应，直到 **295 ns** 请求方取走应答，才释放本次事务的归属。

这个差别也影响画面。后台页的写请求发完后，图形单元还要等写响应全部返回，才能通知显示端换页。显示端在[场消隐开始时](rtl/display.sv#L190-L202)更新前台地址，避免一帧中混入两张画面。

## 在 Monitor 里读懂一帧

按 **8** 打开监视器，左右键或 **Enter** 切换图表。[采样程序](app/desk/widgets9.h#L61-L106)约每 250 ms 同时记录九项指标，保存 32 个采样点。换一页图表，仍能对照同一段约 8 秒的历史。

| CPU 自检 | 性能监视器 |
|:---:|:---:|
| ![处理器指令与 CRC32 自检](outputs/chapters/02_cpu.ui.png) | ![实板采样显示每秒换页 30 次、DDR 吞吐 90 MB/s、GPU 耗时 23 ms](outputs/chapters/18_monitor.ui.png) |

右图的 **FLIPS/S 为 30**，表示应用每秒提交约 30 个成功换页的画面。VGA 的像素时钟是 40 MHz，每帧包含消隐在内共 1,056 × 628 个时钟，实际扫描频率约为 **60.32 Hz**。应用还没交出新帧时，显示端会再扫描一次当前页。

同一采样窗内，**GPU MS 为 23**，**DDR MB/S 为 90**。前者可以和 30 帧每秒对应的 33.3 ms 预算比较，后者统计全部端口的读写数据量。I HIT 和 D HIT 都是 99%，表示这一时间窗内的读命中率。

## 验证记录

| 检查项目 | 实际记录 | 原始数据 |
|---|---|---|
| 总线与缓存 | 3,044 笔事务。三路持续请求时各获授权 400 次，开缓存测试覆盖 12,416 个请求 | [XSim](outputs/logs/mem9_vcd.log) |
| VGA 扫描 | 一帧 480,000 个像素匹配，共发出 4,200 次读请求 | [逐像素测试](outputs/logs/sim_bounds12/xsim.log) |
| 图形与音频并发 | 整帧像素匹配，产生 27,318 个音频采样，缓冲耗尽 0 次 | [并发测试](outputs/logs/sim_concurrent12/xsim.log) |
| 两轮实板演示 | 分别用时 165.043 秒和 165.042 秒，每轮 9,091 个包，CRC 错误均为 0 | [第一轮](out/r12b/tour1/summary.json) · [第二轮](out/r12b/tour2/summary.json) |
| 前台显存回读 | Files 静止页分 100 条带读取，连续两次各 480,000 个像素与回传画面一致 | [显存比对](out/r12b/pixels1/summary.json) |

<details>
<summary><strong>查看资源占用、时序和验证范围</strong></summary>

| 资源 | 使用量 | 器件容量 | 占用率 |
|---|---:|---:|---:|
| LUT | 36,304 | 63,400 | 57.26% |
| Block RAM Tile | 103.5 | 135 | 76.67% |
| DSP | 13 | 240 | 5.42% |

[布线后时序](out/r12b/timing.rpt)的 WNS 为 +0.389 ns，WHS 为 +0.071 ns，TNS 与 THS 均为 0。工程保留了[资源报告](out/r12b/util.rpt)、[设计规则检查](out/r12b/drc.rpt)与[跨时钟域检查](out/r12b/cdc.rpt)。

实板画面用 USB 回传记录，键鼠由串口转发。静态像素比对覆盖 Files 页面。音频测试核对了 PCM 和 PWM 逻辑，录像未采集 VGA 和耳机的模拟信号。

</details>

## 阅读源码与复现

想跟踪一次程序启动，可以从 [Shell 命令解析](app/desk/shell.c) 读到 [桌面调度](app/desk/desktop.c)，再到 [C 实验循环](app/desk/lab.c)。想从硬件入手，可以从 [顶层连接](h13/rtl/top.sv) 进入 [CPU 访存控制](h13/rtl/cpu.sv)、[总线仲裁](h12/rtl/fabric.sv) 和 [图形命令队列](rtl/native.sv)。

仓库包含板端固件镜像和完整测试平台。克隆后先用 Python 3.10 或更新版本核对文件，再在配置好 Vivado 2020.2 的 PowerShell 中运行总线与缓存仿真。

```powershell
git clone https://github.com/teng78/marsh-station.git
cd marsh-station
python -B check_sources.py
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\check_mem9.ps1
```

[重新生成位流](docs/BUILD.md)　·　[配置 USB 查看器](viewer/README.md)　·　[浏览实板演示](docs/TOUR.md)　·　[实验报告 · 33 页](docs/Marsh-Station-R12b.pdf)
