#pragma once
// How the game keeps hold of an actor: a handle while it is being made, a link afterwards. 1.6.0 has no functions of its own for most of it.
#include <cstdint>
#include "base/game_module.hpp"
#include "game/addresses.hpp"
#include "game/layout.hpp"

namespace botw {

template <class T> T& Field(uintptr_t object, uint32_t at) { return *reinterpret_cast<T*>(object + at); }
// A function from an object's table.
template <class S> S* Method(uintptr_t object, uint32_t at) { return reinterpret_cast<S*>(Field<uintptr_t>(Field<uintptr_t>(object, 0), at)); }

struct ProcHandle {                                        // act::BaseProcHandle
    uintptr_t unit = 0;
    bool failed = false;

    bool HasFailed() const {
        if (failed || !unit) return failed;
        const int status = Field<int>(unit, game::BaseProcUnit_status);
        return status == 3 || status == 5 || Field<int>(unit, game::BaseProcUnit_wrong) == 1;
    }
    bool Ready() const { return unit && Field<int>(unit, game::BaseProcUnit_status) == game::kUnitReady; }
    void Delete() {                                        // with what it was making
        if (game::Has(game::BaseProcHandle_deleteProc)) { base::Call<void(ProcHandle*)>(game::BaseProcHandle_deleteProc)(this); return; }
        if (unit) base::Call<void(uintptr_t, ProcHandle*)>(game::BaseProcUnit_deleteProc)(unit, this);
        *this = {};
    }
};

struct ProcLink {                                          // act::BaseProcLink
    uintptr_t data = 0;
    int32_t id = -1;
    bool counted = false;

    // The actor in whatever state, 0 if it is gone or going.
    uintptr_t Actor() const {
        if (!data || id == -1 || Field<int32_t>(data, game::BaseProcLinkData_id) != id) return 0;
        const uintptr_t actor = Field<uintptr_t>(data, game::BaseProcLinkData_proc);
        return actor && (counted || Field<uint8_t>(actor, game::BaseProc_state) != game::kStateGoing) ? actor : 0;
    }
    void Reset() {
        if (counted && data) __atomic_fetch_sub(&Field<int32_t>(data, game::BaseProcLinkData_count), 1, __ATOMIC_RELAXED);
        counted = false;
        id = -1;
    }
};

inline void DeleteLater(uintptr_t actor) {
    constexpr int kReleased = 2;                           // the reason: whoever had it made doesn't need it any more
    base::Call<bool(uintptr_t, int)>(game::BaseProc_deleteLater)(actor, kReleased);
}

}  // namespace botw
