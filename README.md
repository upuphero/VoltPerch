# VoltPerch

![VoltPerch battery and lightning mark](assets/voltperch-wordmark.svg)

[简体中文](README.zh-CN.md) · [Build and test](docs/BUILD.md) · [Device matrix](docs/SUPPORTED_DEVICES.md)

VoltPerch is an offline battery monitor for Windows and macOS. It runs in the Windows tray or Mac menu bar. No account, telemetry or update checks.

## MacBook and desktop Macs

Requires macOS 13 or later on Apple silicon or Intel. Open a successful [macOS Universal build](https://github.com/upuphero/VoltPerch/actions/workflows/macos.yml) and download **VoltPerch-macOS**. Extract the artifact, open the DMG and drag VoltPerch to Applications. The inner ZIP contains the same app. No developer tools are required. These test builds are ad-hoc signed without Apple notarization. Gatekeeper may block launch.

Click the menu bar battery to refresh, pin up to three readings, rename a device or set alerts. The gear opens language, appearance and polling preferences. The Mac version uses IOKit, connected Bluetooth devices, CoreBluetooth, selected USB receivers and GameController. [Mac guide, permission details and limitations](docs/MACOS.md)

## Windows

Click the tray icon to see devices, pin a battery to the taskbar, or change its icon, label, display style and low-battery threshold. Settings include light, dark and system themes, display positioning, monitor selection and polling intervals of 15, 30, 60, 120 or 300 seconds. Startup is opt-in. The default interval is 60 seconds.

### What the number means

Windows Bluetooth properties, standard BLE Battery Service and HID Battery Strength work independently of the manufacturer. Selected Logitech HID++ and Razer mouse/keyboard interfaces also have dedicated readers. Xbox XInput reports four levels. A tilde marks estimates. AirPods readings require a connected device and a matching advertisement. When Windows cannot identify the advertiser, individual batteries may be unavailable. A dash means unknown. A plus after an AirPods component indicates charging. See the [verification matrix](docs/SUPPORTED_DEVICES.md) before assuming model support.

### Get started

Target Windows 11 x64. Windows 10 x64 compatibility is best effort. There is no formal release yet.

1. Open a successful [Windows build](https://github.com/upuphero/VoltPerch/actions/workflows/build.yml) and download the **VoltPerch-x64** artifact while retained. Extract the artifact before using the nested packages.
2. Check the files under `dist` against `SHA256SUMS.txt`. Keep the matching source archive.
3. Extract the portable ZIP and run **VoltPerch.exe**, or use the per-user setup file. The installer and programs are unsigned. The CLI prints a local JSON snapshot with `voltperch-cli.exe --json`. Treat it as private.

Use **Passive only** to avoid active battery queries when wake behavior is uncertain. **Auto** combines available sources. **Active query only** excludes passive advertisements and Windows property readings. Local Bluetooth communication can still occur in passive mode.

### Windows development and privacy

The C11 worker enumerates Windows devices, polls providers and merges readings by identity. The C++17 Win32 UI renders snapshots using Direct2D and DirectWrite. There is no internet client, update service or feedback upload. Preferences live under `%APPDATA%\VoltPerch`. [Privacy](docs/PRIVACY.md) · [Architecture](docs/ARCHITECTURE.md) · [Offline checks](docs/OFFLINE_AUDIT.md)

Run the Windows build workflow for compiled tests, UI smoke checks, package generation and corresponding source. For an independent build with PowerShell 7 and LLVM-MinGW UCRT, run `./build.ps1` from the repository root. See [build instructions](docs/BUILD.md), [test evidence](docs/TEST_REPORT.md) and [performance limits](docs/PERFORMANCE.md).

## Attribution

Independent fork of [Octans](https://github.com/s0ng1v/Octans) by s0ng1v, based on v2.1.33. No affiliation or endorsement. Distributed under [GPL-3.0-only](LICENSE). See [NOTICE](NOTICE), [third-party notices](THIRD_PARTY_NOTICES.md) and [upstream trademark policy](TRADEMARK.md).
