#pragma once
// The yes-or-no flags of the player's save, by name. On the game's thread, while a save is loaded.

namespace botw {

bool GetFlag(const char* name);                            // false, too, if there is no such flag
// Reads as set only a few frames later. While the game has them locked nothing is set, and nobody is told.
void SetFlag(const char* name, bool value);

}  // namespace botw
