#pragma once
// The version of the game this target knows: 1.5.0, the last one (V208). It is the same program in every region.
// Cemu only puts a mod into the program with this checksum (build_tools/wiiu.py), so there is nothing to find out at the start.
#include "number.hpp"

namespace game {

struct Version {
    const char* name;
    Column column;
};

inline constexpr Version kVersions[] = {{"1.5.0", k150}};

inline const Version* g_Running = nullptr;     // null: none of these. Set by base::FindGame()

// Whether the mod was built for a version (sdk.build(versions=...)): it may have numbers of its own that hold for some only.
constexpr bool IsIn(const char* list, const Version& version) {       // "1.9.0 1.8.2"
    while (*list) {
        const char* name = version.name;
        while (*name && *name == *list) { ++name; ++list; }
        if (!*name && (!*list || *list == ' ')) return version.column != kNoColumn;
        while (*list && *list++ != ' ') {}
    }
    return false;
}
constexpr bool MadeFor(const Version& version) { return IsIn(MOD_VERSIONS, version); }
inline bool RunsOneOf(const char* list) { return g_Running && IsIn(list, *g_Running); }

}  // namespace game
