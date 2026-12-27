// What a mod keeps in the game's saves, on a PC: a save slot made of memory that fails when told to, and the game's own calls. save_test <column>.
#define MOD_VERSIONS "1.9.0 1.8.2 1.6.0 1.0.0"
#include <windows.h>
#undef min
#undef max
#undef CreateFile
#include <map>
#include <string>
#include <utility>
#define g_Count g_WorldCount

#define Start StartOfWorld
#include "botw/world.cpp"
#undef Start
#undef kMost
#undef g_Count
#include "botw/save_data.cpp"

// ---- the console ----
static bool g_OpenWorks = true;
static int g_Nested = 0;                                   // so often the game's function calls itself
namespace base {
const char* GamePath(const char* path, FileUse, char (&)[128]) { return path; }
namespace detail {
bool Refuse(uint32_t) { return false; }
bool Redirect(uint32_t, void*, void*& original) {
    original = reinterpret_cast<void*>(+[](void*, void*, void*) {});
    return true;
}
bool ReplaceSlot(uint32_t, void*) { return true; }
}  // namespace detail
}  // namespace base
namespace nn::oe { void FinishStartupLogo() {} }

static std::map<std::string, std::string> g_Slots;
static std::string g_Path;
static bool g_CantRead = false, g_CantWrite = false;
namespace nn::fs {
uint32_t OpenFile(FileHandle*, const char* path, int mode) {
    if (!g_Slots.count(path)) return kPathNotFound;
    if (mode == kOpenRead && g_CantRead) return 1;
    g_Path = path;
    return 0;
}
void CloseFile(FileHandle) {}
uint32_t CreateFile(const char* path, long size) { if (g_CantWrite) return 1; g_Slots[path] = std::string(size, '\0'); return 0; }
uint32_t GetFileSize(long* out, FileHandle) { *out = static_cast<long>(g_Slots[g_Path].size()); return 0; }
uint32_t SetFileSize(FileHandle, long size) { if (g_CantWrite) return 1; g_Slots[g_Path].resize(size); return 0; }
uint32_t ReadFile(FileHandle, long at, void* to, unsigned long size) { memcpy(to, g_Slots[g_Path].data() + at, size); return 0; }
uint32_t WriteFile(FileHandle, long at, const void* from, unsigned long size, const WriteOption&) {
    if (g_CantWrite) return 1;
    g_Slots[g_Path].replace(at, size, static_cast<const char*>(from), size);
    return 0;
}
uint32_t FlushFile(FileHandle) { return 0; }
}  // namespace nn::fs

// ---- the file ----
using namespace botw;
static const char* const kOne = "save:/1/mine.sav";
static const char* const kTwo = "save:/2/mine.sav";
static auto Bytes(const std::string& s) {
    return [s](uint8_t* to, uint32_t most) { if (s.size() <= most) memcpy(to, s.data(), s.size()); return static_cast<uint32_t>(s.size()); };
}
static std::string What(const SlotFile<SlotDisk>& f) { return {reinterpret_cast<const char*>(f.Data()), f.Size()}; }

static void FileTest() {
    static SlotFile<SlotDisk> f;
    g_Slots.clear();
    Check(f.Load(kOne, 3) == Kept::None, "a save from before the mod");
    Check(f.Save(kOne, 3, Bytes("hello")) && f.Load(kOne, 3) == Kept::Read && What(f) == "hello" && f.Format() == 3, "what was saved is read");
    Check(f.Load(kOne, 4) == Kept::Read && f.Format() == 3, "an older format is read, and the mod is told which");

    f.Save(kTwo, 5, Bytes("from later"));
    const std::string later = g_Slots[kTwo];
    const bool newer = f.Load(kTwo, 4) == Kept::Newer && f.Format() == 5;
    const bool kept = f.Save(kTwo, 4, Bytes("old")) && g_Slots[kTwo] == later && f.Save(kOne, 4, Bytes("old")) && g_Slots[kOne] == later;
    Check(newer && kept, "a newer one stays as it is, in another slot, too");
    f.Forget();
    Check(f.Save(kOne, 4, Bytes("new")) && f.Load(kOne, 4) == Kept::Read && What(f) == "new", "a new game over it begins anew");

    bool all = true;
    f.Save(kOne, 4, Bytes("some data"));
    const std::string good = g_Slots[kOne];
    for (size_t at = 0; at < good.size(); ++at) {
        g_Slots[kOne] = good;
        g_Slots[kOne][at] ^= 0x10;
        const Kept how = f.Load(kOne, 4);
        all = all && how == Kept::Damaged;
        g_Slots[kOne] = good.substr(0, at);
        all = all && f.Load(kOne, 4) == (at ? Kept::Damaged : Kept::None);
    }
    Check(all, "a byte that changed or a file that ends early is noticed, wherever it is");
    Check(f.Save(kOne, 4, Bytes("again")) && f.Load(kOne, 4) == Kept::Read && What(f) == "again", "a damaged one is replaced");

    g_CantRead = true;
    const bool unread = f.Load(kOne, 4) == Kept::Unread;
    const std::string whole = g_Slots[kOne];
    const bool same = !f.Save(kOne, 4, Bytes("wrong")) && g_Slots[kOne] == whole;
    f.Load(kOne, 4);
    const bool other = !f.Save(kTwo, 4, Bytes("wrong")) && g_Slots[kTwo].empty();
    g_CantRead = false;
    Check(unread && same && other, "one that can't be read stays, and another slot doesn't keep what belonged to the game before");
    Check(f.Save(kTwo, 4, Bytes("wrong")) && g_Slots[kTwo] == whole && g_Slots[kOne] == whole, "once it can be read, it is what is saved");

    f.Load(kOne, 4);
    g_CantWrite = true;
    const bool failed = !f.Save(kOne, 4, Bytes("lost"));
    g_CantWrite = false;
    Check(failed, "a save that fails says so");
    Check(f.Save(kOne, 4, Bytes("")) && g_Slots[kOne].empty() && f.Load(kOne, 4) == Kept::None, "nothing to keep empties the file");
    Check(f.Save("save:/3/mine.sav", 4, Bytes("")) && !g_Slots.count("save:/3/mine.sav"), "nothing to keep makes no file");
    Check(f.Save(kOne, 4, Bytes(std::string(kMostKept, 'x'))) && f.Load(kOne, 4) == Kept::Read && What(f).size() == kMostKept, "as much as there is room for");
    const std::string full = g_Slots[kOne];
    Check(!f.Save(kOne, 4, Bytes(std::string(kMostKept + 1, 'x'))) && g_Slots[kOne] == full, "and not a byte more");
    f.Save(kTwo, 4, Bytes("another game"));
    f.Load(kOne, 4);
    const bool over = !f.Save(kTwo, 4, Bytes(std::string(kMostKept + 1, 'x'))) && g_Slots[kTwo].empty() && g_Slots[kOne] == full;
    f.Save(kTwo, 4, Bytes("another game"));
    f.Forget();
    Check(over && !f.Save(kTwo, 4, Bytes(std::string(kMostKept + 1, 'x'))) && g_Slots[kTwo].empty(), "too much over another game: none is left of that one's");
    g_Slots[kOne] += "x";
    Check(f.Load(kOne, 4) == Kept::Unread && !f.Save(kOne, 4, Bytes("small")) && g_Slots[kOne] == full + "x", "one that is too long isn't touched");
}

// ---- the game ----
static void Begin() {                                      // all a Text needs of the game's memory is one address
    static uint8_t s_Slots[0x100];
    const size_t size = 0x3000000;
    uint8_t* const memory = static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    const void* const to = s_Slots;
    memcpy(memory + uint32_t{game::slot_SafeStringVtable}, &to, sizeof(to));
    base::g_Main = reinterpret_cast<uintptr_t>(memory);
}
static std::string g_Heard, g_Mine, g_Yours;
static uint32_t PutMine(uint8_t* to, uint32_t most) { return Bytes(g_Mine)(to, most); }
static uint32_t PutYours(uint8_t* to, uint32_t most) { return Bytes(g_Yours)(to, most); }
static void Got(const char* who, std::string& to, Kept how, const uint8_t* data, uint32_t size) {
    to = data ? std::string(reinterpret_cast<const char*>(data), size) : "";
    g_Heard += std::string(who) + std::to_string(static_cast<int>(how)) + " ";
}
static bool GameOpens(void* m, const Text* device, const Text* path, int mode, bool create) {
    if (g_Nested) { --g_Nested; OnOpen(m, device, path, mode, create); }
    return g_OpenWorks;
}
static void Open(const char* device, const char* path, int mode) {
    const Text d(device), p(path);
    OnOpen(nullptr, &d, &p, mode, mode == 1);
}
static std::string Heard() { return std::exchange(g_Heard, ""); }
static void NewGame() {
    if (game::Has(game::SaveSystem_reset)) { OnReset(0, true); OnReset(0, false); }        // true: something else
    else OnNew(false);
}

static void GameTest() {
    g_Slots.clear();
    KeepInSave({"mine.sav", 1, PutMine, [](Kept how, uint32_t, const uint8_t* d, uint32_t n) { Got("mine", g_Mine, how, d, n); }});
    KeepInSave({"yours.sav", 1, PutYours, [](Kept how, uint32_t, const uint8_t* d, uint32_t n) { Got("yours", g_Yours, how, d, n); }});
    KeepInSave({"mine.sav", 1, PutYours, nullptr});
    Check(g_Count == 2, "two mods can't have the same file");
    constexpr const char* kBad[] = {"game_data.sav", "caption.sav", "option.sav", "trackblock00.sav", "Mine.sav", "../mine.sav", "mine", ".sav", "mine.sav2",
                                    "mi ne.sav", "", "a_name_that_is_a_bit_too_long.sav", nullptr};
    for (const char* bad : kBad) KeepInSave({bad, 1, PutMine, nullptr});
    Check(g_Count == 2 && IsFileOfAMod("a_name_that_is_just_fine_01.sav"), "nor one of the game's, or one with a name that won't do");
    OnSaveSlot([](SlotUse use, unsigned slot) { g_Heard += "NLST"[static_cast<int>(use)] + std::to_string(slot) + " "; });
    OpenHook.original = GameOpens;

    Open("save", "2/game_data.sav", 0);
    Check(Heard() == "L2 mine1 yours1 ", "a save from before the mod is loaded");
    g_Mine = "A"; g_Yours = "BC";
    Open("save", "2/game_data.sav", 1);
    Check(Heard() == "S2 " && g_Slots.count("save:/2/mine.sav") && g_Slots.count("save:/2/yours.sav"), "both are saved beside it");
    g_Mine = g_Yours = "";
    Open("save", "2/game_data.sav", 0);
    Check(Heard() == "L2 mine0 yours0 " && g_Mine == "A" && g_Yours == "BC", "and come back");

    Open("save", "2/caption.sav", 0);
    Open("save", "2/caption.sav", 1);
    Open("save", "option.sav", 0);
    Open("save", "2/game_data.sav2", 0);
    Open("sd", "2/game_data.sav", 0);
    Check(Heard() == "T2 ", "other files are none of a mod's business");
    g_OpenWorks = false;
    Open("save", "2/game_data.sav", 0);
    g_OpenWorks = true;
    Check(Heard().empty(), "a save that couldn't be opened isn't one");
    g_Nested = 1;
    Open("save", "3/game_data.sav", 1);
    Check(Heard() == "S3 " && g_Slots.count("save:/3/mine.sav"), "a function that calls itself saves once");

    NewGame();
    Check(Heard() == "N0 mine1 yours1 " && g_Mine.empty(), "a new game begins without it");
    g_Mine = "begun";
    Open("save", "0/game_data.sav", 0);
    Check(Heard().empty() && g_Mine == "begun", "and isn't given an old one while it begins");
    Open("save", "0/game_data.sav", 1);
    Check(Heard() == "S0 ", "it is saved");
    OnCalc(nullptr);
    Open("save", "0/game_data.sav", 0);
    const bool early = Heard().empty();
    static uint8_t s_Player[0x2000];
    OnLinkMoves(reinterpret_cast<uintptr_t>(s_Player));
    OnCalc(nullptr);
    Open("save", "0/game_data.sav", 0);
    Check(early && Heard() == "L0 mine0 yours1 " && g_Mine == "begun", "once Link was there a load is a load");
    KeepInSave({"no_functions.sav", 1, nullptr, nullptr});
    Open("save", "0/game_data.sav", 1);
    Open("save", "0/game_data.sav", 0);
    NewGame();
    Check(g_Count == 3 && !g_Slots.count("save:/0/no_functions.sav"), "a mod that only wants one of the two, or none, is fine");
}

int main(int count, char** args) {
    game::g_Column = static_cast<game::Column>(count > 1 ? args[1][0] - '0' : 0);
    setvbuf(stdout, nullptr, _IONBF, 0);
    FileTest();
    Begin();
    GameTest();
    return g_Fails != 0;
}
