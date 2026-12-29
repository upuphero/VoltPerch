# Upstream audit

Public fork of https://github.com/s0ng1v/Octans, main and latest stable
v2.1.33 both at 815731f14d1c066c143f3461650257281a36106d, 2026-12-28
15:52:29 +0800. The unchanged tree contains 85,583 lines of tracked C, C++,
headers and inc files including tests. GPL-3.0-only with separate trademark policy.

PowerShell 7.6.9, LLVM-MinGW UCRT 20261215 x64, clang 23.1.8.
The sandbox denied SetThreadDesktop (5). A normal user build with feedback
credentials unset passed. CLI 15, engine 10,348, Misiom 80, updater 19,
alerts 28, settings 409 and simulated scan 3,831. Compatibility script compared
1,010 rows separately. GUI 1,054,720 bytes, CLI 416,768. GUI imports

- HID.DLL
- SETUPAPI.dll
- CFGMGR32.dll
- ADVAPI32.dll
- USER32.dll
- api-ms-win-crt-stdio-l1-1-0.dll
- api-ms-win-crt-string-l1-1-0.dll
- api-ms-win-crt-convert-l1-1-0.dll
- api-ms-win-crt-locale-l1-1-0.dll
- api-ms-win-crt-runtime-l1-1-0.dll
- api-ms-win-crt-time-l1-1-0.dll
- api-ms-win-crt-heap-l1-1-0.dll
- api-ms-win-crt-private-l1-1-0.dll
- KERNEL32.dll
- api-ms-win-crt-math-l1-1-0.dll
- dwmapi.dll
- ole32.dll
- api-ms-win-crt-environment-l1-1-0.dll
- WINMM.dll
- DWrite.dll
- d2d1.dll
- GDI32.dll
- SHELL32.dll

The original desktop program was never launched. Import checks alone miss
ui_updater and ui_feedback_send, which resolve network APIs dynamically.
About launches URLs, settings offers diagnostics, prompt and ticket windows.
build.ps1 synthesizes a credential header. latest.json and the badge workflow
belong to the original distribution. Optional private fonts are missing.

app_main coordinates hotplug, raw input, suspend, worker and startup.
engine.c ties discovery, scheduling, capture, rules, broad scanning and
vendor dispatch to merge.c. family_request.c mixes read-only Razer 90-byte
commands with audio and other providers. prototable.h uses encoded entries and
wildcards. HID++ lives separately but shares frame, merge and HID transport.
Bluetooth groups PnP properties by identity and checks live connections via
WinRT and Classic APIs. rose.c loads Winsock for local RFCOMM. Apple scanning
uses BLE advertisements and signal proximity. No direct standard GATT
service reader was found. XInput resolves battery APIs dynamically.
The original UI draws taskbar overlays and tray icons with Direct2D/DirectWrite,
uses per-user scheduled tasks with Run fallback and manually trims working sets.
