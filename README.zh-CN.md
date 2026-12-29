# VoltPerch

![VoltPerch 电池闪电标志](assets/voltperch-wordmark.svg)

[English](README.md) · [构建与测试](docs/BUILD.md) · [设备与验证状态](docs/SUPPORTED_DEVICES.md)

VoltPerch 是一款离线运行的外设电量监控工具，支持 Windows 托盘和 macOS 菜单栏。无需账号，没有遥测和自动更新。

## MacBook 和其他 Mac

支持 macOS 13 及以上版本，Apple 芯片与 Intel 共用同一个安装包。打开 [macOS Universal 构建](https://github.com/upuphero/VoltPerch/actions/workflows/macos.yml) 的成功记录，下载 **VoltPerch-macOS**。解压后打开 DMG，将 VoltPerch 拖入“应用程序”。内层 ZIP 也包含相同的应用，任选一种即可。无需安装开发工具。测试包使用临时签名，未经过 Apple 公证，系统可能阻止首次启动。

单击菜单栏电池图标即可刷新、固定最多三个读数、修改设备名称和图标。齿轮按钮可设置语言、外观、轮询间隔、登录启动和低电量提醒。Mac 版通过 IOKit、系统蓝牙信息、CoreBluetooth、部分 USB 接收器和 GameController 获取读数。详见 [Mac 使用说明与限制](docs/MACOS.md)。

## Windows

单击托盘图标可打开设备面板。在设备菜单中可固定设备、更换图标、设置别名、调整电量显示和低电量提醒。支持深色、浅色和跟随系统主题，以及任务栏位置和显示器选择。

默认不开机启动，每 60 秒轮询一次。可选 15、30、60、120 或 300 秒，也可手动刷新。主目标为 Windows 11 x64，尽量兼容 Windows 10 x64。

### 设备与读数

通用路径包括 Windows 蓝牙属性、BLE 标准电量服务和 HID Battery Strength。部分罗技 HID++ 和雷蛇无线鼠键支持专用电量查询。Xbox XInput 只提供四档电量。估算显示带有 ~ 标记，未知值显示为短横线。AirPods 各部件读数后的 + 表示该部件正在充电。AirPods 分耳和充电盒电量需要匹配已连接设备的广播。地址随机化时可能无法确认归属。实际覆盖范围请查看[设备矩阵](docs/SUPPORTED_DEVICES.md)。

在设置中选择自动、仅被动监听或仅主动查询。如果担心查询唤醒外设，建议选仅被动监听。该模式仍会使用本地蓝牙和 Windows 设备接口。

### 使用方法

目前没有正式 Release。可在 [GitHub Actions](https://github.com/upuphero/VoltPerch/actions/workflows/build.yml) 的成功运行记录中下载保留期内的 VoltPerch-x64 构建产物。

1. 解压产物，按照 dist 目录的 SHA256SUMS.txt 核对文件，保留对应源码包。
2. 解压便携包后启动 VoltPerch.exe，或使用仅为当前用户安装的 Setup。程序和安装包未经代码签名。
3. 在命令行运行 `voltperch-cli.exe --json` 可读取本机快照。输出可能包含设备标识，请勿直接公开。

### Windows 架构与隐私

C11 后台线程通过 Windows 原生接口读取电量并按设备身份去重。Win32、Direct2D 和 DirectWrite 构成 C++17 界面。程序没有联网更新、遥测或反馈上传。偏好保存在 `%APPDATA%\VoltPerch`，不需要额外服务和驱动。

通过 Windows build 工作流执行编译、测试、离线检查和打包。自行构建需要 PowerShell 7 和 LLVM-MinGW UCRT，在仓库根目录执行 `./build.ps1`。详见[构建说明](docs/BUILD.md)、[验证报告](docs/TEST_REPORT.md)、[性能记录](docs/PERFORMANCE.md)和[隐私说明](docs/PRIVACY.md)。

## 许可与致谢

本项目独立衍生自 s0ng1v 的 [Octans](https://github.com/s0ng1v/Octans) v2.1.33，与上游没有隶属或背书关系。遵循 [GPL-3.0-only](LICENSE)。参见 [NOTICE](NOTICE)、[第三方声明](THIRD_PARTY_NOTICES.md)和[上游商标说明](TRADEMARK.md)。
