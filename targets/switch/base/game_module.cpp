#include "base/game_module.hpp"
#include "game/version.hpp"
#include "base/system.hpp"
#include "memory_map.hpp"

namespace base {
namespace {

// Which version's `main` starts at this block of code, null: none we know.
const game::Version* VersionAt(uintptr_t start) {
    for (const game::Version& v : game::kVersions) {
        const uintptr_t at = start + v.buildIdAt;
        if (Readable(at, sizeof(v.buildId)) == sizeof(v.buildId) &&
            __builtin_memcmp(reinterpret_cast<const void*>(at), v.buildId, sizeof(v.buildId)) == 0) return &v;
    }
    return nullptr;
}

}  // namespace

bool FindGame() {
    // Every module starts with a block of code. The game's modules lie close
    // together with ours, but walking all of the memory is quick, too.
    uintptr_t at = 0;
    for (;;) {
        const MemoryBlock b = QueryMemory(at);
        if (!b.size) return false;
        if (b.access & kExecute) {
            if (const game::Version* v = VersionAt(b.start)) {
                game::g_Running = v;
                if (!game::MadeFor(*v)) return false;
                game::g_Column = v->column;
                g_Main = b.start;
                return true;
            }
        }
        if (b.start + b.size <= at) return false;      // the end of the address space
        at = b.start + b.size;
    }
}

}  // namespace base
