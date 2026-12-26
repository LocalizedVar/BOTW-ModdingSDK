#pragma once
// Where things are inside the game's objects, in this version.
#include <cstdint>

namespace game {

inline constexpr uint32_t Actor_matrix = 0x398;            // 3 rows of 4 floats; the place is their last column
inline constexpr uint32_t Actor_asList = 0x560;            // its animations; null if it has none
inline constexpr uint32_t BaseProc_state = 0x64;           // one byte, see kStateCalc
inline constexpr uint32_t BaseProcLinkData_proc = 0x48;
inline constexpr uint32_t BaseProcUnit_status = 0x0;       // 2: the actor is there and waits to be released
inline constexpr uint8_t kStateCalc = 1;                   // 0 being made, 2 asleep, 3 being deleted
inline constexpr int kUnitReady = 2;
inline constexpr int kParamMatrix = 7;                     // InstParamPack: the kind of a 3 x 4 matrix
inline constexpr uint32_t ActorHeaps_heap = 0x28;
inline constexpr uint32_t Camera_view = 0x8;               // 3 rows of 4 floats; it looks along -z
inline constexpr uint32_t Projection_matrix = 0xC;         // 4 rows of 4 floats

// A second Link (link_twin.cpp)
inline constexpr uint32_t Actor_model = 0x4e0;
inline constexpr uint32_t Actor_flags = 0x518;
inline constexpr uint32_t Actor_onlyInMenu = 0x200;        // of the flags: it only moves and shows while the inventory is open
inline constexpr uint32_t Actor_name = 0x10;               // const char*
inline constexpr uint32_t Actor_params = 0x570;            // its general parameters are at +0xa8 of that
inline constexpr uint32_t Actor_scale = 0x418;             // 3 floats
inline constexpr uint32_t Actor_hash = 0x640;              // which object of the map it is
inline constexpr uint32_t Actor_rootAi = 0x558;
inline constexpr uint32_t Actor_getWeapons = 0x310;        // from here on: places in the actor's table of functions
inline constexpr uint32_t Actor_getArmors = 0x318;
inline constexpr uint32_t Actor_afterPose = 0x398;         // may change the pose after the animation; does nothing by itself
inline constexpr uint32_t Actor_controlBones = 0x490;
inline constexpr uint32_t CombatActor_equipWeapon = 0x520;
inline constexpr uint32_t Weapon_getHolder = 0x4a0;
inline constexpr uint32_t Actor_tableSize = 0x700;         // more than any we copy has
inline constexpr uint32_t ModelUnit_getBoneCount = 0x30, ModelUnit_setBone = 0x48, ModelUnit_getBone = 0x60;      // likewise
inline constexpr uint32_t Model_units = 0x40;
inline constexpr uint32_t Weapon_ownScale = 0xd5c;         // 3 floats
inline constexpr uint32_t ArmorBase_dye = 0x858;           // int, -1 none
inline constexpr uint32_t PlayerArmors_size = 0x170, PlayerArmors_links = 0x10, PlayerArmors_handles = 0x70, PlayerArmors_wearer = 0x128;
inline constexpr uint32_t WeaponSlots_link = 0x8, WeaponSlots_putAway = 0x18, WeaponSlots_stride = 0x18;
inline constexpr uint32_t OnUiActorMgr_link = 0x48;        // the Link in the menu

inline constexpr uint32_t TreasureBox_actor = 0x8, TreasureBox_item = 0x70;       // the AI: whose, and a SafeString* with what is in it
inline constexpr uint32_t TreasureBox_touched = 0xb0;      // one byte: Link opens it, what is in it is handed over next

// Actors, enemies and fights (24 Dec 2026, read in the game's code and tried in the game)
inline constexpr uint32_t ActorSystem_list = 0x108, ActorSystem_nodeAt = 0x11c;   // a sead list of all that are awake; where in an actor its node is
inline constexpr uint32_t Weapon_power = 0xf98;            // act::WeaponModifierInfo: u32 which (bit 0: attack), u32 how much
inline constexpr uint32_t Ai_actor = 0x8;                  // of any AI
inline constexpr uint32_t ASList_targets = 0xb8, ASList_target = 0xc0, ASTarget_slots = 0x20, ASTarget_slot = 0x28;       // counts and arrays
// ui::PauseMenuDataMgr: a sead list of what Link has. A PouchItem has, among others, one byte each for equipped (0x24) and "in the inventory" (0x25), and its name
inline constexpr uint32_t Pouch_lock = 0x28, Pouch_list = 0x68, Pouch_nodeAt = 0x7c, PouchItem_there = 0x25, PouchItem_name = 0x30;
inline constexpr uint32_t Player_flurryAsked = 0x1278;     // one byte
inline constexpr uint32_t Params_objects = 0xa8, ParamObjects_count = 0x2b0, ParamObjects_list = 0x2b8, ParamAttack = 8, ParamAttack_power = 0x50;
inline constexpr uint32_t Actor_setMtxSlot = 0x2a8, Actor_getLife = 0x2b8, Actor_getMaxLife = 0xf0, Actor_kill = 0x1b0, Actor_getDamageMgr = 0x3f8;     // places in the table of functions
inline constexpr uint32_t Player_isAttackActive = 0x460, Player_isGuard = 0x530, DamageMgr_addDamage = 0x178;

}  // namespace game
