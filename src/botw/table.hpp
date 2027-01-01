#pragma once
// Reads the game's table of actors: a binary YAML file in memory, in the byte order of the console. No game is needed here.
#include <cstdint>
#include <cstring>
#include "base/crc32.hpp"

namespace botw::table {

inline uint32_t Crc32(const char* s) { return base::Crc32(reinterpret_cast<const uint8_t*>(s), static_cast<uint32_t>(strlen(s))); }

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

inline uint32_t U24(const uint8_t* p) {                    // three bytes, next to a byte with a kind
#if WIIU_BUILD
    return p[0] << 16 | p[1] << 8 | p[2];
#else
    return p[2] << 16 | p[1] << 8 | p[0];
#endif
}

// Where the four bytes of `key` are in the dictionary at `place`, with the kind of value in the byte in front of them. Null: there is none.
// For a number they are the number, for a text its place in the list of all texts.
inline const uint8_t* ValueOf(const uint8_t* file, uint32_t place, const char* key) {
    constexpr uint8_t kDictionary = 0xc1;
    if (!file || file[place] != kDictionary) return nullptr;
    const uint8_t* const keys = file + U32(file + 4);      // the names of all keys: type and count, then where each one is
    const uint32_t count = U24(file + place + 1);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* const entry = file + place + 4 + 8 * i;             // which key (3 bytes), type, value
        const char* name = reinterpret_cast<const char*>(keys + U32(keys + 4 + 4 * U24(entry)));
        if (!strcmp(key, name)) return entry + 4;
    }
    return nullptr;
}

// The number `key` of the dictionary at `place`; `otherwise` if there is none, or it is something else.
inline int Int(const uint8_t* file, uint32_t place, const char* key, int otherwise) {
    constexpr uint8_t kInt = 0xd1, kUnsigned = 0xd3;
    const uint8_t* const value = ValueOf(file, place, key);
    return value && (value[-1] == kInt || value[-1] == kUnsigned) ? static_cast<int>(U32(value)) : otherwise;
}

}  // namespace botw::table
