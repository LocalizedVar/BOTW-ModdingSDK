#pragma once
// The map: stamps on it, and taking Link to another place. On the game's thread, while Link() is true.
#include <cstdint>

namespace botw {

void StartMap();                                           // in ModMain(), any number of times. PutStamp() and Warp() need it

// The stamps a player can set. The numbers are the game's.
enum class Stamp : int { Sword = 0x1b, Bow, Shield, Pot, Star, Chest, Skull, Leaf, Gem };
enum class Stamped : uint32_t { Nothing, OnItsWay, Yes, Full, Failed };
bool PutStamp(Stamp kind, float x, float y, float z);      // on the map of the main field, a few frames later. False: the one before is still on its way
Stamped LastStamp();                                       // what became of it. Full: a player can have 100

// Fast travel is allowed now: not in a shrine's fight, in a cutscene, ... Warp() doesn't ask.
bool MayTravel();
// Takes Link to a place on the map he is on. Up to a kilometre he is moved and held there until the ground is loaded; further it is the game's fast
// travel, with its loading screen, which only the main field has. False: not possible here, or he is on such a journey already.
bool Warp(float x, float y, float z);

}  // namespace botw
