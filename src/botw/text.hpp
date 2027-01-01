#pragma once
// The game's text type (sead::SafeString): it doesn't copy, so the characters must live as long as it does.
#include "base/game_module.hpp"
#include "game/addresses.hpp"
#include "game/objects.hpp"

namespace botw {

struct Text : game::TextParts {
    explicit Text(const char* s) {
        vtable = base::Slot<const uint8_t>(game::slot_SafeStringVtable) + game::kTableStart;
        characters = s;
    }
};

}  // namespace botw
