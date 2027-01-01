#pragma once
// Where things are in `main` of the game, counted from its start: base::At(game::...). The columns: number.hpp.
// The names are those of the game's functions as far as they are known.
#include "number.hpp"

namespace game {

inline constexpr Number Builder_Build{0x00a3c70, 0x00a2390, 0x21255a0, 0x0b9b264};
inline constexpr Number ResEventFlowFile_ResCast{0x00a57a0, 0x00a3ec0, 0x2126e80, 0x0b9c418};
inline constexpr Number ResEventFlowFile_Unrelocate{0x00a57e0, 0x00a3f00, 0x2126ec0, 0x0b9c458};
inline constexpr Number ChangeScene_enter{0x0616cf4, 0x05037c4, 0x0168940, 0x009eac4};
inline constexpr Number ChangeSceneBase_initWarpEventFlow{0x06171f0, 0x0503cc0, 0x0168c60, 0x009f0ec};
inline constexpr Number takeArmorOff{0x0766990, 0x0653460, kAbsent, kAbsent}; // take armor off (Undress)
inline constexpr Number Weapon_prepareInit{0x07a7924, 0x06943f4, 0x048e260, 0x029dd58};
inline constexpr Number CookPotRoot_handleMessage{0x081af24, 0x0707a14, 0x0563bf0, 0x030c158};
inline constexpr Number HiddenKorokRoot_callHiddenKorokFoundDemo{0x08f682c, 0x07e331c, 0x0724d10, 0x03dfde0};
inline constexpr Number TreasureBox_loadParams{0x0a9d7a4, 0x098a294, 0x0a7a0a0, 0x054a3c8};
inline constexpr Number DropData_init{0x0b91134, 0x0a7dc24, 0x0ca2460, 0x064fa34};
inline constexpr Number startGetItemEvent{0x0be1db0, 0x0ace8a0, kAbsent, kAbsent}; // start the get-item event for an item actor
inline constexpr Number act_giveItem{0x0be1630, 0x0ace120, kAbsent, 0x06a4308}; // act::setItemDataToPouch(name, modifier): what events hand over
inline constexpr Number act_giveItemToo{kAbsent, kAbsent, 0x0d1ef20, kAbsent}; // (0, 0, name): the same without an extra power
inline constexpr Number act_triggerGetAnotherItemDemo{0x0be1e30, 0x0ace920, 0x0d21ff0, 0x06a4ef4};
inline constexpr Number act_triggerGetItemDemo{0x0be1ee0, 0x0ace9d0, 0x0d22180, 0x06a4fb0};
inline constexpr Number changeSceneImpl{0x0c4d468, 0x0b39d58, 0x0e28ef0, 0x071beac};
inline constexpr Number changeSceneForCDungeonToMainField{0x0c4e394, 0x0b3ac84, 0x0e2a540, 0x071d9d4};
inline constexpr Number PlayerPullSword_calc{0x0c88eac, 0x0b7579c, 0x0eaaf10, 0x0764ec8};
inline constexpr Number PlayerNormal_whistle{0x0cb1208, 0x0b9daf8, 0x0efd560, 0x0794154}; // act::PlayerNormal::x_6e (whistle)
inline constexpr Number PlayerInfo_setMaxHeartValue{0x0cc70e4, 0x0bb3c04, kAbsent, 0x07aeb14};
inline constexpr Number PlayerInfo_setLifeForPlayerActor{0x0cc7150, 0x0bb3c70, kAbsent, 0x07aeb80};
inline constexpr Number PlayerInfo_getLifeFromPlayerActor{0x0cc7184, 0x0bb3ca4, kAbsent, 0x07aebb4};
inline constexpr Number Player_checkStartFlurryRush{0x0cd4774, 0x0bc1294, kAbsent, 0x07bebc4};
inline constexpr Number Player_setMtx{0x0cd6014, 0x0bc2b34, 0x0f453d0, 0x07c0cec};
inline constexpr Number Player_updateDoCommandFromAttentionType{0x0cd82d8, 0x0bc4df8, 0x0f56f10, 0x07c446c};
inline constexpr Number Player_canStartClimb{0x0cd9244, 0x0bc5d64, 0x0f5a0d0, 0x07c5c78};
inline constexpr Number Player_canStartBowSlowTime{0x0cda080, 0x0bc6ba0, 0x0f5a810, 0x07c6ad4};
inline constexpr Number Player_updateMtxFromPhysics{0x0cdd7bc, 0x0bca2dc, 0x0f45390, 0x07cbd9c};
inline constexpr Number Player_updateGroundContactState{0x0ce5240, 0x0bd1d60, 0x0f68fd0, 0x07d7a14};
inline constexpr Number Player_isShieldEquippedImpl{0x0cec33c, 0x0bd8e5c, 0x0f75360, 0x07e0460};
inline constexpr Number Player_drawShield{0x0ced2c0, 0x0bd9de0, 0x0f77560, 0x07e20b0};
inline constexpr Number SceneMgr_getMapPosition{0x0cf5dac, 0x0be2b0c, 0x0f86a30, 0x07ede34};
inline constexpr Number EventPlayer_handleEventSkip{0x0d0a244, 0x0bf6fb4, 0x0f9fdb0, 0x080564c};
inline constexpr Number isPlayerActionButtonHold{0x0d16f0c, 0x0c03c7c, kAbsent, 0x0812fbc};
inline constexpr Number isPlayerActionButtonTrig{0x0d16f74, 0x0c03ce4, kAbsent, 0x0813030};
inline constexpr Number isWarpProhibited{0x0d394c0, 0x0c26220, 0x104ca50, 0x0841fbc};
inline constexpr Number PlayerDamageMgr_applyDamage{0x0cc4c3c, 0x0bb175c, 0x0f1c180, 0x07abec8}; // (manager, int* life): takes off what the blows of a frame do
inline constexpr Number setS32ByKey{0x0d39ae0, 0x0c26840, kAbsent, 0x0842be4};
inline constexpr Number setBoolByKey{0x0d39ba0, 0x0c26900, kAbsent, 0x0842cfc};
inline constexpr Number TriggerParam_getBool{0x11375ec, 0x102385c, 0x163a2b0, 0x0c62898}; // gdt::TriggerParam: (set, bool* out, name, checked)
inline constexpr Number TriggerParam_setBool{kAbsent, kAbsent, 0x163f8a0, kAbsent}; // gdt::TriggerParam: (set, bool, name, checked, bool)
inline constexpr Number OnUiActorMgr_playUseItemAnim{0x0d4279c, 0x0c2f4fc, 0x1054040, 0x084ae8c};
inline constexpr Number SaveSystem_getSlotInfoByRecency{0x0d4ecc0, 0x0c3ba20, 0x1063d60, 0x08573cc};
inline constexpr Number ShopList_fill{0x0d51008, 0x0c3dd3c, 0x106c100, 0x08590f0}; // makes a shop's list from its .bshop
inline constexpr Number ShopList_saveStock{0x0d51ae4, 0x0c3e818, 0x106da70, 0x0859a00}; // writes what is left in the save
inline constexpr Number MapAppDataMgr_placeIconByTypeAtPos{0x0d8b6b8, 0x0c783e8, 0x10b0340, 0x089ee1c};
inline constexpr Number pouchTypeOfItem{0x0d91414, 0x0c7e144, 0x10b8080, 0x08a6f14}; // pouch item type of an item name
inline constexpr Number PauseMenuDataMgr_cannotGetItem{0x0d91198, 0x0c7dec8, 0x10bc650, 0x08a68f4};
inline constexpr Number PauseMenuDataMgr_hasItem{0x0d940e8, 0x0c80e18, 0x10bfd00, 0x08aaab0};
inline constexpr Number PauseMenuDataMgr_checkAddOrRemoveItem{0x0d94c40, 0x0c81970, 0x10c0880, 0x08ab7dc};
// (manager, name, value, bonus): everything he picks up, buys or is given goes through it, and meals through the second. Not what a save brings.
inline constexpr Number PauseMenuDataMgr_itemGet{0x0d921bc, 0x0c7eeec, 0x10bd760, 0x08a821c};
// (manager, name, type, lists, value, worn, bonus, loading): puts it into the inventory. The last one is true only for what a save brings.
inline constexpr Number PauseMenuDataMgr_addToPouch{0x0d92488, 0x0c7f1b8, 0x10b8930, 0x08a84c0};
inline constexpr Number PauseMenuDataMgr_cookItemGet{0x0d92e3c, 0x0c7fb6c, 0x10be740, 0x08a9268};
inline constexpr Number PauseMenuDataMgr_getEquippedItem{0x0d9942c, 0x0c8615c, 0x10c52a0, 0x08b2228};
inline constexpr Number ScreenGameOver_onOpenStart{0x0e124a8, 0x0cff1d8, 0x1172100, 0x0930294};
inline constexpr Number ScreenPauseMenu_useInventoryItemAndApplyEffect{0x0e3ed1c, 0x0d2b9cc, 0x11bdb70, 0x095bcc4};
inline constexpr Number ScreenPauseMenu_equipOrUnequipSelectedPouchItem{0x0e3f378, 0x0d2c028, 0x11bfad0, 0x095c384};
inline constexpr Number ScreenSystemWindow00_updateInventoryItemCommandButtonsByItemType{0x0e57c68, 0x0d448b8, 0x11f3650, 0x097629c};
inline constexpr Number ScreenSystemWindow00_updateInventoryUnequippedItemCommandButtons{0x0e57d90, 0x0d449e0, 0x11f4a90, 0x09763c4};
inline constexpr Number ScreenSystemWindow00_onButtonDownEnd{0x0e59948, 0x0d46598, 0x11f2180, 0x0978054};
inline constexpr Number ScreenSystemWindow01_setSaveSlotInfoPanes{0x0e5d3d8, 0x0d4a010, 0x11fb670, 0x097b92c};
inline constexpr Number ScreenSystemWindow01_setSaveSlotButtonInfoPanes{0x0e5d760, 0x0d4a398, 0x11fabe0, 0x097bca0};
inline constexpr Number ScreenTitle_newGameCancelled{0x0e5e7c0, 0x0d4b3f0, kAbsent, kAbsent}; // title screen: New Game was cancelled
inline constexpr Number ScreenTitle_onUpdate{0x0e5f070, 0x0d4bca0, 0x11fcd10, 0x097ce9c};
inline constexpr Number resetSaveSystemForNewGame{0x0e5f8bc, 0x0d4c4ec, 0x11fe890, 0x097d350};
inline constexpr Number Manager_calcFrame{0x0e666ec, 0x0d5331c, 0x12125b0, 0x0988108};
inline constexpr Number getCounterPrice{0x0e77cd0, 0x0d64670, kAbsent, 0x0998e58}; // price of an object that is for sale
inline constexpr Number getGameOverScreenResult{0x0e7b280, 0x0d67c20, kAbsent, 0x099d4b4};
inline constexpr Number formatDate{0x0e80ea0, 0x0d6d840, 0x123c290, 0x09a4544};
inline constexpr Number increasePouchNumImpl{0x0e81250, 0x0d6dbf0, 0x123c4a0, 0x09a4990};
inline constexpr Number startWarpDemo{0x0e81a30, 0x0d6e3d0, 0x123c990, 0x09a52dc};
inline constexpr Number makeItemIconPath{0x0e85a90, 0x0d72410, 0x123f540, 0x09a9d94};
inline constexpr Number makePouchItemIconPath{0x0e85d00, 0x0d72680, 0x123f830, 0x09aa05c};
inline constexpr Number ByamlIter_tryGetStringByKey{0x0e8b538, 0x0d77eb8, kAbsent, 0x09b188c};
inline constexpr Number GameFrameworkNx_procDraw{0x0e944a8, 0x0d80e28, 0x124eb00, 0x09fcf84};
inline constexpr Number emitUiSound{0x0f4405c, 0x0e30a0c, 0x1346000, 0x0ac2c10}; // emit a UI sound by name
inline constexpr Number LetterAnimControl_Update{0x0f55158, 0x0e41b00, 0x134b100, 0x0add948};
inline constexpr Number MessageMgr_getMessageSet{0x0f691e0, 0x0e55890, 0x1368980, 0x0ae8de4};
inline constexpr Number MessageMgr_getLayoutMessageSet{0x0f692d4, 0x0e55984, 0x1368a70, 0x0ae8f04};
inline constexpr Number MessageSet_findMessage{0x0f6a04c, 0x0e566fc, kAbsent, 0x0ae95d4};
inline constexpr Number TextSearcher_SearchText{0x0f6c25c, 0x0e586a8, 0x136a6b0, 0x0aeb454};
inline constexpr Number getItemBuyingPrice{0x108d040, 0x0f792b0, kAbsent, 0x0bbc4f0};
inline constexpr Number getMonsterShopBuyMamo{0x108d4e4, 0x0f79754, kAbsent, 0x0bbc994};
inline constexpr Number InfoData_getActorIter{0x108dc0c, 0x0f79e7c, kAbsent, 0x0bbd1e0};
inline constexpr Number InfoData_getIntByKey{0x108e214, 0x0f7a484, kAbsent, 0x0bbd9dc};
inline constexpr Number InfoData_hasTag{0x108e8bc, 0x0f7ab2c, kAbsent, 0x0bbe274}; // act::InfoData::hasTag(name, tag)
inline constexpr Number InfoData_getInt{0x108ef5c, 0x0f7b1cc, kAbsent, 0x0bbecf0};
inline constexpr Number PreActor_getUnitConfigName{0x10a4c78, 0x0f90ee8, kAbsent, 0x0bd9708};
inline constexpr Number RootAi_getMapUnitParam_string{0x10c9b1c, 0x0fb5d8c, kAbsent, 0x0bf4894}; // ai::RootAi::getMapUnitParam<SafeString>
inline constexpr Number RootAi_getMapUnitParam_int{0x10c9bb8, 0x0fb5e28, kAbsent, 0x0bf4930}; // ai::RootAi::getMapUnitParam<int>
inline constexpr Number RootAi_getMapUnitParam_bool{0x10c9c9c, 0x0fb5f0c, kAbsent, 0x0bf4a20}; // ai::RootAi::getMapUnitParam<bool>
inline constexpr Number DemoInfo_isForbidSkip{0x110574c, 0x0ff19bc, kAbsent, 0x0c2c0e8};
inline constexpr Number SaveMgr_openSaveFile{0x1152edc, 0x103f14c, 0x165de30, 0x0c895a4};
inline constexpr Number WeaponRootAI_enter{0x116a2f4, 0x1056564, 0x167bf90, 0x0ca2b5c};
inline constexpr Number act_getArmorDefenceAddLevelForActor{0x1173f9c, 0x106020c, kAbsent, 0x0caff98};
inline constexpr Number LevelSensor_scaleActor{0x1186770, 0x10729e0, 0x16a7c80, 0x0cc6250};
inline constexpr Number HorseRideInfo_rideActorByLink{0x11b74b0, 0x10a3720, 0x16fc080, 0x0cfeca8};
inline constexpr Number StageInfo_getCurrentMapName{0x12082f8, 0x10f4568, kAbsent, 0x0d595c0};
inline constexpr Number StageInfo_getCurrentMapType{0x1208304, 0x10f4574, kAbsent, 0x0d595cc};
inline constexpr Number MubinIter_tryGetParamUIntByKey{0x128d5b8, 0x11797b8, 0x1866230, 0x0dc33e4};
inline constexpr Number UiSoundMgr_playSound{0x13949c0, 0x1280ae0, kAbsent, 0x0ed9888};
inline constexpr Number UI_openDungeonTitleOrMessage{0x13e9ff4, 0x12d5eb4, 0x1a32b40, 0x0f22d8c};
inline constexpr Number ScreenMessageDialog_onUpdate{0x13f4584, 0x12e0430, 0x1a409c0, 0x0f2ed5c};
inline constexpr Number ActorParamMgr_allocParam{0x14c3440, 0x13af2e0, 0x1b88ed0, 0x0fe7f4c};
inline constexpr Number ActorParamMgr_requestLoadActorPack{0x14c3814, 0x13af6b4, 0x1b93c60, 0x0fe86b0};
// act::Actor::emitDeadUpLifeZeroAndSetRevival: for some of what is picked up; an apple goes by the next one
inline constexpr Number Actor_emitTakenAndGone{0x1530284, 0x141c0e4, kAbsent, 0x1058870};
inline constexpr Number Actor_deleteKilled{0x1526bd0, 0x1412a30, 0x1c0b540, 0x104e218}; // deletes one that has died, broken or been picked up
inline constexpr Number Actor_deleteWithoutDrops{0x1524598, 0x14103f8, kAbsent, 0x104b5b8}; // (actor, type): 1 and 2 without smoke
inline constexpr Number createDrops{0x108b47c, 0x0f776ec, 0x153d8c0, 0x0bba6d8}; // (manager, actor, bool): what an actor leaves behind
inline constexpr Number RootAi_calc{0x10c8814, 0x0fb4a84, 0x1596100, 0x0bf30dc};
inline constexpr Number ASSlot_getASName{0x14bb0bc, 0x13a6f5c, kAbsent, 0x0fdfc84};
inline constexpr Number PlayerBase_isSpinAttackActive{0x0cc2880, 0x0baf3a0, kAbsent, 0x07a8f3c}; // (ActorLinkConstDataAccess)
inline constexpr Number InfoData_getAttackPower{0x108cbb8, 0x0f78e28, kAbsent, 0x0bbc068}; // act::getAttackPower(InfoData, name)
inline constexpr Number InfoData_getArmorDefence{0x108ce6c, 0x0f790dc, kAbsent, 0x0bbc31c}; // act::getArmorDefenceAddLevel(InfoData, name)
inline constexpr Number var_ActorSystem{0x1e39700, 0x1cd7e80, 0x2cc4770, 0x22de298};
inline constexpr Number Actor_setMtx{0x15337ac, 0x141f60c, 0x1c13730, 0x105c350};

inline constexpr Number EventMgr_start{0x110d500, 0x0ff9770, kAbsent, 0x0c35bf8}; // evt::Manager: starts the event of a Metadata, for an actor or none
inline constexpr Number EventMetadata_construct{0x1112508, 0x0ffe778, kAbsent, 0x0c387f8}; // evt::Metadata::Metadata()
inline constexpr Number EventMetadata_setNames{0x1112794, 0x0ffea04, kAbsent, 0x0c38ba0}; // evt::Metadata: event flow, entry point, a third name
inline constexpr Number EventMetadata_destruct{0x11128b4, 0x0ffeb24, kAbsent, 0x0c38d90}; // evt::Metadata::~Metadata()
inline constexpr Number TriggerParam_findS32{0x1137010, 0x1023280, kAbsent, kAbsent}; // place of a number in a gdt::TriggerParam, by name
inline constexpr Number countGoodsForSale{0x1210890, 0x10fcb00, 0x177fdb0, 0x0d63820}; // how many of a thing are linked to the seller
inline constexpr Number ASList_setASByName{0x149f9f8, 0x138b898, 0x1b46ed0, 0x0fd9bfc}; // as::ASList: starts an animation by name
// ksys::checkPreInitializeResourcesStillLoading: asked once a frame while starting
inline constexpr Number PreInitialize_stillLoading{0x127d440, 0x1169640, kAbsent, 0x0db9af4};
inline constexpr Number RootTask_calc{kAbsent, kAbsent, 0x0e3a2f0, kAbsent}; // the task that starts the game; the question above is a part of it
inline constexpr Number BaseProc_deleteLater{0x1514bac, 0x1400a0c, 0x1bf8be0, 0x103bc3c}; // act::BaseProc::deleteLater(reason)
inline constexpr Number BaseProcHandle_deleteProc{0x1516908, 0x1402768, kAbsent, 0x103d99c};
// act::BaseProcUnit::deleteProc(handle's unit, handle): what the one above calls
inline constexpr Number BaseProcUnit_deleteProc{kAbsent, kAbsent, 0x1bf9ac0, kAbsent};
inline constexpr Number BaseProcHandle_releaseAndWake{0x1516b74, 0x14029d4, 0x1bf9d90, 0x103dbe8}; // act::BaseProcHandle::releaseAndWakeProc
inline constexpr Number BaseProcLink_acquire{0x1517e60, 0x1403cc0, 0x1bfadb0, 0x103e8e8}; // act::BaseProcLink::acquire(proc, bool)
inline constexpr Number BaseProcMgr_calc{0x15195f0, 0x1405450, 0x1bfcc10, 0x1040518}; // act::BaseProcMgr::calc: once a frame, before the actors
inline constexpr Number ActorCreator_requestCreateActor{0x1535b10, 0x1421970, 0x1c27a30, 0x105e400};

// A second Link: his clothes, his weapons, his bones
inline constexpr Number PlayerArmors_ctor{0x1174bdc, 0x1060e4c, 0x168fd50, 0x0cb13c8}; // game::PlayerArmors: what a Link wears; 0x170 bytes
// (armors, slot, const char* name, int dye, heap, bool notify)
inline constexpr Number PlayerArmors_requestCreateArmorActor{0x1175e0c, 0x106207c, 0x1692900, 0x0cb28c8};
inline constexpr Number PlayerArmors_updatePendingArmorCreation{0x11750c8, 0x1061338, 0x1690d20, 0x0cb181c}; // every frame: puts on what is ready
inline constexpr Number ArmorBase_getWearer{0x1173368, 0x105f5d8, 0x168e1b0, 0x0caeec8};
// takes clothes of a PauseMenuPlayer out of the world
inline constexpr Number ArmorBase_bindModelToPauseMenuSceneIfNeeded{0x1173550, 0x105f7c0, 0x168e580, 0x0caf024};
inline constexpr Number PauseMenuPlayer_freeResources{0x0b9d6b4, 0x0a8a1a4, 0x0cb68c0, 0x065e7d4}; // (actor, heap): also forgets the Link of the inventory
inline constexpr Number Weapon_updateScaleForHolder{0x07a9e18, 0x06968e8, kAbsent, 0x02a07c4}; // act::Weapon: every frame, by who holds it
inline constexpr Number Weapon_calc{kAbsent, kAbsent, 0x048fb80, kAbsent}; // act::Weapon::calc_: the function above is a part of it

// Chests
inline constexpr Number Actor_setRevivalFlagForUsed{0x15306b4, 0x141c514, kAbsent, 0x1058cec}; // (actor, bool): a chest was opened, and more
inline constexpr Number setBoolByHandle{kAbsent, kAbsent, 0x039e150, kAbsent}; // (gdt::Manager, bool, handle): sets the flag of an object of the map
inline constexpr Number TreasureBox_enter{0x0a9ce7c, 0x098996c, 0x0a79670, 0x0549a78}; // ai::TreasureBox::enter_: closed or opened, by its flag
inline constexpr Number TreasureBox_calc{0x0a9d1bc, 0x0989cac, 0x0a7a410, 0x0549e38};
inline constexpr Number TreasureBox_changeToOpened{0x0a9d0c8, 0x0989bb8, kAbsent, kAbsent}; // (ai)
inline constexpr Number ASCtrl_play{kAbsent, kAbsent, 0x15a5dc0, 0x0bf8ec8}; // (part of an actor, name): plays an animation of a thing
inline constexpr Number Ai_changeChild{kAbsent, kAbsent, kAbsent, 0x10604dc}; // (ai, const char* name, params)
inline constexpr Number Ai_childByName{kAbsent, kAbsent, 0x1c29480, kAbsent}; // (ai, name) -> its number, 0xffff: none
inline constexpr Number Ai_changeChildTo{kAbsent, kAbsent, 0x1c29a00, kAbsent}; // (ai, number, params)

// Places a function is called from
// return address: caller of isShieldEquipped while picking up a shield
inline constexpr Number return_isShieldEquipped_pickUp{0x0cd8c9c, 0x0bc57bc, 0x0f58d70, 0x07c500c};
inline constexpr Number return_isShieldEquipped_second{0x0cded40, 0x0bcb860, 0x0f44514, 0x07cdf3c}; // return address: second such caller
inline constexpr Number return_ScreenMessageGet_onOpenStart{0x0e2a3d4, 0x0d170b4, kAbsent, 0x0946a44}; // return address inside ScreenMessageGet::onOpenStart

// In 1.6.0 these are a part of others. Taken: the actor is in x19, x20, x19, x20
inline constexpr Number place_taken1{kAbsent, kAbsent, 0x01d8a90, kAbsent};
inline constexpr Number place_taken2{kAbsent, kAbsent, 0x026e878, kAbsent};
inline constexpr Number place_taken3{kAbsent, kAbsent, 0x049b004, kAbsent};
inline constexpr Number place_taken4{kAbsent, kAbsent, 0x07157a8, kAbsent};
inline constexpr Number place_flurryAsked{kAbsent, kAbsent, 0x0f37de4, kAbsent}; // Link is in x19

// Pointers to the instances of the game's classes
inline constexpr Number var_ActorCreator{0x1e95430, 0x1d33bb0, 0x2d1fcc8, 0x232f788};
inline constexpr Number var_Framework{0x1e44c30, 0x1ce33b0, 0x2ccfb50, 0x22e8d88};
inline constexpr Number var_ActorHeaps{0x1e14cd8, 0x1cb3460, 0x2ca1b10, 0x22b3760}; // object with the heap for new actors at +0x28
inline constexpr Number var_CameraMgr{0x1e39d10, 0x1cd8490, 0x2cc4da0, 0x22de770};
inline constexpr Number text_CurrentMapType{0x1dae3a0, 0x1c4cd00, 0x2be1708, 0x22e4440}; // StageInfo: the SafeString with the map's type
inline constexpr Number text_CurrentMapName{0x1dae3d8, 0x1c4cd38, 0x2be1740, 0x22e4478}; // StageInfo: the SafeString with the map's name
inline constexpr Number var_PlayerInfo{0x1e13ed0, 0x1cb2658, 0x2ca1140, 0x22b2c10};
inline constexpr Number var_WorldMgr{0x1e57580, 0x1cf5d00, 0x2ce1e30, 0x22fd758}; // world::Manager instance pointer (weather, climate)
inline constexpr Number var_MapData{0x1e17ef8, 0x1cb6680, 0x2ca63b0, 0x22bb7c0}; // ui map data instance pointer (stamps)
inline constexpr Number var_PauseMenuDataMgr{0x1e18570, 0x1cb6cf8, 0x2ca6d50, 0x22bbe10};
inline constexpr Number var_ScreenMgr{0x1e374b8, 0x1cd5c38, 0x2cc2490, 0x22dc798};
inline constexpr Number var_DialogResult{0x1e56288, 0x1cf4a08, 0x2ce0ba8, 0x22fc310}; // what the box people talk in leaves behind for the event
inline constexpr Number var_EventMgr{0x1e3a638, 0x1cd8db8, 0x2cc56d8, 0x22def10};
inline constexpr Number var_GdtManager{0x1e3b188, 0x1cd9908, 0x2cc5fe8, 0x22df9e8};
inline constexpr Number var_UiSoundMgr{0x1e95920, 0x1d340a0, 0x2d20098, 0x232fbb0};
inline constexpr Number var_OnUiActorMgr{0x1e15fb8, 0x1cb4740, 0x2ca4a38, 0x22b6858}; // OnUiActorMgr instance pointer: the Link in the menu

// Places holding the address of such a pointer, of a function pointer, or of a table
inline constexpr Number slot_SafeStringVtable{0x1d66260, 0x1c05290, 0x2a6e6b0, 0x2264288}; // vtable for sead::SafeStringBase<char>
inline constexpr Number slot_InstParamPackVtable{0x1d664b0, 0x1c054e0, 0x2a70a48, 0x22645b8}; // vtable of act::InstParamPack
inline constexpr Number slot_InfoData{0x1d66570, 0x1c055a0, 0x2cc4490, 0x2264610};
inline constexpr Number slot_AocManager{0x1d6a2a0, 0x1c092d0, 0x2cc4a40, kAbsent}; // aoc::Manager instance (DLC version at +0xd8)
inline constexpr Number slot_GraphicsNvn{0x1d6c3c0, 0x1c0b3e8, 0x2cbf6e0, 0x227df98};
inline constexpr Number slot_nvnCommandBufferEndRecording{0x1d6d828, 0x1c0c850, 0x2c80bb8, 0x227ffd8};

// Where `main` keeps the addresses of functions it imports from the SDK
inline constexpr Number slot_GetEntryType{0x1d78430, 0x1c17430, 0x2c7f070, 0x2263948}; // _ZN2nn2fs12GetEntryTypeEPNS0_18DirectoryEntryTypeEPKc
inline constexpr Number slot_CreateFile{0x1d78438, 0x1c17438, 0x2c7f078, 0x2263950}; // _ZN2nn2fs10CreateFileEPKcl
inline constexpr Number slot_DeleteFile{0x1d78460, 0x1c17460, 0x2c7ef28, 0x2263978}; // _ZN2nn2fs10DeleteFileEPKc
inline constexpr Number slot_OpenDirectory{0x1d78480, 0x1c17480, 0x2c7f0b8, 0x2263998}; // _ZN2nn2fs13OpenDirectoryEPNS0_15DirectoryHandleEPKci
inline constexpr Number slot_CreateDirectory{0x1d78498, 0x1c17498, 0x2c7f0d0, 0x22639b0}; // _ZN2nn2fs15CreateDirectoryEPKc
inline constexpr Number slot_CommitSaveData{0x1d784a0, 0x1c174a0, 0x2c7ef30, 0x2263fb0}; // _ZN2nn2fs14CommitSaveDataEPKc
inline constexpr Number slot_OpenFile{0x1d78440, 0x1c17440, 0x2c7f080, 0x2263958}; // _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci
inline constexpr Number slot_GetNpadStates_handheld{0x1d78670, 0x1c17670, 0x2c7f1c8, 0x22638e0}; // _ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKj
inline constexpr Number slot_GetNpadStates_joyDual{0x1d78650, 0x1c17650, 0x2c7f1d0, 0x22638e8}; // _ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKj
inline constexpr Number slot_GetNpadStates_fullKey{0x1d78658, 0x1c17658, 0x2c7f1d8, 0x22638f0}; // _ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKj

// Mostly for the randomizer. src/botw uses some of them, too: search there and in the mods before one is taken out.
// "for x": stands in for x in a version that hasn't got it
inline constexpr Number PlacementRequest_get{0x0b0fd20, 0x09fc810, kAbsent, 0x05cc904}; // (no name; only AutoPlacementMgr::doSpawn calls it)
inline constexpr Number RootAi_getMapUnitParam_float{0x10c9c04, 0x0fb5e74, kAbsent, 0x0bf4980}; // ai::RootAi::getMapUnitParam<float>
inline constexpr Number PauseMenuDataMgr_unequipAll{kAbsent, kAbsent, kAbsent, 0x08a95fc}; // for takeArmorOff: of a kind of item
inline constexpr Number putOnDefaultArmor{kAbsent, kAbsent, 0x0b806f0, 0x05e5524}; // for takeArmorOff: Link's own skin
inline constexpr Number EventMetadata_setGetItem{kAbsent, kAbsent, kAbsent, 0x06a4560}; // for startGetItemEvent
inline constexpr Number SaveSystem_reset{kAbsent, kAbsent, kAbsent, 0x0855dcc}; // for the title's resetSaveSystemForNewGame
inline constexpr Number MessageSet_findMessageToo{kAbsent, kAbsent, kAbsent, 0x0ae954c}; // a second copy of findMessage, with one caller of its own
inline constexpr Number var_ArmorOwner{kAbsent, kAbsent, 0x2c9a458, 0x22ab2b8}; // for takeArmorOff: what putOnDefaultArmor belongs to
inline constexpr Number EventMetadata_constructNamed{kAbsent, kAbsent, 0x15f60d0, kAbsent}; // for construct, setNames and destruct: (meta, flow, entry, "")
inline constexpr Number EventMgr_startEvent{kAbsent, kAbsent, 0x15e59e0, kAbsent}; // for EventMgr_start: evt::Manager's own, (args, result)
inline constexpr Number TriggerParam_getS32{0x1137684, 0x10238f4, 0x163a590, 0x0c62bb0};
inline constexpr Number TriggerParam_setS32{kAbsent, kAbsent, 0x163f9c0, kAbsent};
inline constexpr Number MapUnitParams_read{kAbsent, kAbsent, 0x1527360, kAbsent}; // for RootAi_getMapUnitParam_*: all of them, once
inline constexpr Number MessageSet_textSize{kAbsent, kAbsent, 0x1368c60, kAbsent}; // for findMessage: asked before each text is read
inline constexpr Number crc32{kAbsent, kAbsent, 0x1274010, kAbsent}; // for InfoData_getActorIter: of the name, before each search for its row
inline constexpr Number ByamlIter_tryGetDataByKey{kAbsent, kAbsent, 0x1245240, kAbsent}; // for InfoData's numbers
inline constexpr Number TimeMgr_calc{0x1426054, 0x1311ef4, 0x1a82150, 0x0f61ea0}; // world::TimeMgr::calc_
inline constexpr Number TimeMgr_setTime{0x1426b7c, 0x1312a1c, kAbsent, 0x0f62d1c}; // world::TimeMgr::setTimeWithoutDayChecks
inline constexpr Number TimeMgr_passTo{0x1426b8c, 0x1312a2c, 0x1a84490, 0x0f62d2c}; // world::TimeMgr::setTime: a new day if it is earlier than now

}  // namespace game
