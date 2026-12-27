#pragma once
// Files on the SD card and of the game.
//
// nn::fs is the game's SDK (module "sdk"); the loader finds these by name. It ends
// the program for a path without a known mount name, and works only once the game
// has set it up: from the game's first own OpenFile on. FilesReady() says so.
#include <cstddef>
#include <cstdint>

namespace nn::fs {

struct FileHandle { void* file; };
struct DirectoryHandle { void* directory; };
struct DirectoryEntry { char name[0x301]; uint8_t pad[3]; int8_t type; uint8_t pad2[3]; int64_t size; };       // type 1: a file
static_assert(sizeof(DirectoryEntry) == 0x310);
struct WriteOption { int flags; };
enum { kOpenRead = 1, kOpenWrite = 2 };        // for OpenFile
enum { kListFolders = 1, kListFiles = 2 };     // for OpenDirectory
inline constexpr WriteOption kFlush{1};
inline constexpr uint32_t kPathNotFound = 0x202;           // the answer when there is no such file; any other but 0 is a failure

uint32_t OpenFile(FileHandle* out, const char* path, int mode);
void CloseFile(FileHandle file);
uint32_t CreateFile(const char* path, long size);
uint32_t CreateDirectory(const char* path);
uint32_t GetFileSize(long* out, FileHandle file);
uint32_t SetFileSize(FileHandle file, long size);
uint32_t ReadFile(FileHandle file, long at, void* to, unsigned long size);
uint32_t WriteFile(FileHandle file, long at, const void* from, unsigned long size, const WriteOption& option);
uint32_t FlushFile(FileHandle file);
enum DirectoryEntryType { kFolder, kFile };
uint32_t GetEntryType(DirectoryEntryType* out, const char* path);
uint32_t DeleteFile(const char* path);
uint32_t RenameFile(const char* from, const char* to);     // fails if there is one called `to`
uint32_t OpenDirectory(DirectoryHandle* out, const char* path, int what);
uint32_t ReadDirectory(long* read, DirectoryEntry* to, DirectoryHandle folder, long most);
void CloseDirectory(DirectoryHandle folder);
uint32_t DeleteDirectoryRecursively(const char* path);
uint32_t CommitSaveData(const char* mount);
uint32_t MountSdCardForDebug(const char* name);

}  // namespace nn::fs

namespace base {

void StartFiles();                             // before the game's main function
bool FilesReady();                             // nn::fs works and "sd:" is there
bool GameFilesReady();                         // nn::fs works, for the game's own files ("content:"). There may be no SD card

// The whole file, or its first `most` bytes. False if there is none, or if it can't be read: ask IsMissing() before replacing what may still be there.
bool ReadWhole(const char* path, void* to, size_t most, size_t& size);
bool IsMissing(const char* path);              // there is no such file, for sure
// Creates or replaces the file. The new content is written to "<path>.part" and is called "<path>.new" once it is whole; then it takes the old one's
// place. So wherever a crash comes, the old content or the new one is there: ReadWhole() takes "<path>.new" if there is no file.
bool WriteWhole(const char* path, const void* from, size_t size);
void MakeFolder(const char* path);
void DeleteFolder(const char* path);                       // with all that is in it
bool RemoveFile(const char* path);
bool MoveFile(const char* from, const char* to);           // false if there is one called `to`
// Every file in a folder, by its name; not the half ones a crash has left. Only one thread at a time.
void ListFiles(const char* folder, void (*each)(void* context, const char* name), void* context);

// ---- where the game's own files are ----
enum class FileUse : uint8_t { Read, Write, Create, Delete, Look, MakeFolder, List };
// Sees every path the game uses, on the thread that uses it, and may give another one: written to `other`, then true.
// It may take its time: that thread waits. With paths of our own none of this happens.
using RedirectFunction = bool (*)(const char* path, FileUse use, char (&other)[128]);
// Called when the game asks to make its save files final. True: we have taken care, the system's save isn't touched. May be null.
using CommitFunction = bool (*)();
void RedirectFiles(RedirectFunction redirect, CommitFunction commit);          // before the game's main function
// Where a file of the game is just now: `path`, or `other` if it was given another one.
const char* GamePath(const char* path, FileUse use, char (&other)[128]);

}  // namespace base
