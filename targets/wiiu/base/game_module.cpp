#include "base/game_module.hpp"
#include "game/version.hpp"

namespace base {

// The addresses of this target count from 0, which g_Main is already.
bool FindGame() {
    game::g_Running = &game::kVersions[0];
    return game::MadeFor(*game::g_Running);
}

}  // namespace base
