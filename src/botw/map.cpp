#include "map.hpp"
#include <atomic>
#include <cstring>
#include "base/hook.hpp"
#include "base/log.hpp"
#include "proc.hpp"
#include "text.hpp"
#include "world.hpp"

namespace botw {
namespace {

// ---- stamps: where the game's menus are calculated, which is not the thread of the actors ----
struct { Stamp kind; float at[3]; } g_Stamp;               // written before g_Stamped is OnItsWay
std::atomic<Stamped> g_Stamped{Stamped::Nothing};

Stamped Put() {
    const uintptr_t map = base::Variable<uintptr_t>(game::var_MapData);
    if (!map || !Field<uint8_t>(map, game::MapData_ready)) return Stamped::Failed;
    bool room = Field<uintptr_t>(map, game::MapData_freeStamp) != 0;
    const int count = Field<int>(map, game::MapData_stampCount);
    const uintptr_t list = Field<uintptr_t>(map, game::MapData_stamps);
    if (count <= 0 || count > 1000 || !list) return Stamped::Failed;
    for (int i = 0; i < count && !room; ++i) {
        const uintptr_t stamp = Field<uintptr_t>(list, sizeof(uintptr_t) * static_cast<uint32_t>(i));
        room = stamp && !(Field<uint32_t>(stamp, game::Stamp_flags) & game::Stamp_isUsed);
    }
    if (!room) return Stamped::Full;
    // The last one is only read in 1.6.0: whether Link sets it himself.
    base::Call<void(uintptr_t, int, const float*, bool)>(game::MapAppDataMgr_placeIconByTypeAtPos)(map, static_cast<int>(g_Stamp.kind), g_Stamp.at, false);
    return Stamped::Yes;
}
base::Hook<void(uintptr_t)> g_Menus;
void OnMenus(uintptr_t manager) {
    g_Menus.original(manager);
    if (g_Stamped.load(std::memory_order_acquire) == Stamped::OnItsWay) g_Stamped.store(Put(), std::memory_order_release);
}

// ---- fast travel goes to a place with a name: we have one of our own ----
constexpr const char* kSpot = "ModdingSDKSpot";
float g_Spot[3] = {};
base::Hook<bool(uintptr_t, const Text*, float*, void*, void*)> g_Position;
bool OnPosition(uintptr_t scenes, const Text* name, float* out, void* resource, void* type) {
    if (!name || !name->characters || !out || strcmp(name->characters, kSpot)) return g_Position.original(scenes, name, out, resource, type);
    for (int i = 0; i < 3; ++i) { out[i] = g_Spot[i]; out[3 + i] = 0; }      // the place, and how it is turned
    return true;
}
// Version 1.6.0 finds the manager by itself.
base::Hook<bool(const Text*, float*, void*, void*)> g_Position160;
bool OnPosition160(const Text* name, float* out, void* resource, void* type) {
    if (!name || !name->characters || !out || strcmp(name->characters, kSpot)) return g_Position160.original(name, out, resource, type);
    return OnPosition(0, name, out, resource, type);
}

// On his way there: from startWarpDemo until he was gone and is back. The game asks for g_Spot somewhere in between.
constexpr unsigned kDeparts = 600;                         // frames until he has to be gone, or the game hasn't begun it
unsigned g_Departs = 0;
bool g_Away = false;
void Travel() {
    Matrix at;
    if (!Link(at)) { g_Away = g_Departs != 0; return; }
    if (g_Away) g_Departs = 0;
    else if (g_Departs) --g_Departs;
    g_Away = false;
}

unsigned g_Hold = 0;                                       // frames he is still held at g_Spot
void Hold() {
    Travel();
    if (!g_Hold) return;
    Matrix at;
    if (!Link(at)) { g_Hold = 0; return; }                 // a loading screen: when he is back it is another map, or another save
    --g_Hold;
    for (int i = 0; i < 3; ++i) at.m[i][3] = g_Spot[i];
    MoveLink(at);
}

bool Started() {
    static bool s_Said = false;
    if (g_Menus.original) return true;
    if (!s_Said) base::Log("botw/map.hpp: StartMap() is missing in ModMain()");
    s_Said = true;
    return false;
}

}  // namespace

void StartMap() {
    if (g_Menus.original) return;
    g_Menus.Set(game::Manager_calcFrame, OnMenus);
    if (game::Has(game::kOtherArguments)) g_Position160.Set(game::SceneMgr_getMapPosition, OnPosition160);
    else g_Position.Set(game::SceneMgr_getMapPosition, OnPosition);
    StartWorld();
    OnFrame(Hold);
}

bool PutStamp(Stamp kind, float x, float y, float z) {
    if (!Started() || g_Stamped.load(std::memory_order_acquire) == Stamped::OnItsWay || !Sane(x, y, z)) return false;
    g_Stamp = {kind, {x, y, z}};
    g_Stamped.store(Stamped::OnItsWay, std::memory_order_release);
    return true;
}
Stamped LastStamp() { return g_Stamped.load(std::memory_order_acquire); }

bool MayTravel() { return !base::Call<bool()>(game::isWarpProhibited)(); }

bool Warp(float x, float y, float z) {
    Matrix at;
    if (!Started() || g_Departs || !Link(at) || !Sane(x, y, z)) return false;
    const float dx = x - at.X(), dy = y - at.Y(), dz = z - at.Z(), way = dx * dx + dy * dy + dz * dz;
    const bool isFar = way > 1000.0f * 1000.0f;
    if (isFar && (strcmp(MapType(), "MainField") || !(g_Position.original || g_Position160.original))) return false;
    g_Spot[0] = x; g_Spot[1] = y; g_Spot[2] = z;
    if (!isFar) {
        g_Hold = way > 150.0f * 150.0f ? 90 : 20;
        return true;
    }
    g_Hold = 0;
    g_Departs = kDeparts;
    // The square it is on, "MainField/E-6": columns A to J from the west, rows 1 to 8 from the north, a kilometre each.
    const auto cell = [](float v, int count) { const int n = static_cast<int>(v / 1000.0f); return v < 0 ? 0 : n >= count ? count - 1 : n; };
    static char s_Square[] = "MainField/A-1";
    s_Square[10] = static_cast<char>('A' + cell(x + 5000.0f, 10));
    s_Square[12] = static_cast<char>('1' + cell(z + 4000.0f, 8));
    base::Call<void(const char*, const char*, void*)>(game::startWarpDemo)(s_Square, kSpot, nullptr);
    return true;
}

}  // namespace botw
