#include <windows.h>
#include <devpropdef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "octans_core.h"
#include "octans_ui_api.h"
#include "../core/bluetooth.h"
#include "../core/ble_adverts.h"
#include "../core/xinput.h"
#include "../engine/family_request.h"
#include "../engine/frame.h"
#include "../engine/hidpp.h"
#include "../engine/airpods.h"
#include "../engine/merge.h"
#include "../engine/poll_schedule.h"

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(expr) do { \
    ++g_tests_run; \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        ++g_tests_failed; \
    } \
} while (0)

#define ASSERT_EQ_INT(expected, actual) do { \
    ++g_tests_run; \
    long long _e = (long long)(expected); \
    long long _a = (long long)(actual); \
    if (_e != _a) { \
        fprintf(stderr, "FAIL %s:%d: %s expected %lld got %lld\n", \
                __FILE__, __LINE__, #actual, _e, _a); \
        ++g_tests_failed; \
    } \
} while (0)

static void test_hidpp_c54f(void) {
    octans_hid_info_t h = {.vid=0x046D,.pid=0xC54F,.usage_page=0xFF43,.usage=0x0301,
                            .input_len=7,.output_len=7};
    ASSERT_EQ_INT(7, octans_hidpp_c54f_report_size(&h));
    h.usage = 0x0302;
    ASSERT_EQ_INT(0, octans_hidpp_c54f_report_size(&h));
    h.input_len = h.output_len = 20;
    ASSERT_EQ_INT(20, octans_hidpp_c54f_report_size(&h));
    h.is_system_exclusive = 1;
    ASSERT_EQ_INT(0, octans_hidpp_c54f_report_size(&h));
    h.is_system_exclusive = 0; h.is_bluetooth = 1;
    ASSERT_EQ_INT(0, octans_hidpp_c54f_report_size(&h));
    h.is_bluetooth = 0; h.pid = 0xC54E;
    ASSERT_EQ_INT(0, octans_hidpp_c54f_report_size(&h));
    h.pid = 0xC54F; h.input_len = 19;
    ASSERT_EQ_INT(0, octans_hidpp_c54f_report_size(&h));
    octans_proto_reading_t a = {.stable_id="hidpp:046d:c54f:slot1",.name=L"Other mouse"}, b = a;
    octans_hidpp_c54f_identity("receiver A", 1, &a);
    octans_hidpp_c54f_identity("receiver B", 1, &b);
    ASSERT_TRUE(strstr(a.stable_id,"receiver:") && strcmp(a.stable_id,b.stable_id));
    ASSERT_TRUE(!wcscmp(a.name, L"Other mouse"));
    strcpy(b.stable_id, "hidpp:1234abcd");
    octans_hidpp_c54f_identity("receiver B", 1, &b);
    ASSERT_TRUE(!strcmp(b.stable_id, "hidpp:1234abcd"));
}

static void test_hidpp(void) {
    uint8_t req20[20];
    octans_hidpp_build_long(0x01u, 0x05u, 0x01u, 0x0Au, NULL, 0, req20);
    ASSERT_EQ_INT(0x11, req20[0]);
    ASSERT_EQ_INT(0x01, req20[1]);
    ASSERT_EQ_INT(0x05, req20[2]);
    ASSERT_EQ_INT(0x1A, req20[3]);

    uint8_t err_frame[20] = {0x11, 0x01, 0xFF, 0x00, 0x1A, 0x09};
    uint8_t err_code = 0;
    ASSERT_EQ_INT(1, octans_hidpp_parse_error(err_frame, 20, &err_code));
    ASSERT_EQ_INT(0x09, err_code);

    uint8_t err10[7] = {0x10, 0x02, 0x8F, 0x00, 0x1A, 0x01};
    ASSERT_EQ_INT(1, octans_hidpp_parse_error(err10, 7, &err_code));
    ASSERT_EQ_INT(0x01, err_code);

    octans_proto_reading_t r;
    octans_reading_init(&r);
    const uint8_t p1004[4] = {78, 0x04, 0x00, 0x00};
    ASSERT_EQ_INT(1, octans_hidpp_parse_unified_battery(p1004, 4, &r));
    ASSERT_EQ_INT(78, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_DISCHARGING, r.power_state);
    ASSERT_EQ_INT(0, r.is_estimated);

    /* Approx flag when pct == 0 or soc_supported == 0 (level 4->60%, 8->100%) */
    octans_reading_init(&r);
    const uint8_t p1004_approx[4] = {0, 0x02, 0x01, 0x00};
    ASSERT_EQ_INT(1, octans_hidpp_parse_unified_battery(p1004_approx, 4, &r));
    ASSERT_EQ_INT(20, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_CHARGING, r.power_state);
    ASSERT_EQ_INT(1, r.is_estimated);

    octans_reading_init(&r);
    const uint8_t p1004_nosoc[4] = {42, 0x04, 0x00, 0x00}; /* soc_supported=0 -> must ignore byte0 and use level 4=60% */
    ASSERT_EQ_INT(1, octans_hidpp_parse_unified_battery_ex(p1004_nosoc, 4, 0, &r));
    ASSERT_EQ_INT(60, r.battery_percent);
    ASSERT_EQ_INT(1, r.is_estimated);

    /* 0x1000: normal + charging-0 rejected + full-0 -> 100% */
    octans_reading_init(&r);
    const uint8_t p1000[4] = {64, 50, 0x03, 0x00};
    ASSERT_EQ_INT(1, octans_hidpp_parse_battery_status(p1000, 4, &r));
    ASSERT_EQ_INT(64, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_FULL, r.power_state);

    octans_reading_init(&r);
    const uint8_t p1000_chg0[4] = {0, 0, 0x01, 0x00};
    ASSERT_EQ_INT(0, octans_hidpp_parse_battery_status(p1000_chg0, 4, &r));

    octans_reading_init(&r);
    const uint8_t p1000_full0[4] = {0, 0, 0x03, 0x00};
    ASSERT_EQ_INT(1, octans_hidpp_parse_battery_status(p1000_full0, 4, &r));
    ASSERT_EQ_INT(100, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_FULL, r.power_state);

    /* 0x1001 voltage (3989 mV = 80%, full 0x81, charging 0x80, undefined 0x83 guard) */
    octans_reading_init(&r);
    const uint8_t p1001[4] = {0x0F, 0x95, 0x81, 0x00};
    ASSERT_EQ_INT(1, octans_hidpp_parse_battery_voltage(p1001, 4, &r));
    ASSERT_EQ_INT(3989, r.voltage_mv);
    ASSERT_EQ_INT(80, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_FULL, r.power_state);

    octans_reading_init(&r);
    const uint8_t p1001_chg[4] = {0x0F, 0x95, 0x80, 0x00};
    ASSERT_EQ_INT(1, octans_hidpp_parse_battery_voltage(p1001_chg, 4, &r));
    ASSERT_EQ_INT(OCTANS_PWR_CHARGING, r.power_state);

    octans_reading_init(&r);
    const uint8_t p1001_83[4] = {0x0F, 0x95, 0x83, 0x00}; /* bit0..2=3 undefined -> NOT full/charging */
    ASSERT_EQ_INT(1, octans_hidpp_parse_battery_voltage(p1001_83, 4, &r));
    ASSERT_EQ_INT(OCTANS_PWR_DISCHARGING, r.power_state);

    /* 0x1F20 ADC: connected+charging (0x03), full (0x05), unlinked (0x00) */
    octans_reading_init(&r);
    const uint8_t p1f20[4] = {0x0E, 0xE3, 0x03, 0x00}; /* 3811 mV = 50%, connected+charging */
    ASSERT_EQ_INT(1, octans_hidpp_parse_adc_battery(p1f20, 4, &r));
    ASSERT_EQ_INT(50, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_CHARGING, r.power_state);

    octans_reading_init(&r);
    const uint8_t p1f20_full[4] = {0x10, 0x5E, 0x05, 0x00}; /* 4190 mV = 100%, connected+full */
    ASSERT_EQ_INT(1, octans_hidpp_parse_adc_battery(p1f20_full, 4, &r));
    ASSERT_EQ_INT(OCTANS_PWR_FULL, r.power_state);

    octans_reading_init(&r);
    const uint8_t p1f20_off[4] = {0x0E, 0xE3, 0x00, 0x00};
    ASSERT_EQ_INT(0, octans_hidpp_parse_adc_battery(p1f20_off, 4, &r));

    /* 0x0104 CentPP Audio SoC */
    octans_reading_init(&r);
    const uint8_t p0104[4] = {74, 0x80, 0x00, 0x00};
    ASSERT_EQ_INT(1, octans_hidpp_parse_centpp_soc(p0104, 4, &r));
    ASSERT_EQ_INT(74, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_CHARGING, r.power_state);

    /* modelId prefix classification */
    octans_device_kind_t mk = OCTANS_DEV_UNKNOWN;
    ASSERT_EQ_INT(1, octans_hidpp_classify_model_id("MOUSE.g502_hero", &mk));
    ASSERT_EQ_INT(OCTANS_DEV_MOUSE, mk);
    ASSERT_EQ_INT(1, octans_hidpp_classify_model_id("HEADSET.g733", &mk));
    ASSERT_EQ_INT(OCTANS_DEV_HEADSET, mk);
    ASSERT_EQ_INT(-1, octans_hidpp_classify_model_id("WHEEL.g923", &mk));
    ASSERT_EQ_INT(-1, octans_hidpp_classify_model_id("GAMEPAD.f710", &mk));

    /* HID++ 1.0 reg 0x0D, 0x07 (4-level & direct pct), and 0x0F (voltage) */
    octans_reading_init(&r);
    const uint8_t reg0d[3] = {55, 0x00, 0x50};
    ASSERT_EQ_INT(1, octans_hidpp_parse_v10_reg0d(reg0d, 3, &r));
    ASSERT_EQ_INT(55, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_CHARGING, r.power_state);

    octans_reading_init(&r);
    const uint8_t reg07[2] = {5, 0x22};
    ASSERT_EQ_INT(1, octans_hidpp_parse_v10_reg07(reg07, 2, &r));
    ASSERT_EQ_INT(50, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_FULL, r.power_state);

    octans_reading_init(&r);
    const uint8_t reg07_pct[4] = {68, 0x00, 0x00, 0x01};
    ASSERT_EQ_INT(1, octans_hidpp_parse_v10_reg07(reg07_pct, 4, &r));
    ASSERT_EQ_INT(68, r.battery_percent);
    ASSERT_EQ_INT(OCTANS_PWR_CHARGING, r.power_state);

    octans_reading_init(&r);
    const uint8_t reg0f[2] = {0x0E, 0xE3}; /* 3811 mV = 50% */
    ASSERT_EQ_INT(1, octans_hidpp_parse_v10_reg0f(reg0f, 2, &r));
    ASSERT_EQ_INT(50, r.battery_percent);
}
static void test_poll_interval_config(void) {
    ASSERT_EQ_INT(60000, (int)octans_normalize_poll_interval_ms(0u));
    ASSERT_EQ_INT((int)OCTANS_MIN_POLL_INTERVAL_MS, (int)octans_normalize_poll_interval_ms(1000u));
    ASSERT_EQ_INT(30000, (int)octans_normalize_poll_interval_ms(30000u));
    ASSERT_EQ_INT((int)OCTANS_MAX_POLL_INTERVAL_MS,
                  (int)octans_normalize_poll_interval_ms(OCTANS_MAX_POLL_INTERVAL_MS + 1u));
    ASSERT_EQ_INT(OCTANS_ERR_INVALID_ARG, octans_engine_set_poll_interval_ms(NULL, 30000u));

    octans_engine_t *eng = octans_engine_create(NULL);
    ASSERT_TRUE(eng != NULL);
    ASSERT_EQ_INT(OCTANS_OK, octans_engine_set_poll_interval_ms(eng, 60000u));
    octans_engine_destroy(eng);

    octans_poll_schedule_t sched;
    octans_poll_schedule_init(&sched, 1000u, 15000u);
    ASSERT_EQ_INT(16000, (int)sched.next_poll_ms);
    ASSERT_EQ_INT(15000, (int)sched.interval_ms);
    ASSERT_EQ_INT(5000, (int)octans_poll_schedule_wait_ms(&sched, 11000u));
    ASSERT_EQ_INT(0, octans_poll_schedule_set_interval(&sched, 12000u, 15000u));
    ASSERT_EQ_INT(16000, (int)sched.next_poll_ms);
    ASSERT_EQ_INT(1, octans_poll_schedule_set_interval(&sched, 12000u, 30000u));
    ASSERT_EQ_INT(42000, (int)sched.next_poll_ms);
    ASSERT_EQ_INT(30000, (int)octans_poll_schedule_wait_ms(&sched, 12000u));
    ASSERT_EQ_INT(1, octans_poll_schedule_set_interval(&sched, 12000u, 1000u));
    ASSERT_EQ_INT(OCTANS_MIN_POLL_INTERVAL_MS, (int)sched.interval_ms);
    ASSERT_EQ_INT(12000 + OCTANS_MIN_POLL_INTERVAL_MS, (int)sched.next_poll_ms);
    octans_poll_schedule_mark_polled(&sched, 45000u);
    ASSERT_EQ_INT(45000 + OCTANS_MIN_POLL_INTERVAL_MS, (int)sched.next_poll_ms);
    ASSERT_EQ_INT(0, (int)octans_poll_schedule_wait_ms(&sched, 60000u));
}

static void test_apple_ble_proximity_decode(void) {
    /* AirPods 4 (0x2019): left bud broadcasts, left 100%, right 80%, case 50%, nothing charging. */
    static const uint8_t dual[27] = {
        0x07, 0x19, 0x01, 0x19, 0x20, 0x20, 0x8A, 0x05,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    octans_ble_apple_adv_t adv;
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(1, octans_ble_parse_apple(dual, sizeof(dual), &adv));
    ASSERT_EQ_INT(0x2019, adv.model);
    ASSERT_EQ_INT(0, adv.single);
    ASSERT_EQ_INT(1, adv.left_broadcasts);
    ASSERT_EQ_INT(100, adv.left);
    ASSERT_EQ_INT(80, adv.right);
    ASSERT_EQ_INT(50, adv.box);
    ASSERT_EQ_INT(0, adv.left_charging);
    ASSERT_EQ_INT(0, adv.right_charging);
    ASSERT_EQ_INT(0, adv.box_charging);

    /* Same nibbles, but the right bud is the one broadcasting: the two sides swap. */
    static const uint8_t mirrored[27] = {
        0x07, 0x19, 0x01, 0x19, 0x20, 0x00, 0x8A, 0x05,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(1, octans_ble_parse_apple(mirrored, sizeof(mirrored), &adv));
    ASSERT_EQ_INT(0, adv.left_broadcasts);
    ASSERT_EQ_INT(80, adv.left);
    ASSERT_EQ_INT(100, adv.right);

    /* Charging bits: the broadcasting bud charges, the case reports 50%. */
    static const uint8_t charging[27] = {
        0x07, 0x19, 0x01, 0x19, 0x20, 0x20, 0x8A, 0x15,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(1, octans_ble_parse_apple(charging, sizeof(charging), &adv));
    ASSERT_EQ_INT(100, adv.left);
    ASSERT_EQ_INT(1, adv.left_charging);
    ASSERT_EQ_INT(0, adv.right_charging);
    ASSERT_EQ_INT(50, adv.box);
    ASSERT_EQ_INT(0, adv.box_charging);

    /* Byte 7 layout guard: high nibble holds the charging flags, low nibble the case level.
     * 0x03 = case 30 %, nothing charging, the shape a real pair reports while idling. */
    static const uint8_t case_low[27] = {
        0x07, 0x19, 0x01, 0x19, 0x20, 0x20, 0x23, 0x03,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(1, octans_ble_parse_apple(case_low, sizeof(case_low), &adv));
    ASSERT_EQ_INT(30, adv.left);
    ASSERT_EQ_INT(20, adv.right);
    ASSERT_EQ_INT(30, adv.box);
    ASSERT_EQ_INT(0, adv.left_charging);
    ASSERT_EQ_INT(0, adv.box_charging);

    /* 0x70 = both buds and the case charging, case nibble 0: the pair is charging outside the
     * case and is not answering for the case, so the level stays unknown instead of a false "0 %". */
    static const uint8_t case_silent[27] = {
        0x07, 0x19, 0x01, 0x19, 0x20, 0x20, 0x8A, 0x70,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(1, octans_ble_parse_apple(case_silent, sizeof(case_silent), &adv));
    ASSERT_EQ_INT(-1, adv.box);
    ASSERT_EQ_INT(1, adv.left_charging);
    ASSERT_EQ_INT(1, adv.right_charging);

    /* Case charging flag is bit 2 of the flags nibble; 0x43 = case 30 %, case charging. */
    static const uint8_t case_charge[27] = {
        0x07, 0x19, 0x01, 0x19, 0x20, 0x20, 0x8A, 0x43,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(1, octans_ble_parse_apple(case_charge, sizeof(case_charge), &adv));
    ASSERT_EQ_INT(30, adv.box);
    ASSERT_EQ_INT(1, adv.box_charging);
    ASSERT_EQ_INT(0, adv.left_charging);

    /* AirPods Max (0x200A) is single-battery: one level, no phantom 0% second bud. */
    static const uint8_t headband[27] = {
        0x07, 0x19, 0x01, 0x0A, 0x20, 0x00, 0x06, 0x18,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(1, octans_ble_parse_apple(headband, sizeof(headband), &adv));
    ASSERT_EQ_INT(0x200A, adv.model);
    ASSERT_EQ_INT(1, adv.single);
    ASSERT_EQ_INT(60, adv.left);
    ASSERT_EQ_INT(-1, adv.right);
    ASSERT_EQ_INT(-1, adv.box);
    ASSERT_EQ_INT(1, adv.left_charging);

    /* All-nibble 0xF means unknown: nothing usable, so the report is rejected. */
    static const uint8_t unknown[27] = {
        0x07, 0x19, 0x01, 0x19, 0x20, 0x20, 0xFF, 0x0F,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(0, octans_ble_parse_apple(unknown, sizeof(unknown), &adv));

    /* Non-audio Apple product id and truncated payloads must be rejected. */
    static const uint8_t wrong_model[27] = {
        0x07, 0x19, 0x01, 0x34, 0x12, 0x20, 0x8A, 0x05,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    ASSERT_EQ_INT(0, octans_ble_parse_apple(wrong_model, sizeof(wrong_model), &adv));
    ASSERT_EQ_INT(0, octans_ble_parse_apple(dual, 26, &adv));
    ASSERT_EQ_INT(0, octans_ble_parse_apple(NULL, 0, &adv));

    /* A preceding continuity TLV must be skipped, not abort the walk. */
    static const uint8_t prefixed[32] = {
        0x0A, 0x03, 0xAA, 0xBB, 0xCC,
        0x07, 0x19, 0x01, 0x19, 0x20, 0x20, 0x8A, 0x05,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    memset(&adv, 0, sizeof(adv));
    ASSERT_EQ_INT(1, octans_ble_parse_apple(prefixed, sizeof(prefixed), &adv));
    ASSERT_EQ_INT(0x2019, adv.model);
    ASSERT_EQ_INT(100, adv.left);
}

#include "../core/hid_parse.h"
#include "../core/gatt.h"

static void test_providers(void) {
    ASSERT_TRUE(octans_bt_is_live_connected(1,-1,0,95));
    ASSERT_TRUE(!octans_bt_is_live_connected(0,0,0,95));
    ASSERT_TRUE(!octans_bt_is_live_connected(-1,-1,-1,95));
    ASSERT_TRUE(!octans_bt_is_live_connected(1,1,1,101));
    uint8_t level = 0;
    ASSERT_EQ_INT(0, bt_battery_property(DEVPROP_TYPE_BYTE, &level, 1));
    ASSERT_EQ_INT(-1, bt_battery_property(DEVPROP_TYPE_UINT32, &level, 1));
    ASSERT_EQ_INT(-1, bt_battery_property(DEVPROP_TYPE_BYTE, &level, 0));
    ASSERT_EQ_INT(-1, bt_battery_property(DEVPROP_TYPE_BYTE, NULL, 1));
    ASSERT_EQ_INT(0, gatt_level(&level, 1));
    ASSERT_EQ_INT(-1, gatt_level(&level, 2));
    ASSERT_EQ_INT(-1, gatt_level(NULL, 0));
    level = 101;
    ASSERT_EQ_INT(-1, bt_battery_property(DEVPROP_TYPE_BYTE, &level, 1));
    ASSERT_EQ_INT(-1, gatt_level(&level, 1));
    ASSERT_EQ_INT(50, hid_percent(55,8,10,100));
    ASSERT_EQ_INT(0, hid_percent(128,8,-128,127));
    ASSERT_EQ_INT(100, hid_percent(255,8,0,255));
    ASSERT_EQ_INT(-1, hid_percent(10,8,10,10));
    ASSERT_EQ_INT(-1, hid_percent(101,8,0,100));
    int pct, wired;
    const int values[] = {5,25,60,100};
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(octans_xinput_map_battery(2,i,&pct,&wired));
        ASSERT_EQ_INT(values[i],pct);
    }
    ASSERT_TRUE(!octans_xinput_map_battery(1,0,&pct,&wired) && wired);
    ASSERT_TRUE(!octans_xinput_map_battery(0,0,&pct,&wired) && !wired);
    ASSERT_TRUE(!octans_xinput_map_battery(255,0,&pct,&wired) && pct == -1);
    ASSERT_TRUE(!octans_xinput_map_battery(3,4,&pct,&wired));
    uint8_t reply[91], status, value;
    octans_proto_build_razer90(0x1f,0x80,reply);
    reply[1] = 2;
    reply[10] = 190;
    reply[89] = octans_crc_xor(reply,3,88);
    ASSERT_TRUE(octans_proto_parse_razer90_tx(reply,91,0x80,0x1f,&status,&value));
    ASSERT_TRUE(status == 2 && value == 190);
    ASSERT_TRUE(!octans_proto_parse_razer90_tx(reply,89,0x80,0x1f,&status,&value));
    ASSERT_TRUE(!octans_proto_parse_razer90_tx(reply,91,0x80,0x3f,&status,&value));
    reply[89] ^= 1;
    ASSERT_TRUE(!octans_proto_parse_razer90_tx(reply,91,0x80,0x1f,&status,&value));
    octans_hid_info_t h = {.vid=0x1532,.pid=0x00b7,.usage_page=1,.usage=2,.feature_len=91};
    ASSERT_TRUE(razer_match(&h) >= 0);
    h.pid = 0xffff;
    ASSERT_EQ_INT(-1,razer_match(&h));
    octans_apple_unit_t u = {.connected=1,.pid=0x2019,.addr=1};
    octans_ble_apple_adv_t a = {.addr=2,.model=u.pid,.tick_ms=100}, b;
    ASSERT_TRUE(!airpods_match(&a,1,&u,120,&b));
    a.addr = 1;
    ASSERT_TRUE(airpods_match(&a,1,&u,120,&b));
    ASSERT_TRUE(!airpods_match(&a,1,&u,10200,&b));
    u.connected = 0;
    ASSERT_TRUE(!airpods_match(&a,1,&u,120,&b));
}

int test_device_scan(void);
int main(void) {
    test_hidpp_c54f();
    test_hidpp();
    test_apple_ble_proximity_decode();
    test_poll_interval_config();
    test_providers();
    int checks = test_device_scan();
    printf("Engine: %d/%d passed. Simulated scan: %d checks\n",
           g_tests_run - g_tests_failed, g_tests_run, checks);
    return g_tests_failed || checks <= 0;
}
