#include "format.hpp"
#include <cstdint>

namespace base {
namespace {

struct Out {
    char* p; unsigned size, n = 0;
    void Put(char c) { if (n + 1 < size) p[n++] = c; }
};

void Pad(Out& o, char c, int n) { while (n-- > 0) o.Put(c); }

// sign: 0 for none. digits: at least so many.
void Number(Out& o, uint64_t v, unsigned radix, char sign, int width, bool zeros, bool left, bool upper, int digits = 1) {
    char d[24]; int n = 0;
    do { d[n++] = (upper ? "0123456789ABCDEF" : "0123456789abcdef")[v % radix]; v /= radix; } while (v);
    while (n < digits && n < static_cast<int>(sizeof(d))) d[n++] = '0';
    const int pad = width - n - (sign ? 1 : 0);
    if (!zeros && !left) Pad(o, ' ', pad);
    if (sign) o.Put(sign);
    if (zeros && !left) Pad(o, '0', pad);
    while (n) o.Put(d[--n]);
    if (left) Pad(o, ' ', pad);
}

}  // namespace

unsigned Format(char* out, unsigned size, const char* f, va_list args) {
    Out o{out, size};
    for (; *f; ++f) {
        if (*f != '%') { o.Put(*f); continue; }
        ++f;
        const char* const start = f - 1;
        bool left = false, zeros = false;
        char plus = 0;
        for (;; ++f) {
            if (*f == '-') left = true;
            else if (*f == '0') zeros = true;
            else if (*f == '+' || (*f == ' ' && !plus)) plus = *f;
            else if (*f != '#' && *f != ' ') break;
        }
        int width = 0, precision = -1, longs = 0;
        if (*f == '*') { width = va_arg(args, int); ++f; } else while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        if (*f == '.') {
            precision = 0; ++f;
            if (*f == '*') { precision = va_arg(args, int); ++f; } else while (*f >= '0' && *f <= '9') precision = precision * 10 + (*f++ - '0');
        }
        for (;; ++f) { if (*f == 'l' || *f == 'z' || *f == 't' || *f == 'j') ++longs; else if (*f != 'h') break; }
        switch (*f) {
            case 's': {
                const char* s = va_arg(args, const char*);
                if (!s) s = "(null)";
                int n = 0;
                while ((precision < 0 || n < precision) && s[n]) ++n;
                if (!left) Pad(o, ' ', width - n);
                for (int i = 0; i < n; ++i) o.Put(s[i]);
                if (left) Pad(o, ' ', width - n);
                break;
            }
            case 'c': o.Put(static_cast<char>(va_arg(args, int))); break;
            case 'd': case 'i': {
                const int64_t v = longs ? va_arg(args, long long) : va_arg(args, int);
                const uint64_t much = v < 0 ? 0 - static_cast<uint64_t>(v) : static_cast<uint64_t>(v);
                Number(o, much, 10, v < 0 ? '-' : plus, width, zeros && precision < 0, left, false, precision);
                break;
            }
            case 'u': case 'x': case 'X': {
                const uint64_t v = longs ? va_arg(args, unsigned long long) : va_arg(args, unsigned);
                Number(o, v, *f == 'u' ? 10 : 16, 0, width, zeros && precision < 0, left, *f == 'X', precision);
                break;
            }
            case 'p':
                o.Put('0'); o.Put('x');
                Number(o, reinterpret_cast<uint64_t>(va_arg(args, void*)), 16, 0, 0, false, false, false);
                break;
            case 'f': {
                double v = va_arg(args, double);
                const bool minus = v < 0;
                if (minus) v = -v;
                if (precision < 0) precision = 3;
                if (precision > 9) precision = 9;
                if (!(v < 1e18)) { o.Put('?'); break; }       // too big, or no number at all
                uint64_t scale = 1;
                for (int i = 0; i < precision; ++i) scale *= 10;
                uint64_t whole = static_cast<uint64_t>(v);
                uint64_t part = static_cast<uint64_t>((v - static_cast<double>(whole)) * static_cast<double>(scale) + 0.5);
                if (part >= scale) { part -= scale; ++whole; }
                const int before = precision ? width - precision - 1 : width;       // the width of what is in front of the point
                const unsigned from = o.n;
                Number(o, whole, 10, minus ? '-' : plus, left ? 0 : before, zeros, false, false);
                if (precision) {
                    o.Put('.');
                    Number(o, part, 10, 0, precision, true, false, false);
                }
                if (left) Pad(o, ' ', width - static_cast<int>(o.n - from));
                break;
            }
            case '%': o.Put('%'); break;
            case 0: --f; break;
            default:                                       // what it takes isn't known, so nothing after it can be read either
                for (f = start; *f; ++f) o.Put(*f);
                --f;
                break;
        }
    }
    if (size) out[o.n] = '\0';
    return o.n;
}

}  // namespace base
