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
