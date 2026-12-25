# NexysView

Windows 查看器通过 USB 串口重绘实板画面。开发板接 VGA 直接显示时可以跳过此工具。

## 选择本机板卡

在 Vivado Hardware Manager 中识别板卡，读取 JTAG 目标路径末段以 A 结尾的完整序列号。在当前 PowerShell 会话中执行以下命令，按提示输入该序列号。查看器以同一设备的 B 通道查找串口。

```powershell
$env:NEXYS_SERIAL = Read-Host "JTAG serial including the final A"
.\viewer\NexysView.exe
```

以上命令在仓库根目录执行，适用于已通过 JTAG 加载 R12b 的开发板。设备编号只在本地设置，无需写入仓库。

## 可选的下载脚本

先关闭占用串口的程序，在已配置 Vivado 2020.2 的 PowerShell 中设置上述环境变量。仅连接目标开发板。

- `.\viewer\Start.cmd` 对指定板卡执行 SRAM 下载，使用连接在板上的输入设备。
- `.\viewer\PC.cmd` 同时启用电脑键鼠转发，需要 Python 3 与 pyserial。可用 `python -m pip install pyserial` 安装依赖。
- 电脑模式下，桌面按 **F9** 切换键鼠，**F8** 释放或恢复输入，**F11** 切换全屏，**F12** 截图。

需要重新构建时，使用带有 .NET Framework 4 编译器的 Windows 环境运行 `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\viewer\build.ps1`。公开版查看器已完成编译检查，改用环境变量后的实物连接尚未重新测试。
