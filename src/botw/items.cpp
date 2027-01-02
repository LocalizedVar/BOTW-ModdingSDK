#include "items.hpp"
#include <cstring>
#include "base/str.hpp"
#include "proc.hpp"
#include "text.hpp"

namespace botw {

Gave GiveLink(const char* item) {
    const uintptr_t pouch = base::Variable<uintptr_t>(game::var_PauseMenuDataMgr);
    if (!pouch || !base::Variable<uintptr_t>(game::var_PlayerInfo) || !item || !item[0]) return Gave::Failed;
    const Text name(item);
    const bool rupees = base::StartsWith(item, "PutRupee");
    // The game never asks by itself whether there is room.
    if (!rupees && base::Call<bool(uintptr_t, const Text*, int)>(game::PauseMenuDataMgr_cannotGetItem)(pouch, &name, 1)) return Gave::NoRoom;
    if (game::Has(game::act_giveItem)) {
        const struct { uint32_t kind, value; } plain = {};     // no extra power
        base::Call<void(const Text*, const void*)>(game::act_giveItem)(&name, &plain);
    } else base::Call<void(uintptr_t, uintptr_t, const Text*)>(game::act_giveItemToo)(0, 0, &name);
    return Gave::Yes;
}

int InPouch(const char* item) {
    const uintptr_t pouch = base::Variable<uintptr_t>(game::var_PauseMenuDataMgr);
    if (!pouch || !item) return 0;
    const uintptr_t head = pouch + game::Pouch_list;
    const uint32_t at = Field<uint32_t>(pouch, game::Pouch_nodeAt);
    const uintptr_t mutex = pouch + game::Pouch_lock + game::CriticalSection_mutex;
    int count = 0;
    game::Lock(mutex);
    unsigned n = 0;                                        // in case the list is ever broken
    constexpr uint32_t kNext = sizeof(uintptr_t);          // behind the one before
    for (uintptr_t node = Field<uintptr_t>(head, kNext); node && node != head && n < 1000; node = Field<uintptr_t>(node, kNext), ++n) {
        const uintptr_t entry = node - at;
        const char* name = Field<const char*>(entry, game::PouchItem_name);
        count += name && Field<uint8_t>(entry, game::PouchItem_there) && !strcmp(name, item);
    }
    game::Unlock(mutex);
    return count;
}

}  // namespace botw
