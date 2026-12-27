#include "save_data.hpp"
#include <atomic>
#include "base/hook.hpp"
#include "base/list.hpp"
#include "base/log.hpp"
#include "base/str.hpp"
#include "proc.hpp"
#include "text.hpp"
#include "world.hpp"

namespace botw {
namespace {

constexpr unsigned kMost = 8;
SaveData g_Data[kMost];
SlotFile<SlotDisk> g_Files[kMost];
unsigned g_Count = 0;
base::List<void (*)(SlotUse, unsigned)> g_OnSlot;

using Path = base::Str<64>;
Path PathOf(unsigned slot, const char* file) {
    Path p;
    return p.Add("save:/").Num(slot).Add("/").Add(file);
}

void Tell(SlotUse use, unsigned slot) {
    for (const auto f : g_OnSlot) f(use, slot);
    for (unsigned i = 0; i < g_Count; ++i) {
        const SaveData& d = g_Data[i];
        SlotFile<SlotDisk>& file = g_Files[i];
        if (use == SlotUse::New) {
            file.Forget();
            if (d.got) d.got(Kept::None, d.format, nullptr, 0);
        } else if (use == SlotUse::Load) {
            const Kept how = file.Load(PathOf(slot, d.file).s, d.format);
            const bool read = how == Kept::Read;
            base::Log("slot %u: %s %s", slot, d.file, read ? "read" : how == Kept::None ? "isn't there" : how == Kept::Newer ? "is newer than the mod" :
                      how == Kept::Damaged ? "is damaged" : "can't be read");
            if (d.got) d.got(how, how == Kept::Read || how == Kept::Newer ? file.Format() : d.format, read ? file.Data() : nullptr, read ? file.Size() : 0);
        } else if (use == SlotUse::Save) {
            const bool ok = file.Save(PathOf(slot, d.file).s, d.format, [&](uint8_t* to, uint32_t most) { return d.put ? d.put(to, most) : 0; });
            base::Log("slot %u: %s %s", slot, d.file, ok ? "written" : "NOT written");
        }
    }
}

// A new game reads its slot once more after everything was reset. What a mod has begun with must not be replaced by that; and from the first frame with
// Link in it on, a load is a load again.
std::atomic<bool> g_IsNew{false};
void OnEveryFrame() { if (g_IsNew && LinkActor()) g_IsNew = false; }
void BeginNew() {
    g_IsNew = true;
    Tell(SlotUse::New, 0);
}
base::Hook<void(bool)> NewHook;                            // (master mode)
void OnNew(bool hard) {
    BeginNew();
    NewHook.original(hard);
}
base::Hook<void(uintptr_t, bool)> ResetHook;               // 1.0.0, where the title screen does it without the function above
void OnReset(uintptr_t saves, bool what) {
    if (!what) BeginNew();
    ResetHook.original(saves, what);
}

// "3/game_data.sav" and "game_data.sav": 3
int SlotOf(const char* path, const char* file) {
    while (*path == '/') ++path;
    int slot = 0, digits = 0;
    for (; *path >= '0' && *path <= '9' && digits < 3; ++digits) slot = slot * 10 + (*path++ - '0');
    if (!digits || *path++ != '/') return -1;
    while (*file && *file == *path) ++file, ++path;
    return *file || *path ? -1 : slot;
}

// Opens every file of a save, on the saving thread. The game commits a save after its last file, so what is written beside that one lands with it or
// not at all.
base::Hook<bool(void*, const Text*, const Text*, int, bool)> OpenHook;
bool OnOpen(void* manager, const Text* device, const Text* path, int mode, bool create) {
    static int s_Depth = 0;                                // it calls itself after making a folder
    ++s_Depth;
    const bool ok = OpenHook.original(manager, device, path, mode, create);
    --s_Depth;
    constexpr int kRead = 0, kWrite = 1;
    if (!ok || s_Depth || (mode != kRead && mode != kWrite) || !device || !path || !device->characters || !path->characters) return ok;
    for (int i = 0; i < 4; ++i) if (device->characters[i] != "save"[i]) return ok;
    if (const int slot = SlotOf(path->characters, "game_data.sav"); slot >= 0) {
        if (mode == kWrite) Tell(SlotUse::Save, static_cast<unsigned>(slot));
        else if (!g_IsNew) Tell(SlotUse::Load, static_cast<unsigned>(slot));
    } else if (const int shown = SlotOf(path->characters, "caption.sav"); shown >= 0 && mode == kRead) {
        Tell(SlotUse::Title, static_cast<unsigned>(shown));
    }
    return ok;
}

void Start() {
    StartWorld();
    OnFrame(OnEveryFrame);
    OpenHook.Set(game::SaveMgr_openSaveFile, OnOpen);
    if (game::Has(game::SaveSystem_reset)) ResetHook.Set(game::SaveSystem_reset, OnReset);
    else NewHook.Set(game::resetSaveSystemForNewGame, OnNew);
}

}  // namespace

void KeepInSave(const SaveData& data) {
    if (!IsFileOfAMod(data.file)) { base::Log("KeepInSave: %s is no name for a file of a mod", data.file ? data.file : "null"); return; }
    Start();
    if (g_Count >= kMost) { base::Log("KeepInSave: no room for %s", data.file); return; }
    for (unsigned i = 0; i < g_Count; ++i) {
        const char *a = g_Data[i].file, *b = data.file;
        while (*a && *a == *b) ++a, ++b;
        if (*a == *b) { base::Log("KeepInSave: there is a %s already", data.file); return; }
    }
    g_Data[g_Count++] = data;
}

void OnSaveSlot(void (*f)(SlotUse, unsigned)) {
    Start();
    g_OnSlot.Add(f);
}

}  // namespace botw
