#include "base/system.hpp"
#include "cafe.hpp"

namespace base {

void DebugText(const char* text, size_t) { cafe::OSReport("%s", text); }

// The console counts 62,156,250 a second: 3315 of those are 1024 of ours.
uint64_t Ticks() { return static_cast<uint64_t>(cafe::OSGetSystemTime()) * 1024 / 3315; }

size_t Readable(uintptr_t at, size_t most) {
    // The program with what was put before it, and the memory for everything else. The system gives no finer answer.
    constexpr struct { uintptr_t start, end; } kParts[] = {{0x01800000, 0x04000000}, {0x10000000, 0x58000000}};
    for (const auto& p : kParts) if (at >= p.start && at < p.end) return p.end - at < most ? p.end - at : most;
    return 0;
}

// Cemu lets a program write to its own code. A real Wii U doesn't: there this takes another way.
bool WriteProtected(uintptr_t at, const void* from, size_t size) {
    if (size % 4 == 0 && at % 4 == 0) {        // whole instructions, never half of one
        for (size_t i = 0; i < size / 4; ++i)
            __atomic_store_n(reinterpret_cast<uint32_t*>(at) + i, static_cast<const uint32_t*>(from)[i], __ATOMIC_RELAXED);
    } else {
        for (size_t i = 0; i < size; ++i) reinterpret_cast<volatile uint8_t*>(at)[i] = static_cast<const uint8_t*>(from)[i];
    }
    cafe::DCFlushRange(reinterpret_cast<const void*>(at), size);
    cafe::ICInvalidateRange(reinterpret_cast<const void*>(at), size);
    return true;
}

}  // namespace base
