#include "flags.hpp"
#include "proc.hpp"
#include "text.hpp"

namespace botw {
namespace {

// Reading asks the set the manager keeps, unchecked: the game's own function for a flag by name says no to every flag it calls unreadable for
// programs, such as "<quest>_Finish". For writing there is a function, but not in 1.6.0: what its callers do is ask one set, or both.
struct Manager {
    uintptr_t at = base::Variable<uintptr_t>(game::var_GdtManager);
    const uint8_t* how = at ? &Field<uint8_t>(at, game::GdtManager_how) : nullptr;
    bool Checked() const { return how[0]; }                // a flag may forbid reading or writing
    unsigned Sets() const { return how[1] ? 2 : 1; }
    bool Locked() const { return how[2] || (how[game::GdtManager_busy] & 4); }
    uintptr_t Set(unsigned n) const {
        const uintptr_t p = Field<uintptr_t>(at, game::GdtManager_sets + sizeof(uintptr_t) * n);
        return p ? Field<uintptr_t>(p, 0) : 0;
    }
};

uintptr_t ReadSet() {
    const Manager m;
    return m.at ? m.Set(1) : 0;
}

}  // namespace

unsigned FlagCount(bool numbers) {
    const uintptr_t set = ReadSet();
    const int n = set ? Field<int>(set, numbers ? game::TriggerParam_numbers : game::TriggerParam_bools) : 0;
    return n > 0 ? static_cast<unsigned>(n) : 0;
}
FlagNow FlagAt(bool numbers, unsigned i) {
    const uintptr_t list = Field<uintptr_t>(ReadSet(), numbers ? game::TriggerParam_numberList : game::TriggerParam_boolList);
    const uintptr_t flag = list ? Field<uintptr_t>(list, sizeof(uintptr_t) * i) : 0;
    if (!flag) return {};
    return {Method<uint32_t(uintptr_t)>(flag, game::Flag_getHash)(flag),
            numbers ? Method<int(uintptr_t)>(flag, game::Flag_getValue)(flag) : Method<bool(uintptr_t)>(flag, game::Flag_getValue)(flag)};
}

bool GetFlag(const char* name) {
    const Text key(name);
    const Manager m;
    const uintptr_t set = m.at ? m.Set(1) : 0;
    bool value = false;
    return set && base::Call<bool(uintptr_t, bool*, const Text*, bool)>(game::TriggerParam_getBool)(set, &value, &key, false) && value;
}

static bool SetFlag(const char* name, bool value, bool force) {
    const Text key(name);
    if (game::Has(game::setBoolByKey)) return base::Call<bool(bool, const Text*, bool)>(game::setBoolByKey)(value, &key, force);
    const Manager m;
    if (!m.at || m.Locked()) return false;
    const bool checked = m.Checked() && !force;
    bool ok = true;
    for (unsigned n = 0; n < m.Sets(); ++n) {
        const uintptr_t set = m.Set(n);
        ok = set && base::Call<bool(uintptr_t, bool, const Text*, bool, bool)>(game::TriggerParam_setBool)(set, value, &key, checked, false) && ok;
    }
    return ok;
}
bool SetFlag(const char* name, bool value) { return SetFlag(name, value, false); }
bool ForceFlag(const char* name, bool value) { return SetFlag(name, value, true); }

int GetNumber(const char* name) {
    const Text key(name);
    const Manager m;
    const uintptr_t set = m.at ? m.Set(1) : 0;
    int value = 0;
    return set && base::Call<bool(uintptr_t, int*, const Text*, bool)>(game::TriggerParam_getS32)(set, &value, &key, false) ? value : 0;
}

static bool SetNumber(const char* name, int value, bool force) {
    const Text key(name);
    if (game::Has(game::setS32ByKey)) return base::Call<bool(int, const Text*, bool)>(game::setS32ByKey)(value, &key, force);
    const Manager m;
    if (!m.at || m.Locked()) return false;
    const bool checked = m.Checked() && !force;
    bool ok = true;
    for (unsigned n = 0; n < m.Sets(); ++n) {
        const uintptr_t set = m.Set(n);
        ok = set && base::Call<bool(uintptr_t, int, const Text*, bool)>(game::TriggerParam_setS32)(set, value, &key, checked) && ok;
    }
    return ok;
}
bool SetNumber(const char* name, int value) { return SetNumber(name, value, false); }
bool ForceNumber(const char* name, int value) { return SetNumber(name, value, true); }

}  // namespace botw
