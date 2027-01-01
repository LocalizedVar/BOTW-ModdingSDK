#pragma once
// Taking over functions of the game.
//
//   inline base::Hook<bool(void* player)> ClimbHook;
//   inline bool OnClimb(void* player) { return Allowed() && ClimbHook.original(player); }
//   ...
//   ClimbHook.Set(game::Player_canStartClimb, OnClimb);
//
// Set them in ModMain(), before the game runs. Only the first instruction of the function is replaced, so it may be as short as that.
// There is room for 128 hooks and for 160 places (WatchPlace).
#include <cstdint>
#include "base/registers.hpp"
#include "game/number.hpp"

namespace base {

namespace detail {
// original: where to call the function as it was. False (and logged) if it can't be done.
bool Redirect(uint32_t offset, void* to, void*& original);
bool ReplaceSlot(uint32_t offset, void* to);
bool Refuse(uint32_t offset);                              // logs and counts it, false
}  // namespace detail

template <class Signature> class Hook;

template <class R, class... A>
class Hook<R(A...)> {
public:
    using Function = R (*)(A...);
    // Nothing to do where this version has no such function: the feature then has another way.
    bool Set(uint32_t offset, Function ours) {
        if (!game::Has(offset)) return false;
        // Set before: a second time `original` would lead back to ours, without end. Another place needs a Hook of its own.
        if (original) return (ours == m_Ours && offset == m_At) || detail::Refuse(offset);
        void* o = nullptr;
        const bool ok = detail::Redirect(offset, reinterpret_cast<void*>(ours), o);
        original = reinterpret_cast<Function>(o);
        if (ok) {
            m_Ours = ours;
            m_At = offset;
        }
        return ok;
    }
    Function original = nullptr;               // null until the hook is set

private:
    Function m_Ours = nullptr;
    uint32_t m_At = 0;
};

// Makes the game call `ours` for a function it imports from the SDK. `slot` is where
// `main` keeps that function's address.
template <class R, class... A>
bool ReplaceImport(uint32_t slot, R (*ours)(A...)) { return game::Has(slot) && detail::ReplaceSlot(slot, reinterpret_cast<void*>(ours)); }

// Stops at one instruction inside a function, for what the compiler has built into others.
//
//   inline void OnCount(base::Registers& r) { r.w(0, 7); }
//   ...
//   base::WatchPlace(game::place_goodsCounted, OnCount);
//
// Ours runs before that instruction, and may change every register but sp. One handler can serve many places: r.which. Asked for a second time with the
// same three it does nothing. False (and logged) where the instruction loads a vector from an address next to the code: it can't be moved from there.
bool WatchPlace(uint32_t offset, void (*ours)(Registers&), uint16_t which = 0);

unsigned HookCount();
unsigned HooksFailed();

}  // namespace base
