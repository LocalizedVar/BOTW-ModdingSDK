#pragma once
// How a Link stands, in numbers small enough to send many times a second. No game is needed here: it runs on a PC, too.
//
// His skeleton has 121 bones. Measured in 1.9.0: 73 of them turn (fingers included), 18 also shift, the rest is still or is the face,
// which every Link moves by himself. A turn is a quaternion: the three smaller numbers with 10 bits each, and which one is missing.
#include <cstddef>
#include <cstdint>
#ifdef _MSC_VER
#include <cmath>
#endif

namespace botw {

struct Turn { float x, y, z, w; };
struct Shift { float x, y, z; };                           // metres

inline constexpr uint8_t kTurning[] = {
    1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53,
    92, 93, 94, 97, 98, 99, 100, 101, 102, 103, 106, 108, 109, 110, 111, 112, 114, 115, 116, 117, 118, 119};
inline constexpr uint8_t kShifting[] = {1, 8, 26, 27, 32, 50, 51, 97, 98, 99, 100, 101, 102, 103, 105, 107, 113, 118};
inline constexpr int kLinkBones = 121;
inline constexpr size_t kTurningCount = sizeof(kTurning), kShiftingCount = sizeof(kShifting);

struct Pose {
    Turn body;                                             // of the whole Link in the world
    Turn turn[kTurningCount];
    Shift shift[kShiftingCount];
    uint8_t inHand;                                        // bit 0 the weapon, 1 the shield, 2 the bow. The others are on his back
};
inline constexpr size_t kPoseBytes = 1 + 4 + 4 * kTurningCount + 6 * kShiftingCount;

namespace pose {

#ifdef _MSC_VER
inline float Root(float v) { return std::sqrt(v); }
#else
inline float Root(float v) { return __builtin_sqrtf(v); }     // one instruction: there is no C library
#endif
inline float Clamp(float v, float most) { return v > most ? most : v < -most ? -most : v == v ? v : 0; }

inline uint32_t Pack(const Turn& t) {
    const float v[4] = {t.x, t.y, t.z, t.w};
    int big = 0;
    for (int i = 1; i < 4; ++i) if (v[i] * v[i] > v[big] * v[big]) big = i;
    const float sign = v[big] < 0 ? -1.0f : 1.0f;          // q and -q are the same turn: the missing one is always positive
    uint32_t bits = static_cast<uint32_t>(big);
    for (int i = 0; i < 4; ++i) if (i != big) bits = bits << 10 | static_cast<uint32_t>(Clamp(v[i] * sign, 0.70710678f) * (511 / 0.70710678f) + 512.0f);
    return bits;
}
inline Turn UnpackTurn(uint32_t bits) {
    float v[4], sum = 0;
    const int big = static_cast<int>(bits >> 30);
    for (int i = 3; i >= 0; --i) {
        if (i == big) continue;
        v[i] = (static_cast<float>(bits & 1023) - 511.5f) * (0.70710678f / 511);
        sum += v[i] * v[i];
        bits >>= 10;
    }
    v[big] = sum < 1 ? Root(1 - sum) : 0;
    const float k = sum > 1 ? 1 / Root(sum) : 1;           // only from bytes nobody packed
    return {v[0] * k, v[1] * k, v[2] * k, v[3] * k};
}

inline void Pack(const Pose& p, uint8_t (&to)[kPoseBytes]) {
    size_t n = 0;
    const auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) to[n++] = static_cast<uint8_t>(v >> 8 * i); };
    const auto metres = [&](float v) { const int k = static_cast<int>(Clamp(v, 8.0f) * 4000); to[n++] = static_cast<uint8_t>(k); to[n++] = static_cast<uint8_t>(k >> 8); };
    to[n++] = p.inHand;
    u32(Pack(p.body));
    for (const Turn& t : p.turn) u32(Pack(t));
    for (const Shift& s : p.shift) { metres(s.x); metres(s.y); metres(s.z); }
}
inline bool Unpack(const uint8_t* from, size_t size, Pose& p) {        // any bytes give a pose that does no harm
    if (size != kPoseBytes) return false;
    size_t n = 0;
    const auto u32 = [&] { uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(from[n++]) << 8 * i; return v; };
    const auto metres = [&] { const int k = static_cast<int16_t>(from[n] | from[n + 1] << 8); n += 2; return static_cast<float>(k) / 4000; };
    p.inHand = from[n++] & 7;
    p.body = UnpackTurn(u32());
    for (Turn& t : p.turn) t = UnpackTurn(u32());
    for (Shift& s : p.shift) { s.x = metres(); s.y = metres(); s.z = metres(); }
    return true;
}

inline Turn Between(const Turn& a, const Turn& b, float k) {
    const float s = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -k : k, r = 1 - k;       // the short way round
    const Turn t{a.x * r + b.x * s, a.y * r + b.y * s, a.z * r + b.z * s, a.w * r + b.w * s};
    const float l = t.x * t.x + t.y * t.y + t.z * t.z + t.w * t.w;
    if (!(l > 1e-6f)) return b;
    const float n = 1 / Root(l);
    return {t.x * n, t.y * n, t.z * n, t.w * n};
}
inline void Between(const Pose& a, const Pose& b, float k, Pose& out) {                         // out may be a or b
    out.body = Between(a.body, b.body, k);
    for (size_t i = 0; i < kTurningCount; ++i) out.turn[i] = Between(a.turn[i], b.turn[i], k);
    const auto mix = [k](float x, float y) { return x + (y - x) * k; };
    for (size_t i = 0; i < kShiftingCount; ++i)
        out.shift[i] = {mix(a.shift[i].x, b.shift[i].x), mix(a.shift[i].y, b.shift[i].y), mix(a.shift[i].z, b.shift[i].z)};
    out.inHand = b.inHand;
}

// The left 3 x 3 of a matrix with 4 columns. Its last column stays as it is.
inline void ToMatrix(const Turn& t, float (&m)[3][4]) {
    const float x = t.x, y = t.y, z = t.z, w = t.w;
    m[0][0] = 1 - 2 * (y * y + z * z); m[0][1] = 2 * (x * y - z * w); m[0][2] = 2 * (x * z + y * w);
    m[1][0] = 2 * (x * y + z * w); m[1][1] = 1 - 2 * (x * x + z * z); m[1][2] = 2 * (y * z - x * w);
    m[2][0] = 2 * (x * z - y * w); m[2][1] = 2 * (y * z + x * w); m[2][2] = 1 - 2 * (x * x + y * y);
}
inline Turn FromMatrix(const float (&m)[3][4]) {
    const float x = 1 + m[0][0] - m[1][1] - m[2][2], y = 1 - m[0][0] + m[1][1] - m[2][2], z = 1 - m[0][0] - m[1][1] + m[2][2], w = 1 + m[0][0] + m[1][1] + m[2][2];
    const float a = m[2][1] - m[1][2], b = m[0][2] - m[2][0], c = m[1][0] - m[0][1];
    const float d = m[1][0] + m[0][1], e = m[0][2] + m[2][0], f = m[2][1] + m[1][2];
    Turn t;
    if (w >= x && w >= y && w >= z) t = {a, b, c, w};
    else if (x >= y && x >= z) t = {x, d, e, a};
    else if (y >= z) t = {d, y, f, b};
    else t = {e, f, z, c};
    const float l = t.x * t.x + t.y * t.y + t.z * t.z + t.w * t.w;
    if (!(l > 1e-9f)) return {0, 0, 0, 1};
    const float n = 1 / Root(l);
    return {t.x * n, t.y * n, t.z * n, t.w * n};
}

}  // namespace pose
}  // namespace botw
