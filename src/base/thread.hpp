#pragma once
// Work that must not hold up the game, such as waiting for the network, runs on a thread of its own.
//
// Start threads once the game runs (base::FilesReady()), not in ModMain(): the system library isn't set up before.
// A thread must not call functions of the game: hand its results to a hook that runs on the game's own thread.
#include <cstdint>

namespace base {

inline constexpr unsigned kMaxThreads = 2;                 // each keeps 128 KB for its stack
bool StartThread(void (*run)(void*), void* with, const char* name);
void Sleep(unsigned milliseconds);

}  // namespace base
