#include "base/game_module.hpp"
#include <cstring>
#include "base/log.hpp"
#include "base/system.hpp"
#include "cafe.hpp"
#include "game/version.hpp"

namespace base {
namespace {

// The game keeps models and textures in two parts of its memory that always have the same size. Mods bring together what the game never has in one place;
// at 95% full the game helps itself with a blood moon. Cemu gives the game 128 MB more (rules.txt, by build_tools/wiiu.py), which goes to these two.
void MoreMemory() {
    struct Size { uint32_t at, was, is; };
    constexpr Size kSizes[] = {
        {0x02c5e660, 0x3D203B60, 0x3D204360},              // lis r9: all of the game's memory, 950 MB -> 1078
        {0x0340f3f4, 0x3C000940, 0x3C000D40},              // lis r0: for small files, 148 MB -> 212
        {0x0340f370, 0x3F5A0020, 0x3F5A0420},              // addis r26: for large ones, 271 MB -> 335
    };
    void* start = nullptr;
    uint32_t size = 0;
    cafe::OSGetMemBound(2, &start, &size);
    if (reinterpret_cast<uint32_t>(start) + size < 0x58000000) return Log("no additional memory for the game");
    // Another graphic pack may have changed them already.
    for (const Size& s : kSizes) if (*reinterpret_cast<const uint32_t*>(s.at) != s.was) return Log("another mod sets the sizes of the game's memory");
    for (const Size& s : kSizes) WriteProtected(s.at, &s.is, sizeof(s.is));
    Log("128 MB more memory for the game");
}

}  // namespace

// The addresses of this target count from 0, which g_Main is already.
bool FindGame() {
    game::g_Running = &game::kVersions[0];
    if (!game::MadeFor(*game::g_Running)) return false;
    MoreMemory();
    return true;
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
