// The Switch's system functions that the shared part of the SDK and the mods use (nn::fs, nn::os), done with the Wii U's. So files.cpp and thread.cpp are
// the same for both, and a mod's own use of them works here, too.
#include "base/files.hpp"
#include "base/log.hpp"
#include "cafe.hpp"

namespace {

using namespace cafe;

FsClient g_Client;
FsCommand g_Command;                                       // one at a time
Mutex g_Mutex;
bool g_Works = false;
alignas(64) uint8_t g_Through[0x10000];                    // the system wants what it reads and writes to start at a multiple of 64

struct Turn {
    Turn() { OSLockMutex(&g_Mutex); }
    ~Turn() { OSUnlockMutex(&g_Mutex); }
};

constexpr uint32_t kFailed = 1, kThere = 0x402;            // any number but 0 and kPathNotFound
uint32_t Result(int status) { return status >= 0 ? 0 : status == kNotFound ? nn::fs::kPathNotFound : kFailed; }

// "sd:/Mod/x" -> "/vol/external01/Mod/x". A path of the game's own ("/vol/content/x") stays as it is. "save:/3/x" -> "3/x": a file beside the game's
// own save of who is playing. The game has made that folder ready before it opens a save.
struct Path {
    char s[640];
    bool isSave = false;
    explicit Path(const char* p) {
        constexpr struct { const char* mount; const char* to; } kMounts[] = {{"sd:", "/vol/external01"}, {"content:", "/vol/content"}};
        unsigned n = 0;
        if (!__builtin_strncmp(p, "save:", 5)) {
            isSave = true;
            for (p += 5; *p == '/';) ++p;
        }
        for (const auto& m : kMounts) {
            const size_t k = __builtin_strlen(m.mount);
            if (__builtin_memcmp(p, m.mount, k < __builtin_strlen(p) ? k : __builtin_strlen(p)) || __builtin_strlen(p) < k) continue;
            for (const char* t = m.to; *t; ++t) s[n++] = *t;
            p += k;
            break;
        }
        while (*p && n + 1 < sizeof(s)) s[n++] = *p++;
        while (n > 1 && s[n - 1] == '/') --n;
        s[n] = 0;
    }
};

uint32_t Number(nn::fs::FileHandle f) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(f.file)); }
uint8_t User() { return GetSlotNo__Q2_2nn3actFv(); }
int Look(const Path& p, FsStat& out) {
    return p.isSave ? SAVEGetStat(&g_Client, &g_Command, User(), p.s, &out, kAllErrors) : FSGetStat(&g_Client, &g_Command, p.s, &out, kAllErrors);
}
bool Stat(const Path& path, FsStat& out) { return Look(path, out) >= 0; }
int Open(const Path& p, const char* mode, uint32_t& handle) {
    return p.isSave ? SAVEOpenFile(&g_Client, &g_Command, User(), p.s, mode, &handle, kAllErrors)
                    : FSOpenFile(&g_Client, &g_Command, p.s, mode, &handle, kAllErrors);
}

// What each open folder is to be searched for.
struct Folder { uint32_t handle; int what; bool open; } g_Folders[8];

bool DeleteAll(char (&path)[640], unsigned depth) {        // `path` is changed on the way, and is as it was at the end
    unsigned n = static_cast<unsigned>(__builtin_strlen(path));
    bool ok = true;
    for (bool found = depth < 16; found;) {                // opened anew each time: what is listed changes while it is emptied
        uint32_t handle = 0;
        if (FSOpenDir(&g_Client, &g_Command, path, &handle, kAllErrors) < 0) return false;
        static FsEntry s_Entry;
        found = FSReadDir(&g_Client, &g_Command, handle, &s_Entry, kAllErrors) >= 0;
        FSCloseDir(&g_Client, &g_Command, handle, kAllErrors);
        if (!found) break;
        const unsigned k = static_cast<unsigned>(__builtin_strlen(s_Entry.name));
        if (n + k + 2 > sizeof(path)) return false;
        path[n] = '/';
        __builtin_memcpy(path + n + 1, s_Entry.name, k + 1);
        ok = s_Entry.about.flags & kIsFolder ? DeleteAll(path, depth + 1) : FSRemove(&g_Client, &g_Command, path, kAllErrors) >= 0;
        path[n] = 0;
        if (!ok) return false;
    }
    return FSRemove(&g_Client, &g_Command, path, kAllErrors) >= 0;
}

}  // namespace

namespace nn::fs {

uint32_t MountSdCardForDebug(const char*) {
    if (g_Works) return 0;
    OSInitMutex(&g_Mutex);
    FSInit();
    FSInitCmdBlock(&g_Command);
    if (FSAddClient(&g_Client, kAllErrors) < 0) return kFailed;
    g_Works = true;
    return Result(FSBindMount(&g_Client, &g_Command, "/dev/sdcard01", "/vol/external01", kAllErrors));
}

uint32_t OpenFile(FileHandle* out, const char* path, int mode) {
    const Turn turn;
    uint32_t handle = 0;
    const int status = Open(Path(path), mode & kOpenWrite ? "r+" : "r", handle);
    if (status >= 0) out->file = reinterpret_cast<void*>(static_cast<uintptr_t>(handle));
    return Result(status);
}
void CloseFile(FileHandle file) {
    const Turn turn;
    FSCloseFile(&g_Client, &g_Command, Number(file), kAllErrors);
}
uint32_t CreateFile(const char* path, long) {              // it grows as it is written
    const Turn turn;
    const Path p(path);
    FsStat there;
    if (Stat(p, there)) return kThere;
    uint32_t handle = 0;
    const int status = Open(p, "w", handle);
    if (status >= 0) FSCloseFile(&g_Client, &g_Command, handle, kAllErrors);
    return Result(status);
}
uint32_t CreateDirectory(const char* path) {
    const Turn turn;
    return Result(FSMakeDir(&g_Client, &g_Command, Path(path).s, kAllErrors));
}
uint32_t GetFileSize(long* out, FileHandle file) {
    const Turn turn;
    FsStat about;
    const int status = FSGetStatFile(&g_Client, &g_Command, Number(file), &about, kAllErrors);
    if (status >= 0) *out = static_cast<long>(about.size);
    return Result(status);
}
uint32_t SetFileSize(FileHandle file, long size) {         // only ever smaller: what is written behind the end makes it larger
    long now = 0;
    if (const uint32_t rc = GetFileSize(&now, file)) return rc;
    if (size >= now) return 0;
    const Turn turn;
    const int status = FSSetPosFile(&g_Client, &g_Command, Number(file), static_cast<uint32_t>(size), kAllErrors);
    return Result(status < 0 ? status : FSTruncateFile(&g_Client, &g_Command, Number(file), kAllErrors));
}
uint32_t ReadFile(FileHandle file, long at, void* to, unsigned long size) {
    const Turn turn;
    for (unsigned long done = 0; done < size;) {
        const unsigned long left = size - done, n = left < sizeof(g_Through) ? left : sizeof(g_Through);
        const int got = FSReadFileWithPos(&g_Client, &g_Command, g_Through, 1, n, static_cast<uint32_t>(at) + done, Number(file), 0, kAllErrors);
        if (got != static_cast<int>(n)) return kFailed;
        __builtin_memcpy(static_cast<uint8_t*>(to) + done, g_Through, n);
        done += n;
    }
    return 0;
}
uint32_t WriteFile(FileHandle file, long at, const void* from, unsigned long size, const WriteOption&) {
    const Turn turn;
    for (unsigned long done = 0; done < size;) {
        const unsigned long left = size - done, n = left < sizeof(g_Through) ? left : sizeof(g_Through);
        __builtin_memcpy(g_Through, static_cast<const uint8_t*>(from) + done, n);
        const int got = FSWriteFileWithPos(&g_Client, &g_Command, g_Through, 1, n, static_cast<uint32_t>(at) + done, Number(file), 0, kAllErrors);
        if (got != static_cast<int>(n)) return kFailed;
        done += n;
    }
    return 0;
}
uint32_t FlushFile(FileHandle file) {
    const Turn turn;
    return Result(FSFlushFile(&g_Client, &g_Command, Number(file), kAllErrors));
}
uint32_t GetEntryType(DirectoryEntryType* out, const char* path) {
    const Turn turn;
    FsStat about;
    const int status = Look(Path(path), about);
    if (status >= 0) *out = about.flags & kIsFolder ? kFolder : kFile;
    return Result(status);
}
uint32_t DeleteFile(const char* path) {
    const Turn turn;
    const Path p(path);
    return Result(p.isSave ? SAVERemove(&g_Client, &g_Command, User(), p.s, kAllErrors) : FSRemove(&g_Client, &g_Command, p.s, kAllErrors));
}
uint32_t RenameFile(const char* from, const char* to) {
    const Turn turn;
    const Path p(to);
    FsStat there;
    return Stat(p, there) ? kThere : Result(FSRename(&g_Client, &g_Command, Path(from).s, p.s, kAllErrors));
}
uint32_t OpenDirectory(DirectoryHandle* out, const char* path, int what) {
    const Turn turn;
    for (Folder& f : g_Folders) {
        if (f.open) continue;
        const int status = FSOpenDir(&g_Client, &g_Command, Path(path).s, &f.handle, kAllErrors);
        f.open = status >= 0;
        f.what = what;
        out->directory = &f;
        return Result(status);
    }
    return kFailed;
}
uint32_t ReadDirectory(long* read, DirectoryEntry* to, DirectoryHandle folder, long most) {
    const Turn turn;
    const Folder& f = *static_cast<const Folder*>(folder.directory);
    static FsEntry s_Entry;
    *read = 0;
    while (*read < most && FSReadDir(&g_Client, &g_Command, f.handle, &s_Entry, kAllErrors) >= 0) {       // the end is an error, too
        const bool isFolder = s_Entry.about.flags & kIsFolder;
        if (!(f.what & (isFolder ? kListFolders : kListFiles))) continue;
        DirectoryEntry& e = to[(*read)++];
        __builtin_memcpy(e.name, s_Entry.name, sizeof(s_Entry.name));
        e.name[sizeof(s_Entry.name)] = 0;
        e.type = !isFolder;
        e.size = s_Entry.about.size;
    }
    return 0;
}
void CloseDirectory(DirectoryHandle folder) {
    const Turn turn;
    Folder& f = *static_cast<Folder*>(folder.directory);
    FSCloseDir(&g_Client, &g_Command, f.handle, kAllErrors);
    f.open = false;
}
uint32_t DeleteDirectoryRecursively(const char* path) {
    const Turn turn;
    Path p(path);
    FsStat about;
    return Stat(p, about) && about.flags & kIsFolder && DeleteAll(p.s, 0) ? 0 : kFailed;
}
uint32_t CommitSaveData(const char*) {                     // the game does this after each save, too
    const Turn turn;
    return Result(SAVEFlushQuota(&g_Client, &g_Command, User(), kAllErrors));
}

}  // namespace nn::fs

namespace nn::os {

using cafe::Thread;
struct ThreadType;
struct MutexType;

namespace {
// thread.cpp keeps 0x1000 bytes for a thread. What it is to run is behind the system's own part.
struct Ours { Thread thread; void (*run)(void*); void* with; };
Ours& In(ThreadType* t) { return *reinterpret_cast<Ours*>(t); }
int Run(int, void* ours) {
    const Ours& o = *static_cast<const Ours*>(ours);
    o.run(o.with);
    return 0;
}
}  // namespace

uint32_t CreateThread(ThreadType* out, void (*run)(void*), void* with, void* stack, unsigned long stackSize, int priority) {
    Ours& o = In(out);
    o.run = run;
    o.with = with;
    constexpr int kAnyCore = 7;
    // 0 to 31 as on the Switch, 16 is usual
    return OSCreateThread(&o.thread, Run, 1, &o, static_cast<uint8_t*>(stack) + stackSize, stackSize, priority, kAnyCore) ? 0 : kFailed;
}
void StartThread(ThreadType* thread) { OSResumeThread(&In(thread).thread); }
void WaitThread(ThreadType* thread) { OSJoinThread(&In(thread).thread, nullptr); }
void DestroyThread(ThreadType*) {}                         // joining it was enough
void SetThreadName(ThreadType* thread, const char* name) { OSSetThreadName(&In(thread).thread, name); }
void LockMutex(MutexType* mutex) { OSLockMutex(reinterpret_cast<Mutex*>(mutex)); }
void UnlockMutex(MutexType* mutex) { OSUnlockMutex(reinterpret_cast<Mutex*>(mutex)); }

}  // namespace nn::os

namespace nn { struct TimeSpan { int64_t nanoseconds; }; }
namespace nn::os { void SleepThread(nn::TimeSpan time) { OSSleepTicks(time.nanoseconds / 1000 * 62156 / 1000); } }
namespace nn::oe { void FinishStartupLogo() {} }           // the system does that by itself
