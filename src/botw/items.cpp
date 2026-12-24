#include "items.hpp"
#include "base/game_module.hpp"
#include "game/addresses.hpp"
#include "text.hpp"

namespace botw {

Gave GiveLink(const char* item) {
    const uintptr_t pouch = base::Variable<uintptr_t>(game::var_PauseMenuDataMgr);
    if (!pouch || !base::Variable<uintptr_t>(game::var_PlayerInfo) || !item || !item[0]) return Gave::Failed;
    const Text name(item);
    bool rupees = true;
    for (int i = 0; i < 8; ++i) rupees = rupees && item[i] == "PutRupee"[i];
    // The game never asks by itself whether there is room.
    if (!rupees && base::Call<bool(uintptr_t, const Text*, int)>(game::PauseMenuDataMgr_cannotGetItem)(pouch, &name, 1)) return Gave::NoRoom;
    const struct { uint32_t kind, value; } plain = {};     // no extra power
    base::Call<void(const Text*, const void*)>(game::act_giveItem)(&name, &plain);
    return Gave::Yes;
}

}  // namespace botw
