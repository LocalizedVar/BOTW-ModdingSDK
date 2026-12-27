// Goes through the SDK by itself, in the game, and writes to the log what happened: "TEST ok <what>" or "TEST FAIL <what>", at the end "TEST done".
// It loads the newest save, moves Link about and opens chests: only for a copy of the emulator. tests/game.py builds and runs it.
#include <atomic>
#include <initializer_list>
#include "base/files.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#include "base/system.hpp"
#include "botw/actors.hpp"
#include "botw/chests.hpp"
#include "botw/flags.hpp"
#include "botw/items.hpp"
#include "botw/link_twin.hpp"
#include "botw/proc.hpp"
#include "botw/world.hpp"

namespace {

using base::pad::Button;
using base::pad::Mask;

void Say(bool ok, const char* what) { base::Log("TEST %s %s", ok ? "ok" : "FAIL", what); }
bool Equal(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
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
    Say(base::RemoveFile(kPath) && !is(""), "a file is removed");
    base::DeleteFolder(kFolder);
}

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
    // Eden keeps the end of its log to itself until there is more.
    if (s_Pictures % 10 == 0) base::Log("FILL %s", ".......................................................................................................");
    if (s_Added && s_Pictures == s_Added + 10) Say(g_Early == 1 && g_Late == 1, "OnReady, early and late");
    botw::Matrix at;
    if (g_Held >= 60 && s_Pictures % 60 == 0 && !botw::Link(at)) base::pad::Press(Mask(Button::A), 3);       // on through the title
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
constexpr unsigned kLast = 14;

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

bool g_LetHimBeHurt = false;
void Step() {
    const bool there = botw::Link(g_At);
    ++(there ? g_Frames : g_Gone);
    if (there) {                                           // cold, enemies, a fall: nothing may end the test
        int* life = botw::Method<int*(uintptr_t)>(botw::LinkActor(), game::Actor_getLife)(botw::LinkActor());
        if (life && *life > 0 && !g_LetHimBeHurt) *life = 12;
    }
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
            return Next();
        }
        case 2: {
            float across = 9, up = 9, metres = 0;
            const bool seen = botw::InPicture(g_At.X(), g_At.Y() + 1, g_At.Z(), across, up, metres);
            Say(seen && across > -1 && across < 1 && up > -1 && up < 1 && metres > 0.3f && metres < 30, "Link is in the picture");
            Say(botw::LinkLook(g_Look) && botw::LinkPose(g_Pose), "what he wears and how he stands");
            base::Log("he wears %s, %s, %s and has %s, %s, %s", g_Look.clothes[0], g_Look.clothes[1], g_Look.clothes[2],
                      g_Look.weapon[0], g_Look.weapon[1], g_Look.weapon[2]);
            const botw::Gave gave = botw::GiveLink("Item_Fruit_A");
            Say(gave != botw::Gave::Failed && !botw::GetFlag("NoSuchFlag") &&
                !botw::ChestOpened("MainField_TBox_None_1"), "an apple, and flags that don't exist");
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
                base::Log("LOOK twin");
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
            if (g_Frames == 300) base::Log("LOOK chest closed: %s", g_Chest->name);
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
                base::Log("LOOK chest open: %s", g_Chest->name);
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
            Say(*botw::LifeOf(botw::LinkActor()) == s_Before - 2, "a blow takes half a heart");
            g_LetHimBeHurt = false;
            return Next();
        }
        case 11: {                                         // an apple he picks up, another that is removed
            if (g_Frames == 1) {
                botw::Matrix at = Beside(0, 0.7f);
                at.m[1][3] += 1;                           // it falls
                g_Thing.Make("Item_Fruit_A", at);
            }
            if (g_Frames == 60) base::Log("LOOK apple");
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
                Say(g_ThinkAsked > 60 && moved() < 0.1f, "an enemy that may not think stays where it is");
                s_At = Beside(2, 5);
                botw::PutActor(s_Enemy, s_At);
            }
            if (since == 134) {
                Say(moved() < 0.1f, "it is put elsewhere");
                g_Enemy = s_Enemy;
                botw::KillActor(s_Enemy);
            }
            if (since < 134 || (since < 400 && g_Puppet.Actor())) return;
            Say(!g_Puppet.Actor() && g_GoneEnemies, "it is killed, and the mod is told");
            return Next();
        }
        case kLast:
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
    for (int twice = 0; twice < 2; ++twice) {
        botw::HoldStart(Hold);
        botw::StartChests(Opened);
    }
    botw::AskBeforeChests(MayOpen);
    botw::OnGone([](uintptr_t actor) {
        base::Log("gone: %s", botw::NameOf(actor));
        g_GoneApples += actor == g_Apple;
        g_GoneEnemies += actor == g_Enemy;
    });
    botw::AskBeforeDrops([](uintptr_t actor) {
        g_DropsAsked += actor == g_Enemy;
        return false;
    });
    botw::AskBeforeFlurryRush([] { ++g_RushAsked; return true; });
    botw::AskBeforeBowTime([] { return true; });
    botw::AskBeforeThinking([](uintptr_t actor) {
        if (actor != g_Still) return true;
        ++g_ThinkAsked;
        return false;
    });
    botw::OnFrame(Step);
    Say(base::HooksFailed() == 0, "all hooks are set");
    base::Log("%u hooks", base::HookCount());
}
