# The framework for Iblis: The Darkening

What the engine needs so Diablo I and Hellfire can be played inside Diablo II, and the order it is built in. The
mod itself is CaptainLegbreak/Iblis-The-Darkening: its tables, text and converters (art and sound come from the
player's own Diablo I files). Recorded 2026-12-05.

## The owner's ruling (2026-12-05)

"diablo 1 won't be a new act if the code doesn't need it to be. it can have its own quest trackers and menu and
such. maybe a separate quest tab for darkening quests."

So the Darkening is not Act 6. Its places are reached by a way in from Diablo II (a portal or an object in town),
sit outside the act chain, and keep their own quests, quest log tab and menus. That also keeps it clear of the two
largest items in docs/LIMITS_AUDIT.md: the act count and the map generator's level links ("Areas reached by
portal avoid it").

## Rules every piece follows

- **General, not Darkening-only.** Each piece is an engine feature any mod can use (docs/ARCHITECTURE.md §1, §7):
  Death's Dominion, Unearthed's Guild Hall and the Fallout fork need the same ones.
- **Off until a mod asks for it.** Nothing changes for vanilla or for a profile without such a mod; the replay
  cases stay identical after every step (CLAUDE.md).
- **Data names behaviour.** Tables and the manifest name what to use (a generator, a sprite mode, a quest); the
  code is a named behaviour in the engine or in the mod's native code.
- **Saves:** vanilla characters stay byte for byte 1.14d's. What the Darkening adds to a character (its quests,
  Hellfire progress) is kept by name beside the `.d2s`, like `<name>.mods` (docs/MODDING.md).

## The pieces, in build order

Each step is one PR with its check.

| # | Piece | What it does | Check |
|---|---|---|---|
| D1 | The mod in the engine's format | The Darkening repo's `build.py` writes the pack the engine loads: `manifest.json` with its four classes, patch tables in `patches/base/`, `strings/*.json`, `animdata/*.txt` | A profile with the mod starts; `-modreport` lists it with no errors; the Warrior, Rogue, Sorcerer and Monk are on the create screen |
| D2 | Whole-sprite units | A class or monster can be drawn from whole-body DC6 sprites per mode and direction instead of COF layers; for players the set is picked from the worn gear (Diablo I's rule: armour weight, weapon and shield class). Exact fractional animation rates (n frames every m ticks; Diablo I's 20 fps is 4 every 5) | A Diablo I Warrior made and played in the Rogue Encampment: stands, walks, runs, attacks, casts, gets hit and dies in 8 directions, the set changing with his armour; a Diablo I Zombie as the test dummy |
| D3 | Places outside the acts | A mod adds levels that belong to no act chain: reached by a named way in (a portal object, a door, stairs), with a town flag per level (safe, townsfolk, no combat) instead of the act's town, and its own way back | From the Rogue Encampment through a portal to a test town and back, in single player and a TCP/IP game; town rules hold there |
| D4 | The Diablo I tile layer | A level drawn from the converted CEL, MIN and TIL files, with SOL collision on Diablo II's grid (one Diablo I square is 2 x 2 sub-tiles), its own palette's lower half and colour cycling | Old Tristram drawn, lit and walkable, matching `render_town.py`'s picture; the Caves' lava cycles |
| D5 | Native mod code | The mod's own compiled code, loaded through a versioned C interface (docs/ARCHITECTURE.md §4, milestone E5): it registers behaviours by name | A test mod's native behaviour is called; a missing or wrong-version library stops the game with a message naming the mod |
| D6 | Diablo I's levels | Its fixed layouts (DUN) and its dungeon generators (Cathedral, Catacombs, Caves, Hell, Hive, Crypt) as the mod's native behaviours, so levels are random the way Diablo I's are | For a seed, each generator's layout matches Diablo I's for the same seed; stairs connect the 16 levels and Hellfire's 8 |
| D7 | Monster AI and spells by name | Diablo I's AI routines, spells and missiles as named behaviours that monstats, skills and missiles rows name | Each Diablo I monster's AI in a scripted test; each spell cast and hits |
| D8 | Quests by name | A mod defines quests with named states and triggers (talk, kill, pick up, enter a level, use an object), kept by name per character; the quest log gets a tab per mod, so the Darkening's quests have their own page beside Acts I to V | The Butcher quest given, done, rewarded, saved and loaded; it shows on the Darkening tab, and a vanilla character's log is unchanged |
| D9 | Diablo I's interface | Talk boxes with scrolling speech, the text-menu shops, Cain's identify, item boxes and ground labels in Diablo I's look; the classic inventory option (the Darkening repo's PIPELINE.md, decision 6) | Every Tristram townsperson talks and trades through Diablo I's screens; an item's box matches Diablo I's |
| D10 | Content switches | A host setting that leaves out rows a mod marks (the `hellfire` mark): Hellfire's quests, townsfolk and places, with its progress kept, never cleared | A Hellfire-off game shows no Hive, Crypt or Hellfire townsfolk; the same character's Hellfire progress is back in a Hellfire-on game |

Status: D1, D2, D3 and D5 are done (2026-12-05); D5's interface has the behaviours `place.enter` and `level.generate`, and D7 adds the kinds its Diablo I code needs. D6 is done (2026-12-05): Diablo I's 16 dungeon levels and Hellfire's 8, made for the game's seed by Devilution's own generators (the Darkening's native code, under the Sustainable Use License, the owner's choice), linked by their stairs from Old Tristram down; level 15's stairs to 16 wait on Lazarus (D8), as do the ways up to town, and the Hive and Crypt are entered by a way in from Old Tristram until the Darkening has Hellfire's Tristram (the Darkening's native/README.md). D4 is done: Old Tristram drawn, lit and walkable from Diablo I's pillars, in Diablo I's own colours with Diablo I's light, and the Caves' lava cycling (the palette layer, D4b, with SDL presenting; without SDL the pillars use their nearest Diablo II colours). Still to come on the layer: Diablo I's see-through walls and the automap. D2's whole-sprite monsters need only data on the same engine change (a one-layer COF and `.dc6` files); the Diablo I Zombie waits on the Darkening's monster rows (held until D7). Diablo I's 20 frames a second are written as Diablo II speed 205 (204.8 exactly; one frame in 1,280 early, and every animation restarts long before), so no fractional rate was needed. D7 so far (2026-12-05): the engine's `level.populate` and `monster.ai` kinds; Diablo I's monsters placed by Devilution's own `InitMonsters` for the game's seed, drawn from their own rows and sprites, and thinking with Diablo I's own AI routines (`MAI_*`) on their level rebuilt from the seed; ranged and casting monsters fire Diablo's missiles as missiles.txt rows on Diablo II's own missile functions (monstats MissA2/MissS1, the monster's damage for that mode as Diablo's element, Diablo's art read as `.dc6`, engine/patches/0026); the decision (2026-12-05): Diablo II's own functions wherever they match Diablo's behaviour, native code only where they don't. The players' spells whose Diablo II model is their behaviour (15: Firebolt, Fireball, Elemental, Immolation, Charged Bolt, Lightning, Chain Lightning, Fire Wall, Flame Wave, Lightning Wall, Ring of Fire, Inferno, Nova, Flash, Holy Bolt) cast and hit, checked with `-testuse` (engine/patches/0027). Skills run in a mod's native code (`skill.cast`, engine/patches/0029): the Darkening's Healing, Heal Other, Teleport and Phasing do. Still to come in D7: more native skills, and native missile behaviours, for the rest (the other spells and class skills, the Runes, Guardian, Apocalypse, Blood Star; lightning chains, acid puddles, Diablo's and Lazarus's spells), listed in the Darkening's deferred.txt.

After D10 the work is the mod's content on these pieces: every quest (cut ones included), the Uber bosses, the
twenty drafted spells, balance.

## Where the code goes

- D2, D3, D4, D8 to D10 are engine features: `engine/patches/` for the game source, `engine/platform/` for new code,
  each listed in docs/DIFFERENCES.md.
- D5 is the engine's native mod interface, general.
- D6 and D7's Diablo I code (generators, AI, spells) is the Darkening's own native code, in its repository, built
  against D5's interface. Ported from Diablo I's behaviour as the Darkening repo records it; any code taken from
  DevilutionX only after checking its licence (docs/ARCHITECTURE.md §7).

## What it needs to be built and checked

- The engine's MSVC 2022 x64 build (docs/X64_LINK.md), under msvc-wine in the cloud or Visual Studio on the
  owner's PC, and runs under Wine with the owner's 1.14d files for the checks (docs/X64_RUN.md).
- The converted Darkening art from the owner's Diablo I files, kept on his machine, never committed.
