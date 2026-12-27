#pragma once
// The flags of the player's save, by name: yes or no, and whole numbers. On the game's thread, while a save is loaded.

namespace botw {

bool GetFlag(const char* name);                            // false, too, if there is no such flag
// The game doesn't let anybody set some of them, such as "<quest>_Finish": they can only be read.
// Reads as set only a few frames later. False: it wasn't set. There is none, the game has them locked just now,
// or it can't be taken back, as with "IsGet_PlayerStole2".
bool SetFlag(const char* name, bool value);
int GetNumber(const char* name);                           // "CurrentRupee", "MaxHartValue", ...; 0, too, if there is none
bool SetNumber(const char* name, int value);               // likewise

}  // namespace botw
