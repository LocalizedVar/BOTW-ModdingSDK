#include "log.hpp"
#include "format.hpp"
#include "system.hpp"

namespace base {

void Log(const char* format, ...) {
    char line[512] = "[" MOD_NAME "] ";
    constexpr unsigned kHead = sizeof("[" MOD_NAME "] ") - 1;
    va_list args;
    va_start(args, format);
    unsigned n = kHead + Format(line + kHead, sizeof(line) - kHead - 1, format, args);
    va_end(args);
    line[n++] = '\n';
    DebugText(line, n);
}

}  // namespace base
