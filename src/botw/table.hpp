#pragma once
// Reads the game's table of actors: a binary YAML file (little endian, version 2) in memory. No game is needed here.
#include <cstdint>

namespace botw::table {

inline uint32_t Crc32(const char* s) {
    uint32_t c = ~0u;
    for (; *s; ++s) {
        c ^= static_cast<uint8_t>(*s);
        for (int i = 0; i < 8; ++i) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

inline int Find(const uint32_t* sorted, int count, uint32_t want) {       // -1: not there
    int low = 0, high = sorted ? count : 0;
    while (low < high) {
        const int at = low + (high - low) / 2;
        if (sorted[at] == want) return at;
        if (sorted[at] < want) low = at + 1;
        else high = at;
    }
    return -1;
}

inline uint32_t U32(const uint8_t* p) {
    uint32_t v;
    __builtin_memcpy(&v, p, 4);
    return v;
}

// The number `key` of the dictionary at `place`; `otherwise` if there is none, or it is something else.
inline int Int(const uint8_t* file, uint32_t place, const char* key, int otherwise) {
    constexpr uint8_t kDictionary = 0xc1, kInt = 0xd1, kUnsigned = 0xd3;
    if (!file || file[place] != kDictionary) return otherwise;
    const uint8_t* const keys = file + U32(file + 4);      // the names of all keys: type and count, then where each one is
    const uint32_t count = U32(file + place) >> 8;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* const entry = file + place + 4 + 8 * i;             // which key (3 bytes), type, value
        const char* name = reinterpret_cast<const char*>(keys + U32(keys + 4 + 4 * (U32(entry) & 0xffffff)));
        const char* k = key;
        while (*k && *k == *name) ++k, ++name;
        if (*k || *name) continue;
        return entry[3] == kInt || entry[3] == kUnsigned ? static_cast<int>(U32(entry + 4)) : otherwise;
    }
    return otherwise;
}

}  // namespace botw::table
