#pragma once
// A page of settings, the same in every mod: up and down to a row, left, right or A to change it. They are kept in a file on the SD card.
//
//   ui::Setting g_Settings[] = {{"clock_stands", "The clock stands still", "The sun stays where it is.", ui::kOffOn, 2}, ...};
//   ui::SettingsPage g_Page{"My mod", "sd:/My mod/settings.txt", g_Settings};
//
//   g_Page.Tick(canvas);                       // in a function of base::screen::OnFrame, once there is a font. D-Pad down and A opens it
//   botw::PlaySound(g_Page.NextSound());     // in a function of botw::OnFrame
//   if (g_Settings[0].Get()) ...               // anywhere, on any thread
//
// With several mods in one file (sdk.build_together) the first one's opens, and L and R go through the others.
#include <atomic>
#include <cstddef>
#include "draw.hpp"
#include "widgets.hpp"

namespace ui {

inline constexpr const char* kOffOn[] = {"Off", "On"};

struct Setting {
    const char* key;                                       // in the file: small letters and _. Never change it, or players lose what they chose
    const char* name;
    const char* about;                                     // a sentence below the rows
    const char* const* choices;                            // their words. The file has their numbers: new ones only at the end
    uint8_t count;                                         // of them, 2 to 10
    std::atomic<uint8_t> value{0};                         // which one; what stands here at first is the usual one
    unsigned Get() const { return value.load(std::memory_order_relaxed); }
};

// The file: a line key=number for each. What isn't there, or makes no sense, stays as it is.
// `old` is what the file has now: its lines with keys that aren't known here, such as those of a newer version of the mod, are kept.
void ReadSettings(Setting* settings, unsigned count, const char* text, size_t size);
unsigned WriteSettings(const Setting* settings, unsigned count, char* to, unsigned room, const char* old = "", size_t oldSize = 0);   // how long; 0: no room

class SettingsPage : public Widgets {
public:
    template <unsigned N> SettingsPage(const char* title, const char* file, Setting (&settings)[N])
        : m_Title(title), m_File(file), m_Settings(settings), m_Count(static_cast<int>(N)) {}
    void Tick(Canvas& c);                                  // for every picture: reads the file once, opens, changes, draws
    bool IsOpen() const { return m_Open; }                 // on any thread
    Sfx NextSound() { return m_Heard.exchange(Sfx::None); }        // from another thread than Tick()

protected:
    // A mod can have more on it: Beside() draws from x 810 to 1190, y 130 to 624, and Half() makes room for that.
    virtual bool Half() const { return false; }
    virtual void Beside(Canvas&) {}

private:
    void Open();
    SettingsPage* Beyond(int by);                          // the page of another mod, or this one
    void Change(int by);
    bool Read();                                           // true once it is known what the file has, or that there is none
    bool Save();
    void Draw(Canvas& c);

    const char* m_Title;
    const char* m_File;
    Setting* m_Settings;
    int m_Count, m_Row = 0, m_Top = 0;
    bool m_BothHeld = false, m_Read = false;
    unsigned m_ReadAgain = 0;                              // in so many pictures
    std::atomic<bool> m_Open{false};
    std::atomic<Sfx> m_Heard{Sfx::None};
    SettingsPage* m_Next = nullptr;                        // the drawing thread's: all pages that have been shown a picture, in a ring
};

}  // namespace ui
