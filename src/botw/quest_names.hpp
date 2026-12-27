#pragma once
// The quests in the game's own list, by the names its flags have. What is left out: those the makers only tried things with.

namespace botw {

inline constexpr unsigned kQuests = 170, kQuestsFinish = 159;
inline constexpr const char* kQuestNames[kQuests] = {
    // "<name>_Finish" says it is done
    "100enemy", "Animal_Forest", "BalladOfHeroGerudo", "BalladOfHeroGoron", "BalladOfHeroRito", "BalladOfHeroZora", "BalladOfHeroes",
    "BloodyMoonRelief", "Bottle_Mes", "Carnivorous_Boy", "CarryingBlueFireEXMini", "Cliff_Maze", "CompleteDungeon", "CursedStatue", "DarkWoods",
    "Desert_Maze", "DokuroEye", "DontDamageFlower", "Drag_Hero", "FairyFountain", "FindDungeon", "Find_4Relic", "Find_Impa", "FironeMini_GiantHorse",
    "FironeMini_HeartPond", "FironeMini_HorseEnemy", "FironeMini_TerribleThunder", "FirstOhenro", "FirstTower", "FourJewel", "Gaman",
    "Gerudo_CarryIce_mini", "Gerudo_Ch_FindingValetta", "Gerudo_Ch_Helmet", "Gerudo_Ch_Poison", "Gerudo_Ch_SandWarm", "Gerudo_Ch_SecretClub",
    "Gerudo_Ch_SnowBoots", "Gerudo_Ch_SnowMT", "Gerudo_HorseBuyer", "Gerudo_tsukamidake", "Get_MasterSword", "Giant_ZoraMini", "GodTree", "GoronCamp",
    "GoronCamp_mini", "GoronCityMini_BeatGolem", "GoronMini_ImportGem", "GoronMini_WallCrackTBox", "GoronsRock", "GotoZoraVillage",
    "HateeluMini_Treasure", "HatenoMini_BlueFire", "HatenoMini_CameraBoy", "HatenoMini_DevilSeal", "HatenoMini_LoveInsects", "HatenoMini_MyHome",
    "HatenoMini_WeaponMania", "HatenoMini_WhiteDragon", "Hateno_SheikPad_PowerUp", "HigakkareMini_RedDragon", "HigakkareMini_StrangeMan",
    "HutagoHatago_Ch_001", "HyruleDepthMini_WhiteHorse", "HyrulePlainMini_Balloon", "Kakariko_Ch_004", "Kakariko_Ch_005", "Kakariko_Ch_006",
    "Kakariko_Ch_Cooking2", "Kakariko_Ch_Cooking3", "Kakariko_Ch_Cooking4", "Kakariko_Cha_001", "Kakariko_Cha_003", "KnightDoll",
    "KorokMini_KorokShiren", "KorokMini_RiddleShiren", "KorokMini_RodShiren", "KorokMini_UMAShiren", "MacuseIseki", "MagneticFld",
    "MarittaMini_BigWhales", "MinakkareMini_Dragonfly", "MinamihateeluMini_touzoku", "MiniGame100enemy", "MiniGame_Bowling", "MiniGame_Crosscountry",
    "MiniGame_GambleTreasureBox", "MiniGame_HillTower_BirdMan", "MiniGame_HorseRace", "MiniGame_HorsebackArchery", "MiniGame_KitakkareBF",
    "MiniGame_ParasailArchery", "MiniGame_ParasailRide", "MiniGame_ShieldSurfing", "MiniGame_SmashGolf", "MiniGame_TimeLimitHunting", "MouthofDragon",
    "My_Hero", "NakedIsland", "Oasis_Drug_Challenge", "OldKorok_Help", "OneHundred", "PictureMemory", "Relief_Landing", "Remains_Fancier",
    "RinelSearch", "RitoMini_Cook", "RitoMini_Flint", "RitoMini_IceGolem", "RitoRabitMountain", "RitoUmayadoMini_HotRecipe", "Rito_BrosRock",
    "Rito_KeelSearch", "RiversideMini_CastleWeapon", "RiversideMini_RoyalRecipe", "SandStorm", "SanrokuMini_Lizard", "SearchStone", "SecretofObject",
    "SeekerEye", "SetugenUmayadoMini_Umahonephoto", "Shadow_Sign", "ShieldofKolog", "ShieldofKolog_mini", "Solitary_Maze", "StatueofZora",
    "StolenBook", "SunazarashiRace", "SunazarashiRace_mini", "TabantaBridgeMini_Sundial", "Threebros_giant", "Thunder_Sword", "TreasureHunt01",
    "TreasureHunt02", "TreasureHunt03", "TreasureHunt04", "TreasureHunt_touzoku01", "TreasureHunt_touzoku02", "TreasureHunt_touzoku03",
    "TreasureHunt_touzoku04", "TreasureHunt_touzoku05", "TreasureHunt_touzoku06", "TreasureHunt_touzoku07", "TreasureHunt_touzoku08",
    "TutorialDungeon", "TwoWheels", "UMiiMini_GiveCake", "UMiiMini_MakeVillage", "UMiiMini_RichmansHobby", "UotoriMini_RecipeSea",
    "UotoriMini_RecoverBay", "UotoriMini_SinkTreasure", "ZoraMini_DiveChallenge", "ZoraMini_FlowedWife", "ZoraMini_HarvestingStone",
    "ZoraMini_ReliefSearch", "Zora_FlogMini", "bf2_collabo", "isso_treasure_mini",
    // "<name>_Finished"
    "Electric_Relic", "Fire_Relic", "GanonQuest", "GerudoMiniJewel", "Gerudo_CarryIce", "HatenoMini_GoatThief", "HatenoMini_ThreeTree",
    "MtMotelMini_Landscape", "RitoSongMystery", "Water_Relic", "Wind_Relic",
};

}  // namespace botw
