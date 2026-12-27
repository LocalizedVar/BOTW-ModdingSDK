#pragma once
// What has just happened to Link, told once and as it happens, never for what a save already had in it.
//
//   void OnThis(const botw::News& n) { if (n.what == botw::Happened::Shrine) base::Log("%s is done", n.name); }
//   ...
//   botw::OnNews(OnThis);                                  // in ModMain()
#include <cstdint>

namespace botw {

enum class Happened : uint8_t {
    Item,                                                  // he got something, also from a mod: "Item_Fruit_A", "Weapon_Sword_001". Not rupees and hearts
    Shrine,                                                // its monk is done: "Dungeon012", as MapName() calls it
    Quest,                                                 // done: a name of quest_names.hpp
    Boss,                                                  // beaten: "Enemy_Golem_Junior", "Enemy_Ganon". Of the world's big ones, too, and lynels
    Beast,                                                 // a Divine Beast is freed: "RemainsWater"
};
struct News {
    Happened what;
    const char* name;                                      // only good until the function returns
    int count;                                             // of an item; else 1
};
// In ModMain(). Several can listen. On the game's thread; shrines, quests and beasts within a second.
void OnNews(void (*f)(const News& news));

bool IsBoss(const char* actor);

}  // namespace botw
