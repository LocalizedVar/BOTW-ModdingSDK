#pragma once
#include <cstdint>

namespace base {

// As in zip files. crc: what came out for the part before, for data in parts.
inline uint32_t Crc32(const uint8_t* p, uint32_t n, uint32_t crc = 0) {
    crc = ~crc;
    for (uint32_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

}  // namespace base
