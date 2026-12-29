# Architecture

The Win32 message thread owns tray, panel, settings and taskbar windows.
app/app_main.c serializes refresh, suspend, resume and hotplug on a worker.
C11 providers produce readings. The merge layer owns device identity, aliases,
timestamps and sleep state. The worker hands snapshots to the C++17 UI via
include/octans_ui_api.h. The CLI shares the C engine without a window.
Internal octans_ names retain upstream source continuity. They are not IPC names.
