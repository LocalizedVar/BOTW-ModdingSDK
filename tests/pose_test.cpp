// A pose has to come out of its bytes as it went in, and any bytes must give one that does no harm.
#include <cstdio>
#include <cstring>
#include <random>
#include "botw/pose.hpp"
using namespace botw;
static int g_Fails = 0;
static void Check(bool ok, const char* what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) ++g_Fails; }
static float Angle(const Turn& a, const Turn& b) {         // degrees between two turns
    const float d = std::fabs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
    return 2 * std::acos(d > 1 ? 1 : d) * 57.29578f;
}
int main() {
    std::mt19937 r(1);
    std::normal_distribution<float> g;
    const auto any = [&] { for (;;) { const Turn t{g(r), g(r), g(r), g(r)}; const float l = std::sqrt(t.x * t.x + t.y * t.y + t.z * t.z + t.w * t.w); if (l > 0.1f) return Turn{t.x / l, t.y / l, t.z / l, t.w / l}; } };
    float worst = 0, matrix = 0, shift = 0;
    bool same = true;
    for (int k = 0; k < 2000; ++k) {
        Pose p, q;
        p.body = any(); p.inHand = static_cast<uint8_t>(k & 7);
        for (Turn& t : p.turn) t = any();
        for (Shift& s : p.shift) s = {g(r), g(r), g(r)};
        uint8_t b[kPoseBytes];
        pose::Pack(p, b);
        same = same && pose::Unpack(b, sizeof(b), q) && q.inHand == p.inHand;
        for (size_t i = 0; i < kTurningCount; ++i) {
            worst = std::max(worst, Angle(p.turn[i], q.turn[i]));
            float m[3][4] = {};
            pose::ToMatrix(p.turn[i], m);
            matrix = std::max(matrix, Angle(p.turn[i], pose::FromMatrix(m)));
        }
        for (size_t i = 0; i < kShiftingCount; ++i) shift = std::max(shift, std::fabs(p.shift[i].x - q.shift[i].x));
    }
    printf("      worst turn %.3f degrees, by a matrix %.3f, shift %.5f m, %zu bytes\n", worst, matrix, shift, kPoseBytes);
    Check(same && worst < 0.4f && shift < 0.0003f, "a pose survives its bytes");
    Check(matrix < 0.1f, "a turn survives its matrix");
    bool sound = true;
    for (int k = 0; k < 20000; ++k) {
        uint8_t b[kPoseBytes];
        for (uint8_t& v : b) v = static_cast<uint8_t>(k == 0 ? 0 : k == 1 ? 255 : r());
        Pose q;
        pose::Unpack(b, sizeof(b), q);
        for (const Turn& t : q.turn) { const float l = t.x * t.x + t.y * t.y + t.z * t.z + t.w * t.w; sound = sound && l > 0.99f && l < 1.01f; }
        for (const Shift& s : q.shift) sound = sound && std::fabs(s.x) < 8.3f;
    }
    Pose q;
    uint8_t few[5] = {};
    Check(sound && !pose::Unpack(few, sizeof(few), q), "any bytes give a sound pose, too few give none");
    const Turn a{0, 0, 0, 1}, b{0, -1, 0, 0}, half = pose::Between(a, Turn{0, 0.7071068f, 0, 0.7071068f}, 0.5f);
    const Turn opposite = pose::Between(a, Turn{0, 0, 0, -1}, 0.5f), far_ = pose::Between(a, b, 0.5f);
    Check(std::fabs(Angle(a, half) - 45) < 0.1f && Angle(a, opposite) < 0.1f && far_.w == far_.w, "between two turns, the short way");
    return g_Fails != 0;
}
