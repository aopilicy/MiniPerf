<p align="center">
  <img src="docs/images/cover.png" alt="性能小窗 MiniPerf。暖白面板展示 CPU 和 GPU 温度、内存与各核利用率，哑光黑浮窗展示游戏帧率。" width="100%">
</p>

<p align="center">
  <strong><a href="https://github.com/aopilicy/MiniPerf/releases/latest/download/MiniPerf.exe">下载 MiniPerf.exe · Windows 11 x64</a></strong>
  &nbsp; · &nbsp; <a href="https://github.com/aopilicy/MiniPerf/releases/latest">版本说明与校验值</a>
  &nbsp; · &nbsp; <a href="docs/guide.md">使用手册</a>
  &nbsp; · &nbsp; <a href="#自己编译">自己编译</a>
</p>

# 性能小窗 · MiniPerf

电脑突然变慢时，打开小窗，看过去一分钟温度和占用怎么变，找出当时最忙的进程。打游戏时，按 <kbd>Ctrl</kbd> + <kbd>G</kbd>，只把一个黑色浮窗留在屏幕上。

**下载一个 EXE，双击运行。** v1.2.2 的文件大小约 200 KiB。普通使用无需安装、联网或管理员权限。程序不装驱动，不设置开机自启，曲线只保存在内存里。

## 平时看整机

[查看主面板原图](docs/images/cores.png)

- **CPU**　点击曲线切换温度和利用率。在「CPU 核心」页查看每个物理核心的负载和估算频率。
- **GPU**　点击显卡名称切换核显和独显。查看温度、繁忙程度和显存占用。
- **内存**　查看已用和可用容量。悬停在曲线上，回看对应采样时刻的读数和繁忙进程。
- **迷你窗**　按 <kbd>Ctrl</kbd> + <kbd>M</kbd> 收起曲线和列表。右键可以切换 1、2、5 秒刷新，或暂停采样。

<p align="center"><img src="docs/images/mini.png" width="480" alt="迷你窗口只显示 CPU、GPU 和内存的关键读数"></p>

> 温度读取取决于设备。部分华硕机型可直接读取 CPU 整体温度。分核温度需要 Core Temp 或已开启共享内存的 HWiNFO 提供数据。GPU 温度由显卡驱动提供。读不到的项目会显示横线。

## 游戏里看单个进程

点「游戏模式」，浮窗会自动寻找正在运行的游戏。切到聊天、浏览器或桌面时，**监控目标仍是刚才的游戏**。游戏暂停渲染时会显示横线，恢复后继续更新。FPS 属于左上角这个进程，硬件占用和温度反映整机及所选显卡。

- **智能**　默认自动识别常见游戏窗口。切到另一款能识别的游戏后切换目标。游戏退出后重新寻找。
- **锁定**　点击「智能」固定当前游戏，同时开两款游戏时也不会跳转。再点「锁定」恢复智能识别。
- **指定进程**　如果没找到游戏，右键浮窗选择「从进程列表选择…」，再右键实际渲染进程，选择「在游戏模式中查看帧率」。想追踪所有应用时才需要开启「跟随所有前台应用」。

**底部的「自动」负责选择帧率数据源。** 先用 Windows 计数器。检测到游戏在渲染但计数器无效时，自动尝试 Windows 帧事件和本机已有的 NVIDIA FrameView。右下角标出当前来源，首次连接可能需要几秒。

| 自动选择系统计数器 | 自动选择逐帧数据 |
|:---:|:---:|
| <img src="docs/images/light.png" width="390" alt="自动模式使用 Windows 计数器，显示 FPS 和 30 秒均值"> | <img src="docs/images/frames.png" width="390" alt="自动模式使用 FrameView，显示 FPS、1% Low 和帧时间"> |
| 保留最近 30 秒的平均帧率和当前平均帧时间。 | 按当前进程和交换链整理每帧时间戳，显示 1% Low 和逐帧曲线。 |

想限制额外开销时点「轻量」，只读系统计数器。要直接看逐帧曲线时点「逐帧」。窗口化或无边框游戏更适合桌面浮窗，独占全屏可能遮住它。图中为 1.2.1 的自建测试窗口，1.2.2 顶部的默认目标模式改为「智能」。

如果仍然显示横线，点击左上角查看完整进程名和 PID，确认选中了实际游戏进程。右键可选「重新检测帧率」。驱动、系统权限和游戏呈现方式都会影响可用性。[查看采集条件和排查方法](docs/guide.md#游戏模式)

右键浮窗可以开启鼠标穿透。按 <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>G</kbd> 恢复操作。按「返回」退出游戏模式。

## 找到占用最高的进程

按 <kbd>Ctrl</kbd> + <kbd>F</kbd> 搜索进程名或 PID，点击 CPU、内存或 GPU 表头排序。右键某一行，可以锁定这个进程的帧率，或选择「结束进程…」。

<details>
<summary>查看右键菜单与结束进程说明</summary>

<img src="docs/images/process.png" width="800" alt="两个同名测试进程，右键菜单列出目标 PID 和可用操作">

强制结束可能丢失未保存的内容。程序会显示名称和 PID，请核对后再确认。执行前还会检查进程启动时间。小窗不会为此请求提权，也不会结束自身、其他账户、其他会话或受保护的进程。

</details>

## 它占多少内存？

在一台 Windows 11 笔记本上，v1.2.0 的轻量游戏浮窗连续采样约 24 秒，**小窗工作集约 16.7 MiB，平均 CPU 占用约 0.05%**。测试使用 Core Ultra 9 275HX、RTX 5090 Laptop、64 GB 内存和自建 OpenGL 渲染窗口。

逐帧模式会有额外开销。作为参考，v1.1 的测试中，小窗和 NVIDIA 辅助进程的工作集合计约 201–202 MiB，专用工作集合计约 70–71 MiB。工作集相加可能重复计算共享页。不同配置下的实际占用会变化。[查看测试方法和各模式数据](docs/guide.md)

## 自己编译

在 Windows x64 上使用 PowerShell 7 和 Zig 0.14.1。把 `zig.exe` 加入 PATH 后，在仓库根目录运行以下命令，即可构建只使用 Windows 帧源的版本并运行帧率测试。

```powershell
.\build.ps1 -NoGameSource
.\tests\run.ps1
```

生成文件为 `bin\性能小窗.exe`。要编译含 NVIDIA FrameView 支持的版本，还需本地的 NVIDIA FrameView SDK 开发文件和 Microsoft Visual C++ x64 工具集。详见[完整构建步骤](docs/guide.md#编译说明)。

## 反馈与许可

如果读数异常，欢迎[提交 Issue](https://github.com/aopilicy/MiniPerf/issues/new)，附上 Windows 版本、硬件型号、显卡驱动版本及复现步骤。请先遮挡截图里与问题无关的进程和个人信息。

原创源码使用 [MIT 许可证](LICENSE)。第三方组件适用各自的[许可条款](THIRD_PARTY_NOTICES.md)。
