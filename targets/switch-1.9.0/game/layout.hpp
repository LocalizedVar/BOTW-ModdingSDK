#pragma once
// Where things are inside the game's objects, in this version.
#include <cstdint>

namespace game {

inline constexpr uint32_t Actor_matrix = 0x398;            // 3 rows of 4 floats; the place is their last column
inline constexpr uint32_t Actor_asList = 0x560;            // its animations; null if it has none
inline constexpr uint32_t BaseProc_state = 0x64;           // one byte, see kStateCalc
inline constexpr uint32_t BaseProcLinkData_proc = 0x48;
inline constexpr uint32_t BaseProcUnit_status = 0x0;       // 2: the actor is there and waits to be released
inline constexpr uint8_t kStateCalc = 1;                   // 0 being made, 2 asleep, 3 being deleted
inline constexpr int kUnitReady = 2;
inline constexpr int kParamMatrix = 7;                     // InstParamPack: the kind of a 3 x 4 matrix
inline constexpr uint32_t ActorHeaps_heap = 0x28;
inline constexpr uint32_t Camera_view = 0x8;               // 3 rows of 4 floats; it looks along -z
inline constexpr uint32_t Projection_matrix = 0xC;         // 4 rows of 4 floats

}  // namespace game
