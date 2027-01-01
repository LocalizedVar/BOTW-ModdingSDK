#include "base/game_module.hpp"
#include <cstring>
#include "base/log.hpp"
#include "game/version.hpp"

namespace base {

// The addresses of this target count from 0, which g_Main is already.
bool FindGame() {
    game::g_Running = &game::kVersions[0];
    return game::MadeFor(*game::g_Running);
}

// ---- places nobody has looked for yet ----

namespace {

alignas(16) uint8_t g_Zeros[0x1000];                       // enough for every table the mods read
uint32_t Nothing() { return 0; }
void Say(uintptr_t from, const char* what) {
    static uintptr_t s_Said[64];
    static unsigned s_Count = 0;
    for (unsigned i = 0; i < s_Count; ++i) if (s_Said[i] == from) return;
    if (s_Count == sizeof(s_Said) / sizeof(s_Said[0])) return;
    s_Said[s_Count++] = from;
    Log("a %s of the game that isn't known yet, asked for at %x", what, static_cast<unsigned>(from));
}

}  // namespace

__attribute__((noinline)) uintptr_t MissingPlace() {
    Say(reinterpret_cast<uintptr_t>(__builtin_return_address(0)), "place");
    memset(g_Zeros, 0, sizeof(g_Zeros));                   // in case one wrote there
    return reinterpret_cast<uintptr_t>(g_Zeros);
}
__attribute__((noinline)) uintptr_t MissingFunction() {
    Say(reinterpret_cast<uintptr_t>(__builtin_return_address(0)), "function");
    return reinterpret_cast<uintptr_t>(Nothing);
}

}  // namespace base
