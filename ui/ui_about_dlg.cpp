#include "ui_about_dlg.h"
#include "octans_version.h"

namespace octans_ui {
void ShowAboutDialog(HWND owner) {
    MessageBoxW(owner, L"VoltPerch\nVersion " OCTANS_VERSION_WSTR
        L"\nOffline Peripheral Battery Monitor\nGPL-3.0-only\n\n"
        L"Built on the open-source Octans project by s0ng1v.\n"
        L"Independent community fork.\nNo telemetry. No internet connection required.",
        L"VoltPerch", MB_OK | MB_ICONINFORMATION);
}
}
