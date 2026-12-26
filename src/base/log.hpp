#pragma once
// Log("Chest %u holds %s", ...): one line in the debug output. On a PC build
// (the tests) it does nothing.

namespace base {

#if SWITCH_BUILD
__attribute__((format(printf, 1, 2))) void Log(const char* format, ...);
#else
inline void Log(const char*, ...) {}
#endif

}  // namespace base
