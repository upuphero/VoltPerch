# Offline audit

Scope covers the current runtime tree, the desktop and CLI PE files, and sampled process endpoints on a Windows Actions runner. Development downloads and source history are outside the runtime. The installer contains local copy, shortcut and startup-cleanup operations. It has not been executed on an end-user machine.

## Source review

Removed GitHub and AtomGit update clients, version lookup, installer downloads, update timers, feedback UI, Feishu posting and credential generation, GitHub ticket links, agent prompts, raw diagnostics and unrestricted rule-based probes. Removed the download count workflow. About contains local text. No runtime browser or process-launch fallback was found. The task XML namespace is not a transport.

All dynamic loads use system32. combase.dll and bthprops.cpl supply local Bluetooth and WinRT activation. xinput1_4.dll and xinput9_1_0.dll resolve XInputGetBatteryInformation where present. imm32.dll, shcore.dll and oleacc.dll serve input-method, DPI and Explorer accessibility functions. ole32.dll and oleaut32.dll serve the local Task Scheduler. The removed RFCOMM provider was the Winsock user. None of the retained paths needs Winsock.

## Reproduction

Run tests/check_offline.ps1 after build.ps1. It inspects the source, PE imports, ASCII and UTF-16 strings. It excludes tests, workflow scripts, license text, Markdown, history, source comments and the Task Scheduler namespace. Inspect late binding with verbose output and review newly introduced call sites manually. CI also samples TCP and UDP endpoints during the UI exercise and desktop smoke.

The shared direct imports are HID.DLL, BluetoothApis.dll, SETUPAPI.dll, CFGMGR32.dll, KERNEL32.dll and the UCRT api-ms-win-crt contracts for stdio, string, convert, locale, runtime, heap, private, math and environment (l1-1-0.dll). The GUI adds ADVAPI32.dll, USER32.dll, dwmapi.dll, ole32.dll, WINMM.dll, DWrite.dll, d2d1.dll, GDI32.dll and SHELL32.dll.

Static checks do not establish absolute absence of network activity. Endpoint snapshots can miss short-lived connections, do not capture packets and cannot attribute every OS service request to the originating process. Local radio activity remains intentional.
