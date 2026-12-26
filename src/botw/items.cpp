#include "items.hpp"
#include "base/game_module.hpp"
#include "game/addresses.hpp"
#include "game/layout.hpp"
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

int InPouch(const char* item) {
    const uintptr_t pouch = base::Variable<uintptr_t>(game::var_PauseMenuDataMgr);
    if (!pouch) return 0;
    const uintptr_t head = pouch + game::Pouch_list;
    const int at = *reinterpret_cast<const int*>(pouch + game::Pouch_nodeAt);
    int count = 0;
    base::Call<void(uintptr_t)>(game::CriticalSection_lock)(pouch + game::Pouch_lock);
    unsigned n = 0;                                        // in case the list is ever broken
    for (uintptr_t node = *reinterpret_cast<const uintptr_t*>(head + 8); node && node != head && n < 1000; node = *reinterpret_cast<const uintptr_t*>(node + 8), ++n) {
        const uintptr_t entry = node - static_cast<uintptr_t>(at);
        const char* name = *reinterpret_cast<const char* const*>(entry + game::PouchItem_name);
        if (!name || !*reinterpret_cast<const uint8_t*>(entry + game::PouchItem_there)) continue;
        const char* s = item;
        while (*s && *s == *name) { ++s; ++name; }
        count += !*s && !*name;
    }
    base::Call<void(uintptr_t)>(game::CriticalSection_unlock)(pouch + game::Pouch_lock);
    return count;
}

}  // namespace botw
