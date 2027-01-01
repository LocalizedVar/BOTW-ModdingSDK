#pragma once
// Moving one instruction away from the start of a function. No console code here: tests/ppc_test.cpp runs it on a PC.
// Encodings: PowerPC Microprocessor Family, The Programming Environments, chapter 8.
#include <cstdint>

namespace base::ppc {

constexpr int32_t Signed(uint32_t v, unsigned bits) {
    const uint32_t top = 1u << (bits - 1);
    return static_cast<int32_t>((v ^ top) - top);
}

// b <to>. False if it is more than 32 MB away.
constexpr bool Branch(uint32_t& out, uint32_t from, uint32_t to) {
    const int32_t d = static_cast<int32_t>(to - from);
    if ((d & 3) || d < -(1 << 25) || d >= (1 << 25)) return false;
    out = 0x48000000u | (static_cast<uint32_t>(d) & 0x03FFFFFCu);
    return true;
}
// ba <to>: reaches the first and the last 32 MB of memory from anywhere. The mod's own code lies in the first.
constexpr bool BranchLow(uint32_t& out, uint32_t to) {
    if ((to & 3) || to >= 0x02000000u) return false;
    out = 0x48000002u | to;
    return true;
}
constexpr uint32_t kCall = 1;                                          // added to b or ba: bl, bla

// lis and ori: a number into a register. Two words.
constexpr void Load(uint32_t* out, unsigned reg, uint32_t v) {
    out[0] = 0x3C000000u | reg << 21 | v >> 16;
    out[1] = 0x60000000u | reg << 21 | reg << 16 | (v & 0xFFFF);
}

inline constexpr unsigned kMovedWords = 12;

struct Code {                                                          // put together word by word
    uint32_t (&out)[kMovedWords];
    uint32_t at;                                                       // where it will run
    bool inside;                                                       // of a function: no register may be lost
    unsigned n = 0;
    bool ok = true;

    constexpr void Add(uint32_t word) { if (n < kMovedWords) out[n++] = word; else ok = false; }
    constexpr void Far(unsigned reg, uint32_t to, bool call) {
        uint32_t two[2]{};
        Load(two, reg, to);
        Add(two[0]); Add(two[1]);
        Add(0x7C0903A6u | reg << 21);                                  // mtctr
        Add(call ? 0x4E800421u : 0x4E800420u);                         // bctrl, bctr
    }
    // Goes to `to`. Far away that takes ctr and the register.
    constexpr void Jump(uint32_t to, unsigned reg) {
        uint32_t w = 0;
        if (Branch(w, at + 4 * n, to)) Add(w);
        else if (inside) ok = false;
        else Far(reg, to, false);
    }
};

// Fills `out` (it will run at `stubAt`) with code that does what `instruction` did at `at` and goes on behind it. False if this can't be done.
// inside: the place is in the middle of a function, where every register may be in use. At its start r11, r12 and ctr are free.
constexpr bool MoveInstruction(uint32_t (&out)[kMovedWords], uint32_t instruction, uint32_t at, uint32_t stubAt, bool inside) {
    constexpr uint32_t kTrap = 0x7FE00008;
    const uint32_t i = instruction, kind = i >> 26;
    for (uint32_t& w : out) w = kTrap;
    Code c{out, stubAt, inside};
    if (kind == 18) {                                                  // b, bl, ba, bla
        const uint32_t to = static_cast<uint32_t>(Signed(i & 0x03FFFFFCu, 26)) + (i & 2 ? 0 : at);
        if (!(i & kCall)) { c.Jump(to, 12); return c.ok; }
        uint32_t w = 0;
        if (Branch(w, stubAt, to)) c.Add(w | kCall);
        else c.Far(12, to, true);                                      // what is called may change r12 and ctr anyway
        c.Jump(at + 4, 12);
        return c.ok;
    }
    if (kind == 16) {                                                  // bc: a branch with a condition
        if (i & 3) return false;                                       // bcl, bca: no compiler puts one there
        const uint32_t to = at + static_cast<uint32_t>(Signed(i & 0xFFFCu, 16));
        c.Add(0);
        c.Jump(at + 4, 12);
        out[0] = (i & 0xFFFF0000u) | 4 * c.n;                          // the same condition, to what comes next
        c.Jump(to, 12);
        return c.ok;
    }
    const bool three = kind == 4 || kind == 31 || kind == 59 || kind == 63;           // others have a number where the third register would be
    const auto uses = [&](uint32_t reg) { return (i >> 21 & 31) == reg || (i >> 16 & 31) == reg || (three && (i >> 11 & 31) == reg); };
    const uint32_t free = !uses(12) ? 12 : 11;
    c.Add(i);                                                          // doesn't care where it is
    const unsigned before = c.n;
    c.Jump(at + 4, free);
    const bool far = c.n - before > 1;
    const bool setsCtr = (i & 0xFC1FFFFEu) == 0x7C0903A6u, loadsMany = kind == 46;
    if (far && ((free == 11 && uses(11)) || setsCtr || loadsMany)) return false;
    return c.ok;
}

}  // namespace base::ppc
