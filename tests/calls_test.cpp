// The calls into the game on a PC: the game is a piece of memory, and its functions are jumps to the ones below. calls_test <column>.
#define MOD_VERSIONS "1.8.2 1.0.0"
#include <windows.h>
#undef min
#undef max
#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <string>
#include <utility>
// Each file has names of its own that others have, too.
#define g_Calc g_WorldCalc
#define OnCalc OnWorldCalc
#include "botw/world.cpp"
#undef OnCalc
#undef g_Calc
#include "botw/actors.cpp"
#include "botw/flags.cpp"
#include "botw/link.cpp"
#include "botw/map.cpp"
#include "botw/puppet.cpp"
#include "botw/items.cpp"
#include "game/version.hpp"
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
#define NameOf ChestNameOf
#define Tell TellChest
#include "botw/chests.cpp"
#undef Tell
#undef NameOf
#undef Name
#define Tell TellNews
#define g_At g_FlagAt
#define g_Frame g_NewsFrame
#include "botw/news.cpp"
#undef g_Frame
#undef g_At
#undef Tell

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
namespace nn::os {
static int g_Locks = 0;
void LockMutex(MutexType*) { ++g_Locks; }
void UnlockMutex(MutexType*) { --g_Locks; }
}  // namespace nn::os

// ---- the game ----
static uint8_t* g_Memory;
template <class F> static void Function(uint32_t at, F* f) {               // mov rax, f; jmp rax
    if (!game::Has(at)) return;                            // this version has another way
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
static uint8_t g_Flags[0x1000];                            // what keeps the flags
static bool g_Locked = false;
static void Lock(bool locked) {
    g_Locked = locked;
    if (game::Has(game::GdtManager_how)) g_Flags[game::GdtManager_how + 2] = locked;
}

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

static constexpr uintptr_t kSet = 0x5e7, kOther = 0x5e6;   // stand for the set of flags the game reads from, and the one it only writes to
static bool Write(const botw::Text* name, int v) {
    if (!g_Locked) g_Written[name->characters] = v;
    return !g_Locked;
}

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
    // Some flags may only be set by the game itself, unless it is forced.
    static const auto may = +[](const botw::Text* name, bool force) { return force || strncmp(name->characters, "MapTower_", 9) != 0; };
    Function(game::setBoolByKey, +[](bool v, const botw::Text* name, bool force) { return may(name, force) && Write(name, v); });
    Function(game::TriggerParam_getS32, +[](uintptr_t set, int* to, const botw::Text* name, bool checked) {
        if (set != kSet || checked) return false;
        *to = g_Save[name->characters];
        return true;
    });
    static uintptr_t s_Set = kSet, s_Other = kOther;
    Put(g_Memory, game::var_GdtManager, Address(g_Flags));
    Put(g_Flags, game::GdtManager_sets, Address(&s_Other));
    Put(g_Flags, game::GdtManager_sets + 8, Address(&s_Set));
    if (game::Has(game::GdtManager_how)) g_Flags[game::GdtManager_how] = g_Flags[game::GdtManager_how + 1] = 1;
    Function(game::setS32ByKey, +[](int v, const botw::Text* name, bool force) { return may(name, force) && Write(name, v); });
    Function(game::TriggerParam_setBool, +[](uintptr_t set, bool v, const botw::Text* name, bool checked, bool) {
        return may(name, !checked) && (set == kOther || Write(name, v));
    });
    Function(game::TriggerParam_setS32, +[](uintptr_t set, int v, const botw::Text* name, bool checked) {
        return may(name, !checked) && (set == kOther || Write(name, v));
    });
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

static void LockedTest() {
    using namespace botw;
    Load({{"CurrentRupee", 110}, {"MaxHartValue", 20}});
    Frames(20);
    const int most = MostHearts();
    Lock(true);
    Check(!SetNumber("CurrentRupee", 3) && !SetFlag("A", true) && !AddRupees(50) && Rupees() == 110 && !OpenChest("MainField_TBox_Field_Stone_1"),
          "while the flags are locked nobody gets a yes");
    if (!game::Has(game::PlayerInfo_setMaxHeartValue)) Check(!SetMostHearts(24) && MostHearts() == most, "... nor another heart");
    Check(!ForceFlag("MapTower_07", true), "... not by force either");
    Lock(false);
    Check(!SetFlag("MapTower_07", true) && !g_Written["MapTower_07"] && ForceFlag("MapTower_07", true) && g_Written["MapTower_07"] == 1,
          "a flag of the game's own takes force");
    Check(!SetNumber("MapTower_Number", 3) && !g_Written["MapTower_Number"] && ForceNumber("MapTower_Number", 3) && g_Written["MapTower_Number"] == 3,
          "... and so does a number");
    Frames(20);
    Check(Rupees() == 110 && AddRupees(50) && Rupees() == 160 && OpenChest("MainField_TBox_Field_Stone_1"), "and afterwards it works");
}

static void HeartsTest() {
    using namespace botw;
    Check(MostHearts() == 20 && SetHearts(99) && g_Life == 20 && SetHearts(-3) && g_Life == 1 && SetHearts(7) && Hearts() == 7, "hearts, from 1 to the most");
    static int s_Most = 0;
    Function(game::PlayerInfo_setMaxHeartValue, +[](uintptr_t, int v) {
        s_Most = v;
        Put(g_Info, game::PlayerInfo_maxLife, 1.0f * v);
    });
    Check(!SetMostHearts(0) && !SetMostHearts(6) && !SetMostHearts(124) && SetMostHearts(4) && MostHearts() == 4 && Hearts() == 4 &&
          (s_Most == 4 || g_Written["MaxHartValue"] == 4),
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
    const auto square = [](float x, float z) { s_Square.clear(); g_Departs = 0; return Warp(x, 100, z) ? s_Square.substr(10) : "none"; };
    Place(9000, 0, 9000);
    Frame();
    Check(square(-4999, -3999) == "A-1" && square(-1, -1) == "E-4" && square(0, 0) == "F-5" && square(4999, 3999) == "J-8" &&
          square(-6000, -5000) == "A-1" && square(5500, 4500) == "J-8", "the square of the map, at its edges, too");
    float at[6] = {};
    const Text spot(s_Spot.c_str()), other("Somewhere");
    Check(OnPosition(0, &spot, at, nullptr, nullptr) && at[0] == 5500 && at[1] == 100 && at[2] == 4500 && at[4] == 0, "the game asks where that is");
    at[0] = 0;
    Check(OnPosition160(&spot, at, nullptr, nullptr) && at[0] == 5500, "... also as 1.6.0 does");
    Place(0, 0, 0);
    Frame();
    g_Departs = 0;
    g_Moves = 0;
    const bool first = Warp(3000, 100, 3000);
    s_Square.clear();
    Check(first && !Warp(50, 5, 0) && !Warp(-3000, 0, 0) && s_Square.empty() && g_Spot[0] == 3000, "one journey at a time");
    Frames(10);
    g_LinkIsThere = false;
    Frames(700);
    const bool away = Warp(50, 5, 0);
    g_LinkIsThere = true;
    Frames(3);
    Check(!away && !g_Moves && Warp(50, 5, 0) && Warp(3000, 100, 3000), "and when he is back, the next");
    Frames(601);
    Check(Warp(50, 5, 0), "also if the game never began it");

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
    uint8_t actor[0x1000] = {}, ai[0x400] = {}, object[0x100] = {}, body[0x100] = {};
    uintptr_t item[2] = {0, Address("Item_Fruit_A")};
    std::string flag;
    explicit Chest(uint32_t number) : flag("MainField_TBox_Field_Stone_" + std::to_string(number)) {
        Put(actor, game::Actor_name, "TBox_Field_Stone");
        Put(actor, game::Actor_hash, number);
        Put(actor, game::Actor_mapObject, Address(object));
        Put(actor, game::Actor_asCtrl, Address(actor));
        Put(object, game::MapObject_flag, number + 1000);  // the handle of its flag
        Put(ai, game::TreasureBox_actor, Address(actor));
        Put(ai, game::TreasureBox_body, Address(body));
        Put(ai, game::TreasureBox_item, Address(item));
    }
    uint8_t& Touched() { return ai[game::TreasureBox_touched]; }
    int Calc() { g_ToOpened = 0; botw::OnCalc(Address(ai)); return g_ToOpened; }
    void LinkOpens() {                                     // what the game calls then
        if (game::Has(game::Actor_setRevivalFlagForUsed)) botw::OnUsed(Address(actor), true);
        else botw::OnFlag(0, true, Field<int>(Address(object), game::MapObject_flag));
        g_Written[flag] = 1;
        Frames(3);
    }
    template <class T> static T& Field(uintptr_t object, uint32_t at) { return botw::Field<T>(object, at); }
};
static void ChestsTest() {
    using namespace botw;
    Function(game::TreasureBox_changeToOpened, +[](uintptr_t) { ++g_ToOpened; });
    static int s_Lids = 0;
    Function(game::ASCtrl_play, +[](uintptr_t, const Text*) { ++s_Lids; return true; });
    Function(game::Ai_changeChild, +[](uintptr_t, const char*, void*) { ++g_ToOpened; });
    Function(game::Ai_childByName, +[](uintptr_t, const Text*) { return 7u; });
    Function(game::Ai_changeChildTo, +[](uintptr_t, uint32_t child, void*) { g_ToOpened += child == 7; });
    static std::string s_Told;
    StartChests([](const char* chest, const char* item) { s_Told += std::string(chest) + "=" + item; });
    static Chest one(3063385243u), two(77);
    Load({});
    OpenChest(one.flag.c_str());
    int changed = 0;
    for (int i = 0; i < 10; ++i) { changed += one.Calc() + two.Calc(); Frame(); }
    Check(changed == 1 && s_Told.empty() && ChestOpened(one.flag.c_str()), "a chest that is here is changed once; nobody is told");
    if (!game::Has(game::TreasureBox_changeToOpened))
        Check(s_Lids == 1 && one.body[game::ChestBody_open] == 1, "its lid opens, for those who bump into it, too");
    static Chest his(12345);
    his.LinkOpens();
    his.Calc(); his.Calc(); two.Calc();
    Check(s_Told == his.flag + "=Item_Fruit_A", "when Link opens one, the mod is told once, with what is in it");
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
    static May s_Other = May::Yes;
    AskBeforeChests([](const char*) { return s_Other; });  // of another mod in the same file
    asked.Touched() = 1;
    const bool refused = asked.Calc() == 1 && !asked.Touched();
    g_Answer = May::Yes;
    s_Other = May::Wait;
    asked.Touched() = 1;
    const bool bothWait = !asked.Calc() && asked.Touched();
    s_Other = May::No;
    Check(refused && bothWait && asked.Calc() == 1, "of two who are asked one No is enough, and both are waited for");
    g_May.Clear();
    AskBeforeChests(nullptr);
    asked.Touched() = 1;
    Check(!asked.Calc() && asked.Touched(), "nobody asks");
    asked.Touched() = 0;
}

static int g_Asked = 0;
static void AskingTest() {
    using namespace botw;
    static uint8_t actor[0x1000], ai[0x100];
    Put(ai, game::Ai_actor, Address(actor));
    const auto gone = [](uintptr_t) { ++g_Asked; };
    OnGone(gone);
    OnGone(gone);
    AskBeforeThinking([](uintptr_t) { ++g_Asked; return false; });
    AskBeforeDrops([](uintptr_t) { ++g_Asked; return false; });
    AskBeforeBowTime([] { ++g_Asked; return false; });
    AskBeforeFlurryRush([] { ++g_Asked; return false; });
    SlowHook.original = [](uintptr_t) { return true; };
    const auto all = [&] {
        g_Asked = 0;
        Put(g_Player, game::Player_flurryAsked, uint8_t{1});
        static base::Registers r;                          // where a version has no such function, a place in another one is watched
        r.which = 20;
        r.x(20) = Address(actor);
        r.x(19) = Address(g_Player);
        if (TakenHook.original) Taken(Address(actor)); else TakenHere(r);
        if (RushHook.original) Rush(Address(g_Player)); else RushHere(r);
        Killed(Address(actor), 0); Think(Address(ai)); Drops(0, Address(actor), false);
        return Slow(Address(g_Player)) && Field<uint8_t>(Address(g_Player), game::Player_flurryAsked);
    };
    Check(!all() && g_Asked == 6, "a mod is asked, and its no counts");
    AskBeforeThinking([](uintptr_t) { ++g_Asked; return true; });
    Check(!all() && g_Asked == 7, "of two mods both are asked, and one no is enough");
    g_Gone.Clear(); g_MayThink.Clear(); g_MayDrop.Clear(); g_MaySlow.Clear(); g_MayRush.Clear();
    Check(all() && !g_Asked, "without anyone to ask it is a yes");
    HoldStart(nullptr);
    Check(!Waits(), "nothing holds the start");
}

// ---- puppets: the game makes one when told to ----
struct Made { int status = 0; uint8_t rest[0x100] = {}; };
struct Body { uint8_t bytes[0x2000] = {}; };
static std::map<botw::ProcHandle*, const char*> g_Making;
static std::map<botw::ProcHandle*, Made> g_Units;
static std::map<uintptr_t, Body> g_LinkData;               // what the game keeps for the links to an actor
static int g_Deleted = 0;
static bool g_Refuses = false;
static void Arrive() { for (auto& u : g_Units) u.second.status = game::kUnitReady; }

static Body g_Link2, g_Things[64];                         // the second Link, and everything else that is made
static unsigned g_ThingCount = 0;
static uintptr_t g_BodyTable[0x202];                       // the two words before a table belong to it
static int g_Dropped = 0, g_Failed = 0;
static void PuppetsTest() {
    using namespace botw;
    static uint8_t s_Heaps[0x100];
    for (Body* b : {&g_Link2, &g_Things[0]}) for (unsigned i = 0; i < (b == &g_Link2 ? 1u : 64u); ++i) {
        Put(b[i].bytes, 0, Address(g_BodyTable + 2));
        Put(b[i].bytes, game::BaseProc_state, uint8_t{game::kStateCalc});
    }
    Put(g_Memory, game::var_ActorCreator, Address(s_Heaps));
    Put(g_Memory, game::var_ActorHeaps, Address(s_Heaps));
    Function(game::ActorCreator_requestCreateActor, +[](uintptr_t, const char* name, uintptr_t, ProcHandle* h, void*, void*, int) {
        if (g_Refuses) return false;
        g_Making[h] = name;
        g_Units[h] = {};
        h->unit = Address(&g_Units[h]);
        return true;
    });
    Function(game::BaseProcHandle_releaseAndWake, +[](ProcHandle* h) {
        const std::string name = g_Making[h];
        g_Making.erase(h);
        h->unit = 0;
        return Address(name == "PauseMenuPlayer" ? &g_Link2 : &g_Things[g_ThingCount++ % 64]);
    });
    for (uint32_t f : {uint32_t{game::BaseProcHandle_deleteProc}}) Function(f, +[](ProcHandle* h) { ++g_Failed; *h = {}; });
    Function(game::BaseProcUnit_deleteProc, +[](uintptr_t, ProcHandle*) { ++g_Failed; });
    Function(game::BaseProcLink_acquire, +[](ProcLink* l, uintptr_t actor, bool) {
        Body& data = g_LinkData[actor];
        Put(data.bytes, game::BaseProcLinkData_id, 5);
        Put(data.bytes, game::BaseProcLinkData_proc, actor);
        *l = {Address(&data), 5, false};
        return true;
    });
    Function(game::BaseProc_deleteLater, +[](uintptr_t actor, int) { ++g_Deleted; Field<uint32_t>(actor, game::BaseProc_flags) |= 1; return true; });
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

    p.Make("D", {});
    for (auto& u : g_Units) u.second.status = 3;
    p.Update();
    Check(g_Failed == 1 && !p.OnItsWay() && p.Make("E", {}), "one the game couldn't make is given up");
    arrives(p);
    Function(game::Actor_deleteKilled, +[](uintptr_t, int) {});
    Check(RemoveActor(p.Actor()) && !RemoveActor(p.Actor()), "an actor is removed once");

    static uint8_t s_Menu[0x100];
    Put(g_Memory, game::var_OnUiActorMgr, Address(s_Menu));
    Put(s_Menu, game::OnUiActorMgr_link, Address(&g_Link2));
    static LinkTwin twins[40];
    Check(!twins[0].Make({}), "without StartTwins() there is no second Link");
    StartTwins();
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
    for (LinkTwin& t : twins) t.Remove();
    Arrive();
    for (LinkTwin& t : twins) t.Update();
}

static std::map<std::string, int> g_Clothes, g_Weapons;    // how often each was asked for
static uint8_t g_Slots[0x100];
static void DressedTest() {
    using namespace botw;
    Function(game::PlayerArmors_ctor, +[](uintptr_t, bool) {});
    Function(game::PlayerArmors_updatePendingArmorCreation, +[](uintptr_t) {});
    Function(game::PlayerArmors_requestCreateArmorActor, +[](uintptr_t clothes, int i, const char* name, int dye, uintptr_t, bool) {
        ++g_Clothes[std::string(name) + "/" + std::to_string(dye)];
        base::Call<bool(ProcLink*, uintptr_t, bool)>(game::BaseProcLink_acquire)(&ClothLink(clothes, i), Address(&g_Things[g_ThingCount++ % 64]), false);
    });
    Function(game::Actor_setMtx, +[](uintptr_t, const Matrix*, bool, bool) {});
    const auto method = [](uint32_t at, auto f) { g_BodyTable[2 + at / 8] = Address(reinterpret_cast<void*>(f)); };
    method(game::Actor_getWeapons, +[](uintptr_t) { return Address(g_Slots); });
    method(game::CombatActor_equipWeapon, +[](uintptr_t, int i, uintptr_t weapon, bool, bool) {
        ++g_Weapons["equipped"];
        base::Call<bool(ProcLink*, uintptr_t, bool)>(game::BaseProcLink_acquire)(&WeaponLink(Address(g_Slots), i), weapon, false);
    });
    method(game::Weapon_letGo, +[](uintptr_t) { ++g_Dropped; });

    Look look{};
    for (uint8_t& d : look.dye) d = 255;
    Copy(look.clothes[0], "Armor_001_Head");
    look.dye[0] = 3;
    memset(look.clothes[1], 'x', Look::kName);             // no 0 at the end, as it may come over a network
    Copy(look.weapon[0], "Weapon_Sword_001");
    memset(look.weapon[2], 'y', Look::kName);
    Look other = look;
    const bool same = Same(look, other);
    other.weapon[2][5] = 'z';
    Check(same && !Same(look, other), "two looks are compared, whatever is in them");

    static LinkTwin t;
    t.Wear(look);
    bool made = t.Make({});
    const unsigned before = g_ThingCount;
    for (int i = 0; i < 300; ++i) { Arrive(); t.Update(); t.Stand({}, nullptr); }
    const std::string cut(Look::kName - 1, 'x');
    Check(made && t.Here() && g_Clothes.size() == 2 && g_Clothes["Armor_001_Head/3"] == 1 && g_Clothes[cut + "/-1"] == 1,
          "clothes are asked for once, also by a name that is too long");
    Check(g_ThingCount == before + 4 && g_Weapons["equipped"] == 2, "so are weapons, and he takes each into his hand once");
    const uintptr_t sword = WeaponIn(Address(g_Slots), 0);
    Check(LinkTwin::HasMade(sword) && !LinkTwin::HasMade(Address(&g_Link2)) && !LinkTwin::HasMade(0), "the sword is his, not a thing of the world");
    look.weapon[0][0] = 0;
    look.clothes[0][0] = 0;
    const int deleted = g_Deleted;
    t.Wear(look);
    for (int i = 0; i < 10; ++i) t.Update();
    Check(g_Dropped == 1 && g_Deleted == deleted + 2 && !LinkTwin::HasMade(sword) && !WeaponIn(Address(g_Slots), 0), "he puts the sword and the hat away");
    t.Remove();
    t.Update();
    Check(!t.Here() && g_Deleted == deleted + 5, "all he has goes with him");
}

static void PouchTest() {
    using namespace botw;
    static bool s_Full = false;
    static std::string s_Given;
    Check(GiveLink("Item_Fruit_A") == Gave::Failed && !InPouch("Item_Fruit_A"), "no inventory yet");
    static uint8_t pouch[0x200], items[3][0x100];
    Put(g_Memory, game::var_PauseMenuDataMgr, Address(pouch));
    Function(game::PauseMenuDataMgr_cannotGetItem, +[](uintptr_t, const Text*, int) { return s_Full; });
    Function(game::act_giveItem, +[](const Text* name, const void*) { s_Given += name->characters; });
    Function(game::act_giveItemToo, +[](uintptr_t, uintptr_t, const Text* name) { s_Given += name->characters; });
    const bool gave = GiveLink("Item_Fruit_A") == Gave::Yes;
    s_Full = true;
    Check(gave && GiveLink("Item_Fruit_B") == Gave::NoRoom && GiveLink("PutRupee_Blue") == Gave::Yes && GiveLink("") == Gave::Failed &&
          s_Given == "Item_Fruit_APutRupee_Blue", "a thing is given if there is room, and money always");
    constexpr uint32_t kNode = 8;
    uintptr_t last = Address(pouch) + game::Pouch_list;
    Put(pouch, game::Pouch_nodeAt, kNode);
    for (auto& item : items) {
        Put(item, game::PouchItem_name, "Weapon_Sword_001");
        Put(item, game::PouchItem_there, static_cast<uint8_t>(&item != &items[1]));
        Field<uintptr_t>(last, 8) = Address(item) + kNode;
        last = Address(item) + kNode;
    }
    Field<uintptr_t>(last, 8) = Address(pouch) + game::Pouch_list;
    Check(InPouch("Weapon_Sword_001") == 2 && !InPouch("Weapon_Sword_002") && !nn::os::g_Locks, "how many swords he has");
}

static void WorldTest() {
    using namespace botw;
    static uint8_t system[0x1000], camera[0x400], cameras[0x1000], info[0x100];
    static Body actors[3];
    constexpr int kNode = 0x40;
    int seen = 0;
    EachActor([&](uintptr_t) { ++seen; });
    Put(g_Memory, game::var_ActorSystem, Address(system));
    Put(system, game::ActorSystem_nodeAt, kNode);
    uintptr_t last = Address(system) + game::ActorSystem_list;
    for (Body& a : actors) {
        if (&a != &actors[1]) Put(a.bytes, game::BaseProc_state, uint8_t{game::kStateCalc});       // the second is asleep
        Field<uintptr_t>(last, 8) = Address(&a) + kNode;
        last = Address(&a) + kNode;
    }
    Field<uintptr_t>(last, 8) = Address(system) + game::ActorSystem_list;
    const bool none = !seen;
    EachActor([&](uintptr_t a) { seen += a == Address(&actors[0]) ? 1 : a == Address(&actors[2]) ? 10 : 100; });
    Check(none && seen == 11, "all actors that are awake");

    float across = 0, up = 0, metres = 0;
    const bool before = InPicture(0, 0, -5, across, up, metres);
    Put(g_Memory, game::var_CameraMgr, Address(cameras));
    Put(cameras, game::CameraMgr_cameras, Address(camera));
    for (int i = 0; i < 3; ++i) Put(camera, static_cast<uint32_t>(game::Camera_view + 20 * i), 1.0f);
    Put(cameras, game::CameraMgr_projection + game::Projection_matrix, 1.0f);
    Put(cameras, game::CameraMgr_projection + game::Projection_matrix + 20, 2.0f);
    Check(!before && InPicture(1, 1, -10, across, up, metres) && fabsf(across - 0.1f) < 1e-5f && fabsf(up - 0.2f) < 1e-5f && metres == 10 &&
          !InPicture(1, 1, 10, across, up, metres), "where a place is in the picture, and none behind the camera");

    static uint32_t file[13] = {0x00025942, 16, 0, 0, 0xc2 | 1 << 8, 12, 24, 0, 0, 0, 0xc1 | 1 << 8, 0xd1u << 24, 5};
    memcpy(file + 7, "attackPower", 12);
    static uint32_t s_Hash = table::Crc32("Weapon_Sword_001"), s_Place = 40;
    static uintptr_t s_Info = 0;
    if (!game::Has(game::kSlotsAreDirect)) Put(g_Memory, game::slot_InfoData, Address(&s_Info));
    uintptr_t& table = *base::Slot<uintptr_t>(game::slot_InfoData);
    const int early = ItemValue("Weapon_Sword_001", "attackPower", -1);
    table = Address(info);
    Put(info, game::InfoData_hashes, Address(&s_Hash));
    Put(info, game::InfoData_places, Address(&s_Place));
    Put(info, game::InfoData_file, Address(file));
    Put(info, game::InfoData_count, 1);
    Check(early == -1 && ItemValue("Weapon_Sword_001", "attackPower") == 5 && ItemValue("Weapon_Sword_002", "attackPower", -7) == -7, "the table of actors");
    Check(ItemValue(nullptr, "attackPower", -7) == -7 && ItemValue("Weapon_Sword_001", nullptr, -7) == -7, "null is in none");
    const auto* bytes = reinterpret_cast<const uint8_t*>(file);
    const uint8_t* const value = table::ValueOf(bytes, 40, "attackPower");
    Check(value && table::U32(value) == 5 && value[-1] == 0xd1 && !table::ValueOf(bytes, 40, "attack") && !table::ValueOf(bytes, 16, "attackPower"),
          "where a value of it is");

    std::string versions;
    for (const game::Version& v : game::kVersions) if (game::MadeFor(v)) versions += std::string(v.name) + " ";
    Check(versions == "1.8.2 1.0.0 ", "the versions a mod is made for");
}

static std::string g_News;
static void (*g_SlotUsed)(botw::SlotUse, unsigned) = nullptr;
void botw::OnSaveSlot(void (*f)(SlotUse, unsigned)) { g_SlotUsed = f; }
static void NewsTest() {
    using namespace botw;
    const auto hear = [](const News& n) { g_News += std::to_string(static_cast<int>(n.what)) + n.name + "*" + std::to_string(n.count) + " "; };
    const auto heard = [] { return std::exchange(g_News, ""); };
    const auto play = [](std::map<std::string, int> save) { Load(std::move(save)); g_LinkIsThere = false; Frames(20); g_LinkIsThere = true; Frames(40); };
    g_SlotUsed = nullptr;
    OnNews(hear);
    OnNews([](const News&) {});
    g_SlotUsed(SlotUse::Load, 1);
    Load({{"Clear_Dungeon001", 1}});                       // Link is still there, in the game before
    Frames(60);
    play({{"Clear_Dungeon001", 1}, {"KnightDoll_Finish", 1}});
    Check(heard().empty(), "what a save already has is no news");
    g_Written["Clear_Dungeon012"] = 1;
    Frames(40);
    Check(heard() == "1Dungeon012*1 ", "a shrine, once");
    g_Written["KnightDoll_Finish"] = 0;
    g_Written["GanonQuest_Finished"] = g_Written["Clear_RemainsWater"] = 1;
    Frames(40);
    const std::string both = heard();
    Check(both.size() == 30 && both.find("2GanonQuest*1 ") != std::string::npos && both.find("4RemainsWater*1 ") != std::string::npos, "a quest and a beast");
    g_Written["KnightDoll_Finish"] = 1;
    Frames(40);
    Check(heard() == "2KnightDoll*1 ", "a quest that can be done again");
    g_SlotUsed(SlotUse::Load, 1);
    play({{"Clear_Dungeon001", 1}, {"Clear_Dungeon033", 1}});
    Check(heard().empty(), "neither is what another save has");
    g_LinkIsThere = false;
    Frames(20);
    g_Written["Clear_Dungeon034"] = 1;
    Frames(20);
    g_LinkIsThere = true;
    Frames(40);
    Check(heard() == "1Dungeon034*1 ", "what happens while Link is away is told afterwards");

    static int s_Got = 0;
    ItemHook.original = [](uintptr_t, const Text*, int, const void*) { ++s_Got; };
    MealHook.original = [](uintptr_t, const Text*) { ++s_Got; };
    const Text arrows("NormalArrow"), sword("Weapon_Sword_001"), stew("Item_Cook_A_01"), none("");
    OnItem(0, &arrows, 5, nullptr); OnItem(0, &sword, 300, nullptr); OnMeal(0, &stew); OnItem(0, &none, 1, nullptr); OnItem(0, nullptr, 1, nullptr);
    Check(g_News.empty() && s_Got == 5, "the game goes on with every item");
    Frame();
    Check(heard() == "0NormalArrow*5 0Weapon_Sword_001*1 0Item_Cook_A_01*1 ", "items, in the order he got them, and how many");
    for (int i = 0; i < 40; ++i) OnItem(0, &arrows, 1, nullptr);
    Frame();
    Check(std::count(g_News.begin(), g_News.end(), '*') == 32 && g_Lost == 0, "too many at once");
    heard();

    Check(IsBoss("Enemy_Lynel_Gold") && IsBoss("Enemy_SiteBoss_Bow_R") && IsBoss("Priest_Boss_Giant") && !IsBoss("Enemy_Golem_Little") &&
          !IsBoss("Enemy_SiteBoss_Sword_AfterImage") && !IsBoss("Enemy_Bokoblin_Junior") && !IsBoss("Enemy_Giant_") && !IsBoss(""), "who is a boss");
    static uint8_t boss[0x1000];
    static uintptr_t table[0x200];
    static const char* s_Name = "Enemy_Golem_Junior";
    static int s_Life = 40;
    Put(boss, 0, Address(table));
    Put(boss, game::Actor_name, s_Name);
    const auto life = +[](uintptr_t) { return &s_Life; };
    memcpy(reinterpret_cast<uint8_t*>(table) + game::Actor_getLife, &life, 8);
    OnBossGone(Address(boss));
    Frame();
    const bool alive = heard().empty();
    s_Life = 0;
    OnBossGone(Address(boss)); OnBossGone(Address(boss));
    Frame();
    OnBossGone(Address(boss));
    Frame();
    Check(alive && heard() == "3Enemy_Golem_Junior*1 ", "a boss is beaten once, and one that is only taken away isn't");
}

int main(int count, char** args) {
    game::g_Column = static_cast<game::Column>(count > 1 ? args[1][0] - '0' : 0);
    setvbuf(stdout, nullptr, _IONBF, 0);                   // so that what came before a crash can be read
    Begin();
    Frames(3);
    RupeesTest();
    LockedTest();
    HeartsTest();
    MapTest();
    ClockTest();
    WeatherTest();
    ChestsTest();
    AskingTest();
    NewsTest();
    PuppetsTest();
    DressedTest();
    PouchTest();
    WorldTest();
    return g_Fails != 0;
}
