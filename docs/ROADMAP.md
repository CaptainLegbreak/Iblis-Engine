# Roadmap

Each step has an exit check. A step is done when its check passes, not when its code is written.

## The goal

One program, like DevilutionX: a player downloads a release, points it at their own Diablo II: Lord of Destruction
game files (the MPQ archives), and plays. Players build nothing. Developers build the source with CMake and a current
compiler, without game files, without Iblis Codex and without any of its tools.

## What "plays like 1.14d" means

The engine's gameplay must match 1.14d: rules, formulas, AI, map generation, the random number generator, drops,
balance, quests, and its bugs. The reference for original behaviour is the 1.14d `Game.exe` itself, and Iblis Codex,
which rebuilds it from source byte for byte.

The proof is tests: the same inputs and seeds, run through the engine and through the original, must give the same
results. The test harness is a developer tool that runs against a developer's own 1.14d install; the engine never
needs it. Every intended difference (the additions in the README) is listed in `docs/DIFFERENCES.md` with its test,
once the first one lands.

Realm-only content is available in single player and in Crossroads games: ladder-only runewords and cube recipes, the
Pandemonium Event and Diablo Clone.

## Port milestones

The order follows DevilutionX: first prove the reconstructed source runs as a whole program while it is still
Windows-only, then build the replay tests, then swap the Windows-only parts (DirectDraw, DirectSound, Win32 input,
Storm and Battle.net networking) for SDL 3.

| # | Milestone | Check |
|---|---|---|
| M0 | Self-contained source. The game's initialised data tables are ordinary C++ definitions in the source; the PKWARE compression routines get an open implementation; the program gets its own resources; the Codex build markers (`// build:`) are removed | A fresh clone contains every line of code and data the program needs: nothing is read from `Game.exe` |
| M1 | The relinked exe: the source linked as an ordinary Windows program, every reference resolved to one definition with its calling interface agreeing, and the globals the code reaches across fixed so they work on their own (Iblis Codex reconstructs all 14,927 functions; no stand-ins remain) | On a clean 1.14d install, with the exe in place of `Game.exe`: menus, a new character of each class, Act 1, save and reload, a TCP/IP game against stock 1.14d |
| M2 | Replay test harness, as DevilutionX does with recorded demos: fixed-seed replays checked against stock 1.14d | Map generation, item drops, combat and saves give identical results in the engine and in stock 1.14d |
| M3 | SDL 3 platform layer: video, audio, input, files and MPQ access, timing, threads, sockets; settings in a config file instead of the registry | Same game with no DirectX or Win32 calls; original `.d2s` characters load and save; M2's replays pass |
| M4 | Settings layer: native high resolutions (1920×1080, 2560×1440; docs/PORT_PLATFORM.md), automatic gold pickup, controller support, realm-only content offline. Every addition is an option that defaults to stock | With every option at its default, M2's replays pass; each option has its own test and an entry in `docs/DIFFERENCES.md` |
| M5 | Mod loading, the OpenMW way: data folders stacked over the game's MPQs in a load order (Lua for logic was planned here; not planned for now, see E4) | A test mod loads, and with no mods M2's replays pass |
| M6 | Crossroads, in place of Battle.net (docs/CROSSROADS.md). A server list like Minecraft's: add a server by its address and it stays in your list, showing its name, status, ping and player count; join, edit or delete it. Joining a server opens its Battle.net-style lobby: chat, friends, and the list of game sessions to browse, create and join. Anyone can host a server, headless or from the game | Add, join and play on a server across Windows and Linux with no desyncs in a scripted session |
| M7 | Linux, macOS, 64-bit and ARM builds | M2's replays pass on each; saves identical across platforms |
| M8 | Releases | One download per platform with the engine alone. On first run it finds the player's own 1.14d MPQs, or says clearly which ones are missing. No Blizzard data is ever shipped |

Since Dec 2 2026 the engine is based on [Iblis-64](https://github.com/CaptainLegbreak/Iblis-64), which holds the
raw 64-bit port and the 32-bit 1:1 port; the engine pulls from it. M0 to M2 and the 64-bit part of M7 are done
there (the relinked exe, the replays, x64 play and TCP/IP against stock 1.14d); the engine's work starts at M3.

M8's first release is 0.1.0 (Dec 18 2026, the owner's request): a Windows x64 and a Linux x64 download, the engine
alone (docs/RELEASES.md). On start it checks for the ten MPQs the game can't start without and names the missing ones
(engine/patches/0441). M8 is done for those two platforms; macOS and ARM downloads wait for their M7 builds.

## Ready to build on

Feature work (M3 onward) waited until the engine was a base that can be changed safely: it links, it runs, and the
replays prove it plays like 1.14d. All three gates are passed, on Iblis-64's x64 build.

| Gate | Done when | State |
|---|---|---|
| G1 Links | `Game.exe` links with no unresolved symbol and no duplicate definition | Passed 2026-12-01 (docs/X64_LINK.md) |
| G2 Runs (M1) | The game plays from the main menu into a game, saves, and plays TCP/IP against stock 1.14d | Passed (docs/X64_RUN.md, docs/X64_CROSS.md) |
| G3 Plays like 1.14d (M2) | Every replay case identical against stock 1.14d | Passed: all 15 cases (docs/X64_REPLAY.md). Run again after every engine change |

docs/ARCHITECTURE.md records the design the milestones follow; docs/PORT_PLATFORM.md is the plan M3 and M7 were built
from.

## Engine milestones

Built by refactoring the port, with the port's behaviour as the baseline every change is tested against.

| # | Milestone |
|---|---|
| E1 | Virtual filesystem: mod folders layered over the game's MPQs in a load order; profiles, each with its own save folder; classic loose-file mods load as whole-file mods (docs/MODDING.md) |
| E2 | Mod manifest (`manifest.json`) and mod manager: dependencies, versions and a load order worked out from them; a conflict report of every file and table field two mods both change (docs/MODDING.md) |
| E3 | Data mods: patch tables merged field by field over the player's own tables, in three stages (base, update, final) (docs/MODDING.md) |
| E4 | Lua 5.4 scripting, sandboxed. **Not planned for now** (owner, 2026-12-07); mod logic is native code (E5) |
| E5 | Native mods |
| E6 | Multiplayer content lock: every player in a Crossroads game runs the same mods, except server-only and visual-only mods |
| E7 | First mod through the whole pipeline: Iblis: Resurrected |

Iblis: Resurrected, Equilibrium, Unearthed, The Darkening and the other mods are content packs in this load order, not
separate programs.

## Keeping up with Iblis Codex

Iblis Codex keeps improving after the engine's source was taken from it: better names, the last 8 functions,
original file names. Those improvements are brought over by hand, as ordinary commits, the way DevilutionX takes
fixes from devilution. Nothing in the engine depends on the Codex being present.
