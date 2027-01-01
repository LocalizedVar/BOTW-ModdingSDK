#pragma once
// A number of the game: an address, or a place in an object. On the Wii U there is one version only, 1.5.0, and so one value.
// A mod's own numbers are the same table for both consoles: the Switch's four, then the Wii U's. Without the fifth it isn't known here yet.
#include <cstdint>

namespace game {

// Nobody has looked for it yet, or the Wii U's game has no such thing. Ask Has() first.
inline constexpr uint32_t kAbsent = 0xffffffff;
inline constexpr bool Has(uint32_t number) { return number != kAbsent; }

enum Column : uint8_t { k150, kNoColumn, k190 = 100, k182, k160, k100 };        // the last ones are the Switch's, for mods that ask: never here
inline Column g_Column = k150;

void NumberIsMissing();                        // exists nowhere: a 0 in a table doesn't compile

struct Number {
    uint32_t value;
    consteval Number(uint32_t v) : value(v) { if (!v) NumberIsMissing(); }
    consteval Number(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t v150 = kAbsent) : value(v150) {}      // 0: the first thing in an object
    constexpr operator uint32_t() const { return value; }
};

}  // namespace game
