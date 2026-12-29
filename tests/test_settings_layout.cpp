// Standalone layout check linked against the built UI archive. No windows or config writes.
#include "../ui/ui_settings_dlg.cpp"
#include "../ui/ui_panel.h"
#include <cstdio>
#include <utility>

int main() {
    using namespace octans_ui;
    int checked = 0;
    static_assert(sizeof(octans_device_view_t) == 296, "keep device snapshot ABI");
    auto &st = GetState();
    st.demo_hooks.on_action = [](int, void *) {};
    int idx[MAX_DEVICES] = {};
    octans_device_view_t views[4] = {};
    for (int i = 0; i < 4; ++i) views[i].id[0] = static_cast<char>('a' + i);
    auto select = [&]() { return SelectAutoTaskbar(views, 4, idx); };
#define CHECK_AUTO(expr) do { if (!(expr)) { printf("auto taskbar failure at %d\n", __LINE__); return 4; } ++checked; } while (0)
    st.display_mode = DISPLAY_MODE_BOTH;
    CHECK_AUTO(!st.auto_taskbar && !select());
    st.auto_taskbar = true;
    views[1].power_state = OCTANS_PWR_SLEEPING;
    views[2].power_state = OCTANS_PWR_OFFLINE;
    CHECK_AUTO(select() == 2 && idx[0] == 0 && idx[1] == 3 && !st.pinned_count);
    std::swap(views[0], views[3]);
    views[1].power_state = OCTANS_PWR_CHARGING;
    CHECK_AUTO(select() == 3 && idx[0] == 3 && idx[1] == 0 && idx[2] == 1);
    auto all = [](const char *) { return true; };
    auto only_a = [](const char *id) { return !strcmp(id, "a"); };
    CHECK_AUTO(!PanelStartupDevice(st, [](const char *) { return false; }));
    CHECK_AUTO(PanelStartupDevice(st, all) == st.auto_entries[0].id && st.auto_entries[0].id[0] == 'a');
    views[3].power_state = OCTANS_PWR_SLEEPING;
    CHECK_AUTO(select() == 3 && idx[0] == 3);
    st.hide_sleeping_capsules = true;
    CHECK_AUTO(select() == 2 && idx[0] == 0);
    st.hide_sleeping_capsules = false;
    CHECK_AUTO(select() == 3 && idx[0] == 3);
    views[3].source_removed = 1;
    CHECK_AUTO(select() == 2 && idx[0] == 0);
    views[3].source_removed = 0;
    CHECK_AUTO(select() == 2);
    views[3].power_state = OCTANS_PWR_DISCHARGING;
    CHECK_AUTO(select() == 3 && idx[2] == 3);
    st.pinned_count = st.hidden_count = 1;
    strcpy(st.pinned_ids[0], "b");
    strcpy(st.hidden_ids[0], "d");
    CHECK_AUTO(select() == 1 && idx[0] == 3 && !strcmp(st.pinned_ids[0], "b"));
    CHECK_AUTO(PanelStartupDevice(st, all) == st.pinned_ids[0]);
    CHECK_AUTO(PanelStartupDevice(st, only_a) == st.auto_entries[0].id);
    ActionToggleAutoTaskbar("a");
    CHECK_AUTO(!select() && !AutoTaskbarEnabled("a"));
    ActionToggleAutoTaskbar("a");
    CHECK_AUTO(select() == 1 && AutoTaskbarEnabled("a"));
    strcpy(st.displays[0].id, "a");
    st.displays[0].mask = DISP_MODE;
    st.displays[0].prefs.display_mode = DISPLAY_MODE_TRAY_ONLY;
    CHECK_AUTO(!select());
    st.displays[0] = {};
    st.hidden_count = st.pinned_count = 0;
    views[1] = views[3];
    CHECK_AUTO(select() == 2);
    st.display_mode = DISPLAY_MODE_TRAY_ONLY;
    CHECK_AUTO(!select() && !st.auto_count);
    st.display_mode = DISPLAY_MODE_TASKBAR_ONLY;
    CHECK_AUTO(select() == 2);
    CHECK_AUTO(PanelStartupDevice(st, all) == st.auto_entries[0].id);
    CHECK_AUTO(PanelStartupDevice(st, only_a) == st.auto_entries[1].id);
    st.pinned_count = MAX_DEVICES;
    SettingsState full{};
    strcpy(full.id, "a");
    ChangeMode(full, DISPLAY_MODE_TRAY_ONLY);
    CHECK_AUTO(full.prefs.display_mode == DISPLAY_MODE_TASKBAR_ONLY && select() == 2);
    auto moved = full.prefs;
    moved.capsule_anchor = ANCHOR_CUSTOM;
    ApplyDisplay("a", moved, DISP_MODE | DISP_POSITION | DISP_SCREEN);
    CHECK_AUTO(DisplayFor("a").capsule_anchor != ANCHOR_CUSTOM && st.pinned_count == MAX_DEVICES);
    st.pinned_count = 0;
    st.auto_taskbar = false;
    CHECK_AUTO(!select() && !st.auto_count && !st.pinned_count);
#undef CHECK_AUTO
    for (int device = 0; device < 4; ++device) {
        st.auto_taskbar = device >= 2;
        st.pinned_count = device == 3;
        strcpy(st.pinned_ids[0], "a");
        for (int mode = 0; mode <= 2; ++mode) {
            for (int flags = 0; flags < 32; ++flags) {
                SettingsState s{};
                if (device) s.id[0] = 'a';
                if (!device || device >= 2) s.query_mode = 0;
                s.width_scale = 1.f;
                s.prefs.display_mode = static_cast<BatteryDisplayMode>(mode);
                s.expanded = mode ? 1.f : 0.f;
                s.nebula_pos = (flags & 2) != 0;
                s.numbers_pos = (flags & 4) != 0;
                s.background_pos = (flags & 8) != 0;
                s.fixed_pos = (flags & 16) != 0;
                LayoutSettings(s, flags & 1 ? 600.f : 1080.f);
                const auto &r = s.rc_sleep;
                int hit = HitTestSettings(s, (r.left + r.right) / 2, (r.top + r.bottom) / 2);
                if (device ? hit == SET_HIT_HIDE_SLEEPING :
                    (hit != SET_HIT_HIDE_SLEEPING || r.bottom - r.top < 28 ||
                     r.top < s.rc_display_mode.bottom || r.bottom > s.rc_details.top)) return 1;
                if (s.rc_details.bottom > s.rc_poll_interval.top ||
                    s.rc_poll_interval.bottom >= s.logical_h) return 2;
                const auto &a = s.rc_auto_bar;
                const bool offered = mode && (!device || device == 2);
                if ((a.right > 0) != offered || (offered &&
                    (HitTestSettings(s, (a.left + a.right)/2, (a.top + a.bottom)/2) != SET_HIT_AUTO_TASKBAR ||
                     a.top < s.rc_display_mode.bottom || a.bottom - a.top < 28 ||
                     a.bottom > (device ? s.rc_details.top : r.top)))) return 3;
                if (s.query_mode >= 0 && (s.rc_poll_interval.bottom > s.rc_query_mode.top ||
                    s.rc_query_mode.bottom >= s.logical_h)) return 5;
                if (!device && (s.rows[0].top <= s.rc_query_mode.bottom ||
                    HitTestSettings(s, s.rc_query_mode.left + 8, s.rc_query_mode.top + 8) != SET_HIT_QUERY_MODE ||
                    HitTestSettings(s, s.rows[0].left + 8, s.rows[0].top + 8) != SET_HIT_LANGUAGE)) return 6;
                ++checked;
            }
        }
    }
    const UINT scales[] = {96, 120, 144, 192};
    for (UINT dpi : scales) {
        SettingsState s{};
        s.dpi = dpi;
        s.query_mode = 0;
        s.width_scale = 1;
        s.expanded = s.fixed_pos = s.background_pos = s.numbers_pos = 1;
        LayoutSettings(s, 1080.f * 96 / dpi);
        if (s.rc_autostart.bottom >= s.rc_display_mode.top ||
            s.rc_poll_interval.bottom >= s.rc_query_mode.top ||
            s.rc_query_mode.bottom >= s.rows[0].top || s.rows[0].bottom >= s.logical_h) return 7;
        ++checked;
    }
    printf("Settings layout: %d checks passed\n", checked);
}
