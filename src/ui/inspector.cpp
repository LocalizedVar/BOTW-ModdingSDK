#include "inspector.hpp"
#include "base/files.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "botw/actors.hpp"
#include "botw/flags.hpp"
#include "botw/link.hpp"
#include "text_util.hpp"

namespace ui {
namespace {

constexpr const char* kNames = "sd:/flag names.bin";
alignas(4) uint8_t g_Names[2400 * 1024];

constexpr Color kText{1, 1, 1, 0.95f}, kDim{0.72f, 0.75f, 0.78f, 0.9f}, kGold{0.93f, 0.80f, 0.47f, 1}, kNew{0.55f, 0.95f, 0.70f, 1};
constexpr float kSize = 17, kLine = 20;

Str<16> Metres(float m) {
    Str<16> s;
    const int tenths = static_cast<int>(m * 10 + 0.5f);
    return s.Num(tenths / 10).Ch('.').Num(tenths % 10).Add(" m");
}

}  // namespace

void Inspector::LookAround() {
    const uintptr_t link = botw::LinkActor();
    m_Mine.count = m_Mine.all = 0;
    constexpr float kFar = 200.0f * 200.0f, kWorn = 0.01f;                      // nearer is what he wears
    if (!link) return;
    const botw::Matrix at = botw::PlaceOf(link);
    struct Near { uintptr_t actor; const char* name; float squared; unsigned same; } near[kMost];
    unsigned n = 0;
    const auto distance = [&](uintptr_t a) {
        const botw::Matrix& p = botw::PlaceOf(a);
        const float x = p.X() - at.X(), y = p.Y() - at.Y(), z = p.Z() - at.Z();
        return x * x + y * y + z * z;
    };
    botw::EachActor([&](uintptr_t a) {
        if (a == link) return;
        ++m_Mine.all;
        const float d = distance(a);
        if (!(d < kFar) || d < kWorn) return;
        const char* const name = botw::NameOf(a);
        unsigned i = 0;
        while (i < n && !Eq(near[i].name, name)) ++i;
        if (i < n) {
            if (near[i].squared <= d) return;
        } else if (n < kMost) ++n;
        else if (near[i = n - 1].squared <= d) return;
        for (; i && near[i - 1].squared > d; --i) near[i] = near[i - 1];
        near[i] = {a, name, d, 0};
    });
    botw::EachActor([&](uintptr_t a) {                     // only now it is known which names are shown
        const float d = distance(a);
        if (a == link || !(d < kFar) || d < kWorn) return;
        const char* const name = botw::NameOf(a);
        for (unsigned i = 0; i < n; ++i) if (Eq(near[i].name, name)) { ++near[i].same; return; }
    });
    m_Mine.count = n;
    for (unsigned i = 0; i < n; ++i) {
        Actor& to = m_Mine.actors[i];
        const uintptr_t a = near[i].actor;
        const char* const name = near[i].name;
        unsigned k = 0;
        for (; name[k] && k < sizeof(to.name) - 1; ++k) to.name[k] = name[k];
        to.name[k] = 0;
        const int* life = botw::LifeOf(a);
        to.life = life ? *life : -1;
        to.same = near[i].same;
        const botw::Matrix& p = botw::PlaceOf(a);
        float far = 0;
        to.seen = botw::InPicture(p.X(), p.Y() + 0.5f, p.Z(), to.across, to.up, far);
        float root = near[i].squared > 1 ? near[i].squared : 1;                    // no maths library is linked
        for (int step = 0; step < 12; ++step) root = 0.5f * (root + near[i].squared / root);
        to.metres = root;
    }
}

void Inspector::Look() {
    using base::pad::Button;
    const bool held = base::pad::Held(Button::Down) && base::pad::Held(Button::Y);
    if (held && !m_Held) {
        m_On = !m_On;
        base::pad::Hide(base::pad::Mask(Button::Y), 10);   // or he strikes
    }
    m_Held = held;
    ++m_Frame;
    if (!botw::LinkActor()) return;
    // Also while it isn't shown: what has changed just before is what one wants to see then.
    m_Flags.Step(botw::FlagCount(false), botw::FlagCount(true), m_Frame, 2000, [](bool number, unsigned i) { return botw::FlagAt(number, i); });
    if (!m_On || m_Frame % 3) return;
    LookAround();
    m_Mine.changeCount = m_Flags.Count();
    for (unsigned i = 0; i < m_Mine.changeCount; ++i) m_Mine.changes[i] = m_Flags.At(i);
    m_Mine.frame = m_Frame;
    if (m_Busy.test_and_set(std::memory_order_acquire)) return;
    m_Shared = m_Mine;
    m_Busy.clear(std::memory_order_release);
}

void Inspector::Draw(Canvas& c) {
    if (!m_On || !c.fonts) return;
    if (!m_NamesRead && base::FilesReady() && !(m_ReadAgain++ % 300)) {
        size_t size = 0;
        m_NamesRead = base::ReadWhole(kNames, g_Names, sizeof(g_Names), size) || base::IsMissing(kNames);
        m_NamesSize = static_cast<uint32_t>(size);
        base::Log("inspector: %u bytes of flag names", m_NamesSize);
    }
    if (!m_Busy.test_and_set(std::memory_order_acquire)) {
        m_Shown = m_Shared;
        m_Busy.clear(std::memory_order_release);
    }
    const Shot& s = m_Shown;
    const Font& f = c.fonts->body;
    for (unsigned i = 0; i < s.count; ++i) {               // names where things are
        const Actor& a = s.actors[i];
        if (!a.seen || a.metres > 40 || a.across < -1 || a.across > 1 || a.up < -1 || a.up > 1) continue;
        c.Text(f, 640 + 640 * a.across, 360 - 360 * a.up, 15, a.name, kGold, Align::Center);
    }

    constexpr float kLeft = 836, kRight = 1262, kTop = 70;
    const float lines = static_cast<float>(s.count + s.changeCount + 2);
    c.Rect(kLeft - 12, kTop - 8, kRight - kLeft + 24, lines * kLine + 30, {0, 0, 0, 0.62f});
    float y = kTop;
    Str<64> head;
    c.Text(f, kLeft, y, kSize, head.Num(s.all).Add(" things are awake, the nearest").s, kGold);
    y += kLine;
    for (unsigned i = 0; i < s.count; ++i, y += kLine) {
        const Actor& a = s.actors[i];
        const float end = c.Text(f, kLeft, y, kSize, a.name, kText);
        Str<48> right, same;
        if (a.same > 1) c.Text(f, end + 8, y, kSize, same.Ch('x').Num(a.same).s, kDim);
        if (a.life >= 0) right.Add("life ").Num(a.life).Add("   ");
        c.Text(f, kRight, y, kSize, right.Add(Metres(a.metres).s).s, kDim, Align::Right);
    }
    y += 12;
    c.Text(f, kLeft, y, kSize, s.changeCount ? "Flags that changed" : "No flag has changed yet", kGold);
    y += kLine;
    for (unsigned i = 0; i < s.changeCount; ++i, y += kLine) {
        const auto& change = s.changes[i];
        Str<64> name;
        if (const char* known = botw::FlagName(g_Names, m_NamesSize, change.name)) name.Add(known);
        else { name.Ch('#'); for (int k = 28; k >= 0; k -= 4) name.Ch("0123456789abcdef"[change.name >> k & 15]); }
        Str<48> right;
        if (change.number) right.Num(change.value); else right.Add(change.value ? "yes" : "no");
        if (change.times > 1) right.Add("  x").Num(change.times);
        c.Text(f, kLeft, y, kSize, name.s, s.frame - change.when < 150 ? kNew : kText);
        c.Text(f, kRight, y, kSize, right.s, kDim, Align::Right);
    }
}

}  // namespace ui
