#pragma once
// What a handler of base::WatchPlace() sees and may change: the registers of the Switch's processor.
#include <cstdint>

namespace base {

struct Registers {
    struct Vector { uint64_t low, high; } v[32];
    uint64_t low[16];                          // x0 to x15
    uint64_t high[11];                         // x18 to x28
    uint64_t flags;                            // NZCV
    uint64_t back, which;                      // which: the number the place was given
    uint64_t x16, x17, x29, x30;

    uint64_t& x(unsigned n) { return n < 16 ? low[n] : n == 16 ? x16 : n == 17 ? x17 : n < 29 ? high[n - 18] : n == 29 ? x29 : x30; }
    uint32_t w(unsigned n) { return static_cast<uint32_t>(x(n)); }
    void w(unsigned n, uint32_t to) { x(n) = to; }
    uintptr_t sp() const { return reinterpret_cast<uintptr_t>(this + 1); }
    float s(unsigned n) const { float f; __builtin_memcpy(&f, &v[n], 4); return f; }
    void s(unsigned n, float f) { v[n] = {}; __builtin_memcpy(&v[n], &f, 4); }
};
static_assert(sizeof(Registers) == 784);

}  // namespace base
