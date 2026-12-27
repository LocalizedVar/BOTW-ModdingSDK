#if MOD_DEV
#include "remote.hpp"
#include <atomic>
#include "base/files.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#include "botw/world.hpp"

namespace dev {
namespace {

// Written where the picture is drawn, read where the actors are.
std::atomic<float> g_Place[4];                             // of a warp, and where to look, in degrees
std::atomic<float> g_Number{0};                            // which warp it is, from 1. Written last
float g_Done = 0;

// The buttons as a hexadecimal mask, the left stick from -100 to 100, a warp, then the right stick. What is left out is 0.
void Read(base::screen::Size) {
    static unsigned s_Pictures = 0;
    if (++s_Pictures % 2) return;
    if (s_Pictures == 240) base::Log("frame 240");
    // Eden keeps the end of its log to itself until there is more.
    if (s_Pictures % 10 == 0) base::Log("FILL %s", ".......................................................................................................");
    char text[96] = {};
    size_t n = 0;
    if (!base::ReadWhole("sd:/autopilot.txt", text, sizeof(text) - 1, n) || !n) return;
    const char* c = text;
    uint64_t mask = 0;
    for (;; ++c) {
        if (*c >= '0' && *c <= '9') mask = mask * 16 + static_cast<unsigned>(*c - '0');
        else if (*c >= 'a' && *c <= 'f') mask = mask * 16 + static_cast<unsigned>(*c - 'a' + 10);
        else break;
    }
    float v[9] = {};
    for (float& x : v) {
        while (*c == ' ') ++c;
        const bool minus = *c == '-';
        if (minus) ++c;
        while (*c >= '0' && *c <= '9') x = x * 10 + static_cast<float>(*c++ - '0');
        if (*c == '.') { ++c; for (float k = 0.1f; *c >= '0' && *c <= '9'; k *= 0.1f) x += k * static_cast<float>(*c++ - '0'); }
        if (minus) x = -x;
    }
    base::pad::Pretend(mask, {v[0] / 100, v[1] / 100, v[7] / 100, v[8] / 100});
    if (v[2] == g_Number) return;
    g_Number = 0;                                          // the place is being written
    for (int i = 0; i < 4; ++i) g_Place[i] = v[3 + i];
    g_Number = v[2];
}

void Warp() {
    static bool s_There = false;
    if (botw::Matrix at; !s_There && botw::Link(at)) { s_There = true; base::Log("Link is there: %f %f %f in %s", at.X(), at.Y(), at.Z(), botw::MapName()); }
    const float number = g_Number, x = g_Place[0], y = g_Place[1], z = g_Place[2], turn = g_Place[3];
    if (number == 0 || number == g_Done || number != g_Number) return;
    if (botw::MoveLink(botw::Standing(x, y, z, turn * 0.01745329f))) {
        g_Done = number;
        base::Log("remote: Link moved to %f %f %f", x, y, z);
    }
}

}  // namespace

void StartRemote() {
    base::pad::Start();
    base::screen::Start();
    base::screen::OnFrame(Read);
    botw::StartWorld();
    botw::OnFrame(Warp);
}

}  // namespace dev
#endif
