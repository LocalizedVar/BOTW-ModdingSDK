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
struct WriteOption { int flags; };
enum { kOpenRead = 1, kOpenWrite = 2 };        // for OpenFile
inline constexpr WriteOption kFlush{1};

uint32_t OpenFile(FileHandle* out, const char* path, int mode);
void CloseFile(FileHandle file);
uint32_t CreateFile(const char* path, long size);
uint32_t CreateDirectory(const char* path);
uint32_t GetFileSize(long* out, FileHandle file);
uint32_t SetFileSize(FileHandle file, long size);
uint32_t ReadFile(FileHandle file, long at, void* to, unsigned long size);
uint32_t WriteFile(FileHandle file, long at, const void* from, unsigned long size, const WriteOption& option);
uint32_t FlushFile(FileHandle file);
struct DirectoryHandle { void* directory; };
enum DirectoryEntryType { kFolder, kFile };
uint32_t GetEntryType(DirectoryEntryType* out, const char* path);
uint32_t DeleteFile(const char* path);
uint32_t OpenDirectory(DirectoryHandle* out, const char* path, int what);
uint32_t DeleteDirectoryRecursively(const char* path);
uint32_t CommitSaveData(const char* mount);
uint32_t MountSdCardForDebug(const char* name);

}  // namespace nn::fs

namespace base {

void StartFiles();                             // before the game's main function
bool FilesReady();                             // nn::fs works and "sd:" is there

// The whole file, or its first `most` bytes. False if there is none.
bool ReadWhole(const char* path, void* to, size_t most, size_t& size);
// Creates or replaces the file.
bool WriteWhole(const char* path, const void* from, size_t size);
void MakeFolder(const char* path);
void DeleteFolder(const char* path);                       // with all that is in it

// ---- where the game's own files are ----
enum class FileUse : uint8_t { Read, Write, Create, Delete, Look, MakeFolder, List };
// Sees every path the game uses, on the thread that uses it, and may give another one: written to `other`, then true.
// It may take its time: that thread waits. With paths of our own none of this happens.
using RedirectFunction = bool (*)(const char* path, FileUse use, char (&other)[128]);
// Called when the game asks to make its save files final. True: we have taken care, the system's save isn't touched.
using CommitFunction = bool (*)();
void RedirectFiles(RedirectFunction redirect, CommitFunction commit);          // before the game's main function

}  // namespace base
