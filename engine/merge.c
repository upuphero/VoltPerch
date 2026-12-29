#include "merge.h"
#include "identity.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

void octans_merge_init(octans_merge_state_t *m) {
    if (!m) return;
    memset(m, 0, sizeof(*m));
}

void octans_merge_set_pin(octans_merge_state_t *m, const char *device_id) {
    if (!m) return;
    if (!device_id || !device_id[0]) {
        m->pinned_id[0] = '\0';
        return;
    }
    strncpy(m->pinned_id, device_id, sizeof(m->pinned_id) - 1);
    m->pinned_id[sizeof(m->pinned_id) - 1] = '\0';
}

static const wchar_t *find_saved_alias(const octans_merge_state_t *m, const char *device_id) {
    if (!m || !device_id || !device_id[0]) return NULL;
    for (size_t i = 0; i < m->saved_alias_count && i < OCTANS_MAX_DEVICES; ++i) {
        if (strcmp(m->saved_aliases[i].id, device_id) == 0 && m->saved_aliases[i].alias[0]) {
            return m->saved_aliases[i].alias;
        }
    }
    return NULL;
}

static void store_saved_alias(octans_merge_state_t *m, const char *device_id, const wchar_t *alias) {
    if (!m || !device_id || !device_id[0]) return;
    size_t found = m->saved_alias_count;
    for (size_t i = 0; i < m->saved_alias_count && i < OCTANS_MAX_DEVICES; ++i) {
        if (strcmp(m->saved_aliases[i].id, device_id) == 0) {
            found = i;
            break;
        }
    }

    if (!alias || !alias[0]) {
        if (found < m->saved_alias_count) {
            for (size_t i = found; i + 1 < m->saved_alias_count; ++i) {
                m->saved_aliases[i] = m->saved_aliases[i + 1];
            }
            m->saved_alias_count--;
            memset(&m->saved_aliases[m->saved_alias_count], 0, sizeof(m->saved_aliases[0]));
        }
        return;
    }

    if (found == m->saved_alias_count) {
        if (m->saved_alias_count < OCTANS_MAX_DEVICES) {
            found = m->saved_alias_count++;
        } else {
            found = 0;
        }
        strncpy(m->saved_aliases[found].id, device_id, sizeof(m->saved_aliases[found].id) - 1);
        m->saved_aliases[found].id[sizeof(m->saved_aliases[found].id) - 1] = '\0';
    }
    wcsncpy(m->saved_aliases[found].alias, alias, 63);
    m->saved_aliases[found].alias[63] = L'\0';
}

int octans_merge_set_alias(octans_merge_state_t *m, const char *device_id, const wchar_t *alias) {
    if (!m || !device_id || !device_id[0]) return -1;
    store_saved_alias(m, device_id, alias);
    for (size_t i = 0; i < OCTANS_MAX_DEVICES; ++i) {
        if (!m->slots[i].in_use) continue;
        if (strcmp(m->slots[i].view.id, device_id) == 0) {
            if (alias && alias[0]) {
                wcsncpy(m->slots[i].alias, alias, 63);
                m->slots[i].alias[63] = L'\0';
                wcsncpy(m->slots[i].view.name, m->slots[i].alias, 63);
                m->slots[i].view.name[63] = L'\0';
            } else {
                m->slots[i].alias[0] = L'\0';
                if (m->slots[i].raw_name[0]) {
                    wcsncpy(m->slots[i].view.name, m->slots[i].raw_name, 63);
                    m->slots[i].view.name[63] = L'\0';
                }
            }
            break;
        }
    }
    return 0;
}


void poll_result(octans_merge_state_t *m, const char *group, unsigned channel, int ok) {
    if (!m || !group || !*group) return;
    uint64_t key = device_key(group);
    poll_failure_t *oldest = m->failures;
    for (size_t i = 0; i < sizeof(m->failures) / sizeof(*oldest); ++i) {
        poll_failure_t *f = m->failures + i;
        if (f->group == key && f->channel == channel) {
            if (ok) *f = (poll_failure_t){0};
            else {
                if (f->failures < 4) ++f->failures;
                f->retry_ms = m->scan_ms + (15000ULL << f->failures);
            }
            return;
        }
        if (f->retry_ms < oldest->retry_ms) oldest = f;
    }
    if (!ok) *oldest = (poll_failure_t){key, m->scan_ms + 30000, channel, 1};
}

int octans_merge_deferred(const octans_merge_state_t *m, const char *group, unsigned channel) {
    if (!m || !group || !*group) return 0;
    uint64_t key = device_key(group);
    for (size_t i = 0; i < sizeof(m->failures) / sizeof(m->failures[0]); ++i) {
        const poll_failure_t *f = m->failures + i;
        if (f->group == key && f->channel == channel && f->retry_ms > m->scan_ms) return 1;
    }
    for (size_t i = 0; i < OCTANS_MAX_DEVICES; ++i) {
        const octans_device_slot_t *s = &m->slots[i];
        if (s->in_use && s->deferred && s->channel == channel && !strcmp(group, s->group)) return 1;
    }
    return 0;
}

static int priority(const char *source) {
    if (!strcmp(source, "apple_ble")) return 5;
    if (!strcmp(source, "ble_gatt")) return 3;
    if (!strcmp(source, "hid")) return 2;
    if (!strcmp(source, "pnp")) return 1;
    return 4;
}

void octans_merge_apply(octans_merge_state_t *m, const octans_proto_reading_t *batch,
                        size_t count, uint64_t now) {
    int best[OCTANS_MAX_DEVICES] = {0};
    for (size_t i = 0; i < count; ++i) {
        const octans_proto_reading_t *r = &batch[i];
        if (!r->valid || !r->stable_id[0] || r->battery_percent > 100 || r->battery_percent < -1) continue;
        size_t k = OCTANS_MAX_DEVICES;
        for (size_t j = 0; j < OCTANS_MAX_DEVICES; ++j) {
            if (!m->slots[j].in_use) {
                if (k == OCTANS_MAX_DEVICES) k = j;
            } else if (!strcmp(m->slots[j].view.id, r->stable_id)) {
                k = j;
                break;
            }
        }
        if (k == OCTANS_MAX_DEVICES) continue;
        octans_device_slot_t *s = &m->slots[k];
        octans_device_view_t *v = &s->view;
        int rank = priority(r->source_tag);
        if (s->deferred || rank < best[k] ||
            (rank == best[k] && v->battery_percent <= r->battery_percent)) continue;
        best[k] = rank;
        s->in_use = 1;
        s->misses = 0;
        s->level = r->level;
        strcpy(s->source, r->source_tag);
        strcpy(s->group, r->poll_group[0] ? r->poll_group : r->stable_id);
        s->channel = r->poll_channel;
        if (!v->name[0] || wcscmp(r->name, L"Bluetooth LE")) wcscpy(s->raw_name, r->name);
        const wchar_t *alias = find_saved_alias(m, r->stable_id);
        wcscpy(v->name, alias ? alias : s->raw_name);
        wcscpy(v->brand, r->brand);
        strcpy(v->id, r->stable_id);
        v->vid = r->vid;
        v->pid = r->pid;
        if (r->kind != OCTANS_DEV_UNKNOWN) v->kind = r->kind;
        v->conn = r->conn;
        v->battery_percent = r->battery_percent;
        v->is_estimated = r->is_estimated;
        v->is_low_battery = r->battery_percent >= 0 && r->battery_percent <= 20;
        v->power_state = r->power_state;
        v->signal_percent = r->signal_percent;
        v->voltage_mv = r->voltage_mv;
        v->battery_parts = r->battery_parts;
        v->charging_parts = r->charging_parts;
        v->battery_left = r->battery_left;
        v->battery_right = r->battery_right;
        v->battery_case = r->battery_case;
        v->updated_ms = r->sample_ms ? r->sample_ms : now;
        v->cached_reading = 0;
    }
    for (size_t i = 0; i < OCTANS_MAX_DEVICES; ++i) {
        octans_device_slot_t *s = &m->slots[i];
        if (!s->in_use || best[i]) continue;
        if (s->deferred && (!s->misses || now - s->view.updated_ms < OCTANS_ASLEEP_KEEP_MS)) continue;
        if (s->view.conn == OCTANS_CONN_BLUETOOTH || !strcmp(s->source, "xinput") ||
            now - s->view.updated_ms >= OCTANS_ASLEEP_KEEP_MS) {
            memset(s, 0, sizeof(*s));
        } else {
            if (s->misses < 4) ++s->misses;
            s->view.power_state = OCTANS_PWR_SLEEPING;
            s->view.cached_reading = 1;
            s->view.is_low_battery = 0;
        }
    }
}

size_t octans_merge_export(const octans_merge_state_t *m,
                           octans_device_view_t *out,
                           size_t max_count) {
    if (!m) return 0;

    octans_device_view_t tmp[OCTANS_MAX_DEVICES];
    size_t n = 0;
    for (size_t i = 0; i < OCTANS_MAX_DEVICES; ++i) {
        if (m->slots[i].in_use) {
            tmp[n++] = m->slots[i].view;
        }
    }

    /* Simple insertion sort: pinned first, then name/id. */
    for (size_t i = 1; i < n; ++i) {
        octans_device_view_t cur = tmp[i];
        int cur_pin = (m->pinned_id[0] && strcmp(cur.id, m->pinned_id) == 0) ? 1 : 0;
        size_t j = i;
        while (j > 0) {
            int prev_pin = (m->pinned_id[0] && strcmp(tmp[j - 1].id, m->pinned_id) == 0) ? 1 : 0;
            if (prev_pin > cur_pin) break;
            if (prev_pin == cur_pin) {
                int cmp = _wcsicmp(tmp[j - 1].name, cur.name);
                if (cmp < 0 || (cmp == 0 && strcmp(tmp[j - 1].id, cur.id) <= 0)) break;
            }
            tmp[j] = tmp[j - 1];
            --j;
        }
        tmp[j] = cur;
    }

    if (out && max_count > 0) {
        size_t copy_n = n < max_count ? n : max_count;
        memcpy(out, tmp, copy_n * sizeof(octans_device_view_t));
    }
    return n;
}
