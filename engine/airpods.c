#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <setupapi.h>
#include <devpropdef.h>

#include "airpods.h"
#include "../core/hid_dev.h"
#include "../core/bluetooth.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

/* {8C7ED206-3F8A-4827-B3AB-AE9E1FAEFC6C}, pid = 2 (DEVPKEY_Device_ContainerId) */
static const DEVPROPKEY OCTANS_DEVPKEY_CONTAINER_ID = {
    {0x8C7ED206u, 0x3F8Au, 0x4827u, {0xB3, 0xAB, 0xAE, 0x9E, 0x1F, 0xAE, 0xFC, 0x6C}},
    2
};

/* {A45C254E-DF1C-4EFD-8020-67D146A850E0}, pid = 14 (DEVPKEY_Device_FriendlyName) */
static const DEVPROPKEY OCTANS_DEVPKEY_FRIENDLY_NAME = {
    {0xA45C254Eu, 0xDF1Cu, 0x4EFDu, {0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0}},
    14
};

/* {83DA6326-97A6-4088-9453-A1923F573B29}, pid = 15 (DEVPKEY_Aep_IsConnected) */
static const DEVPROPKEY OCTANS_DEVPKEY_AEP_CONNECTED = {
    {0x83DA6326u, 0x97A6u, 0x4088u, {0x94, 0x53, 0xA1, 0x92, 0x3F, 0x57, 0x3B, 0x29}},
    15
};

#define OCTANS_MAX_APPLE_UNITS 16

/* ============================================================================
 * String helpers
 * ============================================================================ */

static int hex_wch(wchar_t c) {
    return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F');
}

static unsigned hex_val(wchar_t c) {
    if (c >= L'0' && c <= L'9') return (unsigned)(c - L'0');
    if (c >= L'a' && c <= L'f') return (unsigned)(c - L'a' + 10);
    return (unsigned)(c - L'A' + 10);
}

/* Case-insensitive substring search (SetupDi instance IDs vary in casing across builds). */
static const wchar_t *find_nocase(const wchar_t *hay, const wchar_t *needle) {
    if (!hay || !needle || !needle[0]) return NULL;
    const size_t n = wcslen(needle);
    for (const wchar_t *p = hay; *p; ++p) {
        if (_wcsnicmp(p, needle, n) == 0) return p;
    }
    return NULL;
}

static int read_hex(const wchar_t *p, size_t digits, unsigned *out) {
    unsigned v = 0;
    for (size_t i = 0; i < digits; ++i) {
        if (!hex_wch(p[i])) return 0;
        v = (v << 4) | hex_val(p[i]);
    }
    *out = v;
    return 1;
}

/* Parse "_VID&0001004C_PID&2019" / "_VID&004C_PID&2019" pairs. */
static void parse_vid_pid(const wchar_t *inst, uint16_t *vid, uint16_t *pid) {
    const wchar_t *v = find_nocase(inst, L"VID&");
    if (v) {
        unsigned raw = 0;
        /* Bluetooth PnP encodes an 8-digit source-prefixed vendor id; USB-style 4 digits also occur. */
        if (read_hex(v + 4, 8, &raw)) {
            *vid = (uint16_t)(raw & 0xFFFFu);
        } else if (read_hex(v + 4, 4, &raw)) {
            *vid = (uint16_t)raw;
        }
    }
    const wchar_t *p = find_nocase(inst, L"PID&");
    if (p) {
        unsigned raw = 0;
        if (read_hex(p + 4, 4, &raw)) *pid = (uint16_t)raw;
    }
}

static void clean_name(wchar_t *s) {
    /* Windows exposes one node per profile, and the transport nodes carry a localized suffix
     * ("AirPods Avrcp 传输", "AirPods Hands-Free AG Audio") that must not leak into the card. */
    static const wchar_t *const kSuffix[] = {
        L" Hands-Free AG Audio", L" Hands-Free", L" \u514d\u63d0\u97f3\u9891", L" \u514d\u63d0",
        L" Avrcp \u4f20\u8f93", L" Avrcp Transport", L" Avrcp",
        L" A2DP \u4f20\u8f93", L" A2DP Transport", L" A2DP",
        L" \u97f3\u9891\u4f20\u8f93", L" \u670d\u52a1"
    };
    for (size_t i = 0; i < sizeof(kSuffix) / sizeof(kSuffix[0]); ++i) {
        const size_t sl = wcslen(s);
        const size_t tl = wcslen(kSuffix[i]);
        if (sl >= tl && _wcsicmp(s + sl - tl, kSuffix[i]) == 0) s[sl - tl] = L'\0';
    }
    size_t len = wcslen(s);
    while (len > 0 && iswspace((wint_t)s[len - 1])) s[--len] = L'\0';
}

static int name_is_apple_audio(const wchar_t *name) {
    static const wchar_t *const kKw[] = {L"airpods"};
    for (size_t i = 0; i < sizeof(kKw) / sizeof(kKw[0]); ++i) {
        if (find_nocase(name, kKw[i])) return 1;
    }
    return 0;
}

const wchar_t *octans_apple_model_name(uint16_t pid) {
    switch (pid) {
    case 0x2002u: return L"AirPods (1st gen)";
    case 0x200Au: return L"AirPods Max";
    case 0x200Eu: return L"AirPods Pro";
    case 0x200Fu: return L"AirPods (2nd gen)";
    case 0x2013u: return L"AirPods (3rd gen)";
    case 0x2014u: return L"AirPods Pro 2";
    case 0x2019u: return L"AirPods 4";
    case 0x201Bu: return L"AirPods 4 (ANC)";
    case 0x201Fu: return L"AirPods Max (USB-C)";
    case 0x2024u: return L"AirPods Pro 2 (USB-C)";
    case 0x2027u: return L"AirPods Pro 3";
    case 0x202Du: return L"AirPods Max 2";
    default: return NULL;
    }
}

/* ============================================================================
 * Advertisement selection (pure)
 * ============================================================================ */

int airpods_match(const octans_ble_apple_adv_t *ads, size_t count,
                  const octans_apple_unit_t *unit, uint64_t now, octans_ble_apple_adv_t *out) {
    if (!unit->connected || !unit->addr || !octans_apple_model_name(unit->pid)) return 0;
    uint64_t latest = 0;
    for (size_t i = 0; i < count; ++i) {
        const octans_ble_apple_adv_t *a = ads + i;
        if (a->addr != unit->addr || a->model != unit->pid || a->tick_ms > now ||
            now - a->tick_ms > 10000 || a->tick_ms <= latest) continue;
        *out = *a;
        latest = a->tick_ms;
    }
    return latest != 0;
}

/* ============================================================================
 * PnP discovery
 * ============================================================================ */

typedef struct unit_acc {
    int used;
    GUID container;
    char mac[16];
    uint64_t addr;
    wchar_t name[64];
    uint16_t pid;
    int has_pnp_conn;
    int connected;
} unit_acc_t;

static unit_acc_t *acc_for(unit_acc_t *accs, size_t *count, const GUID *container,
                           const char *mac) {
    for (size_t i = 0; i < *count; ++i) {
        if (container && accs[i].used && memcmp(&accs[i].container, container, sizeof(GUID)) == 0) {
            return &accs[i];
        }
        if ((!container || !accs[i].container.Data1) && mac && mac[0] &&
            accs[i].mac[0] && strcmp(accs[i].mac, mac) == 0) {
            return &accs[i];
        }
    }
    if (*count >= OCTANS_MAX_APPLE_UNITS) return NULL;
    unit_acc_t *a = &accs[(*count)++];
    memset(a, 0, sizeof(*a));
    a->used = 1;
    if (container) a->container = *container;
    if (mac && mac[0]) strncpy(a->mac, mac, sizeof(a->mac) - 1);
    return a;
}

static void scan_enumerator(unit_acc_t *accs, size_t *count, const wchar_t *enumerator) {
    HDEVINFO hdev = SetupDiGetClassDevsW(NULL, enumerator, NULL,
                                         DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (hdev == INVALID_HANDLE_VALUE) return;

    SP_DEVINFO_DATA info;
    for (DWORD idx = 0;; ++idx) {
        memset(&info, 0, sizeof(info));
        info.cbSize = sizeof(info);
        if (!SetupDiEnumDeviceInfo(hdev, idx, &info)) break;

        wchar_t inst[256];
        inst[0] = L'\0';
        if (!SetupDiGetDeviceInstanceIdW(hdev, &info, inst, 256, NULL)) continue;

        GUID container;
        memset(&container, 0, sizeof(container));
        DEVPROPTYPE type = 0;
        int has_container = 0;
        if (SetupDiGetDevicePropertyW(hdev, &info, &OCTANS_DEVPKEY_CONTAINER_ID, &type,
                                      (PBYTE)&container, sizeof(container), NULL, 0) &&
            type == DEVPROP_TYPE_GUID && container.Data1 != 0u) {
            has_container = 1;
        }

        char mac[16];
        mac[0] = '\0';
        octans_bt_extract_mac(inst, mac);

        uint16_t vid = 0, pid = 0;
        parse_vid_pid(inst, &vid, &pid);
        const int is_apple = (vid == 0x004Cu);

        wchar_t friendly[64];
        friendly[0] = L'\0';
        if (SetupDiGetDevicePropertyW(hdev, &info, &OCTANS_DEVPKEY_FRIENDLY_NAME, &type,
                                      (PBYTE)friendly, sizeof(friendly) - sizeof(wchar_t),
                                      NULL, 0)) {
            friendly[63] = L'\0';
            clean_name(friendly);
        }

        /* Name-only Apple devices (no vendor id in the instance id) still qualify by pairing name. */
        if (!is_apple && !name_is_apple_audio(friendly)) continue;

        unit_acc_t *acc = acc_for(accs, count, has_container ? &container : NULL, mac);
        if (!acc) continue;

        if (is_apple && acc->pid == 0 && octans_apple_model_name(pid)) acc->pid = pid;
        if (mac[0] && !acc->mac[0]) strncpy(acc->mac, mac, sizeof(acc->mac) - 1);
        if (!acc->name[0] && friendly[0]) {
            wcsncpy(acc->name, friendly, 63);
            acc->name[63] = L'\0';
        }

        DEVPROPTYPE ctype = 0;
        uint8_t cval = 0;
        if (SetupDiGetDevicePropertyW(hdev, &info, &OCTANS_DEVPKEY_AEP_CONNECTED, &ctype,
                                      &cval, 1, NULL, 0) &&
            ctype == DEVPROP_TYPE_BOOLEAN) {
            acc->has_pnp_conn = 1;
            if (cval != 0) acc->connected = 1;
        }
    }
    SetupDiDestroyDeviceInfoList(hdev);
}

size_t octans_apple_enumerate_units(octans_apple_unit_t *out, size_t max_count) {
    if (!out || max_count == 0u) return 0;

    unit_acc_t accs[OCTANS_MAX_APPLE_UNITS];
    size_t count = 0;
    memset(accs, 0, sizeof(accs));

    scan_enumerator(accs, &count, L"BTHENUM");
    scan_enumerator(accs, &count, L"BTHLE");

    for (size_t i = 0; i < count; ++i) {
        if (!accs[i].used || (!accs[i].pid && !accs[i].name[0])) {
            accs[i].used = 0;
            continue;
        }
        uint64_t addr = 0;
        if (strlen(accs[i].mac) == 12u) {
            unsigned long long v = 0;
            for (int k = 0; k < 12; ++k) {
                wchar_t c = (wchar_t)accs[i].mac[k];
                v = (v << 4) | hex_val(c);
            }
            addr = (uint64_t)v;
        }
        accs[i].addr = addr;
        int pnp_conn = accs[i].has_pnp_conn ? (accs[i].connected ? 1 : 0) : -1;
        accs[i].connected = octans_bt_query_addr_connected(addr, pnp_conn);
    }

    size_t n = 0;
    /* Connected units first so a duplicate product id keeps the live unit. */
    for (int pass = 1; pass >= 0 && n < max_count; --pass) {
        for (size_t i = 0; i < count && n < max_count; ++i) {
            if (!accs[i].used) continue;
            if ((accs[i].connected ? 1 : 0) != pass) continue;

            octans_apple_unit_t *u = &out[n++];
            memset(u, 0, sizeof(*u));
            u->pid = accs[i].pid;
            u->addr = accs[i].addr;
            wcsncpy(u->name, accs[i].name, 63);
            u->name[63] = L'\0';
            u->connected = accs[i].connected;
            u->present = 1;
        }
    }
    return n;
}

int octans_apple_unit_pid_is_ambiguous(const octans_apple_unit_t *units,
                                       size_t count,
                                       uint16_t pid) {
    if (!units || pid == 0u) return 0;
    size_t live = 0u;
    for (size_t i = 0; i < count; ++i) {
        if (units[i].connected && units[i].pid == pid) {
            ++live;
            if (live > 1u) return 1;
        }
    }
    return 0;
}

/* ============================================================================
 * Reading assembly
 * ============================================================================ */

static void format_mac(uint64_t addr, char out[16]) {
    snprintf(out, 16, "%012llx", (unsigned long long)(addr & 0xFFFFFFFFFFFFULL));
}

size_t octans_airpods_poll(octans_proto_reading_t *out, size_t max_count, uint64_t now_ms) {
    if (!out || max_count == 0u) return 0;

    octans_apple_unit_t units[OCTANS_MAX_APPLE_UNITS];
    const size_t unit_count = octans_apple_enumerate_units(units, OCTANS_MAX_APPLE_UNITS);
    size_t connected_units = 0u;
    for (size_t i = 0; i < unit_count; ++i) {
        if (units[i].connected) ++connected_units;
    }
    if (octans_hid_paused()) return 0;
    if (connected_units == 0u) {
        /* Nothing live-connected: keep the Bluetooth radio idle. */
        if (octans_ble_active()) octans_ble_stop();
        return 0;
    }

    static uint64_t retry_ms;
    const int was_active = octans_ble_active();
    if (!was_active) {
        if (retry_ms && now_ms < retry_ms) return 0;
        if (octans_ble_start() != 0) {
            /* Radio off / LE stack unavailable: back off instead of hammering activation. */
            retry_ms = now_ms + 60000ULL;
            return 0;
        }
        retry_ms = 0;
        /* Hear the first proximity report: the buds advertise about once every 1-2 s. */
        for (int i = 0; i < 14; ++i) {
            octans_ble_apple_adv_t probe[8];
            if (octans_ble_snapshot(probe, 8) > 0u) break;
            if (octans_hid_wait(NULL, 150) != WAIT_TIMEOUT) return 0;
        }
    }

    octans_ble_apple_adv_t adverts[OCTANS_BLE_MAX_ADVERTS];
    const size_t adv_count = octans_ble_snapshot(adverts, OCTANS_BLE_MAX_ADVERTS);
    if (adv_count == 0u) return 0;

    size_t produced = 0;
    uint16_t used_pid[OCTANS_MAX_APPLE_UNITS];
    size_t used_n = 0;

    for (size_t i = 0; i < unit_count && produced < max_count; ++i) {
        const octans_apple_unit_t *u = &units[i];
        if (!u->connected) continue;
        if (octans_apple_unit_pid_is_ambiguous(units, unit_count, u->pid)) continue;

        int pid_taken = 0;
        for (size_t k = 0; k < used_n; ++k) {
            if (used_pid[k] == u->pid && u->pid != 0u) {
                pid_taken = 1;
                break;
            }
        }
        if (pid_taken) continue;

        octans_ble_apple_adv_t adv;
        memset(&adv, 0, sizeof(adv));
        if (!airpods_match(adverts, adv_count, u, GetTickCount64(), &adv)) {
            continue;
        }
        if (u->pid != 0u && used_n < OCTANS_MAX_APPLE_UNITS) used_pid[used_n++] = u->pid;

        /* Windows only exposes the transport-node names, so Apple's own product name for the
         * broadcast model id is the accurate label ("AirPods 4", not "AirPods Avrcp 传输").
         * The PnP name is used only when the model id is not in our table. */
        const wchar_t *model_name = octans_apple_model_name(u->pid);
        const wchar_t *name = model_name ? model_name : (u->name[0] ? u->name : L"AirPods");

        int percent = -1;
        int charging = 0;
        if (adv.single) {
            percent = adv.left >= 0 ? adv.left : adv.right;
            charging = adv.left_charging;
        } else {
            int discharge_low = -1;
            int charge_low = -1;
            if (adv.left >= 0) {
                if (adv.left_charging) {
                    if (charge_low < 0 || adv.left < charge_low) charge_low = adv.left;
                } else if (discharge_low < 0 || adv.left < discharge_low) {
                    discharge_low = adv.left;
                }
            }
            if (adv.right >= 0) {
                if (adv.right_charging) {
                    if (charge_low < 0 || adv.right < charge_low) charge_low = adv.right;
                } else if (discharge_low < 0 || adv.right < discharge_low) {
                    discharge_low = adv.right;
                }
            }
            if (discharge_low >= 0) {
                percent = discharge_low;
                charging = 0;
            } else if (charge_low >= 0) {
                percent = charge_low;
                charging = 1;
            } else {
                percent = adv.box;
                charging = adv.box_charging;
            }
        }
        if (percent < 0) continue;

        octans_proto_reading_t *r = &out[produced++];
        octans_reading_init(r);
        r->valid = 1;
        r->sample_ms = adv.tick_ms;
        r->is_estimated = 1;
        r->vid = 0x004Cu;
        r->pid = u->pid;
        r->kind = adv.single ? OCTANS_DEV_HEADSET : OCTANS_DEV_EARBUDS;
        r->conn = OCTANS_CONN_BLUETOOTH;
        r->battery_percent = (int8_t)percent;
        r->power_state = charging
            ? (percent >= 100 ? OCTANS_PWR_FULL : OCTANS_PWR_CHARGING)
            : OCTANS_PWR_DISCHARGING;
        r->battery_left = adv.single ? -1 : adv.left;
        r->battery_right = adv.single ? -1 : adv.right;
        r->battery_case = adv.single ? -1 : adv.box;
        r->battery_parts = (uint8_t)(!adv.single &&
                                     (adv.left >= 0 || adv.right >= 0 || adv.box >= 0) ? 1 : 0);
        if (r->battery_parts) {
            r->charging_parts = adv.left_charging | (adv.right_charging << 1) | (adv.box_charging << 2);
        }
        wcsncpy(r->name, name, 63);
        r->name[63] = L'\0';
        wcscpy(r->brand, L"Apple");
        if (u->addr != 0u) {
            char mac[16];
            format_mac(u->addr, mac);
            snprintf(r->stable_id, sizeof(r->stable_id), "bt:%s", mac);
        } else {
            snprintf(r->stable_id, sizeof(r->stable_id), "apple:%04x", (unsigned)u->pid);
        }
        snprintf(r->source_tag, sizeof(r->source_tag), "apple_ble");
    }
    return produced;
}
