#pragma once
// What a mod wants to remember, kept with each save slot of the game: loading an older save brings back what the mod knew then, and a new game begins
// without it. It is a file of the mod's own beside the slot's, in the save itself. Without the mod the game doesn't care about it.
//
//   struct Mine { uint32_t deaths; } g_Mine;
//   uint32_t Put(uint8_t* to, uint32_t) { memcpy(to, &g_Mine, sizeof(g_Mine)); return sizeof(g_Mine); }
//   void Got(botw::Kept how, uint32_t, const uint8_t* data, uint32_t size) {
//       g_Mine = {};
//       if (how == botw::Kept::Read && size == sizeof(g_Mine)) memcpy(&g_Mine, data, size);
//   }
//   ...
//   botw::KeepInSave({"my_mod.sav", 1, Put, Got});         // in ModMain()
//
// Both are called on the game's saving thread, while the game itself goes on: what they share with a function of OnFrame has to be safe for that.
#include "save_slot.hpp"

namespace botw {

struct SaveData {
    // Small letters, digits and _, and .sav at the end; at most 31, and none of the game's own names. Never change it, or players lose what is in it.
    const char* file;
    uint32_t format;                                       // raise it when the data means something else than before. `got` is told which one it is given
    uint32_t (*put)(uint8_t* to, uint32_t most);           // the game saves: returns how many bytes, up to kMostKept; 0: nothing to keep
    void (*got)(Kept how, uint32_t format, const uint8_t* data, uint32_t size);        // a save is loaded, or a new game begins (None)
    // Either of the two may be null.
};
void KeepInSave(const SaveData& data);                     // in ModMain(). Up to 8

// For who needs more than that: which slot the game is busy with, on its saving thread. New: a new game begins, there is no slot yet.
enum class SlotUse : uint8_t { New, Load, Save, Title };   // Title: the list of saves is shown
void OnSaveSlot(void (*f)(SlotUse use, unsigned slot));    // in ModMain()

}  // namespace botw
