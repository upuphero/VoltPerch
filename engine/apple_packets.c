#include "airpods.h"
#include <string.h>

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

static int apple_level(unsigned nibble) {
    return nibble <= 10u ? (int)nibble * 10 : -1;
}

int octans_ble_apple_is_single(uint16_t model) {
    switch (model) {
    case 0x200Au: /* AirPods Max (Lightning) */
    case 0x201Fu: /* AirPods Max (USB-C) */
    case 0x202Du: /* AirPods Max 2 */
        return 1;
    default:
        return 0;
    }
}

static int parse_proximity(const uint8_t *d, size_t len, octans_ble_apple_adv_t *out) {
    /* 07 | 19 | 01 | model_lo model_hi | status | bud levels | case+flags | ... */
    if (len < 27u || d[0] != 0x07u || d[1] != 0x19u || d[2] != 0x01u) return 0;

    uint16_t model = (uint16_t)((uint16_t)d[3] | ((uint16_t)d[4] << 8));
    if ((model & 0xFF00u) != 0x2000u) return 0;

    memset(out, 0, sizeof(*out));
    out->model = model;
    out->single = (uint8_t)(octans_ble_apple_is_single(model) ? 1 : 0);
    out->left_broadcasts = (uint8_t)((d[5] & 0x20u) ? 1 : 0);
    out->left = -1;
    out->right = -1;
    out->box = -1;

    const unsigned cur = (unsigned)(d[6] & 0x0Fu);
    const unsigned other = (unsigned)(d[6] >> 4);
    /* Byte 7: high nibble = charging flags (bit 0 / bit 1 buds, bit 2 case), low nibble = case
     * level. Captured pairs report 0xF there when the case is not answering and 0 while the buds
     * charge outside it, so neither value is a real percentage. */
    const unsigned chg = (unsigned)(d[7] >> 4);
    const unsigned case_nib = (unsigned)(d[7] & 0x0Fu);

    if (out->single) {
        /* Only one battery: the live nibble moves between low and high byte positions. */
        int pct = apple_level(cur);
        unsigned chg_bit = 0x01u;
        if (cur == 0u && other >= 1u && other <= 10u) {
            pct = apple_level(other);
            chg_bit = 0x02u;
        }
        if (pct < 0) return 0;
        out->left = (int8_t)pct;
        out->left_charging = (uint8_t)((chg & chg_bit) ? 1 : 0);
        return 1;
    }

    const unsigned left_nib = out->left_broadcasts ? cur : other;
    const unsigned right_nib = out->left_broadcasts ? other : cur;
    out->left = (int8_t)apple_level(left_nib);
    out->right = (int8_t)apple_level(right_nib);
    if (out->left >= 0) {
        out->left_charging = (uint8_t)((chg & (out->left_broadcasts ? 0x01u : 0x02u)) ? 1 : 0);
    }
    if (out->right >= 0) {
        out->right_charging = (uint8_t)((chg & (out->left_broadcasts ? 0x02u : 0x01u)) ? 1 : 0);
    }
    /* 0 is not a usable case reading on the pairs seen so far: the byte sits at 0 while the buds
     * are out of the case, so showing "case 0 %" would be a false alarm. */
    out->box = (case_nib == 0u) ? (int8_t)-1 : (int8_t)apple_level(case_nib);
    if (out->box >= 0) out->box_charging = (uint8_t)((chg & 0x04u) ? 1 : 0);
    return (out->left >= 0 || out->right >= 0 || out->box >= 0) ? 1 : 0;
}

int octans_ble_parse_apple(const uint8_t *data, size_t len, octans_ble_apple_adv_t *out) {
    if (!data || !out || len < 2u) return 0;
    /* The manufacturer payload may hold several Apple continuity TLVs; walk them. */
    for (size_t i = 0; i + 1u < len;) {
        unsigned type = data[i];
        unsigned body = data[i + 1u];
        if (i + 2u + body > len) break;
        if (type == 0x07u && body >= 25u && parse_proximity(data + i, 2u + body, out)) {
            return 1;
        }
        i += 2u + body;
    }
    return 0;
}
