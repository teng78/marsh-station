[![Marsh Station · RV32I on Nexys A7-100T](../docs/media/banner.svg)](../docs/TOUR.md)

**Marsh Station** 是一台跑在 Nexys A7-100T 上的 RISC-V 计算机。自研多周期 RV32I 软核执行 C 程序，图形硬件合成画面，开发板直接输出 **800 × 600 VGA**。想看软硬件怎样配合，可以从终端里的一条 `run fire.c` 开始。

**[下载实板录像 · 02:46](https://github.com/teng78/marsh-station/releases/download/R12b/Marsh-Station-Tour.mp4)**　·　[浏览 18 个演示画面](../docs/TOUR.md)　·　[下载 R12b 位流](https://github.com/teng78/marsh-station/releases/download/R12b/MarshStation-R12b-Nexys-A7-100T.bit)　·　[完整上板与设计说明](../README.md)　·　[实验报告](../docs/Marsh-Station-R12b.pdf)

<p align="center">
  <a href="../docs/media/surfaces.gif"><img width="49%" src="../docs/media/surfaces.gif" alt="C 实验室的火焰随风偏转，随后水波交汇叠加"></a>
  <a href="../docs/media/reed-run.gif"><img width="49%" src="../docs/media/reed-run.gif" alt="REED RUN 中移动视野、瞄准和开火，雷达与计分同步更新"></a>
</p>

两段动图取自实板演示。[NexysView](../viewer/README.md) 根据 FPGA 经 USB 回传的数据重绘画面。录像没有音轨，也没有采集 VGA 的模拟信号。

## 没有开发板，先看这四段

打开录像后可按章节跳转，也可以直接点击下表中的原图。

| 录像章节 | 桌面快捷键与观察要点 |
| --- | --- |
| [00:13 · 终端](../outputs/chapters/03_terminal.ui.png) | 按 **2**。`ls /programs` 列出六个 C 程序，试着在列表里找出 `fire.c`。 |
| [01:23 · 火焰](../outputs/chapters/11_fire.ui.png) | 按 **3** 再按 **4**。留意 WIND 从 0 变到 1 再变到 −1 时，火焰朝哪边倾斜。 |
| [02:16 · REED RUN](../outputs/chapters/17_game.ui.png) | 按 **1**。对照左上角雷达和中央准星，看目标怎样移到画面中心。 |
| [02:32 · 监视器](../outputs/chapters/18_monitor.ui.png) | 按 **8**。这一帧记录了每秒 30 次换页和 23 ms 的 GPU 耗时。 |

[![实板桌面，数字键 1 至 4 对应游戏、终端、C 实验室和 CPU 自检，下方是六个工具入口](../out/r12b/pixels1/home_full.ui.png)](../docs/TOUR.md)

## 第一次上板

1. 将 **Nexys A7-100T** 的 PROG 接口接到电脑，连接 VGA 显示器并上电。在 Vivado Hardware Manager 中选择 **Open Target → Auto Connect → Program Device**，为 XC7A100T 加载 [R12b 位流](../out/r12b/candidate.bit?raw=true)。位流写入 SRAM，断电后需重新加载。
2. 等待 DDR2 校准并出现桌面。只有开发板时，按 **BTNU** 观看一轮演示。使用键盘时，按 **T** 播放一轮、**L** 循环、**Esc** 退出。
3. 要输入命令，把键盘接到 J5，设 `SW1=0`、`SW0=1`、`SW2=0` 后按 **BTNC** 复位。也可以按[查看器说明](../viewer/README.md)转发电脑键鼠。按 **1** 进入游戏后，还可以放平开发板，打开 **SW2** 尝试倾斜瞄准。[查看按键和拨码表](../README.md#第一次上板)

## 跟着一帧火焰读源码

从桌面按 **2** 进入 S2 Shell，逐行输入下列命令。

```sh
ls /programs
cat /programs/fire.c
run fire.c
```

进入 FIRE 后按 **T** 恢复默认值，再按一次 **A**。此时 **WIND** 从 0 变成 −1，**FUEL** 和 **COOLING** 仍为 5 和 6。按两次 **D**，风向会经过 0 到达 1。用空格暂停，比较两次火焰的倾斜方向。

![实板自动演示第 11 段，FIRE 页的 WIND 为 −1、FUEL 为 5、COOLING 为 6](../outputs/chapters/11_fire.ui.png)

这张图来自[自动演示](../app/desk/lab.c#L257-L262)的最后一档风向。手动实验可以复现同一组参数，火焰的纹理还会随时间变化。

1. **从文件名到程序。** [Shell](../app/desk/shell.c#L176-L191) 解析 `run`，按程序编号启动固件内的函数。`cat` 读到的是只读目录里的源码文本，编辑同名文件不会改变固件。
2. **从按键到温度。** [按键处理](../app/desk/lab.c#L78-L89)改变风向参数。[火焰模型](../app/desk/lab_model.h#L87-L133)在 96 × 48 网格底部设置六处移动热源，风向决定计算上一行温度时向哪边取样。
3. **从网格到像素。** [绘图函数](../app/desk/lab_paint.h#L23-L29)每次提交两个格点，共写入 2,304 个数据字。[图形硬件](../rtl/fine.sv)对相邻四点做插值，把温度场放大到 512 × 256 的火焰窗口。

## 为什么每秒换页 30 次，VGA 却能扫描约 60 帧？

[监视器](../outputs/chapters/18_monitor.ui.png)里的 **FLIPS/S** 统计成功换页次数。[显示控制器](../rtl/display.sv#L190-L202)在场消隐开始时更新前台地址。下一张图还没画好，VGA 就再扫描一遍当前页。40 MHz 像素时钟除以含消隐的 1,056 × 628 个时钟，得到约 **60.32 Hz**。图中的 30 次换页只是当时的采样值。

![硬件架构示意。CPU 缓存、图形与音频 DMA、VGA 预取通过三个端口共享 DDR2](../docs/media/architecture.svg)

继续阅读[三路 DDR2 仲裁和总线时序](../README.md#三路设备如何共用一片-ddr2)，或直接看 [Verilog / SystemVerilog 顶层](../h13/rtl/top.sv)、[RV32I 内核](../rtl/rv32_core.v)与[桌面调度](../app/desk/desktop.c)。

## 核对工程与复现实验

使用 Python 3.10 或更高版本，克隆后先核对发布文件、222 项构建输入与位流。

```powershell
git clone https://github.com/teng78/marsh-station.git
cd marsh-station
python -B check_sources.py
```

在已配置 Vivado 2020.2 的 PowerShell 中运行总线与缓存仿真。

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\check_mem9.ps1
```

看到 `PASS MEM9 independent cache and AXI fabric scoreboards` 表示两组仿真检查通过。实板数据另有[两轮回传记录](../README.md#验证记录)和 [Files 页显存回读比对](../out/r12b/pixels1/summary.json)。显存比对仅覆盖这个静止页面。

[完整操作与技术说明](../README.md) · [构建指南与专项仿真](../docs/BUILD.md) · [Windows 查看器](../viewer/README.md) · [实验报告 · 33 页](../docs/Marsh-Station-R12b.pdf)
