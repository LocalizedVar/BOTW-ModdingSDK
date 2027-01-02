#pragma once
// A second Link in the world: for another player, or a ghost. Enemies don't see him, and nothing can touch or hit him. How he is made: README.
#include <cstdint>
#include "pose.hpp"
#include "puppet.hpp"
#include "world.hpp"

namespace botw {

struct Look {                                              // names of actors; "" is nothing
    static constexpr int kClothes = 6, kWeapons = 3, kName = 40;
    char clothes[kClothes][kName];                         // at most 39 letters: head, body, legs, and three small ones: belt, quiver strap, Sheikah Slate
    uint8_t dye[kClothes];                                 // 255: none
    char weapon[kWeapons][kName];                          // weapon, shield, bow
};
bool Same(const Look& a, const Look& b);

// Of the real Link. False while he isn't there.
bool LinkLook(Look& out);
bool LinkPose(Pose& out);                                  // of the last frame

void StartTwins();                                         // in ModMain(), or there are none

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
    void Wear(const Look& look);                           // any bytes do no harm: a name that is too long is cut off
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
    void GiveBack();
    Puppet m_Body, m_Weapon[Look::kWeapons];
    uintptr_t m_Actor = 0;                                 // the one that is prepared; 0 none
    Look m_Look{}, m_Has{};                                // what he shall wear, and what was asked for last
    char m_Asked[Look::kWeapons][Look::kName] = {};        // the names weapons are made by: they stay while the game makes them
    uintptr_t m_Shown[Look::kClothes] = {};
    bool m_Holds[Look::kWeapons] = {};
    uint32_t m_Wait[Look::kWeapons] = {};
    Matrix m_At{};
    Pose m_Pose{};
    bool m_Posed = false;
    alignas(16) uint8_t m_Clothes[game::PlayerArmors_size] = {};             // the game's own object for it (PlayerArmors)
    bool m_ClothesMade = false;
};

}  // namespace botw
