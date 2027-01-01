#pragma once
// Log("Chest %u holds %s", ...): one line in the debug output. On a PC build
// (the tests) it does nothing. format.hpp says what the text may have in it: not all that printf() knows.

namespace base {

#if SWITCH_BUILD || WIIU_BUILD
__attribute__((format(printf, 1, 2))) void Log(const char* format, ...);
#else
inline void Log(const char*, ...) {}
#endif

// Eden keeps the end of its log to itself until there is more. For tests: a long line that says nothing.
inline void LogFill() { Log("FILL %s", "......................................................................................................."); }

}  // namespace base
