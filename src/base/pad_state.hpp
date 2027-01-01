#pragma once
// Between pad.cpp, which knows what is to be hidden or pressed, and the part of each console that reads its controllers (targets/<console>/base/pad_game.cpp).
#include <cstdint>

namespace base::pad::detail {

struct Seen {
    uint64_t buttons;                          // Mask(Button); others stay as they are
    int32_t leftX, leftY, rightX, rightY;      // -32767 to 32767, up is positive
};

// What the game gets to see instead, for one of its polls.
struct Change {
    bool all;
    uint64_t hide, press, pretend, pretendLeft, pretendRight;          // pretend: only with MOD_DEV
    void To(Seen& s) const;
    void Pretend(Seen& s) const;
};

// from: a number for the controller, never 0. Once for each time the game asks, with what the player does now.
Change Poll(unsigned from, Seen newest);
void Gone(unsigned from);                      // it isn't connected. One that isn't there says nothing about the others

}  // namespace base::pad::detail
