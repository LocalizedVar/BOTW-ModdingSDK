#include "files.hpp"
#include <cstring>
#include "game/addresses.hpp"
#include "hook.hpp"
#include "log.hpp"
#include "str.hpp"

namespace base {
namespace {

uint32_t g_State = 0;                          // 0 not yet, 1 being mounted, 2 ready, 3 no SD card

RedirectFunction g_Redirect = nullptr;
CommitFunction g_Commit = nullptr;

struct Path {                                  // the one the game gave, or ours instead
    const char* path;
    char other[128];
    Path(const char* p, FileUse use) : path(GamePath(p, use, other)) {}
};

void Mount(const char* when) {
    const uint32_t rc = nn::fs::MountSdCardForDebug("sd");
    Log("SD card %s (%x), %s", rc ? "NOT mounted" : "mounted", rc, when);
    __atomic_store_n(&g_State, rc ? 3u : 2u, __ATOMIC_RELEASE);
}

// The game's own OpenFile goes through here, and through nothing but the first call's work.
uint32_t OnGameOpensFile(nn::fs::FileHandle* out, const char* path, int mode) {
    uint32_t no = 0;
    if (__atomic_load_n(&g_State, __ATOMIC_ACQUIRE) == 0 &&
        __atomic_compare_exchange_n(&g_State, &no, 1u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) Mount(path);
    const Path p(path, mode & nn::fs::kOpenWrite ? FileUse::Write : FileUse::Read);
    return nn::fs::OpenFile(out, p.path, mode);
}

uint32_t OnGetEntryType(nn::fs::DirectoryEntryType* out, const char* path) { return nn::fs::GetEntryType(out, Path(path, FileUse::Look).path); }
uint32_t OnCreateFile(const char* path, long size) { return nn::fs::CreateFile(Path(path, FileUse::Create).path, size); }
uint32_t OnDeleteFile(const char* path) { return nn::fs::DeleteFile(Path(path, FileUse::Delete).path); }
uint32_t OnCreateDirectory(const char* path) { return nn::fs::CreateDirectory(Path(path, FileUse::MakeFolder).path); }
uint32_t OnOpenDirectory(nn::fs::DirectoryHandle* out, const char* path, int what) { return nn::fs::OpenDirectory(out, Path(path, FileUse::List).path, what); }
uint32_t OnCommit(const char* mount) { return g_Commit && g_Commit() ? 0 : nn::fs::CommitSaveData(mount); }

bool Allowed(const char* path) {
    const bool sd = path[0] == 's' && path[1] == 'd' && path[2] == ':';
    const uint32_t state = __atomic_load_n(&g_State, __ATOMIC_ACQUIRE);
    return sd ? state == 2 : state >= 2;
}

// Beside a file there may be "<path>.part", which is still being written, and "<path>.new", which is whole and about to take the file's place.
constexpr char kPart[] = ".part", kNew[] = ".new";
bool EndsWith(const char* s, const char* end) {
    const size_t n = __builtin_strlen(s), k = __builtin_strlen(end);
    return n > k && !strcmp(s + n - k, end);
}
struct Beside {
    char part[512], fresh[512];
    bool fits;
    explicit Beside(const char* path) {
        const size_t n = __builtin_strlen(path);
        fits = n + sizeof(kPart) <= sizeof(part);
        if (!fits) return;
        __builtin_memcpy(part, path, n);
        __builtin_memcpy(part + n, kPart, sizeof(kPart));
        __builtin_memcpy(fresh, path, n);
        __builtin_memcpy(fresh + n, kNew, sizeof(kNew));
    }
};

bool Exists(const char* path) {
    nn::fs::FileHandle file{};
    if (nn::fs::OpenFile(&file, path, nn::fs::kOpenRead)) return false;
    nn::fs::CloseFile(file);
    return true;
}
// Ends what a crash has interrupted: a new file that is all there is takes its place. False if that can't be done.
bool Settle(const char* path, const Beside& beside) {
    return Exists(path) || !Exists(beside.fresh) || nn::fs::RenameFile(beside.fresh, path) == 0;
}

bool WritePart(const char* path, const void* from, size_t size) {
    nn::fs::DeleteFile(path);                  // left over from a crash; usually there is none
    nn::fs::FileHandle file{};
    if (nn::fs::CreateFile(path, static_cast<long>(size))) return false;
    if (nn::fs::OpenFile(&file, path, nn::fs::kOpenWrite)) return false;
    bool ok = !size || nn::fs::WriteFile(file, 0, from, size, nn::fs::kFlush) == 0;
    ok = nn::fs::FlushFile(file) == 0 && ok;
    nn::fs::CloseFile(file);
    return ok;
}

}  // namespace

void StartFiles() {
    if (game::Has(game::slot_OpenFile)) ReplaceImport(game::slot_OpenFile, OnGameOpensFile);
    else if (!g_State) Mount("at the start");              // the Wii U: its files work before the game does
}
void RedirectFiles(RedirectFunction redirect, CommitFunction commit) {
    g_Redirect = redirect;
    g_Commit = commit;
    StartFiles();                              // it has OpenFile
    ReplaceImport(game::slot_GetEntryType, OnGetEntryType);
    ReplaceImport(game::slot_CreateFile, OnCreateFile);
    ReplaceImport(game::slot_DeleteFile, OnDeleteFile);
    ReplaceImport(game::slot_CreateDirectory, OnCreateDirectory);
    ReplaceImport(game::slot_OpenDirectory, OnOpenDirectory);
    ReplaceImport(game::slot_CommitSaveData, OnCommit);
}
const char* GamePath(const char* path, FileUse use, char (&other)[128]) { return g_Redirect && g_Redirect(path, use, other) ? other : path; }
bool FilesReady() { return __atomic_load_n(&g_State, __ATOMIC_ACQUIRE) == 2; }
bool GameFilesReady() { return __atomic_load_n(&g_State, __ATOMIC_ACQUIRE) >= 2; }

bool ReadWhole(const char* path, void* to, size_t most, size_t& size) {
    size = 0;
    nn::fs::FileHandle file{};
    if (!Allowed(path)) return false;
    if (nn::fs::OpenFile(&file, path, nn::fs::kOpenRead)) {
        const Beside beside(path);             // WriteWhole was stopped between deleting the old one and renaming the new one
        if (!beside.fits || nn::fs::OpenFile(&file, beside.fresh, nn::fs::kOpenRead)) return false;
    }
    long length = 0;
    bool ok = nn::fs::GetFileSize(&length, file) == 0 && length >= 0;
    if (ok) {
        const size_t n = static_cast<size_t>(length) < most ? static_cast<size_t>(length) : most;
        ok = n == 0 || nn::fs::ReadFile(file, 0, to, n) == 0;
        if (ok) size = n;
    }
    nn::fs::CloseFile(file);
    return ok;
}

bool IsMissing(const char* path) {
    const auto missing = [](const char* one) {
        nn::fs::FileHandle file{};
        const uint32_t rc = nn::fs::OpenFile(&file, one, nn::fs::kOpenRead);
        if (!rc) nn::fs::CloseFile(file);
        return rc == nn::fs::kPathNotFound;
    };
    const Beside beside(path);
    return Allowed(path) && missing(path) && (!beside.fits || missing(beside.fresh));
}

bool WriteWhole(const char* path, const void* from, size_t size) {
    const Beside beside(path);
    if (!Allowed(path) || !beside.fits || !Settle(path, beside)) return false;
    if (!WritePart(beside.part, from, size)) {
        nn::fs::DeleteFile(beside.part);       // half of it is of no use to anyone
        return false;
    }
    nn::fs::DeleteFile(beside.fresh);          // older than the file itself, if there is one
    if (nn::fs::RenameFile(beside.part, beside.fresh)) return false;
    nn::fs::DeleteFile(path);                  // fails if there is none yet: fine
    return nn::fs::RenameFile(beside.fresh, path) == 0;
}

void MakeFolder(const char* path) {
    if (Allowed(path)) nn::fs::CreateDirectory(path);          // fails if it is there already: fine
}

void DeleteFolder(const char* path) { if (Allowed(path)) nn::fs::DeleteDirectoryRecursively(path); }

bool RemoveFile(const char* path) {
    const Beside beside(path);
    if (!Allowed(path)) return false;
    bool there = false;
    if (beside.fits) {                         // the file itself goes last, or what is beside it would stand in for it
        nn::fs::DeleteFile(beside.part);
        there = nn::fs::DeleteFile(beside.fresh) == 0;
    }
    if (nn::fs::DeleteFile(path) == 0) return true;
    return there && !Exists(path);
}
bool MoveFile(const char* from, const char* to) {
    const Beside a(from), b(to);
    if (!Allowed(from) || !Allowed(to) || !a.fits || !b.fits || !Settle(from, a) || !Settle(to, b) || !Exists(from) || Exists(to)) return false;
    nn::fs::DeleteFile(a.fresh);               // one that is older than the file must not stand in for it at either place
    nn::fs::DeleteFile(b.fresh);
    return nn::fs::RenameFile(from, to) == 0;
}

void ListFiles(const char* folder, void (*each)(void*, const char*), void* context) {
    nn::fs::DirectoryHandle handle{};
    if (!Allowed(folder) || nn::fs::OpenDirectory(&handle, folder, nn::fs::kListFiles)) return;
    static nn::fs::DirectoryEntry s_Entry;     // too big for the stack of some threads
    const size_t top = __builtin_strlen(folder);
    const char* const slash = top && folder[top - 1] == '/' ? "" : "/";
    for (long n = 0; nn::fs::ReadDirectory(&n, &s_Entry, handle, 1) == 0 && n == 1;) {
        s_Entry.name[sizeof(s_Entry.name) - 1] = '\0';
        // What a crash has left (Beside): half a file is none, and a new one is given by its real name, unless that is there, too.
        if (EndsWith(s_Entry.name, kPart)) continue;
        if (EndsWith(s_Entry.name, kNew)) {
            s_Entry.name[__builtin_strlen(s_Entry.name) - __builtin_strlen(kNew)] = '\0';
            if (Exists(Str<512>().Add(folder).Add(slash).Add(s_Entry.name).s)) continue;
        }
        each(context, s_Entry.name);
    }
    nn::fs::CloseDirectory(handle);
}

}  // namespace base
