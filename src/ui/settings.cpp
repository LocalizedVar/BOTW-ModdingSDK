#include "settings.hpp"
#include "base/files.hpp"
#include "base/pad.hpp"
#include "game_font.hpp"

namespace ui {
namespace {
constexpr unsigned kMostText = 4096;
}  // namespace

void ReadSettings(Setting* settings, unsigned count, const char* text, size_t size) {
    for (size_t at = 0; at < size;) {
        const size_t line = at;
        while (at < size && text[at] != '\n') ++at;
        const size_t end = at++;
        for (unsigned i = 0; i < count; ++i) {
            const size_t n = Len(settings[i].key);
            if (line + n + 1 >= end || text[line + n] != '=') continue;
            bool same = true;
            for (size_t k = 0; k < n; ++k) same = same && text[line + k] == settings[i].key[k];
            const unsigned v = static_cast<unsigned>(text[line + n + 1] - '0');
            const bool whole = line + n + 2 == end || text[line + n + 2] == '\r' || text[line + n + 2] == ' ';
            if (same && whole && v < settings[i].count) settings[i].value = static_cast<uint8_t>(v);
        }
    }
}

unsigned WriteSettings(const Setting* settings, unsigned count, char* to, unsigned room) {
    unsigned n = 0;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned key = Len(settings[i].key);
        if (n + key + 3 >= room) return 0;
        for (unsigned k = 0; k < key; ++k) to[n++] = settings[i].key[k];
        to[n++] = '=';
        to[n++] = static_cast<char>('0' + settings[i].Get());
        to[n++] = '\n';
    }
    to[n] = 0;
    return n;
}

void SettingsPage::Change(int by) {
    Setting& s = m_Settings[m_Row];
    s.value = static_cast<uint8_t>((static_cast<int>(s.Get()) + by + s.count) % s.count);
    Play(Sfx::Decide);
    static char s_Text[kMostText];
    const unsigned n = WriteSettings(m_Settings, static_cast<unsigned>(m_Count), s_Text, sizeof(s_Text));
    Str<128> folder;
    unsigned slash = 0;
    for (unsigned i = 0; m_File[i]; ++i) if (m_File[i] == '/') slash = i;
    for (unsigned i = 0; i < slash; ++i) folder.Ch(m_File[i]);
    base::MakeFolder(folder.s);
    if (!n || !base::WriteWhole(m_File, s_Text, n)) Note("This couldn't be saved", true);
}

void SettingsPage::Tick(Canvas& c) {
    using base::pad::Button;
    if (!m_Read) {
        if (!base::FilesReady()) return;
        m_Read = true;
        static char s_Text[kMostText];
        size_t size = 0;
        if (base::ReadWhole(m_File, s_Text, sizeof(s_Text), size)) ReadSettings(m_Settings, static_cast<unsigned>(m_Count), s_Text, size);
    }
    const bool both = base::pad::Held(Button::Down) && base::pad::Held(Button::A), pressed = both && !m_Held;
    m_Held = both;
    if (!m_Open) {
        if (!pressed) return;
        m_Open = true;
        ResetInput();
    }
    base::pad::HideAll(16);                                // a little longer than it is open: what closes it isn't for the game
    NextFrame();
    const Pad p = Edges(ReadPad(), false);
    MoveCursor(p, m_Row, m_Top, m_Count);
    if (p.a || p.right) Change(1);
    else if (p.left) Change(-1);
    if (p.b || p.plus || p.minus) { m_Open = false; Play(Sfx::Cancel); }
    if (const Sfx s = TakeSound(); s != Sfx::None) m_Heard = s;
    if (m_Open) Draw(c);
}

void SettingsPage::Draw(Canvas& c) {
    const Font& f = c.fonts->body;
    const float x = Half() ? 90 : 260, w = Half() ? 680 : 760, top = 130;
    const int rows = m_Count < kVisible ? m_Count : kVisible;
    const float h = 28 + kRowH * static_cast<float>(rows);
    c.RectV(0, 0, 1280, 720, {0.03f, 0.06f, 0.08f, 0.86f}, {0.01f, 0.02f, 0.03f, 0.90f});
    c.Text(c.fonts->title, 640, 30, 54, m_Title, Pal::kText, Align::Center);
    c.Rule(240, 98, 800, Pal::kLine);
    c.Diamond(640, 99, 6, Pal::kGold);
    Panel(c, x, top, w, h);
    for (int i = 0; i < rows; ++i) {
        const int r = m_Top + i;
        const Setting& s = m_Settings[r];
        const float y = top + 14 + kRowH * static_cast<float>(i);
        const bool on = r == m_Row;
        Row(c, x + 26, y, w - 52, on, true);
        const unsigned v = s.Get();
        const float words = c.Width(f, s.choices[v], 26);
        c.TextFit(f, x + 44, y + 6, 26, w - 110 - words, s.name, on ? Pal::kSelect : Pal::kText);
        c.Text(f, x + w - 44, y + 6, 26, s.choices[v], v ? Pal::kGold : Pal::kOff, Align::Right);
    }
    if (m_Count > kVisible) {
        const float all = kRowH * kVisible, part = all / static_cast<float>(m_Count);
        c.Rect(x + w - 12, top + 14, 3, all, {1, 1, 1, 0.12f});
        c.Rect(x + w - 12, top + 14 + part * static_cast<float>(m_Top), 3, part * kVisible, Alpha(Pal::kGold, 0.8f));
    }
    c.TextFit(f, x + w * 0.5f, top + h + 12, 21, w, m_Settings[m_Row].about, Pal::kDim, Align::Center);
    Beside(c);
    const H keys[] = {{Icon::A, "Change"}, {Icon::B, "Close"}};
    Footer(c, keys, 2);
}

}  // namespace ui
