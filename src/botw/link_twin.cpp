#include "link_twin.hpp"
#include <cstring>
#include "actors.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"

namespace botw {
namespace {

constexpr unsigned kMost = 32;
LinkTwin* g_Twins[kMost];                                  // all that are there, or on their way

struct Factors { float x, y, z; };

uintptr_t SkeletonOf(uintptr_t actor) {
    const uintptr_t model = Field<uintptr_t>(actor, game::Actor_model), units = model ? Field<uintptr_t>(model, game::Model_units) : 0;
    const uintptr_t first = units ? Field<uintptr_t>(units, 0) : 0, unit = first ? Field<uintptr_t>(first, 0) : 0;
    return unit && Method<int(uintptr_t)>(unit, game::ModelUnit_getBoneCount)(unit) == kLinkBones ? unit : 0;
}
void GetBone(uintptr_t unit, int bone, Matrix& m, Factors& f) {
    Method<void(uintptr_t, Matrix*, Factors*, int)>(unit, game::ModelUnit_getBone)(unit, &m, &f, bone);
}
void SetBone(uintptr_t unit, int bone, const Matrix& m, const Factors& f) {
    Method<void(uintptr_t, const Matrix*, const Factors*, int)>(unit, game::ModelUnit_setBone)(unit, &m, &f, bone);
}

uintptr_t WeaponsOf(uintptr_t actor) { return Method<uintptr_t(uintptr_t)>(actor, game::Actor_getWeapons)(actor); }
ProcLink& WeaponLink(uintptr_t slots, int i) { return Field<ProcLink>(slots, game::WeaponSlots_link + game::WeaponSlots_stride * static_cast<unsigned>(i)); }
uintptr_t WeaponIn(uintptr_t slots, int i) { return WeaponLink(slots, i).Actor(); }
uint8_t& PutAway(uintptr_t slots, int i) { return Field<uint8_t>(slots, game::WeaponSlots_putAway + game::WeaponSlots_stride * static_cast<unsigned>(i)); }

ProcLink& ClothLink(uintptr_t clothes, int i) { return Field<ProcLink>(clothes, game::PlayerArmors_links + sizeof(ProcLink) * static_cast<unsigned>(i)); }

ProcHandle& ClothHandle(uintptr_t clothes, int i) {
    return Field<ProcHandle>(clothes, game::PlayerArmors_handles + sizeof(ProcHandle) * static_cast<unsigned>(i));
}

// Else it may never fade in. The game does it for Link, too.
void ShowAtOnce(uintptr_t actor) {
    if (Field<int>(actor, game::Actor_isGoing)) return;
    Field<float>(actor, game::Actor_opacity) = 1;
    Field<float>(actor, game::Actor_fade) = 0;
    Field<uint8_t>(actor, game::Actor_noFade) = 1;
    Field<uint8_t>(actor, game::Actor_shown) = 1;
}

template <size_t N> void Copy(char (&to)[N], const char* from) { size_t i = 0; for (; from && from[i] && i + 1 < N; ++i) to[i] = from[i]; to[i] = 0; }
bool Equal(const char* a, const char* b) { return !strncmp(a, b, Look::kName); }
bool g_Started = false;

}  // namespace

bool Same(const Look& a, const Look& b) {
    for (int i = 0; i < Look::kClothes; ++i) if (a.dye[i] != b.dye[i] || !Equal(a.clothes[i], b.clothes[i])) return false;
    for (int i = 0; i < Look::kWeapons; ++i) if (!Equal(a.weapon[i], b.weapon[i])) return false;
    return true;
}

bool LinkLook(Look& out) {
    const uintptr_t link = LinkActor();
    const uintptr_t clothes = link ? Method<uintptr_t(uintptr_t)>(link, game::Actor_getArmors)(link) : 0;
    const uintptr_t slots = link ? WeaponsOf(link) : 0;
    if (!clothes || !slots) return false;
    out = {};
    for (int i = 0; i < Look::kClothes; ++i) {
        const uintptr_t a = ClothLink(clothes, i).Actor();
        out.dye[i] = 255;
        if (!a) continue;
        Copy(out.clothes[i], Field<const char*>(a, game::Actor_name));
        out.dye[i] = static_cast<uint8_t>(Field<int>(a, game::ArmorBase_dye));
    }
    for (int i = 0; i < Look::kWeapons; ++i) if (const uintptr_t w = WeaponIn(slots, i)) Copy(out.weapon[i], Field<const char*>(w, game::Actor_name));
    return true;
}

bool LinkPose(Pose& out) {
    Matrix at;
    const uintptr_t link = LinkActor(), unit = link ? SkeletonOf(link) : 0, slots = link ? WeaponsOf(link) : 0;
    if (!unit || !slots || !botw::Link(at)) return false;
    out.body = pose::FromMatrix(at.m);
    Matrix m;
    Factors f;
    for (size_t i = 0; i < kTurningCount; ++i) {
        GetBone(unit, kTurning[i], m, f);
        out.turn[i] = pose::FromMatrix(m.m);
    }
    for (size_t i = 0; i < kShiftingCount; ++i) {
        GetBone(unit, kShifting[i], m, f);
        out.shift[i] = {m.X(), m.Y(), m.Z()};
    }
    out.inHand = 0;
    for (int i = 0; i < Look::kWeapons; ++i) {
        if (WeaponIn(slots, i) && !PutAway(slots, i)) out.inHand |= static_cast<uint8_t>(1 << i);
    }
    return true;
}

struct TwinHooks {
    static LinkTwin* Of(uintptr_t actor) {
        if (actor) for (LinkTwin* t : g_Twins) if (t && t->m_Actor == actor) return t;
        return nullptr;
    }

    // In place of the game's functions, in a table of functions only the twins use.
    static uintptr_t GetClothes(uintptr_t actor) { LinkTwin* t = Of(actor); return t ? reinterpret_cast<uintptr_t>(t->m_Clothes) : 0; }
    static void AfterPose(uintptr_t) {}
    static void ControlBones(uintptr_t actor) {
        const LinkTwin* t = Of(actor);
        const uintptr_t unit = t && t->m_Posed ? SkeletonOf(actor) : 0;
        if (!unit) return;
        Matrix m;
        Factors f;
        for (size_t i = 0; i < kTurningCount; ++i) {
            GetBone(unit, kTurning[i], m, f);
            pose::ToMatrix(t->m_Pose.turn[i], m.m);
            SetBone(unit, kTurning[i], m, f);
        }
        for (size_t i = 0; i < kShiftingCount; ++i) {
            GetBone(unit, kShifting[i], m, f);
            const Shift& s = t->m_Pose.shift[i];
            m.m[0][3] = s.x;
            m.m[1][3] = s.y;
            m.m[2][3] = s.z;
            SetBone(unit, kShifting[i], m, f);
        }
    }

    // The game shows clothes of the Link in the inventory only there.
    static inline base::Hook<void(uintptr_t)> Bind;
    static void OnBind(uintptr_t cloth) { if (!Of(base::Call<uintptr_t(uintptr_t)>(game::ArmorBase_getWearer)(cloth))) Bind.original(cloth); }

    // Weapons are smaller on Link than on anyone else.
    static inline base::Hook<void(uintptr_t)> Scale;
    static void OnScale(uintptr_t weapon) {
        if (!Of(HolderOf(weapon))) { Scale.original(weapon); return; }
        AsOnLink(weapon);
    }
    static void AsOnLink(uintptr_t weapon) {
        // As the game itself does it for Link. It takes the first entry if there are too few.
        const uintptr_t all = Field<uintptr_t>(Field<uintptr_t>(weapon, game::Actor_params), game::Params_objects);
        const uint32_t which = Field<uint32_t>(all, game::ParamObjects_count) > game::ParamWeapon ? game::ParamWeapon : 0;
        const uintptr_t general = Field<uintptr_t>(Field<uintptr_t>(all, game::ParamObjects_list), which * sizeof(uintptr_t));
        const float k = Field<float>(general, game::ParamWeapon_linkScale);
        for (uint32_t i = 0; i < 12; i += 4) Field<float>(weapon, game::Actor_scale + i) = Field<float>(weapon, game::Weapon_ownScale + i) * k;
    }

    // Where that function is a part of the weapon's frame (1.6.0): after it.
    static inline base::Hook<void(uintptr_t)> WeaponFrame;
    static void OnWeaponFrame(uintptr_t weapon) {
        WeaponFrame.original(weapon);
        if (Of(HolderOf(weapon))) AsOnLink(weapon);
    }

    // When any of these actors goes, the game forgets the one of the inventory, whichever it was.
    static inline base::Hook<void(uintptr_t, uintptr_t)> Free;
    static void OnFree(uintptr_t actor, uintptr_t heap) {
        const uintptr_t menu = base::Variable<uintptr_t>(game::var_OnUiActorMgr), its = menu ? Field<uintptr_t>(menu, game::OnUiActorMgr_link) : 0;
        Free.original(actor, heap);
        if (its && its != actor) Field<uintptr_t>(menu, game::OnUiActorMgr_link) = its;
    }

    static void GiveTable(uintptr_t actor) {
#if WIIU_BUILD
        constexpr uint32_t kAt = uint32_t{game::Actor_getArmors} >> 16, kBefore = 0;     // where an actor keeps its table's address
#else
        constexpr uint32_t kAt = 0, kBefore = 0x10;        // the two words before a table belong to it, too
#endif
        constexpr size_t kWord = sizeof(uintptr_t);
        alignas(16) static uintptr_t s_Table[(kBefore + game::Actor_tableSize) / kWord];
        static bool s_Made = false;
        if (!s_Made) {
            s_Made = true;
            const uintptr_t theirs = Field<uintptr_t>(actor, kAt) - kBefore;
            for (unsigned i = 0; i < sizeof(s_Table) / kWord; ++i) s_Table[i] = Field<uintptr_t>(theirs, i * kWord);
            const auto put = [](uint32_t at, auto* f) { s_Table[(kBefore + (at & 0xffff)) / kWord] = reinterpret_cast<uintptr_t>(f); };
            put(game::Actor_getArmors, GetClothes);
            put(game::Actor_afterPose, AfterPose);
            put(game::Actor_controlBones, ControlBones);
        }
        Field<uintptr_t>(actor, kAt) = reinterpret_cast<uintptr_t>(s_Table) + kBefore;
    }
};

void StartTwins() {
    if (g_Started) return;
    g_Started = true;
    StartWorld();
    TwinHooks::Bind.Set(game::ArmorBase_bindModelToPauseMenuSceneIfNeeded, TwinHooks::OnBind);
    TwinHooks::Free.Set(game::PauseMenuPlayer_freeResources, TwinHooks::OnFree);
    TwinHooks::Scale.Set(game::Weapon_updateScaleForHolder, TwinHooks::OnScale);
    TwinHooks::WeaponFrame.Set(game::Weapon_calc, TwinHooks::OnWeaponFrame);
}

bool LinkTwin::Make(const Matrix& at) {
    static_assert(sizeof(m_Clothes) == game::PlayerArmors_size);
    static bool s_Said = false;
    if (!g_Started) {
        if (!s_Said) base::Log("botw/link_twin.hpp: StartTwins() is missing in ModMain()");
        s_Said = true;
        return false;
    }
    // The first PauseMenuPlayer the game sees becomes the one of the inventory: that has to be its own.
    const uintptr_t menu = base::Variable<uintptr_t>(game::var_OnUiActorMgr);
    if (!menu || !Field<uintptr_t>(menu, game::OnUiActorMgr_link)) return false;
    LinkTwin** place = nullptr;                            // his in g_Twins, or a free one
    for (LinkTwin*& t : g_Twins) {
        if (t == this) {
            place = &t;
            break;
        }
        if (!t && !place) place = &t;
    }
    if (!place) return false;
    *place = this;
    m_At = at;
    m_Posed = false;
    const bool made = m_Body.Make("PauseMenuPlayer", at);
    if (!made) GiveBack();
    return made;
}

void LinkTwin::Wear(const Look& look) {
    m_Look = look;
    for (auto& name : m_Look.clothes) name[Look::kName - 1] = 0;
    for (auto& name : m_Look.weapon) name[Look::kName - 1] = 0;
}

// His place, once nothing of him is there any more: the hooks have to know him until then.
void LinkTwin::GiveBack() {
    bool any = m_Actor || m_Body.Here() || m_Body.OnItsWay();
    for (const Puppet& w : m_Weapon) any = any || w.Here() || w.OnItsWay();
    for (LinkTwin*& t : g_Twins) if (!any && t == this) t = nullptr;
}

void LinkTwin::Update() {
    m_Body.Update();
    for (Puppet& w : m_Weapon) w.Update();
    const uintptr_t actor = m_Body.Actor();
    if (m_Actor && actor != m_Actor) Undress();            // the game has taken him away
    if (!actor) { GiveBack(); return; }
    if (!m_Actor) {
        m_Actor = actor;
        TwinHooks::GiveTable(actor);
        const uintptr_t clothes = reinterpret_cast<uintptr_t>(m_Clothes);
        if (!m_ClothesMade) base::Call<void(uintptr_t, bool)>(game::PlayerArmors_ctor)(clothes, true);
        m_ClothesMade = true;
        Field<uintptr_t>(clothes, game::PlayerArmors_wearer) = actor;
        m_Has = {};
        for (bool& h : m_Holds) h = false;
    }
    Field<uint32_t>(actor, game::Actor_flags) &= ~game::Actor_onlyInMenu;
    Dress();
    for (int i = 0; i < Look::kWeapons; ++i) Arm(i);
}

void LinkTwin::Dress() {
    const uintptr_t clothes = reinterpret_cast<uintptr_t>(m_Clothes);
    base::Call<void(uintptr_t)>(game::PlayerArmors_updatePendingArmorCreation)(clothes);
    for (int i = 0; i < Look::kClothes; ++i) {
        const uintptr_t c = ClothLink(clothes, i).Actor();
        if (c) Field<uint32_t>(c, game::Actor_flags) &= ~game::Actor_onlyInMenu;
        if (c && c != m_Shown[i]) ShowAtOnce(c);
        m_Shown[i] = c;
    }
    for (int i = 0; i < Look::kClothes; ++i) if (const ProcHandle& h = ClothHandle(clothes, i); h.unit || h.failed) return;     // one after the other
    const uintptr_t heap = Field<uintptr_t>(base::Variable<uintptr_t>(game::var_ActorHeaps), game::ActorHeaps_heap);
    for (int i = 0; i < Look::kClothes; ++i) {
        if (m_Has.dye[i] == m_Look.dye[i] && Equal(m_Has.clothes[i], m_Look.clothes[i])) continue;
        Copy(m_Has.clothes[i], m_Look.clothes[i]);
        m_Has.dye[i] = m_Look.dye[i];
        if (m_Has.clothes[i][0]) {
            base::Call<void(uintptr_t, int, const char*, int, uintptr_t, bool)>(game::PlayerArmors_requestCreateArmorActor)(
                clothes, i, m_Has.clothes[i], m_Has.dye[i] == 255 ? -1 : m_Has.dye[i], heap, false);
        } else {
            ProcLink& l = ClothLink(clothes, i);
            if (const uintptr_t c = l.Actor()) DeleteLater(c);
            l.Reset();
        }
    }
}

void LinkTwin::Arm(int i) {
    const uintptr_t slots = WeaponsOf(m_Actor);
    if (!slots) return;
    if (!Equal(m_Has.weapon[i], m_Look.weapon[i])) {
        if (m_Holds[i]) {
            const uintptr_t w = WeaponIn(slots, i);
            if (w && Field<uint8_t>(w, game::BaseProc_state) == game::kStateCalc) Method<void(uintptr_t)>(w, game::Weapon_letGo)(w);
            WeaponLink(slots, i).Reset();
        }
        m_Holds[i] = false;
        m_Weapon[i].Remove();
        Copy(m_Has.weapon[i], m_Look.weapon[i]);
        m_Wait[i] = 0;
    }
    if (!m_Has.weapon[i][0]) return;
    if (!m_Weapon[i].Here()) {
        m_Holds[i] = false;
        if (m_Weapon[i].OnItsWay()) return;
        if (m_Wait[i]) { --m_Wait[i]; return; }
        Copy(m_Asked[i], m_Has.weapon[i]);                 // nothing is being made by that name now
        m_Weapon[i].Make(m_Asked[i], m_At);                // if it can't be had, not again at once
        m_Wait[i] = 120;
        return;
    }
    // It can fall from him, for example when Link is moved far away at once: it would lie there for anyone to take.
    if (m_Holds[i] && m_Wait[i]) --m_Wait[i];
    else if (m_Holds[i] && WeaponIn(slots, i) != m_Weapon[i].Actor()) m_Holds[i] = false;
    if (!m_Holds[i]) {
        m_Holds[i] = true;
        m_Wait[i] = 10;
        // What the two are for isn't known. Only tried with false.
        Method<void(uintptr_t, int, uintptr_t, bool, bool)>(m_Actor, game::CombatActor_equipWeapon)(m_Actor, i, m_Weapon[i].Actor(), false, false);
    }
    PutAway(slots, i) = !(m_Posed && m_Pose.inHand >> i & 1);
}

void LinkTwin::Stand(const Matrix& at, const Pose* pose) {
    m_At = at;
    m_Posed = pose != nullptr;
    if (pose) { m_Pose = *pose; pose::ToMatrix(pose->body, m_At.m); }
    m_Body.Move(m_At);
}

// Clothes don't go with their wearer: they are the inventory's as far as the game knows.
void LinkTwin::Undress() {
    m_Actor = 0;
    const uintptr_t clothes = reinterpret_cast<uintptr_t>(m_Clothes);
    for (int i = 0; m_ClothesMade && i < Look::kClothes; ++i) {
        ProcHandle& h = ClothHandle(clothes, i);
        if (h.unit || h.failed) h.Delete();
        ProcLink& l = ClothLink(clothes, i);
        if (const uintptr_t c = l.Actor()) DeleteLater(c);
        l.Reset();
    }
    for (Puppet& w : m_Weapon) w.Remove();
    for (uintptr_t& s : m_Shown) s = 0;
    m_Has = {};
}

bool LinkTwin::HasMade(uintptr_t actor) {
    if (!actor) return false;
    for (const LinkTwin* t : g_Twins) {
        if (!t) continue;
        for (const Puppet& w : t->m_Weapon) if (w.Actor() == actor) return true;
    }
    return false;
}

void LinkTwin::Remove() {
    if (m_Actor) Undress();
    m_Body.Remove();
    m_Posed = false;
}

}  // namespace botw
