#include "base/pad.hpp"
#include "base/hook.hpp"
#include "base/pad_state.hpp"
#include "game/addresses.hpp"
#include "game/layout.hpp"

// The SDK's functions behind the three replaced imports. States: newest first.
namespace nn::hid {
struct State {                                 // switchbrew.org, "HID services"; the same for all styles
    int64_t number;
    uint64_t buttons;
    int32_t leftX, leftY, rightX, rightY;
    uint32_t attributes, reserved;
};
static_assert(sizeof(State) == 0x28);              // the game keeps 16 of them in 0x280 bytes
struct NpadHandheldState : State {};
struct NpadJoyDualState : State {};
struct NpadFullKeyState : State {};
int GetNpadStates(NpadHandheldState* out, int count, const uint32_t& id);
int GetNpadStates(NpadJoyDualState* out, int count, const uint32_t& id);
int GetNpadStates(NpadFullKeyState* out, int count, const uint32_t& id);
}  // namespace nn::hid

namespace base::pad {
namespace {

using nn::hid::State;

// The game asks for each style of controller by itself.
template <class T> constexpr unsigned kStyle = 0;
template <> constexpr unsigned kStyle<nn::hid::NpadHandheldState> = 1;
template <> constexpr unsigned kStyle<nn::hid::NpadJoyDualState> = 2;
template <> constexpr unsigned kStyle<nn::hid::NpadFullKeyState> = 3;

detail::Seen SeenIn(const State& s) { return {s.buttons, s.leftX, s.leftY, s.rightX, s.rightY}; }      // its first 16 buttons are Button's
void Pass(State* states, int count, uint32_t id, unsigned style) {
    constexpr uint32_t kFirstPlayer = 0, kHandheld = 0x20, kConnected = 1;
    if (count <= 0 || (id != kFirstPlayer && id != kHandheld)) return;
    const unsigned from = id << 2 | style;
    if (!(states[0].attributes & kConnected)) return detail::Gone(from);
    const detail::Change change = detail::Poll(from, SeenIn(states[0]));
    for (int i = 0; i < count; ++i) {
        State& s = states[i];
        detail::Seen seen = SeenIn(s);
        change.To(seen);
        s.buttons = seen.buttons;
        s.leftX = seen.leftX; s.leftY = seen.leftY; s.rightX = seen.rightX; s.rightY = seen.rightY;
    }
}

template <class T>
int OnGetStates(T* out, int count, const uint32_t& id) {
    const int got = nn::hid::GetNpadStates(out, count, id);
    Pass(out, count, id, kStyle<T>);
    return got;
}

// Version 1.0.0's SDK asks for one state at a time.
template <class T>
void OnGetState(T* out, const uint32_t& id) {
    nn::hid::GetNpadStates(out, 1, id);
    Pass(out, 1, id, kStyle<T>);
}
template <class T>
void Replace(uint32_t slot) {
    if (game::Has(game::kManyPadStates)) ReplaceImport(slot, OnGetStates<T>);
    else ReplaceImport(slot, OnGetState<T>);
}

}  // namespace

void Start() {
    static bool s_Done = false;
    if (s_Done) return;
    s_Done = true;
    Replace<nn::hid::NpadHandheldState>(game::slot_GetNpadStates_handheld);
    Replace<nn::hid::NpadJoyDualState>(game::slot_GetNpadStates_joyDual);
    Replace<nn::hid::NpadFullKeyState>(game::slot_GetNpadStates_fullKey);
}

}  // namespace base::pad
