#include "world.hpp"
#include <initializer_list>
#include "base/hook.hpp"
#include "base/list.hpp"
#include "base/log.hpp"
#include "base/system.hpp"
#include "proc.hpp"
#include "text.hpp"

namespace nn::oe { void FinishStartupLogo(); }

namespace botw {
namespace {

constexpr unsigned kMost = 32;
void (*g_Functions[kMost])() = {};
unsigned g_Count = 0;

base::Hook<void(void*)> g_Calc;
base::Hook<void(uintptr_t)> g_LinkMoves;
uintptr_t g_Link = 0;
uint32_t g_Frame = 1, g_LinkSeen = 0;              // the game's frames, and in which one he moved last; 0 never
Matrix g_LinkAt{};

void OnCalc(void* manager) {
    __atomic_fetch_add(&g_Frame, 1u, __ATOMIC_RELAXED);
    for (unsigned i = 0; i < g_Count; ++i) g_Functions[i]();
    g_Calc.original(manager);
}

void OnLinkMoves(uintptr_t player) {
    g_LinkMoves.original(player);
    if (!player) return;
    g_LinkAt = *reinterpret_cast<const Matrix*>(player + game::Actor_matrix);
    g_Link = player;
    __atomic_store_n(&g_LinkSeen, __atomic_load_n(&g_Frame, __ATOMIC_RELAXED), __ATOMIC_RELEASE);
}

// The hook on Link stops being called while he is away. Counted in frames, not in time: one slow frame doesn't make him go.
bool LinkSeen() {
    constexpr uint32_t kFramesWithout = 8;     // about a quarter of a second
    const uint32_t seen = __atomic_load_n(&g_LinkSeen, __ATOMIC_ACQUIRE);
    return seen && __atomic_load_n(&g_Frame, __ATOMIC_RELAXED) - seen <= kFramesWithout;
}

// Sine and cosine; no maths library is linked.
void SineCosine(float a, float& s, float& c) {
    constexpr float kPi = 3.14159265f;
    a -= static_cast<float>(static_cast<int>(a / (2 * kPi))) * 2 * kPi;
    if (a > kPi) a -= 2 * kPi;
    if (a < -kPi) a += 2 * kPi;
    float sign = 1;
    if (a > kPi / 2) { a = kPi - a; sign = -1; } else if (a < -kPi / 2) { a = -kPi - a; sign = -1; }
    const float q = a * a;
    s = a * (1 - q / 6 * (1 - q / 20 * (1 - q / 42 * (1 - q / 72))));
    c = sign * (1 - q / 2 * (1 - q / 12 * (1 - q / 30 * (1 - q / 56 * (1 - q / 90)))));
}

base::List<bool (*)()> g_Wait;
// Asks the mods. The first time one wants to wait, its pictures get shown: both are things the game does itself a little later.
bool Waits() {
    bool waits = false;
    for (const auto wait : g_Wait) waits = wait() || waits;
    if (!waits) return false;
    static bool s_Shown = false;
    if (s_Shown) return true;
    s_Shown = true;
    if (const uintptr_t f = base::Variable<uintptr_t>(game::var_Framework)) {
        uint8_t& done = Field<uint8_t>(f, game::Framework_done);
        if (!(done & 1 << 3)) { nn::oe::FinishStartupLogo(); done |= 1 << 3; }                  // the system takes its launch picture away
        Field<uint8_t>(f, game::Framework_showsPictures) = 1;                                   // so far pictures were drawn, but not shown
    }
    return true;
}

base::Hook<bool()> g_StillLoading;
bool OnStillLoading() {
    static bool s_Loaded = false;                          // the game's own answer; it isn't asked twice
    if (!s_Loaded && g_StillLoading.original()) return true;
    s_Loaded = true;
    return Waits();
}
// Where that question is a part of the task that asks it (1.6.0), the task stands still instead.
base::Hook<void(uintptr_t)> g_RootTask;
void OnRootTask(uintptr_t task) {
    if (Field<uint8_t>(task, game::RootTask_state) == game::kRootTaskLoaded && Waits()) return;
    g_RootTask.original(task);
}

}  // namespace

bool Sane(float x, float y, float z) {
    for (float v : {x, y, z}) if (!(v > -20000.0f && v < 20000.0f)) return false;
    return true;
}

Matrix Standing(float x, float y, float z, float turn) {
    float s, c;
    SineCosine(turn, s, c);
    return {{{c, 0, s, x}, {0, 1, 0, y}, {-s, 0, c, z}}};
}

void StartWorld() {
    if (g_Calc.original) return;
    g_Calc.Set(game::BaseProcMgr_calc, OnCalc);
    g_LinkMoves.Set(game::Player_updateMtxFromPhysics, OnLinkMoves);
}

void HoldStart(bool (*wait)()) {
    g_Wait.Add(wait);
    g_StillLoading.Set(game::PreInitialize_stillLoading, OnStillLoading);
    g_RootTask.Set(game::RootTask_calc, OnRootTask);
}

void OnFrame(void (*f)()) {
    if (g_Count < kMost) g_Functions[g_Count++] = f;
    else base::Log("botw::OnFrame: no room");
}

bool Link(Matrix& out) {
    if (!LinkSeen() || !Sane(g_LinkAt.X(), g_LinkAt.Y(), g_LinkAt.Z())) return false;
    out = g_LinkAt;
    return true;
}

uintptr_t LinkActor() { return LinkSeen() && Sane(g_LinkAt.X(), g_LinkAt.Y(), g_LinkAt.Z()) ? g_Link : 0; }

bool MoveLink(const Matrix& to) {
    if (!LinkSeen()) return false;
    // What the two are for isn't known. Only tried with true.
    base::Call<void(uintptr_t, const Matrix*, bool, bool)>(game::Player_setMtx)(g_Link, &to, true, true);
    return true;
}

float TurnOf(const Matrix& m) {
    constexpr float kPi = 3.14159265f;
    const float s = m.m[0][2], c = m.m[2][2], as = s < 0 ? -s : s, ac = c < 0 ? -c : c;
    if (!(as + ac > 0.0001f)) return 0;
    const float q = as < ac ? as / ac : ac / as, k = q * q;     // the arc tangent of 0 to 1, right to 0.001
    float a = q * (0.99921f + k * (-0.32117f + k * (0.14626f - k * 0.03899f)));
    if (as >= ac) a = kPi / 2 - a;
    if (c < 0) a = kPi - a;
    return s < 0 ? -a : a;
}

const char* MapType() {
    const char* s = base::Variable<Text>(game::text_CurrentMapType).characters;
    return s ? s : "";
}

const char* MapName() {
    const char* s = base::Variable<Text>(game::text_CurrentMapName).characters;
    return s ? s : "";
}

bool InPicture(float x, float y, float z, float& across, float& up, float& metres) {
    const uintptr_t mgr = base::Variable<uintptr_t>(game::var_CameraMgr);
    const int which = mgr ? Field<int>(mgr, game::CameraMgr_current) : -1;
    const uintptr_t camera = which == 0 || which == 1 ? Field<uintptr_t>(mgr, game::CameraMgr_cameras + 8 * static_cast<unsigned>(which)) : 0;
    if (!camera) return false;
    const float* v = &Field<const float>(camera, game::Camera_view);
    const float* p = &Field<const float>(mgr, game::CameraMgr_projection + game::Projection_matrix);
    const float cx = v[0] * x + v[1] * y + v[2] * z + v[3], cy = v[4] * x + v[5] * y + v[6] * z + v[7];
    metres = -(v[8] * x + v[9] * y + v[10] * z + v[11]);
    if (!(metres > 0.3f)) return false;
    across = p[0] * cx / metres;
    up = p[5] * cy / metres;
    return true;
}

}  // namespace botw
