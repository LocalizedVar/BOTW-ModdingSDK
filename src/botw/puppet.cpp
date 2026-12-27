#include "puppet.hpp"
#include <cstddef>
#include "base/log.hpp"
#include "text.hpp"

namespace botw {
namespace {

// act::InstParamPack with one entry, "@M": where the actor starts. The game's function for adding one is a part of its callers in 1.6.0.
struct alignas(16) StartsAt {
    const void* vtable = base::Slot<const uint8_t>(game::slot_InstParamPackVtable) + 0x10;
    uintptr_t unused = 0;
    uint16_t entries = 1, used = sizeof(const char*) + 1 + sizeof(Matrix);
    uint8_t data[0xEC] = {};                               // 0xC0 of them are for entries: a name, one byte for the kind, the value
    explicit StartsAt(const Matrix& at) {
        const char* name = "@M";
        __builtin_memcpy(data, &name, sizeof(name));
        data[sizeof(name)] = game::kParamMatrix;
        __builtin_memcpy(data + sizeof(name) + 1, &at, sizeof(at));
    }
};
static_assert(offsetof(StartsAt, data) == 0x14);

}  // namespace

bool Puppet::Make(const char* actor, const Matrix& at) {
    if (m_Asked || m_Link.Actor()) return false;           // one that is asleep counts, too; one the game has begun to delete doesn't
    m_Link.Reset();
    const uintptr_t creator = base::Variable<uintptr_t>(game::var_ActorCreator), heaps = base::Variable<uintptr_t>(game::var_ActorHeaps);
    if (!creator || !heaps) return false;
    StartsAt params(at);
    m_Handle = {};
    m_Unwanted = false;
    m_Playing = nullptr;
    constexpr void* kNotFromTheMap = nullptr;
    constexpr int kLane = 1;                               // which of the game's queues for loading makes it
    m_Asked = base::Call<bool(uintptr_t, const char*, uintptr_t, ProcHandle*, void*, void*, int)>(game::ActorCreator_requestCreateActor)(
        creator, actor, Field<uintptr_t>(heaps, game::ActorHeaps_heap), &m_Handle, &params, kNotFromTheMap, kLane);
    if (!m_Asked) base::Log("puppet %s: the game refuses to make it", actor);
    return m_Asked;
}

void Puppet::Update() {
    if (!m_Asked) return;
    if (m_Handle.HasFailed()) {
        base::Log("puppet: the game couldn't make it");
        m_Handle.Delete();
        m_Asked = false;
        return;
    }
    if (!m_Handle.Ready()) return;
    m_Asked = false;
    const uintptr_t actor = base::Call<uintptr_t(ProcHandle*)>(game::BaseProcHandle_releaseAndWake)(&m_Handle);
    if (!actor) return;
    if (m_Unwanted) { DeleteLater(actor); return; }
    base::Call<bool(ProcLink*, uintptr_t, bool)>(game::BaseProcLink_acquire)(&m_Link, actor, false);
}

// After its release it takes the game a frame or two to start it: until then it is still on its way.
uintptr_t Puppet::Actor() const {
    const uintptr_t a = m_Link.Actor();
    return a && Field<uint8_t>(a, game::BaseProc_state) == game::kStateCalc ? a : 0;
}

bool Puppet::OnItsWay() const { return m_Asked || (m_Link.Actor() && !Actor()); }

bool Puppet::Here() const { return Actor() != 0; }

void Puppet::Move(const Matrix& to) {
    const uintptr_t a = Actor();
    if (!a) return;
    // What the two are for isn't known. Only tried with true.
    base::Call<void(uintptr_t, const Matrix*, bool, bool)>(game::Actor_setMtx)(a, &to, true, true);
}

void Puppet::Play(const char* animation) {
    if (animation == m_Playing) return;
    const uintptr_t a = Actor(), list = a ? Field<uintptr_t>(a, game::Actor_asList) : 0;
    if (!list) return;
    const Text name(animation);
    constexpr float kUsualBlend = -1;                      // no time of our own for going from one animation to the next
    base::Call<void(uintptr_t, const Text*, float)>(game::ASList_setASByName)(list, &name, kUsualBlend);
    m_Playing = animation;
}

void Puppet::Leave() {
    m_Link.Reset();
    m_Playing = nullptr;
}

void Puppet::Remove() {
    if (m_Asked) m_Unwanted = true;                        // it is deleted as soon as it is there
    if (const uintptr_t a = m_Link.Actor()) DeleteLater(a);
    Leave();
}

}  // namespace botw
