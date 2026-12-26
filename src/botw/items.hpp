#pragma once
// Link's inventory. On the game's thread, while Link() is true.
#include <cstdint>

namespace botw {

enum class Gave : uint32_t { Yes, NoRoom, Failed };
// Hands one over by its actor's name, without showing it: rupees and bundles of arrows count as what they are.
Gave GiveLink(const char* item);

int InPouch(const char* item);                             // how many places of the inventory have it: for weapons, how many Link has

}  // namespace botw
