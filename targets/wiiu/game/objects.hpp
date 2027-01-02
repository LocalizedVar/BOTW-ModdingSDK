#pragma once
// How the game's objects are built by the Wii U's compiler (Green Hills), where the Switch's does it in another way.
#include <cstdint>
#include "base/cafe.hpp"


namespace game {

struct TextParts { const char* characters; const void* vtable; };          // sead::SafeString
inline constexpr uint32_t kTextAt = 0;                                     // of those: the characters
inline constexpr uint32_t kTableStart = 0;                                 // what an object points to is the table's address itself

// A place for base::Virtual(): which function of an object's table. The table's address comes behind the members of the first class that has virtual
// functions, so it is somewhere else in every family: at. An entry is 8 bytes, the function is the second half of it: function is 8 * n + 4.
consteval uint32_t InTable(uint32_t at, uint32_t function) { return at << 16 | function; }

// The system's lock in a sead::CriticalSection, at CriticalSection_mutex. It isn't the usual kind of the Wii U.
inline void Lock(uintptr_t mutex) { cafe::OSFastMutex_Lock(reinterpret_cast<void*>(mutex)); }
inline void Unlock(uintptr_t mutex) { cafe::OSFastMutex_Unlock(reinterpret_cast<void*>(mutex)); }

}  // namespace game
