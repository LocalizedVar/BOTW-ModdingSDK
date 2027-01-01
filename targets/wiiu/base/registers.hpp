#pragma once
// What a handler of base::WatchPlace() sees and may change: the registers of the Wii U's processor. stubs.S fills this in.
#include <cstddef>
#include <cstdint>

namespace base {

struct Registers {
    struct Pair { float first, second; };      // a floating point register can hold two small numbers
    uint32_t r[32];                            // r[1], the stack, can't be changed
    double f[32];                              // as one number
    Pair pairs[32];                            // as two. Only the second one is taken back from here, the first from f
    uint32_t cr, xer, ctr, lr, which, unused;  // which: the number the place was given

    uint32_t w(unsigned n) { return r[n]; }
    void w(unsigned n, uint32_t to) { r[n] = to; }
    uint32_t& x(unsigned n) { return r[n]; }   // as on the Switch, for handlers that are told the number of a register
};
static_assert(sizeof(Registers) == 664 && offsetof(Registers, f) == 128 && offsetof(Registers, pairs) == 384 && offsetof(Registers, cr) == 640);

}  // namespace base
