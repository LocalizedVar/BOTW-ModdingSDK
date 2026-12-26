#pragma once
// Treasure chests: hearing when Link opens one, and opening one from afar, whether it is near or in a part of the world that isn't loaded.
//
// A chest is named by the flag its save file has for it: "MainField_TBox_Field_Stone_3063385243" (kind of map, actor, number on the map).
#include <cstdint>

namespace botw {

void StartChests(void (*opened)(const char* chest, const char* item));     // in ModMain(). Called on one of the game's threads: be quick

// Asked every frame from when Link has touched a chest until the answer isn't Wait. Set it once, in ModMain().
enum class May : uint32_t {
    Wait,                                                  // the chest and Link stand still meanwhile
    Yes,
    No,                                                    // it opens, but he gets nothing. The save isn't told: OpenChest() does that, or it is closed the next time
};
void AskBeforeChests(May (*may)(const char* chest));

// While Link() is true.
bool ChestOpened(const char* chest);
void OpenChest(const char* chest);                         // the game keeps it a few frames later. Nobody gets what is in it. `opened` isn't called

}  // namespace botw
