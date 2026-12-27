#pragma once
// An actor of the game that does nothing by itself: it stands where it is put and plays the animation it is told.
//
// Making one takes a few frames. The game may also take it away at any time, for example when it loads another map:
// Here() then turns false, and Make() makes a new one. Call Update() every frame.
//
// The game writes into a Puppet while it makes the actor: it must stay where it is for as long as the game runs. A global, not a local or in a list that grows.
#include <cstdint>
#include "proc.hpp"
#include "world.hpp"

namespace botw {

class Puppet {
public:
    Puppet() = default;
    Puppet(const Puppet&) = delete;
    Puppet& operator=(const Puppet&) = delete;

    bool Make(const char* actor, const Matrix& at);        // `actor`: a name that stays valid, such as a literal
    void Update();
    bool Here() const;                                     // it can be moved
    bool OnItsWay() const;                                 // asked for, but not here yet
    void Move(const Matrix& to);
    void Play(const char* animation);                      // again only if it is another one. A name that stays valid
    void Remove();
    void Leave();                                          // it is the game's from now on, for example something Link has taken. Also while it is on its way

    uintptr_t Actor() const;                               // the game's own object, only if it is up and running

private:
    ProcHandle m_Handle;
    ProcLink m_Link;
    enum class Then : uint8_t { Keep, Delete, Leave };
    bool m_Asked = false;
    Then m_Then = Then::Keep;                              // what happens with it once it is there
    const char* m_Playing = nullptr;
};

}  // namespace botw
