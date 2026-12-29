#include "../engine/merge.h"
#include <stdio.h>
#include <string.h>

int test_device_scan(void) {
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
