# Local data and radios

VoltPerch has no account, update check, analytics client, upload endpoint, crash submission, remote rule set or browser link. GitHub is used for development and distribution. The program runs without internet access.

## macOS

The Mac app reads the Bluetooth section of the built-in system profiler and keeps connected rows with battery data. It calls a separate copy of its own executable for isolated HID reads. These calls use fixed arguments, pipes and deadlines. The profiler output can include hardware addresses and disconnected devices. Raw output is discarded in memory. Pinning, names and icons can store local device identifiers in the io.github.upuphero.VoltPerch preferences domain.

Direct Bluetooth reads are limited to peripherals reported by CoreBluetooth as system-connected. A short advertisement scan is used only when a connected AirPods candidate is present. Other advertisements are ignored. Passive mode skips these scans, GATT connections, HID++ and Razer requests. It still reads local system information and the system controller battery API. No app account, remote resources or cloud service is used.

## Windows

Windows device interfaces expose names, hardware identifiers, battery properties and connection status. The engine uses these locally for deduplication and preferences. The CLI emits device IDs and names on stdout. Do not publish its raw output. There is no automatic packet log or diagnostic export. Bluetooth advertisements are decoded in memory. No keyboard activity hook or arbitrary HID command facility is installed.

Settings and aliases are kept in %APPDATA%\VoltPerch\config.ini. No persistent log or cache is needed. The per-user installation lives in %LOCALAPPDATA%\Programs\VoltPerch. Startup is off by default. Enabling it requests a per-user scheduled task with a Run-key fallback. Uninstallation requests removal of that startup entry and leaves preferences intact.

Auto can send battery and identity queries over local devices. Passive only skips active GATT value reads, HID Feature reads, HID++, Razer and XInput queries. Windows enumeration, connection checks, notification registration and local radio listening still occur. Select this mode for wake-sensitive devices. No mode changes pairing, key mappings, DPI, lighting or firmware.
