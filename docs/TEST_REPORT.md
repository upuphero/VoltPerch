# Verification

The [Windows workflow](https://github.com/upuphero/VoltPerch/actions/workflows/build.yml) is the authoritative per-revision log. Use the run matching the source commit for current counts and sizes. No test results from Octans are claimed for VoltPerch.

## Recorded runs

- [0d3b2d9](https://github.com/upuphero/VoltPerch/actions/runs/52450820953) passed the Windows build, 174 engine assertions, 23 simulation checks, 28 notification checks and 413 settings checks. The UI exercise made 10 TCP/UDP observations. The GUI smoke checked startup plus six idle observations. No owned sockets were observed.
- [743a123](https://github.com/upuphero/VoltPerch/actions/runs/52451117384) passed 174 engine, 47 simulation, 28 alert and 413 settings checks. The expanded simulation links mock transports into the actual poller to check connection loss, re-insertion, device identity, read modes, deadlines and JSON export.
- Subsequent tests cover the PnP property type and length, and clearing case charging flags. The PR and main runs include these cases. See [PR 1](https://github.com/upuphero/VoltPerch/pull/1/checks).

## Scope

The workflow builds with warnings as errors. tests/test_engine.c retains upstream parser fixtures and adds boundary checks for Bluetooth, GATT, HID, XInput, Razer and Apple identity. tests/test_device_scan.c tests merge state and worker behavior under simulated I/O. The unmodified alert tests cover delivery, retry and recovery. Settings tests exercise taskbar selection, geometry, hit testing and logical 96, 120, 144 and 192 DPI cases.

tests/test_ui.cpp invokes real panel and settings windows with synthetic data, sends Tab and Escape, switches light/English and dark/Chinese, exercises refresh and sends the registered TaskbarCreated message. tests/smoke.ps1 checks CLI JSON, GUI launch and timed exit, samples sockets and records a short idle measurement. The package step compiles but does not install the per-user installer.

Initial development failures included a Windows header target mismatch, stale PnP state accepted as live, and an unused spinner reference. The code was corrected with the assertions enabled.

## Unverified

No physical peripheral, Windows 10 or Windows 11 desktop, multi-monitor move, visible notification delivery, genuine Explorer restart, hardware sleep/resume or coexistence with vendor utilities was tested. Runner window tests do not prove the visual quality of a real shell, taskbar or tray. No local installation, startup change, driver installation, firewall change, packet capture or release took place. See [device evidence](SUPPORTED_DEVICES.md), [offline limits](OFFLINE_AUDIT.md) and [performance](PERFORMANCE.md).
