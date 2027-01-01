#pragma once
// Where things are inside the game's objects on the Wii U. Pointers take 4 bytes there, so nearly every place differs from the Switch's.
// kAbsent: not looked for yet.
#include "number.hpp"

namespace game {

// How a version is built
inline constexpr Number kSlotsAreDirect{kAbsent};         // slot_GraphicsNvn, _InfoData, ..Vtable are the thing itself: base::Slot()
inline constexpr Number kManyPadStates{kAbsent};                      // GetNpadStates(states, count, id), else GetNpadState(state, id)
inline constexpr Number kOtherArguments{kAbsent};         // SceneMgr_getMapPosition and UI_openDungeonTitleOrMessage take other ones

inline constexpr uint32_t Actor_name = kAbsent;               // const char*
inline constexpr uint32_t Actor_hash = kAbsent;              // which object of the map it is
inline constexpr uint32_t Actor_matrix = kAbsent;            // 3 rows of 4 floats; the place is their last column
inline constexpr uint32_t Actor_asList = kAbsent;            // its animations; null if it has none
inline constexpr uint32_t BaseProc_state = kAbsent;           // one byte, see kStateCalc
inline constexpr uint32_t BaseProcLinkData_id = kAbsent, BaseProcLinkData_proc = kAbsent, BaseProcLinkData_count = kAbsent;
inline constexpr uint32_t BaseProcUnit_status = kAbsent;       // 2: the actor is there and waits to be released. 3, 5: it failed
inline constexpr uint32_t BaseProcUnit_wrong = kAbsent;       // 1: it failed, too
inline constexpr uint8_t kStateCalc = 1, kStateGoing = 3;  // 0 being made, 1 running, 2 asleep, 3 being deleted
inline constexpr int kUnitReady = 2;
inline constexpr int kParamMatrix = 7;                     // InstParamPack: the kind of a 3 x 4 matrix
inline constexpr uint32_t ActorHeaps_heap = kAbsent;
inline constexpr uint32_t CameraMgr_current = kAbsent, CameraMgr_cameras = kAbsent, CameraMgr_projection = kAbsent; // which of the two is drawn with, -1 none
inline constexpr uint32_t Camera_view = kAbsent;               // 3 rows of 4 floats; it looks along -z
inline constexpr uint32_t Projection_matrix = kAbsent;         // 4 rows of 4 floats

// Drawing: sead::GameFrameworkNx, sead::GraphicsNvn, its display buffer
inline constexpr Number Framework_commands{kAbsent};
inline constexpr uint32_t Graphics_device = kAbsent, Graphics_display = kAbsent, Graphics_texturePool = kAbsent, Graphics_samplerPool = kAbsent;
inline constexpr uint32_t Display_size = kAbsent;              // 2 floats
inline constexpr Number Display_index{kAbsent}, Display_textures{kAbsent}, Display_count{kAbsent};

// The start
inline constexpr Number Framework_showsPictures{kAbsent};   // one byte. 1: yes, from the next frame on; 2: no
inline constexpr Number Framework_done{kAbsent};            // bits; bit 3: the launch picture was taken away
inline constexpr uint32_t RootTask_state = kAbsent;          // one byte
inline constexpr uint8_t kRootTaskLoaded = 4;              // all is loaded that the game needs before the title

// The flags of a save, in the versions without functions for one by name
inline constexpr uint32_t GdtManager_sets = kAbsent;
inline constexpr Number GdtManager_how{kAbsent};      // 3 bytes, yes or no: checks permissions, writes to both sets, writes once only
inline constexpr uint32_t GdtManager_busy = kAbsent;          // counted from GdtManager_how: one byte; bit 2: flags can't be written now

// A second Link (link_twin.cpp)
inline constexpr uint32_t Actor_model = kAbsent;
inline constexpr uint32_t Actor_flags = kAbsent;
inline constexpr uint32_t Actor_onlyInMenu = kAbsent;        // of the flags: it only moves and shows while the inventory is open
inline constexpr uint32_t Actor_params = kAbsent;            // its general parameters are at +0xa8 of that
inline constexpr uint32_t Actor_scale = kAbsent;             // 3 floats
inline constexpr uint32_t Actor_isGoing = kAbsent;           // int, 0: it isn't
inline constexpr uint32_t Actor_opacity = kAbsent, Actor_fade = kAbsent, Actor_noFade = kAbsent, Actor_shown = kAbsent;       // 2 floats, 2 bytes
inline constexpr Number Actor_getWeapons{kAbsent};          // this and those down to letGo: places in the table of functions
inline constexpr Number Actor_getArmors{kAbsent};
inline constexpr Number Actor_afterPose{kAbsent};           // may change the pose after the animation; does nothing by itself
inline constexpr Number Actor_controlBones{kAbsent};
inline constexpr Number CombatActor_equipWeapon{kAbsent};
inline constexpr Number Weapon_getHolder{kAbsent};
inline constexpr Number Weapon_letGo{kAbsent};
inline constexpr uint32_t Actor_tableSize = 0x700;         // more than any we copy has
inline constexpr uint32_t ModelUnit_getBoneCount = kAbsent, ModelUnit_setBone = kAbsent, ModelUnit_getBone = kAbsent;      // in the table of a model's unit
inline constexpr uint32_t Model_units = kAbsent;
inline constexpr uint32_t Weapon_ownScale = kAbsent;         // 3 floats
inline constexpr uint32_t ArmorBase_dye = kAbsent;           // int, -1 none
inline constexpr uint32_t PlayerArmors_size = 0x170, PlayerArmors_links = kAbsent, PlayerArmors_handles = kAbsent, PlayerArmors_wearer = kAbsent;
inline constexpr uint32_t WeaponSlots_link = kAbsent, WeaponSlots_putAway = kAbsent, WeaponSlots_stride = kAbsent;
inline constexpr uint32_t OnUiActorMgr_link = kAbsent;        // the Link in the menu

// Chests
inline constexpr uint32_t TreasureBox_actor = kAbsent, TreasureBox_item = kAbsent;       // the AI: whose, and a SafeString* with what is in it
inline constexpr uint32_t TreasureBox_touched = kAbsent;      // one byte: Link opens it, what is in it is handed over next
inline constexpr uint32_t TreasureBox_body = kAbsent, ChestBody_open = kAbsent;         // null or what one can bump into; one byte of that
inline constexpr uint32_t Actor_asCtrl = kAbsent;            // plays the animations of a thing; null if it has none
inline constexpr uint32_t Actor_mapObject = kAbsent, MapObject_flag = kAbsent;         // null if it isn't from the map; the handle of its flag, -1 none

// Actors, enemies and fights
inline constexpr uint32_t ActorSystem_list = kAbsent, ActorSystem_nodeAt = kAbsent;   // a sead list of all that are awake; where in an actor its node is
inline constexpr uint32_t Weapon_power = kAbsent;            // act::WeaponModifierInfo: u32 which (bit 0: attack), u32 how much
inline constexpr uint32_t Ai_actor = kAbsent;                  // of any AI
inline constexpr uint32_t ASList_targets = kAbsent, ASList_target = kAbsent;            // a count and an array
inline constexpr uint32_t ASTarget_slots = kAbsent, ASTarget_slot = kAbsent;            // likewise
inline constexpr uint32_t ASSlot_name = kAbsent, ASSlot_plays = kAbsent; // where the animation's name is, a SafeString 8 further on; null: none plays
inline constexpr uint32_t BaseProc_flags = kAbsent, Actor_isLeaving = kAbsent;         // bit 0: to be deleted; one byte
inline constexpr Number Player_spin{kAbsent};                   // one byte; bit 7: a spin attack
// act::InfoData, the table of all actors: how many, their names' CRC-32 in order, the file, and where in it each one's values are
inline constexpr uint32_t InfoData_count = kAbsent, InfoData_hashes = kAbsent, InfoData_file = kAbsent, InfoData_places = kAbsent;
// ui::PauseMenuDataMgr: a sead list of what Link has. PouchItem_there: one byte, whether it is in the inventory
inline constexpr uint32_t Pouch_lock = kAbsent, Pouch_list = kAbsent, Pouch_nodeAt = kAbsent, PouchItem_there = kAbsent, PouchItem_name = kAbsent;
inline constexpr uint32_t CriticalSection_mutex = kAbsent;    // sead::CriticalSection: its nn::os::MutexType
inline constexpr Number Player_flurryAsked{kAbsent};    // one byte
inline constexpr uint32_t Params_objects = kAbsent, ParamObjects_count = kAbsent, ParamObjects_list = kAbsent;
inline constexpr uint32_t ParamWeapon = kAbsent, ParamWeapon_linkScale = kAbsent;
// places in the table of functions
inline constexpr uint32_t Actor_getLife = kAbsent, Actor_kill = kAbsent;
inline constexpr Number Actor_getDamageMgr{kAbsent};
inline constexpr Number Player_isAttackActive{kAbsent}, Player_isGuard{kAbsent};
inline constexpr uint32_t DamageMgr_addDamage = kAbsent;
// Whether Mipha's Grace, or a fairy he carries, brings him back.
inline constexpr Number Player_hasGrace{kAbsent}, Player_hasFairy{kAbsent};

// gdt::TriggerParam: how many yes-or-no flags and whole numbers there are, and where, each list in the order of their hashes. Flag_: in its table
inline constexpr uint32_t TriggerParam_bools = kAbsent, TriggerParam_boolList = kAbsent, TriggerParam_numbers = kAbsent, TriggerParam_numberList = kAbsent;
inline constexpr uint32_t Flag_getHash = kAbsent, Flag_getValue = kAbsent;

// Cutscenes and what people say
inline constexpr uint32_t EventPlayer_event = kAbsent, EventPlayer_skipState = kAbsent;  // 0: can't be skipped, 1 and 4: can be, 2: the game asks, 3: skipped
inline constexpr uint32_t Event_flags = kAbsent, Event_skippedBit = kAbsent;             // 64 bits
inline constexpr uint32_t LetterAnimControl_types = kAbsent, LetterAnimControl_flush = kAbsent;        // bytes. flush 2: the whole page at once
inline constexpr uint8_t kFlushAll = 2;
inline constexpr Number MessageDialog_choices{kAbsent}, MessageDialog_state{kAbsent};
inline constexpr uint32_t DialogChoices_count = kAbsent;      // one byte of what MessageDialog_choices leads to
inline constexpr uint32_t kDialogWaits = 2;                // of the states: the page is there, and A goes on
inline constexpr uint32_t DialogResult_answer = kAbsent;      // which choice was taken in the last box that closed, -1: none
// evt::Manager. _running: a byte, not for all kinds of events. _state, bit 8: the last one didn't start.
// EventMetadata_part: of 1.6.0, an object of its own to be deleted
inline constexpr uint32_t EventMgr_running = kAbsent, EventMetadata_part = kAbsent;
inline constexpr Number EventMgr_state{kAbsent};
// eui::ScreenMgr, and the number of the screen with what a monk says
inline constexpr uint32_t ScreenMgr_count = kAbsent, ScreenMgr_screens = kAbsent;
inline constexpr Number kScreenDungeonMessage{kAbsent};
inline constexpr Number DungeonMessage_state{kAbsent};
inline constexpr uint32_t kDungeonMessageSilent = 3;

// An event flow file (BFEVFL) that is ready for use: all places in it are addresses
inline constexpr uint32_t FlowFile_count = kAbsent, FlowFile_list = kAbsent;
inline constexpr uint32_t Flowchart_eventCount = kAbsent, Flowchart_name = kAbsent, Flowchart_events = kAbsent;
inline constexpr uint32_t Event_size = kAbsent, Event_type = kAbsent, Event_next = kAbsent, Event_params = kAbsent,
                          Event_cases = kAbsent;           // _next: of a switch how many

// Link's own numbers, the clock, the map, sounds
inline constexpr Number Player_gliding{kAbsent};               // act::PlayerBase, what isParagliderOut() reads: one byte
inline constexpr uint8_t kGliding = 0x80;
inline constexpr uint32_t PlayerInfo_maxLife = kAbsent;       // float, in quarters of a heart
// world::TimeMgr: the time of day, 360 to a day; and the next one, which it takes over by itself, less than 0: none
inline constexpr uint32_t TimeMgr_time = kAbsent;
inline constexpr Number TimeMgr_next{kAbsent};
inline constexpr Number TimeMgr_isFree{kAbsent};              // one byte. 0: the story lets it get no later than 11 o'clock yet
inline constexpr Number TimeMgr_runs{kAbsent};                // one byte. 0: it stands still, as in a talk or a cutscene
// world::Manager: the climate Link is in; a weather asked for instead of the usual one, for how many frames, and one byte: a cutscene has asked for it
inline constexpr uint32_t WorldMgr_climate = kAbsent, WorldMgr_askedFrames = kAbsent;
inline constexpr Number WorldMgr_asked{kAbsent}, WorldMgr_askedByScene{kAbsent};
inline constexpr uint32_t WorldMgr_parts = kAbsent, WorldMgr_weather = kAbsent;      // its parts, an array of pointers; world::WeatherMgr is one of them
inline constexpr uint32_t WeatherMgr_now = kAbsent;           // one byte
// ui::MapAppDataMgr: one byte, whether the map is there; the stamps, a count and an array; the next free one or null
inline constexpr uint32_t MapData_ready = kAbsent;
inline constexpr Number MapData_stampCount{kAbsent}, MapData_stamps{kAbsent};
inline constexpr Number MapData_freeStamp{kAbsent};
inline constexpr uint32_t Stamp_flags = kAbsent, Stamp_isUsed = kAbsent;
inline constexpr uint32_t UiSoundMgr_player = kAbsent, SoundPlayer_user = kAbsent;

}  // namespace game
