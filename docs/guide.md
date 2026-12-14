# 性能小窗使用与开发手册

[返回项目首页](../README.md)  ·  [下载最新版](https://github.com/aopilicy/MiniPerf/releases/latest)

## 右键菜单

- 右键面板空白处，或者点标题栏的“实时”，可选 1、2、5 秒刷新间隔，也可暂停、置顶、切换窗口或退出小窗。使用方向键选择，Esc 收起。
- 在“进程”页搜索名称或 PID，点表头排序。右键某一行可以锁定该进程的游戏帧率，或者选择“结束进程…”。
- 结束前会再显示进程名和 PID。请先保存工作。只有点红色的“强制结束”才会执行。Esc、回车和“取消”都会撤销本次操作。
- 小窗会核对 PID 和进程启动时间，只处理选中实例。列表刷新、同名程序及 PID 复用不会改变目标。当前账户没有权限时不会提权重试。关键进程、受保护进程、其他会话或其他账户的进程以及本程序自身不开放结束操作。

## 游戏模式

1. 点标题栏“游戏模式”，然后切换到游戏。左上角的文件名标明帧率属于哪个进程。也可以直接右键游戏进程，选择“在游戏模式中查看帧率”。有单独启动器的游戏请选正在渲染的游戏进程。
2. 浮窗上方的“跟随”会追踪前台应用。点它可改成“锁定”，切换到聊天窗口时仍看原游戏。锁定后再次点它恢复跟随。点进程名或右键浮窗可以查看 PID。
3. 默认使用“轻量”，从 Windows 显示驱动的进程计数器读取帧数变化。显示近一秒的帧率、最近最多 30 秒的平均帧率及平均每帧毫秒数。图中每个点是一个采样时间段的平均帧时间。不同显卡、呈现方式和系统版本支持程度不同。
4. 如果 FPS 一直为横线，或要看 1% Low，点底部“逐帧”。此时会调用本机已有的 NVIDIA FrameView SDK。它会启动额外的厂商服务和进程，内存开销高于轻量模式。切回轻量、返回主面板、目标退出或关闭程序时会释放本次会话。若其他应用仍在使用服务，服务可能继续运行。
5. 逐帧模式按进程和活跃交换链取提交帧，使用原始时间戳去重。把最近约一秒内的帧间隔取平均值，用 1000 除以这个毫秒数得到 FPS。1% Low 取近 30 秒内最慢 1% 帧的平均间隔再换算为 FPS，少于 100 个有效间隔时显示横线。曲线保留最近 96 个帧间隔。驱动分批提供数据，显示会有一定延迟。
6. FPS 反映选中进程的画面提交情况。游戏内计数、显示器最终显示和开启插帧后的读数可能不同。CPU、GPU、内存、显存和温度仍是整机及所选显卡的读数。
7. 拖动浮窗空白处可移动。右键开启鼠标穿透后，用 Ctrl + Shift + G 恢复。若该组合键已被占用，穿透功能会自动禁用。浮窗适用于窗口化和无边框窗口，独占全屏或受限制的游戏可能看不到浮窗。程序不向游戏注入代码。
8. 点“返回”或让小窗获得焦点后按 Esc 即可退出游戏模式。下次进入仍从轻量模式开始。未运行小窗时也可以用命令行参数 `--game` 或 `--mini` 启动相应模式。

## 日常监控

- 点 CPU 或 GPU 曲线，在温度和利用率之间切换。曲线保存最近最多 60 秒的读数。悬停可查看采样时刻及该次占用较高的进程。点显卡标题可选择显卡，默认选择专用显存最大的一块。
- CPU 利用率由采样期间各逻辑处理器的忙碌时间计算，进程按整机算力折算。“CPU 核心”展示各物理核心的利用率和估算频率。P 核为性能核，E 核为能效核。
- 部分华硕机型通过固件查询提供一项 CPU 温度。没有单独的每核温度时，程序只显示整体温度和各核利用率。若系统已经运行 Core Temp 或开启 HWiNFO 共享内存，程序可以读取其提供的分核温度。分核温度按传感器自己的编号排列。
- GPU 利用率取所选显卡最繁忙的引擎。各进程的 GPU 数值不能简单相加。显卡温度由显卡驱动报告。核显没有返回有效温度时显示横线。
- 内存按系统可用的物理容量计算。页脚的“本程序”显示小窗总工作集，进程表显示专用工作集。图中各列的短条相对该列最大值。界面的 MB 和 GB 按 1024 进制换算。
- 程序只在内存中保存曲线，不写监控日志。厂商服务自行维护的诊断文件由厂商管理。

| 组合键 | 功能 |
| --- | --- |
| Ctrl + G | 进入或退出游戏模式 |
| Ctrl + Shift + G | 游戏浮窗的鼠标穿透开关，游戏模式中可全局使用 |
| Ctrl + M | 切换迷你窗 |
| Ctrl + T | 置顶或取消置顶 |
| Ctrl + F | 搜索进程或 PID |
| 空格 | 暂停或继续普通采样 |
| Tab、左右方向键 | 在进程和 CPU 核心页之间切换 |
| F1 | 数据说明 |
| Esc | 取消、关闭菜单、清空搜索或返回主面板 |

除穿透开关外，快捷键在小窗获得焦点时生效。迷你窗和游戏模式默认置顶，并停止轮询进程列表。

## 1.1 版的资源占用测试，供参考

测试主机为 Windows 11 x64，Core Ultra 9 275HX，24 个物理核心，RTX 5090 Laptop，64 GB 内存，150% 屏幕缩放。每秒刷新一次硬件读数。下面的内存数据使用 1024 进制，CPU 为小窗自身消耗的处理器时间占整机的比例。

| 场景 | 小窗平均工作集 | 小窗平均 CPU | 测试时长 |
| --- | --- | --- | --- |
| 启动后的主面板 | 22.26 MB | 0.051% | 约 45 秒 |
| 迷你窗 | 16.24 MB | 0.007% | 约 45 秒 |
| 游戏浮窗，轻量 | 16.26 MB | 0.054% | 约 33 秒 |
| 游戏浮窗，逐帧 | 25.63 MB | 0.092% | 约 74 秒 |

逐帧期间另有 NVIDIA 辅助进程。两次取样中，小窗与这批进程的总工作集相加约为 201 至 202 MB，其中专用工作集合计约为 70 至 71 MB。总工作集包含可能重复计入的共享页，不能直接等同于新增物理内存。表中 CPU 未计入这些辅助进程。切回轻量或返回主面板后，小窗会释放逐帧会话。重复切换测试中，服务均自动停止，返回的主面板约占 29 MB。其他程序也在使用同一服务时，退出情况可能不同。

日常模式用正式版测试。游戏模式用同一份源码编译的测试版，在后台显示并绘制实际浮窗。测试同时运行自建的 OpenGL 和 Direct3D 渲染窗口，分别设为 75 和 120 FPS。轻量模式能读到前者的帧数变化，后者需要逐帧模式。锁定后者的 70 次采样均在目标值上下 3 FPS 内，1% Low 均有读数。实际游戏、驱动、负载和窗口大小都会影响结果。

右键菜单已实测间隔切换、显卡切换、固定目标及键盘操作。结束进程用自建的同名程序验证，覆盖取消、目标自行退出、确认后只结束选中实例、暂停列表操作及误双击保护。正式版没有测试窗口命令或截图导出功能。程序未做数字签名。

## 编译说明

日常使用只需下载 [Release](https://github.com/aopilicy/MiniPerf/releases/latest) 里的 EXE。

使用 Windows x64、PowerShell 7 和 Zig 0.14.1。构建完整版还需本机 NVIDIA FrameView SDK 的 Public_Release 头文件和 FvSDK_x64.lib，以及 Microsoft Visual C++ 的 x64 libcmt.lib。已在 14.44 版工具集上测试。源码包不附带厂商 SDK、Microsoft 库或编译器。

```powershell
.\build.ps1 -Zig 'D:\tools\zig\zig.exe' -CrtPath 'D:\tools\msvc\lib\x64'
```

-CrtPath 指向存放 libcmt.lib 的目录。使用带 VCToolsInstallDir 的 Visual Studio 开发者终端时可省略。默认 SDK 目录是 C:\Program Files\NVIDIA Corporation\FrameViewSDK\SDK\Public_Release，可以用 -SdkPath 修改。

只编译常规面板和 Windows 轻量采集时可运行下列命令，逐帧选项会提示数据源不可用。

```powershell
.\build.ps1 -Zig 'D:\tools\zig\zig.exe' -NoGameSource
```

生成文件在 bin 目录内。-Probe 用于构建硬件读取诊断程序，-Test 用于构建带测试消息入口的隔离版本。测试版只能对名为 MeterFrameTest.exe 的临时程序执行结束操作。

- 采样线程和绘图逻辑分开。游戏状态下暂停进程枚举。轻量源按同一进程下各显示源的帧计数变化取最大值，不相加。微软的 [WDDM 进程帧计数结构](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-d3dkmt_querystatistics_process_vidpnsource_information)标注为系统保留，因此不能保证跨系统和驱动版本可用。无有效计数时留空。
- 可选逐帧读取经 NVIDIA SDK 的公开接口进行。仅显式选“逐帧”时启用 eFrame 指标并打开帧数据管道。在内存中筛选选定 PID 并去除重复时间戳。时间窗口限 30 秒，最多 32768 条。退出时停止和销毁会话，不强制关闭厂商服务。
- 程序使用 Win32 和 GDI 绘图。右键菜单使用独立的原生弹出窗口。进程表只记录实际绘制出来的行作为右键选择依据。在同一个句柄上核对目标创建时间并提交单次结束请求。
- tests 目录含独立的帧率计算测试及特定华硕测试机的硬件回归测试，后者包含本机型号和核心数假设。运行 tests\run.ps1 时指定 -Zig 参数，默认只跑帧率测试。加上 -ThisComputer 才会执行特定机型测试。

## 接口资料

- [微软关于任务管理器 CPU 统计更新的说明](https://blogs.windows.com/windows-insider/2025/08/14/releasing-windows-11-build-26100-5061-to-the-release-preview-channel/)和 [GPU 引擎统计说明](https://devblogs.microsoft.com/directx/gpus-in-the-task-manager/)。
- 微软的 [Perflib 读取接口](https://learn.microsoft.com/en-us/windows/win32/perfctrs/using-the-perflib-functions-to-consume-counter-data)与 [WDDM 性能数据结构](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-_d3dkmt_adapter_perfdata)。
- 华硕 CPU 温度查询常量可对照 [G-Helper 的 ASUS 接口定义](https://github.com/seerge/g-helper/blob/main/app/AsusACPI.cs)。温度共享格式可对照 [Core Temp 开发者资料](https://www.alcpu.com/CoreTemp/developers.html)与 [HWiNFO SM2 结构说明](https://github.com/david-morgenstern/hwinfo-mcp/blob/main/src/hwinfo_mcp/shared_memory.py)。
