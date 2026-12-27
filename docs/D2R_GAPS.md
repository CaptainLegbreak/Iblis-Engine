# What Iblis: Resurrected doesn't have yet that D2R does (2026-12-10)

The owner asked for this audit: what D2R (3.4, Reign of the Warlock) has that the mod doesn't. Claude made it.
docs/D2R_AUDIT.md (2026-12-08) checks that the ported features match D2R. This file lists what isn't ported at all,
or is only partly ported.

## How it was checked

- **Tables.** Every table in D2R's `data/global/excel` (the owner's extract) was compared with what
  `tools/resurrected_tables.py` writes. Listed: whole tables the mod has nothing of, and D2R columns that hold data
  but that the tool drops. Columns the engine gets through the manifest (item and runeword UI categories, stash
  slots, the Chronicle) are left out.
- **Values.** Where a dropped column holds balance numbers, D2R's values were read: levels, difficultylevels,
  skills, monstats, monstats2, treasureclassex and misc.
- **Systems.** D2R's systems were compared with the engine's flags (`HasFlag`), docs/DIFFERENCES.md and
  docs/RESURRECTED.md. The sources were the patch notes for 2.4, 2.5 and 2.6, and the Reign of the Warlock overview.
- **Owner's PC.** The deployed profile (`Profiles\resurrected.txt`) and the mod folder were looked at.

Not checked: nothing was played for this audit. D2R's code was not read for the items below, except where a row
says it was.

## 1. Changes play and breaks the "3.4 rules" baseline

| Gap | What D2R does | Where it stands | Suggested step |
|---|---|---|---|
| **Hell area levels** | D2R raised 16 Hell areas to monster level 85, e.g. Act 1 Cave 3 Treasure (83 → 85), the Tombs, Spider Cavern and the Dungeons. | **Done (2026-12-10):** D2R renamed the columns (`MonLvl`, `MonLvl(N)`, `MonLvl(H)`, `MonLvlEx…`); the tool now reads them under 1.14d's names (`D2R_RENAMED_COLUMNS`), so the 16 areas get 85 and the Colossal Summit gets D2R's levels (27/52/77, 37/68/87) instead of none. | None. |
| **Terror Zones off in the shipped profile** | Terror Zones work offline (the owner's ruling, docs/RESURRECTED.md). | **Done (2026-12-10):** a manifest's `"terrorZones": true` turns them on without the flag; `resurrected_tables.py --desecrated` writes it; `-noterrorzones` turns them off. | None. |
| **Terror Zone order** | Follows D2R's schedule. | **Done (2026-12-10):** D2R's offline schedule traced and ported (engine/platform/Mods.cpp); the seed is read whole (a double lost its low bits). | None. |
| **difficultylevels** | Adds: PvP and pet damage percents (17%); mercenary damage vs bosses (50/35/25%); Prime Evil damage vs mercenaries (200%) and pets (400%); Fire Enchanted explosion damage (75/50/13%); mercenary stun limit (13); a resist floor (−100); the classic-mode resist penalty. | **Done (2026-12-10, engine/patches/0219):** checked against 1.14d's code, every one but the Fire Enchanted explosion is 1.14d's fixed number made data (PvP 17%, hireling vs hireling 25%, `HireableBossDamagePercent` renamed, Prime Evils 200%/400%, the stun limit 13, the resist floor −100). The explosion is now an engine column: Nightmare 50% where 1.14d had 67%. `ResistPenaltyNonExpansion` applies to classic games only. | None. |
| **Skill delays** | `localdelay` on 27 skills (Meteor 30, Blizzard 45, Fire Wall 35, Frozen Orb 25, Valkyrie 15…); `globaldelay` on the two shape-shifts. | **Done (2026-12-10, engine/patches/0220):** traced: `globaldelay` is 1.14d's shared `delay`; `localdelay` is a per-skill cooldown, now an engine column; charstats' `MinimumCastingDelay` (12) raises both. D2R's cooldown on the skill icon isn't drawn. | The icon's cooldown display. |
| **Stop functions** | `srvstopfunc`/`cltstopfunc` 1 on Whirlwind and Talic's Whirlwind. | **Done (2026-12-10, engine/patches/0222):** traced: an item's skill removed mid-use (Chaos's Whirlwind) is stopped first. | None. |
| **Other skill columns** | `alwayshit` (Impale); `prgchargesconsumed` (Attack, Left Hand Swing, the Dragon kicks); `KeepCursorStateOnKill` (109 skills); `ContinueCastUnselected` (3); `ClearSelectedOnHold` (2); `rightskill` (243). | **Done.** `alwayshit` and `prgchargesconsumed` (2026-12-10, engine/patches/0220; finishers take one charge, as in D2R since 2.4); `KeepCursorStateOnKill` (0236); `ContinueCastUnselected` and `ClearSelectedOnHold` (0238); the finishers' always-hit rule (0240). `rightskill` needs nothing: D2R leaves it blank only on the 30 passives, which 1.14d keeps off the buttons by code. (Corrected 2026-12-11: this row still said open.) | None. |
| **Monster columns** | `nopreventmonsterheal` (the Uber bosses and the Colossal Ancients); `ShieldBlockOverride` (19, Andariel and the Unravelers); `CannotHerald` (287) and `CannotDesecrate` (7); arm item types; `canNotUseTwoHandedItems`. | **Done (2026-12-10, engine/patches/0218):** `nopreventmonsterheal`, `CannotHerald`, `CannotDesecrate` and `ShieldBlockOverride` are engine columns. The arm item types and `canNotUseTwoHandedItems` are not carried. | The arm columns, if a monster needs them. |
| **monstats2** | `limitCorpses` (golems, sentries, Wake of Destruction…); `SpawnUniqueMod hidedead` (Bone Wall, Hydras, the Act 5 mercenary summons…). | **`hidedead` done** (engine/patches/0230: `SpawnUniqueMod hidedead` as the engine's `SpawnUniqueState`, the state's flag as 1.14d's `hide`). `limitCorpses`: no reader found in D2R's image (see "Still open"). (Corrected 2026-12-11: this row still said dropped.) | `limitCorpses`, if a reader turns up. |
| **Treasure** | `noAlwaysSpawn` on the Terror consumable and Sunder treasure classes; `QuestFlagEx` (6). | **Done (engine/patches/0229):** `noAlwaysSpawn` rolls the class's NoDrop even on a drop that ignores NoDrop, as D2R's 0x1404404F0 does; `QuestFlagEx` is written as `cond('QuestFlag', N)` on the class's condition. (Corrected 2026-12-11: this row still said dropped.) | None. |
| **Conditions** | `DropConditionCalc` (6 uniques); `UsageConditionCalc` (xa1–xa5, Worldstone Shards: Terror Zones on and Hell). | **Done.** `DropConditionCalc` (engine/patches/0227); the Shards' `UsageConditionCalc` (Hell, Terror Zones on) is carried as code in 0106. (Corrected 2026-12-11: this row still said dropped.) | None. |
| **charstats** | **Potion percents done (2026-12-10, engine/patches/0223):** the Warlock's 150/200; the other classes' match 1.14d's switch. `SkillsPerLevel`, `LightRadius`, `MinimumCastingDelay` (done with 0220), `HealthPotionPercent`/`ManaPotionPercent`, starting item quality, the off-hand restriction for two-handers. | **Done.** The potion percents (0223) and `MinimumCastingDelay` (0220); `TwoHandedOffHandRestrictItemType` (2026-12-11, engine/patches/0252: the Warlock's two-handed melee weapon beside a grimoire). Compared on 2026-12-11, the rest match 1.14d's fixed values for every class, the Warlock included: `SkillsPerLevel` 1, `LightRadius` 13, the starting items' quality 2 (normal), `TwoHandedDamageAsOneHanded` blank. | None. |
| **Ladder-only content** | `first/lastLadderSeason` on cube recipes, runes, sets, uniques and treasure; `disallowCraftingInLadder`. | The owner ruled ladder content available everywhere, so not carrying these is intended. Mosaic, ladder-retired in 3.x, stays (the owner, 2026-12-10). | None. |
| **Vendors** | Hratli and Anya's buy ranges (`Hratli*`, `Anya*` on armour, weapons and misc); `PermStoreItem`. | **Correction (2026-12-10):** carried already: the tool maps `Hratli*` and `Anya*` onto 1.14d's `Hralti*` and `Drehya*` (`COLUMN_ALIASES`); this audit's column list missed the aliases. `PermStoreItem` is not carried. | `PermStoreItem`, if a vendor needs it. |
| **PreventTownPortal** | levels.txt: no Town Portal from the towns, the Pandemonium Finale and the Colossal Summit. | **Done (2026-12-10, engine/patches/0224):** the Summit allowed one before. | None. |
| **Missing tables** | `levelgroups` (101), `monpet` (179, only partly through bindhp), `moncalc`, `objpreset` (584), `actinfo`, `cubemod`, `wanderingmon`. | No equivalent. `levelgroups` and `actinfo` hold the Terror Zone grouping. `monpet` holds the pet scaling (docs/D2R_AUDIT.md "Planned": monpet scaling). | `monpet` first, then `levelgroups`/`actinfo` along with the zone order. |
| **Item type sockets** | D2R's `MaxSockets1-3` with level thresholds per type. | The thresholds match 1.14d's fixed 25/40, so there is nothing to port. | None. |

## 2. Interface and conveniences

| Gap | What D2R does | Where it stands |
|---|---|---|
| **Show Items toggle** | Item labels can be held or toggled. | **Done (2026-12-10, engine/patches/0221):** `-showitemstoggle` makes Alt a toggle, as D2R's "Item Name Display: Toggle". Hold stays the default, as in D2R. |
| **Chronicle rewards** | Rewards for completed categories. | **Done** (0243), in classic art: Backlight, Footsteps, Town Portal, each turned off or on from the Chronicle screen. Other players don't see them. |
| **Chronicle in a party** | An item picked up by a party member counts for players in the game when it dropped. | **Done** (0235), on identifying, for the marked players still in the game and in the party. Marks still aren't saved with the item. |
| **Search and pictures** | The Chronicle and loot filter screens have a search box and item pictures. | The Chronicle's search box (0231) and its item pictures, on hover (0232), and the loot filter's item search (0233) are **done**. The loot filter's list shows pictures on hover too (0237). |
| **Preset loot filters** | Ready-made profiles, and import from the community. | **Done** (0248): three presets ship (Hide Junk, Midgame, Endgame; Claude's), with a Presets button and `/lootfilter presets`. Import works (clipboard). |
| **Shrine, set and property text** | Shrine names and phrases; `sets.UIClass`; `properties.uiRangeType`; skilldesc's 5th dsc2 line, item proc text and the hireling icon. | **Item proc text done** (0250: Metamorphosis's Mark of the Bear and of the Wolf show D2R's lines under their chance-to-cast line). **Shrines: nothing to port** (checked 2026-12-11): D2R's 23 shrines are 1.14d's, same codes, effects, rarity and levels; it moved their numbers into code (its blank Arg0/Arg1/Duration cells) and keys their names by string, which 1.14d's own names and phrases already give. `UIClass`, `uiRangeType` and the hireling icon are D2R's HD interface only. |
| **Spell description lines** | `spelldescstr2`/`spelldesccolor` (11–12 misc items). | **Colour done** (0250): the use line takes D2R's colour (gold, or orange for the Token and the Worldstone Shards). `spelldescstr2` is D2R's controller text only ("...Controller" keys, and Malah's potion's own line, which 1.14d shows already): nothing for the mouse. |
| **Belts' default columns** | Which potion each belt column takes by default. | **Done** (0249): a potion picked up with no column holding its kind goes to its default column while that is empty. |
| **Achievements, cheats, AI tactics** | D2R systems (listed in Iblis-Resurrected's AGENTS.md). | **AI tactics looked into (2026-12-11):** D2R's AiTactics.cpp (39 functions, 0x1404A6760-0x1404A8A10) is 1.14d's AI helpers (AiTatics.cpp: walk, run, flee, wander, use a skill) gathered into a file of its own, not a new system. The owner's notes on them in Iblis-Resurrected's names.csv flag one change from 1.14d, which is ported (0251): fleeing a target on a shared axis moves away on it too. The other helpers were not compared instruction by instruction. Achievements are platform; cheats are D2R's debug console. |

## 3. Presentation only (HD or sound)

- sounds.txt: D2R's mixing columns (channel, volume and pitch ranges, ambience flags, redirects) are dropped.
  `soundenviron` (compared 2026-12-11): D2R's rows name their sounds where 1.14d's number them, and add 25 rows. One
  is the terrorized area's (`ESOUNDENVIRON_INHERIT_DESECRATED`): **done** (engine/patches/0253: its music, ambience and
  events in a terrorized area, and `desecrated_enter` on coming in). The others are HD only (indoor areas, the front
  end). D2R's `Event Delay` on nine rows (how often the ambient events play) and the events it gives the Rogue
  Encampment and the Arcane Sanctuary: **done** (2026-12-11, `resurrected_tables.py` alone: an update patch of 1.14d's
  50 rows' Day Event, Night Event and Event Delay; `resurrected_sounds.py` takes the sounds).
- missiles `OnDiedSound` (11) and overlay `StartSound` (10): **done** (engine/patches/0254, engine columns of sound
  names). `MissileWeaponVFX`, overlay weapon-state flags and states `vfxweaponstate` are HD effects on the weapon:
  dropped.
- D2R's HD renderer, Legacy Graphics Emulation (2.4) and the transmog types (`TMogType`) are HD only. Out of scope.
- `objects.Class` and `lvlwarp.NoInteract`/`UniqueId` are D2R bookkeeping.

## Suggested order (one PR each)

The owner asked for all of it (2026-12-10). State on 2026-12-10:

1. Hell level-85 areas (tool only). **Done** (#467).
2. Terror Zones on with the mod (manifest switch). **Done** (#468).
3. `nopreventmonsterheal`, `CannotHerald`, `ShieldBlockOverride`. **Done** (0218, #469), with `CannotDesecrate`.
4. difficultylevels' mercenary, Prime Evil and Fire Enchanted numbers. **Done** (0219, #471): only the Fire Enchanted
   explosion differed from 1.14d's code.
5. `localdelay`/`globaldelay`, then `alwayshit` and `prgchargesconsumed`. **Done** (0220, #473), with
   `MinimumCastingDelay`.
6. monstats2 `limitCorpses`/`hidedead`. **`hidedead` done** (0230): `SpawnUniqueMod hidedead` turns on the
   `hidedead` state at spawn (umod 44 only toggles state 187); the state's new D2R flag is written as 1.14d's `hide`.
   **Open:** where D2R reads `limitCorpses` (flags bit 21) was not found.
7. The Show Items toggle. **Done** (0221, #474).
8. Whirlwind's stop functions. **Done** (0222, #475).
9. monpet; then levelgroups/actinfo with D2R's zone order. **Consume bonuses done** (0225); **the level-20 rows** (22 superuniques'
   own rows) **and the base-level gate done** (0226). **D2R's Terror Zone schedule done** (Mods.cpp). `levelgroups`/`actinfo` are
   not needed for it.
10. The vendor columns, charstats, and the Chronicle's rewards and party case. **Vendors** were already carried;
    **charstats' potion percents done** (0223, #477); **PreventTownPortal done** (0224, #478). **Open:** the
    Chronicle's rewards (**done**, 0243) and party case (**done**, 0235).

Also open from the tables above: `DropConditionCalc` (6 uniques; **done**, 0227), `noAlwaysSpawn` and `QuestFlagEx` in treasure, the
finishers' always-hit rule, the casting-feel skill columns, the skill icon's cooldown (**done**, 0228), the screens' search and item
pictures, preset loot filter profiles.

## Still open (2026-12-10, after #503)

Everything the audit listed for play and the screens is done, except:

- **"Finishing moves always hit with charges": done** (0240, 2026-12-11). It is skills.txt's Param8 on the four Dragon
  skills ("Always Hit, enabled only when Charges are consumed"), read by their do functions (0x140572F2A).
- **monstats2 `limitCorpses`:** no reader found in the image (flags +4, bit 21: `test`, `bt`, the bit-mask table's entry,
  a byte load of +6 with mask 0x20); it may be unused.
- **monpet `numunderlingcalc`: done with the engine's own logic** (0242, the owner's call, 2026-12-11): a bound summoner's
  raised or spawned underlings are the player's, at most that many. Replaced by D2R's own logic in 0821 (2026-12-27), found in 3.1.1's
  Debug build (`0x140ECE200` reads the cap, `0x140DE0A60` takes the unit). The search for D2R's reader, for the record (5 or 7): read by the monpet
  loader (record +0x3C) but its user wasn't found in the summoners' AI (FallenShaman `0x5B3FD0`); not ported. The image
  this audit reads is D2RLoader's copy, whose MonPet gameplay (Bind Demon's server do 158, `0x140520CF0`, among it) runs
  in D2RLoader's D2RCore: the owner's analysis of it (`Diablo Mod\d2r_core_gameplay_20261029`) maps that MonPet's
  records (row 0x78, five formulas at +0x08 to +0x18, bound stats at +0x50 and +0x5C) and doesn't name the underling
  cap either. Porting from that third-party code is the owner's call (as for 0170).
- **The Chronicle's marks** aren't saved with the item: one identified in a later game counts for no one, as in D2R.
- **Presentation only, left out:** shrines' D2R string keys (1.14d's own shrine text applies; D2R moved the shrine
  arguments into code, which the tool doesn't carry), skilldesc's 5th `dsc2` line (written in the 4th's place when it is blank, so Miasma Chains shows
  it since 2026-12-11; Decrepify, Iron Golem and Werewolf use all four) and misc.txt's controller `spelldescstr2` (the item proc text and `spelldesccolor` are done, 0250; shrines need nothing), `sets.UIClass`,
  `properties.uiRangeType`, skilldesc's `HireableIconCel`, achievements, cheats. (Chronicle rewards, once listed here, are done in classic art: 0243.)
- **Preset loot filter profiles:** done (0248).

## On the owner's PC (2026-12-10)

The mod was rebuilt with the tools at #478 (R6's command lines, docs/RESURRECTED.md) and put in
`D:\Diablo II\Mods\iblis-resurrected`, with the Worldstone Shard's drop sound copied over; R6's copy went to
`D:\Diablo II\_old\iblis-resurrected-r6`. The engine at #478 is `IblisEngine64-resurrected.exe` (R6's in `_old`).
The reports differ from R6's only where these steps changed the tables. The profile is unchanged: the manifest turns
the Terror Zones on.

Rebuilt again at #485 (R8): the tables report differs from R7's only in the monpet superunique rows, the Consume
bonuses and `DropConditionCalc`; R7's mod and exe are in `D:\Diablo II\_old` (`iblis-resurrected-r7`,
`IblisEngine64-resurrected-r7.exe`).

Rebuilt again at #489 (R9): the tables tool from main (0229's shard conditions, 0230's `SpawnUniqueState` and the
`hidedead` state's `hide`), the art and sound tools as R8's. The tables report differs from R8's only in the new
`SpawnUniqueState` line; the art and sound reports are R8's. Every file was checked by MD5 against the build, except
four case-only duplicates of the advanced stash art (`AdvStashGems.dc6` and `advstashgems.dc6`, the same bytes),
which Windows keeps once, as in R8. The exe is main at #489. R8's mod and exe are in `D:\Diablo II\_old`
(`iblis-resurrected-r8`, `IblisEngine64-resurrected-r8.exe`).

The engine on the PC was replaced again at #494 (0231-0234: the Chronicle's search box and pictures, the loot filter's
item search, the screens blocking the world's hover); the mod's files are R9's, unchanged. The exe at #489 is
`D:\Diablo II\_old\IblisEngine64-resurrected-r9.exe`.

Rebuilt again at #497 (R10): the tables tool from main (0236's `KeepCursorStateOnKill` on 124 skill rows); the art and
sound reports are R9's, and the mod differs from R9's only in `patches/update/skills.patch.txt`. Checked by MD5 as
before. The exe is main at #497 (0235's party Chronicle, 0236). R9's mod is `D:\Diablo II\_old\iblis-resurrected-r9`,
the exe at #494 `IblisEngine64-resurrected-r9b.exe`.

Rebuilt again at #502 (R11): the tables tool from main (0238's `ContinueCastUnselected` and `ClearSelectedOnHold`); the
mod differs from R10's only in `patches/update/skills.patch.txt`, and the exe is main at #502 (0237, 0238, and #501's
0316 from another session). The engine and the mod go together: an engine older than 0238 stops on that skills patch's
new columns. R10's mod and exe are in `D:\Diablo II\_old` (`iblis-resurrected-r10`, `IblisEngine64-resurrected-r10.exe`).

The engine on the PC was replaced at #513 (0239's Werebear, 0240's Dragon finishers, and other sessions' patches to
#511); the mod's files are R11's, unchanged (the tables tool hasn't changed since 0238). The exe at #502 is
`D:\Diablo II\_old\IblisEngine64-resurrected-r11.exe`.

The engine on the PC was replaced at #516 (0241's Twister stun); the mod's files are R11's, unchanged. The exe at #513
is `D:\Diablo II\_old\IblisEngine64-resurrected-r11b.exe`.

Rebuilt again at #519 (R12): the tables tool from main (0242's `numunderlings` on 18 monsters); the mod differs from
R11's only in `patches/update/monstats.patch.txt`, checked by MD5 as before. The exe is main at #519 (0239-0242). R11's
mod is `D:\Diablo II\_old\iblis-resurrected-r11`, the exe at #516 `IblisEngine64-resurrected-r11c.exe`.

Rebuilt again at #521 (R13): the tables tool from main (Miasma Chains' fifth dsc2 line in its blank fourth); the mod
differs from R12's only in `patches/base/skilldesc.patch.txt`, checked by MD5 as before. The exe is unchanged (#519).
R12's mod is `D:\Diablo II\_old\iblis-resurrected-r12`.

Rebuilt again at #534 (R14, 2026-12-11): the tables tool from main (0248's preset loot filters, 0249's belt columns,
0250's item proc text and `spelldesccolor`), the art and sound tools as R13's. The tables report differs from R13's only
in those four lines; the art and sound reports are R13's. The mod (built in `r14`, with the Worldstone Shard's drop sound
copied over) and the exe at #534 are in `D:\Diablo II`; R13's mod is `D:\Diablo II\_old\iblis-resurrected-r13`, the
exe at #529 `IblisEngine64-resurrected-r17.exe`. The four stash pictures D2R names twice (`AdvStash*` and `advstash*`)
keep one copy each on Windows, as R13's install did. Checked: the copied manifest, belts, misc and strings files by MD5.

Rebuilt again at #537 (R15, 2026-12-11): the tables and sound tools from main (0252's charstats column, 0253's
terrorized area row and `desecrated_enter`), the art tool as R14's. The tables report differs from R14's in those two
lines, the sounds report in taking `desecrated_enter`, whose file (`quest\desecrated_enter.flac`) wasn't in the owner's
D2R extract; the art report is R14's. Later the same day `tools/casc_extract.py` took it and
`hd\global\sfx\item\item_worldstone_shard_hd.flac` from the owner's D2R install into the extract, the sound step ran
again (one file not found now, D2R's `none.flac`), and `desecrated_enter.wav` was copied into the installed mod; the
shard's sound converted the same as the copy before it (MD5), and the sounds patch is unchanged.
R14's mod is `D:\Diablo II\_old\iblis-resurrected-r14`, the exe at #534 `IblisEngine64-resurrected-r18.exe`. Checked:
the copied manifest, charstats, soundenviron and sounds files by MD5.

Rebuilt again at #543 (R16, 2026-12-11): the tables and sound tools from main (0254's `OnDiedSound` and `StartSound`,
the ambient events), the art tool as R15's. The tables report differs from R15's in those three lines. Before the sound
step, `tools/casc_extract.py` took the 18 files its first run lacked from the owner's D2R install (Arcane Sanctuary
events 01 to 06, the HD wilderness wind 01 to 06 the Rogue Encampment's new day event plays, their HD takes); the step
then found all but `none.flac` and seven Arcane events, 07 to 13, which D2R's own data hasn't either (its group names
13, the install has 6). R15's mod is `D:\Diablo II\_old\iblis-resurrected-r15`, the exe at #537
`IblisEngine64-resurrected-r19.exe`; the exe is #543's build (MD5 checked against it). Checked: the copied manifest,
update patches, sounds patch and D2R strings by MD5.

Rebuilt again at #545 (R17, 2026-12-11): the tables tool from main (`--row-excel` takes IblisRoW's Warlock effect rows,
docs/RESURRECTED.md), the art step with `--legacy` IblisRoW first. The tables report differs from R16's only in the
seven overlay rows from IblisRoW; the art report copies 116 files (R16: 109), every overlay and missile IblisRoW has
now IblisRoW's own (checked by MD5 for Apocalypse's overlay, Surge's hex burst, Bind Demon's tether, the Bane enchant
and cast, the Cleave cast); the sounds report is R16's. The exe is #543's (no engine change). R16's mod is
`D:\Diablo II\_old\iblis-resurrected-r16`. The copy was checked file by file by size; one sound the first copy cut
short was copied again (the cut copy is in `_old\r17_partial`).
