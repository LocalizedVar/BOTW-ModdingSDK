#include "chests.hpp"
#include <atomic>
#include "base/hook.hpp"
#include "base/log.hpp"
#include "base/system.hpp"
#include "flags.hpp"
#include "number_set.hpp"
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
    Name& Add(const char* t) {
        while (*t && n + 1 < sizeof(s)) s[n++] = *t++;
        s[n] = 0;
        return *this;
    }
    Name& Num(uint32_t v) {
        char digits[11];
        int i = 10;
        digits[i] = 0;
        do {
            digits[--i] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v);
        return Add(digits + i);
    }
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

// Which the game has marked as opened, but whose content isn't known yet: KeyOf() of each, 0 none. The oldest goes first: Tell() takes a chest's
// within a frame, but in 1.6.0 every flag that is set gets in here.
constexpr unsigned kOurs = 256;
std::atomic<uint32_t> g_Ours[kOurs];
std::atomic<unsigned> g_NextOurs{0};
void AddOurs(uint32_t key) { g_Ours[g_NextOurs++ % kOurs] = key; }
bool TakeOurs(uint32_t key) {                              // chests run on several threads of the game
    if (!key) return false;
    bool there = false;
    for (std::atomic<uint32_t>& at : g_Ours) {
        uint32_t want = key;
        if (at.load(std::memory_order_relaxed) != key) continue;
        if (at.compare_exchange_strong(want, 0)) there = true;
    }
    return there;
}

// Opened from afar, by Actor_hash: one that is here has to be told. Those elsewhere stay in it, so there is room for every chest of the game.
// One may be from another save, in which that chest is still closed: the flag says so, but only some frames after it was set.
NumberSet<4096> g_Theirs;
std::atomic<uint64_t> g_LastTheirs{0};                     // when one was opened last
bool FlagsAreRead() { return base::Ticks() - g_LastTheirs > base::kTicksPerSecond / 2; }

base::Hook<void(uintptr_t, bool)> UsedHook;
void OnUsed(uintptr_t actor, bool used) {
    UsedHook.original(actor, used);
    if (used && IsChest(actor)) AddOurs(Field<uint32_t>(actor, game::Actor_hash));
}
// Without that function (1.6.0): every flag of the map, by its handle.
base::Hook<bool(uintptr_t, bool, int32_t)> FlagHook;
bool OnFlag(uintptr_t manager, bool value, int32_t handle) {
    if (value) AddOurs(static_cast<uint32_t>(handle) + 1);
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
    if (!TakeOurs(KeyOf(actor))) return;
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
    const uintptr_t actor = Field<uintptr_t>(ai, game::TreasureBox_actor);
    const uint32_t hash = Field<uint32_t>(actor, game::Actor_hash);
    // Link opens it himself: it is no longer to be changed, or what is in it might get lost halfway.
    if (touched && g_Theirs.Has(hash) && FlagsAreRead() && !ChestOpened(NameOf(actor).s)) g_Theirs.Take(hash);
    const auto ask = g_May;
    if (touched && ask && g_Allowed != ai && hash) {
        const May may = ask(NameOf(actor).s);
        if (may == May::Wait) return;
        if (may == May::No) { touched = 0; ChangeToOpened(ai); return; }
        g_Allowed = ai;
    }
    CalcHook.original(ai);
    if (g_Allowed == ai && !touched) g_Allowed = 0;
    if (g_Theirs.Has(hash) && ChestOpened(NameOf(actor).s) && g_Theirs.Take(hash)) ChangeToOpened(ai);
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
    g_LastTheirs = base::Ticks();
    if (!g_Theirs.Add(hash)) base::Log("chest %s is open in the save, but may look closed until it is loaded again", chest);
}

}  // namespace botw
