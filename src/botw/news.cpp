#include "news.hpp"
#include <atomic>
#include "actors.hpp"
#include "base/hook.hpp"
#include "base/list.hpp"
#include "base/log.hpp"
#include "base/str.hpp"
#include "flags.hpp"
#include "quest_names.hpp"
#include "save_data.hpp"
#include "text.hpp"

namespace botw {
namespace {

base::List<void (*)(const News&)> g_OnNews;
void Tell(Happened what, const char* name, int count) { for (const auto f : g_OnNews) f({what, name, count}); }

bool StartsWith(const char* s, const char* with) {
    while (*with && *s == *with) ++s, ++with;
    return !*with;
}
bool Same(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

// ---- items and bosses: the game's threads bring them here, and the next frame tells ----

struct Waiting {
    std::atomic<uint32_t> state{0};                        // 0 free, 1 being filled, 2 full
    uint32_t number;                                       // in which order they came
    Happened what;
    int count;
    uintptr_t actor;
    char name[64];
};
Waiting g_Waiting[32];
std::atomic<uint32_t> g_Came{0}, g_Lost{0};

void Bring(Happened what, const char* name, int count, uintptr_t actor) {
    for (Waiting& w : g_Waiting) {
        uint32_t free = 0;
        if (!w.state.compare_exchange_strong(free, 1)) continue;
        w.number = g_Came++;
        w.what = what;
        w.count = count;
        w.actor = actor;
        unsigned n = 0;
        for (; name[n] && n < sizeof(w.name) - 1; ++n) w.name[n] = name[n];
        w.name[n] = 0;
        w.state = 2;
        return;
    }
    ++g_Lost;
}

// The same boss can go twice: it dies, and is taken away afterwards.
struct Beaten { uintptr_t actor; uint32_t frame; };
Beaten g_Beaten[8];
unsigned g_BeatenAt = 0;
uint32_t g_Frame = 0;
bool ToldAlready(uintptr_t actor) {
    constexpr uint32_t kLong = 30 * 60;                    // a minute: later another one may stand at the same address
    for (const Beaten& b : g_Beaten) if (b.actor == actor && g_Frame - b.frame < kLong) return true;
    g_Beaten[g_BeatenAt++ % 8] = {actor, g_Frame};
    return false;
}

void TellWaiting() {
    for (;;) {
        Waiting* first = nullptr;
        for (Waiting& w : g_Waiting)
            if (w.state == 2 && (!first || static_cast<int32_t>(w.number - first->number) < 0)) first = &w;
        if (!first) break;
        if (first->what != Happened::Boss || !ToldAlready(first->actor)) Tell(first->what, first->name, first->count);
        first->state = 0;
    }
    if (const uint32_t lost = g_Lost.exchange(0)) base::Log("news: %u at once were too many", lost);
}

base::Hook<void(uintptr_t, const Text*, int, const void*)> ItemHook;
void OnItem(uintptr_t pouch, const Text* name, int value, const void* bonus) {
    if (name && name->characters && name->characters[0]) {
        const bool one = StartsWith(name->characters, "Weapon_") || StartsWith(name->characters, "Armor_");       // there it is something else
        Bring(Happened::Item, name->characters, one || value < 1 ? 1 : value, 0);
    }
    ItemHook.original(pouch, name, value, bonus);
}
base::Hook<void(uintptr_t, const Text*)> MealHook;         // what he has cooked begins with its name
void OnMeal(uintptr_t pouch, const Text* meal) {
    if (meal && meal->characters && meal->characters[0]) Bring(Happened::Item, meal->characters, 1, 0);
    MealHook.original(pouch, meal);
}
void OnBossGone(uintptr_t actor) {
    const char* const name = NameOf(actor);
    if (!IsBoss(name)) return;
    const int* const life = LifeOf(actor);
    if (life && *life <= 0) Bring(Happened::Boss, name, 1, actor);
}

// ---- shrines, beasts and quests: a few of their flags each frame ----

constexpr unsigned kShrines = 137, kBeasts = 4;
constexpr const char* kBeastNames[kBeasts] = {"RemainsElectric", "RemainsFire", "RemainsWater", "RemainsWind"};
constexpr unsigned kFlags = kShrines + kBeasts + kQuests, kEachFrame = 12;
bool g_Was[kFlags];
unsigned g_At = 0;

struct Flag { Happened what; base::Str<48> name, flag; };
Flag FlagAt(unsigned i) {
    Flag f{Happened::Shrine, {}, {}};
    if (i < kShrines) {
        f.name.Add("Dungeon").Num(i / 100).Num(i / 10 % 10).Num(i % 10);
        f.flag.Add("Clear_").Add(f.name.s);
    } else if (i -= kShrines; i < kBeasts) {
        f.what = Happened::Beast;
        f.name.Add(kBeastNames[i]);
        f.flag.Add("Clear_").Add(f.name.s);
    } else {
        i -= kBeasts;
        f.what = Happened::Quest;
        f.name.Add(kQuestNames[i]);
        f.flag.Add(f.name.s).Add(i < kQuestsFinish ? "_Finish" : "_Finished");
    }
    return f;
}

// A save is loaded while the old game may still be there: its flags are those of the save once Link has been away and is back.
enum : uint32_t { kKnown, kLoading, kAway };
std::atomic<uint32_t> g_State{kLoading};
void OnSlot(SlotUse use, unsigned) { if (use == SlotUse::New || use == SlotUse::Load) g_State = kLoading; }

void OnEveryFrame() {
    ++g_Frame;
    TellWaiting();
    const bool there = LinkActor() != 0;
    uint32_t state = kLoading;
    if (!there) { g_State.compare_exchange_strong(state, kAway); return; }
    if (state = kAway; g_State.compare_exchange_strong(state, kKnown)) {           // a load that begins from here on counts
        for (unsigned i = 0; i < kFlags; ++i) g_Was[i] = GetFlag(FlagAt(i).flag.s);
        return;
    }
    if (state != kKnown) return;
    for (unsigned n = 0; n < kEachFrame; ++n, g_At = (g_At + 1) % kFlags) {
        const Flag f = FlagAt(g_At);
        const bool now = GetFlag(f.flag.s), was = g_Was[g_At];
        g_Was[g_At] = now;
        if (now && !was) Tell(f.what, f.name.s, 1);
    }
}

}  // namespace

bool IsBoss(const char* actor) {
    constexpr const char* kKinds[] = {"Giant_", "Golem_", "Lynel_", "SiteBoss_"};
    constexpr const char* kWhich[] = {"Junior", "Junior_Mountain", "Middle", "Senior", "Bone", "Bone_AllDay", "Dark", "Gold", "Fire", "Fire_R", "Ice",
                                      "Spear", "Sword", "Lsword", "Bow", "Spear_R", "Sword_R", "Lsword_R", "Bow_R",
                                      "Spear_Castle", "Sword_Castle", "Lsword_Castle", "Bow_Castle"};
    constexpr const char* kOthers[] = {"Enemy_Sandworm", "Enemy_SandwormR", "Enemy_Ganon", "Enemy_GanonBeast", "Enemy_Assassin_Senior",
                                       "Priest_Boss_Normal", "Priest_Boss_Giant"};
    for (const char* other : kOthers) if (Same(actor, other)) return true;
    if (!StartsWith(actor, "Enemy_")) return false;
    actor += 6;
    for (const char* kind : kKinds) {
        if (!StartsWith(actor, kind)) continue;
        while (*kind) ++kind, ++actor;
        for (const char* which : kWhich) if (Same(actor, which)) return true;      // not its arms and weak points
        return false;
    }
    return false;
}

void OnNews(void (*f)(const News&)) {
    g_OnNews.Add(f);
    StartWorld();
    OnFrame(OnEveryFrame);
    OnSaveSlot(OnSlot);
    OnGone(OnBossGone);
    ItemHook.Set(game::PauseMenuDataMgr_itemGet, OnItem);
    MealHook.Set(game::PauseMenuDataMgr_cookItemGet, OnMeal);
}

}  // namespace botw
