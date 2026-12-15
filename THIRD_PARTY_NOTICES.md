# 第三方组件与许可说明

[MIT 许可证](LICENSE)适用于 MiniPerf 原创源码和项目自行制作的资源。下列第三方产品及其代码、商标、系统接口和开发工具各自保留原有权利。仓库不提供厂商 SDK、驱动、编译器或独立运行库的下载副本。

## NVIDIA FrameView SDK

完整构建中的 `nvidia.cpp` 使用构建机器上的 `FvSDK.h` 和 `FvSDK_x64.lib`。发行的 EXE 含静态链接的厂商接口代码。自动或逐帧模式调用该来源时，需要目标机器已安装并可用的 NVIDIA FrameView SDK 运行组件。MiniPerf 不安装该服务，也不附带其独立的 DLL 或驱动。

NVIDIA 组件仅供本应用按 NVIDIA 的条款调用。不得从本程序提取该组件另行分发，或移除其版权及专有声明。对该组件的使用和分发适用 *License Agreement for NVIDIA Software Development Kits* 与 *FrameView Supplement*。构建所用版本的补充条款日期为 2020-09-03。可在本机 FrameViewSDK 安装目录下查阅 `EULA.txt`。更多产品信息见 [NVIDIA FrameView](https://www.nvidia.com/en-us/geforce/technologies/frameview/)。

如果不使用 NVIDIA 接口，可以用 `-NoGameSource` 构建。该选项保留硬件监控、进程列表、Windows 轻量计数器和 ETW 帧事件采集。

## Windows 与构建工具

- 程序调用 Windows 的 Win32、GDI、Perflib、ETW 和 WDDM 接口。Windows 系统组件由操作系统提供。
- 完整构建还会链接 Microsoft Visual C++ 工具集中的 x64 栈保护运行库代码。相关部分适用 Microsoft 的许可条款。重新分发时请查阅所用工具集的许可和 [Microsoft 分发说明](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files)。
- 使用 [Zig](https://ziglang.org/) 的 C/C++ 工具链编译。工具链和随附的运行库各自适用其许可。

## 可选温度数据源

在相应硬件上，程序可以查询已有的 ASUS ATKACPI 接口，或读取 Core Temp、HWiNFO 已开放的共享内存。仓库和发行包均不包含这些工具。数据接口资料见[使用与开发手册](docs/guide.md#接口资料)。
