#pragma once
// A second Link in the world: for another player, or a ghost. He wears and holds what he is told, and stands as he is told.
//
// He is the game's own Link of the inventory screen (the actor PauseMenuPlayer), taken into the world. He has no body that anything could
// touch: enemies don't see him, and he can't be hit.
#include <cstdint>
#include "pose.hpp"
#include "puppet.hpp"
#include "world.hpp"

namespace botw {

struct Look {                                              // names of actors; "" is nothing
    static constexpr int kClothes = 6, kWeapons = 3, kName = 40;
    char clothes[kClothes][kName];                         // head, body, legs, and three small ones: belt, quiver strap, Sheikah Slate
    uint8_t dye[kClothes];                                 // 255: none
    char weapon[kWeapons][kName];                          // weapon, shield, bow
};
bool Same(const Look& a, const Look& b);

// Of the real Link. False while he isn't there.
bool LinkLook(Look& out);
bool LinkPose(Pose& out);                                  // of the last frame

void StartTwins();                                         // in ModMain()

// Like a Puppet it must stay where it is for as long as the game runs.
class LinkTwin {
public:
    LinkTwin() = default;
    LinkTwin(const LinkTwin&) = delete;
    LinkTwin& operator=(const LinkTwin&) = delete;

    bool Make(const Matrix& at);                           // false: not now, try again. At most 32 at a time
    void Update();                                         // every frame, also after Remove()
    bool Here() const { return m_Body.Here(); }
    bool OnItsWay() const { return m_Body.OnItsWay(); }
    void Wear(const Look& look) { m_Look = look; }
    // Every frame. Without a pose he stands as in the inventory, looking to where `at` does; with one, the pose says where to.
    void Stand(const Matrix& at, const Pose* pose);
    void Remove();
    void* Clothes() { return m_Clothes; }
    static bool HasMade(uintptr_t actor);                  // whether this is the weapon of one of them, not a thing of the world

private:
    friend struct TwinHooks;
    void Dress();
    void Arm(int i);
    void Undress();
    Puppet m_Body, m_Weapon[Look::kWeapons];
    uintptr_t m_Actor = 0;                                 // the one that is prepared; 0 none
    Look m_Look{}, m_Has{};                                // what he shall wear, and what was asked for last
    uintptr_t m_Shown[Look::kClothes] = {};
    bool m_Holds[Look::kWeapons] = {};
    uint32_t m_Wait[Look::kWeapons] = {};
    Matrix m_At{};
    Pose m_Pose{};
    bool m_Posed = false;
    alignas(16) uint8_t m_Clothes[0x170] = {};             // the game's own object for it (PlayerArmors)
    bool m_ClothesMade = false;
};

}  // namespace botw
