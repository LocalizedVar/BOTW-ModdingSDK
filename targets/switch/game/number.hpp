#pragma once
// A number that differs between versions of the game: an address, or a place in an object. One value per column: 1.9.0, 1.8.2 and 1.8.1, 1.6.0, 1.0.0.
// A fifth one is for the Wii U (targets/wiiu/game/number.hpp) and not used here.
#include <cstdint>

namespace game {

// That version has no such function (its compiler built it into the callers), or nobody has looked for it. Ask Has() first.
inline constexpr uint32_t kAbsent = 0xffffffff;
inline constexpr bool Has(uint32_t number) { return number != kAbsent; }

enum Column : uint8_t { k190, k182, k160, k100, kNoColumn };       // k182: 1.8.1 as well, all numbers are the same
inline Column g_Column = k190;                 // the running version's. Set by base::FindGame(), never changed after

void NumberIsMissing();                        // exists nowhere: a 0 in a table doesn't compile

struct Number {
    uint32_t values[kNoColumn];
    consteval Number(uint32_t v190, uint32_t v182, uint32_t v160, uint32_t v100, uint32_t = kAbsent) : values{v190, v182, v160, v100} {
        if (!v190 || !v182 || !v160 || !v100) NumberIsMissing();
    }
    operator uint32_t() const { return values[g_Column]; }
};

}  // namespace game
