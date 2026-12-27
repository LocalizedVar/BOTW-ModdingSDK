#pragma once
// Notices which of the save's flags change. They are some 45,000, so only some are looked at in each frame. No game is needed here.
#include <cstdint>
#include <cstring>

namespace botw {

struct FlagNow { uint32_t name; int value; };              // name: its CRC32; the game has forgotten the letters

class FlagWatch {
public:
    static constexpr unsigned kMostBools = 48000, kMostNumbers = 4000, kShown = 12, kMany = 60, kRestless = 8, kSoon = 60;
    struct Change {
        uint32_t name;
        int value;
        bool number;
        uint32_t when;                                     // the frame
        unsigned times;                                    // so often since it is in the list
        unsigned quick;                                    // so often with no more than kSoon frames between two
    };

    // read(numbers, i) is the FlagNow of one. A loaded save changes hundreds at once: those aren't shown, it all begins anew.
    template <class Read> void Step(unsigned bools, unsigned numbers, uint32_t now, unsigned each, Read read) {
        if (bools > kMostBools) bools = kMostBools;
        if (numbers > kMostNumbers) numbers = kMostNumbers;
        const unsigned all = bools + numbers;
        if (all != m_All) { m_All = all; m_Pass = m_At = m_InPass = 0; m_Count = 0; }
        for (; all && each; --each) {
            const bool number = m_At >= bools;
            const unsigned i = number ? m_At - bools : m_At;
            const FlagNow f = read(number, i);
            if (Store(number, i, f.value) && m_Pass && ++m_InPass <= kMany && !m_Silent) Add(f, number, now);
            if (m_InPass > kMany) { m_Silent = true; m_Count = m_RestlessCount = 0; }
            if (++m_At < all) continue;
            if (m_InPass <= kMany) m_Silent = false;
            m_At = m_InPass = 0;
            m_Pass = 1;
        }
    }
    unsigned Count() const { return m_Count; }
    const Change& At(unsigned i) const { return m_Changes[i]; }        // the newest first

private:
    bool Store(bool number, unsigned i, int value) {       // true: it was something else
        if (number) {
            const int was = m_Numbers[i];
            m_Numbers[i] = value;
            return was != value;
        }
        const uint8_t bit = static_cast<uint8_t>(1u << i % 8), was = m_Bools[i / 8] & bit;
        m_Bools[i / 8] = static_cast<uint8_t>((m_Bools[i / 8] & ~bit) | (value ? bit : 0));
        return (was != 0) != (value != 0);
    }
    void Add(const FlagNow& f, bool number, uint32_t now) {
        for (unsigned i = 0; i < m_RestlessCount; ++i) if (m_Restless[i] == f.name) return;
        for (unsigned i = 0; i < m_Count; ++i) {
            Change& c = m_Changes[i];
            if (c.name != f.name || c.number != number) continue;
            c.value = f.value;                             // it stays where it is
            c.quick = now - c.when <= kSoon ? c.quick + 1 : 1;             // whoever switches one by hand takes longer
            c.when = now;
            ++c.times;
            if (c.quick < kRestless || m_RestlessCount == 64) return;
            m_Restless[m_RestlessCount++] = f.name;        // counts the time, or his steps: it isn't what anybody is looking for
            for (--m_Count; i < m_Count; ++i) m_Changes[i] = m_Changes[i + 1];
            return;
        }
        if (m_Count < kShown) ++m_Count;
        for (unsigned i = m_Count - 1; i; --i) m_Changes[i] = m_Changes[i - 1];
        m_Changes[0] = {f.name, f.value, number, now, 1, 1};
    }

    uint8_t m_Bools[kMostBools / 8] = {};
    int m_Numbers[kMostNumbers] = {};
    Change m_Changes[kShown] = {};
    uint32_t m_Restless[64] = {};
    unsigned m_RestlessCount = 0;
    unsigned m_All = 0, m_At = 0, m_Pass = 0, m_InPass = 0, m_Count = 0;
    bool m_Silent = false;
};

// The file of build_tools/flag_names.py: how many, then { CRC32, where } for each in order, then the names. Null: it isn't in there.
inline const char* FlagName(const uint8_t* file, uint32_t size, uint32_t name) {
    const auto u32 = [&](uint32_t at) { uint32_t v; memcpy(&v, file + at, 4); return v; };
    const uint32_t count = size >= 8 && !file[size - 1] ? u32(0) : 0;
    if (count > (size - 4) / 8) return nullptr;
    for (uint32_t low = 0, high = count; low < high;) {
        const uint32_t at = low + (high - low) / 2, here = u32(4 + 8 * at), text = u32(8 + 8 * at);
        if (here == name) return text < size ? reinterpret_cast<const char*>(file + text) : nullptr;
        if (here < name) low = at + 1;
        else high = at;
    }
    return nullptr;
}

}  // namespace botw
