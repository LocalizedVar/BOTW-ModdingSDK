# BOTW-ModdingSDK

What a mod for Breath of the Wild needs before it can do anything of its own: starting inside the game, hooks, files, controller, drawing, threads, a log,
and the build. A mod on top of it doesn't have to know where things are in the game.

**Closed source.** Nothing in here is to be passed on. No game files are in here, and none may be added.

| Path | What |
|---|---|
| `src/base` | The base. Knows nothing about any one mod |
| `targets/switch-1.9.0` | Everything that is true for one version of the game only: `game/addresses.hpp`, `game/version.hpp` (how it is recognized), `npdm.py` (what the program may do) |
| `build_tools/sdk.py` | `build()` makes `subsdk9` and `main.npdm`, `release_name()` and `pack()` make the release |
| `tests/run.py` | `py -3.12 -I tests/run.py`, must end with ALL OK |

## Using it

A mod has a function `void ModMain()`, which runs before the game's own main function. BOTW-Multiplayer's `examples/hello` is the smallest whole mod, its `build.py` the smallest build.

-   Needs Python 3.12 and devkitA64 in `C:/devkitPro`; the tests need Visual C++.
-   Another version of the game on the Switch: a new folder in `targets`, and a line in `TARGETS` of `sdk.py`. Offsets inside the game's objects may differ, too.
-   The Wii U has another processor and system: `src/base` would have to be written again for it, behind the same headers.

## State (24 Dec 2026)

-   The base is a copy of `src/base` of BOTW-Randomizer 1.1.1, without what tied it to the randomizer, and with threads (`thread.hpp`) added.
-   **The randomizer still has its own copy.** Until it uses this one, a fault found in one has to be mended in both.
-   Next: calls such as "give an item" or "where is Link", moved over from the randomizer one group at a time.

## Names of releases

`[Project]-[Project version]-[Platform]-[BOTW version]-EMU`, for the release and its zip file. The platform and what follows are left out where they don't apply.

-   `Randomizer-1.1.1-SWITCH-1.9.0-EMU`: the randomizer 1.1.1 for Breath of the Wild 1.9.0 on the Switch, run in an emulator.
-   `EMU` says it is for emulators; a version for a real console would end differently.
-   The same rule holds for BOTW-Randomizer, BOTW-ModdingSDK and BOTW-Multiplayer.
