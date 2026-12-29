#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "family_request.h"
#include "prototable.h"
#include "../core/hid_dev.h"

enum { VAR_RAZER90_MOUSE, VAR_RAZER90_KB_WIRELESS, VAR_RAZER90_KB_WIRED };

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

static int razer_sequenced_keyboard(uint16_t pid) {
    return pid == 0x0290u || pid == 0x0296u || pid == 0x0271u;
}

uint8_t octans_razer_next_tx(uint16_t pid, uint8_t *sequence) {
    if (*sequence >= 31u) *sequence = 0;
    return (uint8_t)((razer_sequenced_keyboard(pid) ? 0x80u : 0u) | (*sequence)++);
}

static uint8_t razer_tx(uint16_t pid) {
    static uint8_t sequence;
    return octans_razer_next_tx(pid, &sequence);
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

enum { RAZER_CHARGE_STALE = -2 };
/* One write only. Allow a late answer from the receiver, but don't treat a
 * busy, failed, or unrelated transaction as a confirmed charging state. */
static int razer90_charging(octans_hid_dev_t *dev, size_t flen, uint8_t tx, int sequenced, int first, int viper) {
    uint8_t req[91], resp[128];
    octans_proto_build_razer90(tx, 0x84u, req);
    if (octans_hid_set_feature(dev, req + (flen == 90u), flen == 90u ? 90u : 91u) != 0) return -1;
    int result = viper ? RAZER_CHARGE_STALE : -1;
    for (int i = 0; i < (first ? 2 : 1); ++i) {
        uint8_t st, val;
        Sleep(60u);
        int n = octans_hid_get_feature(dev, 0x00u, resp, flen);
        if (n != (int)flen) continue;
        if (!octans_proto_parse_razer90_tx(resp, flen, 0x84u, tx, &st, &val)) {
            continue;
        }
        if (viper) {
            if (st == 2 && resp[6] == 2 && resp[9] == 0) return octans_razer_viper_charge(val);
            if (st != 1) return -1;
        } else if (st == 0x02u || (!sequenced && st == 0x01u)) {
            return first && val > 1u ? -1 : val != 0;
        }
    }
    return result;
}

/* Get Multiple Device Wireless Connection Status V2. Require both
 * identities, either order, and a connected, supported peer. */
uint16_t octans_razer_peer_pid(uint16_t receiver, const uint8_t *buf, size_t len, uint8_t tx) {
    if (!buf || len != 91u || buf[0] || buf[1] != 2 || buf[2] != tx ||
        buf[3] || buf[4] || buf[5] || buf[6] < 7 || buf[6] > 80 ||
        buf[89] != octans_crc_xor(buf, 3, 88) || buf[7] != 0 || buf[8] != 0xBF || buf[9] != 2) return 0;
    for (int i = 10; i <= 13; i += 3) {
        int j = 23 - i;
        if (((buf[i+1] << 8) | buf[i+2]) != receiver || buf[j] != 1) continue;
        uint16_t peer = (uint16_t)((buf[j+1] << 8) | buf[j+2]);
        if (receiver == 0x00ABu && (peer == 0x0290u || peer == 0x0296u)) return peer;
        if ((receiver == 0x0290u || receiver == 0x0296u) && peer == 0x00ABu) return peer;
    }
    return 0;
}

static int run_razer90_live(int variant, int wired, const octans_hid_info_t *info, octans_proto_reading_t *out) {
    octans_hid_dev_t dev;
    /* Razer feature report works on dwDesiredAccess=0 handles (needed for system-exclusive 0001:0002). */
    if (octans_hid_open(info->path, info->is_system_exclusive ? 0 : 1, 0, &dev) < 0) return 0;

    int ok = 0;
    uint8_t tx_list[3];
    int tx_cnt = 1;
    int dual = octans_razer_dual_receiver(info);
    const int charge_first = octans_razer_charge_first(info);
    const int sequenced = dual || info->pid == 0x00E6u || charge_first;
    if (sequenced) {
        tx_list[0] = 0;
        out->kind = razer_sequenced_keyboard(out->pid) ? OCTANS_DEV_KEYBOARD : OCTANS_DEV_MOUSE;
    } else if (variant == VAR_RAZER90_KB_WIRELESS) {
        tx_list[0] = 0x9Fu;
    } else if (variant == VAR_RAZER90_KB_WIRED) {
        tx_list[0] = 0x3Fu;
    } else {
        /* Try modern 0x1F first, then 0x3F (Mamba/Lancehead/DA V2 Pro) and 0xFF (Viper Ult/Basilisk X) */
        tx_list[0] = 0x1Fu;
        tx_list[1] = 0x3Fu;
        tx_list[2] = 0xFFu;
        tx_cnt = 3;
    }

    uint8_t req[91];
    uint8_t resp[128];
    size_t flen = (dev.feature_len == 90u) ? 90u : (dev.feature_len >= 91u ? dev.feature_len : 91u);
    if (flen > sizeof(resp)) flen = sizeof(resp);
    int send_90 = (flen == 90u) ? 1 : 0;
    uint8_t used_tx = tx_list[0];
    const int viper = charge_first && info->pid == 0x007B;
    int charging = charge_first ? razer90_charging(&dev, flen, razer_tx(out->pid), 1, 1, viper) : -1;

    static const DWORD wait_ms[4] = {30u, 60u, 120u, 200u};
    const int basilisk35 = dual && info->pid == 0x00D7u;
    for (int ti = 0; ti < tx_cnt && !ok; ++ti) {
        uint8_t tx_id = tx_list[ti];
        int first_timeout = 0;
        for (int round = 0; round < 2 && !ok; ++round) {
            int got_no_resp = 0;
            int not_supported = 0;
            if (round > 0) Sleep(60u);
            if (sequenced) tx_id = razer_tx(out->pid);
            octans_proto_build_razer90(tx_id, 0x80u, req);
            const uint8_t *send_ptr = send_90 ? (req + 1) : req;
            size_t send_len = send_90 ? 90u : 91u;
            if (octans_hid_set_feature(&dev, send_ptr, send_len) != 0) break;

            for (int attempt = 0; attempt < 4; ++attempt) {
                Sleep(wait_ms[attempt]);
                if (octans_hid_get_feature(&dev, 0x00u, resp, flen) != (int)flen) continue;
                uint8_t st = 0, val = 0;
                if (!octans_proto_parse_razer90_tx(resp, flen, 0x80u, tx_id, &st, &val)) continue;
                if (st == 0x05u) {
                    not_supported = 1;
                    break; /* Not supported on this tx_id */
                }
                /* Busy/failed replies are retries, never a fresh battery level: a busy frame
                 * can echo the last cached value while the mouse is already asleep. */
                if (!octans_proto_razer_status_is_level(st)) {
                    /* 0x04 = the receiver answered but the mouse is not on the link. Keep
                     * walking the remaining waits before calling it asleep: the first read
                     * is far below a 2.4G round trip, so a transient 0x04 is common. */
                    if (st == 0x04u) got_no_resp = 1;
                    continue;
                }
                out->battery_percent = (int8_t)octans_clamp_percent(octans_round_div((uint32_t)val * 100u, 255u));
                out->power_state = OCTANS_PWR_DISCHARGING;
                out->valid = 1;
                used_tx = tx_id;
                ok = 1;
                break;
            }
            /* #107: a late success supersedes an earlier timeout in this round. */
            if (ok || not_supported) break;
            /* Synapse 4 retries a stale transaction, busy or failed transfer
             * with a new command. Reuse the second round on the 35K only.
             * A mismatched reply followed by one timeout is not two timeouts. */
            if (round == 0) {
                first_timeout = got_no_resp;
                if (got_no_resp || basilisk35) continue;
                break;
            }
            if (!first_timeout || !got_no_resp) break;
            out->asleep = 1;
            out->power_state = OCTANS_PWR_SLEEPING;
            ok = 1;
        }
    }

    if (ok && out->valid) {
        if (!charge_first) {
            if (sequenced) used_tx = razer_tx(out->pid);
            charging = razer90_charging(&dev, flen, used_tx, sequenced, 0, 0);
        } else if (viper && charging == RAZER_CHARGE_STALE && !octans_hid_paused()) {
            /* #278: timeouts and unrelated Synapse traffic can also leave
             * both reads empty. Retry once, only after a live level. */
            charging = razer90_charging(&dev, flen, razer_tx(out->pid), 1, 1, 1);
        }
        if (wired || charging > 0) {
            out->power_state = (out->battery_percent >= 100) ? OCTANS_PWR_FULL
                                                            : OCTANS_PWR_CHARGING;
        } else if (charge_first && charging < 0) {
            out->power_state = OCTANS_PWR_UNKNOWN;
        }
    }

    octans_hid_close(&dev);
    return ok;
}

int octans_razer_query_peer(const octans_hid_info_t *info, octans_proto_reading_t *peer) {
    /* #183 only. Don't add a discovery round trip to #107 or generic devices. */
    if (!octans_razer_dual_receiver(info) || info->pid == 0x00D7u) return 0;
    octans_hid_dev_t dev;
    if (octans_hid_open(info->path, 0, 0, &dev) < 0) return 0;
    uint8_t tx = razer_tx(info->pid);
    uint8_t buf[91] = {0, 0, tx, 0, 0, 0, 80, 0, 0xBF};
    buf[89] = octans_crc_xor(buf, 3u, 88u);
    uint16_t pid = 0;
    if (octans_hid_set_feature(&dev, buf, sizeof(buf)) == 0) {
        Sleep(30u);
        if (octans_hid_get_feature(&dev, 0, buf, sizeof(buf)) == 91)
            pid = octans_razer_peer_pid(info->pid, buf, sizeof(buf), tx);
    }
    octans_hid_close(&dev);
    if (!pid) return 0;
    octans_reading_init(peer);
    peer->vid = info->vid;
    peer->pid = pid;
    peer->conn = OCTANS_CONN_DONGLE_24G;
    peer->poll_channel = 1;
    wcscpy(peer->brand, L"Razer");
    strcpy(peer->source_tag, "razer_dual");
    wcscpy(peer->name, pid == 0x00ABu ? L"Razer Basilisk V3 Pro" :
                       pid == 0x0290u ? L"Razer DeathStalker V2 Pro" : L"Razer DeathStalker V2 Pro Tenkeyless");
    snprintf(peer->stable_id, sizeof(peer->stable_id), "1532:%04x:%.53s", pid, info->group_key);
    strcpy(peer->poll_group, info->group_key);
    return run_razer90_live(VAR_RAZER90_MOUSE, 0, info, peer) && peer->valid;
}

int razer_match(const octans_hid_info_t *h) {
    if (!h || h->vid != 0x1532 || h->open_error || h->is_bluetooth ||
        (h->feature_len != 91 && h->feature_len != 90)) return -1;
    for (size_t i = 0; i < ARRAYSIZE(razer_devices); ++i) {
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

int razer_poll(const octans_hid_info_t *h, octans_proto_reading_t *out) {
    int i = razer_match(h);
    if (i < 0) return 0;
    octans_reading_init(out);
    out->vid = h->vid;
    out->pid = h->pid;
    out->kind = razer_devices[i].keyboard ? OCTANS_DEV_KEYBOARD : OCTANS_DEV_MOUSE;
    out->conn = razer_devices[i].wired ? OCTANS_CONN_WIRED : OCTANS_CONN_DONGLE_24G;
    wcscpy(out->brand, L"Razer");
    wcscpy(out->name, razer_devices[i].name);
    strcpy(out->source_tag, "razer90");
    strcpy(out->poll_group, h->group_key);
    snprintf(out->stable_id, sizeof(out->stable_id), "1532:%04x:%.53s", h->pid, h->group_key);
    return run_razer90_live(razer_devices[i].keyboard ? VAR_RAZER90_KB_WIRELESS : VAR_RAZER90_MOUSE,
                            razer_devices[i].wired, h, out) && out->valid;
}
