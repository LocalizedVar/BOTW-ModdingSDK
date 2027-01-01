// Functions the compiler calls on its own. Written here so that no C library is linked.
//
// The processor has 32 bits: 64-bit division and 64-bit atomics are functions, too. And it has no square root.
#include <cstddef>
#include <cstdint>
#include "cafe.hpp"

#define KEEP asm volatile("" : : : "memory")               // or the compiler makes a call to the same function of the loop

extern "C" {

void* memcpy(void* __restrict to, const void* __restrict from, size_t n) {
    auto* d = static_cast<uint8_t*>(to);
    auto* s = static_cast<const uint8_t*>(from);
    if ((reinterpret_cast<uintptr_t>(d) | reinterpret_cast<uintptr_t>(s)) % 4 == 0) {
        for (; n >= 16; n -= 16, d += 16, s += 16) {
            for (unsigned i = 0; i < 16; i += 4) *reinterpret_cast<uint32_t*>(d + i) = *reinterpret_cast<const uint32_t*>(s + i);
            KEEP;
        }
    }
    for (; n; --n) { *d++ = *s++; KEEP; }
    return to;
}

void* memset(void* to, int value, size_t n) {
    auto* d = static_cast<uint8_t*>(to);
    const uint32_t v = static_cast<uint8_t>(value) * 0x01010101u;
    for (; n && reinterpret_cast<uintptr_t>(d) % 4; --n) { *d++ = static_cast<uint8_t>(value); KEEP; }
    for (; n >= 16; n -= 16, d += 16) {
        for (unsigned i = 0; i < 16; i += 4) *reinterpret_cast<uint32_t*>(d + i) = v;
        KEEP;
    }
    for (; n; --n) { *d++ = static_cast<uint8_t>(value); KEEP; }
    return to;
}

void* memmove(void* to, const void* from, size_t n) {
    auto* d = static_cast<uint8_t*>(to);
    auto* s = static_cast<const uint8_t*>(from);
    if (d <= s || d >= s + n) {
        for (; n; --n) { *d++ = *s++; KEEP; }
    } else {
        while (n--) { d[n] = s[n]; KEEP; }
    }
    return to;
}

int memcmp(const void* a, const void* b, size_t n) {
    auto* x = static_cast<const uint8_t*>(a);
    auto* y = static_cast<const uint8_t*>(b);
    for (; n; --n, ++x, ++y) { if (*x != *y) return *x - *y; KEEP; }
    return 0;
}

size_t strlen(const char* s) {
    size_t n = 0;
    while (s[n]) { ++n; KEEP; }
    return n;
}

int strncmp(const char* a, const char* b, size_t n) {
    for (; n && *a && *a == *b; ++a, ++b) --n;
    return n ? static_cast<unsigned char>(*a) - static_cast<unsigned char>(*b) : 0;
}
int strcmp(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; KEEP; }
    return static_cast<uint8_t>(*a) - static_cast<uint8_t>(*b);
}

int sched_yield() { cafe::OSYieldThread(); return 0; }     // std::this_thread::yield()

// ---- 64-bit numbers ----

uint64_t __udivmoddi4(uint64_t n, uint64_t d, uint64_t* rest) {
    uint64_t q = 0, r = 0;
    if (n >> 32 == 0 && d >> 32 == 0) {
        q = static_cast<uint32_t>(n) / static_cast<uint32_t>(d);
        r = static_cast<uint32_t>(n) % static_cast<uint32_t>(d);
    } else {
        for (int i = 63; i >= 0; --i) {
            const bool over = r >> 63;
            r = r << 1 | (n >> i & 1);
            if (over || r >= d) { r -= d; q |= uint64_t{1} << i; }
        }
    }
    if (rest) *rest = r;
    return q;
}
uint64_t __udivdi3(uint64_t n, uint64_t d) { return __udivmoddi4(n, d, nullptr); }
uint64_t __umoddi3(uint64_t n, uint64_t d) { uint64_t r; __udivmoddi4(n, d, &r); return r; }
int64_t __divdi3(int64_t n, int64_t d) {
    const auto plus = [](int64_t v) { return v < 0 ? 0 - static_cast<uint64_t>(v) : static_cast<uint64_t>(v); };
    const uint64_t q = __udivmoddi4(plus(n), plus(d), nullptr);
    return static_cast<int64_t>((n < 0) != (d < 0) ? 0 - q : q);
}
int64_t __moddi3(int64_t n, int64_t d) { return n - __divdi3(n, d) * d; }

double __floatundidf(uint64_t v) { return static_cast<uint32_t>(v >> 32) * 4294967296.0 + static_cast<uint32_t>(v); }
double __floatdidf(int64_t v) { return v < 0 ? -__floatundidf(0 - static_cast<uint64_t>(v)) : __floatundidf(static_cast<uint64_t>(v)); }
float __floatundisf(uint64_t v) { return static_cast<float>(__floatundidf(v)); }
float __floatdisf(int64_t v) { return static_cast<float>(__floatdidf(v)); }
uint64_t __fixunsdfdi(double d) {
    if (!(d > 0)) return 0;
    const uint32_t high = static_cast<uint32_t>(d / 4294967296.0);
    return static_cast<uint64_t>(high) << 32 | static_cast<uint32_t>(d - high * 4294967296.0);
}
int64_t __fixdfdi(double d) { return d < 0 ? -static_cast<int64_t>(__fixunsdfdi(-d)) : static_cast<int64_t>(__fixunsdfdi(d)); }
uint64_t __fixunssfdi(float f) { return __fixunsdfdi(f); }
int64_t __fixsfdi(float f) { return __fixdfdi(f); }

// The names can't be written in C++: the compiler has functions of its own by these.
uint64_t Load8(const volatile void* at, int) asm("__atomic_load_8");
void Store8(volatile void* at, uint64_t to, int) asm("__atomic_store_8");
bool Swap8(volatile void* at, uint64_t* was, uint64_t to, int, int) asm("__atomic_compare_exchange_8");
uint64_t Exchange8(volatile void* at, uint64_t to, int) asm("__atomic_exchange_8");
uint64_t Add8(volatile void* at, uint64_t by, int) asm("__atomic_fetch_add_8");
uint64_t Or8(volatile void* at, uint64_t with, int) asm("__atomic_fetch_or_8");
uint64_t And8(volatile void* at, uint64_t with, int) asm("__atomic_fetch_and_8");

uint64_t Load8(const volatile void* at, int) { return cafe::OSGetAtomic64(at); }
void Store8(volatile void* at, uint64_t to, int) { cafe::OSSetAtomic64(at, to); }
bool Swap8(volatile void* at, uint64_t* was, uint64_t to, int, int) {
    for (;;) {
        if (cafe::OSCompareAndSwapAtomic64(at, *was, to)) return true;
        const uint64_t now = cafe::OSGetAtomic64(at);
        if (now != *was) { *was = now; return false; }
    }
}
}  // extern "C"

namespace {
template <class F> uint64_t Change8(volatile void* at, F f) {
    for (;;) {
        const uint64_t was = cafe::OSGetAtomic64(at);
        if (cafe::OSCompareAndSwapAtomic64(at, was, f(was))) return was;
    }
}
}  // namespace

extern "C" {
uint64_t Exchange8(volatile void* at, uint64_t to, int) { return Change8(at, [to](uint64_t) { return to; }); }
uint64_t Add8(volatile void* at, uint64_t by, int) { return Change8(at, [by](uint64_t v) { return v + by; }); }
uint64_t Or8(volatile void* at, uint64_t with, int) { return Change8(at, [with](uint64_t v) { return v | with; }); }
uint64_t And8(volatile void* at, uint64_t with, int) { return Change8(at, [with](uint64_t v) { return v & with; }); }

// The processor only has a rough guess at 1 / root. Four steps make it exact to more places than a float has.
float sqrtf(float v) {
    if (!(v > 0)) return 0;
    const double d = v;
    double g;
    asm("frsqrte %0, %1" : "=f"(g) : "f"(d));
    for (int i = 0; i < 4; ++i) g *= 1.5 - 0.5 * d * g * g;
    return static_cast<float>(d * g);
}
}  // extern "C"
