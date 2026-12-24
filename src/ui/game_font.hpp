#pragma once
// The letters for ui::Canvas, from the font in the game's own files. Everything here belongs on the drawing thread.
#include "draw.hpp"
#include "widgets.hpp"
#include <initializer_list>

namespace ui {

bool LoadFont();                               // in an OnFrame function until it returns true: it needs the game's files. Once is enough
const Fonts* GameFont();                       // null: not loaded, nothing can be drawn
Pad ReadPad();                                 // what the player holds, with the stick as arrows

}  // namespace ui
