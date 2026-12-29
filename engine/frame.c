#include "frame.h"

#include <string.h>

typedef struct mv_knot {
    uint16_t mv;
    uint8_t pct;
} mv_knot_t;

static const mv_knot_t g_curve_solaar[] = {
    {4186, 100}, {4067, 90}, {3989, 80}, {3922, 70}, {3859, 60},
    {3811, 50},  {3778, 40}, {3751, 30}, {3717, 20}, {3671, 10},
    {3646, 5},   {3579, 2},  {3500, 0}
};

static int interp_knots(uint16_t mv, const mv_knot_t *knots, size_t n) {
    if (mv >= knots[0].mv) return knots[0].pct;
    for (size_t i = 0; i + 1 < n; ++i) {
        uint16_t hi_mv = knots[i].mv;
        uint16_t lo_mv = knots[i + 1].mv;
        if (mv >= lo_mv) {
            uint32_t num = (uint32_t)(mv - lo_mv) * (uint32_t)(knots[i].pct - knots[i + 1].pct);
            uint32_t den = (uint32_t)(hi_mv - lo_mv);
            return (int)knots[i + 1].pct + octans_round_div(num, den);
        }
    }
    return knots[n - 1].pct;
}

uint8_t octans_crc_xor(const uint8_t *data, size_t start, size_t end) {
    if (!data || start > end) return 0;
    uint8_t x = 0;
    for (size_t i = start; i <= end; ++i) {
        x ^= data[i];
    }
    return x;
}

int octans_mv_to_percent(uint16_t mv, octans_curve_id_t curve) {
    switch (curve) {
    case CURVE_SOLAAR_13PT:
        return interp_knots(mv, g_curve_solaar, sizeof(g_curve_solaar) / sizeof(g_curve_solaar[0]));
    default:
        return -1;
    }
}

int octans_clamp_percent(int val) {
    if (val < 0) return 0;
    if (val > 100) return 100;
    return val;
}

int octans_round_div(uint32_t num, uint32_t den) {
    if (den == 0) return 0;
    return (int)((num + den / 2u) / den);
}

void octans_reading_init(octans_proto_reading_t *r) {
    if (!r) return;
    memset(r, 0, sizeof(*r));
    r->level = -1;
    r->battery_percent = -1;
    r->signal_percent = -1;
    r->battery_left = -1;
    r->battery_right = -1;
    r->battery_case = -1;
    r->power_state = OCTANS_PWR_UNKNOWN;
    r->kind = OCTANS_DEV_UNKNOWN;
    r->conn = OCTANS_CONN_UNKNOWN;
}
