#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif
#include <windows.h>
#include <taskschd.h>

#include "octans_core.h"
#include "../core/bluetooth.h"
#include "../core/hid_dev.h"
#include "../core/hid_enum.h"
#include "../core/hid_parse.h"
#include "../core/hotplug.h"
#include "../core/xinput.h"
#include "family_request.h"
#include "hidpp.h"
#include "airpods.h"
#include "../core/ble_adverts.h"
#include "merge.h"
#include "identity.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "../core/gatt.h"

typedef struct {
    uint64_t key;
    octans_hid_dev_t dev;
    int seen;
} input_session_t;

struct octans_engine {
    octans_config_t cfg;
    octans_merge_state_t merge;
    HANDLE poll_mutex;
    wchar_t ini_path[MAX_PATH];
    volatile LONG invalidated;
    int mode, quit_requested;
    uint64_t discovery_due_ms;
    input_session_t listeners[16];
    octans_hid_info_t hid[OCTANS_MAX_HID_IFACES];
};

static const char *kind_to_str(octans_device_kind_t k) {
    switch (k) {
    case OCTANS_DEV_MOUSE: return "mouse";
    case OCTANS_DEV_KEYBOARD: return "keyboard";
    case OCTANS_DEV_HEADSET: return "headset";
    case OCTANS_DEV_EARBUDS: return "earbuds";
    case OCTANS_DEV_GAMEPAD: return "gamepad";
    case OCTANS_DEV_STYLUS: return "stylus";
    case OCTANS_DEV_SPEAKER: return "speaker";
    case OCTANS_DEV_OTHER: return "other";
    default: return "unknown";
    }
}

static const char *conn_to_str(octans_conn_kind_t c) {
    switch (c) {
    case OCTANS_CONN_DONGLE_24G: return "2.4g";
    case OCTANS_CONN_BLUETOOTH: return "bluetooth";
    case OCTANS_CONN_WIRED: return "wired";
    case OCTANS_CONN_NEARLINK: return "nearlink";
    default: return "unknown";
    }
}

static const char *power_to_str(octans_power_state_t p) {
    switch (p) {
    case OCTANS_PWR_DISCHARGING: return "discharging";
    case OCTANS_PWR_CHARGING: return "charging";
    case OCTANS_PWR_FULL: return "full";
    case OCTANS_PWR_SLEEPING: return "sleeping";
    case OCTANS_PWR_OFFLINE: return "offline";
    default: return "unknown";
    }
}

static void init_ini_path(wchar_t out_path[MAX_PATH]) {
    wchar_t appdata[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    if (n > 0 && n < MAX_PATH - 32) {
        _snwprintf(out_path, MAX_PATH, L"%ls\\VoltPerch", appdata);
        CreateDirectoryW(out_path, NULL);
        _snwprintf(out_path, MAX_PATH, L"%ls\\VoltPerch\\config.ini", appdata);
    } else {
        wcscpy(out_path, L"voltperch.ini");
    }
}
static void load_persisted_pin(octans_engine_t *eng) {
    wchar_t wpin[64];
    wpin[0] = L'\0';
    GetPrivateProfileStringW(L"General", L"PinnedDevice", L"", wpin, 64, eng->ini_path);
    if (wpin[0]) {
        char utf8[64];
        octans_wide_to_utf8(wpin, utf8, sizeof(utf8));
        octans_merge_set_pin(&eng->merge, utf8);
    }
}

static void load_persisted_aliases(octans_engine_t *eng) {
    wchar_t sec[4096];
    DWORD n = GetPrivateProfileSectionW(L"Aliases", sec, 4096, eng->ini_path);
    if (n == 0) return;

    const wchar_t *p = sec;
    while (*p != L'\0') {
        const wchar_t *eq = wcschr(p, L'=');
        if (eq && eq > p && eq[1] != L'\0') {
            wchar_t w_id[64];
            size_t id_len = (size_t)(eq - p);
            if (id_len >= 64) id_len = 63;
            wmemcpy(w_id, p, id_len);
            w_id[id_len] = L'\0';

            char id_u8[64];
            octans_wide_to_utf8(w_id, id_u8, sizeof(id_u8));
            octans_merge_set_alias(&eng->merge, id_u8, eq + 1);
        }
        p += wcslen(p) + 1;
    }
}

uint32_t octans_normalize_poll_interval_ms(uint32_t poll_interval_ms) {
    if (!poll_interval_ms) return 60000u;
    if (poll_interval_ms < OCTANS_MIN_POLL_INTERVAL_MS) {
        return OCTANS_MIN_POLL_INTERVAL_MS;
    }
    if (poll_interval_ms > OCTANS_MAX_POLL_INTERVAL_MS) {
        return OCTANS_MAX_POLL_INTERVAL_MS;
    }
    return poll_interval_ms;
}

octans_engine_t *octans_engine_create(const octans_config_t *cfg) {
    octans_engine_t *eng = (octans_engine_t *)calloc(1, sizeof(octans_engine_t));
    if (!eng) return NULL;
    if (cfg) {
        eng->cfg = *cfg;
    }
    eng->cfg.poll_interval_ms = octans_normalize_poll_interval_ms(eng->cfg.poll_interval_ms);
    octans_merge_init(&eng->merge);
    init_ini_path(eng->ini_path);
    load_persisted_pin(eng);
    load_persisted_aliases(eng);
    eng->poll_mutex = octans_hid_open_poll_mutex(L"Local\\VoltPerchHidPollMutex");
    return eng;
}

static void notify_devices(octans_engine_t *eng) {
    if (!eng->cfg.ui_notify) return;
    octans_device_view_t views[OCTANS_MAX_DEVICES];
    size_t count = octans_merge_export(&eng->merge, views, OCTANS_MAX_DEVICES);
    eng->cfg.ui_notify(views, count);
}


static uint32_t interval_for(octans_engine_t *eng, const char *id) {
    wchar_t key[64];
    if (!MultiByteToWideChar(CP_UTF8, 0, id, -1, key, 64)) return eng->cfg.poll_interval_ms;
    UINT sec = GetPrivateProfileIntW(L"DevicePoll", key, 0, eng->ini_path);
    return sec >= 15 && sec <= 300 ? sec * 1000 : eng->cfg.poll_interval_ms;
}

void octans_engine_drop_listeners(octans_engine_t *eng) {
    octans_ble_stop();
    gatt_stop();
    for (size_t i = 0; i < ARRAYSIZE(eng->listeners); ++i) {
        input_session_t *s = eng->listeners + i;
        if (s->key) octans_hid_close(&s->dev);
        s->key = 0;
    }
}

void octans_engine_destroy(octans_engine_t *eng) {
    if (!eng) return;
    octans_engine_drop_listeners(eng);
    if (eng->poll_mutex) CloseHandle(eng->poll_mutex);
    free(eng);
}

int octans_engine_reload_intervals(octans_engine_t *eng, uint64_t now) {
    int mode = GetPrivateProfileIntW(L"DeviceQuery", L"Default", AUTO, eng->ini_path);
    if (mode < AUTO || mode > ACTIVE) mode = AUTO;
    if (mode != eng->mode) {
        octans_engine_drop_listeners(eng);
        eng->mode = mode;
        InterlockedExchange(&eng->invalidated, 1);
    }
    for (size_t i = 0; i < OCTANS_MAX_DEVICES; ++i) {
        octans_device_slot_t *slot = &eng->merge.slots[i];
        if (slot->in_use) {
            uint64_t due = slot->view.updated_ms + interval_for(eng, slot->view.id);
            if (!slot->misses) slot->poll_due_ms = due < now ? now : due;
        }
    }
    return 0;
}

int octans_engine_set_poll_interval_ms(octans_engine_t *eng, uint32_t ms) {
    if (!eng) return OCTANS_ERR_INVALID_ARG;
    eng->cfg.poll_interval_ms = octans_normalize_poll_interval_ms(ms);
    uint64_t now = GetTickCount64();
    eng->discovery_due_ms = now + eng->cfg.poll_interval_ms;
    return octans_engine_reload_intervals(eng, now);
}

uint64_t octans_engine_next_poll(const octans_engine_t *eng, uint64_t fallback_ms) {
    if (!eng) return fallback_ms;
    uint64_t next = eng->discovery_due_ms ? eng->discovery_due_ms : fallback_ms;
    for (size_t i = 0; i < OCTANS_MAX_DEVICES; ++i) {
        const octans_device_slot_t *s = &eng->merge.slots[i];
        if (s->in_use && s->poll_due_ms && s->poll_due_ms < next) next = s->poll_due_ms;
    }
    return next;
}


void octans_engine_invalidate_scan(octans_engine_t *eng) {
    if (eng) InterlockedExchange(&eng->invalidated, 1);
}

void octans_engine_note_arrival(octans_engine_t *eng, const wchar_t *path) {
    if (path) octans_engine_invalidate_scan(eng);
}

static int standard_hid(octans_engine_t *eng, const octans_hid_info_t *h) {
    if (h->open_error || (!h->num_feature_value_caps && !h->num_input_value_caps)) return -1;
    uint64_t key = octans_hotplug_path_key(h->path);
    input_session_t *free_slot = NULL;
    for (size_t i = 0; i < ARRAYSIZE(eng->listeners); ++i) {
        input_session_t *session = eng->listeners + i;
        if (!session->key) free_slot = session;
        else if (session->key == key) {
            session->seen = 1;
            int pct = hid_strength(&session->dev, 1);
            if (pct < 0 && eng->mode == AUTO) pct = hid_strength(&session->dev, 0);
            return pct;
        }
    }
    octans_hid_dev_t dev;
    if (octans_hid_open(h->path, 0, 0, &dev) < 0) return -1;
    int pct = eng->mode == PASSIVE ? -1 : hid_strength(&dev, 0);
    int listen = free_slot && eng->mode != ACTIVE && !h->is_system_exclusive && hid_has_strength(&dev);
    octans_hid_close(&dev);
    if (listen && !octans_hid_open(h->path, 0, 1, &free_slot->dev)) {
        free_slot->key = key;
        free_slot->seen = 1;
        if (pct < 0) pct = hid_strength(&free_slot->dev, 1);
    }
    return pct;
}

static void hid_identity(const octans_hid_info_t *h, octans_proto_reading_t *r) {
    if (h->is_bluetooth && h->bt_mac[0])
        snprintf(r->stable_id, sizeof(r->stable_id), "bt:%s", h->bt_mac);
    else if (!r->stable_id[0] || strstr(r->stable_id, ":slot"))
        snprintf(r->stable_id, sizeof(r->stable_id), "hid:%016llx:%u",
                 (unsigned long long)device_key(h->group_key), r->poll_channel);
    strcpy(r->poll_group, h->group_key);
}

static size_t scan_hid(octans_engine_t *eng, octans_proto_reading_t *r, size_t cap) {
    uint8_t query[OCTANS_MAX_HID_IFACES] = {0};
    octans_hid_info_t *hid = eng->hid;
    size_t n = octans_hid_enumerate(hid, OCTANS_MAX_HID_IFACES), count = 0;
    for (size_t i = 0; i < ARRAYSIZE(eng->listeners); ++i) eng->listeners[i].seen = 0;
    for (size_t i = 0; i < n; ++i) {
        query[i] = !hid[i].open_error;
        if (!hid[i].is_bluetooth || !hid[i].bt_mac[0]) continue;
        uint64_t addr = strtoull(hid[i].bt_mac, NULL, 16);
        int live = -1;
        for (size_t j = 0; j < i; ++j)
            if (!strcmp(hid[i].bt_mac, hid[j].bt_mac) && !hid[j].open_error) live = query[j];
        if (live < 0) live = octans_bt_query_addr_connected(addr, -1);
        if (!live) query[i] = 0;
    }
    if (eng->mode != PASSIVE) {
        count = octans_hidpp_poll_all(&eng->merge, query, hid, n, r, cap);
        for (size_t j = 0; j < count; ++j)
            for (size_t i = 0; i < n; ++i)
                if (!strcmp(r[j].poll_group, hid[i].group_key)) {
                    hid_identity(hid + i, r + j);
                    break;
                }
    }
    for (size_t i = 0; i < n && count < cap && !octans_hid_paused(); ++i) {
        const octans_hid_info_t *h = &hid[i];
        if (!query[i]) continue;
        if (octans_merge_deferred(&eng->merge, h->group_key, 0)) {
            uint64_t key = octans_hotplug_path_key(h->path);
            for (size_t j = 0; j < ARRAYSIZE(eng->listeners); ++j)
                if (eng->listeners[j].key == key) eng->listeners[j].seen = 1;
            continue;
        }
        int claimed = 0;
        for (size_t j = 0; j < count; ++j)
            if (!strcmp(r[j].poll_group, h->group_key)) claimed = 1;
        if (claimed) continue;
        if (eng->mode != PASSIVE && razer_match(h) >= 0) {
            size_t before = count;
            if (razer_poll(h, &r[count])) ++count;
            if (count < cap && !octans_merge_deferred(&eng->merge, h->group_key, 1) &&
                octans_razer_query_peer(h, &r[count])) ++count;
            poll_result(&eng->merge, h->group_key, 0, count > before);
            continue;
        }
        int pct = standard_hid(eng, h);
        if (pct < 0) continue;
        octans_proto_reading_t *v = &r[count++];
        octans_reading_init(v);
        hid_identity(h, v);
        v->valid = 1;
        v->vid = h->vid;
        v->pid = h->pid;
        wcscpy(v->name, h->product[0] ? h->product : L"HID");
        wcsncpy(v->brand, h->manufacturer, 31);
        v->kind = h->usage_page == 1 && h->usage == 2 ? OCTANS_DEV_MOUSE :
                  h->usage_page == 1 && h->usage == 6 ? OCTANS_DEV_KEYBOARD : OCTANS_DEV_OTHER;
        v->conn = h->is_bluetooth ? OCTANS_CONN_BLUETOOTH : OCTANS_CONN_UNKNOWN;
        v->battery_percent = (int8_t)pct;
        strcpy(v->source_tag, "hid");
    }
    for (size_t i = 0; i < ARRAYSIZE(eng->listeners); ++i) {
        input_session_t *s = eng->listeners + i;
        if (s->key && !s->seen) {
            octans_hid_close(&s->dev);
            s->key = 0;
        }
    }
    return count;
}

static size_t scan_system(octans_proto_reading_t *out, size_t cap, int mode, const octans_merge_state_t *m) {
    size_t n = 0;
    if (mode != ACTIVE) {
        octans_bt_battery_t bt[OCTANS_MAX_BT_DEVICES];
        size_t num = octans_bt_enumerate(bt, ARRAYSIZE(bt));
        for (size_t i = 0; i < num && n < cap; ++i) {
            const octans_bt_battery_t *b = bt + i;
            if (b->is_connected != 1 || b->battery_percent < 0 || b->battery_percent > 100) continue;
            octans_proto_reading_t *v = out + n++;
            octans_reading_init(v);
            v->valid = 1;
            if (b->mac[0]) snprintf(v->stable_id, sizeof(v->stable_id), "bt:%s", b->mac);
            else snprintf(v->stable_id, sizeof(v->stable_id), "pnp:%016llx",
                          (unsigned long long)octans_hotplug_path_key(b->instance_id));
            wcscpy(v->name, b->name);
            v->conn = OCTANS_CONN_BLUETOOTH;
            v->battery_percent = b->battery_percent;
            v->kind = octans_bt_infer_kind(b->name, b->class_of_device,
                                           b->is_handsfree, b->has_audio_service);
            strcpy(v->source_tag, "pnp");
        }
        n += octans_airpods_poll(out + n, cap - n, GetTickCount64());
    }
    n += gatt_poll(out + n, cap - n, mode, m);
    if (mode == PASSIVE) return n;
    octans_xinput_battery_t pads[4];
    size_t num = octans_xinput_enumerate(pads, 4);
    for (size_t i = 0; i < num && n < cap; ++i) {
        octans_proto_reading_t *v = out + n++;
        octans_reading_init(v);
        v->valid = 1;
        v->kind = OCTANS_DEV_GAMEPAD;
        v->conn = pads[i].is_wired ? OCTANS_CONN_WIRED : OCTANS_CONN_UNKNOWN;
        v->level = pads[i].level;
        v->battery_percent = pads[i].battery_percent;
        v->is_estimated = v->level >= 0;
        const wchar_t *levels[] = {L"Empty", L"Low", L"Medium", L"Full"};
        const wchar_t *label = pads[i].is_wired ? L"Wired" :
                               v->level < 0 ? L"Unknown" : levels[v->level];
        _snwprintf(v->name, 63, L"Xbox %u (%ls)", pads[i].slot + 1u, label);
        snprintf(v->stable_id, sizeof(v->stable_id), "xinput:%u", pads[i].slot);
        strcpy(v->source_tag, "xinput");
    }
    return n;
}

static int poll_devices(octans_engine_t *eng, int manual) {
    if (!eng || !eng->poll_mutex) return OCTANS_ERR_IO;
    DWORD lock = octans_hid_wait(eng->poll_mutex, 250);
    if (lock != WAIT_OBJECT_0 && lock != WAIT_ABANDONED) return OCTANS_ERR_TIMEOUT;
    int changed = InterlockedExchange(&eng->invalidated, 0);
    if (changed) octans_engine_drop_listeners(eng);
    if (manual || changed) memset(eng->merge.failures, 0, sizeof(eng->merge.failures));
    eng->merge.scan_ms = GetTickCount64();
    uint64_t now = GetTickCount64();
    for (size_t i = 0; i < OCTANS_MAX_DEVICES; ++i) {
        octans_device_slot_t *s = &eng->merge.slots[i];
        s->deferred = s->in_use && !manual && !changed && now < s->poll_due_ms;
    }
    octans_proto_reading_t batch[OCTANS_MAX_DEVICES * 2];
    size_t n = scan_system(batch, ARRAYSIZE(batch), eng->mode, &eng->merge);
    n += scan_hid(eng, batch + n, ARRAYSIZE(batch) - n);
    ReleaseMutex(eng->poll_mutex);
    if (octans_hid_paused()) return OCTANS_ERR_IO;
    now = GetTickCount64();
    octans_merge_apply(&eng->merge, batch, n, now);
    eng->discovery_due_ms = now + eng->cfg.poll_interval_ms;
    for (size_t i = 0; i < OCTANS_MAX_DEVICES; ++i) {
        octans_device_slot_t *s = &eng->merge.slots[i];
        if (!s->in_use || s->deferred) continue;
        uint64_t delay = (uint64_t)interval_for(eng, s->view.id) << s->misses;
        s->poll_due_ms = now + (delay < 300000 ? delay : 300000);
    }
    notify_devices(eng);
    return OCTANS_OK;
}

int octans_engine_poll(octans_engine_t *eng, int force) { return poll_devices(eng, force); }
int octans_engine_poll_background(octans_engine_t *eng, int force) {
    (void)force;
    return poll_devices(eng, 0);
}
int octans_engine_discover(octans_engine_t *eng, int recheck) {
    if (recheck && !eng->invalidated && octans_engine_get_devices(eng, NULL, 0)) return OCTANS_OK;
    return poll_devices(eng, 0);
}

size_t octans_engine_get_devices(const octans_engine_t *eng,
                                 octans_device_view_t *out,
                                 size_t max_count) {
    if (!eng) return 0;
    return octans_merge_export(&eng->merge, out, max_count);
}

static int json_append(char *buf, size_t cap, size_t *pos, const char *fmt, ...) {
    if (*pos >= cap) return -1;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + *pos, cap - *pos, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= cap - *pos) return -1;
    *pos += (size_t)n;
    return 0;
}

static int json_append_escaped(char *buf, size_t cap, size_t *pos, const char *s) {
    if (json_append(buf, cap, pos, "\"") < 0) return -1;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        unsigned char c = *p;
        if (c == '\"' || c == '\\') {
            if (json_append(buf, cap, pos, "\\%c", (int)c) < 0) return -1;
        } else if (c == '\b') {
            if (json_append(buf, cap, pos, "\\b") < 0) return -1;
        } else if (c == '\f') {
            if (json_append(buf, cap, pos, "\\f") < 0) return -1;
        } else if (c == '\n') {
            if (json_append(buf, cap, pos, "\\n") < 0) return -1;
        } else if (c == '\r') {
            if (json_append(buf, cap, pos, "\\r") < 0) return -1;
        } else if (c == '\t') {
            if (json_append(buf, cap, pos, "\\t") < 0) return -1;
        } else if (c < 0x20u) {
            if (json_append(buf, cap, pos, "\\u%04x", (unsigned)c) < 0) return -1;
        } else {
            if (*pos + 1 >= cap) return -1;
            buf[(*pos)++] = (char)c;
        }
    }
    return json_append(buf, cap, pos, "\"");
}

int octans_engine_format_json(const octans_engine_t *eng, char *buf, size_t buf_cap) {
    if (!eng || !buf || buf_cap < 4) return OCTANS_ERR_INVALID_ARG;

    octans_device_view_t views[OCTANS_MAX_DEVICES];
    size_t count = octans_merge_export(&eng->merge, views, OCTANS_MAX_DEVICES);
    size_t pos = 0;

    if (json_append(buf, buf_cap, &pos, "{\"api_version\":%d,\"count\":%zu,\"devices\":[",
                    OCTANS_UI_API_VERSION, count) < 0) {
        return OCTANS_ERR_BUFFER_TOO_SMALL;
    }

    for (size_t i = 0; i < count; ++i) {
        const octans_device_view_t *v = &views[i];
        char name_utf8[192];
        char brand_utf8[96];
        octans_wide_to_utf8(v->name, name_utf8, sizeof(name_utf8));
        octans_wide_to_utf8(v->brand, brand_utf8, sizeof(brand_utf8));

        if (i > 0 && json_append(buf, buf_cap, &pos, ",") < 0) return OCTANS_ERR_BUFFER_TOO_SMALL;
        if (json_append(buf, buf_cap, &pos, "{\"id\":") < 0) return OCTANS_ERR_BUFFER_TOO_SMALL;
        if (json_append_escaped(buf, buf_cap, &pos, v->id) < 0) return OCTANS_ERR_BUFFER_TOO_SMALL;
        if (json_append(buf, buf_cap, &pos, ",\"name\":") < 0) return OCTANS_ERR_BUFFER_TOO_SMALL;
        if (json_append_escaped(buf, buf_cap, &pos, name_utf8) < 0) return OCTANS_ERR_BUFFER_TOO_SMALL;
        if (json_append(buf, buf_cap, &pos, ",\"brand\":") < 0) return OCTANS_ERR_BUFFER_TOO_SMALL;
        if (json_append_escaped(buf, buf_cap, &pos, brand_utf8) < 0) return OCTANS_ERR_BUFFER_TOO_SMALL;
        const octans_device_slot_t *slot = eng->merge.slots;
        const octans_device_slot_t *end = slot + OCTANS_MAX_DEVICES;
        while (slot != end && (!slot->in_use || strcmp(slot->view.id, v->id))) ++slot;
        if (slot == end) return OCTANS_ERR_NOT_FOUND;
        if (json_append(buf, buf_cap, &pos, ",\"source\":\"%s\",\"level\":%d,\"stale\":%s",
                        slot->source, slot->level, v->cached_reading ? "true" : "false") < 0)
            return OCTANS_ERR_BUFFER_TOO_SMALL;
        if (json_append(buf,
                        buf_cap,
                        &pos,
                        ",\"vid\":\"0x%04X\",\"pid\":\"0x%04X\",\"kind\":\"%s\",\"conn\":\"%s\","
                        "\"power_state\":\"%s\",\"battery_percent\":%d,\"voltage_mv\":%u,"
                        "\"signal_percent\":%d,\"is_low_battery\":%s,\"is_estimated\":%s,"
                        "\"battery_left\":%d,\"battery_right\":%d,\"battery_case\":%d,"
                        "\"battery_parts\":%s,\"charging_parts\":%u,\"updated_ms\":%llu}",
                        (unsigned)v->vid,
                        (unsigned)v->pid,
                        kind_to_str(v->kind),
                        conn_to_str(v->conn),
                        power_to_str(v->power_state),
                        (int)v->battery_percent,
                        (unsigned)v->voltage_mv,
                        (int)v->signal_percent,
                        v->is_low_battery ? "true" : "false",
                        v->is_estimated ? "true" : "false",
                        (int)v->battery_left,
                        (int)v->battery_right,
                        (int)v->battery_case,
                        v->battery_parts ? "true" : "false", (unsigned)v->charging_parts,
                        (unsigned long long)v->updated_ms) < 0) {
            return OCTANS_ERR_BUFFER_TOO_SMALL;
        }
    }

    if (json_append(buf, buf_cap, &pos, "]}") < 0) return OCTANS_ERR_BUFFER_TOO_SMALL;
    buf[pos] = '\0';
    return (int)pos;
}

static void ops_request_refresh(void *ctx) {
    octans_engine_t *eng = (octans_engine_t *)ctx;
    if (eng) octans_engine_poll(eng, 1);
}

static int ops_set_pinned_device(void *ctx, const char *device_id) {
    octans_engine_t *eng = (octans_engine_t *)ctx;
    if (!eng) return -1;
    octans_merge_set_pin(&eng->merge, device_id);
    wchar_t wpin[64];
    wpin[0] = L'\0';
    if (device_id && device_id[0]) {
        MultiByteToWideChar(CP_UTF8, 0, device_id, -1, wpin, 64);
        wpin[63] = L'\0';
    }
    WritePrivateProfileStringW(L"General", L"PinnedDevice", wpin, eng->ini_path);
    return 0;
}

/* Ensure config.ini uses UTF-16LE BOM so WritePrivateProfileStringW preserves Chinese aliases. */
static void ensure_ini_utf16le(const wchar_t *path) {
    if (!path || !path[0]) return;
    HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(h, NULL);
    if (sz == INVALID_FILE_SIZE) {
        CloseHandle(h);
        return;
    }
    if (sz == 0) {
        const uint8_t bom[2] = {0xFFu, 0xFEu};
        DWORD wr = 0;
        WriteFile(h, bom, 2, &wr, NULL);
        CloseHandle(h);
        return;
    }
    uint8_t head[2] = {0, 0};
    DWORD rd = 0;
    if (ReadFile(h, head, 2, &rd, NULL) && rd == 2 && head[0] == 0xFFu && head[1] == 0xFEu) {
        CloseHandle(h);
        return; /* Already UTF-16LE */
    }
    if (sz > 65536u) {
        CloseHandle(h);
        return;
    }
    SetFilePointer(h, 0, NULL, FILE_BEGIN);
    char *ansi = (char *)malloc((size_t)sz + 1u);
    if (ansi) {
        if (ReadFile(h, ansi, sz, &rd, NULL) && rd == sz) {
            ansi[sz] = '\0';
            int wlen = MultiByteToWideChar(CP_ACP, 0, ansi, (int)sz, NULL, 0);
            if (wlen > 0) {
                wchar_t *wbuf = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
                if (wbuf) {
                    MultiByteToWideChar(CP_ACP, 0, ansi, (int)sz, wbuf, wlen);
                    SetFilePointer(h, 0, NULL, FILE_BEGIN);
                    SetEndOfFile(h);
                    const uint8_t bom[2] = {0xFFu, 0xFEu};
                    DWORD wr = 0;
                    WriteFile(h, bom, 2, &wr, NULL);
                    WriteFile(h, wbuf, (DWORD)((size_t)wlen * sizeof(wchar_t)), &wr, NULL);
                    free(wbuf);
                }
            }
        }
        free(ansi);
    }
    CloseHandle(h);
}

static int ops_set_device_alias(void *ctx, const char *device_id, const wchar_t *alias) {
    octans_engine_t *eng = (octans_engine_t *)ctx;
    if (!eng || !device_id || !device_id[0]) return -1;
    int rc = octans_merge_set_alias(&eng->merge, device_id, alias);
    if (rc == 0) {
        ensure_ini_utf16le(eng->ini_path);
        wchar_t w_id[64];
        w_id[0] = L'\0';
        MultiByteToWideChar(CP_UTF8, 0, device_id, -1, w_id, 64);
        w_id[63] = L'\0';
        if (w_id[0]) {
            WritePrivateProfileStringW(L"Aliases", w_id, (alias && alias[0]) ? alias : NULL, eng->ini_path);
        }
    }
    return rc;
}

static const GUID OCTANS_CLSID_TaskScheduler = {
    0x0f87369fu, 0xa4e5u, 0x4cfcu, {0xbdu, 0x3eu, 0x73u, 0xe6u, 0x15u, 0x45u, 0x72u, 0xddu}
};
static const GUID OCTANS_IID_ITaskService = {
    0x2faba4c7u, 0x4da9u, 0x4013u, {0x96u, 0x97u, 0x20u, 0xccu, 0x3fu, 0xd4u, 0x0fu, 0x85u}
};

typedef HRESULT (WINAPI *octans_co_init_ex_fn)(LPVOID, DWORD);
typedef void (WINAPI *octans_co_uninit_fn)(void);
typedef HRESULT (WINAPI *octans_co_create_fn)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *);
typedef BSTR (WINAPI *octans_sys_alloc_fn)(const OLECHAR *);
typedef void (WINAPI *octans_sys_free_fn)(BSTR);
typedef BOOL (WINAPI *octans_convert_sid_fn)(PSID, LPWSTR *);

typedef struct {
    HMODULE ole32;
    HMODULE oleaut32;
    octans_co_uninit_fn co_uninit;
    octans_sys_alloc_fn sys_alloc;
    octans_sys_free_fn sys_free;
    int need_co_uninit;
    ITaskService *svc;
    ITaskFolder *root;
} octans_task_session_t;

int octans_autostart_xml_escape(const wchar_t *src, wchar_t *dst, size_t cap) {
    if (!src || !dst || cap == 0) return 0;
    size_t pos = 0;
    for (size_t i = 0; src[i]; ++i) {
        const wchar_t *rep = NULL;
        switch (src[i]) {
            case L'&': rep = L"&amp;"; break;
            case L'<': rep = L"&lt;"; break;
            case L'>': rep = L"&gt;"; break;
            /* Element text, not attributes. Scheduler emits literal apostrophes. */
            default: break;
        }
        if (rep) {
            size_t rlen = wcslen(rep);
            if (pos + rlen >= cap) return 0;
            memcpy(dst + pos, rep, rlen * sizeof(wchar_t));
            pos += rlen;
        } else {
            if (pos + 1u >= cap) return 0;
            dst[pos++] = src[i];
        }
    }
    dst[pos] = L'\0';
    return 1;
}

static int autostart_current_user_sid(wchar_t *out, size_t cap) {
    if (!out || cap < 16u) return 0;
    out[0] = L'\0';
    HMODULE adv = GetModuleHandleW(L"advapi32.dll");
    octans_convert_sid_fn pConvert = adv ? (octans_convert_sid_fn)(void *)GetProcAddress(adv, "ConvertSidToStringSidW") : NULL;
    if (!pConvert) return 0;

    HANDLE tok = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return 0;
    BYTE buf[256];
    DWORD needed = 0;
    int ok = 0;
    if (GetTokenInformation(tok, TokenUser, buf, sizeof(buf), &needed)) {
        TOKEN_USER *tu = (TOKEN_USER *)(void *)buf;
        LPWSTR sid_str = NULL;
        if (tu->User.Sid && pConvert(tu->User.Sid, &sid_str) && sid_str) {
            size_t len = wcslen(sid_str);
            if (len > 0 && len < cap) {
                memcpy(out, sid_str, (len + 1u) * sizeof(wchar_t));
                ok = 1;
            }
            LocalFree(sid_str);
        }
    }
    CloseHandle(tok);
    return ok;
}

static void autostart_task_session_close(octans_task_session_t *s) {
    if (!s) return;
    if (s->root) {
        ITaskFolder_Release(s->root);
        s->root = NULL;
    }
    if (s->svc) {
        ITaskService_Release(s->svc);
        s->svc = NULL;
    }
    if (s->need_co_uninit && s->co_uninit) {
        s->co_uninit();
        s->need_co_uninit = 0;
    }
    if (s->oleaut32) {
        FreeLibrary(s->oleaut32);
        s->oleaut32 = NULL;
    }
    if (s->ole32) {
        FreeLibrary(s->ole32);
        s->ole32 = NULL;
    }
}

static int autostart_task_session_open(octans_task_session_t *s) {
    memset(s, 0, sizeof(*s));
    s->ole32 = LoadLibraryExW(L"ole32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    s->oleaut32 = LoadLibraryExW(L"oleaut32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!s->ole32 || !s->oleaut32) {
        autostart_task_session_close(s);
        return 0;
    }
    octans_co_init_ex_fn pCoInit = (octans_co_init_ex_fn)(void *)GetProcAddress(s->ole32, "CoInitializeEx");
    s->co_uninit = (octans_co_uninit_fn)(void *)GetProcAddress(s->ole32, "CoUninitialize");
    octans_co_create_fn pCoCreate = (octans_co_create_fn)(void *)GetProcAddress(s->ole32, "CoCreateInstance");
    s->sys_alloc = (octans_sys_alloc_fn)(void *)GetProcAddress(s->oleaut32, "SysAllocString");
    s->sys_free = (octans_sys_free_fn)(void *)GetProcAddress(s->oleaut32, "SysFreeString");
    if (!pCoInit || !s->co_uninit || !pCoCreate || !s->sys_alloc || !s->sys_free) {
        autostart_task_session_close(s);
        return 0;
    }

    HRESULT co_hr = pCoInit(NULL, COINIT_APARTMENTTHREADED);
    if (co_hr == S_OK || co_hr == S_FALSE) {
        s->need_co_uninit = 1;
    } else if (co_hr != RPC_E_CHANGED_MODE) {
        autostart_task_session_close(s);
        return 0;
    }

    HRESULT hr = pCoCreate(&OCTANS_CLSID_TaskScheduler, NULL, CLSCTX_INPROC_SERVER,
                           &OCTANS_IID_ITaskService, (void **)&s->svc);
    if (FAILED(hr) || !s->svc) {
        autostart_task_session_close(s);
        return 0;
    }

    VARIANT empty;
    memset(&empty, 0, sizeof(empty));
    empty.vt = VT_EMPTY;
    hr = ITaskService_Connect(s->svc, empty, empty, empty, empty);
    if (FAILED(hr)) {
        autostart_task_session_close(s);
        return 0;
    }

    BSTR bstr_root = s->sys_alloc(L"\\");
    if (!bstr_root) {
        autostart_task_session_close(s);
        return 0;
    }
    hr = ITaskService_GetFolder(s->svc, bstr_root, &s->root);
    s->sys_free(bstr_root);
    if (FAILED(hr) || !s->root) {
        autostart_task_session_close(s);
        return 0;
    }
    return 1;
}

/* Only inspect Scheduler's serialized XML. A disabled trigger is a user
 * preference. A missing trigger on an enabled task needs repair. */
static int autostart_trigger_disabled(const wchar_t *xml) {
    const wchar_t *trigger = wcsstr(xml, L"<LogonTrigger");
    const wchar_t *end = trigger ? wcsstr(trigger, L"</LogonTrigger>") : NULL;
    const wchar_t *off = end ? wcsstr(trigger, L"<Enabled>false</Enabled>") : NULL;
    return off && off < end;
}

static int autostart_element(const wchar_t *xml, const wchar_t *tag, const wchar_t *value) {
    const wchar_t *start = wcsstr(xml, tag);
    if (!start) return 0;
    start += wcslen(tag);
    size_t n = wcslen(value);
    return !_wcsnicmp(start, value, n) && start[n] == L'<' && !wcsstr(start, tag);
}

int octans_autostart_task_matches(const wchar_t *xml, const wchar_t *sid,
                                  const wchar_t *exe, const wchar_t *dir) {
    const wchar_t *trigger = wcsstr(xml, L"<LogonTrigger>");
    const wchar_t *principal = wcsstr(xml, L"<Principal ");
    const wchar_t *end = trigger ? wcsstr(trigger, L"</LogonTrigger>") : NULL;
    wchar_t expected[208];
    if (wcslen(sid) >= 184) return 0;
    _snwprintf(expected, ARRAYSIZE(expected), L"<UserId>%ls</UserId>", sid);
    const wchar_t *user = trigger ? wcsstr(trigger, expected) : NULL;
    const wchar_t *owner = principal ? wcsstr(principal, expected) : NULL;
    const wchar_t *close = principal ? wcsstr(principal, L"</Principal>") : NULL;
    return end && user && user < end && close && owner && owner < close &&
           !wcsstr(end, L"<LogonTrigger") && !autostart_trigger_disabled(xml) &&
           autostart_element(xml, L"<Command>", exe) &&
           autostart_element(xml, L"<Arguments>", L"--silent") &&
           autostart_element(xml, L"<WorkingDirectory>", dir) &&
           autostart_element(xml, L"<LogonType>", L"InteractiveToken") &&
           !wcsstr(xml, L"<RunLevel>HighestAvailable") &&
           !wcsstr(xml, L"<RunOnlyIfIdle>true") && !wcsstr(xml, L"<RunOnlyIfNetworkAvailable>true") &&
           !wcsstr(xml, L"<Delay>") && !wcsstr(xml, L"<Repetition>") &&
           autostart_element(xml, L"<DisallowStartIfOnBatteries>", L"false") &&
           autostart_element(xml, L"<StopIfGoingOnBatteries>", L"false") &&
           autostart_element(xml, L"<ExecutionTimeLimit>", L"PT0S") &&
           autostart_element(xml, L"<Priority>", L"5");
}

static int autostart_register(octans_task_session_t *s, BSTR name, const wchar_t *sid,
                              const wchar_t *exe_path, const wchar_t *current) {
    wchar_t esc_exe[MAX_PATH * 6], esc_dir[MAX_PATH * 6], dir[MAX_PATH];
    const wchar_t *slash = wcsrchr(exe_path, L'\\');
    if (!slash || slash - exe_path >= MAX_PATH) return -1;
    size_t len = (size_t)(slash - exe_path);
    if (len == 2 && exe_path[1] == L':') ++len;
    memcpy(dir, exe_path, len * sizeof(wchar_t));
    dir[len] = L'\0';
    if (!octans_autostart_xml_escape(exe_path, esc_exe, ARRAYSIZE(esc_exe)) ||
        !octans_autostart_xml_escape(dir, esc_dir, ARRAYSIZE(esc_dir))) return -1;
    if (current && octans_autostart_task_matches(current, sid, esc_exe, esc_dir)) return 0;

    wchar_t xml[MAX_PATH * 12 + 2048];
    int n = _snwprintf(
        xml, sizeof(xml) / sizeof(xml[0]),
        L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
        L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
        L"<RegistrationInfo><Description>VoltPerch Wireless Peripheral Battery Monitor</Description></RegistrationInfo>"
        L"<Triggers><LogonTrigger><Enabled>true</Enabled><UserId>%ls</UserId></LogonTrigger></Triggers>"
        L"<Principals><Principal id=\"Author\"><UserId>%ls</UserId><LogonType>InteractiveToken</LogonType><RunLevel>LeastPrivilege</RunLevel></Principal></Principals>"
        L"<Settings>"
        L"<MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>"
        L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"
        L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
        L"<AllowHardTerminate>false</AllowHardTerminate>"
        L"<StartWhenAvailable>false</StartWhenAvailable>"
        L"<RunOnlyIfNetworkAvailable>false</RunOnlyIfNetworkAvailable>"
        L"<IdleSettings><StopOnIdleEnd>false</StopOnIdleEnd><RestartOnIdle>false</RestartOnIdle></IdleSettings>"
        L"<AllowStartOnDemand>true</AllowStartOnDemand>"
        L"<Enabled>true</Enabled>"
        L"<Hidden>false</Hidden>"
        L"<RunOnlyIfIdle>false</RunOnlyIfIdle>"
        L"<WakeToRun>false</WakeToRun>"
        L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit>"
        L"<Priority>5</Priority>"
        L"</Settings>"
        L"<Actions Context=\"Author\"><Exec><Command>%ls</Command><Arguments>--silent</Arguments>"
        L"<WorkingDirectory>%ls</WorkingDirectory></Exec></Actions></Task>",
        sid, sid, esc_exe, esc_dir);
    if (n <= 0 || (size_t)n >= ARRAYSIZE(xml)) return -1;
    BSTR bstr_xml = s->sys_alloc(xml);
    if (!bstr_xml) return -1;
    VARIANT empty = {0};
    IRegisteredTask *reg = NULL;
    HRESULT hr = ITaskFolder_RegisterTask(s->root, name, bstr_xml, TASK_CREATE_OR_UPDATE,
        empty, empty, TASK_LOGON_INTERACTIVE_TOKEN, empty, &reg);
    if (reg) IRegisteredTask_Release(reg);
    s->sys_free(bstr_xml);
    /* Success with a warning may still create a task. Never add Run beside it. */
    return hr == S_OK ? 0 : (SUCCEEDED(hr) ? 1 : -1);
}

static int autostart_reg_run_get(void) {
    HKEY hkey = NULL;
    LONG opened = RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                                0, KEY_QUERY_VALUE, &hkey);
    if (opened != ERROR_SUCCESS) return opened == ERROR_FILE_NOT_FOUND ? 0 : -1;
    DWORD type = 0;
    DWORD sz = 0;
    LONG rc = RegQueryValueExW(hkey, L"VoltPerch", NULL, &type, NULL, &sz);
    RegCloseKey(hkey);
    if (rc != ERROR_SUCCESS) return rc == ERROR_FILE_NOT_FOUND ? 0 : -1;
    return type == REG_SZ && sz > sizeof(wchar_t);
}

static int autostart_reg_run_set(int enabled, const wchar_t *exe) {
    HKEY hkey = NULL;
    const wchar_t *key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    LONG opened = RegOpenKeyExW(HKEY_CURRENT_USER, key, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &hkey);
    if (opened == ERROR_FILE_NOT_FOUND) {
        if (!enabled) return 0;
        opened = RegCreateKeyExW(HKEY_CURRENT_USER, key, 0, NULL, 0,
                                 KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &hkey, NULL);
    }
    if (opened != ERROR_SUCCESS) return -1;
    LONG rc;
    if (enabled) {
        if (!exe || !exe[0]) {
            RegCloseKey(hkey);
            return -1;
        }
        wchar_t cmd[MAX_PATH + 16];
        _snwprintf(cmd, MAX_PATH + 15, L"\"%ls\" --silent", exe);
        cmd[MAX_PATH + 15] = L'\0';

        wchar_t existing[MAX_PATH + 16];
        DWORD type = 0;
        DWORD cb = sizeof(existing);
        LONG q = RegQueryValueExW(hkey, L"VoltPerch", NULL, &type, (BYTE *)existing, &cb);
        if (q == ERROR_SUCCESS && type == REG_SZ && cb >= sizeof(wchar_t) &&
            cb <= sizeof(existing) && (cb % sizeof(wchar_t)) == 0u &&
            existing[(cb / sizeof(wchar_t)) - 1u] == L'\0' &&
            wcscmp(existing, cmd) == 0) {
            RegCloseKey(hkey);
            return 0;
        }

        rc = RegSetValueExW(hkey, L"VoltPerch", 0, REG_SZ,
                            (const BYTE *)cmd, (DWORD)((wcslen(cmd) + 1u) * sizeof(wchar_t)));
    } else {
        rc = RegDeleteValueW(hkey, L"VoltPerch");
        if (rc == ERROR_FILE_NOT_FOUND) rc = ERROR_SUCCESS;
    }
    RegCloseKey(hkey);
    return (rc == ERROR_SUCCESS) ? 0 : -1;
}

enum { STARTUP_QUERY, STARTUP_ENABLE, STARTUP_DISABLE };

static int autostart_missing(HRESULT hr) {
    return hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) ||
           hr == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);
}

/* One Scheduler connection per operation. Do not infer absence from a failed
 * read, or install a second launch path when updating a known task fails. */
static int autostart_apply(int mode) {
    wchar_t sid[184], key[200], exe[MAX_PATH];
    int run = autostart_reg_run_get();
    if (mode == STARTUP_QUERY && run > 0) return 1;
    if (mode != STARTUP_QUERY && mode != STARTUP_DISABLE) {
        DWORD len = GetModuleFileNameW(NULL, exe, ARRAYSIZE(exe));
        if (!len || len >= ARRAYSIZE(exe)) return -1;
    }
    octans_task_session_t s;
    if (!autostart_current_user_sid(sid, ARRAYSIZE(sid)) || !autostart_task_session_open(&s)) {
        if (mode == STARTUP_DISABLE) (void)autostart_reg_run_set(0, NULL);
        if (mode == STARTUP_ENABLE)
            return autostart_reg_run_set(1, exe);
        return -1;
    }
    _snwprintf(key, ARRAYSIZE(key), L"VoltPerch-%ls", sid);
    BSTR name = s.sys_alloc(key), xml = NULL;
    IRegisteredTask *task = NULL;
    int rc = -1;
    if (mode == STARTUP_DISABLE) {
        HRESULT hr = name ? ITaskFolder_DeleteTask(s.root, name, 0) : E_OUTOFMEMORY;
        int reg = run == 0 ? 0 : autostart_reg_run_set(0, NULL);
        if (reg == 0 && (SUCCEEDED(hr) || autostart_missing(hr))) rc = 0;
        goto done;
    }
    if (!name) goto done;
    HRESULT hr = ITaskFolder_GetTask(s.root, name, &task);
    int absent = autostart_missing(hr);
    int enabled = 0;
    if (!absent) {
        VARIANT_BOOL vb = VARIANT_FALSE;
        if (FAILED(hr) || !task || FAILED(IRegisteredTask_get_Enabled(task, &vb))) goto done;
        if (vb != VARIANT_FALSE) {
            if (FAILED(IRegisteredTask_get_Xml(task, &xml)) || !xml) goto done;
            enabled = !autostart_trigger_disabled(xml);
        }
    }
    if (mode == STARTUP_QUERY) {
        rc = enabled ? 1 : run;
    } else if (run >= 0) {
        rc = autostart_register(&s, name, sid, exe, enabled ? xml : NULL);
        if (rc > 0) {
            if (absent) (void)ITaskFolder_DeleteTask(s.root, name, 0);
            rc = -1;
        } else if (rc == 0 && run > 0) {
            rc = autostart_reg_run_set(0, NULL);
            if (rc != 0 && absent) (void)ITaskFolder_DeleteTask(s.root, name, 0);
        } else if (rc < 0 && absent) {
            rc = autostart_reg_run_set(1, exe);
        }
    }
done:
    if (xml) s.sys_free(xml);
    if (task) IRegisteredTask_Release(task);
    if (name) s.sys_free(name);
    autostart_task_session_close(&s);
    return rc;
}

int octans_autostart_status(void) {
    return autostart_apply(STARTUP_QUERY);
}

static int ops_get_autostart(void *ctx) {
    (void)ctx;
    return octans_autostart_status() > 0;
}

static int ops_set_autostart(void *ctx, int enabled) {
    (void)ctx;
    return autostart_apply(enabled ? STARTUP_ENABLE : STARTUP_DISABLE);
}

static void ops_request_quit(void *ctx) {
    octans_engine_t *eng = (octans_engine_t *)ctx;
    if (eng) eng->quit_requested = 1;
}

void octans_engine_bind_ui(octans_engine_t *eng, octans_backend_ops_t *out_ops) {
    if (!out_ops) return;
    (void)eng;
    out_ops->request_refresh = ops_request_refresh;
    out_ops->set_pinned_device = ops_set_pinned_device;
    out_ops->set_device_alias = ops_set_device_alias;
    out_ops->set_autostart = ops_set_autostart;
    out_ops->get_autostart = ops_get_autostart;
    out_ops->request_quit = ops_request_quit;
}

int octans_engine_quit_requested(const octans_engine_t *eng) {
    return eng ? eng->quit_requested : 0;
}
