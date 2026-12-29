#pragma once
#include "../engine/frame.h"

enum query_mode { AUTO, PASSIVE, ACTIVE };
int gatt_level(const uint8_t *data, size_t len);
size_t gatt_poll(octans_proto_reading_t *out, size_t cap, int mode);
void gatt_stop(void);
