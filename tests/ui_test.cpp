// src/ui on a PC: the font file, which comes from outside, whole and broken; words that wrap; the keyboard.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <random>
#include <string>
#include <vector>
#include "ui/settings.cpp"
#include "ui/font5x7.hpp"

using namespace ui;
using Bytes = std::vector<uint8_t>;

// A copy that ends where memory ends: reading one byte too many stops the test.
class AtTheEnd {
    uint8_t* m_At;
    size_t m_Pages;
public:
    const uint8_t* p;
    explicit AtTheEnd(const Bytes& b) : m_Pages((b.size() + 4095) / 4096 * 4096) {
        m_At = static_cast<uint8_t*>(VirtualAlloc(nullptr, m_Pages + 4096, MEM_RESERVE, PAGE_NOACCESS));
        if (m_Pages) VirtualAlloc(m_At, m_Pages, MEM_COMMIT, PAGE_READWRITE);
        uint8_t* to = m_At + m_Pages - b.size();
        if (!b.empty()) memcpy(to, b.data(), b.size());
        p = to;
    }
    ~AtTheEnd() { VirtualFree(m_At, 0, MEM_RELEASE); }
};

static void Set(Bytes& b, size_t at, uint32_t v, int size = 4) {
    if (b.size() < at + size) b.resize(at + size);
    for (int i = 0; i < size; ++i) b[at + i] = static_cast<uint8_t>(v >> 8 * i);
}
static void Tag(Bytes& b, size_t at, const char* t) { for (int i = 0; i < 4; ++i) Set(b, at + i, static_cast<uint8_t>(t[i]), 1); }

// The smallest font there can be: the letters from space to ~, 8 x 8, each full to its edges.
static Bytes MakeFont() {
    Bytes f;
    Tag(f, 0, "FFNT");
    Tag(f, 0x14, "FINF"); Set(f, 0x14 + 0x18, 0x100); Set(f, 0x14 + 0x1c, 0x80);
    Tag(f, 0x40, "TGLP"); Set(f, 0x48, 8, 1); Set(f, 0x49, 8, 1); Set(f, 0x40 + 0x14, 10, 2); Set(f, 0x40 + 0x16, 10, 2); Set(f, 0x40 + 0x1c, 0x200);
    Set(f, 0x80, 0x20); Set(f, 0x84, 0x7e); Set(f, 0x88, 0, 2); Set(f, 0x90, 0, 2);                 // letters: one after the other
    Set(f, 0x100, 0, 2); Set(f, 0x102, 94, 2);                                                       // widths
    for (int i = 0; i < 95; ++i) { Set(f, 0x108 + 3 * i, 1, 1); Set(f, 0x109 + 3 * i, 8, 1); Set(f, 0x10a + 3 * i, 9, 1); }
    const size_t t = 0x220;
    Tag(f, t, "BRTI"); Set(f, t + 0x1c, 0x1d00); Set(f, t + 0x24, 128); Set(f, t + 0x28, 128); Set(f, t + 0x30, 1); Set(f, t + 0x34, 0);
    Set(f, t + 0x50, 8192); Set(f, t + 0x70, 0xc0); Set(f, 0x2c0, 0x200);
    f.resize(0x400 + 8192, 0);
    for (size_t i = 0x400; i < f.size(); i += 8) f[i] = 255;                                         // BC4: every pixel is the first value
    return f;
}
static void SetBig(Bytes& b, size_t at, uint32_t v, int size = 4) { for (int i = 0; i < size; ++i) Set(b, at + i, v >> 8 * (size - 1 - i), 1); }
// The same letters as the Wii U has them: two pictures of 128 x 64, the second one all empty but for its first block.
static Bytes MakeFontWiiU() {
    Bytes f;
    Tag(f, 0, "FFNT");
    Tag(f, 0x14, "FINF"); SetBig(f, 0x14 + 0x18, 0x100); SetBig(f, 0x14 + 0x1c, 0x80);
    Tag(f, 0x40, "TGLP"); Set(f, 0x48, 8, 1); Set(f, 0x49, 8, 1); Set(f, 0x4a, 2, 1); SetBig(f, 0x4c, 4096); SetBig(f, 0x52, 12, 2);
    SetBig(f, 0x54, 10, 2); SetBig(f, 0x56, 5, 2); SetBig(f, 0x58, 96, 2); SetBig(f, 0x5a, 64, 2); SetBig(f, 0x5c, 0x1000);
    SetBig(f, 0x80, 0x20, 2); SetBig(f, 0x82, 0x3f, 2); SetBig(f, 0x84, 0, 2); SetBig(f, 0x88, 0xa0); SetBig(f, 0x8c, 0, 2);            // one after the other
    SetBig(f, 0xa0, 0x40, 2); SetBig(f, 0xa2, 0x7e, 2); SetBig(f, 0xa4, 2, 2); SetBig(f, 0xa8, 0); SetBig(f, 0xac, 1, 2);               // one by one: only A
    SetBig(f, 0xae, 'A', 2); SetBig(f, 0xb0, 33, 2);
    SetBig(f, 0x102, 94, 2);
    for (int i = 0; i < 95; ++i) { Set(f, 0x108 + 3 * i, 1, 1); Set(f, 0x109 + 3 * i, 8, 1); Set(f, 0x10a + 3 * i, 9, 1); }
    f.resize(0x1000 + 2 * 4096, 0);
    for (size_t i = 0x1000; i < 0x2000; i += 8) f[i] = 255;
    return f;
}
static Bytes MakeArchiveWiiU(const Bytes& font) {
    uint32_t h = 0;
    for (const char* c = "Normal_00.bffnt"; *c; ++c) h = h * 101 + static_cast<uint8_t>(*c);
    Bytes s;
    Tag(s, 0, "SARC"); SetBig(s, 4, 0x14, 2); SetBig(s, 6, 0xFEFF, 2); SetBig(s, 0xc, 0x40);
    Tag(s, 0x14, "SFAT"); SetBig(s, 0x1a, 1, 2); SetBig(s, 0x1c, 101); SetBig(s, 0x20, h); SetBig(s, 0x2c, static_cast<uint32_t>(font.size()));
    s.resize(0x40);
    s.insert(s.end(), font.begin(), font.end());
    return s;
}
static Bytes MakeArchive(const Bytes& font) {
    uint32_t h = 0;
    for (const char* c = "Normal_00.bffnt"; *c; ++c) h = h * 101 + static_cast<uint8_t>(*c);
    Bytes s;
    Tag(s, 0, "SARC"); Set(s, 4, 0x14, 2); Set(s, 0xc, 0x40);
    Tag(s, 0x14, "SFAT"); Set(s, 0x1a, 1, 2); Set(s, 0x1c, 101); Set(s, 0x20, h); Set(s, 0x28, 0); Set(s, 0x2c, static_cast<uint32_t>(font.size()));
    s.resize(0x40);
    s.insert(s.end(), font.begin(), font.end());
    return s;
}
static Bytes Pack(const Bytes& raw) {                      // Yaz0 without any savings
    Bytes y;
    Tag(y, 0, "Yaz0");
    for (int i = 0; i < 4; ++i) Set(y, 4 + i, static_cast<uint32_t>(raw.size()) >> (24 - 8 * i), 1);
    y.resize(16);
    for (size_t i = 0; i < raw.size(); ++i) {
        if (i % 8 == 0) y.push_back(0xff);
        y.push_back(raw[i]);
    }
    return y;
}

static Fonts g_Fonts;
static Bytes g_Atlas(kAtlasW * kAtlasH * 4), g_Scratch(1u << 20);
static void Build(const Bytes& file) {
    const AtTheEnd in(file);
    BuildAtlas(g_Fonts, g_Atlas.data(), in.p, static_cast<uint32_t>(file.size()), g_Scratch.data(), static_cast<uint32_t>(g_Scratch.size()));
}

static void FontFiles() {
    uint8_t out[64] = {};
    const Bytes repeats = {'Y', 'a', 'z', '0', 0, 0, 0, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0xe0, 'a', 'b', 'c', 0x40, 0x02};       // abc, then 6 bytes from 3 back
    Check(impl::Yaz0(repeats.data(), static_cast<uint32_t>(repeats.size()), out, sizeof(out)) == 9 && !memcmp(out, "abcabcabc", 9),
          "Yaz0 repeats what was there");
    Check(!impl::Yaz0(repeats.data(), static_cast<uint32_t>(repeats.size()), out, 8) &&
          !impl::Yaz0(repeats.data(), 20, out, sizeof(out)), "too little room, or cut off: nothing");
    const Bytes good = Pack(MakeArchive(MakeFont()));
    Build(good);
    const Glyph& a = g_Fonts.body.g[static_cast<unsigned>('A')];
    Check(g_Fonts.fromGame && !g_Fonts.icons && a.w == 8 && a.h == 8 && a.advance == 9 && g_Atlas[(a.y * kAtlasW + a.x) * 4 + 3] == 255, "a font of the game");
    Build(Pack(MakeArchiveWiiU(MakeFontWiiU())));
    const Glyph& z = g_Fonts.body.g[static_cast<unsigned>('0')];
    Check(g_Fonts.fromGame && z.w == 8 && z.h == 8 && z.advance == 9 && g_Atlas[(z.y * kAtlasW + z.x) * 4 + 3] == 255 && g_Fonts.body.g['A'].w == 8 &&
          !g_Fonts.body.g['B'].w, "a font of the Wii U's game");
    std::vector<bool> taken(256 * 128);
    bool once = true;
    for (uint32_t y = 0; y < 128; ++y)
        for (uint32_t x = 0; x < 256; ++x) {
            const uint32_t at = impl::BlockAtWiiU(x, y, 256, 2);
            once = once && at % 8 == 0 && at / 8 < taken.size() && !taken[at / 8];
            if (once) taken[at / 8] = true;
        }
    Check(once, "every block of the Wii U's picture has a place of its own");
    Build({});
    Check(!g_Fonts.fromGame && g_Fonts.body.ok && g_Fonts.title.ok, "without a file the built-in one");
    std::mt19937 r(1);
    const Bytes font = MakeFont(), fontWiiU = MakeFontWiiU();
    unsigned read = 0, readWiiU = 0;
    for (int k = 0; k < 400; ++k) {                        // a few bytes of the headers are something else, or the end is missing
        Bytes f = font;
        for (unsigned n = 1 + r() % 4; n; --n) f[r() % 0x2c8] = static_cast<uint8_t>(r() % 3 ? r() : 255);
        if (r() % 4 == 0) f.resize(r() % f.size());
        const AtTheEnd in(f);
        Font out_{};
        read += impl::LoadFont({in.p, static_cast<uint32_t>(f.size())}, g_Atlas.data(), out_, 0x20, 0x7e, 0, 0, 1024, 164, 1);
    }
    for (int k = 0; k < 400; ++k) {
        Bytes f = fontWiiU;
        for (unsigned n = 1 + r() % 4; n; --n) f[r() % 0x108] = static_cast<uint8_t>(r() % 3 ? r() : 255);
        if (r() % 4 == 0) f.resize(r() % f.size());
        const AtTheEnd in(f);
        Font out_{};
        readWiiU += impl::LoadFont({in.p, static_cast<uint32_t>(f.size()), true}, g_Atlas.data(), out_, 0x20, 0x7e, 0, 0, 1024, 164, 1);
    }
    for (int k = 0; k < 400; ++k) {
        Bytes f = good;
        for (unsigned n = 1 + r() % 4; n; --n) f[r() % 0x60] = static_cast<uint8_t>(r());
        f.resize(k % 2 ? r() % f.size() : f.size());
        const AtTheEnd in(f);
        impl::Yaz0(in.p, static_cast<uint32_t>(f.size()), g_Scratch.data(), static_cast<uint32_t>(g_Scratch.size()));
        const AtTheEnd archive(MakeArchive(font));
        impl::SarcFile({archive.p, static_cast<uint32_t>(r() % 0x500)}, "Normal_00.bffnt");
    }
    printf("      %u and %u of 400 broken fonts could still be read\n", read, readWiiU);
    Check(read > 0 && read < 400 && readWiiU > 0 && readWiiU < 400, "broken files: nothing is read behind their end");
}

static void Words() {
    static Canvas c;
    Build({});                                             // letters are 23 wide at size 38
    c.Begin(&g_Fonts);
    const auto lines = [](const char* s, float width) { return static_cast<int>(c.Wrapped(g_Fonts.body, 0, 0, 38, width, 1, s, {}) + 0.5f); };
    Check(lines("", 100) == 0 && lines("abc", 100) == 1 && lines("abc def", 100) == 2 &&
          lines("abc\ndef", 1000) == 2, "words wrap at the edge and at a new line");
    Check(lines("abcdefgh", 100) == 2 && lines("abc", 1) == 3, "a word that is too long is cut, one letter goes in every line at least");
}

struct Keyboard : Widgets {
    void Open(const char* text, unsigned most) { OpenKeys("", text, most, false); }
    KeyResult Tick(Pad p) { return TickKeys(p); }
    const char* Text() const { return m_Field.s; }
    static constexpr KeyResult kDone = KeyResult::Done, kCancel = KeyResult::Cancel, kTyping = KeyResult::Typing;
};
static void Keys() {
    static Keyboard k;
    Pad a{}, b{}, right{}, up{}, down{}, x{}, y{}, plus{}, minus{};
    a.a = b.b = right.right = up.up = down.down = x.x = y.y = plus.plus = minus.minus = true;
    k.Open("", 3);
    k.Tick(y);                                             // no space at the start
    k.Tick(a); k.Tick(right); k.Tick(x); k.Tick(a); k.Tick(a); k.Tick(a);
    Check(!strcmp(k.Text(), "qWw"), "letters, one capital, and no more than fit");
    k.Tick(b);
    Check(!strcmp(k.Text(), "qW") && k.Tick(plus) == k.kDone && k.Tick(minus) == k.kCancel, "delete, done, cancel");
    k.Tick(b); k.Tick(b);
    Check(k.Tick(b) == k.kCancel, "deleting in an empty field leaves");
    k.Open("a", 3);
    k.Tick(up); k.Tick(up);                                // from the row of q over the numbers to Shift, Space, Delete, Done
    k.Tick(right); k.Tick(a);
    Check(!strcmp(k.Text(), "a "), "the last row: Space");
    k.Tick(right); k.Tick(a); k.Tick(right);
    Check(!strcmp(k.Text(), "a") && k.Tick(a) == k.kDone, "Delete and Done");
    k.Open("much too long", 4);
    const bool cut = !strcmp(k.Text(), "much");
    k.Open("", 80);
    for (int i = 0; i < 80; ++i) k.Tick(a);
    Check(cut && strlen(k.Text()) == 63 && k.TakeSound() == Sfx::Error, "a text that is too long is cut, and a field holds 63 letters at most");
}

// ---- the page of settings, with a card and a controller that are pretended ----

static std::string g_File;
static bool g_CardFull = false;
static bool g_Unreadable = false;
static uint64_t g_Buttons = 0;
namespace base {
bool GameFilesReady() { return true; }
bool ReadWhole(const char*, void* to, size_t most, size_t& size) {
    size = 0;
    if (g_Unreadable || g_File.empty()) return false;
    size = g_File.size() < most ? g_File.size() : most;
    memcpy(to, g_File.data(), size);
    return true;
}
bool IsMissing(const char*) { return !g_Unreadable && g_File.empty(); }
bool WriteWhole(const char*, const void* from, size_t size) {
    if (!g_CardFull) g_File.assign(static_cast<const char*>(from), size);
    return !g_CardFull;
}
void MakeFolder(const char* path) { if (std::string(path) != "sd:/A mod") Check(false, "the folder of the file is made"); }
namespace pad {
bool Held(Button b) { return (g_Buttons & Mask(b)) != 0; }
void HideAll(unsigned) {}
}  // namespace pad
}  // namespace base
namespace ui {
Pad ReadPad() {
    const auto h = [](base::pad::Button b) { return base::pad::Held(b); };
    Pad p{};
    p.up = h(base::pad::Button::Up); p.down = h(base::pad::Button::Down); p.left = h(base::pad::Button::Left); p.right = h(base::pad::Button::Right);
    p.a = h(base::pad::Button::A); p.b = h(base::pad::Button::B); p.l = h(base::pad::Button::L); p.r = h(base::pad::Button::R);
    return p;
}
}  // namespace ui

static void Settings() {
    using base::pad::Button;
    using base::pad::Mask;
    static constexpr const char* kThree[] = {"None", "Some", "All"};
    static Setting s[] = {{"one", "One", "", kOffOn, 2}, {"one_more", "One more", "", kThree, 3, 1}, {"last", "Last", "", kOffOn, 2, 1}};
    const auto are = [](unsigned a, unsigned b, unsigned c) { return s[0].Get() == a && s[1].Get() == b && s[2].Get() == c; };
    const auto read = [](const char* text) { ReadSettings(s, 3, text, strlen(text)); };
    read("one=1\r\none_more=2\nlast=0");
    Check(are(1, 2, 0), "settings are read, with the line ends of any editor");
    read("one=2\none_more=11\nlast=\nlast\n=1\none_mor=0\nOne=0\nlast=x\n\n");
    Check(are(1, 2, 0), "what makes no sense changes nothing");
    char text[64], small[20];
    Check(WriteSettings(s, 3, text, sizeof(text)) == 24 && !strcmp(text, "one=1\none_more=2\nlast=0\n") && !WriteSettings(s, 3, small, sizeof(small)),
          "settings are written, or nothing at all");

    Build(Pack(MakeArchive(MakeFont())));
    static Canvas c;
    c.Begin(&g_Fonts);
    g_File = "one=0\n";
    static SettingsPage page("A mod", "sd:/A mod/settings.txt", s);
    const auto press = [&](uint64_t buttons) { g_Buttons = buttons; page.Tick(c); g_Buttons = 0; page.Tick(c); };
    press(0);
    Check(are(0, 2, 0) && !page.IsOpen(), "the file is read before it is ever opened");
    press(Mask(Button::A)); press(Mask(Button::Down));
    Check(!page.IsOpen() && are(0, 2, 0), "one button alone doesn't open it");
    press(Mask(Button::A) | Mask(Button::Down));
    Check(page.IsOpen() && are(0, 2, 0), "both open it, and change nothing yet");
    press(Mask(Button::Down)); press(Mask(Button::Right));
    Check(are(0, 0, 0) && g_File == "one=0\none_more=0\nlast=0\n" && page.NextSound() == Sfx::Decide && page.NextSound() == Sfx::None, "right, once around");
    press(Mask(Button::Left));
    Check(are(0, 2, 0) && g_File == "one=0\none_more=2\nlast=0\n", "left, and back");
    g_CardFull = true;
    press(Mask(Button::A));
    Check(are(0, 0, 0) && g_File == "one=0\none_more=2\nlast=0\n", "a full card: it still counts until the game ends");
    press(Mask(Button::B));
    Check(!page.IsOpen(), "B closes it");
    const auto hold = [&](uint64_t buttons, int frames) { for (g_Buttons = buttons; frames; --frames) page.Tick(c); };
    press(Mask(Button::A) | Mask(Button::Down));
    hold(Mask(Button::Down), 12);
    hold(Mask(Button::Down) | Mask(Button::B), 1);         // closed with Down still held, and opened again
    page.NextSound();
    hold(Mask(Button::Down), 1);
    hold(Mask(Button::Down) | Mask(Button::A), 60);
    Check(page.IsOpen() && page.NextSound() == Sfx::None, "what is held while it opens doesn't move the cursor");
    c.Begin(&g_Fonts);
    page.Tick(c);
    Check(c.Count() && !c.dropped, "all of it fits into the picture");
    press(0);
    press(Mask(Button::B));

    static Setting other[] = {{"other", "Other", "", kOffOn, 2}};
    static SettingsPage second("Another mod", "sd:/Another mod/settings.txt", other), third("A third mod", "sd:/A third mod/settings.txt", other);
    const auto all = [&](uint64_t buttons) {
        for (const uint64_t now : {buttons, uint64_t{0}}) {
            g_Buttons = now;
            page.Tick(c); second.Tick(c); third.Tick(c);
        }
        return page.IsOpen() + 2 * second.IsOpen() + 4 * third.IsOpen();
    };
    all(0);
    Check(all(Mask(Button::A) | Mask(Button::Down)) == 1, "of three mods in one file one page opens");
    const int right = all(Mask(Button::R)), further = all(Mask(Button::R)), around = all(Mask(Button::R)), left = all(Mask(Button::L));
    Check(right == 2 && further == 4 && around == 1 && left == 4, "L and R go through all of them");
    c.Begin(&g_Fonts);
    third.Tick(c);
    Check(c.Count() && !c.dropped && all(Mask(Button::B)) == 0 && all(Mask(Button::A) | Mask(Button::Down)) == 1 && !all(Mask(Button::B)),
          "B closes the one that is open, and then another one can open");
}

static void Unread() {
    using base::pad::Button;
    using base::pad::Mask;
    static Setting s[] = {{"one", "One", "", kOffOn, 2}, {"two", "Two", "", kOffOn, 2}};
    static Canvas c;
    c.Begin(&g_Fonts);
    static SettingsPage page("A mod", "sd:/A mod/settings.txt", s);
    const auto press = [&](uint64_t buttons) { g_Buttons = buttons; page.Tick(c); g_Buttons = 0; page.Tick(c); };
    const std::string mine = "one=0\ntwo=1\r\n# mine\nnewer=3\n";
    g_File = mine;
    g_CardFull = false;
    g_Unreadable = true;
    press(Mask(Button::A) | Mask(Button::Down));
    press(Mask(Button::A));
    Check(s[0].Get() == 1 && g_File == mine, "a file that can't be read isn't replaced");
    g_Unreadable = false;
    press(Mask(Button::A));
    Check(s[0].Get() == 0 && s[1].Get() == 1 && g_File == "one=0\ntwo=1\n# mine\nnewer=3\n", "once it can, it is read first, and lines nobody knows are kept");
    static SettingsPage later("A mod", "sd:/A mod/settings.txt", s);
    g_Unreadable = true;
    later.Tick(c);
    g_File = "one=1\n";
    g_Unreadable = false;
    for (int i = 0; i < 200; ++i) later.Tick(c);
    Check(s[0].Get() == 1, "it is tried again without anyone asking");
}

static void Lines() {
    static Canvas c;
    Build(Pack(MakeArchive(MakeFont())));
    c.Begin(&g_Fonts);
    const auto lines = [&](const char* text) { return static_cast<int>(c.Wrapped(g_Fonts.body, 0, 0, 20, 100000, 1, text, {1, 1, 1, 1})); };
    Check(lines("a\nb") == 2 && lines("a\n\nb") == 3 && lines("a \n b") == 2 && lines("") == 0, "an empty line stays");
    const float one = c.Width(g_Fonts.body, "?", 20);
    Check(one > 0 && c.Width(g_Fonts.body, "\xc3\xa9", 20) == one && c.Width(g_Fonts.body, "\xe2\x82\xac", 20) == one,
          "a letter that can't be drawn is one question mark");
    bool all = true;
    for (int i = 1; i < Font5x7::kCount; ++i) {
        unsigned dots = 0;
        for (const uint8_t row : Font5x7::kGlyphs[i]) dots += row;
        all = all && dots;
    }
    Check(all, "the built-in font has every letter");
}

int main() {
    Settings();
    Unread();
    Lines();
    FontFiles();
    Words();
    Keys();
    return g_Fails != 0;
}
