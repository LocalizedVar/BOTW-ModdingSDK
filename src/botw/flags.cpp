#include "flags.hpp"
#include "proc.hpp"
#include "text.hpp"

namespace botw {
namespace {

// 1.6.0 has no function for a flag by name. What its callers do: ask the set the manager keeps, or both sets to write.
struct Manager {
    uintptr_t at = base::Variable<uintptr_t>(game::var_GdtManager);
    const uint8_t* how = at ? &Field<uint8_t>(at, game::GdtManager_how) : nullptr;
    bool Checked() const { return how[0]; }                // a flag may forbid reading or writing
    unsigned Sets() const { return how[1] ? 2 : 1; }
    bool Locked() const { return how[2] || (how[game::GdtManager_busy] & 4); }
    uintptr_t Set(unsigned n) const {
        const uintptr_t p = Field<uintptr_t>(at, game::GdtManager_sets + 8 * n);
        return p ? Field<uintptr_t>(p, 0) : 0;
    }
};

}  // namespace

bool GetFlag(const char* name) {
    const Text key(name);
    if (game::Has(game::getBoolByKey)) return base::Call<bool(const Text*, bool)>(game::getBoolByKey)(&key, false);
    const Manager m;
    const uintptr_t set = m.at ? m.Set(1) : 0;
    bool value = false;
    return set && base::Call<bool(uintptr_t, bool*, const Text*, bool)>(game::TriggerParam_getBool)(set, &value, &key, m.Checked()) && value;
}

void SetFlag(const char* name, bool value) {
    const Text key(name);
    if (game::Has(game::setBoolByKey)) { base::Call<bool(bool, const Text*, bool)>(game::setBoolByKey)(value, &key, false); return; }
    const Manager m;
    if (!m.at || m.Locked()) return;
    for (unsigned n = 0; n < m.Sets(); ++n)
        if (const uintptr_t set = m.Set(n))
            base::Call<bool(uintptr_t, bool, const Text*, bool, bool)>(game::TriggerParam_setBool)(set, value, &key, m.Checked(), false);
}

int GetNumber(const char* name) {
    const Text key(name);
    if (game::Has(game::getS32ByKey)) return base::Call<int(const Text*, bool)>(game::getS32ByKey)(&key, false);
    const Manager m;
    const uintptr_t set = m.at ? m.Set(1) : 0;
    int value = 0;
    return set && base::Call<bool(uintptr_t, int*, const Text*, bool)>(game::TriggerParam_getS32)(set, &value, &key, m.Checked()) ? value : 0;
}

void SetNumber(const char* name, int value) {
    const Text key(name);
    if (game::Has(game::setS32ByKey)) { base::Call<bool(int, const Text*, bool)>(game::setS32ByKey)(value, &key, false); return; }
    const Manager m;
    if (!m.at || m.Locked()) return;
    for (unsigned n = 0; n < m.Sets(); ++n)
        if (const uintptr_t set = m.Set(n)) base::Call<bool(uintptr_t, int, const Text*, bool)>(game::TriggerParam_setS32)(set, value, &key, m.Checked());
}

}  // namespace botw
