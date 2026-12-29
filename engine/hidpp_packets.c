#include "hidpp.h"
#include <string.h>

int octans_hidpp_is_receiver_pid(uint16_t pid, const wchar_t *product) {
    (void)product;
    static const uint16_t rx_pids[] = {
        0xC548,                                                                                                   /* Bolt */
        0xC52B, 0xC532,                                                                         /* Unifying */
        0xC52F, 0xC518, 0xC51A, 0xC51B,
        0xC521, 0xC525, 0xC526,                                               /* Nano */
        0xC52E, 0xC531, 0xC534, 0xC535, 0xC537,
        0xC539, 0xC53A, 0xC53D, 0xC53F,
        0xC541, 0xC543, 0xC545,                                               /* Lightspeed */
        0xC547, 0xC54B, 0xC54D,
        0xC54E, 0xC54F, 0xC550
    };
    for (size_t i = 0; i < sizeof(rx_pids) / sizeof(rx_pids[0]); ++i) {
        if (pid == rx_pids[i]) return 1;
    }
    return 0;
}

void octans_hidpp_build_long(uint8_t slot,
                             uint8_t feat_idx,
                             uint8_t fn,
                             uint8_t swid,
                             const uint8_t *params,
                             size_t param_len,
                             uint8_t out20[20]) {
    memset(out20, 0, 20);
    out20[0] = 0x11u;
    out20[1] = slot;
    out20[2] = feat_idx;
    out20[3] = (uint8_t)(((fn & 0x0Fu) << 4) | (swid & 0x0Fu));
    if (params && param_len > 0) {
        size_t n = param_len > 16 ? 16 : param_len;
        memcpy(out20 + 4, params, n);
    }
}

void octans_hidpp_build_short(uint8_t slot, uint8_t sub_id, uint8_t reg, uint8_t out7[7]) {
    memset(out7, 0, 7);
    out7[0] = 0x10u;
    out7[1] = slot;
    out7[2] = sub_id;
    out7[3] = reg;
}

int octans_hidpp_parse_error(const uint8_t *frame, size_t len, uint8_t *out_err) {
    if (!frame || len < 6) return 0;
    if ((frame[0] == 0x11u && frame[2] == 0xFFu) ||
        (frame[0] == 0x10u && frame[2] == 0x8Fu)) {
        if (out_err) *out_err = frame[5];
        return 1;
    }
    return 0;
}

int octans_hidpp_parse_unified_battery_ex(const uint8_t *params,
                                          size_t len,
                                          int soc_supported,
                                          octans_proto_reading_t *out) {
    if (!params || len < 3 || !out) return 0;
    uint8_t pct = params[0];
    uint8_t level = params[1];
    uint8_t status = params[2];

    if (soc_supported && pct > 0 && pct <= 100) {
        out->battery_percent = (int8_t)pct;
        out->is_estimated = 0;
    } else if (!soc_supported || pct == 0) {
        /* 0x1004 level bitmap: 1=critical(5%), 2=low(20%), 4=good(60%), 8=full(100%) */
        int approx = -1;
        if (level & 0x08u) approx = 100;
        else if (level & 0x04u) approx = 60;
        else if (level & 0x02u) approx = 20;
        else if (level & 0x01u) approx = 5;
        if (approx < 0) return 0;
        out->battery_percent = (int8_t)approx;
        out->is_estimated = 1;
    } else {
        return 0;
    }

    /* status: 0=discharging, 1=charging, 2=almost_full, 3=full, 4=slow_charge */
    if (status == 3u) {
        out->power_state = OCTANS_PWR_FULL;
    } else if (status >= 1u && status <= 4u) {
        out->power_state = OCTANS_PWR_CHARGING;
    } else {
        out->power_state = OCTANS_PWR_DISCHARGING;
    }
    out->valid = 1;
    return 1;
}

int octans_hidpp_parse_unified_battery(const uint8_t *params, size_t len, octans_proto_reading_t *out) {
    return octans_hidpp_parse_unified_battery_ex(params, len, 1, out);
}

int octans_hidpp_parse_battery_status(const uint8_t *params, size_t len, octans_proto_reading_t *out) {
    if (!params || len < 3 || !out) return 0;
    uint8_t pct = params[0];
    uint8_t status = params[2];

    /* 0x1000 quirk: while charging, firmware often reports dischargeLevel == 0.
     * Never report 0%; if full (status == 3), map to 100%, else fail and fall through. */
    if (pct == 0u) {
        if (status == 3u) {
            out->battery_percent = 100;
            out->is_estimated = 0;
            out->power_state = OCTANS_PWR_FULL;
            out->valid = 1;
            return 1;
        }
        return 0;
    }
    if (pct > 100u) return 0;

    out->battery_percent = (int8_t)pct;
    out->is_estimated = 0;
    if (status == 3u) {
        out->power_state = OCTANS_PWR_FULL;
    } else if (status >= 1u && status <= 4u) {
        out->power_state = OCTANS_PWR_CHARGING;
    } else {
        out->power_state = OCTANS_PWR_DISCHARGING;
    }
    out->valid = 1;
    return 1;
}

int octans_hidpp_parse_battery_voltage(const uint8_t *params, size_t len, octans_proto_reading_t *out) {
    if (!params || len < 3 || !out) return 0;
    uint16_t mv = (uint16_t)(((uint16_t)params[0] << 8) | params[1]);
    if (mv < 2000u || mv > 5000u) return 0;

    /* 0x1001 flags: bit7=externalPower; bit0..2=chargeState (0=charging, 1=full, 2=not charging, 3..7=undefined).
     * Critical guard: flags==0x83 has cs==3 (undefined) and MUST NOT be treated as full or charging! */
    uint8_t flags = params[2];
    int ext = (flags & 0x80u) != 0;
    uint8_t cs = (uint8_t)(flags & 0x07u);
    int charging = ext && (cs == 0u);
    int full = ext && (cs == 1u);

    out->voltage_mv = mv;
    out->battery_percent = (int8_t)octans_mv_to_percent(mv, CURVE_SOLAAR_13PT);
    out->is_estimated = 1;
    out->power_state = full ? OCTANS_PWR_FULL : (charging ? OCTANS_PWR_CHARGING : OCTANS_PWR_DISCHARGING);
    out->valid = 1;
    return 1;
}

int octans_hidpp_parse_adc_battery(const uint8_t *params, size_t len, octans_proto_reading_t *out) {
    if (!params || len < 3 || !out) return 0;
    uint8_t flags = params[2];
    if ((flags & 0x01u) == 0u) return 0; /* bit0=link: headset disconnected/off */
    uint16_t mv = (uint16_t)(((uint16_t)params[0] << 8) | params[1]);
    if (mv < 2000u || mv > 5000u) return 0;

    int full = (flags & 0x04u) != 0;
    int charging = (flags & 0x02u) != 0;
    out->voltage_mv = mv;
    out->battery_percent = (int8_t)octans_mv_to_percent(mv, CURVE_SOLAAR_13PT);
    out->is_estimated = 1;
    out->power_state = full ? OCTANS_PWR_FULL : (charging ? OCTANS_PWR_CHARGING : OCTANS_PWR_DISCHARGING);
    out->valid = 1;
    return 1;
}

int octans_hidpp_parse_centpp_soc(const uint8_t *params, size_t len, octans_proto_reading_t *out) {
    if (!params || len < 2 || !out) return 0;
    uint8_t pct = params[0];
    if (pct == 0u || pct > 100u) return 0;
    int charging = (params[1] & 0x80u) != 0;
    out->battery_percent = (int8_t)pct;
    out->is_estimated = 0;
    if (charging && pct >= 100u) {
        out->power_state = OCTANS_PWR_FULL;
    } else if (charging) {
        out->power_state = OCTANS_PWR_CHARGING;
    } else {
        out->power_state = OCTANS_PWR_DISCHARGING;
    }
    out->valid = 1;
    return 1;
}

int octans_hidpp_parse_v10_reg0d(const uint8_t *params, size_t len, octans_proto_reading_t *out) {
    if (!params || len < 3 || !out) return 0;
    uint8_t pct = params[0];
    if (pct == 0u || pct > 100u) return 0;

    uint8_t st_hi = (uint8_t)(params[2] & 0xF0u);
    out->battery_percent = (int8_t)pct;
    out->is_estimated = 0;
    if (st_hi == 0x90u) {
        out->power_state = OCTANS_PWR_FULL;
    } else if (st_hi == 0x50u) {
        out->power_state = OCTANS_PWR_CHARGING;
    } else {
        out->power_state = OCTANS_PWR_DISCHARGING;
    }
    out->valid = 1;
    return 1;
}

int octans_hidpp_parse_v10_reg07(const uint8_t *params, size_t len, octans_proto_reading_t *out) {
    if (!params || len < 2 || !out) return 0;
    uint8_t lvl = params[0];
    uint8_t chg = params[1];

    /* Format A: Classic Unifying 4-level register (lvl in {1,3,5,7} with chg 0x20-series or 2-3B reply) */
    int is_legacy_4lvl = (lvl == 1u || lvl == 3u || lvl == 5u || lvl == 7u) &&
                         (len < 4u || (chg & 0x20u) != 0u || (params[2] == 0u && params[3] == 0u));
    if (is_legacy_4lvl) {
        int pct = -1;
        switch (lvl) {
        case 7: pct = 90; break;
        case 5: pct = 50; break;
        case 3: pct = 20; break;
        case 1: pct = 5; break;
        default: break;
        }
        if (pct < 0) return 0;

        out->battery_percent = (int8_t)pct;
        out->is_estimated = 1;
        if ((chg & 0x22u) == 0x22u) {
            out->power_state = OCTANS_PWR_FULL;
        } else if ((chg & 0x21u) == 0x21u) {
            out->power_state = OCTANS_PWR_CHARGING;
        } else {
            out->power_state = OCTANS_PWR_DISCHARGING;
        }
        out->valid = 1;
        return 1;
    }

    /* Format B: Direct percentage register (p[0]=1..100, p[3] bit0=charging, bit1=full) */
    if (lvl >= 1u && lvl <= 100u) {
        uint8_t st = (len >= 4u) ? params[3] : 0u;
        out->battery_percent = (int8_t)lvl;
        out->is_estimated = 0;
        if (st & 0x02u) {
            out->power_state = OCTANS_PWR_FULL;
        } else if (st & 0x01u) {
            out->power_state = OCTANS_PWR_CHARGING;
        } else {
            out->power_state = OCTANS_PWR_DISCHARGING;
        }
        out->valid = 1;
        return 1;
    }

    return 0;
}

int octans_hidpp_parse_v10_reg0f(const uint8_t *params, size_t len, octans_proto_reading_t *out) {
    if (!params || len < 2 || !out) return 0;
    uint16_t mv = (uint16_t)(((uint16_t)params[0] << 8) | params[1]);
    if (mv < 2000u || mv > 5000u) return 0;
    out->voltage_mv = mv;
    out->battery_percent = (int8_t)octans_mv_to_percent(mv, CURVE_SOLAAR_13PT);
    out->is_estimated = 1;
    out->power_state = OCTANS_PWR_DISCHARGING;
    out->valid = 1;
    return 1;
}

const wchar_t *octans_hidpp_model_name(uint16_t model_pid, uint16_t ext_model_pid) {
    /* Every entry below is backed by the official G HUB device database
     * (core/data/devices/devices_0001.json), which lists the wired pid and the
     * wireless model id for the same modelId. Never guess ids here: an unknown
     * device must fall back to the firmware-reported name. */
    static const struct {
        uint16_t pid;
        uint16_t ext_pid;
        const wchar_t *name;
    } models[] = {
        {0x4093, 0xC094, L"PRO X SUPERLIGHT"},
    };
    for (size_t i = 0; i < sizeof(models) / sizeof(models[0]); ++i) {
        uint16_t pid = models[i].pid;
        uint16_t ext = models[i].ext_pid;
        if ((model_pid && model_pid == pid) || (ext_model_pid && ext_model_pid == ext)) {
            return models[i].name;
        }
    }
    return NULL;
}
