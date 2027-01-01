#pragma once
// Where the game's `main` is in memory. All addresses in game/addresses.hpp count from there.
#include <cstdint>
#include "game/layout.hpp"

namespace base {

inline uintptr_t g_Main = 0;               // set once at the start, never changed

// False if it is no version the mod was built for: game::g_Running says which it is.
bool FindGame();

#if WIIU_BUILD
// Many places of the Wii U's game aren't known yet. One of those is nothing but zeros, and as a function does nothing and returns 0; the log says so once.
uintptr_t MissingPlace();
uintptr_t MissingFunction();
inline uintptr_t At(uint32_t offset) { return game::Has(offset) ? g_Main + offset : MissingPlace(); }
inline uintptr_t FunctionAt(uint32_t offset) { return game::Has(offset) ? g_Main + offset : MissingFunction(); }
#else
inline uintptr_t At(uint32_t offset) { return g_Main + offset; }
inline uintptr_t FunctionAt(uint32_t offset) { return g_Main + offset; }
#endif

// Call<bool(int)>(offset)(5)
template <class Signature> inline Signature* Call(uint32_t offset) { return reinterpret_cast<Signature*>(FunctionAt(offset)); }

// Variable<T>(offset): something of the game's in `main` itself.
template <class T> inline T& Variable(uint32_t offset) { return *reinterpret_cast<T*>(At(offset)); }

// Virtual<void(uintptr_t)>(object, place)(object): a virtual function of one of the game's objects. The place is from game::InTable().
template <class Signature> inline Signature* Virtual(uintptr_t object, uint32_t place) {
#if WIIU_BUILD
    if (!game::Has(place)) return reinterpret_cast<Signature*>(MissingFunction());
#endif
    const uintptr_t table = *reinterpret_cast<const uintptr_t*>(object + (place >> 16));
    return *reinterpret_cast<Signature* const*>(table + (place & 0xffff));
}

// Slot<T>(game::slot_...): what the slot leads to. 1.6.0 has the thing itself where the others keep its address.
template <class T> inline T* Slot(uint32_t offset) { return game::Has(game::kSlotsAreDirect) ? &Variable<T>(offset) : Variable<T*>(offset); }

}  // namespace base
