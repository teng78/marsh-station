# Marsh Station R12b

在 Nexys A7-100T 上，用 Verilog 和 SystemVerilog 搭一台能运行 C 程序的 RV32I 计算机。从终端输入 `run fire.c`，处理器就会实时计算温度场，图形硬件把它渲染成随风摆动的火焰。

**[最终实验报告 · 33 页](docs/Marsh-Station-R12b.pdf)**　·　[下载上板位流](out/r12b/candidate.bit?raw=true)　·　[构建与测试](docs/BUILD.md)　·　[18 个演示页面](outputs/chapters)

| 图形桌面 | REED RUN |
|:---:|:---:|
| ![带应用入口的主桌面](out/r12b/pixels1/home_full.ui.png) | ![湿地场景中的游戏画面](outputs/chapters/17_game.ui.png) |
| **实时火焰** | **系统监视器** |
| ![风向和冷却可调的火焰](outputs/chapters/11_fire.ui.png) | ![缓存命中率、换页率和 DDR 吞吐](outputs/chapters/18_monitor.ui.png) |

以上画面由 NexysView 根据 FPGA 实板 USB 回传数据重绘。两次静止目录页显存比对中，每次 480,000 个像素均与回传画面一致。

## 系统设计

- **处理器**　多周期 RV32I 内核配备各 8 KiB 的指令缓存和数据缓存，启动后从 128 MiB DDR2 运行程序。
- **总线**　CPU、图形与音频、VGA 行预取共用 128 位 AXI 接口。仲裁器按事务轮转，分别记录写地址和数据握手。
- **显示**　800 × 600 VGA 逐行预取，双缓冲在场消隐期换页。火焰与水波用 96 × 48 网格计算，硬件插值放大。
- **应用**　终端和文件管理器共享六个 C 实验。游戏支持键鼠和板载加速度计瞄准，监视器实时显示缓存命中率、停顿和换页速度。

## 快速上板

1. 将 Nexys A7-100T 接到 JTAG USB 和 VGA 显示器。使用实体键盘时接入 J5，将 SW1、SW0 分别设为 0、1。
2. 在 Vivado Hardware Manager 中选择 **Open Target → Auto Connect → Program Device**，加载 [candidate.bit](out/r12b/candidate.bit)。断电后需要重新下载。
3. 桌面按 **T** 或板上 **BTNU** 启动约 165 秒的完整演示，按 **Esc** 退出。按 **1** 进入游戏，**2** 打开终端，**3** 进入 C 实验室，**8** 查看性能。

```text
ls /programs
cat fire.c
run fire.c
```

`cat` 显示源码，`run` 调用固件中已经编译好的程序。进入火焰页面后，用 **A / D** 改风向，空格暂停，**Esc** 返回。

## 验证

| 检查 | 记录 |
|---|---|
| [XSim 总线与缓存](outputs/logs/mem9_vcd.log) | 3,044 笔事务，持续请求时三路各获授权 400 次 |
| [两轮实板演示](out/r12b/tour1/summary.json) | 每轮 9,091 个数据包，[第二轮](out/r12b/tour2/summary.json)与第一轮均为 0 次 CRC 错误 |
| [布线后时序](out/r12b/timing.rpt) | WNS +0.389 ns，WHS +0.071 ns |

实板演示通过串口转发键鼠输入。板载倾斜控制有[仿真记录](outputs/logs/sim_tilt12/xsim.log)，实体鼠标兼容性取决于设备应答。更多操作和验证范围见报告第六章。
