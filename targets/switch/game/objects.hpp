#pragma once
// How the game's objects are built by the Switch's compiler, where the Wii U's does it in another way.
#include <cstdint>

namespace nn::os {
struct MutexType;
void LockMutex(MutexType* mutex);
void UnlockMutex(MutexType* mutex);
}  // namespace nn::os

namespace game {

struct TextParts { const void* vtable; const char* characters; };          // sead::SafeString
inline constexpr uint32_t kTextAt = 8;                                     // of those: the characters
inline constexpr uint32_t kTableStart = 0x10;                              // the first function of a table of virtual functions, from the table's address

// A place for base::Virtual(): which function of an object's table. The table's address is the first thing in the object.
consteval uint32_t InTable(uint32_t function) { return function; }

// The system's lock in a sead::CriticalSection, at CriticalSection_mutex
inline void Lock(uintptr_t mutex) { nn::os::LockMutex(reinterpret_cast<nn::os::MutexType*>(mutex)); }
inline void Unlock(uintptr_t mutex) { nn::os::UnlockMutex(reinterpret_cast<nn::os::MutexType*>(mutex)); }

}  // namespace game
