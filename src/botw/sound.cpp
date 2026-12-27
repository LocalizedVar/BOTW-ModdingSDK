#include "sound.hpp"
#include "proc.hpp"
#include "text.hpp"

namespace botw {

bool PlaySound(const char* name) {
    const uintptr_t sounds = base::Variable<uintptr_t>(game::var_UiSoundMgr), player = sounds ? Field<uintptr_t>(sounds, game::UiSoundMgr_player) : 0;
    if (!player || !name || !name[0]) return false;
    const Text text(name);
    if (game::Has(game::UiSoundMgr_playSound)) return base::Call<bool(uintptr_t, const Text*, void*)>(game::UiSoundMgr_playSound)(player, &text, nullptr);
    const uintptr_t user = Field<uintptr_t>(player, game::SoundPlayer_user);
    uintptr_t handle[2] = {};
    if (user) base::Call<void(uintptr_t, const char*, void*)>(game::emitUiSound)(user, name, handle);
    return handle[0] != 0;
}

bool PlaySound(ui::Sfx sound) {
    switch (sound) {
        case ui::Sfx::None: return false;
        case ui::Sfx::Decide: case ui::Sfx::Cancel: return PlaySound("TitleCursorDecide");
        case ui::Sfx::Start: return PlaySound("GameStart");
        default: return PlaySound("TitleCursorMove");
    }
}

}  // namespace botw
