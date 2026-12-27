#include "pad.hpp"
#include "game/addresses.hpp"
#include "game/layout.hpp"
#include "hook.hpp"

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

template <class T> T Get(const T& v) { return __atomic_load_n(&v, __ATOMIC_RELAXED); }
template <class T> void Put(T& v, T to) { __atomic_store_n(&v, to, __ATOMIC_RELAXED); }

uint64_t g_Buttons = 0, g_Left = 0, g_Right = 0;           // the sticks: x and y in one, so both are from the same poll
unsigned g_From = 0;                           // which controller they are of; 0 none
// For how many polls (the upper half) which buttons: in one, so that nobody sees the one without the other.
uint64_t g_HideAll = 0, g_Hide = 0, g_Press = 0;
#if MOD_DEV
uint64_t g_PretendButtons = 0, g_PretendLeft = 0, g_PretendRight = 0;
#endif

constexpr uint64_t kOnePoll = uint64_t{1} << 32;
uint64_t For(unsigned polls, uint64_t buttons) { return polls * kOnePoll | (buttons & (kOnePoll - 1)); }
uint64_t Take(uint64_t& of) {                  // the buttons, for one poll less; none when it is over
    uint64_t v = Get(of);
    while (v >= kOnePoll && !__atomic_compare_exchange_n(&of, &v, v - kOnePoll, true, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
    return v >= kOnePoll ? v & (kOnePoll - 1) : 0;
}
uint64_t Pack(int32_t x, int32_t y) { return static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32 | static_cast<uint32_t>(y); }
void Unpack(uint64_t stick, int32_t& x, int32_t& y) {
    x = static_cast<int32_t>(stick >> 32);
    y = static_cast<int32_t>(stick);
}
void Read(const uint64_t& stick, float& x, float& y) {
    int32_t ix, iy;
    Unpack(Get(stick), ix, iy);
    x = static_cast<float>(ix) / 32767.0f;
    y = static_cast<float>(iy) / 32767.0f;
}

// The game asks for each style of controller by itself. One that isn't there says nothing about the others.
template <class T> constexpr unsigned kStyle = 0;
template <> constexpr unsigned kStyle<nn::hid::NpadHandheldState> = 1;
template <> constexpr unsigned kStyle<nn::hid::NpadJoyDualState> = 2;
template <> constexpr unsigned kStyle<nn::hid::NpadFullKeyState> = 3;

void Pass(State* states, int count, uint32_t id, unsigned style) {
    constexpr uint32_t kFirstPlayer = 0, kHandheld = 0x20, kConnected = 1;
    if (count <= 0 || (id != kFirstPlayer && id != kHandheld)) return;
    const unsigned from = id << 2 | style;
    if (!(states[0].attributes & kConnected)) {
        if (Get(g_From) != from) return;
        Put(g_From, 0u);                                   // it is gone, and nothing on it is held any more
        Put(g_Buttons, uint64_t{0});
        Put(g_Left, uint64_t{0});
        Put(g_Right, uint64_t{0});
        return;
    }
    Put(g_From, from);
#if MOD_DEV
    const uint64_t pretendLeft = Get(g_PretendLeft), pretendRight = Get(g_PretendRight);
    for (int i = 0; i < count; ++i) {
        states[i].buttons |= Get(g_PretendButtons);
        if (pretendLeft) Unpack(pretendLeft, states[i].leftX, states[i].leftY);
        if (pretendRight) Unpack(pretendRight, states[i].rightX, states[i].rightY);
    }
#endif
    Put(g_Buttons, states[0].buttons);
    Put(g_Left, Pack(states[0].leftX, states[0].leftY));
    Put(g_Right, Pack(states[0].rightX, states[0].rightY));

    const uint64_t all = Take(g_HideAll), hide = Take(g_Hide), press = Take(g_Press);
    for (int i = 0; i < count; ++i) {
        State& s = states[i];
        if (all) { s.buttons = 0; s.leftX = s.leftY = s.rightX = s.rightY = 0; }
        s.buttons = (s.buttons & ~hide) | press;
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

bool Held(Button b) { return Get(g_Buttons) & Mask(b); }
void LeftStick(float& x, float& y) { Read(g_Left, x, y); }
void RightStick(float& x, float& y) { Read(g_Right, x, y); }

void HideAll(unsigned polls) { Put(g_HideAll, For(polls, 1)); }
void Hide(uint64_t buttons, unsigned polls) { Put(g_Hide, For(polls, buttons)); }
void Press(uint64_t buttons, unsigned polls) { Put(g_Press, For(polls, buttons)); }
void StopPressing() { Put(g_Press, uint64_t{0}); }

#if MOD_DEV
void Pretend(uint64_t buttons, const Sticks& s) {
    const auto pack = [](float x, float y) { return Pack(static_cast<int32_t>(x * 32767), static_cast<int32_t>(y * 32767)); };      // 0: not moved
    Put(g_PretendButtons, buttons);
    Put(g_PretendLeft, pack(s.leftX, s.leftY));
    Put(g_PretendRight, pack(s.rightX, s.rightY));
}
#endif

}  // namespace base::pad
