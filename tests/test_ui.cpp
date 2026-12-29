#include "../ui/ui_panel.h"
#include "../ui/ui_settings_dlg.h"
#include <cstdio>
#include <cstring>

using namespace octans_ui;
static int opened, refreshes;
static void CALLBACK exercise(HWND, UINT, UINT_PTR timer, DWORD) {
    HWND settings = GetState().active_settings_hwnd;
    if (!IsWindow(settings)) return;
    KillTimer(nullptr, timer);
    ++opened;
    for (int i = 0; i < 14; ++i) SendMessageW(settings, WM_KEYDOWN, VK_TAB, 0);
    PostMessageW(settings, WM_KEYDOWN, VK_ESCAPE, 0);
}

int main() {
    octans_backend_ops_t ops = {};
    ops.request_refresh = [](void *) { ++refreshes; };
    if (octans_ui_init(&ops, nullptr) || !IsWindow(GetState().host_hwnd)) return 1;
    octans_device_view_t device = {};
    strcpy(device.id, "test:mouse");
    wcscpy(device.name, L"Mouse");
    device.kind = OCTANS_DEV_MOUSE;
    device.battery_percent = 50;
    device.updated_ms = GetTickCount64();
    octans_ui_on_devices_changed(&device, 1);
    for (int i = 0; i < 2; ++i) {
        ActionSetLanguage(i ? UI_LANG_ZH_CN : UI_LANG_EN);
        ActionSetThemeMode(i ? THEME_MODE_DARK : THEME_MODE_LIGHT);
        if (GetState().is_dark != !!i || GetState().language != (i ? UI_LANG_ZH_CN : UI_LANG_EN)) return 2;
        octans_ui_show_panel(-1,-1);
        if (!IsWindow(PanelGetHwnd())) return 3;
        if (!SetTimer(nullptr, 0, 1200, exercise)) return 4;
        ShowSettingsDialog(PanelGetHwnd());
        if (opened != i + 1 || GetState().active_settings_hwnd) return 5;
        ActionTriggerRefresh();
        SendMessageW(GetState().host_hwnd, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0);
        octans_ui_hide_panel();
    }
    octans_ui_shutdown();
    if (!refreshes || GetState().initialized) return 6;
    puts("UI smoke passed: panel, settings, Tab/Escape, light/English, dark/Chinese, refresh, shell message.");
}
