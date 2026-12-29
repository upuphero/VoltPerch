# Architecture

## Shared code and macOS

engine/frame.c, engine/*_packets.c and core/hid_percent.c provide portable C calculations and packet parsing. macos/HID.m adapts IOKit to the shared C code. Bluetooth.swift and Battery.swift read and normalize Bluetooth data. Monitor.swift merges snapshots, handles preferences and alerts, and feeds a SwiftUI panel hosted by AppKit. See [macOS](MACOS.md).

## Windows process boundaries

VoltPerch.exe owns a per-session mutex and a hidden control window. The main Win32 message thread owns the Direct2D/DirectWrite panel, settings, theme, tray icons, alerts and taskbar overlays. A worker serializes discovery, suspend/resume, hotplug changes, timed polls and manual requests. A polling mutex also coordinates the CLI. No service or driver is installed.

The C/C++ boundary is include/octans_ui_api.h. Internal octans_ symbols retain upstream continuity. Paths, scheduled task names, window classes, mutexes and application messages use VoltPerch. The desktop and CLI share a C engine. The CLI only prints snapshots. Settings and aliases use the per-user INI file.

## Reading pipeline

- core/bluetooth.c groups PnP records by address, validates DEVPKEY_Bluetooth_Battery and checks WinRT, Classic and PnP connection evidence. A cached property alone is insufficient.
- core/gatt.c opens standard Battery Service interfaces and registers for characteristic changes. The Windows API accepts a service handle with no parent argument ([GetCharacteristics](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattgetcharacteristics)). Notification callbacks publish timestamp and value atomically. Scans consume recent values. Active reads have a 1.2 second caller deadline. A delayed request retains its storage and duplicated handle. No parallel retry starts while it is outstanding.
- core/ble_adverts.c and engine/airpods.c consume passive Continuity advertisements. The latest matching packet must be at most ten seconds old when selected. Omitted components are unknown. No encrypted payloads are decoded.
- core/hid_enum.c opens metadata handles with shared access, resolves USB parent keys or Bluetooth addresses, and falls back to an interface path hash. core/hid_parse.c uses declared logical ranges. Only battery-capable input collections retain read handles. engine/hidpp.c and engine/family_request.c implement battery/identity commands. core/xinput.c queries slots without reading controller input.
- engine/merge.c selects one reading per ID. Apple component data outranks vendor data, then GATT, standard HID and PnP. Equal-priority reports use the lower level. A missed Bluetooth or XInput reading clears the record on a due scan. A missed HID reading becomes a cached sleeping record and ages out. Per-slot deadlines and a bounded failure cache avoid repeatedly probing silent devices.
- The UI receives immutable snapshots. Persistent aliases are keyed by identity. The CLI also reports the source, estimated flag, coarse level, stale flag and monotonic timestamp. A negative percentage means unknown.

## Operational limits

The engine caps visible devices at 32 and enumerates up to 128 HID interfaces. It holds up to 16 GATT service subscriptions and 16 standard input listeners. Notifications are consumed on a scan. The program does not write the Bluetooth client configuration descriptor. When the OS cannot deliver notifications, Auto can fall back to direct reads. A synchronous Windows enumeration or driver call can still delay discovery. See [device limits](SUPPORTED_DEVICES.md).
