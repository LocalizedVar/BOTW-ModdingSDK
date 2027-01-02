#include "actors.hpp"
#include "base/hook.hpp"
#include "base/list.hpp"
#include "table.hpp"
#include "text.hpp"
#include "world.hpp"

namespace botw {
namespace {

using base::AllSay;
base::List<void (*)(uintptr_t)> g_Gone;
base::List<bool (*)(uintptr_t)> g_MayDrop, g_MayThink;
base::List<bool (*)()> g_MayRush, g_MaySlow, g_MayDie;

void Tell(uintptr_t actor) { for (const auto f : g_Gone) f(actor); }

// The game has two functions for it: this one for some of what is picked up, the other for the rest.
base::Hook<void(uintptr_t)> TakenHook;
void Taken(uintptr_t actor) {
    Tell(actor);
    TakenHook.original(actor);
}
#if !WIIU_BUILD                                            // there this one calls the first: it would be told twice
base::Hook<void(uintptr_t, int)> KilledHook;
void Killed(uintptr_t actor, int type) {
    Tell(actor);
    KilledHook.original(actor, type);
}
#endif
void TakenHere(base::Registers& r) { Tell(r.x(static_cast<unsigned>(r.which))); }     // which: the register with the actor

base::Hook<void(uintptr_t, uintptr_t, bool)> DropsHook;
void Drops(uintptr_t manager, uintptr_t actor, bool what) {
    if (AllSay(g_MayDrop, actor)) DropsHook.original(manager, actor, what);
}

// An enemy's attack sets a byte of Link; if he is dodging then, the rush begins.
void ForgetRush(uintptr_t link) {
    uint8_t& asked = Field<uint8_t>(link, game::Player_flurryAsked);
    if (asked && !AllSay(g_MayRush)) asked = 0;
}
base::Hook<void(uintptr_t)> RushHook;
void Rush(uintptr_t link) {
    ForgetRush(link);
    RushHook.original(link);
}
void RushHere(base::Registers& r) { ForgetRush(r.x(19)); }

base::Hook<bool(uintptr_t)> SlowHook;
bool Slow(uintptr_t link) { return SlowHook.original(link) && AllSay(g_MaySlow); }

bool Asked(uint32_t question) {                            // a yes or no from Link's table of functions
    const uintptr_t link = LinkActor();
    return link && Method<bool(uintptr_t)>(link, question)(link);
}

base::Hook<bool(uintptr_t, int*)> DamageHook;
bool Damage(uintptr_t manager, int* life) {
    const int before = *life;
    const bool did = DamageHook.original(manager, life);
    if (before > 0 && *life <= 0 && LinkActor() && !Asked(game::Player_hasGrace) && !Asked(game::Player_hasFairy) && !AllSay(g_MayDie)) *life = 1;
    return did;
}

base::Hook<void(uintptr_t)> ThinkHook;
void Think(uintptr_t ai) {
    const uintptr_t actor = Field<uintptr_t>(ai, game::Ai_actor);
    if (!actor || AllSay(g_MayThink, actor)) ThinkHook.original(ai);
}

}  // namespace

const char* NameOf(uintptr_t actor) {
    const char* name = Field<const char*>(actor, game::Actor_name);
    return name ? name : "";
}

const char* AnimationOf(uintptr_t actor) {
    const uintptr_t list = Field<uintptr_t>(actor, game::Actor_asList);
    if (!list || Field<int>(list, game::ASList_targets) < 1) return "";
    const uintptr_t target = Field<uintptr_t>(list, game::ASList_target);
    if (!target || Field<int>(target, game::ASTarget_slots) < 1) return "";
    const uintptr_t slot = Field<uintptr_t>(target, game::ASTarget_slot);
    if (!slot || !Field<uintptr_t>(slot, game::ASSlot_plays)) return "";
    const uintptr_t name = Field<uintptr_t>(slot, game::ASSlot_name);
    const char* s = name ? Field<const char*>(name + sizeof(uintptr_t), game::kTextAt) : nullptr;
    return s ? s : "";
}

void Animate(uintptr_t actor, const char* animation) {
    const uintptr_t list = Field<uintptr_t>(actor, game::Actor_asList);
    if (!list || !animation[0]) return;
    const Text name(animation);
    constexpr float kUsualBlend = -1;                      // no time of our own for going from one animation to the next
    base::Call<void(uintptr_t, const Text*, float)>(game::ASList_setASByName)(list, &name, kUsualBlend);
}

bool RemoveActor(uintptr_t actor) {                        // as the game's own function for it, which 1.6.0 has only as a part of others
    if (Field<uint8_t>(actor, game::BaseProc_state) == game::kStateGoing || Field<uint32_t>(actor, game::BaseProc_flags) & 1) return false;
    if (Field<uint8_t>(actor, game::Actor_isLeaving)) return false;
    constexpr int kNoReason = 0, kWithoutSmoke = 1;
    if (!base::Call<bool(uintptr_t, int)>(game::BaseProc_deleteLater)(actor, kNoReason)) return false;
    base::Call<void(uintptr_t, int)>(game::Actor_deleteKilled)(actor, kWithoutSmoke);
    return true;
}

void PutActor(uintptr_t actor, const Matrix& to) {
    base::Call<void(uintptr_t, const Matrix*, bool, bool)>(game::Actor_setMtx)(actor, &to, true, true);    // what the two are for isn't known
}

void KillActor(uintptr_t actor) {
    constexpr int kWithSmoke = 3;
    Method<void(uintptr_t, int)>(actor, game::Actor_kill)(actor, kWithSmoke);
}

bool HurtLink(int quarters, bool falls) {
    const uintptr_t link = LinkActor();
    const uintptr_t damage = link ? Method<uintptr_t(uintptr_t)>(link, game::Actor_getDamageMgr)(link) : 0;
    if (!damage) return false;
    constexpr int kFlinches = 5, kFalls = 9;
    const auto add = Method<bool(uintptr_t, uintptr_t, int, int, int, int, int, int)>(damage, game::DamageMgr_addDamage);
    add(damage, 0, quarters, 0, 0, 1, falls ? kFalls : kFlinches, 0);
    return true;
}

bool LinkAttacks() { return Asked(game::Player_isAttackActive); }
bool LinkGuards() { return Asked(game::Player_isGuard); }

bool LinkSpins() {
    const uintptr_t link = LinkActor();
    return link && Field<uint8_t>(link, game::Player_spin) & 0x80;
}

int ItemValue(const char* actor, const char* what, int otherwise) {
    const uintptr_t info = *base::Slot<uintptr_t>(game::slot_InfoData);
    if (!info || !actor || !what) return otherwise;
    const int at = table::Find(Field<const uint32_t*>(info, game::InfoData_hashes), Field<int>(info, game::InfoData_count), table::Crc32(actor));
    if (at < 0) return otherwise;
    const uint8_t* const file = Field<const uint8_t*>(info, game::InfoData_file);
    return table::Int(file, Field<const uint32_t*>(info, game::InfoData_places)[at], what, otherwise);
}

void OnGone(void (*gone)(uintptr_t)) {
    g_Gone.Add(gone);
#if !WIIU_BUILD
    KilledHook.Set(game::Actor_deleteKilled, Killed);
#endif
    if (TakenHook.Set(game::Actor_emitTakenAndGone, Taken)) return;
    base::WatchPlace(game::place_taken1, TakenHere, 19);
    base::WatchPlace(game::place_taken2, TakenHere, 20);
    base::WatchPlace(game::place_taken3, TakenHere, 19);
    base::WatchPlace(game::place_taken4, TakenHere, 20);
}

void AskBeforeDrops(bool (*may)(uintptr_t)) {
    g_MayDrop.Add(may);
    DropsHook.Set(game::createDrops, Drops);
}

void AskBeforeFlurryRush(bool (*may)()) {
    g_MayRush.Add(may);
    if (!RushHook.Set(game::Player_checkStartFlurryRush, Rush)) base::WatchPlace(game::place_flurryAsked, RushHere);
}

void AskBeforeDying(bool (*may)()) {
    g_MayDie.Add(may);
    DamageHook.Set(game::PlayerDamageMgr_applyDamage, Damage);
}

void AskBeforeBowTime(bool (*may)()) {
    g_MaySlow.Add(may);
    SlowHook.Set(game::Player_canStartBowSlowTime, Slow);
}

void AskBeforeThinking(bool (*may)(uintptr_t)) {
    g_MayThink.Add(may);
    ThinkHook.Set(game::RootAi_calc, Think);
}

}  // namespace botw
