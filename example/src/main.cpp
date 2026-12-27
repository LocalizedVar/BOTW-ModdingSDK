// A small mod to begin with. Copy the folder and change it.
//
//   D-Pad down and A    its settings
//   D-Pad down and X    puts a star on the map where Link stands
//   D-Pad down and B    takes him back there
//
// Two threads matter. The game's own: everything of botw/ belongs there, in a function given to botw::OnFrame. The one that draws: ui/ and
// base::screen, in a function given to base::screen::OnFrame. What both use is a std::atomic.
#include "base/files.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#include "base/system.hpp"
#include "botw/clock.hpp"
#include "botw/link.hpp"
#include "botw/map.hpp"
#include "botw/sound.hpp"
#include "botw/world.hpp"
#include "ui/game_font.hpp"
#include "ui/settings.hpp"

namespace {

using base::pad::Button;

// ---- settings ----

enum { kHeal, kClock };
constexpr const char* kSpeeds[] = {"Off", "Slowly", "Fast"};
ui::Setting g_Settings[] = {
    {"hearts_come_back", "Hearts come back", "A quarter of a heart every ten seconds, or every second.", kSpeeds, 3},
    {"clock_stands", "The clock stands still", "The sun stays where it is.", ui::kOffOn, 2},
};
ui::SettingsPage g_Page{"Example", "sd:/Example/settings.txt", g_Settings};

// ---- on the thread that draws ----

ui::Canvas g_Canvas;
void OnPicture(base::screen::Size) {
    if (!ui::LoadFont()) return;                           // the letters are the game's: they are there a moment after the start
    g_Canvas.Begin(ui::GameFont());
    g_Page.Tick(g_Canvas);
    base::screen::Draw(g_Canvas.Data(), g_Canvas.Count());
}

// ---- on the game's thread ----

void Heal() {
    static uint64_t s_Next = 0;
    const uint64_t now = base::Ticks();
    if (!g_Settings[kHeal].Get() || now < s_Next) return;
    s_Next = now + (g_Settings[kHeal].Get() == 1 ? 10 : 1) * base::kTicksPerSecond;
    if (botw::Hearts() && botw::Hearts() < botw::MostHearts()) botw::SetHearts(botw::Hearts() + 1);
}

float g_Hour = -1;                                         // where the clock stands, or -1
void HoldClock() {
    if (!g_Settings[kClock].Get()) { g_Hour = -1; return; }
    if (g_Hour < 0) g_Hour = botw::Hour();
    botw::SetHour(g_Hour);
}

void Star(const botw::Matrix& link) {
    static bool s_Held = false, s_There = false;
    static botw::Matrix s_At;
    const bool down = base::pad::Held(Button::Down), put = down && base::pad::Held(Button::X), back = down && base::pad::Held(Button::B);
    const bool pressed = (put || back) && !s_Held;
    s_Held = put || back;
    if (!pressed || g_Page.IsOpen()) return;
    base::pad::Hide(base::pad::Mask(Button::X) | base::pad::Mask(Button::B), 10);      // or he jumps
    if (put) {
        s_At = link;
        s_There = true;
        botw::PutStamp(botw::Stamp::Star, link.X(), link.Y(), link.Z());
    } else if (!s_There || !botw::Warp(s_At.X(), s_At.Y() + 0.5f, s_At.Z())) return;
    botw::PlaySound("TitleCursorDecide");
}

void OnFrame() {
    botw::PlaySound(g_Page.NextSound());
    botw::Matrix link;
    if (!botw::Link(link)) {                               // the title, or a loading screen: another save has another hour
        g_Hour = -1;
        return;
    }
    Heal();
    HoldClock();
    Star(link);
}

}  // namespace

// Runs before the game does. Here only: hooks and Start functions. Nothing of the game is there yet.
void ModMain() {
    base::StartFiles();
    base::pad::Start();
    base::screen::Start();
    base::screen::OnFrame(OnPicture);
    botw::StartWorld();
    botw::StartClock();
    botw::StartMap();
    botw::OnFrame(OnFrame);
    base::Log("started, %u hooks set, %u failed", base::HookCount(), base::HooksFailed());
}
