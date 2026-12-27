#pragma once
// For whoever writes a mod: what is around Link, with names, life and how far away, and which flags of the save have just changed. Of many with the
// same name it shows the nearest and how many there are; what Link wears and flags that change all the time are left out.
// D-Pad down and X show it and take it away again; the game goes on.
//
//   ui::Inspector g_Inspector;
//   g_Inspector.Look();                        // in a function of botw::OnFrame
//   g_Inspector.Draw(canvas);                  // in a function of base::screen::OnFrame, once there is a font
//
// The game doesn't know the names of its flags. With the file that build_tools/flag_names.py makes from your own dump of the game, on the SD card as
// sd:/flag names.bin, they are shown; without it their number is, the CRC32 of the name.
//
// It needs 2.5 MB of memory: only have it in builds for yourself.
#include <atomic>
#include "botw/flag_watch.hpp"
#include "draw.hpp"

namespace ui {

class Inspector {
public:
    void Look();
    void Draw(Canvas& c);
    void Show(bool on) { m_On = on; }
    bool Shown() const { return m_On; }

private:
    static constexpr unsigned kMost = 14;
    struct Actor {
        char name[48];
        float metres, across, up;                          // where its name is in the picture, as in botw::InPicture()
        int life;                                          // -1: it has none
        unsigned same;                                     // with this name
        bool seen;
    };
    struct Shot {
        Actor actors[kMost];
        unsigned count, all;                               // of how many
        botw::FlagWatch::Change changes[botw::FlagWatch::kShown];
        unsigned changeCount;
        uint32_t frame;
    };
    void LookAround();

    std::atomic<bool> m_On{false};
    bool m_Held = false;
    uint32_t m_Frame = 0;
    botw::FlagWatch m_Flags;
    Shot m_Mine{}, m_Shared{}, m_Shown{};                  // the game's thread, both, the drawing thread
    std::atomic_flag m_Busy = ATOMIC_FLAG_INIT;            // m_Shared. Nobody waits for it: a picture later will do
    unsigned m_ReadAgain = 0;
    bool m_NamesRead = false;
    uint32_t m_NamesSize = 0;
};

}  // namespace ui
