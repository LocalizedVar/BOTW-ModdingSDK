#include "puppet.hpp"
#include "base/game_module.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game/layout.hpp"
#include "text.hpp"

namespace botw {

bool Puppet::Make(const char* actor, const Matrix& at) {
    if (m_Asked || Any()) return false;                    // one that is being deleted counts, too: wait until it is gone
    if (m_Link.data) base::Call<void(Link*)>(game::BaseProcLink_reset)(&m_Link);
    const uintptr_t creator = base::Variable<uintptr_t>(game::var_ActorCreator), heaps = base::Variable<uintptr_t>(game::var_ActorHeaps);
    if (!creator || !heaps) return false;
    struct alignas(16) Params { const void* vtable; uintptr_t unused; uint8_t buffer[0xF0]; } params{};
    params.vtable = base::Variable<const uint8_t*>(game::slot_InstParamPackVtable) + 0x10;
    base::Call<void(void*)>(game::InstParamPack_clear)(params.buffer);
    const Text name("@M");
    base::Call<void(void*, const void*, const Text*, int, int)>(game::InstParamPack_add)(params.buffer, &at, &name, sizeof(at), game::kParamMatrix);
    m_Handle = {};
    m_Unwanted = false;
    m_Playing = nullptr;
    m_Asked = base::Call<bool(uintptr_t, const char*, uintptr_t, Handle*, void*, void*, int)>(game::ActorCreator_requestCreateActor)(
        creator, actor, *reinterpret_cast<uintptr_t*>(heaps + game::ActorHeaps_heap), &m_Handle, &params, nullptr, 1);
    if (!m_Asked) base::Log("puppet %s: the game refuses to make it", actor);
    return m_Asked;
}

void Puppet::Update() {
    if (!m_Asked) return;
    if (base::Call<bool(const Handle*)>(game::BaseProcHandle_hasFailed)(&m_Handle)) {
        base::Log("puppet: the game couldn't make it");
        base::Call<void(Handle*)>(game::BaseProcHandle_deleteProc)(&m_Handle);
        m_Asked = false;
        return;
    }
    if (!m_Handle.unit || *reinterpret_cast<const int*>(m_Handle.unit + game::BaseProcUnit_status) != game::kUnitReady) return;
    m_Asked = false;
    const uintptr_t actor = base::Call<uintptr_t(Handle*)>(game::BaseProcHandle_releaseAndWake)(&m_Handle);
    if (!actor) return;
    if (m_Unwanted) { base::Call<bool(uintptr_t, int)>(game::BaseProc_deleteLater)(actor, 2); return; }
    base::Call<bool(Link*, uintptr_t, bool)>(game::BaseProcLink_acquire)(&m_Link, actor, false);
}

uintptr_t Puppet::Any() const {
    if (!m_Link.data || !base::Call<bool(const Link*)>(game::BaseProcLink_hasProc)(&m_Link)) return 0;
    return *reinterpret_cast<const uintptr_t*>(m_Link.data + game::BaseProcLinkData_proc);
}

// After its release it takes the game a frame or two to start it: until then it is still on its way.
uintptr_t Puppet::Actor() const {
    const uintptr_t a = Any();
    return a && *reinterpret_cast<const uint8_t*>(a + game::BaseProc_state) == game::kStateCalc ? a : 0;
}

bool Puppet::OnItsWay() const { return m_Asked || (Any() && !Actor()); }

bool Puppet::Here() const { return Actor() != 0; }

void Puppet::Move(const Matrix& to) {
    if (const uintptr_t a = Actor()) base::Call<void(uintptr_t, const Matrix*, bool, bool)>(game::Actor_setMtx)(a, &to, true, true);
}

void Puppet::Play(const char* animation) {
    if (animation == m_Playing) return;
    const uintptr_t a = Actor();
    const uintptr_t list = a ? *reinterpret_cast<const uintptr_t*>(a + game::Actor_asList) : 0;
    if (!list) return;
    const Text name(animation);
    base::Call<void(uintptr_t, const Text*, float)>(game::ASList_setASByName)(list, &name, -1.0f);
    m_Playing = animation;
}

void Puppet::Leave() {
    if (m_Link.data) base::Call<void(Link*)>(game::BaseProcLink_reset)(&m_Link);
    m_Playing = nullptr;
}

void Puppet::Remove() {
    if (m_Asked) m_Unwanted = true;                        // it is deleted as soon as it is there
    if (const uintptr_t a = Any()) base::Call<bool(uintptr_t, int)>(game::BaseProc_deleteLater)(a, 2);
    if (m_Link.data) base::Call<void(Link*)>(game::BaseProcLink_reset)(&m_Link);
    m_Playing = nullptr;
}

}  // namespace botw
