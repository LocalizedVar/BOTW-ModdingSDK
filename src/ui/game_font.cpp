#include "game_font.hpp"
#include "base/files.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"

namespace ui {
namespace { Fonts g_Fonts; bool g_Tried = false, g_There = false; }

bool LoadFont() {
    if (g_Tried || !base::GameFilesReady()) return g_There;
    g_Tried = true;
    constexpr uint32_t kFileMax = 1u << 20, kArcMax = 5u << 20;
    static_assert(base::screen::kScratchSize >= kFileMax + kArcMax + kAtlasW * kAtlasH * 4);
    static_assert(base::screen::kTextureWidth == kAtlasW && base::screen::kTextureHeight == kAtlasH);
    uint8_t* mem = base::screen::Scratch();
    size_t n = 0;
    bool ok = false;
    for (const char* f : {"content:/Font/Font_US.sbfarc", "content:/Font/Font_EU.sbfarc"})
        if (!ok) ok = base::ReadWhole(f, mem, kFileMax, n) && n > 16 && n < kFileMax;
    uint8_t* atlas = mem + kFileMax + kArcMax;
    BuildAtlas(g_Fonts, atlas, mem, ok ? static_cast<uint32_t>(n) : 0, mem + kFileMax, kArcMax);
    g_There = base::screen::SetTexture(atlas);
    base::Log("font %s, icons %u, texture %s", g_Fonts.fromGame ? "from the game" : "BUILT-IN", g_Fonts.icons ? 1u : 0u, g_There ? "ready" : "FAILED");
    return g_There;
}

const Fonts* GameFont() { return g_There ? &g_Fonts : nullptr; }

Pad ReadPad() {
    using base::pad::Button;
    float x, y;
    base::pad::LeftStick(x, y);
    const auto b = [](Button k) { return base::pad::Held(k); };
    Pad p{};
    p.up = b(Button::Up) || y > 0.6f; p.down = b(Button::Down) || y < -0.6f;
    p.left = b(Button::Left) || x < -0.6f; p.right = b(Button::Right) || x > 0.6f;
    p.a = b(Button::A); p.b = b(Button::B); p.x = b(Button::X); p.y = b(Button::Y);
    p.l = b(Button::L) || b(Button::ZL); p.r = b(Button::R) || b(Button::ZR);
    p.plus = b(Button::Plus); p.minus = b(Button::Minus);
    return p;
}

}  // namespace ui
