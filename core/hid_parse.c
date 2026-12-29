#include <windows.h>
#include <hidsdi.h>
#include <hidpi.h>
#include "hid_parse.h"

int hid_percent(uint32_t raw, unsigned bits, int minimum, int maximum) {
    if (!bits || bits > 32 || maximum <= minimum) return -1;
    if (bits < 32 && (raw >> bits)) return -1;
    int64_t value = raw;
    if (minimum < 0 && (raw & (1u << (bits - 1)))) value -= 1LL << bits;
    if (value < minimum || value > maximum) return -1;
    int64_t range = (int64_t)maximum - minimum;
    return (int)(((value - minimum) * 100 + range / 2) / range);
}

int hid_strength(octans_hid_dev_t *dev, int input) {
    HIDP_REPORT_TYPE type = input ? HidP_Input : HidP_Feature;
    PHIDP_PREPARSED_DATA pp = dev->preparsed;
    HIDP_VALUE_CAPS caps[128];
    USHORT count = ARRAYSIZE(caps);
    uint8_t report[1024];
    USHORT len = input ? dev->input_len : dev->feature_len;
    if (!pp || !len || len > sizeof(report) ||
        HidP_GetValueCaps(type, caps, &count, pp) != HIDP_STATUS_SUCCESS) return -1;
    int result = -1;
    for (USHORT i = 0; i < count; ++i) {
        HIDP_VALUE_CAPS *c = &caps[i];
        if (c->UsagePage != 6 || (c->IsRange ?
            (c->Range.UsageMin > 32 || c->Range.UsageMax < 32) : c->NotRange.Usage != 32)) continue;
        if (c->LogicalMin >= c->LogicalMax || !c->IsAbsolute) continue;
        for (int j = 0; j < (input ? 32 : 1); ++j) {
            int n = input ? octans_hid_read_input(dev, report, len, 4)
                          : octans_hid_get_feature(dev, c->ReportID, report, len);
            if (n != len) break;
            if (report[0] != c->ReportID) continue;
            ULONG raw = 0;
            if (HidP_GetUsageValue(type, 6, c->LinkCollection, 32, &raw, pp,
                                   (PCHAR)report, len) != HIDP_STATUS_SUCCESS) continue;
            int pct = hid_percent(raw, c->BitSize, c->LogicalMin, c->LogicalMax);
            if (pct >= 0) result = pct;
        }
        if (result >= 0) break;
    }
    return result;
}

int hid_has_strength(octans_hid_dev_t *dev) {
    HIDP_VALUE_CAPS caps[8];
    USHORT n = ARRAYSIZE(caps);
    return dev->preparsed && dev->input_len &&
        HidP_GetSpecificValueCaps(HidP_Input, 6, 0, 32, caps, &n, dev->preparsed) == HIDP_STATUS_SUCCESS && n;
}
