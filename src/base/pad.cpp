#include "pad.hpp"
#include "pad_state.hpp"

namespace base::pad {
namespace {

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

}  // namespace

namespace detail {

void Gone(unsigned from) {
    if (Get(g_From) != from) return;
    Put(g_From, 0u);                                       // nothing on it is held any more
    Put(g_Buttons, uint64_t{0});
    Put(g_Left, uint64_t{0});
    Put(g_Right, uint64_t{0});
}

Change Poll(unsigned from, Seen newest) {
    Change c{};
#if MOD_DEV
    c.pretend = Get(g_PretendButtons);
    c.pretendLeft = Get(g_PretendLeft);
    c.pretendRight = Get(g_PretendRight);
    c.Pretend(newest);
#endif
    Put(g_From, from);
    Put(g_Buttons, newest.buttons);
    Put(g_Left, Pack(newest.leftX, newest.leftY));
    Put(g_Right, Pack(newest.rightX, newest.rightY));
    c.all = Take(g_HideAll);
    c.hide = Take(g_Hide);
    c.press = Take(g_Press);
    return c;
}

void Change::Pretend(Seen& s) const {
    s.buttons |= pretend;
    if (pretendLeft) Unpack(pretendLeft, s.leftX, s.leftY);
    if (pretendRight) Unpack(pretendRight, s.rightX, s.rightY);
}
void Change::To(Seen& s) const {
    Pretend(s);
    if (all) s = {};
    s.buttons = (s.buttons & ~hide) | press;
}

}  // namespace detail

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
