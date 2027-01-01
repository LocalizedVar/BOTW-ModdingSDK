#pragma once
// The game's actors that are awake: enemies, animals, things that lie about, weapons. In every version of the game.
#include "proc.hpp"
#include "world.hpp"

namespace botw {

// f(uintptr_t actor) for each of them.
template <class F> void EachActor(F f) {
    const uintptr_t system = base::Variable<uintptr_t>(game::var_ActorSystem);
    if (!system) return;
    constexpr unsigned kMost = 3000;                       // in case the list is ever broken
    const uintptr_t head = system + game::ActorSystem_list;
    const int at = Field<int>(system, game::ActorSystem_nodeAt);
    unsigned n = 0;
    for (uintptr_t node = Field<uintptr_t>(head, sizeof(head)); node && node != head && n < kMost; ++n) {
        const uintptr_t next = Field<uintptr_t>(node, sizeof(node)), actor = node - static_cast<uintptr_t>(at);
        if (Field<uint8_t>(actor, game::BaseProc_state) == game::kStateCalc) f(actor);
        node = next;
    }
}

const char* NameOf(uintptr_t actor);                       // "Enemy_Bokoblin_Junior", ...
inline uint32_t MapNumberOf(uintptr_t actor) { return Field<uint32_t>(actor, game::Actor_hash); }        // 0: it isn't from the map
inline int* LifeOf(uintptr_t actor) { return Method<int*(uintptr_t)>(actor, game::Actor_getLife)(actor); }       // in quarters of a heart; null: it has none

inline Matrix& PlaceOf(uintptr_t actor) { return Field<Matrix>(actor, game::Actor_matrix); }     // only to read: PutActor() moves it
void PutActor(uintptr_t actor, const Matrix& to);

// Weapons, shields and bows. The bonus is what a better one has: which kinds (bit 0: attack), and how much.
struct Bonus { uint32_t kinds, much; };
inline uintptr_t HolderOf(uintptr_t weapon) { return Method<uintptr_t(uintptr_t)>(weapon, game::Weapon_getHolder)(weapon); }     // 0: nobody
inline Bonus& BonusOf(uintptr_t weapon) { return Field<Bonus>(weapon, game::Weapon_power); }

const char* AnimationOf(uintptr_t actor);                  // "" if none
void Animate(uintptr_t actor, const char* animation);

bool RemoveActor(uintptr_t actor);                         // at once: no smoke, and nothing is left behind. False if it is going already
void KillActor(uintptr_t actor);                          // an enemy dies at once, with its smoke and what it leaves behind
bool HurtLink(int quarters, bool falls);                   // as an enemy's blow does. False while he isn't there
// All false while he isn't there, and without StartWorld() in ModMain(). Drawing a bow counts as an attack, too.
bool LinkAttacks();
bool LinkSpins();                                          // in the middle of a spin attack
bool LinkGuards();

// A number from the game's table of actors: ItemValue("Weapon_Sword_001", "attackPower"), "armorDefenceAddLevel", "itemBuyingPrice", ...
int ItemValue(const char* actor, const char* what, int otherwise = 0);

// In ModMain(). Several can listen; it only happens if all who are asked say yes. Called on any of the game's threads.
// It is about to go: picked up, killed, broken, or removed by RemoveActor(). Not one that is only too far away. Can be called twice for the same.
void OnGone(void (*gone)(uintptr_t actor));
void AskBeforeDrops(bool (*may)(uintptr_t actor));         // no: what it would leave behind doesn't appear
void AskBeforeFlurryRush(bool (*may)());
void AskBeforeBowTime(bool (*may)());                      // the slow time when Link draws his bow in the air
// When a blow, a fall or the like takes his last heart, and neither a fairy nor Mipha's Grace would bring him back. No: a quarter of a heart stays.
void AskBeforeDying(bool (*may)());
void AskBeforeThinking(bool (*may)(uintptr_t actor));      // every frame for every enemy and animal. No: it does nothing by itself

}  // namespace botw
