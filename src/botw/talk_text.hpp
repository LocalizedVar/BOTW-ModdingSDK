#pragma once
// A text as the game's boxes want it: UTF-16, broken into lines, with the code for the answers behind it. No game is needed here.
#include <bit>
#include <cstdint>

namespace botw {

template <unsigned kSize> struct TalkText {
    char16_t s[kSize] = {};
    unsigned n = 0;                                        // letters; there can be a 0 among them, in the code

    // From UTF-8. Broken at spaces after `wide` letters at most and where the text has a new line. False: it was cut, there are only so many lines.
    bool Write(const char* text, unsigned wide, unsigned lines) {
        n = 0;
        unsigned line = 1, start = 0, space = 0;           // where the line begins, and behind which letter it can be broken; 0: nowhere
        while (*text) {
            char16_t two[2];
            const unsigned units = Next(text, two);
            if (!units) continue;
            if (n + units >= kSize) return End(false);
            if (two[0] == '\n') {
                if (line == lines) return End(!*text);
                ++line;
                s[n++] = '\n';
                start = n; space = 0;
                continue;
            }
            for (unsigned i = 0; i < units; ++i) s[n++] = two[i];
            if (two[0] == ' ') space = n;
            if (n - start <= wide || two[0] == ' ') continue;
            if (line == lines) { n = space ? space : n - units; return End(false); }
            ++line;
            if (space) {
                s[space - 1] = '\n';
                start = space;
            } else {                                       // one long word
                if (n + 1 >= kSize) return End(false);
                for (unsigned i = n; i > n - units; --i) s[i] = s[i - 1];
                s[n - units] = '\n';
                start = ++n - units;
            }
            space = 0;
        }
        return End(true);
    }

    // The choices, 2 to 4: numbers of four digits, whose texts are asked for as labels. B takes the last one.
    bool AddChoices(uint16_t first, unsigned count) {
        if (count < 2 || count > 4 || n + 3 + count + 1 >= kSize) return false;
        const uint16_t bytes = static_cast<uint16_t>(2 * count + 2);
        s[n++] = 0x0e;                                     // a code: its group, which one, how many bytes follow
        s[n++] = 1;
        s[n++] = static_cast<char16_t>(2 + count);
        s[n++] = bytes;
        for (unsigned i = 0; i < count; ++i) s[n++] = static_cast<char16_t>(first + i);
        const unsigned marked = 0, byB = count - 1;        // two single bytes
        s[n++] = static_cast<char16_t>(std::endian::native == std::endian::little ? marked | byB << 8 : marked << 8 | byB);
        s[n] = 0;
        return true;
    }

private:
    bool End(bool all) {
        while (n && s[n - 1] == ' ') --n;
        s[n] = 0;
        return all;
    }
    // One letter: how many units it has. What is no UTF-8 is a question mark, and what could be a code of the game's is left out.
    static unsigned Next(const char*& text, char16_t (&to)[2]) {
        const uint8_t a = static_cast<uint8_t>(*text++);
        if (a < 0x80) { to[0] = a; return a >= ' ' || a == '\n'; }
        const unsigned more = a >= 0xf0 && a < 0xf5 ? 3 : a >= 0xe0 && a < 0xf0 ? 2 : a >= 0xc2 && a < 0xe0 ? 1 : 0;
        uint32_t c = more ? a & (0x3f >> more) : '?';
        for (unsigned i = 0; i < more; ++i) {
            if ((static_cast<uint8_t>(*text) & 0xc0) != 0x80) { c = '?'; break; }
            c = c << 6 | (static_cast<uint8_t>(*text++) & 0x3f);
        }
        if ((c >= 0xd800 && c < 0xe000) || c > 0x10ffff) c = '?';
        if (c < 0x10000) { to[0] = static_cast<char16_t>(c); return 1; }
        to[0] = static_cast<char16_t>(0xd7c0 + (c >> 10));
        to[1] = static_cast<char16_t>(0xdc00 + (c & 0x3ff));
        return 2;
    }
};

}  // namespace botw
