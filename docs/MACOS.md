# VoltPerch for macOS · Mac 使用说明

## 安装与使用

1. 在 [macOS Universal](https://github.com/upuphero/VoltPerch/actions/workflows/macos.yml) 中选择成功的 main 构建，下载 **VoltPerch-macOS**。解压外层构建包，保留源码包和 SHA256SUMS.txt。需要核对时，在该目录运行 `shasum -a 256 -c SHA256SUMS.txt`。
2. 打开 DMG，将 VoltPerch 拖到“应用程序”。也可在 Mac 上解压内层 Universal ZIP。支持 macOS 13 及以上的 Apple 芯片和 Intel Mac，无需 Xcode、Homebrew 或其他开发工具。
3. 从“应用程序”启动。它显示在屏幕顶部的菜单栏中，默认显示电量最低的设备。单击图标展开面板。用图钉固定最多三个读数，用省略号修改名称和图标。~ 表示估算值，耳机部件后的 + 表示正在充电。
4. 系统请求蓝牙访问时，可按需授权。点击齿轮可选择语言、主题、轮询间隔和仅被动读取。低电量通知和登录时启动默认关闭。启用后，系统可能请求额外批准。
5. 退出后可将应用移到废纸篓。若启用了登录启动，请先在设置中关闭。偏好数据保存在本机。

这是未经 Apple 公证的临时签名测试包。macOS 可能阻止打开。请核对来源和完整性，参阅 [Apple 关于安全打开应用的说明](https://support.apple.com/102445)。不要为此关闭系统安全保护。

## Installation

Use the successful main build linked above. Unpack the outer artifact, verify the checksums and drag the app from the DMG to Applications. The inner ZIP contains the same app. The universal Mach-O targets macOS 13 and newer on Apple silicon and Intel. No developer tools or additional runtimes are needed. The app uses an ad-hoc signature. There is no Developer ID or Apple notarization. Gatekeeper can prevent launch.

The menu bar shows the lowest available level unless you pin devices. Click the battery to customize the display. Use Command-R to refresh or Command-comma for settings while the popover is open. Alerts and login startup are opt-in. If you enable launch at login, disable it before deleting the app.

## Readers and limits

| Reader | Data and safety boundary |
| --- | --- |
| Bluetooth Classic and Apple peripherals | Only connected rows with valid addresses and battery fields in the local system Bluetooth report. IOKit reads BatteryPercent where available. Report keys vary by OS. |
| Standard BLE | CoreBluetooth [system-connected peripherals](https://developer.apple.com/documentation/corebluetooth/cbcentralmanager/retrieveconnectedperipherals%28withservices%3A%29) with service 180F. The app opens a local connection to read 2A19 and subscribes when supported. Discovery times out after eight seconds. Multiple batteries use the lowest valid reading. |
| AirPods | Uses left, right and case fields when published. A short scan also accepts Apple 004C / 07 payloads only for a known model and an exact connected CoreBluetooth identifier. Address rotation or unavailable identifiers can prevent component readings. |
| Standard HID | Reads declared Battery Strength elements (page 6, usage 32) through IOKit. Protected input interfaces may be inaccessible. |
| Logitech | Shared HID++ 1.0 register and 2.0 feature parsers. Only known USB receiver IDs or mapped devices exposing dedicated vendor collections. Slot numbers distinguish paired devices. Some Macs expose a combined collection that does not qualify. |
| Razer | Shared mouse and keyboard allowlist, exact USB feature length, interface and response checks. No headset or configuration commands. |
| Controllers | Apple's GameController battery level and charging state, when provided. Readings are marked estimated. XInput itself is Windows-specific. Controller identifiers are session-scoped. |

Matching IDs are merged. Names alone are never treated as identity. A device can appear twice if macOS provides unrelated Bluetooth, CoreBluetooth and USB identifiers. Battery fields may be absent or stale at the OS level. No real peripheral model is certified. Hardware access, battery accuracy, sleep behavior, physical menu bar placement, delivery of notifications and login registration require testing on a Mac.

## Privacy, build and distribution

The application has no internet client, telemetry, account or online update check. It launches only its bundled executable for isolated HID polling and the system's /usr/sbin/system_profiler with fixed Bluetooth-only arguments. Results travel through local pipes. Raw JSON, report bytes and keystrokes are not logged. Identification, aliases, pins and preferences stay on the Mac. Enable **Passive only** to skip direct HID and BLE requests. It still reads system properties. Some devices may wake in normal mode.

The workflow runs `bash macos/build.sh` on a GitHub-hosted Mac. It compiles the shared C files and the Objective-C IOKit bridge, links Swift/AppKit/SwiftUI for arm64 and x86_64, runs native tests and combines both architectures using lipo. It checks direct library dependencies, validates the bundle signature, creates ZIP and DMG packages and includes the corresponding Git source archive and checksums. Retain the source alongside redistributed binaries. The extra preview artifact uses synthetic device data.
