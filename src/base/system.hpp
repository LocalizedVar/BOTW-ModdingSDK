#pragma once
// The few things this needs of the console's system, and small helpers on top of them.
#include <cstddef>
#include <cstdint>

namespace base {

void DebugText(const char* text, size_t length);
uint64_t Ticks();                                          // 19.2 million a second, never goes back
inline constexpr uint64_t kTicksPerSecond = 19200000;

// How many bytes from this address on can be read, at most `most`.
size_t Readable(uintptr_t at, size_t most);

// Writes to memory the program itself may only read or execute: its code and
// its import tables. The code cache is brought up to date.
bool WriteProtected(uintptr_t at, const void* from, size_t size);

}  // namespace base
