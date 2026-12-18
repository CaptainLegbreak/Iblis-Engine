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

D8's plan, written before its code: docs/QUESTS.md (2026-12-07).

The owner's interface ruling (2026-12-07; the Darkening's README, "The interface by place"): in the Darkening's places every class
sees Diablo's screens where Diablo has one, the four Diablo classes all of them; in the acts the four see Diablo II's where
one fits (their spellbook and spell list stay Diablo's). The engine side is a place's `"ui": "diablo"` with its mod's
`"uiArt"` (engine/patches/0075, the character sheet first); D9 and the Darkening's AUDIT 2.8 list the screens that follow
(the control panel, the inventory, the spell list, item boxes and labels, the quest log, the automap, the game menu).
Diablo's control panel goes in steps: (1) drawn, with its flasks, in place of Diablo II's (0079); (2) the belt's first
two rows in its eight slots, drawn and clicked (0080), with the keys 5 to 8 and a Diablo class's eight slots without a belt (0082); (3) its six buttons (CHAR, QUESTS, MAP, MENU, INV, SPELLS; 0083) and the
level-up button (0084); (4) the spell button (the right hand's spell; 0085) and the text area (0086). Diablo's inventory follows (0087: the class's
classic panel and layout from the mod's `"inventoryTable"`). Diablo II's keys
work as before (C, I, T, Q, Tab, the belt's 1 to 4). The world around Diablo's screens is drawn as at every other
size in the default fullscreen (SDL) layout; 1.14d's own 800 x 600 renderers (`-nosdl`) leave it out beside an open
panel, as stock does.

Status (2026-12-16): D1 to D7 are done. D8 and most of D9 are built: the quest events, Diablo's quest log, quest box and
first-visit lines, the townsfolk's talk and all of Diablo's stores, with the quests' own code in the Darkening
(its docs/AUDIT.md 3.1 lists each quest and what still differs). Skipped for now from D9 (owner, 2026-12-15): Diablo's item
boxes, ground labels and gold box. D10 is built (2026-12-18, the owner's request): engine/patches/0435's mod settings, the Darkening's "hellfire" setting read by its native quests (its README, "What is in this repository"). How the steps went:

D1, D2, D3 and D5 are done (2026-12-05); D5's interface has the behaviours `place.enter` and `level.generate`, and D7 adds the kinds its Diablo I code needs. D6 is done (2026-12-05): Diablo I's 16 dungeon levels and Hellfire's 8, made for the game's seed by Devilution's own generators (the Darkening's native code, under the Sustainable Use License, the owner's choice), linked by their stairs from Old Tristram down; level 15's stairs to 16 open with Lazarus's death, the ways up to town as each character reaches them, and the Hive and the Crypt by their quests from Hellfire's Tristram (all since 2026-12-08, D8). D4 is done: Old Tristram drawn, lit and walkable from Diablo I's pillars, in Diablo I's own colours with Diablo I's light, and the Caves' lava cycling (the palette layer, D4b, with SDL presenting; without SDL the pillars use their nearest Diablo II colours). Diablo I's see-through walls followed (engine/patches/0173, 2026-12-09). The places' own automap followed (engine/patches/0309, 2026-12-10). D2's whole-sprite monsters need only data on the same engine change (a one-layer COF and `.dc6` files); the Diablo I Zombie waits on the Darkening's monster rows (held until D7). Diablo I's 20 frames a second are written as Diablo II speed 205 (204.8 exactly; one frame in 1,280 early, and every animation restarts long before), so no fractional rate was needed. D7 so far (2026-12-05): the engine's `level.populate` and `monster.ai` kinds; Diablo I's monsters placed by Devilution's own `InitMonsters` for the game's seed, drawn from their own rows and sprites, and thinking with Diablo I's own AI routines (`MAI_*`) on their level rebuilt from the seed; ranged and casting monsters fire Diablo's missiles as missiles.txt rows on Diablo II's own missile functions (monstats MissA2/MissS1, the monster's damage for that mode as Diablo's element, Diablo's art read as `.dc6`, engine/patches/0026); the decision (2026-12-05): Diablo II's own functions wherever they match Diablo's behaviour, native code only where they don't. The players' spells whose Diablo II model is their behaviour (15: Firebolt, Fireball, Elemental, Immolation, Charged Bolt, Lightning, Chain Lightning, Fire Wall, Flame Wave, Lightning Wall, Ring of Fire, Inferno, Nova, Flash, Holy Bolt) cast and hit, checked with `-testuse` (engine/patches/0027). Skills run in a mod's native code (`skill.cast`, engine/patches/0029): the Darkening's Healing, Heal Other, Teleport and Phasing do. Native missile behaviours (`missile.move`, engine/patches/0033, 0037, 0039, 0041, 0046) then gave the rest: the Charged Bolt's wander, Lightning's chain, the five Runes, Guardian, Apocalypse, Blood Star and Bone Spirit, with their life costs; every spell the Darkening ships casts and hits (the sweep below). Still to come in D7: the class skills that aren't spells, acid puddles, Diablo's and Lazarus's spells, and Sentinel and Mind Mace once the owner gives their numbers, listed in the Darkening's deferred.txt.

After D10 the work is the mod's content on these pieces: every quest (cut ones included), the Uber bosses, the
twenty drafted spells, balance.

## Where the code goes

- D2, D3, D4, D8 to D10 are engine features: `engine/patches/` for the game source, `engine/platform/` for new code,
  each listed in docs/DIFFERENCES.md.
- D5 is the engine's native mod interface, general.

D7's spell sweep (2026-12-06): every spell the Darkening ships (32; Sentinel and Mind Mace wait on the owner's numbers,
Stone Skin on a model), each cast twice at a stunned skeleton with `-testuse` after two Healings (`-profile darkening
-testlevel 38 -testdummy 2 -testskills 5`, spell level 5), from the life drops `-modlog` records and the native
behaviours' own lines, screens checked by eye. Every damage spell hits; the rest do what they do. The sweep found two
engine regressions from the Warlock port's table changes, both fixed: missiles.txt's plain Range (0042; every missile
of a mod profile ended as it was made, #199) and skills' calc1 (0045; Charged Bolt and Inferno made nothing, #203).

| Spell | Result |
|---|---|
| Rage | the caster's blood boils for 370 frames (+2, +1.5 and +2 strength, dexterity and vitality a level), then the fatigue |
| Guardian | hits: 6 drops, 248 life in two casts |
| Rune of Fire | hits: 1 drop, 37 life in two casts |
| Lightning Wall | hits: 95 drops, 364 life in two casts |
| Rune of Light | hits: 1 drop, 11 life in two casts |
| Rune of Stone | laid at the dummy, goes off and stones it (stunned; SkillState returned 1) |
| Ring of Fire | hits: 108 drops, 566 life in two casts |
| Rune of Nova | hits: 2 drops, 73 life in two casts |
| Rune of Immolation | hits: 2 drops, 889 life in two casts |
| Mana Shield | casts (Diablo II's Energy Shield with Diablo's terms) |
| Phasing | moves the caster 4 to 6 squares |
| Teleport | moves the caster to the point |
| Stone Curse | stones the dummy for 220 frames |
| Elemental | hits: 2 drops, 73 life in two casts |
| Healing | heals the caster (38 to 62 at level 5) |
| Heal Other | casts; it heals only another player, and the test has one player, so its heal is not shown here |
| Holy Bolt | hits: 2 drops, 85 life in two casts |
| Flash | hits: 2 drops, 37 life in two casts |
| Blood Boil | the same as Rage |
| Charged Bolt | hits: 4 drops, 22 life in two casts |
| Firebolt | hits: 2 drops, 23 life in two casts |
| Fire Wall | hits: 105 drops, 399 life in two casts |
| Inferno | hits: 18 drops, 42 life in two casts |
| Lightning | hits: 2 drops, 117 life in two casts |
| Bone Spirit | hits: 2 drops, 56759 life in two casts (a third of the dummy's life each) |
| Chain Lightning | hits: 2 drops, 12 life in two casts |
| Fireball | hits: 2 drops, 80 life in two casts |
| Flame Wave | hits: 104 drops, 1795 life in two casts |
| Blood Star | hits: 2 drops, 103 life in two casts |
| Immolation | hits: 2 drops, 70 life in two casts |
| Nova | hits: 2 drops, 76 life in two casts |
| Apocalypse | hits: 1 drop, 200 life in two casts |

- D6 and D7's Diablo I code (generators, AI, spells) is the Darkening's own native code, in its repository, built
  against D5's interface. Ported from Diablo I's behaviour as the Darkening repo records it; any code taken from
  DevilutionX only after checking its licence (docs/ARCHITECTURE.md §7).

## What it needs to be built and checked

- The engine's MSVC 2022 x64 build (docs/X64_LINK.md), under msvc-wine in the cloud or Visual Studio on the
  owner's PC, and runs under Wine with the owner's 1.14d files for the checks (docs/X64_RUN.md).
- The converted Darkening art from the owner's Diablo I files, kept on his machine, never committed.
