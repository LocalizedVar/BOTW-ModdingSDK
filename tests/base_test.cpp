// src/base on a PC: the log's texts, files on an SD card made of memory, the controller, hooks and the edges of the texture.
#include <map>
#include <string>
#include "base/files.cpp"
#include "base/format.cpp"
#include "base/pad.cpp"
#include "base/pad_game.cpp"
#include "base/screen.cpp"
#include "base/thread.cpp"

// ---- the console ----
static unsigned g_Redirected = 0;
static int g_Stub;
namespace base::detail {
bool Refuse(uint32_t) { return false; }
static bool g_CantHook = false;
bool Redirect(uint32_t, void*, void*& original) { ++g_Redirected; original = g_CantHook ? nullptr : &g_Stub; return !g_CantHook; }
bool ReplaceSlot(uint32_t, void*) { ++g_Redirected; return true; }
}  // namespace base::detail
extern "C" void* nvnBootstrapLoader(const char*) { return nullptr; }

static std::map<std::string, std::string> g_Card;
static std::string g_Open;
static int g_StopAfter = -1;                               // the console is switched off after so many changes to the card; -1 never
static bool Off() { return g_StopAfter == 0 || (g_StopAfter > 0 && --g_StopAfter < 0); }
static bool g_Full = false, g_Unsure = false;               // g_Unsure: nothing can be opened
namespace nn::fs {
uint32_t OpenFile(FileHandle*, const char* path, int) {
    if (g_Unsure) return 1;
    if (!g_Card.count(path)) return kPathNotFound;
    g_Open = path;
    return 0;
}
void CloseFile(FileHandle) {}
uint32_t CreateFile(const char* path, long size) { if (Off() || g_Card.count(path)) return 1; g_Card[path] = std::string(size, '\0'); return 0; }
uint32_t CreateDirectory(const char*) { return 0; }
uint32_t GetFileSize(long* out, FileHandle) { *out = static_cast<long>(g_Card[g_Open].size()); return 0; }
uint32_t SetFileSize(FileHandle, long size) { if (Off()) return 1; g_Card[g_Open].resize(size); return 0; }
uint32_t ReadFile(FileHandle, long at, void* to, unsigned long size) { memcpy(to, g_Card[g_Open].data() + at, size); return 0; }
uint32_t WriteFile(FileHandle, long at, const void* from, unsigned long size, const WriteOption&) {
    if (g_Full || Off()) return 1;
    g_Card[g_Open].replace(at, size, static_cast<const char*>(from), size);
    return 0;
}
uint32_t FlushFile(FileHandle) { return 0; }
uint32_t DeleteFile(const char* path) { return Off() || !g_Card.erase(path); }
uint32_t RenameFile(const char* from, const char* to) {
    if (Off() || !g_Card.count(from) || g_Card.count(to)) return 1;
    g_Card[to] = g_Card[from];
    g_Card.erase(from);
    return 0;
}
uint32_t GetEntryType(DirectoryEntryType*, const char*) { return 1; }
static unsigned g_Listed = 0;
uint32_t OpenDirectory(DirectoryHandle*, const char* path, int) { g_Listed = 0; return strcmp(path, "sd:/") != 0; }
uint32_t ReadDirectory(long* n, DirectoryEntry* to, DirectoryHandle, long) {
    *n = g_Listed < g_Card.size();
    if (*n) strcpy(to->name, std::next(g_Card.begin(), g_Listed++)->first.c_str() + 4);
    return 0;
}
void CloseDirectory(DirectoryHandle) {}
uint32_t DeleteDirectoryRecursively(const char*) { return 0; }
static unsigned g_Commits = 0;
uint32_t CommitSaveData(const char*) { ++g_Commits; return 0; }
uint32_t MountSdCardForDebug(const char*) { return 0; }
}  // namespace nn::fs

static uint32_t g_NoThread = 0;                            // what CreateThread says
static unsigned g_Started = 0;
namespace nn::os {
static void (*g_Run)(void*);
static void* g_With;
static std::string g_Ended;                                // what was done with one that has ended
uint32_t CreateThread(ThreadType*, void (*run)(void*), void* with, void*, unsigned long, int) { g_Run = run; g_With = with; return g_NoThread; }
void WaitThread(ThreadType*) { g_Ended += "waited "; }
void DestroyThread(ThreadType*) { g_Ended += "destroyed "; }
void StartThread(ThreadType*) { ++g_Started; }
void SetThreadName(ThreadType*, const char*) {}
void SleepThread(TimeSpan) {}
}  // namespace nn::os

static nn::hid::State g_State;
namespace nn::hid {
int GetNpadStates(NpadHandheldState* out, int, const uint32_t&) { static_cast<State&>(*out) = g_State; return 1; }
int GetNpadStates(NpadJoyDualState* out, int, const uint32_t&) { static_cast<State&>(*out) = g_State; return 1; }
int GetNpadStates(NpadFullKeyState* out, int, const uint32_t&) { static_cast<State&>(*out) = g_State; return 1; }
}  // namespace nn::hid

// ---- the tests ----
static bool Is(const char* want, const char* format, ...) {
    char text[64];
    va_list args;
    va_start(args, format);
    const unsigned n = base::Format(text, sizeof(text), format, args);
    va_end(args);
    if (!strcmp(text, want) && n == strlen(want)) return true;
    printf("      \"%s\" gives \"%s\", not \"%s\"\n", format, text, want);
    return false;
}
static unsigned FormatShort(char* text, unsigned size, const char* format, ...) {
    va_list args;
    va_start(args, format);
    const unsigned n = base::Format(text, size, format, args);
    va_end(args);
    return n;
}

static void Texts() {
    bool ok = Is("   42|42   |00042|-0042", "%5d|%-5d|%05d|%05d", 42, 42, 42, -42);
    ok &= Is("-9223372036854775808 18446744073709551615", "%lld %llu", INT64_MIN, UINT64_MAX);
    ok &= Is("beef BEEF 0", "%x %X %x", 0xbeef, 0xbeef, 0);
    ok &= Is("(null) ab   |  ab|abc", "%s %-5s|%4s|%.3s", static_cast<const char*>(nullptr), "ab", "ab", "abcdef");
    ok &= Is("c % ", "%c %% ", 'c');
    Check(ok, "numbers and texts, with widths");
    ok = Is("3.14 1.000 -0.5 3", "%.2f %.3f %.1f %.0f", 3.14159, 0.9996, -0.5, 2.5);
    ok &= Is("    3.14|3.14    |00003.14", "%8.2f|%-8.2f|%08.2f", 3.14159, 3.14159, 3.14159);
    ok &= Is("? ?", "%f %f", 1e30, static_cast<double>(NAN));
    Check(ok, "numbers with a point");
    ok = Is("5|7", "%hu|%u", 5, 7);
    ok &= Is("5 text", "%hhu %s", 5, "text");
    ok &= Is("+5|7| 5|-5", "%+d|%d|% d|%+d", 5, 7, 5, -5);
    ok &= Is("0005|ff|  007|+1.5", "%.4d|%#x|%5.3u|%+.1f", 5, 255, 7, 1.5);
    ok &= Is("5|%g|%d", "%d|%g|%d", 5, 1.5, 9);
    Check(ok, "what else printf knows; after what isn't known nothing is read any more");
    char eight[9] = "########";
    Check(FormatShort(eight, 8, "%s", "0123456789") == 7 && !strcmp(eight, "0123456"), "a line that is too long is cut off");
}

static bool Reads(const char* path, const char* want) {
    char text[64] = {};
    size_t n = 0;
    return base::ReadWhole(path, text, sizeof(text), n) && std::string(text, n) == want;
}
static bool g_WantsSaves = false;
static void Files() {
    constexpr const char* kPath = "sd:/settings.txt";
    Check(!base::WriteWhole(kPath, "early", 5), "nothing is written before the card is there");
    base::g_State = 2;
    Check(base::WriteWhole(kPath, "old", 3) && Reads(kPath, "old") &&
          base::WriteWhole(kPath, "newer", 5) && Reads(kPath, "newer") && g_Card.size() == 1, "a file is made and replaced");
    Check(base::WriteWhole(kPath, "", 0) && Reads(kPath, ""), "an empty one, too");
    bool whole = true;
    size_t stops = 0;
    const auto one = [&](const char* a, const char* b) { return Reads(kPath, a) || Reads(kPath, b); };
    for (int stop = 0; stop < 12; ++stop) {
        for (int second = 0; second < 12; ++second) {      // switched off again while it is written anew
            g_Card.clear();
            g_StopAfter = -1;
            base::WriteWhole(kPath, "old", 3);
            g_StopAfter = stop;
            if (base::WriteWhole(kPath, "newer", 5)) break;
            g_StopAfter = -1;
            ++stops;
            whole = whole && one("old", "newer");
            const bool isNew = Reads(kPath, "newer");
            g_StopAfter = second;
            const bool done = base::WriteWhole(kPath, "again", 5);
            g_StopAfter = -1;
            whole = whole && one(isNew ? "newer" : "old", "again") && (!done || Reads(kPath, "again")) &&
                    base::WriteWhole(kPath, "last", 4) && Reads(kPath, "last") && g_Card.size() == 1;
        }
    }
    Check(whole && stops >= 48, "switched off at any point, and once more: the old file or the new one is there, and it can be written again");
    whole = true;
    for (int stop = 0; stop < 6; ++stop) {
        g_Card.clear();
        g_StopAfter = stop;
        base::WriteWhole(kPath, "first", 5);
        g_StopAfter = -1;
        whole = whole && (Reads(kPath, "first") || !base::ReadWhole(kPath, nullptr, 0, stops));
    }
    Check(whole, "the first time there is the whole file, or none");
    g_Card = {{kPath, "old"}, {std::string(kPath) + ".new", "newer"}, {std::string(kPath) + ".part", "ne"}};
    Check(base::RemoveFile(kPath) && !base::ReadWhole(kPath, nullptr, 0, stops) && g_Card.empty() && !base::RemoveFile(kPath), "a removed file stays away");
    g_Card = {{std::string(kPath) + ".new", "newer"}};
    Check(base::MoveFile(kPath, "sd:/other") && Reads("sd:/other", "newer") && g_Card.size() == 1, "a file a crash has left half renamed can be moved");
    g_Card = {{kPath, "a"}, {"sd:/other.new", "b"}};
    Check(!base::MoveFile(kPath, "sd:/other") && Reads(kPath, "a") && Reads("sd:/other", "b") && !base::MoveFile("sd:/none", "sd:/x"),
          "none is moved over another one, or that isn't there");
    std::string names;
    base::ListFiles("sd:/", [](void* to, const char* name) { *static_cast<std::string*>(to) += std::string(name) + " "; }, &names);
    base::ListFiles("sd:/none", [](void* to, const char*) { static_cast<std::string*>(to)->clear(); }, &names);
    Check(names == "other settings.txt ", "the files of a folder");
    bool each = true;
    for (int stop = 0; stop < 12; ++stop) {                // switched off after each step of saving
        g_Card.clear();
        base::WriteWhole(kPath, "old", 3);
        g_StopAfter = stop;
        base::WriteWhole(kPath, "newer", 5);
        g_StopAfter = -1;
        names.clear();
        base::ListFiles("sd:/", [](void* to, const char* name) { *static_cast<std::string*>(to) += std::string(name) + " "; }, &names);
        each = each && names == std::string(kPath + 4) + " ";
    }
    Check(each, "a file is in the list once and by its name, whenever the console was switched off");
    g_Card.clear();
    base::WriteWhole(kPath, "old", 3);
    g_Full = true;
    const bool said = !base::WriteWhole(kPath, "newer", 5);
    g_Full = false;
    Check(said && Reads(kPath, "old") && g_Card.size() == 1, "a full card: the old file stays, and nothing is left lying around");
    g_Unsure = true;
    const bool unsure = !base::IsMissing(kPath) && !base::IsMissing("sd:/none") && !Reads(kPath, "old");
    g_Unsure = false;
    g_Card["sd:/half.new"] = "newer";
    Check(unsure && !base::IsMissing(kPath) && base::IsMissing("sd:/none") && !base::IsMissing("sd:/half"), "one that can't be opened isn't missing");
    Check(!base::WriteWhole((std::string("sd:/") + std::string(600, 'x')).c_str(), "x", 1), "a path that is too long is turned down");

    g_Redirected = 0;
    base::RedirectFiles([](const char*, base::FileUse, char (&)[128]) { return false; }, nullptr);
    Check(g_Redirected == 7 && base::OnCommit("save") == 0 && nn::fs::g_Commits == 1, "RedirectFiles takes OpenFile, too, and needs no commit function");
    base::RedirectFiles(nullptr, [] { return g_WantsSaves; });
    base::OnCommit("save");
    g_WantsSaves = true;
    base::OnCommit("save");
    Check(nn::fs::g_Commits == 2, "a commit function decides whether the system's save is touched");
}

static nn::hid::State Poll() {
    nn::hid::NpadFullKeyState s[1];
    base::pad::OnGetStates(s, 1, 0u);
    return s[0];
}
static void Controller() {
    using namespace base::pad;
    g_State = {0, Mask(Button::A) | Mask(Button::B), 32767, 0, -32767, 16384, 1, 0};
    Hide(Mask(Button::A), 2);
    const uint64_t first = Poll().buttons, second = Poll().buttons, third = Poll().buttons;
    Check(first == Mask(Button::B) && second == first && third == g_State.buttons && Held(Button::A), "a button is hidden for two polls, but still held");
    HideAll(1);
    Press(Mask(Button::X), 1);
    const nn::hid::State all = Poll(), after = Poll();
    Check(all.buttons == Mask(Button::X) && !all.leftX && !all.rightX && after.buttons == g_State.buttons && after.rightX == -32767,
          "all is hidden, one is pressed for it");
    Press(Mask(Button::X), 100);
    StopPressing();
    Check(Poll().buttons == g_State.buttons, "pressing can be stopped");
    float x, y, rx, ry;
    LeftStick(x, y);
    RightStick(rx, ry);
    Check(x == 1 && y == 0 && rx == -1 && ry > 0.49f && ry < 0.51f, "both sticks");
    Pretend(Mask(Button::Y), {0, 0.5f, 1, -1});
    const nn::hid::State p = Poll();
    Check(p.buttons == (g_State.buttons | Mask(Button::Y)) && p.leftX == 0 && p.leftY == 16383 && p.rightX == 32767 && p.rightY == -32767,
          "a script moves both sticks");
    Pretend(0, {});
}

static void Unplugged() {
    using namespace base::pad;
    const auto poll = [](auto style, uint32_t id) { decltype(style) s[1]; OnGetStates(s, 1, id); };
    const auto ask = [&](bool pro, bool handheld) {        // as the game does: each style by itself
        g_State.attributes = pro;
        poll(nn::hid::NpadFullKeyState{}, 0);
        g_State.attributes = 0;
        poll(nn::hid::NpadJoyDualState{}, 0);
        g_State.attributes = handheld;
        poll(nn::hid::NpadHandheldState{}, 0x20);
    };
    g_State = {0, Mask(Button::A), 32767, 0, 0, 0, 1, 0};
    float x, y;
    ask(true, false);
    ask(true, false);
    const bool held = Held(Button::A);
    ask(false, false);
    LeftStick(x, y);
    Check(held && !Held(Button::A) && x == 0, "nothing is held on a controller that is gone; the styles that aren't there don't matter");
    ask(true, false);
    ask(false, true);
    Check(Held(Button::A), "from one controller to another");
}

static int g_Seven = 7;
static void Threads() {
    const auto start = [] { return base::StartThread([](void*) {}, nullptr, "test"); };
    g_NoThread = 1;
    bool none = true;
    for (int i = 0; i < 5; ++i) none = none && !start();
    g_NoThread = 0;
    Check(none && start() && start() && !start() && g_Started == 2, "a thread that couldn't start may be tried again; there is room for two");
    static int s_Ran = 0;
    nn::os::g_Run(nn::os::g_With);                         // the second one gets to its end
    Check(base::StartThread([](void* with) { s_Ran = *static_cast<int*>(with); }, &g_Seven, "test") && nn::os::g_Ended == "waited destroyed " && !start(),
          "one that has ended makes room for another");
    nn::os::g_Run(nn::os::g_With);
    Check(s_Ran == 7 && start() && !start(), "which gets what it was given, and makes room again");
}

static int g_Called = 0;
static void OnA() { g_Called = 1; }                       // two that differ: the linker makes one of two that are the same
static void OnB() { g_Called = 2; }
static void Hooks() {
    static base::Hook<void()> hook;
    g_Redirected = 0;
    const bool first = hook.Set(0x1000, OnA);
    const auto original = hook.original;
    Check(first && hook.Set(0x1000, OnA) && !hook.Set(0x1000, OnB) && !hook.Set(0x2000, OnA) && g_Redirected == 1 && hook.original == original,
          "a hook is set once; another function or place is turned down");
    static base::Hook<void()> late;
    base::detail::g_CantHook = true;
    const bool failed = !late.Set(0x3000, OnA) && !late.original;
    base::detail::g_CantHook = false;
    Check(failed && late.Set(0x3000, OnA) && late.original, "one that couldn't be set isn't, and may be tried again");
    static base::Hook<void()> none;
    Check(!none.Set(game::kAbsent, OnA) && !none.original, "no hook where the version has no such function");
}

static void Texture() {
    using namespace base::screen;
    OnFrame(nullptr);
    OnReady(nullptr);
    Check(!g_FrameCount && !g_ReadyCount, "null is no function to draw with");
    static uint8_t pixels[kTextureWidth * kTextureHeight * 4], one[4 * 4 * 4] = {1};
    Check(!ChangeTexture(0, 0, 4, 4, one) && SetTexture(pixels), "no part is changed before there is a texture");
    const unsigned w = kTextureWidth, h = kTextureHeight;
    Check(ChangeTexture(0, 0, 4, 4, one) && ChangeTexture(w - 4, h - 4, 4, 4, one), "the corners are inside");
    Check(!ChangeTexture(w - 3, 0, 4, 4, one) && !ChangeTexture(0, h - 3, 4, 4, one) &&
          !ChangeTexture(0u - 1, 0, 2, 2, one) && !ChangeTexture(0, 0u - 1, 2, 2, one) &&
          !ChangeTexture(2, 0, 0u - 1, 1, one), "what is outside is turned down, negative numbers, too");
}

int main() {
    Texts();
    Files();
    Controller();
    Unplugged();
    Threads();
    Hooks();
    Texture();
    return g_Fails != 0;
}
