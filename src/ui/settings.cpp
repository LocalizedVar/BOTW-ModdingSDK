#include "settings.hpp"
#include "base/files.hpp"
#include "base/pad.hpp"
#include "game_font.hpp"

namespace ui {
namespace {
constexpr unsigned kMostText = 4096;
// Only the drawing thread uses these.
char g_Old[kMostText], g_New[kMostText];
SettingsPage* g_Last = nullptr;                            // the ring's last page, of which the first is the next
SettingsPage* g_Open = nullptr;

bool Has(const Setting& s, const char* line, size_t size) {        // the line is about this one
    const size_t n = Len(s.key);
    if (n >= size || line[n] != '=') return false;
    for (size_t i = 0; i < n; ++i) if (line[i] != s.key[i]) return false;
    return true;
}

// each(line, its size without the end) for all lines of a text.
template <class F> void Lines(const char* text, size_t size, F each) {
    for (size_t at = 0; at < size; ++at) {
        const size_t line = at;
        while (at < size && text[at] != '\n') ++at;
        size_t end = at;
        while (end > line && (text[end - 1] == '\r' || text[end - 1] == ' ')) --end;
        each(text + line, end - line);
    }
}
}  // namespace

void ReadSettings(Setting* settings, unsigned count, const char* text, size_t size) {
    Lines(text, size, [&](const char* line, size_t n) {
        for (unsigned i = 0; i < count; ++i) {
            const size_t at = Len(settings[i].key) + 1;
            if (n != at + 1 || !Has(settings[i], line, n)) continue;
            const unsigned v = static_cast<unsigned>(line[at] - '0');
            if (v < settings[i].count) settings[i].value = static_cast<uint8_t>(v);
        }
    });
}

unsigned WriteSettings(const Setting* settings, unsigned count, char* to, unsigned room, const char* old, size_t oldSize) {
    unsigned n = 0;
    bool fits = true;
    const auto add = [&](const char* text, size_t size) {
        fits = fits && n + size + 1 <= room;
        for (size_t i = 0; fits && i < size; ++i) to[n++] = text[i];
    };
    for (unsigned i = 0; i < count; ++i) {
        const char value[] = {'=', static_cast<char>('0' + settings[i].Get()), '\n'};
        add(settings[i].key, Len(settings[i].key));
        add(value, sizeof(value));
    }
    Lines(old, oldSize, [&](const char* line, size_t size) {
        bool known = !size;
        for (unsigned i = 0; i < count; ++i) known = known || Has(settings[i], line, size);
        if (known) return;
        add(line, size);
        add("\n", 1);
    });
    if (!fits) return 0;
    to[n] = 0;
    return n;
}

bool SettingsPage::Read() {
    size_t size = 0;
    if (base::ReadWhole(m_File, g_Old, sizeof(g_Old), size)) ReadSettings(m_Settings, static_cast<unsigned>(m_Count), g_Old, size);
    else if (!base::IsMissing(m_File)) return false;
    return m_Read = true;
}

bool SettingsPage::Save() {
    size_t size = 0;
    // What can't be read is not replaced: everything the player chose may still be in it. Nor is one that is longer than we can keep.
    if (!m_Read || (!base::ReadWhole(m_File, g_Old, sizeof(g_Old), size) && !base::IsMissing(m_File)) || size == sizeof(g_Old)) return false;
    const unsigned n = WriteSettings(m_Settings, static_cast<unsigned>(m_Count), g_New, sizeof(g_New), g_Old, size);
    Str<128> folder;
    unsigned slash = 0;
    for (unsigned i = 0; m_File[i]; ++i) if (m_File[i] == '/') slash = i;
    for (unsigned i = 0; i < slash; ++i) folder.Ch(m_File[i]);
    base::MakeFolder(folder.s);
    return n && base::WriteWhole(m_File, g_New, n);
}

void SettingsPage::Change(int by) {
    Setting& s = m_Settings[m_Row];
    const uint8_t to = static_cast<uint8_t>((static_cast<int>(s.Get()) + by + s.count) % s.count);
    if (!m_Read) Read();                                   // so that the others are the player's when it is written
    s.value = to;
    Play(Sfx::Decide);
    if (!Save()) Note("This couldn't be saved", true);
}

void SettingsPage::Open() {
    g_Open = this;
    m_Open = true;
    ResetInput();
}

SettingsPage* SettingsPage::Beyond(int by) {
    SettingsPage* page = m_Next;
    if (by < 0) while (page->m_Next != this) page = page->m_Next;
    return page;
}

void SettingsPage::Tick(Canvas& c) {
    using base::pad::Button;
    if (!m_Next) {
        m_Next = g_Last ? g_Last->m_Next : this;
        if (g_Last) g_Last->m_Next = this;
        g_Last = this;
    }
    if (!m_Read) {
        if (!base::GameFilesReady()) return;
        if (m_ReadAgain) --m_ReadAgain;
        else if (!Read()) m_ReadAgain = 120;
    }
    const bool both = base::pad::Held(Button::Down) && base::pad::Held(Button::A), pressed = both && !m_BothHeld;
    m_BothHeld = both;
    if (!m_Open) {
        if (!pressed || g_Open) return;
        Open();
    }
    base::pad::HideAll(16);                                // a little longer than it is open: what closes it isn't for the game
    NextFrame();
    const Pad p = Edges(ReadPad(), false);
    MoveCursor(p, m_Row, m_Top, m_Count);
    if (p.a || p.right) Change(1);
    else if (p.left) Change(-1);
    if (p.b || p.plus || p.minus) {
        m_Open = false;
        g_Open = nullptr;
        Play(Sfx::Cancel);
    } else if (SettingsPage* const other = p.l != p.r ? Beyond(p.r ? 1 : -1) : this; other != this) {
        m_Open = false;
        other->Open();
        Play(Sfx::Page);
    }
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
    ScrollBar(c, x + w - 12, m_Count, m_Top, top + 14);
    c.TextFit(f, x + w * 0.5f, top + h + 12, 21, w, m_Settings[m_Row].about, Pal::kDim, Align::Center);
    Beside(c);
    const H keys[] = {{Icon::A, "Change"}, {Icon::B, "Close"}, {Icon::L, ""}, {Icon::R, "Other mods"}};
    Footer(c, keys, m_Next == this ? 2 : 4);
}

}  // namespace ui
