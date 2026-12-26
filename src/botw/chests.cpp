#include "chests.hpp"
#include <atomic>
#include "base/hook.hpp"
#include "base/log.hpp"
#include "flags.hpp"
#include "proc.hpp"
#include "text.hpp"
#include "world.hpp"

namespace botw {
namespace {

void (*g_Opened)(const char*, const char*) = nullptr;
May (*g_May)(const char*) = nullptr;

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
std::atomic<uint32_t> g_Ours[32];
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
    if (used && IsChest(actor)) g_Ours[g_NextOurs++ % 32] = Field<uint32_t>(actor, game::Actor_hash);
}
// Without that function (1.6.0) only the flag's handle is known, and not whose it is: Tell() finds the chest it belongs to.
base::Hook<bool(uintptr_t, bool, int32_t)> FlagHook;
bool OnFlag(uintptr_t manager, bool value, int32_t handle) {
    if (value) g_Ours[g_NextOurs++ % 32] = static_cast<uint32_t>(handle) + 1;
    return FlagHook.original(manager, value, handle);
}
uint32_t KeyOf(uintptr_t actor) {                          // what g_Ours has for it
    if (!game::Has(game::setBoolByHandle)) return Field<uint32_t>(actor, game::Actor_hash);
    const uintptr_t object = Field<uintptr_t>(actor, game::Actor_mapObject);
    return object ? Field<uint32_t>(object, game::MapObject_flag) + 1 : 0;
}

void ChangeToOpened(uintptr_t ai) {
    if (game::Has(game::TreasureBox_changeToOpened)) { base::Call<void(uintptr_t)>(game::TreasureBox_changeToOpened)(ai); return; }
    if (const uintptr_t body = Field<uintptr_t>(Field<uintptr_t>(ai, game::TreasureBox_actor), game::Actor_asCtrl)) {
        const Text open("Open");
        base::Call<bool(uintptr_t, const Text*)>(game::ASCtrl_play)(body, &open);
    }
    if (const uintptr_t body = Field<uintptr_t>(ai, game::TreasureBox_body)) Field<uint8_t>(body, game::ChestBody_open) = 1;
    constexpr const char* kStaysOpen = "オープン待機";      // the game's name for it
    if (game::Has(game::Ai_changeChild)) { base::Call<void(uintptr_t, const char*, void*)>(game::Ai_changeChild)(ai, kStaysOpen, nullptr); return; }
    const Text name(kStaysOpen);
    const uint32_t child = base::Call<uint32_t(uintptr_t, const Text*)>(game::Ai_childByName)(ai, &name) & 0xffff;
    if (child != 0xffff) base::Call<void(uintptr_t, uint32_t, void*)>(game::Ai_changeChildTo)(ai, child, nullptr);
}

void Tell(uintptr_t ai) {
    const uintptr_t actor = Field<uintptr_t>(ai, game::TreasureBox_actor);
    if (!Take(g_Ours, KeyOf(actor))) return;
    const Name chest = NameOf(actor);
    const uintptr_t text = Field<uintptr_t>(ai, game::TreasureBox_item);
    const char* item = text ? Field<const char*>(text, 8) : nullptr;
    const bool known = ChestOpened(chest.s);
    base::Log("chest %s opened, with %s%s", chest.s, item ? item : "?", known ? "" : ", but the game has no such flag");
    if (known && g_Opened) g_Opened(chest.s, item ? item : "");
}

std::atomic<uintptr_t> g_Allowed{0};                       // the AI that got a Yes: 1.0.0 leaves `touched` set until it starts anew

// After Link has got something the chest's AI starts anew; else it just goes on.
base::Hook<void(uintptr_t, void*)> EnterHook;
void OnEnter(uintptr_t ai, void* params) {
    if (g_Allowed == ai) g_Allowed = 0;
    EnterHook.original(ai, params);
    Tell(ai);
}

base::Hook<void(uintptr_t)> CalcHook;
void OnCalc(uintptr_t ai) {
    uint8_t& touched = Field<uint8_t>(ai, game::TreasureBox_touched);
    if (const uintptr_t actor = Field<uintptr_t>(ai, game::TreasureBox_actor); touched && g_May && g_Allowed != ai && Field<uint32_t>(actor, game::Actor_hash)) {
        const May may = g_May(NameOf(actor).s);
        if (may == May::Wait) return;
        if (may == May::No) { touched = 0; ChangeToOpened(ai); return; }
        g_Allowed = ai;
    }
    CalcHook.original(ai);
    if (g_Allowed == ai && !touched) g_Allowed = 0;
    if (Take(g_Theirs, Field<uint32_t>(Field<uintptr_t>(ai, game::TreasureBox_actor), game::Actor_hash))) ChangeToOpened(ai);
    Tell(ai);
}

}  // namespace

void StartChests(void (*opened)(const char*, const char*)) {
    g_Opened = opened;
    UsedHook.Set(game::Actor_setRevivalFlagForUsed, OnUsed);
    FlagHook.Set(game::setBoolByHandle, OnFlag);
    EnterHook.Set(game::TreasureBox_enter, OnEnter);
    CalcHook.Set(game::TreasureBox_calc, OnCalc);
}

void AskBeforeChests(May (*may)(const char*)) { g_May = may; }

bool ChestOpened(const char* chest) { return GetFlag(chest); }

void OpenChest(const char* chest) {
    if (ChestOpened(chest)) return;
    SetFlag(chest, true);
    uint32_t hash = 0;
    for (const char* p = chest; *p; ++p) hash = *p >= '0' && *p <= '9' ? hash * 10 + static_cast<uint32_t>(*p - '0') : 0;
    g_Theirs[g_NextTheirs++ % 32] = hash;
}

}  // namespace botw
