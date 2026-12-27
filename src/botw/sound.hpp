#pragma once
// Sounds of the game's menus. On the game's thread.
#include "ui/widgets.hpp"

namespace botw {

// By the name the game's own code uses. Known: "TitleCursorMove", "TitleCursorDecide", "GameStart". False: there is no such sound, or none can be played yet.
bool PlaySound(const char* name);
bool PlaySound(ui::Sfx sound);                             // the one that fits what happened in a menu

}  // namespace botw
