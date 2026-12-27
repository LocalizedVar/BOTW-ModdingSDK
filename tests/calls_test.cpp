// The calls into the game on a PC: the game is a piece of memory, and its functions are jumps to the ones below. Only in the column of 1.9.0.
#include <windows.h>
#undef min
#undef max
#include <climits>
#include <cmath>
#include <map>
#include <string>
// Each file has names of its own that others have, too.
#define g_Calc g_WorldCalc
#define OnCalc OnWorldCalc
#define Sane SaneMatrix
#define kMost kMostFunctions
#include "botw/world.cpp"
#undef kMost
#undef Sane
#undef OnCalc
#undef g_Calc
#include "botw/actors.cpp"
#include "botw/flags.cpp"
#include "botw/link.cpp"
#include "botw/map.cpp"
#include "botw/puppet.cpp"
#define kMost kMostTwins
#include "botw/link_twin.cpp"
#undef kMost
#define g_Calc g_ClockCalc
#define OnCalc OnClockCalc
#include "botw/clock.cpp"
#undef OnCalc
#undef g_Calc
#include "botw/weather.cpp"
#define Name ChestName
#define Tell TellChest
#include "botw/chests.cpp"
#undef Tell
#undef Name

// ---- the console ----
static uint64_t g_Now = base::kTicksPerSecond;
namespace base {
uint64_t Ticks() { return g_Now; }
bool WatchPlace(uint32_t, void (*)(Registers&), uint16_t) { return true; }
namespace detail {
bool Refuse(uint32_t) { return false; }
bool Redirect(uint32_t, void*, void*& original) {
    original = reinterpret_cast<void*>(+[](void*, void*, void*) {});       // the game's own function does nothing here
    return true;
}
bool ReplaceSlot(uint32_t, void*) { return true; }
}  // namespace detail
}  // namespace base
namespace nn::oe { void FinishStartupLogo() {} }

// ---- the game ----
static uint8_t* g_Memory;
template <class F> static void Function(uint32_t at, F* f) {               // mov rax, f; jmp rax
    uint8_t* const p = g_Memory + at;
    const uint8_t code[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(p, code, sizeof(code));
    memcpy(p + 2, &f, 8);
}
template <class T> static void Put(void* object, uint32_t at, T value) { memcpy(static_cast<uint8_t*>(object) + at, &value, sizeof(value)); }
static uintptr_t Address(const void* p) { return reinterpret_cast<uintptr_t>(p); }

static std::map<std::string, int> g_Save, g_Written;       // what is written can be read two frames later
static std::map<std::string, int> g_Between;
static uint8_t g_Player[0x2000], g_Info[0x1000];
static uintptr_t g_Table[0x200];                           // the functions of every object here
static int g_Life = 12;
static bool g_LinkIsThere = true;
static botw::Matrix g_Moved;
static unsigned g_Moves = 0;

static void Frame() {
    g_Now += base::kTicksPerSecond / 30;
    g_Save = g_Between;
    g_Between = g_Written;
    botw::OnWorldCalc(nullptr);
    if (g_LinkIsThere) botw::OnLinkMoves(Address(g_Player));
}
static void Load(std::map<std::string, int> save) { g_Save = g_Between = g_Written = std::move(save); }
static void Frames(int n) { while (n--) Frame(); }
static void Place(float x, float y, float z) { Put(g_Player, game::Actor_matrix, botw::Standing(x, y, z, 0)); }

static constexpr uintptr_t kSet = 0x5e7;                   // stands for the set of flags the game reads from

static void Begin() {
    g_Memory = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x3000000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    base::g_Main = Address(g_Memory);
    static uint8_t s_Slots[0x100];
    for (uint32_t slot : {uint32_t{game::slot_SafeStringVtable}, uint32_t{game::slot_InstParamPackVtable}}) Put(g_Memory, slot, Address(s_Slots));
    Function(game::TriggerParam_getBool, +[](uintptr_t set, bool* to, const botw::Text* name, bool checked) {
        if (set != kSet || checked) return false;          // checked: flags of quests can't be read
        *to = g_Save[name->characters] != 0;
        return true;
    });
    Function(game::setBoolByKey, +[](bool v, const botw::Text* name, bool) { g_Written[name->characters] = v; return true; });
    Function(game::TriggerParam_getS32, +[](uintptr_t set, int* to, const botw::Text* name, bool checked) {
        if (set != kSet || checked) return false;
        *to = g_Save[name->characters];
        return true;
    });
    static uint8_t s_Flags[0x1000];
    static uintptr_t s_Set = kSet;
    Put(g_Memory, game::var_GdtManager, Address(s_Flags));
    Put(s_Flags, game::GdtManager_sets + 8, Address(&s_Set));
    Function(game::setS32ByKey, +[](int v, const botw::Text* name, bool) { g_Written[name->characters] = v; return true; });
    Function(game::Player_setMtx, +[](uintptr_t, const botw::Matrix* to, bool, bool) { g_Moved = *to; ++g_Moves; });
    Put(g_Player, 0, Address(g_Table));
    g_Table[game::Actor_getLife / 8] = Address(reinterpret_cast<void*>(+[](uintptr_t) { return &g_Life; }));
    Put(g_Memory, game::var_PlayerInfo, Address(g_Info));
    Put(g_Info, game::PlayerInfo_maxLife, 20.0f);
    Place(0, 0, 0);
    botw::StartWorld();
}

static void RupeesTest() {
    using namespace botw;
    Load({{"CurrentRupee", 100}});
    Frames(20);
    Check(AddRupees(5) && Rupees() == 105 && AddRupees(5) && Rupees() == 110 && g_Save["CurrentRupee"] == 100, "rupees count at once");
    Frames(20);
    Check(Rupees() == 110 && g_Save["CurrentRupee"] == 110, "... and reach the save");
    Check(!AddRupees(-111) && !AddRupees(INT_MIN) && Rupees() == 110 && AddRupees(-110) && Rupees() == 0, "no more is taken than he has");
    Frames(20);
    AddRupees(INT_MAX);
    AddRupees(INT_MAX);
    Check(Rupees() == 999999, "no more than fit");
    bool all = true;
    for (int by : {-50, 50, 7}) {
        Load({{"CurrentRupee", 100}});
        Frames(20);
        for (int i = 0; i < 90; ++i) {
            all = all && AddRupees(1);
            if (i == 30) g_Written["CurrentRupee"] += by;
            Frame();
        }
        Frames(20);
        const int off = g_Save["CurrentRupee"] - (190 + by);
        all = all && off >= -1 && off <= 1 && Rupees() == g_Save["CurrentRupee"];      // which of the two came first can't be seen: off by one of our steps
    }
    Check(all, "one every frame, and what the game gives or takes meanwhile counts, too");
    for (int late = 0; late < 5; ++late) {
        Load({{"CurrentRupee", 100}});
        Frames(20);
        all = all && AddRupees(10);
        Frames(late);
        g_Written["CurrentRupee"] -= 50;
        Frames(20);
        all = all && Rupees() == 60 && g_Save["CurrentRupee"] == 60;
    }
    Check(all, "... also just after the only one");
    Load({{"CurrentRupee", 100}});
    AddRupees(10);
    g_LinkIsThere = false;
    Frames(3);
    Load({{"CurrentRupee", 5000}});
    Frames(20);
    g_LinkIsThere = true;
    Frames(2);
    Check(Rupees() == 5000 && g_Written["CurrentRupee"] == 5000, "another save has its own");
}

static void HeartsTest() {
    using namespace botw;
    Check(MostHearts() == 20 && SetHearts(99) && g_Life == 20 && SetHearts(-3) && g_Life == 1 && SetHearts(7) && Hearts() == 7, "hearts, from 1 to the most");
    static int s_Most = 0;
    Function(game::PlayerInfo_setMaxHeartValue, +[](uintptr_t, int v) {
        s_Most = v;
        Put(g_Info, game::PlayerInfo_maxLife, 1.0f * v);
    });
    Check(!SetMostHearts(0) && !SetMostHearts(6) && !SetMostHearts(124) && SetMostHearts(4) && s_Most == 4 && Hearts() == 4,
          "whole ones only, and no more than that");
    g_Life = 0;
    Check(!SetHearts(4) && Hearts() == 0, "who has none left stays down");
    const bool before = Gliding();
    g_Player[game::Player_gliding] = game::kGliding;
    Check(!before && Gliding(), "the paraglider is out");
    g_Player[game::Player_gliding] = 0;
    g_Life = 12;
}

static void MapTest() {
    using namespace botw;
    Text& type = base::Variable<Text>(game::text_CurrentMapType);
    type.characters = "MainField";
    Check(!PutStamp(Stamp::Star, 0, 0, 0) && !Warp(5, 0, 0) && LastStamp() == Stamped::Nothing, "without StartMap() there is no stamp and no travelling");
    StartMap();
    StartMap();
    Frames(2);
    g_Moves = 0;
    Check(Warp(200, 5, -3), "to a place that isn't far");
    Frames(10);
    Check(g_Moves == 10 && g_Moved.X() == 200 && g_Moved.Y() == 5 && g_Moved.Z() == -3, "he is held there");
    g_LinkIsThere = false;
    Frames(100);
    const unsigned moves = g_Moves;
    type.characters = "CDungeon";
    g_LinkIsThere = true;
    Frames(100);
    Check(moves < 20 && g_Moves == moves, "after a loading screen he isn't held any more");
    Check(!Warp(3000, 0, 0) && !Warp(NAN, 0, 0) && !Warp(0, 30000, 0), "no travelling far inside, nor to where nothing is");

    type.characters = "MainField";
    static std::string s_Square, s_Spot;
    Function(game::startWarpDemo, +[](const char* square, const char* spot, void*) { s_Square = square; s_Spot = spot; });
    const auto square = [](float x, float z) { s_Square.clear(); return Warp(x, 100, z) ? s_Square.substr(10) : "none"; };
    Place(9000, 0, 9000);
    Frame();
    Check(square(-4999, -3999) == "A-1" && square(-1, -1) == "E-4" && square(0, 0) == "F-5" && square(4999, 3999) == "J-8" &&
          square(-6000, -5000) == "A-1" && square(5500, 4500) == "J-8", "the square of the map, at its edges, too");
    float at[6] = {};
    const Text spot(s_Spot.c_str()), other("Somewhere");
    Check(OnPosition(0, &spot, at, nullptr, nullptr) && at[0] == 5500 && at[1] == 100 && at[2] == 4500 && at[4] == 0, "the game asks where that is");
    Place(0, 0, 0);
    Frame();

    static uint8_t map[0x4000], stamps[3][0x100];
    static uintptr_t list[3];
    static int s_Put = 0;
    for (int i = 0; i < 3; ++i) list[i] = Address(stamps[i]);
    Function(game::MapAppDataMgr_placeIconByTypeAtPos, +[](uintptr_t, int kind, const float* p, bool) { s_Put = kind * 1000 + static_cast<int>(p[0]); });
    Put(g_Memory, game::var_MapData, Address(map));
    const auto put = [] {
        const bool can = PutStamp(Stamp::Star, 7, 8, 9), twice = PutStamp(Stamp::Pot, 1, 1, 1);
        OnMenus(0);
        return can && !twice;
    };
    Check(put() && LastStamp() == Stamped::Failed, "a stamp before the map is ready");
    Put(map, game::MapData_ready, uint8_t{1});
    Put(map, game::MapData_stampCount, 3);
    Put(map, game::MapData_stamps, Address(list));
    Put(map, game::MapData_freeStamp, uintptr_t{0});
    for (auto& s : stamps) Put(s, game::Stamp_flags, uint32_t{game::Stamp_isUsed});
    Check(put() && LastStamp() == Stamped::Full && !s_Put, "a map that is full");
    Put(stamps[2], game::Stamp_flags, 0u);
    Check(put() && LastStamp() == Stamped::Yes && s_Put == 0x1f * 1000 + 7, "a stamp is put, one at a time");
    Check(!PutStamp(Stamp::Star, NAN, 0, 0) && LastStamp() == Stamped::Yes, "not where nothing is");
}

static void ClockTest() {
    using namespace botw;
    static uint8_t clock[0x400];
    Check(Hour() == -1 && !SetHour(5), "no clock yet");
    StartClock();
    OnClockCalc(Address(clock));
    const auto next = [] { return Field<float>(Address(clock), game::TimeMgr_next); };
    Check(SetHour(0) && next() == 0 && SetHour(11) && next() == 165 && !SetHour(11.5f), "not after 11 while the story begins");
    Put(clock, game::TimeMgr_isFree, uint8_t{1});
    Check(SetHour(23.5f) && next() == 352.5f && !SetHour(24) && !SetHour(-1) && !SetHour(NAN) && next() == 352.5f, "from 0 to 24");
    static float s_Waited = -1, s_Passed = -1;
    const auto passTo = +[](uintptr_t, float time) { s_Passed = time; };
    Function(game::TimeMgr_passTo, passTo);
    Check(PassTo(6) && s_Passed == 90 && !PassTo(24) && !PassTo(NAN), "time passes as if he had waited");
    OnWait([](float hour) { s_Waited = hour; });
    g_PassTo.original = passTo;
    Check(PassTo(5) && s_Passed == 75 && s_Waited == -1, "that is no waiting of his own");
    OnPassTo(Address(clock), 315);
    Check(s_Waited == 21 && s_Passed == 315, "when he waits at a fire, the mod is told");
    Check(!ClockRuns(), "it stands still in a talk");
    Put(clock, game::TimeMgr_runs, uint8_t{1});
    Check(ClockRuns(), "and goes on afterwards");
}

static void WeatherTest() {
    using namespace botw;
    static uint8_t world[0x800], weather[0x400];
    static uintptr_t parts[8];
    Check(WeatherNow() == Weather::Unknown && Climate() == -1 && !AskForWeather(Weather::Rain), "no world yet, no weather");
    base::Variable<uintptr_t>(game::var_WorldMgr) = Address(world);
    Check(WeatherNow() == Weather::Unknown, "nor before it has its parts");
    parts[3] = Address(weather);
    Put(world, game::WorldMgr_parts, Address(parts));
    Put(world, game::WorldMgr_climate, 9);
    Put(weather, game::WeatherMgr_now, uint8_t{3});
    Check(WeatherNow() == Weather::HeavyRain && Climate() == 9, "the weather and the climate");
    Check(AskForWeather(Weather::Snow) && world[game::WorldMgr_asked] == 4 && world[game::WorldMgr_askedFrames] == 4, "another weather is asked for");
    Check(!AskForWeather(Weather::Unknown) && world[game::WorldMgr_asked] == 4, "but none that doesn't exist");
    Put(world, game::WorldMgr_askedByScene, uint8_t{1});
    Check(!AskForWeather(Weather::Clear) && world[game::WorldMgr_asked] == 4, "a cutscene keeps its own");
}

// ---- chests ----
static int g_ToOpened = 0, g_Answers = 0;
static botw::May g_Answer = botw::May::Yes;
struct Chest {
    uint8_t actor[0x1000] = {}, ai[0x400] = {};
    std::string flag;
    explicit Chest(uint32_t number) : flag("MainField_TBox_Field_Stone_" + std::to_string(number)) {
        Put(actor, game::Actor_name, "TBox_Field_Stone");
        Put(actor, game::Actor_hash, number);
        Put(ai, game::TreasureBox_actor, Address(actor));
    }
    uint8_t& Touched() { return ai[game::TreasureBox_touched]; }
    int Calc() { g_ToOpened = 0; botw::OnCalc(Address(ai)); return g_ToOpened; }
};
static void ChestsTest() {
    using namespace botw;
    Function(game::TreasureBox_changeToOpened, +[](uintptr_t) { ++g_ToOpened; });
    static std::string s_Told;
    StartChests([](const char* chest, const char*) { s_Told += chest; });
    static Chest one(3063385243u), two(77);
    Load({});
    OpenChest(one.flag.c_str());
    int changed = 0;
    for (int i = 0; i < 10; ++i) { changed += one.Calc() + two.Calc(); Frame(); }
    Check(changed == 1 && s_Told.empty() && ChestOpened(one.flag.c_str()), "a chest that is here is changed once; nobody is told");
    OpenChest(two.flag.c_str());
    Frames(30);
    Load({});
    Check(!two.Calc(), "another save, in which it is closed: it stays closed");
    two.Touched() = 1;
    two.Calc();
    Load({{two.flag, 1}});
    Check(!two.Calc(), "... and when Link opens it there, he gets what is in it");
    two.Touched() = 0;

    static Chest asked(5);
    AskBeforeChests([](const char*) { ++g_Answers; return g_Answer; });
    asked.Calc();
    const bool notYet = !g_Answers;
    asked.Touched() = 1;
    g_Answer = May::Wait;
    asked.Calc(); asked.Calc();
    const bool waits = g_Answers == 2 && asked.Touched();
    g_Answer = May::Yes;
    asked.Calc(); asked.Calc();
    Check(notYet && waits && g_Answers == 3 && asked.Touched(), "asked until the answer is Yes, and then no more");
    asked.Touched() = 0;
    asked.Calc();
    asked.Touched() = 1;
    g_Answer = May::No;
    Check(asked.Calc() == 1 && !asked.Touched(), "No: it opens, and he gets nothing");
    AskBeforeChests(nullptr);
    asked.Touched() = 1;
    Check(!asked.Calc() && asked.Touched() && g_Answers == 4, "nobody asks any more");
}

static int g_Asked = 0;
static void AskingTest() {
    using namespace botw;
    static uint8_t actor[0x1000], ai[0x100];
    Put(ai, game::Ai_actor, Address(actor));
    OnGone([](uintptr_t) { ++g_Asked; });
    AskBeforeThinking([](uintptr_t) { ++g_Asked; return false; });
    AskBeforeDrops([](uintptr_t) { ++g_Asked; return false; });
    AskBeforeBowTime([] { ++g_Asked; return false; });
    AskBeforeFlurryRush([] { ++g_Asked; return false; });
    SlowHook.original = [](uintptr_t) { return true; };
    const auto all = [&] {
        g_Asked = 0;
        Put(g_Player, game::Player_flurryAsked, uint8_t{1});
        Killed(Address(actor), 0); Taken(Address(actor)); Think(Address(ai)); Drops(0, Address(actor), false); Rush(Address(g_Player));
        return Slow(Address(g_Player)) && Field<uint8_t>(Address(g_Player), game::Player_flurryAsked);
    };
    Check(!all() && g_Asked == 6, "a mod is asked, and its no counts");
    OnGone(nullptr); AskBeforeThinking(nullptr); AskBeforeDrops(nullptr); AskBeforeBowTime(nullptr); AskBeforeFlurryRush(nullptr);
    Check(all() && !g_Asked, "without anyone to ask it is a yes");
    HoldStart(nullptr);
    Check(!Waits(), "nothing holds the start");
}

// ---- puppets: the game makes one when told to ----
struct Made { int status = 0; uint8_t rest[0x100] = {}; };
struct Body { uint8_t bytes[0x2000] = {}; };
static std::map<botw::ProcHandle*, const char*> g_Making;
static std::map<botw::ProcHandle*, Made> g_Units;
static uint8_t g_LinkData[0x100];                             // what the game keeps for the last actor's link
static int g_Deleted = 0;
static bool g_Refuses = false;
static void Arrive() { for (auto& u : g_Units) u.second.status = game::kUnitReady; }

static void PuppetsTest() {
    using namespace botw;
    static uint8_t s_Heaps[0x100];
    static Body body;
    Put(g_Memory, game::var_ActorCreator, Address(s_Heaps));
    Put(g_Memory, game::var_ActorHeaps, Address(s_Heaps));
    Function(game::ActorCreator_requestCreateActor, +[](uintptr_t, const char* name, uintptr_t, ProcHandle* h, void*, void*, int) {
        if (g_Refuses) return false;
        g_Making[h] = name;
        g_Units[h] = {};
        h->unit = Address(&g_Units[h]);
        return true;
    });
    Function(game::BaseProcHandle_releaseAndWake, +[](ProcHandle* h) { g_Making.erase(h); h->unit = 0; return Address(&body); });
    Function(game::BaseProcLink_acquire, +[](ProcLink* l, uintptr_t actor, bool) {
        Put(g_LinkData, game::BaseProcLinkData_id, 5);
        Put(g_LinkData, game::BaseProcLinkData_proc, actor);
        *l = {Address(g_LinkData), 5, false};
        return true;
    });
    Function(game::BaseProc_deleteLater, +[](uintptr_t, int) { ++g_Deleted; return true; });
    Put(body.bytes, game::BaseProc_state, uint8_t{game::kStateCalc});
    const auto arrives = [](Puppet& p) { Arrive(); p.Update(); };

    static Puppet p;
    Check(p.Make("A", {}) && !p.Make("A", {}) && p.OnItsWay() && !p.Here(), "a puppet is on its way");
    arrives(p);
    Check(p.Here() && !p.OnItsWay(), "there it is");
    p.Leave();
    Check(!p.Here() && !g_Deleted && p.Make("B", {}), "it is left to the game, and another one can be made");
    p.Leave();
    arrives(p);
    Check(!p.Here() && !p.OnItsWay() && !g_Deleted && p.Make("C", {}), "left while it was on its way: it isn't taken hold of");
    p.Remove();
    arrives(p);
    Check(!p.Here() && g_Deleted == 1, "removed while it was on its way: it is deleted");

    static uint8_t s_Menu[0x100];
    Put(g_Memory, game::var_OnUiActorMgr, Address(s_Menu));
    Put(s_Menu, game::OnUiActorMgr_link, Address(&body));
    static LinkTwin twins[40];
    int made = 0;
    for (int round = 0; round < 3; ++round)
        for (LinkTwin& t : twins) {
            made += t.Make({});
            t.Remove();
            Arrive();
            t.Update();
        }
    Check(made == 120, "a second Link that is gone makes room for another");
    made = 0;
    g_Refuses = true;
    for (LinkTwin& t : twins) made += t.Make({});
    g_Refuses = false;
    const int refused = made;
    for (LinkTwin& t : twins) made += t.Make({});
    Check(!refused && made == 32, "32 at a time, and one the game refuses doesn't count");
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);                   // so that what came before a crash can be read
    Begin();
    Frames(3);
    RupeesTest();
    HeartsTest();
    MapTest();
    ClockTest();
    WeatherTest();
    ChestsTest();
    AskingTest();
    PuppetsTest();
    return g_Fails != 0;
}
