#include "hotplug.h"
#include <wctype.h>

uint64_t octans_hotplug_path_key(const wchar_t *s) {
    uint64_t h = 14695981039346656037ULL;
    for (; *s; ++s) {
        wchar_t c = towlower(*s);
        h ^= (uint64_t)(c & 0xFFu);
        h *= 1099511628211ULL;
        h ^= (uint64_t)((c >> 8) & 0xFFu);
        h *= 1099511628211ULL;
    }
    h ^= 0xFFu;
    h *= 1099511628211ULL;
    return h;
}
