#include "base/hook.hpp"
#include "base/pad.hpp"
#include "base/pad_state.hpp"
#include "cafe.hpp"
#include "calls.hpp"
#include "game/addresses.hpp"

// The GamePad (VPADRead) and the Pro Controller (KPADReadEx). Layouts: wut, vpad/input.h and padscore/kpad.h. Samples: newest first.
//
// The GamePad is always there, also while the player uses a Pro Controller. What is done on either counts: the two are put together.
namespace base::pad {
namespace {

struct Buttons { uint32_t held, pressed, released; };
struct Sticks2 { float leftX, leftY, rightX, rightY; };
struct Pair { Button ours; uint32_t its; };

constexpr Pair kGamePad[] = {
    {Button::A, 0x8000}, {Button::B, 0x4000}, {Button::X, 0x2000}, {Button::Y, 0x1000}, {Button::StickL, 0x40000}, {Button::StickR, 0x20000},
    {Button::L, 0x20}, {Button::R, 0x10}, {Button::ZL, 0x80}, {Button::ZR, 0x40}, {Button::Plus, 0x8}, {Button::Minus, 0x4},
    {Button::Left, 0x800}, {Button::Up, 0x200}, {Button::Right, 0x400}, {Button::Down, 0x100}};
constexpr Pair kPro[] = {
    {Button::A, 0x10}, {Button::B, 0x40}, {Button::X, 0x8}, {Button::Y, 0x20}, {Button::StickL, 0x20000}, {Button::StickR, 0x10000},
    {Button::L, 0x2000}, {Button::R, 0x200}, {Button::ZL, 0x80}, {Button::ZR, 0x4}, {Button::Plus, 0x400}, {Button::Minus, 0x1000},
    {Button::Left, 0x2}, {Button::Up, 0x1}, {Button::Right, 0x8000}, {Button::Down, 0x4000}};
// The sticks also count as buttons, one for each direction. Hidden sticks must not be seen that way either.
constexpr uint32_t kGamePadSticks = 0x7F800000, kProSticks = 0x0FF00000;

constexpr uint32_t Known(const Pair (&table)[16]) { uint32_t all = 0; for (const Pair& p : table) all |= p.its; return all; }
uint64_t FromIts(const Pair (&table)[16], uint32_t its) { uint64_t v = 0; for (const Pair& p : table) if (its & p.its) v |= Mask(p.ours); return v; }
uint32_t ToIts(const Pair (&table)[16], uint64_t ours) { uint32_t v = 0; for (const Pair& p : table) if (ours & Mask(p.ours)) v |= p.its; return v; }

int32_t Whole(float v) { return static_cast<int32_t>((v < -1 ? -1 : v > 1 ? 1 : v) * 32767); }
float Part(int32_t v) { return static_cast<float>(v) / 32767.0f; }

enum Which { kIsGamePad, kIsPro };
uint32_t g_Last[2] = {};                                   // what the game saw as held last, for what is newly pressed and released now
bool g_ProThere = false;
detail::Seen g_OnGamePad{};
detail::Change g_Change{};                                 // of the last poll

detail::Seen Both(detail::Seen a, const detail::Seen& b) { // a stick of b counts where that of a isn't moved
    constexpr int32_t kStill = 4000;
    const auto still = [](int32_t x, int32_t y) { return x > -kStill && x < kStill && y > -kStill && y < kStill; };
    a.buttons |= b.buttons;
    if (still(a.leftX, a.leftY)) { a.leftX = b.leftX; a.leftY = b.leftY; }
    if (still(a.rightX, a.rightY)) { a.rightX = b.rightX; a.rightY = b.rightY; }
    return a;
}

void Pass(Which from, const Pair (&table)[16], uint32_t sticks, uint8_t* samples, unsigned size, int count, unsigned buttonsAt, unsigned sticksAt) {
    const auto buttons = [&](int i) -> Buttons& { return *reinterpret_cast<Buttons*>(samples + size * static_cast<unsigned>(i) + buttonsAt); };
    const auto stick = [&](int i) -> Sticks2& { return *reinterpret_cast<Sticks2*>(samples + size * static_cast<unsigned>(i) + sticksAt); };
    const auto seen = [&](int i) {
        const Sticks2& s = stick(i);
        return detail::Seen{FromIts(table, buttons(i).held), Whole(s.leftX), Whole(s.leftY), Whole(s.rightX), Whole(s.rightY)};
    };
    // With both there the Pro Controller's turn is the one that counts as a poll: the game asks for it after the GamePad.
    if (from == kIsGamePad) g_OnGamePad = seen(0);
    if (from == kIsPro || !g_ProThere) g_Change = detail::Poll(1, from == kIsPro ? Both(seen(0), g_OnGamePad) : g_OnGamePad);
    for (int i = count; i-- > 0;) {                        // the oldest first: each is compared with the one before it
        Buttons& b = buttons(i);
        const detail::Seen was = seen(i);
        detail::Seen now = was;
        g_Change.To(now);
        const bool moved = now.leftX != was.leftX || now.leftY != was.leftY || now.rightX != was.rightX || now.rightY != was.rightY;
        uint32_t held = (b.held & ~Known(table)) | ToIts(table, now.buttons);
        if (moved) {
            stick(i) = {Part(now.leftX), Part(now.leftY), Part(now.rightX), Part(now.rightY)};
            held &= ~sticks;
        }
        b = {held, held & ~g_Last[from], g_Last[from] & ~held};
        g_Last[from] = held;
    }
}

int OnReadGamePad(int channel, void* to, uint32_t count, int* error) {
    const int got = cafe::VPADRead(channel, to, count, error);
    constexpr unsigned kSize = 0xac;
    if (channel == 0 && got > 0) Pass(kIsGamePad, kGamePad, kGamePadSticks, static_cast<uint8_t*>(to), kSize, got, 0, 0xc);
    return got;
}

int OnReadController(int channel, void* to, uint32_t count, int* error) {
    const int got = cafe::KPADReadEx(channel, to, count, error);
    constexpr unsigned kSize = 0xf0, kKindAt = 0x5c;
    constexpr uint8_t kProController = 31;
    constexpr int kNone = -2;
    if (channel != 0) return got;
    auto* const samples = static_cast<uint8_t*>(to);
    if (got > 0 && samples[kKindAt] == kProController) {
        g_ProThere = true;
        Pass(kIsPro, kPro, kProSticks, samples, kSize, got, 0x60, 0x6c);
    } else if (got <= 0 && error && *error == kNone) g_ProThere = false;
    return got;
}

}  // namespace

void Start() {
    static bool s_Done = false;
    if (s_Done) return;
    s_Done = true;
    ReplaceCall(game::call_ReadGamePad, OnReadGamePad);
    ReplaceCall(game::call_ReadController, OnReadController);
}

}  // namespace base::pad
