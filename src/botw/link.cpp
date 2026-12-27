#include "link.hpp"
#include "actors.hpp"
#include "base/system.hpp"
#include "flags.hpp"

namespace botw {
namespace {

constexpr int kMostRupees = 999999;
constexpr const char* kRupees = "CurrentRupee";

// A number in the save can only be read some frames after it was set. Meanwhile this is what Link has.
struct { int rupees = 0; uint64_t until = 0; } g_Set;

}  // namespace

int Hearts() {
    const uintptr_t link = LinkActor();
    const int* life = link ? LifeOf(link) : nullptr;
    return life && *life > 0 ? *life : 0;
}

int MostHearts() {
    const uintptr_t info = LinkActor() ? base::Variable<uintptr_t>(game::var_PlayerInfo) : 0;
    return info ? static_cast<int>(Field<float>(info, game::PlayerInfo_maxLife)) : 0;
}

bool SetHearts(int quarters) {
    const uintptr_t link = LinkActor();
    int* life = link ? LifeOf(link) : nullptr;
    const int most = MostHearts();
    if (!life || *life <= 0 || most <= 0) return false;    // he lies there already: only the game can bring him back
    *life = quarters < 1 ? 1 : quarters > most ? most : quarters;
    return true;
}

bool SetMostHearts(int quarters) {
    const uintptr_t info = LinkActor() ? base::Variable<uintptr_t>(game::var_PlayerInfo) : 0;
    if (!info || quarters < 4 || quarters > 120 || quarters % 4) return false;
    if (game::Has(game::PlayerInfo_setMaxHeartValue)) base::Call<void(uintptr_t, int)>(game::PlayerInfo_setMaxHeartValue)(info, quarters);
    else {
        SetNumber("MaxHartValue", quarters);
        Field<float>(info, game::PlayerInfo_maxLife) = static_cast<float>(quarters);
    }
    if (Hearts() > quarters) SetHearts(quarters);
    return true;
}

int Rupees() { return base::Ticks() < g_Set.until ? g_Set.rupees : GetNumber(kRupees); }

bool AddRupees(int by) {
    if (!LinkActor()) return false;
    const int had = Rupees();
    if (by < 0 && had < -by) return false;
    const int now = by > kMostRupees - had ? kMostRupees : had + by;
    SetNumber(kRupees, now);
    g_Set.rupees = now;
    g_Set.until = base::Ticks() + base::kTicksPerSecond / 5;
    return true;
}

}  // namespace botw
