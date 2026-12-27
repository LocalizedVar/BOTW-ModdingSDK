#include "link.hpp"
#include "actors.hpp"
#include "base/system.hpp"
#include "flags.hpp"

namespace botw {
namespace {

constexpr int kMostRupees = 999999;
constexpr const char* kRupees = "CurrentRupee";

// A number in the save can only be read some frames after it was set. These are the ones that can't be read yet, the oldest first.
constexpr unsigned kMost = 64;
struct {
    int set[kMost];
    unsigned count = 0;
    int seen = 0;                                          // what the save said last
    uint64_t until = 0;                                    // when to give up waiting: the save was locked, or it is another one

    void Forget(unsigned n) {
        count -= n;
        for (unsigned i = 0; i < count; ++i) set[i] = set[i + n];
    }
    void Wait() { until = base::Ticks() + base::kTicksPerSecond / 5; }
    bool Set(int rupees) {
        if (!SetNumber(kRupees, rupees)) return false;
        if (!count) Wait();
        if (count == kMost) Forget(1);
        set[count++] = rupees;
        return true;
    }
    int Get() {
        const int now = GetNumber(kRupees);
        if (count && base::Ticks() >= until) count = 0;
        if (!count) return seen = now;
        const int last = set[count - 1];
        if (now == seen) return last;
        const int change = now - seen;
        seen = now;
        Wait();
        for (unsigned i = 0; i < count; ++i) {
            if (set[i] != now) continue;
            Forget(i + 1);
            return last;
        }
        // Not one of ours: the game has given or taken some meanwhile. Both shall count. (Which came first can't be seen: right up to one of our steps.)
        const int sum = last + change, both = sum < 0 ? 0 : sum > kMostRupees ? kMostRupees : sum;
        if (Set(both)) return both;
        count = 0;
        return now;
    }
} g_Rupees;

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
        if (!SetNumber("MaxHartValue", quarters)) return false;
        Field<float>(info, game::PlayerInfo_maxLife) = static_cast<float>(quarters);
    }
    if (Hearts() > quarters) SetHearts(quarters);
    return true;
}

int Rupees() { return g_Rupees.Get(); }

bool AddRupees(int by) {
    if (!LinkActor()) return false;
    const int64_t now = static_cast<int64_t>(Rupees()) + by;
    if (by < 0 && now < 0) return false;
    return g_Rupees.Set(now > kMostRupees ? kMostRupees : static_cast<int>(now));
}

bool Gliding() {
    const uintptr_t link = LinkActor();
    return link && (Field<uint8_t>(link, game::Player_gliding) & game::kGliding);
}

}  // namespace botw
