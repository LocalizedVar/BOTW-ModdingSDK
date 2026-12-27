#pragma once
// Small helpers for texts and numbers. There is no C library in a mod.
#include <cstdint>
#include <cstring>
#include "base/crc32.hpp"
#include "base/str.hpp"

namespace ui {

inline unsigned Len(const char* s) { unsigned n = 0; while (s && s[n]) ++n; return n; }

inline bool Eq(const char* a, const char* b) { return !strcmp(a, b); }
inline bool StartsWith(const char* s, const char* pre) {
    while (*pre) if (*s++ != *pre++) return false;
    return true;
}

using base::Str;

inline constexpr uint32_t Fnv32(const char* s, uint32_t h = 2166136261u) {
    while (*s) { h ^= static_cast<uint8_t>(*s++); h *= 16777619u; }
    return h;
}
inline constexpr uint64_t kFnv64Init = 14695981039346656037ull;
inline constexpr uint64_t Fnv64Byte(uint64_t h, uint8_t b) { return (h ^ b) * 1099511628211ull; }
inline constexpr uint64_t Fnv64(const char* s, uint64_t h = kFnv64Init) {
    while (*s) h = Fnv64Byte(h, static_cast<uint8_t>(*s++));
    return h;
}
inline constexpr uint64_t Fnv64U32(uint64_t h, uint32_t v) {
    for (int i = 0; i < 4; ++i) h = Fnv64Byte(h, static_cast<uint8_t>(v >> (8 * i)));
    return h;
}
inline constexpr uint64_t Mix64(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

using base::Crc32;

struct SplitMix64 {
    uint64_t s;
    uint64_t Next() { return Mix64(s += 0x9E3779B97F4A7C15ull); }
    uint32_t Below(uint32_t n) { return static_cast<uint32_t>(Next() % n); }
};

}  // namespace ui
