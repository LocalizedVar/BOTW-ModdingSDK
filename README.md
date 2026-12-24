# BOTW-ModdingSDK

What a mod for Breath of the Wild needs before it can do anything of its own: starting inside the game, hooks, files, controller, drawing, threads, a log,
and the build. A mod on top of it doesn't have to know where things are in the game.

**Closed source.** Nothing in here is to be passed on. No game files are in here, and none may be added.

| Path | What |
|---|---|
| `src/base` | The base. Knows nothing about any one mod |
| `src/botw` | Calls into the game: a function for every frame, Link's place, which map, puppets (actors a mod steers), a second Link with clothes, weapons and pose (`link_twin.hpp`), chests, giving items, where a place is in the picture, holding the game before the title |
| `src/ui` | Menus: letters from the game's own font, rows, boxes, keyboard. Copied from the randomizer |
| `src/dev` | Steering by a file, for tests, only with `-DMOD_DEV=1` |
| `targets/switch-1.9.0` | Everything that is true for one version of the game only: `game/addresses.hpp`, `game/layout.hpp` (inside the game's objects), `game/version.hpp` (how it is recognized), `npdm.py` (what the program may do) |
| `build_tools/sdk.py` | `build()` makes `subsdk9` and `main.npdm`, `release_name()` and `pack()` make the release |
| `tests/run.py` | `py -3.12 -I tests/run.py`, must end with ALL OK |

## Using it

A mod has a function `void ModMain()`, which runs before the game's own main function. BOTW-Multiplayer's `mod/` is one, its `build.py` shows the build.

-   Needs Python 3.12 and devkitA64 in `C:/devkitPro`; the tests need Visual C++.
-   Another version of the game on the Switch: a new folder in `targets`, and a line in `TARGETS` of `sdk.py`. Offsets inside the game's objects may differ, too.
-   The Wii U has another processor and system: `src/base` would have to be written again for it, behind the same headers.

## State (24 Dec 2026)

-   The base is a copy of `src/base` of BOTW-Randomizer 1.1.1, without what tied it to the randomizer, and with threads (`thread.hpp`) added.
-   **The randomizer still has its own copy.** Until it uses this one, a fault found in one has to be mended in both.
-   Learned: a new actor needs a few frames, and one or two more after it is released until it runs; asking again meanwhile makes a crowd. The game waits for its saving thread at the
    start, so nothing that needs the screen may hold that thread: `botw::HoldStart` holds the game earlier. Pictures aren't shown there until `requestChangeUseGPU(true)`.
-   A thread that waits for another must really sleep, `Sleep(1)`, never `Sleep(0)`: the game's threads go before a mod's, so with 0 the other never gets to run, and the game stands
    still for good.
-   `base::RedirectFiles` gives the game other files than it asks for, saves included.
-   `botw::LinkTwin` is the game's Link of the inventory (`PauseMenuPlayer`) taken into the world. What that took: he and his clothes carry a flag that lets them move only while the
    menu is open; his clothes start invisible and never fade in unless told to (`Actor_showAtOnce`); when any one of these actors goes, the game forgets the menu's own Link.
    Up to 32; eight were tried.
-   `pose.hpp` needs no game: a whole pose in 405 bytes, wrong by at most 0.22 degrees and 0.25 mm.
-   A flag of the game that is set reads as set only a few frames later.
-   Next: more calls, moved over from the randomizer one group at a time.

## Names of releases

`[Project]-[Project version]-[Platform]-[BOTW version]-EMU`, for the release and its zip file. The platform and what follows are left out where they don't apply.

-   `Randomizer-1.1.1-SWITCH-1.9.0-EMU`: the randomizer 1.1.1 for Breath of the Wild 1.9.0 on the Switch, run in an emulator.
-   `EMU` says it is for emulators; a version for a real console would end differently.
-   The same rule holds for BOTW-Randomizer, BOTW-ModdingSDK and BOTW-Multiplayer.
