# BOTW-ModdingSDK

What a mod for Breath of the Wild needs before it can do anything of its own: starting inside the game, hooks, files, controller, drawing, threads, a log,
and the build. A mod on top of it doesn't have to know where things are in the game.

**Closed source.** Nothing in here is to be passed on. No game files are in here, and none may be added.

| Path | What |
|---|---|
| `src/base` | The base. Knows nothing about any one mod |
| `src/botw` | Calls into the game, see below |
| `src/ui` | Menus: letters from the game's own font, rows, boxes, keyboard, a page of settings that any mod can have (`settings.hpp`), and for whoever writes a mod a look at what is around Link and which flags change (`inspector.hpp`) |
| `example` | A small mod to begin with |
| `src/dev` | Steering by a file, for tests, only with `-DMOD_DEV=1` |
| `targets/switch` | What is true for the game on the Switch, a column for each version: `game/addresses.hpp`, `game/layout.hpp` (inside the game's objects), `game/version.hpp` (how a version is recognized), `game/number.hpp` (the columns) |
| `build_tools/sdk.py` | `build()` makes `subsdk9`, `build_together()` one with several mods in it, `release_name()` and `pack()` make the release |
| `build_tools/flag_names.py` | Makes the file with which the inspector knows the names of flags, from your own dump of the game |
| `tests/run.py` | Tests on the PC: `py -3.12 -I tests/run.py`, must end with ALL OK. GitHub runs those that need no devkitA64 after every push that changes more than `.md` files |
| `tests/game.py` | Tests in the game: `py -3.12 -I tests/game.py <folder of a copy of Eden> <the game> [versions]`, must end with ALL OK. Takes about two minutes for each version |

What `src/botw` has; each header says how it is used:

| Header | What |
|---|---|
| `world.hpp` | A function for every frame, Link's place, which map, where a place is in the picture, holding the game before the title |
| `link.hpp` | Hearts, rupees, whether he glides |
| `items.hpp` | Giving items, and how many he has |
| `actors.hpp` | All actors: names, life, weapons, blows, what they leave behind, whether they may think, whether Link may die |
| `chests.hpp`, `flags.hpp` | Chests, and the flags and numbers of the save, also those only the game sets |
| `news.hpp` | Tells when Link gets an item, finishes a shrine or a quest, beats a boss, frees a Divine Beast |
| `talk.hpp` | A line as a monk speaks it, and messages and questions in the box people talk in |
| `save_data.hpp` | What a mod wants to remember, kept with each save slot |
| `clock.hpp`, `weather.hpp` | The time of day, also passing as if Link had waited; the weather |
| `map.hpp`, `sound.hpp` | Stamps on the map and taking Link elsewhere; sounds |
| `puppet.hpp` | An actor that a mod makes and steers |
| `link_twin.hpp`, `pose.hpp` | A second Link with clothes, weapons and pose |

## Versions of the game

One build runs on 1.0.0, 1.6.0, 1.8.1, 1.8.2 and 1.9.0: at the start it finds out by its build id which one is running. Say which ones a mod is made for,
or it is for 1.9.0 only: `sdk.build(..., versions=sdk.VERSIONS)`. In any other version it writes a line to the log and does nothing.

-   `game::Player_setMtx` and the like are a `game::Number`: it turns into the running version's number, for `Hook.Set`, `base::Call`, `base::Variable`. It isn't known when the mod is
    built, so it can't be the size of an array.
-   `kAbsent` in a column: that version hasn't got it (in 1.6.0 the compiler built much into its callers), or nobody has looked. Ask `game::Has(number)` before you call one that isn't
    there in all versions. A hook on one sets nothing and returns false.
-   What `src/botw` offers works in all five. For a mod's own numbers it has to see to that itself.
-   Another version: a line in `kVersions`, a column in `number.hpp`, `addresses.hpp` and `layout.hpp`, its name in `VERSIONS` of `sdk.py`, and
    its update in `UPDATES` of `tests/game.py`.

## Using it

A mod has a function `void ModMain()`, which runs before the game's own main function. **To begin, copy `example/`**: it has settings, hearts that come back, a clock that
stands still, and a star on the map to come back to.

1.  Copy the folder next to this one, and in its `build.py` let `SDK` lead here. `py -3.12 -I build.py` makes `build/exefs`.
2.  Put that folder `exefs` into `load/01007EF00011E000/<a name>/` of the emulator, and switch off any other mod with a `subsdk9`: only one can run.
3.  What went wrong is in the emulator's log, on lines that begin with the mod's name.

Several small mods in one file, because only one `subsdk9` can run: `sdk.build_together(out, name, mods=[sdk.Mod('Hearts', ['hearts/src']), ...])`. Each keeps its own
`ModMain()`, settings file and versions. They can listen to the same things; where a mod is asked, one no is enough. The buttons for the settings open the page of the first; L and R go from one to the next.

-   Needs Python 3.12 and devkitA64 in `C:/devkitPro`; the tests need Visual C++.
-   The Wii U has another processor and system: `src/base` would have to be written again for it, behind the same headers.

## State (27 Dec 2026)

-   Tried in the Eden emulator, in each of the five versions: drawing, buttons, holding the start, Link's place, look and pose, a place in the picture, giving items, puppets,
    a second Link, flags, chests (opened by Link, from afar, and asking first), hearts, rupees, the clock, the weather, stamps, sounds, taking Link near and far, the page of settings,
    data in the save (saved in the menu, loaded after Link has died), news of items, shrines and bosses, lines and questions, the inspector.
    Never on a console. Several mods in one file: in 1.9.0 and 1.6.0. Not tried in the game: news of quests and Divine Beasts, data in a save through a whole new game.
-   BOTW-Multiplayer and BOTW-Randomizer both build on it: after a change here, build and test both. Of the randomizer's `src/rando`, `ui`, `message_copies.hpp`
    and the rules for data in the save have moved here.
-   There is no `main.npdm` in a mod: with one that asks for 36-bit addresses the game often stopped while starting. Version 1.0.0 needs those, so in Eden it sometimes
    stops there, also without a mod; start it again. A test that sees it only once or twice says nothing about the mod. Whoever updates a mod has to delete its old folder first, or the old file stays.
-   Learned: a new actor needs a few frames, and one or two more after it is released until it runs; asking again meanwhile makes a crowd. The game waits for its saving thread at the
    start, so nothing that needs the screen may hold that thread: `botw::HoldStart` holds the game earlier. Pictures aren't shown there until the framework is told to (`Framework_showsPictures`).
-   A thread that waits for another must really sleep, `Sleep(1)`, never `Sleep(0)`: the game's threads go before a mod's, so with 0 the other never gets to run, and the game stands
    still for good.
-   A box of `botw::Ask` borrows the game's conversation `Demo007_1`, which is always loaded. The event manager's own "an event is running" doesn't count conversations;
    `EventPlayer_handleEventSkip` is called every frame for any. The box leaves its answer in `var_DialogResult` as it closes.
-   The released game has no names for its flags: `Flag<T>::getName` gives an empty text for all of them.
-   Eden writes its log in blocks, so the last lines come late, or not at all when it is stopped from outside.
-   `base::RedirectFiles` gives the game other files than it asks for, saves included.
-   `botw::LinkTwin` is the game's Link of the inventory (`PauseMenuPlayer`) taken into the world. What that took: he and his clothes carry a flag that lets them move only while the
    menu is open; his clothes start invisible and never fade in unless told to (`ShowAtOnce`); when any one of these actors goes, the game forgets the menu's own Link.
    Up to 32 at a time; eight were tried.
-   `pose.hpp` needs no game: a whole pose in 405 bytes, wrong by at most 0.22 degrees and 0.25 mm.
-   A flag of the game that is set reads as set only a few frames later.
-   At the beginning of a new game the game itself keeps the clock from getting later than 11 (`TimeMgr_isFree`).
-   The game's menus are calculated on another thread than its actors: stamps are put where that happens (`Manager_calcFrame`).
-   Next: more calls, moved over from the randomizer one group at a time.

## Names of releases

`[Project]-[Project version]-[Platform]-[BOTW version]-EMU`, for the release and its zip file. What doesn't apply is left out, the BOTW version also if there are several.

-   `Randomizer-1.1.1-SWITCH-1.9.0-EMU`: the randomizer 1.1.1 for Breath of the Wild 1.9.0 on the Switch, run in an emulator.
-   `Randomizer-1.2.0-SWITCH-EMU`: one for several versions of the game.
-   `EMU` says it is for emulators; a version for a real console would end differently.
-   The same rule holds for BOTW-Randomizer, BOTW-ModdingSDK and BOTW-Multiplayer.
