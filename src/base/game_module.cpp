#include "game_module.hpp"
#include "game/version.hpp"
#include "system.hpp"

namespace base {
namespace {

using game::kBuildId, game::kBuildIdAt;

}  // namespace

bool FindGame() {
    // Every module starts with a block of code. The game's modules lie close
    // together with ours, but walking all of the memory is quick, too.
    uintptr_t at = 0;
    for (;;) {
        const MemoryBlock b = QueryMemory(at);
        if (!b.size) return false;
        if ((b.access & kExecute) && Readable(b.start + kBuildIdAt, sizeof(kBuildId)) == sizeof(kBuildId)) {
            bool same = true;
            for (unsigned i = 0; i < sizeof(kBuildId); ++i) same = same && reinterpret_cast<const uint8_t*>(b.start + kBuildIdAt)[i] == kBuildId[i];
            if (same) { g_Main = b.start; return true; }
        }
        if (b.start + b.size <= at) return false;      // the end of the address space
        at = b.start + b.size;
    }
}

}  // namespace base
