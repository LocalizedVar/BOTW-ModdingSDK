// The Wii U's hooks: moving an instruction (targets/wiiu/base/ppc.hpp). Like arm64_test.cpp: every stub is run by a small interpreter and must end where
// the original instruction would have led, with the same registers; r12, r11 and ctr only count inside of functions.
#include <cstdio>
#include "../targets/wiiu/base/ppc.hpp"

using namespace base::ppc;

struct Cpu { uint32_t r[32], pc, lr, ctr, cr, plain; };            // plain: the instruction that doesn't care where it is, once it has run

static bool Taken(Cpu& k, uint32_t i) {
    const uint32_t bo = i >> 21 & 31, bi = i >> 16 & 31;
    if (!(bo & 4)) --k.ctr;
    const bool counter = bo & 4 || (k.ctr != 0) != ((bo & 2) != 0);
    return counter && (bo & 16 || (k.cr >> (31 - bi) & 1) == (bo >> 3 & 1));
}
static void Step(Cpu& k, uint32_t i) {
    const uint32_t pc = k.pc, kind = i >> 26;
    k.pc += 4;
    if (kind == 18) { k.pc = Signed(i & 0x3FFFFFC, 26) + (i & 2 ? 0 : pc); if (i & 1) k.lr = pc + 4; }
    else if (kind == 16) { if (Taken(k, i)) k.pc = pc + Signed(i & 0xFFFC, 16); if (i & 1) k.lr = pc + 4; }
    else if (kind == 15 && !(i >> 16 & 31)) k.r[i >> 21 & 31] = i << 16;
    else if (kind == 24) k.r[i >> 16 & 31] = k.r[i >> 21 & 31] | (i & 0xFFFF);
    else if ((i & 0xFC1FFFFF) == 0x7C0903A6) k.ctr = k.r[i >> 21 & 31];
    else if ((i & 0xFFFFFFFE) == 0x4E800420) { k.pc = k.ctr & ~3u; if (i & 1) k.lr = pc + 4; }
    else if (i == 0x4E800020) k.pc = k.lr;
    else k.plain = i;
}

static unsigned g_Moved = 0, g_Wrong = 0, g_Refused = 0;

static void Try(uint32_t i, uint32_t at, uint32_t stub, bool inside, uint32_t seed) {
    uint32_t words[kMovedWords];
    if (!MoveInstruction(words, i, at, stub, inside)) { ++g_Refused; return; }
    Cpu a{}, b{};
    for (unsigned n = 0; n < 32; ++n) a.r[n] = seed * (n + 3) ^ 0x1000;
    a.lr = 0x03001230; a.ctr = (seed & 7) * 4 + 0x02001000; a.cr = seed * 2654435761u;
    b = a;
    a.pc = at;
    Step(a, i);
    if (a.pc - stub < sizeof(words)) return;                // by chance into the stub itself: the game has no such branch
    b.pc = stub;
    for (unsigned steps = 0; b.pc - stub < sizeof(words) && steps < 20; ++steps) Step(b, words[(b.pc - stub) / 4]);
    const bool call = i >> 26 == 18 && i & 1;
    if (call) {                                            // what is called comes back into the stub
        const uint32_t to = b.pc;
        if (b.lr - stub >= sizeof(words)) { ++g_Wrong; return; }
        b.pc = b.lr;
        for (unsigned steps = 0; b.pc - stub < sizeof(words) && steps < 20; ++steps) Step(b, words[(b.pc - stub) / 4]);
        if (b.pc != at + 4) ++g_Wrong;
        b.pc = to;
    }
    bool same = a.pc == b.pc && a.cr == b.cr && a.plain == b.plain && (call || a.lr == b.lr) && (!inside || call || a.ctr == b.ctr);
    for (unsigned n = 0; n < 32; ++n) if (n != 12 && n != 11) same = same && a.r[n] == b.r[n];
    if (inside && !call) same = same && a.r[12] == b.r[12] && a.r[11] == b.r[11];
    ++g_Moved;
    if (!same) ++g_Wrong;
}

int main() {
    uint32_t seed = 1;
    const auto next = [&] { seed ^= seed << 13; seed ^= seed >> 17; return seed ^= seed << 5; };
    for (unsigned n = 0; n < 200000; ++n) {
        const uint32_t at = 0x02000000 + (next() % 0x02000000 & ~3u), stub = 0x01800000 + (next() % 0x100000 & ~3u), v = next();
        const bool inside = n & 1;
        Try(0x48000000 | (v & 0x03FFFFFC) | (v >> 31), at, stub, inside, next());                    // b, bl
        Try(0x40000000 | (v & 0x03FFFFFC), at, stub, false, next());                                 // bc
        Try(0x4E800020, at, stub, inside, next());                                                   // blr
        const uint32_t others[] = {0x7C0802A6u, 0x9421FFE8u, 0x38600000u | v >> 16, 0x7D8C6378u, 0x91810010u};
        for (const uint32_t plain : others) Try(plain, at, stub, inside, next());
    }
    uint32_t w = 0, words[kMovedWords];
    bool rules = BranchLow(w, 0x01812340) && w == 0x49812342 && !BranchLow(w, 0x02000000) && !BranchLow(w, 0x01800002);
    rules = rules && !Branch(w, 0x01800000, 0x03800000) && Branch(w, 0x01800000, 0x037FFFFC) && Branch(w, 0x03800000, 0x01800000);
    rules = rules && !MoveInstruction(words, 0x7C0802A6, 0x03900000, 0x01800000, true);              // too far away to lose no register
    rules = rules && MoveInstruction(words, 0x7D8C6378, 0x03900000, 0x01800000, false) && words[1] >> 21 == (0x3C000000 | 11 << 21) >> 21;
    printf("%d failed, %u instructions moved, %u can't be\n", static_cast<int>(g_Wrong) + !rules, g_Moved, g_Refused);
    return g_Wrong || !rules;
}
