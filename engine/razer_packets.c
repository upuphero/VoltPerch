#include "family_request.h"
#include "prototable.h"
#include <string.h>

void octans_proto_build_razer90(uint8_t tx_id, uint8_t cmd_id, uint8_t out91[91]) {
    memset(out91, 0, 91);
    out91[0] = 0x00u;
    uint8_t *f = out91 + 1;
    f[0] = 0x00u;
    f[1] = tx_id;
    f[2] = 0x00u;
    f[3] = 0x00u;
    f[4] = 0x00u;
    f[5] = 0x02u;
    f[6] = 0x07u;
    f[7] = cmd_id;
    f[88] = octans_crc_xor(f, 2u, 87u);
    f[89] = 0x00u;
}

static int parse_razer90_internal(const uint8_t *buf,
                                  size_t len,
                                  uint8_t expected_cmd,
                                  int check_tx,
                                  uint8_t expected_tx,
                                  uint8_t *out_status,
                                  uint8_t *out_val) {
    if (!buf || (len != 90 && len != 91)) return 0;
    const uint8_t *f = buf;
    if (len == 91 && buf[0] != 0) return 0;
    if (len >= 91u && buf[7] == 0x07u && buf[8] == expected_cmd &&
        !(buf[6] == 0x07u && buf[7] == expected_cmd)) {
        f = buf + 1;
    }
    if (f[2] != 0x00u || f[3] != 0x00u || f[6] != 0x07u || f[7] != expected_cmd) {
        return 0;
    }
    if (f[88] != octans_crc_xor(f, 2, 87) || f[5] > 80 || f[5] < 2) return 0;
    if (check_tx && f[1] != expected_tx) return 0;
    if (out_status) *out_status = f[0];
    if (out_val) *out_val = f[9];
    return 1;
}

int octans_proto_parse_razer90_tx(const uint8_t *buf,
                                  size_t len,
                                  uint8_t expected_cmd,
                                  uint8_t expected_tx,
                                  uint8_t *out_status,
                                  uint8_t *out_val) {
    return parse_razer90_internal(buf, len, expected_cmd, 1, expected_tx, out_status, out_val);
}

int octans_proto_parse_razer90(const uint8_t *buf,
                               size_t len,
                               uint8_t expected_cmd,
                               uint8_t *out_status,
                               uint8_t *out_val) {
    return parse_razer90_internal(buf, len, expected_cmd, 0, 0x00u, out_status, out_val);
}
int octans_proto_razer_status_is_level(uint8_t status) {
    return status == 0x02u;
}
int octans_razer_dual_receiver(const octans_hid_info_t *info) {
    if (!info || info->vid != 0x1532u || info->is_bluetooth || info->feature_len != 91u ||
        info->usage_page != 1u || info->usage != 2u) return 0;
    if (info->pid == 0x00ABu || info->pid == 0x00D7u) return info->interface_num == 0;
    return (info->pid == 0x0290u || info->pid == 0x0296u) && info->interface_num == 2;
}

/* Synapse 4 products 122 and 600 request 07/84 before 07/80. The #278
 * receiver rejects fixed 1F and returns a valid level for Synapse tx 0C.
 * Keep the sequence and command order local to the verified interfaces. */
int octans_razer_charge_first(const octans_hid_info_t *info) {
    if (!info || info->vid != 0x1532u || info->open_error ||
        info->feature_len != 91u || info->is_bluetooth) return 0;
    if (info->pid == 0x007Bu)
        return info->interface_num == 0 && info->usage_page == 1 && info->usage == 2;
    return info->pid == 0x0271u && info->interface_num == 3 &&
           info->usage_page == 0x0Cu && info->usage == 1 && !info->is_system_exclusive &&
           !info->input_len && !info->output_len;
}

/* Synapse 4 product 122, Get Device Charging Status. Neither a fault
 * (2/3) nor a charge limit (6) proves current flow or a full battery. */
int octans_razer_viper_charge(uint8_t state) {
    if (state == 0) return 0;
    return state == 1 || state == 4 || state == 5 ? 1 : -1;
}

int razer_match(const octans_hid_info_t *h) {
    if (!h || h->vid != 0x1532 || h->open_error || h->is_bluetooth ||
        (h->feature_len != 91 && h->feature_len != 90)) return -1;
    for (size_t i = 0; i < sizeof(razer_devices) / sizeof(razer_devices[0]); ++i) {
        if (h->pid != razer_devices[i].pid || h->usage_page != razer_devices[i].page ||
            h->usage != razer_devices[i].usage ||
            (razer_devices[i].mi >= 0 && h->interface_num != razer_devices[i].mi)) continue;
        if ((h->pid == 0x007B || h->pid == 0x0271) && !octans_razer_charge_first(h)) continue;
        if ((h->pid == 0x00AB || h->pid == 0x00D7 || h->pid == 0x0290 || h->pid == 0x0296)
            && !octans_razer_dual_receiver(h)) continue;
        return (int)i;
    }
    return -1;
}
