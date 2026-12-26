#include "chests.hpp"
#include <atomic>
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game/layout.hpp"
#include "text.hpp"
#include "world.hpp"

namespace botw {
namespace {

void (*g_Opened)(const char*, const char*) = nullptr;
May (*g_May)(const char*) = nullptr;
template <class T> T& Field(uintptr_t object, uint32_t at) { return *reinterpret_cast<T*>(object + at); }

struct Name {
    char s[64];
    unsigned n = 0;
    Name& Add(const char* t) { for (; *t && n + 1 < sizeof(s); ++t) s[n++] = *t; s[n] = 0; return *this; }
    Name& Num(uint32_t v) { char d[11]; int i = 10; d[i] = 0; do d[--i] = static_cast<char>('0' + v % 10); while (v /= 10); return Add(d + i); }
};
Name NameOf(uintptr_t actor) {
    Name n;
    return n.Add(MapType()).Add("_").Add(Field<const char*>(actor, game::Actor_name)).Add("_").Num(Field<uint32_t>(actor, game::Actor_hash));
}
bool IsChest(uintptr_t actor) {
    const char* n = Field<const char*>(actor, game::Actor_name);
    for (int i = 0; i < 5; ++i) if (!n || n[i] != "TBox_"[i]) return false;
    return true;
}

// Which the game has marked as opened, but whose content isn't known yet. The number on the map is unique in all of the game.
// Chests are run on several threads of the game.
std::atomic<uint32_t> g_Ours[8];
// Opened from afar and perhaps here: they have to be told.
std::atomic<uint32_t> g_Theirs[32];
std::atomic<unsigned> g_NextOurs{0}, g_NextTheirs{0};
template <unsigned N> bool Take(std::atomic<uint32_t> (&list)[N], uint32_t hash) {
    bool there = false;
    for (auto& h : list) if (uint32_t want = hash; hash && h.load(std::memory_order_relaxed) == hash && h.compare_exchange_strong(want, 0)) there = true;      // 0: not from the map
    return there;
}

base::Hook<void(uintptr_t, bool)> UsedHook;
void OnUsed(uintptr_t actor, bool used) {
    UsedHook.original(actor, used);
    if (used && IsChest(actor)) g_Ours[g_NextOurs++ % 8] = Field<uint32_t>(actor, game::Actor_hash);
}

void Tell(uintptr_t ai) {
    const uintptr_t actor = Field<uintptr_t>(ai, game::TreasureBox_actor);
    const uint32_t hash = Field<uint32_t>(actor, game::Actor_hash);
    if (!Take(g_Ours, hash)) return;
    const Name chest = NameOf(actor);
    const uintptr_t text = Field<uintptr_t>(ai, game::TreasureBox_item);
    const char* item = text ? Field<const char*>(text, 8) : nullptr;
    const bool known = ChestOpened(chest.s);
    base::Log("chest %s opened, with %s%s", chest.s, item ? item : "?", known ? "" : ", but the game has no such flag");
    if (known && g_Opened) g_Opened(chest.s, item ? item : "");
}

// After Link has got something the chest's AI starts anew; else it just goes on.
base::Hook<void(uintptr_t, void*)> EnterHook;
void OnEnter(uintptr_t ai, void* params) { EnterHook.original(ai, params); Tell(ai); }

base::Hook<void(uintptr_t)> CalcHook;
void OnCalc(uintptr_t ai) {
    uint8_t& touched = Field<uint8_t>(ai, game::TreasureBox_touched);
    if (const uintptr_t actor = Field<uintptr_t>(ai, game::TreasureBox_actor); touched && g_May && Field<uint32_t>(actor, game::Actor_hash)) {
        const May may = g_May(NameOf(actor).s);
        if (may == May::Wait) return;
        if (may == May::No) { touched = 0; base::Call<void(uintptr_t)>(game::TreasureBox_changeToOpened)(ai); return; }
    }
    CalcHook.original(ai);
    if (Take(g_Theirs, Field<uint32_t>(Field<uintptr_t>(ai, game::TreasureBox_actor), game::Actor_hash))) base::Call<void(uintptr_t)>(game::TreasureBox_changeToOpened)(ai);
    Tell(ai);
}

}  // namespace

void StartChests(void (*opened)(const char*, const char*)) {
    g_Opened = opened;
    UsedHook.Set(game::Actor_setRevivalFlagForUsed, OnUsed);
    EnterHook.Set(game::TreasureBox_enter, OnEnter);
    CalcHook.Set(game::TreasureBox_calc, OnCalc);
}

void AskBeforeChests(May (*may)(const char*)) { g_May = may; }

bool ChestOpened(const char* chest) {
    const Text name(chest);
    return base::Call<bool(const Text*, bool)>(game::getBoolByKey)(&name, false);
}

void OpenChest(const char* chest) {
    if (ChestOpened(chest)) return;
    const Text name(chest);
    base::Call<bool(bool, const Text*, bool)>(game::setBoolByKey)(true, &name, false);
    uint32_t hash = 0;
    for (const char* p = chest; *p; ++p) hash = *p >= '0' && *p <= '9' ? hash * 10 + static_cast<uint32_t>(*p - '0') : 0;
    g_Theirs[g_NextTheirs++ % 32] = hash;
}

}  // namespace botw
