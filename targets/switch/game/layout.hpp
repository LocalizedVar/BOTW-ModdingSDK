#pragma once
// Where things are inside the game's objects. A Number (number.hpp) where versions differ, else the same in all of them.
#include "number.hpp"

namespace game {

// How a version is built
inline constexpr Number kSlotsAreDirect{kAbsent, kAbsent, 1, kAbsent};         // slot_GraphicsNvn, _InfoData, ..Vtable are the thing itself: base::Slot()
inline constexpr Number kManyPadStates{1, 1, 1, kAbsent};                      // GetNpadStates(states, count, id), else GetNpadState(state, id)
inline constexpr Number kOtherArguments{kAbsent, kAbsent, 1, kAbsent};         // SceneMgr_getMapPosition and UI_openDungeonTitleOrMessage take other ones

inline constexpr uint32_t Actor_name = 0x10;               // const char*
inline constexpr uint32_t Actor_hash = 0x640;              // which object of the map it is
inline constexpr uint32_t Actor_matrix = 0x398;            // 3 rows of 4 floats; the place is their last column
inline constexpr uint32_t Actor_asList = 0x560;            // its animations; null if it has none
inline constexpr uint32_t BaseProc_state = 0x64;           // one byte, see kStateCalc
inline constexpr uint32_t BaseProcLinkData_id = 0x40, BaseProcLinkData_proc = 0x48, BaseProcLinkData_count = 0x50;
inline constexpr uint32_t BaseProcUnit_status = 0x0;       // 2: the actor is there and waits to be released. 3, 5: it failed
inline constexpr uint32_t BaseProcUnit_wrong = 0x58;       // 1: it failed, too
inline constexpr uint8_t kStateCalc = 1, kStateGoing = 3;  // 0 being made, 1 running, 2 asleep, 3 being deleted
inline constexpr int kUnitReady = 2;
inline constexpr int kParamMatrix = 7;                     // InstParamPack: the kind of a 3 x 4 matrix
inline constexpr uint32_t ActorHeaps_heap = 0x28;
inline constexpr uint32_t CameraMgr_current = 0x104, CameraMgr_cameras = 0x108, CameraMgr_projection = 0x38;    // which of the two is drawn with, -1 none
inline constexpr uint32_t Camera_view = 0x8;               // 3 rows of 4 floats; it looks along -z
inline constexpr uint32_t Projection_matrix = 0xC;         // 4 rows of 4 floats

// Drawing: sead::GameFrameworkNx, sead::GraphicsNvn, its display buffer
inline constexpr Number Framework_commands{0x158, 0x158, 0x158, 0x150};
inline constexpr uint32_t Graphics_device = 0x30, Graphics_display = 0x50, Graphics_texturePool = 0x58, Graphics_samplerPool = 0x78;
inline constexpr uint32_t Display_size = 0x8;              // 2 floats
inline constexpr Number Display_index{0x78, 0x78, 0x20, 0x20}, Display_textures{0x80, 0x80, 0x28, 0x28}, Display_count{0xa1, 0xa1, 0x49, 0x49};

// The start
inline constexpr Number Framework_showsPictures{0x214, 0x214, 0x214, 0x20a};   // one byte. 1: yes, from the next frame on; 2: no
inline constexpr Number Framework_done{0x288, 0x288, 0x280, 0x278};            // bits; bit 3: the launch picture was taken away
inline constexpr uint32_t RootTask_state = 0x200;          // one byte
inline constexpr uint8_t kRootTaskLoaded = 4;              // all is loaded that the game needs before the title

// The flags of a save, in the versions without functions for one by name
inline constexpr uint32_t GdtManager_sets = 0xbd8;
inline constexpr Number GdtManager_how{kAbsent, kAbsent, 0xbe8, kAbsent};      // 3 bytes, yes or no: checks permissions, writes to both sets, writes once only
inline constexpr uint32_t GdtManager_busy = 0x32;          // counted from GdtManager_how: one byte; bit 2: flags can't be written now

// A second Link (link_twin.cpp)
inline constexpr uint32_t Actor_model = 0x4e0;
inline constexpr uint32_t Actor_flags = 0x518;
inline constexpr uint32_t Actor_onlyInMenu = 0x200;        // of the flags: it only moves and shows while the inventory is open
inline constexpr uint32_t Actor_params = 0x570;            // its general parameters are at +0xa8 of that
inline constexpr uint32_t Actor_scale = 0x418;             // 3 floats
inline constexpr uint32_t Actor_isGoing = 0x694;           // int, 0: it isn't
inline constexpr uint32_t Actor_opacity = 0x4ec, Actor_fade = 0x4f8, Actor_noFade = 0x68e, Actor_shown = 0x68b;       // 2 floats, 2 bytes
inline constexpr Number Actor_getWeapons{0x310, 0x310, 0x310, 0x308};          // this and those down to letGo: places in the table of functions
inline constexpr Number Actor_getArmors{0x318, 0x318, 0x318, 0x310};
inline constexpr Number Actor_afterPose{0x398, 0x398, 0x398, 0x390};           // may change the pose after the animation; does nothing by itself
inline constexpr Number Actor_controlBones{0x490, 0x490, 0x490, 0x478};
inline constexpr Number CombatActor_equipWeapon{0x520, 0x520, 0x520, 0x508};
inline constexpr Number Weapon_getHolder{0x4a0, 0x4a0, 0x4a0, 0x488};
inline constexpr Number Weapon_letGo{0x570, 0x570, 0x570, 0x558};
inline constexpr uint32_t Actor_tableSize = 0x700;         // more than any we copy has
inline constexpr uint32_t ModelUnit_getBoneCount = 0x30, ModelUnit_setBone = 0x48, ModelUnit_getBone = 0x60;      // in the table of a model's unit
inline constexpr uint32_t Model_units = 0x40;
inline constexpr uint32_t Weapon_ownScale = 0xd5c;         // 3 floats
inline constexpr uint32_t ArmorBase_dye = 0x858;           // int, -1 none
inline constexpr uint32_t PlayerArmors_size = 0x170, PlayerArmors_links = 0x10, PlayerArmors_handles = 0x70, PlayerArmors_wearer = 0x128;
inline constexpr uint32_t WeaponSlots_link = 0x8, WeaponSlots_putAway = 0x18, WeaponSlots_stride = 0x18;
inline constexpr uint32_t OnUiActorMgr_link = 0x48;        // the Link in the menu

// Chests
inline constexpr uint32_t TreasureBox_actor = 0x8, TreasureBox_item = 0x70;       // the AI: whose, and a SafeString* with what is in it
inline constexpr uint32_t TreasureBox_touched = 0xb0;      // one byte: Link opens it, what is in it is handed over next
inline constexpr uint32_t TreasureBox_body = 0xd0, ChestBody_open = 0x44;         // null or what one can bump into; one byte of that
inline constexpr uint32_t Actor_asCtrl = 0x5d8;            // plays the animations of a thing; null if it has none
inline constexpr uint32_t Actor_mapObject = 0x7c8, MapObject_flag = 0x48;         // null if it isn't from the map; the handle of its flag, -1 none

// Actors, enemies and fights
inline constexpr uint32_t ActorSystem_list = 0x108, ActorSystem_nodeAt = 0x11c;   // a sead list of all that are awake; where in an actor its node is
inline constexpr uint32_t Weapon_power = 0xf98;            // act::WeaponModifierInfo: u32 which (bit 0: attack), u32 how much
inline constexpr uint32_t Ai_actor = 0x8;                  // of any AI
inline constexpr uint32_t ASList_targets = 0xb8, ASList_target = 0xc0;            // a count and an array
inline constexpr uint32_t ASTarget_slots = 0x20, ASTarget_slot = 0x28;            // likewise
inline constexpr uint32_t ASSlot_name = 0x0, ASSlot_plays = 0x18;                 // where the animation's name is, a SafeString 8 further on; null: none plays
inline constexpr uint32_t BaseProc_flags = 0x78, Actor_isLeaving = 0x687;         // bit 0: to be deleted; one byte
inline constexpr Number Player_spin{0xcf5, 0xcf5, 0xcf5, 0xbe5};                   // one byte; bit 7: a spin attack
// act::InfoData, the table of all actors: how many, their names' CRC-32 in order, the file, and where in it each one's values are
inline constexpr uint32_t InfoData_count = 0x78, InfoData_hashes = 0x48, InfoData_file = 0x50, InfoData_places = 0x58;
// ui::PauseMenuDataMgr: a sead list of what Link has. PouchItem_there: one byte, whether it is in the inventory
inline constexpr uint32_t Pouch_lock = 0x28, Pouch_list = 0x68, Pouch_nodeAt = 0x7c, PouchItem_there = 0x25, PouchItem_name = 0x30;
inline constexpr uint32_t CriticalSection_mutex = 0x20;    // sead::CriticalSection: its nn::os::MutexType
inline constexpr Number Player_flurryAsked{0x1278, 0x1278, 0x1278, 0x1168};    // one byte
inline constexpr uint32_t Params_objects = 0xa8, ParamObjects_count = 0x2b0, ParamObjects_list = 0x2b8;
inline constexpr uint32_t ParamWeapon = 9, ParamWeapon_linkScale = 0x50;
// places in the table of functions
inline constexpr uint32_t Actor_getLife = 0x2b8, Actor_kill = 0x1b0;
inline constexpr Number Actor_getDamageMgr{0x3f8, 0x3f8, 0x3f8, 0x3f0};
inline constexpr Number Player_isAttackActive{0x460, 0x460, 0x460, 0x448}, Player_isGuard{0x530, 0x530, 0x530, 0x518};
inline constexpr uint32_t DamageMgr_addDamage = 0x178;
// Whether Mipha's Grace, or a fairy he carries, brings him back.
inline constexpr Number Player_hasGrace{2680, 2680, 2672, 2576}, Player_hasFairy{2896, 2896, 2888, 2752};

// gdt::TriggerParam: how many yes-or-no flags and whole numbers there are, and where, each list in the order of their hashes. Flag_: in its table
inline constexpr uint32_t TriggerParam_bools = 0x8, TriggerParam_boolList = 0x10, TriggerParam_numbers = 0x18, TriggerParam_numberList = 0x20;
inline constexpr uint32_t Flag_getHash = 0x10, Flag_getValue = 0x88;

// Cutscenes and what people say
inline constexpr uint32_t EventPlayer_event = 0x8, EventPlayer_skipState = 0x10;  // 0: can't be skipped, 1 and 4: can be, 2: the game asks, 3: skipped
inline constexpr uint32_t Event_flags = 0x340, Event_skippedBit = 37;             // 64 bits
inline constexpr uint32_t LetterAnimControl_types = 0x5e, LetterAnimControl_flush = 0x60;        // bytes. flush 2: the whole page at once
inline constexpr uint8_t kFlushAll = 2;
inline constexpr Number MessageDialog_choices{0x318, 0x300, 0x300, 0x300}, MessageDialog_state{0x368, 0x350, 0x350, 0x350};
inline constexpr uint32_t DialogChoices_count = 0x61;      // one byte of what MessageDialog_choices leads to
inline constexpr uint32_t kDialogWaits = 2;                // of the states: the page is there, and A goes on
inline constexpr uint32_t DialogResult_answer = 0x98;      // which choice was taken in the last box that closed, -1: none
// evt::Manager. _running: a byte, not for all kinds of events. _state, bit 8: the last one didn't start.
// EventMetadata_part: of 1.6.0, an object of its own to be deleted
inline constexpr uint32_t EventMgr_running = 0x1d128, EventMetadata_part = 0x148;
inline constexpr Number EventMgr_state{kAbsent, kAbsent, 0x1d2f4, kAbsent};
// eui::ScreenMgr, and the number of the screen with what a monk says
inline constexpr uint32_t ScreenMgr_count = 0x28, ScreenMgr_screens = 0x30;
inline constexpr Number kScreenDungeonMessage{0x26, 0x26, 0x26, 0x24};
inline constexpr Number DungeonMessage_state{0x314, 0x2fc, 0x2fc, 0x2fc};
inline constexpr uint32_t kDungeonMessageSilent = 3;

// An event flow file (BFEVFL) that is ready for use: all places in it are addresses
inline constexpr uint32_t FlowFile_count = 0x20, FlowFile_list = 0x28;
inline constexpr uint32_t Flowchart_eventCount = 0x16, Flowchart_name = 0x20, Flowchart_events = 0x30;
inline constexpr uint32_t Event_size = 0x28, Event_type = 0x8, Event_next = 0xa, Event_params = 0x10, Event_cases = 0x18; // _next: of a switch how many

// Link's own numbers, the clock, the map, sounds
inline constexpr Number Player_gliding{0xced, 0xced, 0xced, 0xbdd};               // act::PlayerBase, what isParagliderOut() reads: one byte
inline constexpr uint8_t kGliding = 0x80;
inline constexpr uint32_t PlayerInfo_maxLife = 0xa0;       // float, in quarters of a heart
// world::TimeMgr: the time of day, 360 to a day; and the next one, which it takes over by itself, less than 0: none
inline constexpr uint32_t TimeMgr_time = 0xb8;
inline constexpr Number TimeMgr_next{0xc0, 0xc0, 0xc0, 0xbc};
inline constexpr Number TimeMgr_isFree{0x14e, 0x14e, 0x14e, 0x14a};              // one byte. 0: the story lets it get no later than 11 o'clock yet
inline constexpr Number TimeMgr_runs{0x14f, 0x14f, 0x14f, 0x14b};                // one byte. 0: it stands still, as in a talk or a cutscene
// world::Manager: the climate Link is in; a weather asked for instead of the usual one, for how many frames, and one byte: a cutscene has asked for it
inline constexpr uint32_t WorldMgr_climate = 0x780, WorldMgr_askedFrames = 0x794;
inline constexpr Number WorldMgr_asked{0x7d1, 0x7d1, 0x7d1, 0x7c5}, WorldMgr_askedByScene{0x7d6, 0x7d6, 0x7d6, 0x7ca};
inline constexpr uint32_t WorldMgr_parts = 0x5c8, WorldMgr_weather = 3 * 8;      // its parts, an array of pointers; world::WeatherMgr is one of them
inline constexpr uint32_t WeatherMgr_now = 0x28;           // one byte
// ui::MapAppDataMgr: one byte, whether the map is there; the stamps, a count and an array; the next free one or null
inline constexpr uint32_t MapData_ready = 0x28;
inline constexpr Number MapData_stampCount{0x610, 0x610, 0x610, 0x4c8}, MapData_stamps{0x618, 0x618, 0x618, 0x4d0};
inline constexpr Number MapData_freeStamp{0x650, 0x650, 0x650, 0x508};
inline constexpr uint32_t Stamp_flags = 0x3c, Stamp_isUsed = 0x10;
inline constexpr uint32_t UiSoundMgr_player = 0x40, SoundPlayer_user = 0x20;

}  // namespace game
