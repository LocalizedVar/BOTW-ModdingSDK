#pragma once
// The flags of the player's save, by name: yes or no, and whole numbers. On the game's thread, while a save is loaded.
#include "flag_watch.hpp"

namespace botw {

bool GetFlag(const char* name);                            // false, too, if there is no such flag
// The game doesn't let anybody set some of them, such as "<quest>_Finish": they can only be read.
// Reads as set only a few frames later. False: it wasn't set. There is none, the game has them locked just now,
// or it can't be taken back, as with "IsGet_PlayerStole2".
bool SetFlag(const char* name, bool value);
bool ForceFlag(const char* name, bool value);              // likewise, but also one that only the game itself sets, such as "MapTower_07"
int GetNumber(const char* name);                           // "CurrentRupee", "MaxHartValue", ...; 0, too, if there is none
bool SetNumber(const char* name, int value);               // likewise
bool ForceNumber(const char* name, int value);             // also one of the game's own, such as "Location_Dungeon001"

// All of them, one after the other: the yes-or-no ones (some 42,000), or the numbers (some 2,800). ui::Inspector shows which change.
unsigned FlagCount(bool numbers);
FlagNow FlagAt(bool numbers, unsigned i);                  // i below FlagCount(), asked for in the same frame

}  // namespace botw
