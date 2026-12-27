// ui::Inspector on a PC: what is around Link, made of memory, and what the list then says.
#include <windows.h>
#undef min
#undef max
#undef near
#undef far
#include <atomic>
#include <string>
#include <vector>
#define private public                                     // the lists it draws
#include "ui/inspector.hpp"
#undef private
#include "ui/inspector.cpp"

// ---- the console and the game ----
struct Body { alignas(16) uint8_t bytes[0x1000]; const char* name; int life; };
static uint8_t* g_Memory;
static uint8_t g_System[0x400];
static std::vector<Body*> g_Bodies;
static uint64_t g_Held = 0, g_Hidden = 0;
static bool g_LinkThere = true;
static uintptr_t Address(const void* p) { return reinterpret_cast<uintptr_t>(p); }
template <class T> static void Put(void* object, uint32_t at, T value) { memcpy(static_cast<uint8_t*>(object) + at, &value, sizeof(value)); }
namespace base {
bool FilesReady() { return true; }
bool ReadWhole(const char*, void*, size_t, size_t&) { return false; }
bool IsMissing(const char*) { return true; }
namespace pad {
bool Held(Button b) { return (g_Held & Mask(b)) != 0; }
void Hide(uint64_t buttons, unsigned) { g_Hidden |= buttons; }
}  // namespace pad
}  // namespace base
namespace botw {
uintptr_t LinkActor() { return g_LinkThere ? Address(g_Bodies[0]) : 0; }
const char* NameOf(uintptr_t actor) { return reinterpret_cast<const Body*>(actor)->name; }
bool InPicture(float, float, float, float& across, float& up, float& metres) { across = up = metres = 0; return true; }
unsigned FlagCount(bool) { return 0; }
FlagNow FlagAt(bool, unsigned) { return {}; }
}  // namespace botw

static int* Life(uintptr_t actor) {
    int& life = reinterpret_cast<Body*>(actor)->life;
    return life < 0 ? nullptr : &life;
}
static Body& Add(const char* name, float metres, int life = -1) {
    static uintptr_t s_Functions[0x400];
    s_Functions[game::Actor_getLife / 8] = reinterpret_cast<uintptr_t>(&Life);
    Body& b = *new Body{{}, name, life};
    Put(b.bytes, 0, Address(s_Functions));
    Put(b.bytes, game::BaseProc_state, uint8_t{game::kStateCalc});
    Put(b.bytes, game::Actor_matrix + 12, 100 + metres);   // X
    g_Bodies.push_back(&b);
    return b;
}
static void Join() {                                       // all of them in the game's list
    constexpr int kNode = 0x800;
    Put(g_System, game::ActorSystem_nodeAt, kNode);
    uint8_t* last = g_System + game::ActorSystem_list;
    for (Body* b : g_Bodies) {
        Put(last, 8, Address(b->bytes) + kNode);
        last = b->bytes + kNode;
    }
    Put(last, 8, Address(g_System) + game::ActorSystem_list);
}

int main() {
    using base::pad::Button;
    using base::pad::Mask;
    setvbuf(stdout, nullptr, _IONBF, 0);
    g_Memory = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x3000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    base::g_Main = Address(g_Memory);
    Put(g_Memory, game::var_ActorSystem, Address(g_System));

    static ui::Inspector in;
    const auto look = [&](uint64_t held, int frames) { for (g_Held = held; frames; --frames) in.Look(); };
    const auto of = [&](const char* name) {
        for (unsigned i = 0; i < in.m_Mine.count; ++i) if (!strcmp(in.m_Mine.actors[i].name, name)) return &in.m_Mine.actors[i];
        return static_cast<decltype(&in.m_Mine.actors[0])>(nullptr);
    };
    static const char* const kKinds[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N"};
    Add("Link", 0);
    Add("Armor", 0.05f);
    for (int i = 0; i < 10; ++i) Add("Apple", 150);
    for (const char* kind : kKinds) Add(kind, 20);
    Add("Apple", 1);
    Add("Bokoblin", 5, 52);
    Add("Bokoblin", 3, 13);
    Add("Far", 500);
    Put(Add("Asleep", 2).bytes, game::BaseProc_state, uint8_t{2});
    Join();

    look(Mask(Button::Down), 3);
    Check(!in.Shown() && !g_Hidden, "one button alone does nothing");
    look(Mask(Button::Down) | Mask(Button::Y), 6);
    Check(in.Shown() && g_Hidden == Mask(Button::Y), "both show it, once, and Link hears nothing of it");
    const auto* apple = of("Apple");
    const auto* enemy = of("Bokoblin");
    Check(in.m_Mine.count == 14 && in.m_Mine.all == g_Bodies.size() - 2, "as many as there is room for, and how many there are");
    Check(apple == in.m_Mine.actors && apple->same == 11 && apple->metres > 0.99f && apple->metres < 1.01f,
          "the nearest comes first, and all of its name count");
    Check(enemy && enemy->life == 13 && enemy->same == 2, "the nearer of two, with its life");
    Check(!of("Armor") && !of("Far") && !of("Asleep") && !of("Link"), "not what he wears, what is far away or asleep, or himself");
    g_LinkThere = false;
    look(0, 3);
    Check(in.Shown() && in.m_Mine.count == 14, "without Link it stands still");
    g_LinkThere = true;
    look(Mask(Button::Down) | Mask(Button::Y), 1);
    Check(!in.Shown(), "and away again");
    return g_Fails != 0;
}
