// Goes through the SDK by itself, in the game, and writes to the log what happened: "TEST ok <what>" or "TEST FAIL <what>", at the end "TEST done".
// It loads the newest save, moves Link about and opens chests: only for a copy of the emulator. tests/game.py builds and runs it.
#include <atomic>
#include "base/files.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#include "base/system.hpp"
#include "base/thread.hpp"
#include "botw/actors.hpp"
#include "botw/chests.hpp"
#include "botw/clock.hpp"
#include "botw/weather.hpp"
#include "botw/flags.hpp"
#include "botw/items.hpp"
#include "botw/link.hpp"
#include "botw/link_twin.hpp"
#include "botw/map.hpp"
#include "botw/news.hpp"
#include "botw/proc.hpp"
#include "botw/save_data.hpp"
#include "botw/sound.hpp"
#include "botw/talk.hpp"
#include "botw/world.hpp"
#include "ui/game_font.hpp"
#include "ui/inspector.hpp"
#include "ui/settings.hpp"

namespace {

using base::pad::Button;
using base::pad::Mask;

void Say(bool ok, const char* what) { base::Log("TEST %s %s", ok ? "ok" : "FAIL", what); }
bool Equal(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

// tests/game.py takes a picture as soon as it reads this.
void Look(const char* what) {
    base::Log("LOOK %s", what);
    for (int i = 0; i < 40; ++i) base::LogFill();
}

// ---- the start, files, drawing: on the drawing thread ----

std::atomic<unsigned> g_Held{0}, g_Early{0}, g_Late{0};
bool Hold() { return g_Held < 60 && ++g_Held < 60; }
void Early() { ++g_Early; }
void Late() { ++g_Late; }

void Files() {
    constexpr const char *kFolder = "sd:/SDK Test", *kPath = "sd:/SDK Test/a.txt", *kNew = "sd:/SDK Test/a.txt.new";
    char text[16] = {};
    size_t n = 0;
    const auto is = [&](const char* want) {
        const bool read = base::ReadWhole(kPath, text, sizeof(text) - 1, n);
        text[n] = 0;
        return read && Equal(text, want);
    };
    base::DeleteFolder(kFolder);
    base::MakeFolder(kFolder);
    Say(base::WriteWhole(kPath, "old", 3) && is("old") && base::WriteWhole(kPath, "newer", 5) && is("newer"), "a file is written and replaced");
    static unsigned s_Files = 0;
    base::ListFiles(kFolder, [](void*, const char*) { ++s_Files; }, nullptr);
    Say(s_Files == 1, "one file is in the folder");
    Say(base::MoveFile(kPath, kNew) && is("newer") && base::WriteWhole(kPath, "again", 5) && is("again"), "what a crash leaves is read and replaced");
    const bool there = !base::IsMissing(kPath);
    Say(base::RemoveFile(kPath) && !is(""), "a file is removed");
    const bool gone = base::IsMissing(kPath);
    base::DeleteFolder(kFolder);
    Say(there && gone && base::IsMissing(kPath), "and is missing then, with its folder, too");
}

constexpr const char* kThree[] = {"None", "Some", "All"};
ui::Setting g_Settings[] = {{"first_one", "The first one", "What the first one does.", ui::kOffOn, 2},
                            {"second_one", "The second one", "What the second one does.", kThree, 3, 1}};
ui::SettingsPage g_Page{"SDK Test", "sd:/SDK Test page/settings.txt", g_Settings};
ui::Canvas g_Canvas;
ui::Inspector g_Inspector;
std::atomic<bool> g_Loaded{false};                         // Link was there: past the title

void Picture(base::screen::Size) {
    static unsigned s_Pictures = 0, s_Added = 0;
    static bool s_Files = false;
    ++s_Pictures;
    if (!s_Files && base::FilesReady()) {
        s_Files = true;
        Files();
        base::screen::OnReady(Late);
        s_Added = s_Pictures;
    }
    if (s_Pictures % 10 == 0) base::LogFill();
    if (s_Added && s_Pictures == s_Added + 10) Say(g_Early == 1 && g_Late == 1, "OnReady, early and late");
    if (s_Files && ui::LoadFont()) {
        g_Canvas.Begin(ui::GameFont());
        g_Page.Tick(g_Canvas);
        g_Inspector.Draw(g_Canvas);
        base::screen::Draw(g_Canvas.Data(), g_Canvas.Count());
    }
    if (g_Held >= 60 && !g_Loaded && s_Pictures % 60 == 0) base::pad::Press(Mask(Button::A), 3);       // on through the title
}

// ---- chests ----

struct Chest { char name[64]; float x, y, z; };
Chest g_Chests[700];
unsigned g_ChestCount = 0;
char g_Text[80000];

void ReadChests() {                                        // chests.txt: name x y z
    size_t size = 0;
    if (!base::ReadWhole("sd:/chests.txt", g_Text, sizeof(g_Text) - 1, size)) return;
    const char* c = g_Text;
    while (*c && g_ChestCount < 700) {
        Chest& to = g_Chests[g_ChestCount];
        unsigned n = 0;
        while (*c && *c != ' ' && n < 63) to.name[n++] = *c++;
        for (float* v : {&to.x, &to.y, &to.z}) {
            while (*c == ' ') ++c;
            const bool minus = *c == '-';
            if (minus) ++c;
            for (; *c >= '0' && *c <= '9'; ++c) *v = *v * 10 + static_cast<float>(*c - '0');
            if (minus) *v = -*v;
        }
        while (*c && *c++ != '\n') {}
        ++g_ChestCount;
    }
}
constexpr unsigned kEasy = 6;                              // the first ones stand on open, dry ground
const Chest* FirstClosed() {
    for (unsigned i = 0; i < g_ChestCount; ++i)
        if (!botw::ChestOpened(g_Chests[i].name)) return &g_Chests[i];
    return nullptr;
}

std::atomic<unsigned> g_Asked{0}, g_Told{0};
std::atomic<bool> g_Refuse{false};
char g_Item[64];
botw::May MayOpen(const char*) {
    if (++g_Asked < 10) return botw::May::Wait;
    return g_Refuse ? botw::May::No : botw::May::Yes;
}
void Opened(const char*, const char* item) {
    unsigned n = 0;
    for (; item[n] && n < 63; ++n) g_Item[n] = item[n];
    g_Item[n] = 0;
    ++g_Told;
}

// ---- one step after the other, on the game's thread ----

botw::Matrix g_At0;
unsigned g_Step = 0, g_Frames = 0, g_Gone = 0;             // of this step: frames with Link there, and without
void Next() { ++g_Step; g_Frames = g_Gone = 0; }
constexpr unsigned kLast = 21, kSaves = 17, kTalk = 19, kDies = 20;

// ---- actors ----
std::atomic<unsigned> g_GoneApples{0}, g_DropsAsked{0}, g_RushAsked{0};
std::atomic<unsigned> g_ThinkAsked{0}, g_GoneEnemies{0};
std::atomic<uintptr_t> g_Enemy{0}, g_Apple{0}, g_Still{0};    // g_Still: an enemy that may not think
botw::Puppet g_Thing;
botw::Matrix Beside(float across, float ahead) {           // of Link, looking at him
    botw::Matrix at = g_At0;
    at.m[0][3] += across * at.m[0][0] + ahead * at.m[0][2];
    at.m[2][3] += across * at.m[2][0] + ahead * at.m[2][2];
    return at;
}
botw::Matrix& g_At = g_At0;                                // Link
const Chest* g_Chest = nullptr;
botw::Puppet g_Puppet;
botw::LinkTwin g_Twin;
botw::Look g_Look;
botw::Pose g_Pose;

// To a chest, held above it until it is there; then around it, pressing A. True once `done` or after some time.
bool GoAndOpen(bool done) {
    constexpr unsigned kLoad = 240, kTry = 75, kSides = 8;
    if (g_Frames == 1) {
        g_Asked = g_Told = 0;
        g_Chest = FirstClosed();
        base::Log("chest %s", g_Chest ? g_Chest->name : "none is left");
    }
    if (!g_Chest || done) return true;
    if (g_Frames < kLoad) {
        botw::MoveLink(botw::Standing(g_Chest->x, g_Chest->y + 4, g_Chest->z, 0));
        return false;
    }
    const unsigned at = g_Frames - kLoad, side = at / kTry;
    if (side >= kSides) return true;
    if (at % kTry == 0 && !g_Asked) {
        const float turn = static_cast<float>(side) * 0.7853982f;
        const botw::Matrix look = botw::Standing(0, 0, 0, turn);
        botw::MoveLink(botw::Standing(g_Chest->x - 1.2f * look.m[0][2], g_Chest->y + 0.4f, g_Chest->z - 1.2f * look.m[2][2], turn));
    }
    if (at % kTry == 40) base::pad::Press(Mask(Button::A), 3);     // opens it, and closes the message about what was in it
    return false;
}

// ---- what the mod keeps in the save, and what it hears ----
std::atomic<uint32_t> g_Mark{0}, g_Saved{0}, g_Loads{0}, g_LoadedMark{0}, g_How{99};       // g_Mark is what is kept
uint32_t PutMark(uint8_t* to, uint32_t) {
    const uint32_t mark = g_Mark;
    __builtin_memcpy(to, &mark, 4);
    g_Saved = mark;
    return 4;
}
void GotMark(botw::Kept how, uint32_t, const uint8_t* data, uint32_t size) {
    uint32_t mark = 0;
    if (how == botw::Kept::Read && size == 4) __builtin_memcpy(&mark, data, 4);
    g_LoadedMark = mark;
    g_How = static_cast<uint32_t>(how);
    ++g_Loads;
}
unsigned g_Heard[5] = {}, g_Apples = 0;
void Hear(const botw::News& n) {
    ++g_Heard[static_cast<unsigned>(n.what)];
    base::Log("news %u: %s, %d", static_cast<unsigned>(n.what), n.name, n.count);
    if (n.what == botw::Happened::Item && Equal(n.name, "Item_Fruit_A")) g_Apples += static_cast<unsigned>(n.count);
}

// Answers three boxes with the controller. Every frame, whether Link moves meanwhile or not. True when it is done.
int g_Answer = 99;
bool TalkStep() {
    static unsigned s_Frame = 0, s_Box = 0, s_Since = 0;
    constexpr const char* kAnswers[] = {"The first", "The second", "The third"};
    constexpr const char* kShots[] = {"ask three", "ask two", "ask none"};
    constexpr unsigned kCounts[] = {3, 2, 0};
    const auto answered = [](int a) { g_Answer = a; };
    if (++s_Frame == 30)
        Say(botw::Say("A line over the game, which is long enough to be broken into two.") && !botw::Say("Another"), "a line is said, one at a time");
    if (s_Frame == 110) Look("line");
    if (s_Frame < 300) return false;
    if (s_Box == 3) return true;
    if (!s_Since) {
        g_Answer = 99;
        const char* const text = s_Box == 2 ? "Only a message: \xc3\xa4\xc3\xb6\xc3\xbc." : "Which one of them do you want to have, now that you can choose?";
        Say(botw::Ask(text, kAnswers, kCounts[s_Box], answered) && botw::Asking(), "a box is asked for");
    }
    ++s_Since;
    if (s_Since == 170) Look(kShots[s_Box]);
    if (s_Since == 200 && s_Box == 0) base::pad::Press(Mask(Button::Down), 3);
    if (s_Since >= 230 && s_Since % 60 == 50) base::pad::Press(Mask(s_Box == 1 ? Button::B : Button::A), 3);
    if (botw::Asking() && s_Since < 1200) return false;
    base::Log("box %u: answer %d after %u frames", s_Box, g_Answer, s_Since);
    constexpr const char* kWhat[] = {"down and A: the second answer", "B: the last answer", "a message, and A"};
    Say(g_Answer == (s_Box == 2 ? 0 : 1), kWhat[s_Box]);
    ++s_Box;
    s_Since = 0;
    return false;
}

bool g_LetHimBeHurt = false;
bool g_MayDie = true;
bool g_Waited = false;                                      // botw::OnWait
void Step() {
    const bool there = botw::Link(g_At);
    ++(there ? g_Frames : g_Gone);
    if (there) {                                           // cold, enemies, a fall: nothing may end the test
        int* life = botw::Method<int*(uintptr_t)>(botw::LinkActor(), game::Actor_getLife)(botw::LinkActor());
        if (life && *life > 0 && !g_LetHimBeHurt) *life = 12;
    }
    if (!there && g_Step == 14 && g_Frames >= 130) {       // the map is open, and the game stands still
        if (g_Gone == 60) Look("stamps");
        if (g_Gone == 150) base::pad::Press(Mask(Button::B), 3);
    }
    if (g_Step == kTalk) {                                 // Link stands still while a box is there
        static bool s_Talked = false;
        if (!s_Talked && !(s_Talked = TalkStep())) return;
        if (g_Frames > 5000) g_Frames = 0;
    }
    if (!there && g_Step == kSaves) {
        constexpr struct { unsigned at; Button button; } kPresses[] = {{70, Button::R}, {130, Button::A}, {190, Button::Up}, {230, Button::A},
                                                                       {400, Button::B}, {460, Button::B}};
        for (const auto& p : kPresses) if (g_Gone == p.at) base::pad::Press(Mask(p.button), 3);
        if (g_Gone == 120 || g_Gone == 180 || g_Gone == 240) Look(g_Gone == 120 ? "save one" : g_Gone == 180 ? "save two" : "save three");
    }
    if (!there && g_Step == kDies && g_Gone > 200 && g_Gone % 60 == 0) base::pad::Press(Mask(Button::A), 3);        // on from the end of the game
    if (!there && g_Step) {
        if (g_Gone <= 1800 || g_Step >= kLast) return;
        Say(false, "Link stays with us");
        base::Log("he was gone for a minute in step %u", g_Step);
        g_Step = kLast;
        return;
    }
    switch (g_Step) {
        case 0:
            if (!there) return;
            g_Loaded = true;
            Say(g_Held == 60, "the start was held for 60 pictures");
            ReadChests();
            base::Log("Link is there: %f %f %f in %s, %s; %u chests", g_At.X(), g_At.Y(), g_At.Z(), botw::MapType(), botw::MapName(), g_ChestCount);
            return Next();
        case 1: {                                          // he is there long before the loading screen goes: wait until he walks
            static botw::Matrix s_From;
            static unsigned s_Slow = 0;
            if (g_Frames == 1) s_From = g_At;
            if (!s_Slow) {
                const float x = g_At.X() - s_From.X(), z = g_At.Z() - s_From.Z();
                const bool walks = x * x + z * z > 0.25f;
#if MOD_DEV
                base::pad::Pretend(0, walks ? base::pad::Sticks{} : base::pad::Sticks{0, 0.8f, 0, 0});
#endif
                if (!walks && g_Frames < 3600) return;
                Say(walks, "he walks");
                s_Slow = g_Frames + 60;
            }
            if (g_Frames < s_Slow) return;
            if (g_Frames == s_Slow) {                      // one frame that takes long
                for (const uint64_t from = base::Ticks(); base::Ticks() - from < base::kTicksPerSecond * 6 / 10;) {}
                return;
            }
            Say(!g_Gone, "Link is still there after a slow frame");
            Say(g_Loads == 1 && g_How == static_cast<uint32_t>(botw::Kept::None), "the save has nothing of the mod's yet");
            g_Mark = 1234;
#ifdef FIRST_STEP
            g_Step = FIRST_STEP - 1;
#endif
            return Next();
        }
        case 2: {
            float across = 9, up = 9, metres = 0;
            const bool seen = botw::InPicture(g_At.X(), g_At.Y() + 1, g_At.Z(), across, up, metres);
            Say(seen && across > -1 && across < 1 && up > -1 && up < 1 && metres > 0.3f && metres < 30, "Link is in the picture");
            base::Log("he is %.3f across, %.3f up, %.3f metres away", across, up, metres);
            Say(botw::LinkLook(g_Look) && botw::LinkPose(g_Pose), "what he wears and how he stands");
            base::Log("he wears %s, %s, %s and has %s, %s, %s", g_Look.clothes[0], g_Look.clothes[1], g_Look.clothes[2],
                      g_Look.weapon[0], g_Look.weapon[1], g_Look.weapon[2]);
            const botw::Gave gave = botw::GiveLink("Item_Fruit_A");
            Say(gave != botw::Gave::Failed && !botw::GetFlag("NoSuchFlag") &&
                !botw::ChestOpened("MainField_TBox_None_1"), "an apple, and flags that don't exist");
            Say(botw::GetFlag("FindDungeon_Ready"), "a flag of a quest, which programs aren't meant to read");
            return Next();
        }
        case 3: {
            static float s_Before = 0;
            float x, y, up, metres;
            if (g_Frames == 1) botw::InPicture(g_At.X() + 5, g_At.Y(), g_At.Z() + 5, s_Before, up, metres);
#if MOD_DEV
            base::pad::Pretend(0, g_Frames < 30 ? base::pad::Sticks{0, 0, 0.8f, 0} : base::pad::Sticks{});
#endif
            if (g_Frames == 20) {
                base::pad::RightStick(x, y);
                Say(x > 0.7f && y == 0, "the right stick");
            }
            if (g_Frames < 40) return;
            float now = 0;
            const bool seen = botw::InPicture(g_At.X() + 5, g_At.Y(), g_At.Z() + 5, now, up, metres);
            Say(botw::InPouch("Item_Fruit_A") > 0 && !botw::InPouch("NoSuchThing"), "the apple is in his inventory");
            Say(g_Apples >= 1, "the mod is told of the apple");
            Say(!seen || now - s_Before > 0.02f || s_Before - now > 0.02f, "it turns the camera");
            base::Log("a place beside him went from %f to %f in the picture%s", s_Before, now, seen ? "" : ", or behind it");
            return Next();
        }
        case 4: {                                          // a puppet
            botw::Matrix at = g_At;
            at.m[0][3] += 1.5f;
            if (g_Frames == 1) {
                Say(g_Puppet.Make("Item_Fruit_A", at) && !g_Puppet.Make("Item_Fruit_A", at), "a puppet is asked for, once");
                return;
            }
            g_Puppet.Update();
            if (!g_Puppet.Here() && g_Frames < 300) return;
            Say(g_Puppet.Here(), "the puppet is there");
            at.m[1][3] += 1;
            g_Puppet.Move(at);
            g_Puppet.Remove();
            Say(!g_Puppet.Here(), "the puppet is gone");
            return Next();
        }
        case 5: {                                          // a second Link, for four seconds
            botw::Matrix at = g_At;
            at.m[0][3] += 1.5f;
            if (g_Frames == 1) g_Twin.Wear(g_Look);
            if (!g_Twin.Here() && !g_Twin.OnItsWay() && g_Frames < 120) g_Twin.Make(at);
            botw::LinkPose(g_Pose);
            g_Twin.Update();
            g_Twin.Stand(at, &g_Pose);
            if (g_Frames == 240) {
                Say(g_Twin.Here(), "the second Link is there");
                unsigned his = 0, want = 0;
                botw::EachActor([&](uintptr_t a) { his += botw::LinkTwin::HasMade(a); });
                for (const auto& name : g_Look.weapon) want += name[0] != 0;
                Say(his == want && !botw::LinkTwin::HasMade(botw::LinkActor()), "with weapons of his own, as many as Link has");
                Look("twin");
            }
            if (g_Frames < 300) return;
            g_Twin.Remove();
            return Next();
        }
        case 6: {                                          // a chest next to him and 60 elsewhere, all at once
            g_Twin.Update();
            static const Chest* s_Others[60];
            static unsigned s_Count = 0;
            if (g_Frames < 240) {
                if (g_Frames == 1) g_Chest = FirstClosed();
                if (!g_Chest) { Say(false, "no chest is left"); return Next(); }
                botw::MoveLink(botw::Standing(g_Chest->x + 2, g_Chest->y + 1, g_Chest->z, -1.5f));
                return;
            }
            if (g_Frames == 300) Look("chest closed");
            if (g_Frames < 400) return;
            if (g_Frames == 400) {
                botw::OpenChest(g_Chest->name);
                for (unsigned i = kEasy; i < g_ChestCount && s_Count < 60; ++i) {
                    if (&g_Chests[i] == g_Chest || botw::ChestOpened(g_Chests[i].name)) continue;
                    s_Others[s_Count++] = &g_Chests[i];
                    botw::OpenChest(g_Chests[i].name);
                }
            }
            if (g_Frames < 480) return;
            if (g_Frames == 480) {
                unsigned open = 0;
                for (unsigned i = 0; i < s_Count; ++i) open += botw::ChestOpened(s_Others[i]->name);
                base::Log("%u of %u elsewhere are open", open, s_Count);
                Say(botw::ChestOpened(g_Chest->name) && open == s_Count && s_Count > 32 && !g_Told, "many chests are opened from afar, and nobody is told");
                Look("chest open");
            }
            if (g_Frames < 600) return;
            return Next();
        }
        case 7: {                                          // one he may not have
            g_Refuse = true;
            static unsigned s_Since = 0;
            if (g_Asked >= 10 && g_Frames > 240) ++s_Since;
            if (!GoAndOpen(s_Since > 90)) return;
            Say(g_Asked == 10, "a chest asks, waits and gets a No");
            Say(!g_Told && g_Chest && !botw::ChestOpened(g_Chest->name), "after No the save isn't told");
            if (g_Chest) botw::OpenChest(g_Chest->name);
            return Next();
        }
        case 8:
            if (g_Frames < 30) return;
            Say(g_Chest && botw::ChestOpened(g_Chest->name), "OpenChest tells it");
            g_Refuse = false;
            return Next();
        case 9:                                            // and one he may
            if (!GoAndOpen(g_Told != 0)) return;
            Say(g_Told == 1 && g_Item[0] && g_Chest && botw::ChestOpened(g_Chest->name), "a chest is opened by Link, and the mod is told");
            base::Log("in it: %s", g_Item);
            return Next();
        case 10: {                                         // numbers, blows, and what is around
            static int s_Before = 0;
            static bool s_Free = false;                    // the message about what was in the chest is closed
            if (!s_Free) {
                s_Free = !Equal(botw::AnimationOf(botw::LinkActor()), "Get") || g_Frames > 900;
                if (g_Frames % 20 == 0) base::pad::Press(Mask(Button::A), 3);
                if (s_Free) g_Frames = 0;
                return;
            }
            if (g_Frames < 60) return;
            if (g_Frames == 60) {
                unsigned all = 0, link = 0;
                botw::EachActor([&](uintptr_t a) { ++all; link += a == botw::LinkActor(); });
                Say(all > 5 && link == 1, "Link is one of the actors");
                Say(botw::ItemValue("Weapon_Sword_001", "attackPower") == 5 && botw::ItemValue("Armor_001_Upper", "armorDefenceAddLevel") == 3 &&
                    botw::ItemValue("NoSuchThing", "attackPower", -7) == -7 &&
                    botw::ItemValue("Weapon_Sword_001", "noSuchNumber", -7) == -7, "the table of actors");
                base::Log("%u actors, a sword %d, a tunic %d; he does %s", all, botw::ItemValue("Weapon_Sword_001", "attackPower"),
                          botw::ItemValue("Armor_001_Upper", "armorDefenceAddLevel"), botw::AnimationOf(botw::LinkActor()));
                Say(botw::AnimationOf(botw::LinkActor())[0] && !botw::LinkSpins(), "what Link is doing");
            }
            if (g_Frames == 90) {
                g_LetHimBeHurt = true;
                s_Before = *botw::LifeOf(botw::LinkActor());
                botw::HurtLink(2, false);
            }
            if (g_Frames < 120) return;
            if (g_Frames == 120) {
                Say(*botw::LifeOf(botw::LinkActor()) == s_Before - 2, "a blow takes half a heart");
                g_MayDie = false;
                botw::HurtLink(400, false);
            }
            if (g_Frames < 200) return;
            Say(botw::Hearts() == 1 && !Equal(botw::AnimationOf(botw::LinkActor()), "Dead"), "he doesn't die if a mod says no");
            botw::SetHearts(s_Before);
            g_MayDie = true;
            g_LetHimBeHurt = false;
            return Next();
        }
        case 11: {                                         // an apple he picks up, another that is removed
            if (g_Frames == 1) {
                botw::Matrix at = Beside(0, 0.7f);
                at.m[1][3] += 1;                           // it falls
                g_Thing.Make("Item_Fruit_A", at);
            }
            if (g_Frames == 60) Look("apple");
            g_Thing.Update();
            if (const uintptr_t apple = g_Thing.Actor()) g_Apple = apple;
            if (g_Frames < 300 && !g_GoneApples) {
                if (g_Frames % 40 == 39 && g_Frames > 60) base::pad::Press(Mask(Button::A), 3);
                return;
            }
            static bool s_Second = false;
            if (!s_Second) {
                s_Second = true;
                Say(g_GoneApples != 0, "Link picks an apple up, and the mod is told");
                g_Thing.Remove();
                g_GoneApples = 0;
                g_Frames = 300;
            }
            if (g_Frames == 360) g_Puppet.Make("Item_Fruit_A", Beside(3, 0));
            g_Puppet.Update();
            if (g_Frames < 420) return;
            if (g_Frames == 420) {
                g_Apple = g_Puppet.Actor();
                Say(g_Puppet.Here() && botw::RemoveActor(g_Puppet.Actor()) && !botw::RemoveActor(g_Puppet.Actor()), "an apple is removed, once");
                return;
            }
            if (g_Frames < 440) return;
            Say(!g_Puppet.Actor() && g_GoneApples == 1, "it is gone, and the mod is told once");
            g_Puppet.Remove();
            return Next();
        }
        case 12: {                                         // an enemy: it attacks, then it is beaten
            static uintptr_t s_Enemy = 0;
            if (g_Frames == 1) g_Thing.Make("Enemy_Bokoblin_Junior", Beside(0, 3));
            g_Thing.Update();
            if (!s_Enemy && g_Thing.Here()) {
                s_Enemy = g_Thing.Actor();
                base::Log("%s with %d quarters of a heart", botw::NameOf(s_Enemy), botw::LifeOf(s_Enemy) ? *botw::LifeOf(s_Enemy) : -1);
            }
            if (g_Frames % 60 == 0 && g_Thing.Actor()) base::Log("it does %s", botw::AnimationOf(g_Thing.Actor()));
            static bool s_Rush = false;
            uint8_t& attacked = botw::Field<uint8_t>(botw::LinkActor(), game::Player_flurryAsked);
            if (g_Frames == 100) attacked = 1;             // as an enemy's attack does
            if (g_Frames == 110) s_Rush = g_RushAsked != 0 && !attacked;
            if (g_Frames < 180) return;
            static unsigned s_End = 0;
            if (!s_End) {
                s_End = g_Frames;
                Say(s_Rush, "an attack asks for a flurry rush");
                g_Enemy = g_Thing.Actor();
                if (int* life = g_Thing.Actor() ? botw::LifeOf(g_Thing.Actor()) : nullptr) *life = 0;
            }
            if (g_Frames < s_End + 300 && !g_DropsAsked) return;
            Say(g_DropsAsked == 1, "it is beaten, and asks once what it may leave behind");
            return Next();
        }
        case 13: {                                         // one that may not think, is moved, and dies at once
            static uintptr_t s_Enemy = 0;
            static unsigned s_Here = 0;
            static botw::Matrix s_At;
            if (g_Frames == 1) g_Puppet.Make("Enemy_Bokoblin_Junior", Beside(0, 4));
            g_Puppet.Update();
            if (!s_Here) {
                if (g_Frames > 600) { Say(false, "another enemy is there"); return Next(); }
                if (!g_Puppet.Here()) return;
                s_Here = g_Frames;
                g_Still = s_Enemy = g_Puppet.Actor();
                unsigned held = 0;
                botw::EachActor([&](uintptr_t a) { if (Equal(botw::NameOf(a), g_Look.weapon[0])) held += botw::HolderOf(a) == botw::LinkActor(); });
                if (g_Look.weapon[0][0]) Say(held == 1, "Link holds his weapon");          // the save may have none
                Say(!botw::LinkAttacks() && !botw::LinkGuards(), "he neither attacks nor guards");
                return;
            }
            const unsigned since = g_Frames - s_Here;
            const auto moved = [&] {
                const botw::Matrix& now = botw::PlaceOf(s_Enemy);
                const float x = now.X() - s_At.X(), z = now.Z() - s_At.Z();
                return x * x + z * z;
            };
            if (since == 40) s_At = botw::PlaceOf(s_Enemy);
            if (since == 130) {
                const botw::Matrix& now = botw::PlaceOf(s_Enemy);
                base::Log("asked %u times whether it may think; it moved by %.2f %.2f %.2f", g_ThinkAsked.load(), now.X() - s_At.X(), now.Y() - s_At.Y(),
                          now.Z() - s_At.Z());
                // On a slope it slides a little. If it could think, it would have come at Link by now.
                Say(g_ThinkAsked > 60 && moved() < 1.0f, "an enemy that may not think stays where it is");
                s_At = Beside(2, 5);
                botw::PutActor(s_Enemy, s_At);
            }
            if (since == 134) {
                Say(moved() < 0.1f, "it is put elsewhere");
                g_Enemy = s_Enemy;
                botw::KillActor(s_Enemy);
            }
            if (since < 134 || (since < 400 && g_Puppet.Actor())) return;
            base::Log("%u frames later, told of %u", since - 134, g_GoneEnemies.load());
            Say(!g_Puppet.Actor() && g_GoneEnemies, "it is killed, and the mod is told");
            return Next();
        }
        case 14: {                                         // hearts, money, the clock, sounds, a stamp
            static int s_Rupees = 0;
            static float s_Hour = 0;
            if (g_Frames == 1) {
                g_Puppet.Remove();
                g_LetHimBeHurt = true;
                const int most = botw::MostHearts();
                Say(most >= 12 && most % 4 == 0 && botw::SetHearts(5) && botw::Hearts() == 5 && botw::SetHearts(999) && botw::Hearts() == most,
                    "his hearts are set, and no more than he can have");
                Say(!botw::SetMostHearts(13) && botw::SetMostHearts(most + 4) && !botw::SetMostHearts(124), "a heart more, and nothing impossible");
                const char* const chest = g_Chests[g_ChestCount - 1].name;                 // it can be closed again, the paraglider stays his
                Say(botw::SetFlag(chest, true) && botw::SetFlag(chest, true) && botw::SetFlag(chest, false) && botw::SetFlag("IsGet_PlayerStole2", true) &&
                    !botw::SetFlag("IsGet_PlayerStole2", false) && !botw::SetFlag("NoSuchFlag", true) && !botw::SetNumber("NoSuchNumber", 1),
                    "whether a flag was set");
                Say(!botw::SetFlag("MapTower_07", true) && botw::ForceFlag("MapTower_07", true), "a flag of the game's own takes force");
                Say(!botw::SetNumber("Location_Dungeon001", 1) && botw::ForceNumber("Location_Dungeon001", 1), "and so does a number");
                s_Rupees = botw::Rupees();
                Say(botw::AddRupees(120) && botw::AddRupees(-20) && botw::Rupees() == s_Rupees + 100 && !botw::AddRupees(-s_Rupees - 101),
                    "rupees come and go at once, but not more than he has");
                s_Hour = botw::Hour();
                Say(s_Hour >= 0 && s_Hour < 24 && !botw::SetHour(24) && botw::SetHour(s_Hour < 8 ? 9.5f : 6.5f), "the clock is set");
                if (!botw::SetHour(15.5f)) base::Log("the story doesn't let it get late yet");
                else botw::SetHour(s_Hour < 8 ? 9.5f : 6.5f);
                Say(botw::PlaySound("GameStart") && !botw::PlaySound("NoSuchSoundAtAll"), "a sound, and none that doesn't exist");
                Say(botw::PutStamp(botw::Stamp::Star, g_At.X(), g_At.Y(), g_At.Z()) && !botw::PutStamp(botw::Stamp::Star, 0, 0, 0), "a stamp is on its way");
                base::Log("he can have %d quarters, has %d rupees, it was %f o'clock", most, s_Rupees, s_Hour);
            }
            if (g_Frames == 60) {
                const float now = botw::Hour(), want = s_Hour < 8 ? 9.5f : 6.5f;
                Say(now >= want && now < want + 0.2f, "it is that late some frames later");
                Say(botw::Rupees() == s_Rupees + 100 && botw::GetNumber("CurrentRupee") == s_Rupees + 100, "the save has the rupees, too");
                Say(botw::LastStamp() == botw::Stamped::Yes, "the stamp is on the map");
                Say(botw::MayTravel(), "he may travel");
                Look("hearts");
            }
            // All nine kinds in a row, to see on the map what each of them is.
            constexpr unsigned kFirst = static_cast<unsigned>(botw::Stamp::Sword);
            if (g_Frames >= 70 && g_Frames % 5 == 0 && g_Frames < 115) {
                const unsigned i = (g_Frames - 70) / 5;
                botw::PutStamp(static_cast<botw::Stamp>(kFirst + i), g_At.X() - 400 + 100 * static_cast<float>(i), g_At.Y(), g_At.Z() + 150);
            }
            if (g_Frames == 130) base::pad::Press(Mask(Button::Minus), 3);
            // Heavy rain, wherever he is; and it gets four in the morning, as if he had waited.
            static int s_Day = 0;
            static bool s_Asked = true;
            static unsigned s_Runs = 0;
            if (g_Frames >= 200 && g_Frames < 400) s_Runs += botw::ClockRuns();
            if (g_Frames >= 200 && g_Frames < 420) s_Asked = botw::AskForWeather(botw::Weather::HeavyRain) && s_Asked;
            if (g_Frames == 200) {
                base::Log("the climate is %d, the weather %d", botw::Climate(), static_cast<int>(botw::WeatherNow()));
                s_Day = botw::GetNumber("WM_NumberOfDays");
                Say(botw::Climate() >= 0 && botw::WeatherNow() != botw::Weather::Unknown, "there is a climate, and weather");
                Say(botw::PassTo(4), "he could have waited until four");
            }
            if (g_Frames == 410) {
                base::Log("day %d, then %d; %f o'clock, it ran in %u of 200 frames", s_Day, botw::GetNumber("WM_NumberOfDays"), botw::Hour(), s_Runs);
                Say(botw::Hour() >= 4 && botw::Hour() < 4.4f && !g_Waited, "it is four, and that was no waiting of his own");
                Say(s_Asked && botw::WeatherNow() == botw::Weather::HeavyRain, "heavy rain, as asked for");
                Look("rain");
            }
            if (g_Frames < 430) return;
            g_LetHimBeHurt = false;
            return Next();
        }
        case 15: {                                         // the page of settings, as a player uses it
#if MOD_DEV
            const auto hold = [](uint64_t buttons) { base::pad::Pretend(buttons, {}); };
            const unsigned f = g_Frames;
            hold(f < 10 ? Mask(Button::Down) | Mask(Button::A) : f >= 30 && f < 34 ? Mask(Button::Down) : f >= 50 && f < 54 ? Mask(Button::Right) :
                 f >= 160 && f < 164 ? Mask(Button::B) : 0);
            if (f == 20) Say(g_Page.IsOpen(), "the page of settings opens");
            if (f == 70) {
                Say(!g_Settings[0].Get() && g_Settings[1].Get() == 2, "right changes the row he is on");
                Look("settings");
            }
            if (f < 190) return;
            char text[64] = {};
            size_t n = 0;
            const bool read = base::ReadWhole("sd:/SDK Test page/settings.txt", text, sizeof(text) - 1, n);
            Say(!g_Page.IsOpen() && read && Equal(text, "first_one=0\nsecond_one=2\n"), "it is closed, and the file has what was chosen");
            base::DeleteFolder("sd:/SDK Test page");
#endif
            return Next();
        }
        case 16: {                                         // to another place, near and far
            static float s_X = 0, s_Z = 0;
            static unsigned s_Loads = 0, s_Again = 0, s_Left = 0;
            const float x = g_At.X() - s_X, z = g_At.Z() - s_Z;
            if (g_Frames == 1) {
                s_X = g_At.X() + 30;
                s_Z = g_At.Z();
                Say(botw::Warp(s_X, g_At.Y() + 2, s_Z), "he is taken 30 metres away");
            }
            if (g_Frames == 15) Say(x * x + z * z < 1, "he is there");
            if (g_Frames == 60) {                          // solid ground in front of a shrine on the other side of the map
                s_X = 2308;
                s_Z = -935.8f;
                g_Gone = 0;
                Say(Equal(botw::MapType(), "MainField") && botw::Warp(s_X, 214, s_Z), "fast travel to a place without a name");
            }
            if (g_Frames < 60) return;
            if (!g_Gone && g_Frames > 60) {                // still here: the game shows how he goes
                s_Left = g_Frames - 60;
                s_Again += botw::Warp(g_At.X() + 5, g_At.Y(), g_At.Z());
            }
            s_Loads += g_Gone > 10;
            if (g_Frames < 900 && !(s_Loads && x * x + z * z < 100 * 100 && g_Frames > 120)) return;
            Say(s_Loads && x * x + z * z < 100 * 100, "after a loading screen he is there");
            Say(s_Left && !s_Again, "nobody takes him elsewhere meanwhile");
            base::Log("he left after %u frames", s_Left);
            base::Log("he is at %f %f %f in %s", g_At.X(), g_At.Y(), g_At.Z(), botw::MapName());
            Look("travelled");
            return Next();
        }
        case kSaves:                                       // as a player does it, in the menu (above)
            if (g_Frames == 60) base::pad::Press(Mask(Button::Plus), 3);
            if (g_Frames < 120 || (!g_Saved && g_Frames < 900)) return;
            Say(g_Saved == 1234, "the game saves, and what the mod keeps, too");
            g_Mark = 5678;
            return Next();
        case 18: {                                         // he glides
#if MOD_DEV
            static unsigned s_Glides = 0, s_Down = 0;
            static botw::Matrix s_Ground;
            if (g_Frames == 60) s_Ground = g_At;
            if (g_Frames == 60) {
                Say(!botw::Gliding(), "he stands");
                botw::SetFlag("IsGet_PlayerStole2", true);
                Say(botw::GiveLink("PlayerStole2") == botw::Gave::Yes, "he gets the paraglider");
            }
            if (g_Frames == 150) botw::Warp(g_At.X(), g_At.Y() + 200, g_At.Z());
            if (g_Frames > 170) s_Glides += botw::Gliding();
            base::pad::Pretend(g_Frames > 175 && g_Frames % 20 < 5 && !s_Glides ? Mask(Button::X) : 0, {});
            if (s_Glides == 20) Look("glides");
            if (g_Frames < 900 && s_Glides < 40) return;
            if (!s_Down) {
                Say(s_Glides == 40, "and glides");
                botw::Warp(s_Ground.X(), s_Ground.Y() + 0.5f, s_Ground.Z());
            }
            if (++s_Down < 120) return;
#endif
            return Next();
        }
        case kTalk: {                                      // the boxes are answered (above); now what happens to him
            static unsigned s_Since = 0;
            ++s_Since;
            if (s_Since == 1) {
                for (unsigned& n : g_Heard) n = 0;
                g_Thing.Remove();
                g_Thing.Make("Enemy_Golem_Junior", Beside(0, 25));
                Say(botw::SetFlag("Clear_Dungeon119", false), "a shrine's flag");
            }
            if (s_Since == 30) botw::SetFlag("Clear_Dungeon119", true);
            static std::atomic<unsigned> s_Ran{0};
            static unsigned s_Asked = 0;                   // more than there is room for at a time: each ends at once and makes room for the next
            if (s_Since % 10 == 5 && s_Asked < 6) s_Asked += base::StartThread([](void*) { ++s_Ran; }, nullptr, "short");
            if (s_Since == 120) Say(s_Asked == 6 && s_Ran == 6, "six short threads, one after the other");
#if MOD_DEV
            if (s_Since < 10) base::pad::Pretend(s_Since > 2 && s_Since < 7 ? Mask(Button::Down) | Mask(Button::Y) : 0, {});
#endif
            g_Thing.Update();
            const uintptr_t boss = g_Thing.Actor();
            static unsigned s_There = 0;
            if (boss && ++s_There == 60) {
                base::Log("%u flags, %u numbers", botw::FlagCount(false), botw::FlagCount(true));
                Say(g_Inspector.Shown() && botw::FlagCount(false) > 20000 && botw::FlagCount(true) > 1000, "the inspector, and all the flags there are");
                Look("inspector");
                if (int* life = botw::LifeOf(boss)) *life = 0;
            }
            if (s_There == 90 && boss) botw::KillActor(boss);
            if (s_Since < 600 && !(g_Heard[3] && s_Since > 200)) return;
            Say(g_Heard[3] == 1, "a boss is beaten, and the mod hears of it once");
            Say(g_Heard[1] == 1, "the same for a shrine");
            Say(!g_Heard[2] && !g_Heard[4], "and of nothing that hasn't happened");
            base::Log("told of %u items, %u shrines, %u quests, %u bosses, %u beasts", g_Heard[0], g_Heard[1], g_Heard[2], g_Heard[3], g_Heard[4]);
            g_Thing.Remove();
            g_Inspector.Show(false);
            return Next();
        }
        case kDies: {                                      // he dies, and the last save is loaded
            static uint32_t s_Loads = 0;
            g_LetHimBeHurt = true;
            if (g_Frames == 1) {
                s_Loads = g_Loads;
                for (unsigned& n : g_Heard) n = 0;
            }
            if (g_Loads == s_Loads) {
                if (g_Frames % 200 == 30) botw::HurtLink(400, false);
                if (g_Frames > 200 && g_Frames % 60 == 0) base::pad::Press(Mask(Button::A), 3);
                if (g_Frames < 2400) return;
            } else if (g_Gone || g_Frames < 200) {         // back again: time enough for news that would be wrong
                g_Gone = 0;
                static unsigned s_Back = 0;
                if (++s_Back < 120) { g_Frames = 2; return; }
                g_Frames = 200;
                return;
            }
            Say(g_Loads == s_Loads + 1 && g_How == static_cast<uint32_t>(botw::Kept::Read), "a save is loaded, and the mod gets what it kept");
            Say(g_LoadedMark && g_LoadedMark == g_Saved, "as it was when the game saved last");
            Say(!g_Heard[1] && !g_Heard[2] && !g_Heard[3] && !g_Heard[4], "what is in the save is no news");
            g_LetHimBeHurt = false;
            return Next();
        }
        case kLast:
            if (g_Frames < 90) return;                     // time for the last picture
            base::Log("TEST done");
            return Next();
        default: return;
    }
}

}  // namespace

void ModMain() {
    base::StartFiles();
    base::RedirectFiles([](const char*, base::FileUse, char (&)[128]) { return false; }, nullptr);
    base::pad::Start();
    base::screen::Start();
    base::screen::OnReady(Early);
    base::screen::OnFrame(Picture);
    botw::StartWorld();
    botw::StartTwins();
    botw::StartClock();
    botw::OnWait([](float) { g_Waited = true; });
    for (int twice = 0; twice < 2; ++twice) {
        botw::HoldStart(Hold);
        botw::StartChests(Opened);
        botw::StartMap();
    }
    botw::AskBeforeChests(MayOpen);
    botw::AskBeforeDying([] { return g_MayDie; });
    const auto gone = [](uintptr_t actor) {
        base::Log("gone: %s", botw::NameOf(actor));
        g_GoneApples += actor == g_Apple;
        g_GoneEnemies += actor == g_Enemy;
    };
    const auto mayRush = [] { ++g_RushAsked; return true; };
    botw::OnGone(gone);
    botw::AskBeforeDrops([](uintptr_t actor) {
        g_DropsAsked += actor == g_Enemy;
        return false;
    });
    botw::AskBeforeFlurryRush(mayRush);
    botw::AskBeforeBowTime([] { return true; });
    botw::AskBeforeThinking([](uintptr_t actor) {
        if (actor != g_Still) return true;
        ++g_ThinkAsked;
        return false;
    });
    botw::KeepInSave({"sdk_test.sav", 1, PutMark, GotMark});
    botw::OnNews(Hear);
    botw::StartTalk();
    botw::OnFrame(Step);
    botw::OnFrame([] { g_Inspector.Look(); });
    const unsigned hooks = base::HookCount();
    botw::OnGone(gone);
    botw::AskBeforeFlurryRush(mayRush);
    Say(base::HookCount() == hooks, "asked for a second time nothing is hooked again");
    Say(base::HooksFailed() == 0, "all hooks are set");
    base::Log("%u hooks", base::HookCount());
}
