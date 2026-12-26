#pragma once
// The yes-or-no flags of the player's save, by name. On the game's thread, while a save is loaded.

namespace botw {

bool GetFlag(const char* name);                            // false, too, if there is no such flag
void SetFlag(const char* name, bool value);                // reads as set only a few frames later

}  // namespace botw
