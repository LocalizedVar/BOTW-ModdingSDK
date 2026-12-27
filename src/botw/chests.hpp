#pragma once
// Treasure chests: hearing when Link opens one, and opening one from afar.
// A chest is named by the flag its save file has for it: "MainField_TBox_Field_Stone_3063385243" (kind of map, actor, number on the map).
#include <cstdint>

namespace botw {

void StartChests(void (*opened)(const char* chest, const char* item));     // in ModMain(). Several can listen, on one of the game's threads: be quick

// Asked every frame from when Link has touched a chest until the answer isn't Wait. In ModMain(). Of several one No is enough.
enum class May : uint32_t {
    Wait,                                                  // the chest and Link stand still meanwhile
    Yes,
    // It opens, but he gets nothing. The save isn't told: OpenChest() does that, or it is closed the next time.
    No,
};
void AskBeforeChests(May (*may)(const char* chest));        // it takes StartChests(), too

// While Link() is true.
bool ChestOpened(const char* chest);
// The game keeps it a few frames later. Nobody gets what is in it. `opened` isn't called.
// False: there is no such chest, or the game doesn't let anybody change the save just now; try again later.
bool OpenChest(const char* chest);

}  // namespace botw
