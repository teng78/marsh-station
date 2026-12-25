# 构建与测试

Marsh Station 以 Nexys A7-100T 为目标，器件为 `xc7a100tcsg324-1`。只体验桌面时可直接[下载位流](../out/r12b/candidate.bit?raw=true)，操作见[项目首页](../README.md)。

## 工程入口

| 目录 | 内容 |
|---|---|
| [h13/rtl/top.sv](../h13/rtl/top.sv) | 顶层 `h13_top`，参数 `HIGH=1` |
| [rtl](../rtl) · [h12/rtl](../h12/rtl) · [h13/rtl](../h13/rtl) | 处理器、仲裁器、缓存、显示与外设 |
| [constraints](../constraints) | 时钟、引脚、显示和倾斜控制约束 |
| [boot](../boot) · [generated](../generated) · [app](../app) | 启动 ROM、固件镜像、图集、C 和汇编 |
| [sim](../sim) · [outputs/logs](../outputs/logs) | 测试平台、参考模型、VCD 和仿真日志 |
| [viewer](../viewer) | Windows 回传查看器与串口配置 |

## 离线核对

在仓库根目录用 Python 3.10 或更新版本运行。脚本会检查发布文件的 SHA-256、222 项原始构建输入和板端位流。请在修改或重新生成文件前运行。

```powershell
python -B check_sources.py
```

## XSim 功能仿真

打开已加载 Vivado 2020.2 环境的 PowerShell，确保 `xvlog.bat` 在 PATH 中，且 `XILINX_VIVADO` 指向 Vivado 安装目录。

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\check_mem9.ps1
```

顶层 `mem9_tb` 同时检查缓存与三端口总线。输出 `PASS MEM9 independent cache and AXI fabric scoreboards` 表示两套检查均通过。生成的波形位于 `out/check_mem9_日期时间/bus.vcd`。

VGA、倾斜、按键和音频的专项仿真可以分别运行。每个测试需要使用新的输出目录名。

```powershell
python -B scripts/sim.py bounds12 tilt12 button12 shot12 volume12
```

## 重新生成位流

安装 Nexys A7-100T 板卡定义 1.2，将项目放在较短的英文路径中。从已配置 Vivado 的终端运行以下命令。

```powershell
vivado.bat -mode batch -nojournal -log out/r12repeat.log -source scripts/build.tcl -tclargs r12repeat 1
```

脚本从 [MIG 配置](../out/ip/h1.srcs/sources_1/ip/mig_h1) 生成 DDR2 接口，读取 XPM、RTL 和三份 XDC，完成综合、布局布线与检查。最后一个参数 `1` 选择 800 × 600 模式。输出为 `out/r12repeat/candidate.bit`，重复运行时换一个以 `r12` 开头的目录名。

仓库已包含编译好的固件。修改 C 程序后，先在安装了 Python 3 和 GNU RISC-V 裸机工具链的 WSL 中运行 `bash app/build.sh`，再构建硬件。运行工程会产生本地日志、路径和设备信息，请勿提交这些文件。

## 验证范围

[实验报告](Marsh-Station-R12b.pdf)和回传图取自 Marsh Station 实板记录。原始位流、构建输入及测试文件保持不变。公开版将开发板标识改为本地配置，重新编译了 Windows 查看器，省略历史回滚位流、开发机缓存和原始串口数据流。部分历史归档脚本依赖这些额外数据。
