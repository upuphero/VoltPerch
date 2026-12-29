# Performance sample

[Windows Actions run 52450820953](https://github.com/upuphero/VoltPerch/actions/runs/52450820953) · revision 0d3b2d9 · Windows 2025 x64 · LLVM-MinGW UCRT 20261215. This is a short, hardware-free runner sample. It cannot establish typical desktop usage.

| Metric | Observation | Target |
| --- | ---: | ---: |
| GUI executable | 409,600 bytes | under 2 MB |
| CLI executable | 64,512 bytes | — |
| Idle CPU, normalized to runner logical processors | 0% measured delta | under 0.1% |
| Private working set, final sample | 2,801,664 bytes | under 10 MB |
| Private commit, six-sample mean | 4,034,560 bytes | under 20 MB |

tests/smoke.ps1 starts a silent process with an isolated profile, waits five seconds, samples private memory six times with 1.2 s sleeps, then obtains private working set through Win32_PerfFormattedData_PerfProc_Process. Processor time is divided by elapsed wall time and logical processor count. Zero means the CPU time delta was below measurement resolution during the window. It does not cover a full default polling interval. The runner may have no interactive Explorer tray, paired hardware or active taskbar capsules.

The GUI baseline was 1,054,720 bytes. Removed code and assets account for most of the size change. VoltPerch releases idle panel and tray render resources. It does not empty the process working set. A connected-device study should include several polling cycles, open-panel activity, suspend/resume, multiple displays and first-run latency.
