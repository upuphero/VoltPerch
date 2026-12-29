#include <windows.h>
#include "../core/bluetooth.h"
#include "../core/hid_enum.h"
#include "../core/hid_parse.h"
#include "../core/gatt.h"
#include "../core/xinput.h"
#include "../engine/merge.h"
#include <stdio.h>
#include <string.h>

static int test_merge(void) {
    int checks = 0;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Scan failed at %d\n", __LINE__); return -1; } ++checks; } while (0)
    octans_merge_state_t m;
    octans_merge_init(&m);
    octans_proto_reading_t rows[] = {
        {.valid=1,.stable_id="receiver:A:1",.name=L"Keyboard",.source_tag="hidpp",.battery_percent=50},
        {.valid=1,.stable_id="receiver:A:2",.name=L"Keyboard",.source_tag="hidpp",.battery_percent=43},
        {.valid=1,.stable_id="bt:1",.name=L"Mouse",.conn=OCTANS_CONN_BLUETOOTH,.source_tag="pnp",.battery_percent=20},
        {.valid=1,.stable_id="bt:1",.name=L"Mouse",.conn=OCTANS_CONN_BLUETOOTH,.source_tag="ble_gatt",.battery_percent=17}
    };
    octans_merge_apply(&m, rows, 4, 10);
    CHECK(octans_merge_export(&m, NULL, 0) == 3);
    CHECK(m.slots[2].view.battery_percent == 17);
    CHECK(m.slots[2].view.is_low_battery);
    CHECK(!m.slots[0].view.is_low_battery);
    CHECK(!octans_merge_set_alias(&m, "receiver:A:1", L"Work"));
    octans_merge_apply(&m, NULL, 0, 1000);
    CHECK(!m.slots[2].in_use);
    CHECK(m.slots[0].view.power_state == OCTANS_PWR_SLEEPING);
    CHECK(m.slots[0].view.cached_reading && m.slots[0].view.updated_ms == 10);
    octans_merge_apply(&m, NULL, 0, 301000);
    CHECK(octans_merge_export(&m, NULL, 0) == 0);
    rows[0].power_state = OCTANS_PWR_CHARGING;
    octans_merge_apply(&m, rows, 4, 301100);
    CHECK(!wcscmp(m.slots[0].view.name, L"Work"));
    CHECK(m.slots[0].view.power_state == OCTANS_PWR_CHARGING);
    CHECK(!m.slots[0].view.cached_reading);
    CHECK(m.slots[2].view.updated_ms == 301100);
    rows[0].power_state = OCTANS_PWR_DISCHARGING;
    octans_merge_apply(&m, rows, 1, 302000);
    CHECK(m.slots[0].view.power_state == OCTANS_PWR_DISCHARGING);
    rows[0].battery_parts = 1;
    rows[0].charging_parts = 5;
    rows[0].battery_case = 50;
    octans_merge_apply(&m, rows, 1, 302100);
    CHECK(m.slots[0].view.charging_parts == 5 && m.slots[0].view.battery_case == 50);
    rows[0].charging_parts = 0;
    rows[0].battery_case = -1;
    octans_merge_apply(&m, rows, 1, 302200);
    CHECK(!m.slots[0].view.charging_parts && m.slots[0].view.battery_case == -1);
    m.scan_ms = 100;
    poll_result(&m, "dongle", 2, 0);
    CHECK(octans_merge_deferred(&m, "dongle", 2));
    CHECK(!octans_merge_deferred(&m, "dongle", 1));
    CHECK(!octans_merge_deferred(&m, "other", 2));
    m.scan_ms += 30000;
    CHECK(!octans_merge_deferred(&m, "dongle", 2));
    poll_result(&m, "dongle", 2, 0);
    m.scan_ms += 30000;
    CHECK(octans_merge_deferred(&m, "dongle", 2));
    poll_result(&m, "dongle", 2, 1);
    CHECK(!octans_merge_deferred(&m, "dongle", 2));
    octans_merge_init(&m);
    strcpy(rows[2].source_tag, "hid");
    octans_merge_apply(&m, rows + 2, 2, 340000);
    CHECK(octans_merge_export(&m, NULL, 0) == 1);
    CHECK(!strcmp(m.slots[0].source, "ble_gatt"));
    rows[2].battery_percent = 8;
    strcpy(rows[2].source_tag, "ble_gatt");
    octans_merge_apply(&m, rows + 2, 2, 340001);
    CHECK(m.slots[0].view.battery_percent == 8);
    return checks;
}

/* Linked into the test executable only. Exercise the production scan scheduler
 * without opening devices or logging the host's real Bluetooth inventory. */
static int present, pct, feature_reads, private_writes, bt_connected;
static int radio_mode, pad_calls, air_calls;
static octans_device_view_t latest[OCTANS_MAX_DEVICES];
static size_t latest_count;

size_t __wrap_octans_hid_enumerate(octans_hid_info_t *out, size_t cap) {
    if (!present || !cap) return 0;
    *out = (octans_hid_info_t){.vid=0xFFFF, .pid=1, .num_feature_value_caps=1,
        .feature_len=2, .path=L"synthetic", .group_key="test-usb", .product=L"Test"};
    return 1;
}
int __wrap_octans_hid_open(const wchar_t *path, int write, int read, octans_hid_dev_t *dev) {
    (void)path;
    (void)read;
    private_writes += !!write;
    memset(dev, 0, sizeof(*dev));
    return 0;
}
void __wrap_octans_hid_close(octans_hid_dev_t *dev) { (void)dev; }
int __wrap_hid_has_strength(octans_hid_dev_t *dev) { (void)dev; return 0; }
int __wrap_hid_strength(octans_hid_dev_t *dev, int input) {
    (void)dev;
    feature_reads += !input;
    return pct;
}
size_t __wrap_octans_bt_enumerate(octans_bt_battery_t *out, size_t cap) {
    if (!bt_connected || !cap) return 0;
    *out = (octans_bt_battery_t){.is_connected=1, .mac="test", .name=L"Test", .battery_percent=32};
    return 1;
}
size_t __wrap_octans_airpods_poll(octans_proto_reading_t *out, size_t cap, uint64_t now) {
    (void)out; (void)cap; (void)now;
    ++air_calls;
    return 0;
}
size_t __wrap_gatt_poll(octans_proto_reading_t *out, size_t cap, int mode,
                        const octans_merge_state_t *schedule) {
    (void)out; (void)cap; (void)schedule;
    radio_mode = mode;
    return 0;
}
size_t __wrap_octans_xinput_enumerate(octans_xinput_battery_t *out, size_t cap) {
    (void)out; (void)cap;
    ++pad_calls;
    return 0;
}

static void capture_snapshot(const octans_device_view_t *views, size_t count) {
    latest_count = count;
    memcpy(latest, views, count * sizeof(*views));
}

int test_device_scan(void) {
    int checks = test_merge();
    if (checks < 0) return -1;
    wchar_t root[MAX_PATH], ini[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, root) < MAX_PATH - 70);
    CHECK(GetTempFileNameW(root, L"vpt", 0, ini));
    CHECK(DeleteFileW(ini) && CreateDirectoryW(ini, NULL));
    CHECK(SetEnvironmentVariableW(L"APPDATA", ini));
    wcscpy(root, ini);
    wcscat(ini, L"\\VoltPerch\\config.ini");
    octans_config_t cfg = {.poll_interval_ms=60000, .ui_notify=capture_snapshot};
    octans_engine_t *eng = octans_engine_create(&cfg);
    CHECK(eng != NULL);
    present = 1; pct = 64;
    CHECK(octans_engine_poll(eng, 1) == OCTANS_OK);
    CHECK(latest_count == 1 && latest[0].battery_percent == 64);
    CHECK(feature_reads == 1 && !private_writes && radio_mode == AUTO);
    CHECK(octans_engine_poll_background(eng, 0) == OCTANS_OK && feature_reads == 1);
    present = 0;
    octans_engine_invalidate_scan(eng);
    CHECK(octans_engine_discover(eng, 0) == OCTANS_OK);
    CHECK(latest_count == 1 && latest[0].cached_reading);
    present = 1; pct = 43; bt_connected = 1;
    octans_engine_note_arrival(eng, L"synthetic");
    CHECK(octans_engine_discover(eng, 0) == OCTANS_OK);
    CHECK(latest_count == 2 && !latest[0].cached_reading && !latest[1].cached_reading);
    bt_connected = 0; pct = -1;
    CHECK(octans_engine_poll(eng, 1) == OCTANS_OK);
    CHECK(latest_count == 1 && latest[0].power_state == OCTANS_PWR_SLEEPING);
    int before = feature_reads, pads = pad_calls;
    CHECK(WritePrivateProfileStringW(L"DeviceQuery", L"Default", L"1", ini));
    octans_engine_reload_intervals(eng, GetTickCount64());
    CHECK(octans_engine_poll(eng, 1) == OCTANS_OK);
    CHECK(feature_reads == before && radio_mode == PASSIVE && pad_calls == pads);
    int air = air_calls;
    CHECK(WritePrivateProfileStringW(L"DeviceQuery", L"Default", L"2", ini));
    octans_engine_reload_intervals(eng, GetTickCount64());
    pct = 33;
    CHECK(octans_engine_poll(eng, 1) == OCTANS_OK);
    CHECK(air_calls == air && feature_reads == before + 1 && radio_mode == ACTIVE);
    CHECK(!private_writes && latest_count == 1 && latest[0].battery_percent == 33);
    char json[4096];
    CHECK(octans_engine_format_json(eng, json, sizeof(json)) > 0);
    CHECK(strstr(json, "\"source\":\"hid\"") && strstr(json, "\"stale\":false"));
    octans_engine_destroy(eng);
    DeleteFileW(ini);
    *wcsrchr(ini, L'\\') = 0;
    RemoveDirectoryW(ini);
    RemoveDirectoryW(root);
    return checks;
}
