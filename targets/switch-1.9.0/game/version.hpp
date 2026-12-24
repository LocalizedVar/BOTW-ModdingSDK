#pragma once
// Which game this target is for.
#include <cstdint>

namespace game {

inline constexpr const char* kVersion = "1.9.0";
// The build id note of `main` and its place in the module.
inline constexpr uint32_t kBuildIdAt = 0x1b79320;
inline constexpr uint8_t kBuildId[16] = {0xCD, 0x57, 0xB2, 0x3F, 0xA4, 0xBB, 0xAD, 0x65, 0x80, 0x3D, 0x97, 0x88, 0xC0, 0x18, 0x21, 0xEE};

}  // namespace game
