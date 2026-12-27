#pragma once
// A file of a mod beside a slot's own ones: what is in it, and what happens when it can't be used. save_data.hpp is what a mod calls; the rules are here
// because they need nothing of the game, so that tests/save_test.cpp can try them with a disk that fails.
//
// What is newer than the mod is kept, and written back as it was. What couldn't be read is still whole: the next save tries once more, and leaves it alone
// if that fails, too. Only what is damaged is given up.
#include <cstdint>
#include <cstring>
#include "base/crc32.hpp"
#include "base/files.hpp"

namespace botw {

enum class Kept : uint8_t {
    Read,
    None,                                                  // a new game, or a save from before the mod
    Newer,                                                 // a later version of the mod wrote it. It stays as it is: nothing is saved while this save is played
    Damaged,
    Unread,                                                // it is there, but can't be read. It stays, too
};
enum class SlotRead : uint8_t { Read, Missing, Failed };   // Failed: there is a file, or there may be one

// Small letters, digits and _, at most 31 with the .sav at the end, and none of the game's own.
inline bool IsFileOfAMod(const char* file) {
    constexpr const char* kGames[] = {"game_data.sav", "caption.sav", "option.sav"};
    unsigned n = 0;
    for (; file && file[n] && file[n] != '.'; ++n)
        if (n >= 27 || !((file[n] >= 'a' && file[n] <= 'z') || (file[n] >= '0' && file[n] <= '9') || file[n] == '_')) return false;
    if (!n || strcmp(file + n, ".sav")) return false;
    for (const char* game : kGames) if (!strcmp(file, game)) return false;
    return strncmp(file, "trackblock", 10) != 0;           // the Hero's Path, in many files
}

inline constexpr uint32_t kMostKept = 16 * 1024;           // bytes, for one mod in one slot

// Disk: SlotRead Read(path, to, most, size&), which fails for a file longer than `most`; bool Write(path, from, size), where size 0 only empties a file.
template <class Disk> class SlotFile {
public:
    Disk disk;

    // What was kept is at Data() afterwards, as long as nothing is saved or loaded.
    Kept Load(const char* path, uint32_t format) {
        Forget();
        Remember(path);
        m_Size = 0;
        uint32_t n = 0;
        const SlotRead how = disk.Read(path, m_File, sizeof(m_File), n);
        if (how == SlotRead::Failed) {
            Copy(m_Unread, path);
            return Kept::Unread;
        }
        if (how == SlotRead::Missing || !n) return Kept::None;
        Head head;
        if (n < sizeof(head)) return Kept::Damaged;
        memcpy(&head, m_File, sizeof(head));
        if (head.magic != kMagic || head.size != n - sizeof(head) || head.crc != Crc(head.format, head.size)) return Kept::Damaged;
        m_Format = head.format;
        if (head.format > format) { m_Whole = n; return Kept::Newer; }
        m_Size = head.size;
        return Kept::Read;
    }
    const uint8_t* Data() const { return m_File + sizeof(Head); }
    uint32_t Size() const { return m_Size; }
    uint32_t Format() const { return m_Format; }

    // fill(to, most) puts the mod's data there and says how many bytes; 0: there is nothing to keep. False: this save doesn't have it.
    template <class Fill> bool Save(const char* path, uint32_t format, Fill fill) {
        if (m_Unread[0]) {
            uint32_t n = 0;
            const bool same = Same(path, m_Unread);
            if (disk.Read(m_Unread, m_File, sizeof(m_File), n) != SlotRead::Read) {
                if (!same) disk.Write(path, m_File, 0);    // another slot: its file belongs to the save that is being replaced
                return false;
            }
            m_Unread[0] = 0;
            m_Whole = n;                                   // the mod began without it, so it can't have changed it either
        }
        if (m_Whole) return disk.Write(path, m_File, m_Whole);
        const uint32_t n = fill(m_File + sizeof(Head), kMostKept);
        if (n > kMostKept) {
            if (!Same(path, m_Path)) disk.Write(path, m_File, 0);          // as above: better none than those of another game
            Remember(path);
            return false;
        }
        Remember(path);
        m_Size = n;
        if (!n) return disk.Write(path, m_File, 0);
        const Head head{kMagic, format, n, Crc(format, n)};
        memcpy(m_File, &head, sizeof(head));
        return disk.Write(path, m_File, static_cast<uint32_t>(sizeof(head)) + n);
    }
    // Another game begins: what was kept belongs to the one before.
    void Forget() { m_Whole = 0; m_Unread[0] = m_Path[0] = 0; }

private:
    struct Head { uint32_t magic, format, size, crc; };
    static constexpr uint32_t kMagic = 0x4b444d42;         // "BMDK"
    uint32_t Crc(uint32_t format, uint32_t size) const {
        uint8_t f[4];
        memcpy(f, &format, 4);
        return base::Crc32(m_File + sizeof(Head), size, base::Crc32(f, 4));
    }
    static bool Same(const char* a, const char* b) {
        while (*a && *a == *b) ++a, ++b;
        return *a == *b;
    }

    static void Copy(char (&to)[64], const char* path) {
        unsigned i = 0;
        for (; path[i] && i + 1 < sizeof(to); ++i) to[i] = path[i];
        to[i] = 0;
    }
    void Remember(const char* path) { Copy(m_Path, path); }

    uint8_t m_File[sizeof(Head) + kMostKept] = {};
    uint32_t m_Size = 0, m_Format = 0;
    uint32_t m_Whole = 0;                                  // not 0: so many bytes of m_File are to be written back as they are
    char m_Path[64] = {};                                  // the slot this game was loaded from or saved to last
    char m_Unread[64] = {};                                // the path of a file that couldn't be read
};

// The files of a save slot. Not base::ReadWhole and WriteWhole, which are for the SD card: the system keeps or drops all of a save together when the game
// commits it, so a second file to be safe would only be in the way.
struct SlotDisk {
    SlotRead Read(const char* path, uint8_t* to, uint32_t most, uint32_t& size) const {
        nn::fs::FileHandle file{};
        char other[128];
        size = 0;
        if (const uint32_t rc = nn::fs::OpenFile(&file, base::GamePath(path, base::FileUse::Read, other), nn::fs::kOpenRead))
            return rc == nn::fs::kPathNotFound ? SlotRead::Missing : SlotRead::Failed;
        long n = 0;
        const bool ok = nn::fs::GetFileSize(&n, file) == 0 && n >= 0 && n <= static_cast<long>(most) &&
                        (!n || nn::fs::ReadFile(file, 0, to, static_cast<unsigned long>(n)) == 0);
        nn::fs::CloseFile(file);
        if (ok) size = static_cast<uint32_t>(n);
        return ok ? SlotRead::Read : SlotRead::Failed;
    }
    bool Write(const char* path, const uint8_t* from, uint32_t size) const {
        nn::fs::FileHandle file{};
        char other[128];
        path = base::GamePath(path, base::FileUse::Write, other);
        if (const uint32_t rc = nn::fs::OpenFile(&file, path, nn::fs::kOpenWrite)) {
            if (!size) return rc == nn::fs::kPathNotFound;         // nothing there to empty
            if (nn::fs::CreateFile(path, size) || nn::fs::OpenFile(&file, path, nn::fs::kOpenWrite)) return false;
        }
        bool ok = nn::fs::SetFileSize(file, size) == 0;
        if (ok && size) ok = nn::fs::WriteFile(file, 0, from, size, nn::fs::kFlush) == 0;
        ok = nn::fs::FlushFile(file) == 0 && ok;
        nn::fs::CloseFile(file);
        return ok;
    }
};

}  // namespace botw
