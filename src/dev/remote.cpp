#if MOD_DEV
#include "remote.hpp"
#include "base/files.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#include "botw/world.hpp"

namespace dev {
namespace {

float g_Warp[5] = {};                                      // its number (from 1), then the place, and where to look, in degrees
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
    for (int i = 0; i < 5; ++i) g_Warp[i] = v[2 + i];
}

void Warp() {
    static bool s_There = false;
    if (botw::Matrix at; !s_There && botw::Link(at)) { s_There = true; base::Log("Link is there: %f %f %f in %s", at.X(), at.Y(), at.Z(), botw::MapName()); }
    if (g_Warp[0] == 0 || g_Warp[0] == g_Done) return;
    if (botw::MoveLink(botw::Standing(g_Warp[1], g_Warp[2], g_Warp[3], g_Warp[4] * 0.01745329f))) {
        g_Done = g_Warp[0];
        base::Log("remote: Link moved to %f %f %f", g_Warp[1], g_Warp[2], g_Warp[3]);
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
