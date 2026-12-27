// src/ui on a PC: the font file, which comes from outside, whole and broken; words that wrap; the keyboard.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <random>
#include <string>
#include <vector>
#include "ui/widgets.hpp"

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
    Build({});
    Check(!g_Fonts.fromGame && g_Fonts.body.ok && g_Fonts.title.ok, "without a file the built-in one");
    std::mt19937 r(1);
    const Bytes font = MakeFont();
    unsigned read = 0;
    for (int k = 0; k < 400; ++k) {                        // a few bytes of the headers are something else, or the end is missing
        Bytes f = font;
        for (unsigned n = 1 + r() % 4; n; --n) f[r() % 0x2c8] = static_cast<uint8_t>(r() % 3 ? r() : 255);
        if (r() % 4 == 0) f.resize(r() % f.size());
        const AtTheEnd in(f);
        Font out_{};
        read += impl::LoadFont({in.p, static_cast<uint32_t>(f.size())}, g_Atlas.data(), out_, 0x20, 0x7e, 0, 0, 1024, 164, 1);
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
    printf("      %u of 400 broken fonts could still be read\n", read);
    Check(read > 0 && read < 400, "broken files: nothing is read behind their end");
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
}

int main() {
    FontFiles();
    Words();
    Keys();
    return g_Fails != 0;
}
