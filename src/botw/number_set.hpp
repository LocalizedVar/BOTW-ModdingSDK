#pragma once
// A set of numbers that one thread adds to and several take from, without locks. 0 and 0xffffffff can't be in it. No game is needed here.
#include <atomic>
#include <cstdint>

namespace botw {

template <unsigned kPlaces> class NumberSet {
    static_assert((kPlaces & (kPlaces - 1)) == 0);
    static constexpr uint32_t kFree = 0, kTaken = 0xffffffff;      // kTaken: there was one, so the search goes on behind it
    std::atomic<uint32_t> m_At[kPlaces] = {};
    static unsigned Start(uint32_t number) { return number * 2654435769u >> 7; }

public:
    bool Add(uint32_t number) {                            // false: no room
        if (number == kFree || number == kTaken) return false;
        std::atomic<uint32_t>* room = nullptr;
        for (unsigned i = 0; i < kPlaces; ++i) {
            std::atomic<uint32_t>& at = m_At[(Start(number) + i) % kPlaces];
            const uint32_t there = at.load(std::memory_order_relaxed);
            if (there == number) return true;
            if (!room && (there == kFree || there == kTaken)) room = &at;
            if (there == kFree) break;
        }
        if (room) room->store(number, std::memory_order_release);
        return room != nullptr;
    }
    bool Has(uint32_t number) const {
        if (number == kFree || number == kTaken) return false;
        for (unsigned i = 0; i < kPlaces; ++i) {
            const uint32_t there = m_At[(Start(number) + i) % kPlaces].load(std::memory_order_acquire);
            if (there == kFree) return false;
            if (there == number) return true;
        }
        return false;
    }
    bool Take(uint32_t number) {                           // true for one caller only, and it is gone
        if (number == kFree || number == kTaken) return false;
        for (unsigned i = 0; i < kPlaces; ++i) {
            std::atomic<uint32_t>& at = m_At[(Start(number) + i) % kPlaces];
            uint32_t there = at.load(std::memory_order_acquire);
            if (there == kFree) return false;
            if (there == number) return at.compare_exchange_strong(there, kTaken);
        }
        return false;
    }
};

}  // namespace botw
