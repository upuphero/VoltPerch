#pragma once
#include <stdint.h>
#include <string.h>

static inline uint64_t hash_bytes(uint64_t h, const void *data, size_t n) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < n; ++i) h = (h ^ bytes[i]) * 1099511628211ULL;
    return h;
}

static inline uint64_t device_key(const char *id) {
    return id && *id ? hash_bytes(14695981039346656037ULL, id, strlen(id)) : 0;
}
