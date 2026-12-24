#pragma once
// The game's text type (sead::SafeString): it doesn't copy, so the characters must live as long as it does.
#include "base/game_module.hpp"
#include "game/addresses.hpp"

namespace botw {

struct Text {
    const void* vtable;
    const char* characters;
    explicit Text(const char* s) : vtable(base::Variable<const uint8_t*>(game::slot_SafeStringVtable) + 0x10), characters(s) {}
};

}  // namespace botw
