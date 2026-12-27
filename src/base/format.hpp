#pragma once
// What Log() does with its text. Knows %s %c %d %i %u %x %X %p %f and %%, widths (not for %c), leading zeros, precision, + and a space for the sign,
// and the sizes h, hh, l, ll, z, t, j. # changes nothing. After any other letter, such as %g, the rest of the text is written as it stands.
#include <cstdarg>

namespace base {

unsigned Format(char* out, unsigned size, const char* format, va_list args);       // always ends with a 0; returns the length without it

}  // namespace base
