# The audit of hard-coded limits

What in the 1.14d source fixes how many classes, acts, behaviours, items and so on the game can have. Read-only:
nothing in the source changes with this. It sizes the registry work of docs/ARCHITECTURE.md ("Registries,
demand-driven, after parity"), so each limit can be opened when a mod needs it.

`tools/limits_audit.py` searches `Source/` and writes the listing, docs/LIMITS_SITES.md (every hit with its file,
line and function). This page says what the hits come to. The counts are search hits on the source as synced on
2026-12-04; a hit is a place to look, and the families below have been read only as far as each paragraph says.

## Summary

| Limit | Fixed at | Where it is fixed | Size of the work |
|---|---|---|---|
| Player classes | 7 | compares with 5, 6, 7; switches over the class; arrays of 7 | 124 hits in 71 functions. The checked list is the Resurrected repo's `docs/CLASS_PLUMBING.md`: 58 sites in six modules |
| Acts | 5 | compares and switches on the act; per-act tables | 144 hits in 53 functions outside the maze tables, most in D2Game (92) and D2Common (39) |
| How levels connect | per level | tables of level ids in the map generator | 52 tables in `Maze.cpp` (97 hits with their declarations), six link tables in `OutPlace.cpp`: which dungeon leads where is code, not levels.txt |
| Difficulties | 3 | compares with 0 to 3; arrays of 3 | 69 hits in 50 functions |
| Quests | 41 states, 37 quests | one source file per quest; `sgQuestInit[37]`; the client's `gaQuestTable[41]` | 34 quest files in `D2Game/Quests` beside the two shared ones; a quest is C++ end to end |
| Behaviour tables | fixed lengths | arrays of functions a table row indexes | 138 tables; the 20 that matter to mods are listed below |
| Save and network formats | fixed bit widths | `BITMANIP_Read/Write` with a literal width | 305 calls; the widths that cap content are listed below |
| Player slots | 8 | few sites | 21 hits in 14 functions; not looked at further |
| Skill tabs, hotkeys, body locations, inventory | 3 tabs, 16 keys, 12 slots | mostly the client's panels | 102 hits in 55 functions, 31 of them in the inventory screen |

## Classes

Already audited by hand in the Resurrected repo (`docs/CLASS_PLUMBING.md`): D2R keeps the count as a compile-time
8, and 1.14d has 58 known sites that say 7. The search here finds 124 hits, more than that list, because `dwClassId`
is also a monster's id (`dwClassId == 6` on a monster is not the Assassin). The extra hits have not been sorted
into real and false.

## Acts and how levels connect

Two different limits.

- **The act count.** Town level per act (`gnTownLevelIdsByAct[5]`), the first level of each act
  (`gnFirstLevelIdByAct[6]`), the per-act environment (light and day cycle branch on Act III, IV and V by name),
  town tiles, starting levels, the save header (`nAct >= 5` is refused), and the quest code, which is written per
  act. 144 hits in 53 functions.
- **The links between levels.** `Maze.cpp` holds 52 small tables naming levels (previous, next, waypoint and
  special rooms of each dungeon), and `OutPlace.cpp` six tables that lay the outdoor areas of an act next to each
  other. A new area reached by a portal needs none of this; a new area that sits in an act's chain, or a new act,
  does.

## Behaviour tables

A row in skills.txt, missiles.txt, monstats.txt, objects.txt or properties.txt picks its behaviour by a number, and
the number indexes one of these arrays. A mod can use any existing entry and cannot add one.

| Table | Entries | Module | Indexed from |
|---|---:|---|---|
| `gpfnSkillSrvDoFunctions` / `gpfnSkillSrvStartFunctions` | 192 / 92 | D2Game | skills.txt, server side |
| `gpfnClientSkillDoFuncs` / `gpfnClientSkillStartFuncs` | 130 / 70 | D2Client | skills.txt, client side |
| `gpfnSkillDamageFuncs` / `gpfnSkillDescFuncs` | 36 / 18 | D2Client | skill descriptions |
| `gpfMissileSrvHitFn` / `gpfnMissileSrvDoFunctions` / `gpfnMissileSrvDmgFunctions` | 71 / 53 / 31 | D2Game | missiles.txt, server side |
| `gpfnCltHitFuncs` / `gpfnCltDoFuncs` | 82 / 91 | D2Client | missiles.txt, client side |
| `gaAiTable` | 148 | D2Game | monstats.txt AI |
| `gpfnUModInitFunctions` / client `gaUModCallbacks` | 44 / 43 | D2Game, D2Client | monster modifiers (monumod.txt) |
| `gpfnObjOperateFunctions` / `sgInitTable` / client `gapfnObjectClientFn` | 101 / 80 / 19 | D2Game, D2Client | objects.txt |
| shrine handlers (`gData_006DA8C0`) and `gaObeliskPowerUps` | 23 / 21 | D2Client, D2Game | shrines |
| `gpfPropertyFunctions` / `gaPropertyAssignTable` | 37 / 244 | D2Common | properties.txt |
| `gaPSpellTable` | 31 | D2Game | potions, scrolls and books (pSpell) |
| `gpfnCubeOutputFunctions` | 4 | D2Game | cube recipes with a special result |
| `gpfnClientStateSetFuncs` / `gpfnClientStateRemFuncs` | 32 / 150 | D2Client | states.txt |
| `gpSkillsCalcFunctions` / `gpItemsCalcFunctions` / `gpfnMissileCalcFunctions` | 14 / 8 / 8 | D2Common | the formulas tables call |
| `gpfnPathFunctions` | 17 | D2Common | movement types |
| `gaPacketTable` | 175 | D2Client | network messages |
| `sgQuestInit` / client `gaQuestTable` | 37 / 41 | D2Game, D2Client | quests |
| `gaNpcEntries` / `gaNpcIndex` | 46 / 48 | D2Client | town NPC menus |
| `gapUnitSndPlayers`, `gapClassStringSounds` | 7 / 7 | D2Client | per-class sounds |
| `gPlayerWeaponsSequenceTable` | 24 | D2Common | player attack sequences by weapon class |

The other 118 tables are window and key handlers and small per-feature lists (the listing has them all).

## Save and network formats

The widths that put a ceiling on content, from the item and character formats (`Items.cpp`, `PlrSave2.cpp`):

| Value | Bits | Ceiling |
|---|---:|---|
| Stat id in a stat list | 9 | 511 stats (511 ends the list) |
| Unique item and set item index | 12 | 4,095 |
| Magic prefix and suffix index | 11 | 2,047 |
| Item format version | 10 | |
| Item level, ear level | 7 | 127 |
| Position in a grid (x, y) | 4 each | 16 columns and rows |
| Storage page | 3 | 7 pages |
| Sockets filled | 3 | 7 |
| Quality | 4 | 15 |

The messages between server and client carry their own widths (138 of the 305 calls are in the two `SCmd.cpp`
files); they have not been read one by one. A stat's own width and its save layer come from itemstatcost.txt, so
those are data already.

## What this means for the mods

- **Classes** (the Warlock, Scions, the Diablo I classes): the 58 known sites, then the sounds, sequences and panel
  tables above. One count read from the loaded tables, used everywhere 7 is used now.
- **A new act or town** (The Darkening's Tristram, Unearthed's Act IV, an Act 6): the act count sites, plus level
  links in the map generator, plus quests, waypoints and NPC menus. The largest item on this page. Areas reached
  by portal avoid it.
- **New effects** (any mod with a new skill, missile, monster AI, shrine or item property): the behaviour tables.
  Each becomes a registry that Lua or native code adds entries to by name.
- **More items and stats than the formats hold, a larger stash or inventory**: the name-keyed save for modded
  characters that docs/ARCHITECTURE.md describes; the stock format stays as it is for unmodded ones.

## Not covered

- Limits that live in the art and table loaders (token counts, animation modes and directions, palette files by
  act): the search has no pattern for them yet.
- Limits written as a bare number with no telling name next to it.
- Whether each hit is real. Only the paragraphs above that say so were read.
