#pragma once
// A text of limited length that is put together piece by piece. What doesn't fit is left out, and it always ends with a 0.
#include <cstdint>

namespace base {

inline bool StartsWith(const char* s, const char* with) {
    while (*with && *s == *with) ++s, ++with;
    return !*with;
}

template <unsigned N>
struct Str {
    char s[N] = {};
    unsigned n = 0;
    Str& Clear() { n = 0; s[0] = '\0'; return *this; }
    Str& Ch(char c) { if (n + 1 < N) { s[n++] = c; s[n] = '\0'; } return *this; }
    Str& Add(const char* t) { while (t && *t) Ch(*t++); return *this; }
    Str& Num(int64_t v) {
        char d[24]; int k = 0;
        uint64_t u = v < 0 ? 0 - static_cast<uint64_t>(v) : static_cast<uint64_t>(v);
        do { d[k++] = static_cast<char>('0' + u % 10); u /= 10; } while (u);
        if (v < 0) Ch('-');
        while (k) Ch(d[--k]);
        return *this;
    }
};

}  // namespace base
