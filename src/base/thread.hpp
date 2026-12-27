#pragma once
// Work that must not hold up the game, such as waiting for the network, runs on a thread of its own.
//
// Start threads once the game runs (base::FilesReady()), not in ModMain(): the system library isn't set up before.
// A thread must not call functions of the game: hand its results to a hook that runs on the game's own thread.
#include <cstdint>

namespace base {

inline constexpr unsigned kMaxThreads = 2;                 // at the same time; each has 128 KB for its stack
// Once its function returns, another one may be started in its place.
bool StartThread(void (*run)(void*), void* with, const char* name);
// In a loop that waits, always at least 1: the game's threads go before a mod's, and with 0 the one it waits for never gets to run.
void Sleep(unsigned milliseconds);

}  // namespace base
