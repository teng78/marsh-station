# Marsh Station 实板演示

[下载带章节的完整录像 · 02:46](https://github.com/teng78/marsh-station/releases/latest/download/Marsh-Station-Tour.mp4)　·　[返回项目首页](../README.md)

在桌面按 **T** 或开发板 **BTNU** 即可运行一轮。下方按录像章节列出 18 个页面，时间向下取整到秒。想复现某一项时，按图中说明从桌面单独进入。点击截图可看 800 × 600 原图。

录像取自一次 FPGA 实板运行，NexysView 按 USB 数据包的时间戳重绘画面。文件保留 18 个章节，25 帧/秒，无音轨。游戏、显示和音频的硬件逻辑仍由 FPGA 执行。

## 桌面和基础工具

| `00:00`　从桌面出发 | `00:06`　CPU 自检 |
|:---|:---|
| ![从桌面出发](../outputs/chapters/01_intro.ui.png) | ![CPU 自检](../outputs/chapters/02_cpu.ui.png) |
| 主桌面把十个入口分为四个主应用和六个工具。按 T 启动一轮演示，底部出现回传阶段和运行计数。 | 按 4。检查 ALU、分支、移位、访存、跳转和 MMIO，再核对 1,152 字节测试数据的 CRC32。 |

| `00:13`　S2 终端 | `00:29`　文件管理 |
|:---|:---|
| ![S2 终端](../outputs/chapters/03_terminal.ui.png) | ![文件管理](../outputs/chapters/04_files.ui.png) |
| 按 2。输入 `echo RV32I online > note`，再输入 `cat note` 读回文本。退出整个终端后，临时改动会丢弃。 | 按 5 进入 programs 目录。选择 `fire.c`，按 V 浏览源码，按 Enter 运行。 |

| `00:38`　文本编辑 | `00:47`　多进制计算器 |
|:---|:---|
| ![文本编辑](../outputs/chapters/05_editor.ui.png) | ![多进制计算器](../outputs/chapters/06_calculator.ui.png) |
| 按 6 输入多行内容，观察右上角的字符数和表示尚未保存的星号。 | 按 7 输入 `128 × 32`，十进制得到 4,096，十六进制为 `00001000`。 |

## 算法、图形与程序测试

| `00:55`　C 实验菜单 | `01:00`　冒泡排序 |
|:---|:---|
| ![C 实验菜单](../outputs/chapters/07_lab.ui.png) | ![冒泡排序](../outputs/chapters/08_sort.ui.png) |
| 按 3。左侧是六个实验和一组经典测试，右侧预览跟随当前选择。以下七项用实验菜单内的数字键进入。 | 选 1。八个元素经过 28 次比较、16 次交换，两个相同的 7 都保留下来。 |

| `01:09`　斐波那契 | `01:16`　字符串输出 |
|:---|:---|
| ![斐波那契](../outputs/chapters/09_fib.ui.png) | ![字符串输出](../outputs/chapters/10_hello.ui.png) |
| 选 2。第 22 项和第 23 项相加得到第 24 项，屏幕同时保留两项输入和新结果。 | 选 3。观察 `hello from RV32I C` 逐字写入，计数到 18 后通过长度检查。 |

| `01:23`　火焰 | `01:30`　水波 |
|:---|:---|
| ![火焰](../outputs/chapters/11_fire.ui.png) | ![水波](../outputs/chapters/12_water.ui.png) |
| 选 4。用 A 和 D 改变风向，观察火焰纹理倾斜。按 T 恢复默认参数。 | 选 5。按 D 加入局部扰动，观察波面在交汇处的明暗变化。空格可暂停。 |

| `01:37`　星空 | `01:44`　经典 C 程序 |
|:---|:---|
| ![星空](../outputs/chapters/13_stars.ui.png) | ![经典 C 程序](../outputs/chapters/14_classic.ui.png) |
| 选 6。尝试同时改变星点数量、移动速度和闪烁强度，观察星点重生。 | 选 7。依次执行字符串、递推和插入排序，返回前检查栈保护区。耗时低于计时粒度时显示 0 ms。 |

## 个性化、游戏和系统监视

| `01:55`　系统设置 | `02:04`　图集浏览 |
|:---|:---|
| ![系统设置](../outputs/chapters/15_settings.ui.png) | ![图集浏览](../outputs/chapters/16_gallery.ui.png) |
| 回到桌面按 9。切换壁纸和强调色，或者调整音量、显示与动效。自动演示结束时恢复原设置。 | 按 0，用左右键选择 47 项素材中的一项。Enter 放大，F 翻转。 |

| `02:16`　REED RUN | `02:32`　硬件计数器 |
|:---|:---|
| ![REED RUN](../outputs/chapters/17_game.ui.png) | ![硬件计数器](../outputs/chapters/18_monitor.ui.png) |
| 按 1 进入游戏。自动演示使用普通难度，完成跟踪、开火和换弹。观察左上角雷达与画面中目标方向的关系。 | 按 8，左右键或 Enter 切换监视页。比较换页率、停顿比例、指令速率和缓存命中率。演示结束后回到桌面。 |

[查看完整报告](Marsh-Station-R12b.pdf)　·　[上板与构建](BUILD.md)　·　[返回首页](../README.md)
