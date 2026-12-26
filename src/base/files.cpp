#include "files.hpp"
#include "game/addresses.hpp"
#include "hook.hpp"
#include "log.hpp"

namespace base {
namespace {

uint32_t g_State = 0;                          // 0 not yet, 1 being mounted, 2 ready, 3 no SD card

RedirectFunction g_Redirect = nullptr;
CommitFunction g_Commit = nullptr;

struct Path {                                  // the one the game gave, or ours instead
    const char* path;
    char other[128];
    Path(const char* p, FileUse use) : path(p) { if (g_Redirect && g_Redirect(p, use, other)) path = other; }
};

// The game's own OpenFile goes through here, and through nothing but the first call's work.
uint32_t OnGameOpensFile(nn::fs::FileHandle* out, const char* path, int mode) {
    uint32_t no = 0;
    if (__atomic_load_n(&g_State, __ATOMIC_ACQUIRE) == 0 &&
        __atomic_compare_exchange_n(&g_State, &no, 1u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        const uint32_t rc = nn::fs::MountSdCardForDebug("sd");
        Log("SD card %s (%x), the game's first file is %s", rc ? "NOT mounted" : "mounted", rc, path);
        __atomic_store_n(&g_State, rc ? 3u : 2u, __ATOMIC_RELEASE);
    }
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

struct NewPath {                               // "<path>.new"
    char s[512];
    bool fits;
    explicit NewPath(const char* path) {
        constexpr char kEnd[] = ".new";
        const size_t n = __builtin_strlen(path);
        fits = n + sizeof(kEnd) <= sizeof(s);
        if (!fits) return;
        __builtin_memcpy(s, path, n);
        __builtin_memcpy(s + n, kEnd, sizeof(kEnd));
    }
};

bool WriteNew(const char* path, const void* from, size_t size) {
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

void StartFiles() { ReplaceImport(game::slot_OpenFile, OnGameOpensFile); }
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
bool FilesReady() { return __atomic_load_n(&g_State, __ATOMIC_ACQUIRE) == 2; }

bool ReadWhole(const char* path, void* to, size_t most, size_t& size) {
    size = 0;
    nn::fs::FileHandle file{};
    if (!Allowed(path)) return false;
    if (nn::fs::OpenFile(&file, path, nn::fs::kOpenRead)) {
        const NewPath left(path);              // WriteWhole was stopped between deleting the old one and renaming the new one
        if (!left.fits || nn::fs::OpenFile(&file, left.s, nn::fs::kOpenRead)) return false;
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

bool WriteWhole(const char* path, const void* from, size_t size) {
    const NewPath fresh(path);
    if (!Allowed(path) || !fresh.fits) return false;
    if (!WriteNew(fresh.s, from, size)) {
        nn::fs::DeleteFile(fresh.s);           // half of it is of no use to ReadWhole
        return false;
    }
    nn::fs::DeleteFile(path);                  // fails if there is none yet: fine
    return nn::fs::RenameFile(fresh.s, path) == 0;
}

void MakeFolder(const char* path) {
    if (Allowed(path)) nn::fs::CreateDirectory(path);          // fails if it is there already: fine
}

void DeleteFolder(const char* path) { if (Allowed(path)) nn::fs::DeleteDirectoryRecursively(path); }

bool RemoveFile(const char* path) { return Allowed(path) && nn::fs::DeleteFile(path) == 0; }
bool MoveFile(const char* from, const char* to) { return Allowed(from) && Allowed(to) && nn::fs::RenameFile(from, to) == 0; }

void ListFiles(const char* folder, void (*each)(void*, const char*), void* context) {
    nn::fs::DirectoryHandle handle{};
    if (!Allowed(folder) || nn::fs::OpenDirectory(&handle, folder, nn::fs::kListFiles)) return;
    static nn::fs::DirectoryEntry s_Entry;     // too big for the stack of some threads
    for (long n = 0; nn::fs::ReadDirectory(&n, &s_Entry, handle, 1) == 0 && n == 1;) {
        s_Entry.name[sizeof(s_Entry.name) - 1] = '\0';
        each(context, s_Entry.name);
    }
    nn::fs::CloseDirectory(handle);
}

}  // namespace base
