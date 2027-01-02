#include "puppet.hpp"
#include "actors.hpp"
#include <cstddef>
#include "base/log.hpp"

namespace botw {
namespace {

// act::InstParamPack with one entry, "@M": where the actor starts. The game's function for adding one is a part of its callers in 1.6.0.
struct alignas(16) StartsAt {
#if !WIIU_BUILD
    const void* vtable = base::Slot<const uint8_t>(game::slot_InstParamPackVtable) + 0x10;
#endif
    uintptr_t unused = 0;
    uint16_t entries = 1, used = sizeof(const char*) + 1 + sizeof(Matrix);
#if WIIU_BUILD
    uint8_t data[0xC0] = {};
    const void* vtable = &base::Variable<uint8_t>(game::slot_InstParamPackVtable);                     // there it is the last one
#else
    uint8_t data[0xEC] = {};                               // 0xC0 of them are for entries: a name, one byte for the kind, the value
#endif
    explicit StartsAt(const Matrix& at) {
        const char* name = "@M";
        __builtin_memcpy(data, &name, sizeof(name));
        data[sizeof(name)] = game::kParamMatrix;
        __builtin_memcpy(data + sizeof(name) + 1, &at, sizeof(at));
    }
};
#if WIIU_BUILD
static_assert(offsetof(StartsAt, data) == 8 && offsetof(StartsAt, vtable) == 0xC8);
#else
static_assert(offsetof(StartsAt, data) == 2 * sizeof(void*) + 4);
#endif

}  // namespace

bool Puppet::Make(const char* actor, const Matrix& at) {
    if (m_Asked || m_Link.Actor()) return false;           // one that is asleep counts, too; one the game has begun to delete doesn't
    m_Link.Reset();
    const uintptr_t creator = base::Variable<uintptr_t>(game::var_ActorCreator), heaps = base::Variable<uintptr_t>(game::var_ActorHeaps);
    if (!creator || !heaps) return false;
    StartsAt params(at);
    m_Handle = {};
    m_Then = Then::Keep;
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
    if (m_Then == Then::Delete) DeleteLater(actor);
    if (m_Then != Then::Keep) return;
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
    PutActor(a, to);
}

void Puppet::Play(const char* animation) {
    if (animation == m_Playing) return;
    const uintptr_t a = Actor();
    if (!a || !Field<uintptr_t>(a, game::Actor_asList)) return;
    Animate(a, animation);
    m_Playing = animation;
}

void Puppet::Leave() {
    if (m_Asked && m_Then == Then::Keep) m_Then = Then::Leave;
    m_Link.Reset();
    m_Playing = nullptr;
}

void Puppet::Remove() {
    if (m_Asked && m_Then == Then::Keep) m_Then = Then::Delete;            // as soon as it is there
    if (const uintptr_t a = m_Link.Actor()) DeleteLater(a);
    Leave();
}

}  // namespace botw
