# Iblis: Resurrected

Iblis: Resurrected is D2R and Reign of the Warlock carried back to 1.14d: the first mod in the release order and the
base the other Iblis mods stack on (Iblis Engine, then Resurrected, then Equilibrium). This page is its plan: what the
mod is, how it is built, and its steps. The Warlock's own port has its page, docs/WARLOCK_PORT.md.

## What it is (the owner's rulings)

- **Baseline:** D2R 3.3's code (build 93847) with every table at 3.4 (2026-12-03). Where the tables and the patch
  notes disagree, the tables win.
- **Game rules:** Warlock-mode tables only: with the mod on, everything plays as D2R 3.4's Reign of the Warlock mode
  ("rotw everything", owner, 2026-12-08), through its manifest's `"d2rMode": "rotw"` (docs/MODDING.md, "D2R's game
  mode"); wherever D2R's data or code has a Reign of the Warlock version and an expansion one, the mod takes the first. Terror Zones work offline. Diablo's clone stays the classic event.
  Ladder-only runewords are available everywhere, except on a realm server, where ladder exclusivity is a toggle
  (default season 0). The Chronicle is saved per profile.
- **Bugs:** a bug that is a tradition stays (the ethereal socket bug, the strength trick, slowing Baal, teleporting
  behind walls, the Andariel and Duriel quest bugs); a bug that hurts the player goes; a bug that helps becomes real
  code; an exploit is patched. The Gloam bug is fixed (Equilibrium keeps Gloams dangerous).
- **Conveniences:** auto gold, a gem/rune/material tab, an advanced stats screen, item level and socket display, a
  ground-label toggle, controller support, stash tabs and a loot filter.
- **Balance:** D2R's numbers come with its tables. Equilibrium, the next mod in the stack, is where the project's own
  balance goes.

## How it is built

The mod holds Blizzard's tables and art, so it is never committed: `tools/resurrected_tables.py` builds it on the
player's machine from the player's own D2R and 1.14d files (`--d2r` D2R's `data/global/excel` as text, `--base`
1.14d's tables: `-modlog` writes each table a profile's mods patch to `ModMerged\`, so a mod with a
patch of just `*row` / `1` for every table, and a game started, gives them all), and
`tools/resurrected_art.py` and `tools/resurrected_sounds.py` add its art and sounds (docs/WARLOCK_PORT.md has their
command lines). Every table goes in as patch tables (docs/MODDING.md "Tables"): D2R's new rows as base patches, its
changes to 1.14d's rows as update patches by row, so Equilibrium and other mods can patch over them field by field.
Its edits of its own new rows go in their base patch rows, by name (`tools/mod_fold_rows.py`, run at the end), so it
loads the same after other mods that add rows.

What can be carried depends on the engine: a row that names a function, a property, a skill or a column 1.14d's code
lacks needs that code first. The tool leaves such a field as 1.14d has it and lists it in its report, so nothing in
the mod points at code that isn't there.

## Steps

| Step | What | State |
|---|---|---|
| R0 | The Warlock and the systems Reign of the Warlock brought: the class, his skills and demons, his items, the Colossal Ancients, Terror Zones, Sunder charms, Worldstone Shards, the shared and 10x10 stash, offline Diablo Clone and Pandemonium | done in large part (docs/WARLOCK_PORT.md, engine/patches 0018-0115) |
| R1 | D2R's changes to 1.14d's item rows: runewords, uniques, sets, set items, base items, affixes, gems, item types | done: below |
| R2 | D2R's new item content: the runewords of patches 2.4 and 2.6 past 1.14d's rows, the set upgrade and other cube recipes, the new magic affixes and automods | done (below): every new row the game can carry, with the code they needed (0132, 0133, 0135, 0147); D2R's own switched-off rows stay out (2026-12-10) |
| R3 | D2R's skill changes on the seven classes (patch 2.4 and 2.5's skill rework: skills.txt's mechanics and numbers, skilldesc) | done (below): 132 player skills and 28 monster skills as D2R has them, none held, with the code 0177-0208 brought; skilldesc waits for D2R's strings (R6) (2026-12-10) |
| R4 | Mercenaries and monsters: D2R's hireling rework (2.4), monster changes, its new AI and monster columns | done (below): the tables, the hireling columns (0205) and AI params (0206); `aip4` inert |
| R5 | Conveniences: the gem/rune/material tab, the advanced stats screen, item level and socket display, the loot filter, the Chronicle | engine code; done: the shared stash, auto gold, item level and socket display (0209), the gem, material and rune tabs (0210, 0211), the Advanced Stats page (0212, 0213), the loot filter and its screen (0214, 0217), the Chronicle's record and screen (0215, 0216) |
| R6 | Strings and art for all of the above (D2R's legacy-mode item art and its text) | built on the owner's PC (below): every item, missile and overlay picture the tables name, the sounds (the Worldstone Shard's extracted), the strings (2026-12-10) |

## D2R's gaps (docs/D2R_GAPS.md, 2026-12-10)

The owner asked for everything in docs/D2R_GAPS.md to be ported, in its order (2026-12-10). Each step's state is kept
there.

- **Hell area levels:** D2R renamed levels.txt's monster level columns (`MonLvl`, `MonLvl(N)`, `MonLvl(H)`, `MonLvlEx`,
  `MonLvlEx(N)`, `MonLvlEx(H)`). `resurrected_tables.py` reads them under 1.14d's names (`D2R_RENAMED_COLUMNS`), so the
  16 Hell areas D2R raised to 85 have it, and the Colossal Summit has D2R's levels.
- **Terror Zones on:** the mod's manifest says `"terrorZones": true` (written with `--desecrated`), so Terror Zones,
  Heralds and the Shards' drops need no `-terrorzones`; `-noterrorzones` turns them off.
- **Monster columns:** `nopreventmonsterheal`, `CannotHerald`, `CannotDesecrate` and `ShieldBlockOverride`, as engine
  columns the tool writes (`ENGINE_INT_COLUMNS`, engine/patches/0218).
- **difficultylevels:** D2R's new columns are 1.14d's fixed numbers made data, but for the Fire Enchanted explosion,
  now an engine column (engine/patches/0219).
- **Skill delays:** D2R's `globaldelay` is written as 1.14d's `delay`, its `localdelay` (a cooldown per skill) and
  charstats' `MinimumCastingDelay` as engine columns (engine/patches/0220). Meteor, Blizzard and the rest now cool down
  on their own instead of sharing one delay, as in D2R since 2.4.
- **Always-hit and charges:** skills.txt `alwayshit` (Impale) and `prgchargesconsumed` (finishers take one charge) as
  engine columns (engine/patches/0220).
- **Stop functions:** skills.txt `srvstopfunc` (Whirlwind) as an engine column (engine/patches/0222).
- **Potions by class:** charstats `HealthPotionPercent` and `ManaPotionPercent` as engine columns (engine/patches/0223):
  the Warlock gets 150% and 200%.
- **No Town Portal from the Colossal Summit:** levels `PreventTownPortal` as an engine column (engine/patches/0224).
- **Consume bonuses:** monpet.txt's consumestat/consumepar/consumecalc as monstats engine columns (engine/patches/0225).
- **Bind Demon's superuniques:** monpet's 22 superunique rows as superuniques engine columns; the gate reads the base
  level (engine/patches/0226).
- **Terror Zone schedule:** D2R's own (SHA-1 of the window's time and the file's seed, weighted so a zone never comes
  twice running), in place of the engine's shuffle.
- **Unique drop conditions:** uniqueitems `DropConditionCalc` (the PreCrafted Sunder charms in Hell only;
  engine/patches/0227).
- **Shard classes:** treasureclassex `QuestFlagEx` (as a condition) and `noAlwaysSpawn` (engine/patches/0229).
- **Summons' bodies:** monstats2 `SpawnUniqueMod hidedead` as the engine's `SpawnUniqueState`, and the state's
  `hidedead` flag as `hide` (engine/patches/0230).
- **Show Items toggle:** `-showitemstoggle` (engine/patches/0221), D2R's "Item Name Display: Toggle"; hold is the
  default, as in D2R.

## R6: the whole mod, built on the owner's PC (2026-12-10)

The mod was built on the owner's PC from his own files, in his build folder (`Diablo Mod\iblis-resurrected-build`).
It went to `D:\Diablo II\Mods\iblis-resurrected` with a profile of its own (`Profiles\resurrected.txt`) and the
engine of main at #463 as `IblisEngine64-resurrected.exe` (nothing of his replaced). The commands, with `E` the D2R
3.4 extract's `data` folder, `R` the IblisRoW mod's `data\global` and `FX` the rebuilt Warlock effects (below):

    python3 tools/resurrected_tables.py --d2r E/global/excel --base TABLES_114D --out OUT --token WK
        --strings E/local/lng/strings --armor R/excel/armor.txt --row-excel R/excel --row-excel FX/excel
        --legacy-ui E/global/ui --row-ui R/ui --desecrated E/hd/global/excel/desecratedzones.json
    python3 tools/resurrected_art.py --chars R/chars/wk --out OUT --ui R/ui --select WK_CREATE_SCREEN --items R/items
        --base TABLES_114D --legacy FX --legacy R --legacy E/global
    python3 tools/resurrected_sounds.py --sounds E/global/excel/sounds.txt --base TABLES_114D --mod OUT
        --sfx E/global/sfx --sfx E/hd/global/sfx --sfx E/local/sfx --voice warlock:necromancer
    python3 tools/mod_zip.py OUT Mods/iblis-resurrected.zip

- **One zip, the one exe (the owner, 2026-12-16):** the mod is installed as `Mods\iblis-resurrected.zip`, like the
  Darkening, and played with the game folder's own `IblisEngine64.exe`: its Mods screen picks the profile
  (`Profiles\resurrected.txt`, or any profile with `iblis-resurrected` in it). `tools/mod_zip.py` packs the folder (no
  Zip64; files whose names differ only in case are packed once when their bytes agree). The manifest gives the
  Mods screen its name, `engine` range, kind, author and description. The separate `IblisEngine64-resurrected.exe`
  and its launcher are retired (R18, moved to `_old`).

- **TABLES_114D:** 1.14d's tables, from `-modlog`.
- **WK_CREATE_SCREEN:** the Warlock's eight create-screen files, taken from the earlier Warlock build
  (`Mods\iblis-warlock.zip`).
- **What the tools gained for it (Claude, 2026-12-10):**
  - **`resurrected_art.py --legacy`:** the classic art the tables name that 1.14d's tables don't (items' inventory
    and drop art, missiles' CelFile, overlays' Filename), from D2R's own legacy files first, then IblisRoW's. It
    lists what none has.
  - **`resurrected_tables.py --row-excel`:** where D2R's rows name art its legacy files lack, IblisRoW's tables'
    art cells, by key, over D2R's:
    - `invbbb`, `invmsk` and `invdgr` for new uniques and set items (IblisRoW's `invarsaldiablolos` and the others);
    - Miasma Chains' `ChainLightning` (IblisRoW's `miasmachains`).
  - **`resurrected_sounds.py`:** items' dropsound and usesound.
  - **Later (Claude, 2026-12-11, on the owner's word that IblisRoW's Warlock effects are the baseline):**
    `--row-excel` also takes how IblisRoW draws its Warlock effects: missiles' frame counts, loops, directions, blend,
    light, show delay (`InitSteps`) and client-only `ExplosionMissile` (not `Size`, speed, range or params, which
    play); overlays' frames, offsets, heights, blend, light and directions (not `Trans` 8, which 1.14d's renderer
    hasn't); the skills' and states' `castoverlay` (the per-hex casts and enchants, the Cleave cast); and its seven
    overlay rows D2R hasn't. Before, the mod drew IblisRoW's art with D2R's rows: the sigils as 2 frames of 16,
    Miasma Bolt in 1 direction of 16, Eldritch Blast's nova as 32 directions of 1. And `--legacy R` goes before
    `--legacy E/global`, so where both have a file IblisRoW's own render is taken: nine of them, among them
    Apocalypse's overlay, the Hex Purge explosion, Surge's hex burst and Bind Demon's tether, were D2R's placeholder.
  - **Rebuilt Warlock effects (Claude, 2026-12-11, the owner's direction):** `FX` is the owner's folder of the
    Warlock's effects rebuilt from D2R's own particle files (simulated layer by layer, drawn in the classic camera),
    each approved by him before it goes in (`Diablo Mod\IBLIS_WARLOCK_RENDER\resurrected_fx`, private: the art is
    made from D2R's). It goes first to `--legacy` and last to `--row-excel`, which may now be given more than once (a
    later folder's cells win); its `excel/overlay.txt` holds only the key and the columns it changes. A row it has that
    neither D2R nor IblisRoW has is added as a new row, with its columns set and the rest empty (2026-12-17: Psychic
    Ward's own cast, `warlock_psychicward_cast`, which `excel/skills.txt` makes Psychic Ward's `castoverlay`). First: the fire
    cast (`warlock_fire_cast_1`), with the classic fire cast's light (radius 1 to 9, 255/178/64), as D2R's effect
    carries a light of its own.
- **What it gave:**
  - 109 art files, every one the tables name;
  - 49 item files and the Warlock's 4135 character files and 31 UI files;
  - 281 sound rows with 249 files converted, and 30 HD-only ones playing 1.14d's own;
  - 4597 files, 155 MB.
- **The Worldstone Shard's drop sound** (`item_worldstone_shard_hd`): its file is its own, shared with no other item's
  drop sound in D2R's sounds.txt, and the first extract hadn't taken it.
  - The owner's ruling (2026-12-10): "just extract and apply it".
  - It was extracted from his D2R 3.4.95032 with his `d2r_extract.py` (prefix
    `data/hd/global/sfx/item/item_worldstone_shard_hd.flac`) and converted as the sounds tool converts (16-bit,
    22,050 Hz, mono) to the mod's `data\global\sfx\item\item_worldstone_shard_hd.wav`, which its row names.
  - A later build takes it by extracting `data/hd/global/sfx/item/` and passing that extract's `data/hd/global/sfx`
    as another `--sfx`.
  - D2R's deliberate `none` stays silent.
- **Checked:** its tables, strings and UI art, brought to the test rig, load and play (Druida in town, the Chronicle
  and loot filter screens open).
  - Without the UI art, entering the game crashed drawing a skill icon. Druida's buttons hold Warlock skills, and the
    manifest names his icon file, so the mod is never used without its art.
  - With it, those buttons draw his icons.
  - The copy on D: matches the build (file count and bytes).
  - Not played on the owner's PC.

## R1: D2R's changes to 1.14d's item rows

`resurrected_tables.py` compares each 1.14d row of runes, uniqueitems, setitems, sets, gems, magicprefix,
magicsuffix, automagic, weapons, armor, misc, itemtypes and cubemain with D2R's row of the same key (by key and its
occurrence: magicprefix names "Sturdy" three times), and writes every field that differs as an update patch by row
(`*row`), merged with the tool's other update patches of that table.

- **Property slots** (a code with its parameter, minimum and maximum: uniques' prop1-12, runewords' T1Code1-7, sets'
  PCode and FCode, set items' prop and aprop, gems' mods, affixes' mod1-3) go whole: a slot whose new code is no
  property of the game (1.14d's or one the mod adds) or whose parameter names no skill keeps 1.14d's slot. D2R's
  property groups (`eternity-update`, Piercerib's `roguesbow-affix1`) are properties of the mod: see "Property groups".
- **Item types and items** a field names must be in the game; a field naming one that isn't keeps 1.14d's value.
- **Left as 1.14d has them**, until the code behind D2R's meaning is ported: `pSpell` (D2R numbers its item spells its
  own way: its 10 is a herb, 1.14d's a fireball), `quest` (the Soulstone's quest number), `special`; and presentation,
  which R6 takes: art (invfile, flippyfile, transforms), sounds, text keys and the item-spell descriptions; and
  `version`, which would make a classic item expansion-only.

What it carries with D2R's 3.4 tables: 21 runewords (new bases: Insight and Eternity on bows, Obedience, Infinity and Pride on spears; Eternity's
new numbers; the runewords D2R
completed in 1.14d's empty rows: Authority, Flickering Flame, Mist, Obsession, Pattern, Plague, Unbending Will, Void,
Wisdom), 30 uniques (patch 2.4's buffs: Griswold's Edge, Executioner's Justice, the Atlantian, ..., and Piercerib's bow skills), 7 set items and 15
sets (2.4's set bonuses), 36 weapons (throwing weapons' stacks, vendor lists, sockets), 54 armours (shield and boot
damage), 9 misc items and 6 item types (D2R's sword, knife, spear and polearm groups).

## R3: D2R's changes to 1.14d's skill rows (started 2026-12-09)

The owner's aim (2026-12-09): the mod carries D2R's balance changes up to 3.4, the skills' among them. 1.14d's player
skill rows differ from D2R 3.4's in 154 rows once blank-against-0, spacing and the client-only columns are set aside
(126 of the seven classes' skills, 28 monster and other rows; 274 rows differ in `leftskill`, 260 of them blank
against 0, which means the same). `resurrected_tables.py` takes them in steps:

1. **Numbers only** (`skill_changes`). A player skill row whose changes are all in columns the engine reads the same
   way for every skill is written as D2R has it, as an update patch by row:
   - mana;
   - damage, elemental damage and their synergies;
   - to-hit;
   - the passive and aura stats with their formulas;
   - the aura's length and range;
   - the AI's use;
   - the delay.

   A formula or stat naming what the game lacks keeps the row as 1.14d has it. With D2R's 3.4 tables this takes 23
   rows:
   - Amazon: Fire Arrow, Poison Javelin, Immolation Arrow, Freezing Arrow, Valkyrie;
   - Sorceress: Fire Bolt, Enchant, Meteor;
   - Necromancer: Clay Golem, Revive;
   - Paladin: Resist Fire, Thorns;
   - Barbarian: Bash, Taunt, Stun;
   - Druid: Arctic Blast, Fire Claws;
   - Assassin: Tiger Strike, Shadow Warrior, Blades of Ice, Death Sentry, Shadow Master, Royal Strike.

   The summons' new pierce bonuses (Valkyrie, Clay Golem, Revive, the shadows, Death Sentry) come with them.
2. **The rows whose params or calcs changed** (109 player skills): a param or calc means what the skill's own
   functions make of it, so each waits for its functions to be checked against 1.14d's, class by class. A checked
   row is listed in the tool's `SKILL_CHECKED` with the reason, and every change of it is taken, with D2R's
   Param9-Param20 and calc5-calc10 as engine columns. The client's functions (`cltstfunc`, `cltdofunc`) stay
   1.14d's: the client steps take them with their code.
   - **Amazon (2026-12-09): 11 of 15 taken.**
     - Inner Sight: param5 is the aura's range.
     - Power Strike, Charged Strike, Lightning Strike, Exploding Arrow and Plague Javelin: param8 is the synergy,
       and Lightning Fury leaves the lightning synergies.
     - Guided Arrow and Strafe: calc1 and calc2 are each skill's damage bonus in both games, with the new synergies
       added.
     - Fend: its changed params are read by no formula or function, so they do nothing, as in D2R's tables.
     - Dodge and Avoid: Param8 is how their animation plays (0 can't be left, 1 none, 2 can be left), read by D2R's hit
       reaction and mode code (engine/patches/0857).
   - **Amazon held (3), for code:**
     - Multiple Shot: D2R's server do 8 (`0x140557840`) puts calc5, Guided Arrow's synergy, into the arrows it makes.
     - Slow Missiles: its new aura stat `skill_missile_damage_scale` has no engine code.
     - Impale: a new aura state with slows, and client start 55.
   - **Sorceress (2026-12-09): all 13 taken.**
     - In 10 of them every change is a number the existing code reads the same way: durations, ranges, synergies,
       the hydra limit, and params no formula or function reads.
     - Three carry values only D2R's code reads, so they do nothing in the engine until that code is ported:
       - Fire Ball's and Hydra's new calc1;
       - Blaze's movement speed (a passive stat, without the passive state the engine needs to apply it);
       - Energy Shield's petmax and itemeffect.
   - **Necromancer (2026-12-09): 9 of 11 taken.**
     - Bone Armor: absorption, with the new synergies.
     - Weaken: the same damage cut, now growing with the level.
     - Bone Wall: calc2 now names params 3 and 4; 1.14d's `par34` names none, so it was 0.
     - Bone Spear and Bone Spirit: synergies.
     - Raise Skeleton and Raise Skeletal Mage: the pets' pierce, and the mages' minimum.
     - Confuse: its aura filter.
     - Iron Golem: its aura is now `item_attackertakesdamage` with elemental damage, plus pierce in passive stats 5-10.
     - Raise Skeleton's and Confuse's new calcs are read by no 1.14d function, so they do nothing in the engine.
   - **Necromancer held (2), for code:**
     - Blood Golem: new calc1-3 and param7, whose 1.14d readers weren't found;
     - Fire Golem: a corpse-explosion missile and calc2-4;
   Checked rows now also carry D2R's passive stats 6-14 as engine columns.
   - **Paladin (2026-12-09): 11 of 12 taken.**
     - Sacrifice: the life it costs now falls from 8% to 1% with the level.
     - Holy Bolt, Holy Fire and the other auras: synergies and damage.
     - Conversion: its chance.
     - Smite: calc2 is only reordered.
     - Fist of the Heavens and Conviction: generic columns. Conviction no longer needs a melee weapon.
     - Inert in the engine:
       - Charge's, Blessed Hammer's and the elemental auras' new params and calcs, read by none of their 1.14d
         functions. Checked against D2R's code (2026-12-11): Blessed Hammer's calc1 (par1) is read by D2R's
         concentration bonus (0x14033AE70: damage percent times calc1 / 8), which is 1.14d's
         `SKILLS_GetConcentrationDamageBonus` with param1 read directly: the same number.
   - **Paladin held (1), for code:**
     - Sanctuary: D2R moves its undead bonuses from aura stats to passive stats. The engine applies passive stats
       only with a passive state, which Sanctuary has none of, so taking it would drop the bonuses.
     - Corrected 2026-12-09: 1.14d's do 66 (Holy Fire, Holy Shock, Sanctuary, Conviction) already gives the caster's
       aura state the row's first five passive stats (SKILLS_ApplyAuraToSelf), as D2R's do 66 gives all fourteen. So
       Sanctuary's bonuses are data, and it is taken. Its param7 (D2R's proximity damage, as for the other damage
       auras' param6) is read by no 1.14d function.
   - **Barbarian (2026-12-09): 13 of 18 taken.**
     - The four weapon masteries: their new bases.
     - Shout and Battle Command: their durations; Battle Command's bonus becomes par3.
     - War Cry: its mana and damage.
     - Double Throw, Find Item and Berserk: new bases and synergies.
     - Howl: calc1 is written as ln12-par1 and gives the same values. Its calc2 and calc3 are ln34 and ln56. 1.14d's
       hit 17 reads those directly; D2R's (0x14045E810) reads them as calcs. Both read param2 as the level margin, so
       Howl now affects monsters up to 2 levels above the caster plus the skill level, instead of 1 (2026-12-09, a
       correction to the Barbarian entry).
     - Leap: its knockback radius; lineofsight is a generic column.
     - Whirlwind: its damage, 30% plus 5 a level.
     - Inert in the engine:
       - Leap's calc2 and param5.
       - War Cry's calc4.
       - Whirlwind's param3.
       - None of their 1.14d functions reads these.
   - **Barbarian held (5), for code:**
     - Double Swing and Frenzy: D2R gives them start functions 68 and 67.
     - Leap Attack: its new missile leapattack comes with missiles.txt.
     - Grim Ward: D2R's slowing and damage-resist aura stats need code, because 1.14d's terror curse (Ai/AiUtil.cpp)
       applies no stats. (Corrected 2026-12-09: the ward missile's do 14 runs the skill's do 30, 1.14d's curse,
       which applies the row's aura stats to the monsters around it. So D2R's stats are data, and Grim Ward is
       taken.)
     - Throwing Mastery: passive_mastery_noconsume needed D2R's code (taken with 0202, below).
   - **Druid (2026-12-09): 19 of 20 taken.**
     - The summons:
       - Raven, Plague Poppy, Spirit Wolf, Fenris and Grizzly: their new damage, synergies and pierce passives.
         The engine's D2GAME_SetSummonPassiveStats gives the passives to the pets, and its Sunder code reads them.
       - Spirit Wolf now deals cold damage through its passive stats.
       - Oak Sage: calc1 gives the same values from par3 as 1.14d's did from par1.
     - Maul, Fury, Rabies, Molten Boulder, Volcano, Twister, Shock Wave and Armageddon: numbers and synergies.
       - Fury rewinds to frame 70 (do 13 reads param2).
       - Armageddon drops a meteor every 6 frames (do 124 reads param4).
     - Cyclone Armor and Hurricane: restrict, a generic column.
     - Werebear: its numbers.
     - Inert in the engine:
       - Raven's calc3 (ln56, read by D2R's raven AI at 0x1405CCA50 as its hit count, which 1.14d's
         `AITHINK_Fn107_Raven` takes as the summon level, the same ln56) and Shock Wave's calc4. (D2R's dmg 7, 0x140453E30, evaluates the skill's calc4, ln12 for Shock
         Wave and War Cry, which equals 1.14d's param-by-level stun: no change.) Twister's calc2 is read since
         engine/patches/0241 (2026-12-11): Arctic Blast's synergy to its stun.
       - The creepers' changed params.
       - Werebear's param12. Its skill_concentration is read since engine/patches/0239 (2026-12-11): the bear state's
         stat is rolled as D2R does, so Werebear's attacks aren't interrupted.
   - **Druid: Spirit of Barbs, held for code until 2026-12-09, corrected (Claude).** It needs no code.
     - D2R's Barbs Aura swaps thorns_percent for item_attackertakesdamage evaluated as edmn, the same change it makes to
       Thorns, which was already taken. 1.14d's edmn (skillcalc 17) is EMin plus the level steps, shifted up by
       HitShift 8 and back down, so the aura gives a flat amount.
     - Spirit of Barbs' cleared params 3, 4 and 7 were Barbs Aura's percent for the description. Its new mindam columns
       are read by no 1.14d function for a summon. Do 119 reads PetMax and calc2 only.
     - Checked in play (2026-12-09) with a level 10 Spirit of Barbs (skill 246) and a TEST ONLY build, now removed:
       the spirit came with Barbs Aura at level 10 and its barbscontrol state, and the Druid's
       item_attackertakesdamage was 131. That is 32 + 7 × 9 + 2 × 18, D2R's number.
   - **Assassin (2026-12-09): all 19 taken.**
     - The traps and Blade Sentinel get their pierce and mastery passives. SKILLS_SummonSkillMonster gives these to the
       summoned trap.
       - D2R's Blade Sentinel row has `stat('item_pierce_cold_immunity'.accr` without its closing bracket. It's carried
         as D2R ships it.
     - Synergies lose Death Sentry.
     - Numbers: Dragon Claw, Dragon Tail, Dragon Flight, Blade Shield, Venom and the charge-ups' to-hit.
     - Written as calcs, same values:
       - Cobra Strike's calc1 and Dragon Flight's calc1 are the ln12 that 1.14d reads directly.
     - Inert in the engine:
       - Fists of Fire's and Claws of Thunder's param5: the freeze divisor, read only for cold.
       - Dragon Talon's and Dragon Tail's param8: read since engine/patches/0240 (2026-12-11), with Dragon Claw's and
         Dragon Flight's, as D2R's always-hit-with-charges.
       - Inferno Sentry's param3.
       - Quickness's itemeffect.
       - Mind Blast's calc1 and calc2: read since 2026-12-10 (engine/patches/0208), as D2R's do 51 reads them (the
         conversion chance and the base duration). With 3.4's tables they give 1.14d's values: par8, the Psychic
         Hammer synergy, is empty.
   - **Monster skills (2026-12-09): 24 of 28 taken.** The tool now writes monster rows (no charclass) by the same rule.
     - Generic columns: Kick's restrict, Unsummon's stsuccessonly and Left Hand Swing's finishing.
     - Behaviour as D2R:
       - Bestow gets ZakarumHeal's heal: calc1 and calc2, which do 96 reads.
       - SerpentCharge gets calc1 (ln34), Charge's damage.
       - CorpseCycler heals ln12 percent: hit 29 reads calc1.
     - Same values written differently:
       - the monster fire walls' calc1 (do 24's wall limit, 0);
       - PrimePoisonball's, Vine Attack's, BoltSentry's and mon death sentry's calcs;
       - Catapult Charged Ball's calc4: hit 38 already treated 0 as 1.
     - Cleared params that no formula or 1.14d function reads: Fire Hit, ZakarumHeal, Wake Of Destruction Sentry,
       Imp Inferno, Baal Corpse Explode, Imp Fire Missile, sentry lightning, MephFrostNova and Trap Nova.
     - Inert: SpiderLay's srvmissilea and CorpseCycler's calc2.
   - **Monster skills held (4), for code:**
     - MonFrenzy and BloodLordFrenzy: start 67 and do 9.
     - VineCycler: D2R moves its mana from calc1, which 1.14d's do 33 reads, to calc2. (Taken with 0193.)
     - Barbs Aura: taken with Spirit of Barbs (above).
   - **D2R's start 67 and do 9 (2026-12-09, engine/patches/0177):** taken for Frenzy, MonFrenzy and BloodLordFrenzy.
     - In D2R's mode, each event frame of the swing is a hit, and a hit adds its Frenzy charge at once.
     - D2R's target filter (0x100003) isn't taken; 1.14d's 0x20003 is kept.
     - Checked in play (2026-12-09), with a Barbarian holding two hand axes (see DIFFERENCES.md):
       - two hits per swing, at frames 4 and 9;
       - a charge after a landed hit.
       - The monster Frenzies weren't seen in play.
   - **Double Swing takes start 68 (2026-12-09, engine/patches/0179).**
     - Start 68 is the start D2R also gives the Warlock's Cleave, already in the engine (0045). It applies calc3's attack
       rate to the swing.
     - 1.14d's client already sped Double Swing up through client start 27 and cltcalc1, but its server didn't.
     - 0179 adds D2R's step after the attack rate: the swing's events are timed again from frame 0
       (1.14d's D2GAME_SKILLS_RewindSkillEx), so the server's hits keep pace with the faster animation. This applies to
       Cleave too.
     - Checked in play (2026-12-09): attack rate 150 on each Double Swing.
   - **Multiple Shot (2026-12-09, engine/patches/0189):** do 8 now reads calc5, D2R's Guided Arrow synergy, as each
     arrow's damage percent. Checked in play: Guided Arrow at level 10 gives +120%.
   - **Solar Creeper's mana (2026-12-09, engine/patches/0193):** in D2R's mode the vine recycler reads calc2, as D2R's
     does. VineCycler is taken. CorpseCycler's calc2 is now its mana, which is 0 in D2R's table.
   - **Slow Missiles (2026-12-09, engine/patches/0196):** its new curse stat, skill_missile_damage_scale, now cuts the
     damage of the cursed unit's missiles, as in D2R.
   - **Impale (2026-12-09, engine/patches/0199):**
     - Its slow on the target is the row's auratargetstate. 1.14d's do 2 already applies that, and D2R's do 2 does
       the same.
     - What needed code was the attack rate D2R's start 7 gives the thrust (Param9, 30).
   - **Blood Golem (2026-12-09, engine/patches/0201): taken.** calc1 is do 56's life percent, so D2R's per-level life is
     data. calc2 and calc3 are the drain's percent and the owner's share, which D2R's event 23 evaluates; 0201 ports it,
     with its hostility test and LifeStealDivisor.
   - **Fire Golem (2026-12-09): taken.** Its mana, param5 and passive stat 4 are numbers 1.14d already reads. D2R adds
     calc2-4 and srvmissilea (monstercorpseexplode). No 1.14d function reads them for do 56. No D2R server reader was found
     either: not do 56 (0x14055C080), its pet setters (0x14055B040, 0x14055EF80, 0x14055FB50, 0x14055EC60), nor the event
     table. So they do nothing here; if a reader turns up later, it gets its own step.
   - **Throwing Mastery (2026-12-09, engine/patches/0202): taken.** Its masteries and pierce were already read on the
     thrown-weapon layer (0183). 0202 reads D2R's no-consume chance. Its replenish-on-crit (passivestat6) came with D2R's
     launch-time crits (2026-12-10, engine/patches/0207): a crit rolled as the throw leaves refills the stack.
   - **Leap Attack (2026-12-09, engine/patches/0203): taken.** D2R's start 41 and do 78. The player leaps at once, and the
     landing sends out the leapattack shock wave, which carries the skill's new damage. calc2 (par7) is read by no server
     function found. No R3 skill row is now held for code. Leap Attack's missile now comes with R5, but D2R rewrote its start 41 and do 78.
     - 12 rows remain held.
   - **R3 so far:**
     - 120 player and 24 monster rows taken.
     - 16 held for code: Multiple Shot, Slow Missiles, Impale, Blood Golem, Fire Golem, Sanctuary, Double Swing, Frenzy,
       Leap Attack, Grim Ward, Throwing Mastery, Spirit of Barbs, MonFrenzy, BloodLordFrenzy, VineCycler and Barbs
       Aura. (Frenzy and the two monster Frenzies were taken with 0177: 13 remain.)
3. **New function numbers on 1.14d skills**, each ported with its code:
   - Frenzy's server start 67 and D2R's server do 9;
   - Impale's client start 55 and its aura state;
   - the Inferno types' client start 54;
   - Holy Bolt's and Fist of the Heavens' damage 15;
   - Whirlwind's stop functions.
4. missiles.txt's 114 changed rows, the monster skills, and the descriptions (skilldesc, R6).
   - **R5, missiles.txt (2026-12-09):** 103 of 1.14d's rows differ in D2R. The tool now writes a changed row when every
     server-side column it changes is one any missile's code reads the same way (MISSILE_GENERIC: range, speed,
     damage, mastery and the like). 45 rows are written.
     - Ranges: D2R folds LevRange into a Range formula (`N + (lvl * M)`, equal to 1.14d's Range + LevRange times the
       level). The engine already compiles a Range formula (D2Common/DATATBLS/MissileTbls.cpp), and LevRange is cleared
       on those rows.
     - Client columns (the client functions and params, sounds, light) are left as 1.14d has them, as R3 does for
       skills. The client steps take them.
     - 44 rows were held for function checks. Their params, hit params or server functions change (param1 32
       times, param2 7, shitpar1/2 9, a damage function 2, a hit function 1, dparam 2).
     - **Checked (2026-12-09): 42 of the 44 taken** (MISSILE_CHECKED). 87 rows are now written.
       - Most cleared params belong to missiles no 1.14d server function reads params of: do 1 alone, and hits 8,
         18, 27 and 48.
       - The gas potions' param1: hit 2 reads the cloud's params, not the potion's.
       - The monster infernos: do 95 falls back to param2 only when calc1 is 0. Mon inferno sentry's calc1 isn't 0,
         and Horror Arctic Blast keeps its param2.
       - Same field in D2R: hits 1, 14 and 56 and do 32 / hit 25 read the same hit param or param in D2R
         (0x14045BC40, 0x14045E0B0, 0x140452CA0, 0x14045B530, 0x14045F4C0), so D2R's new values are data.
       - Magic Arrow's dparams are read by no 1.14d function. They're taken as inert, and D2R's use of them is a gap.
     - **Held (2):** holybolt and fistoftheheavensbolt. They take D2R's damage function 15 and a new hit param.
       Taken with engine/patches/0200 (2026-12-09): D2R's hit 7 and damage 15, so Holy Bolt and Fist of the Heavens
       hit demons as well as undead and pierce. All 89 of 1.14d's missile rows that D2R changes server-side are
       now written.

## R4 and the client columns: monsters, mercenaries, the world (2026-12-09, Claude)

The owner asked (2026-12-09) for every table change first, then one round of tests at the end. The tool's
`world_changes` and `client_changes` write the rest of D2R's changes to 1.14d's rows, as update patches by row. A cell
that names something the game lacks keeps 1.14d's value, and the tool lists it.

- **Monsters** (monstats: 41 rows):
  - the druid's summons' and the Spirit of Barbs' life and resistances;
  - the Blood Golem's damage;
  - the hirelings' AI params and `inventory`;
  - the sand leapers', Duriel's and the third ancient's own monster copies of Leap, Holy Freeze and Leap Attack
    (MonLeap, MonHolyFreeze, MonLeapAttack, D2R's new rows);
  - Baal's throne and tentacles not counted;
  - the minions' armour and experience.

  Name and description keys (`NameStr`, `DescStr`) are written only with D2R's string files (`--strings`), whose keys
  they are.
- **monstats2** (5), **monsounds** (25: their timings, and sounds the game has), **monumod** (3: constants for
  three mods, which 1.14d's handlers don't read), **superuniques** (2: the Dark Elder and the Cow King get their own
  monster rows, D2R's new ones).
- **The world**:
  - levels (19): Hell's unique packs, the Act 3 treasure levels emptied, the Worldstone Keep's temples at 120,
    and the Durance's quest flag 18;
  - lvlprest (4: Populate);
  - npc (6: the Act 5 vendors' quest prices);
  - states (6: curable and noclear; `skilldelay` keeps 1.14d's set and remove functions, which the skill delays
    still run on);
  - pettype (6; the hireable icon and the Shadow's name key are D2R's UI art and strings).
- **The mercenaries** (hireling.txt): D2R's whole table, 135 rows, in 1.14d's columns, in `data\global\excel`.
  - D2R's new rows are the Act 2 auras in every difficulty (Ids 30-35) and the Frenzy Barbarian (Ids 36-38).
  - Changes to existing rows: the Rogues' third arrow skill, the new prices and the stat changes.
  - `HireDesc` is 1.14d's hiredesc code: the row's own, else the one 1.14d gives that mercenary's aura or skill.
  - D2R's new columns (2026-12-09, engine/patches/0205):
    - its per-element resistances are all alike, and they become 1.14d's single `Resist` and `Resist/Lvl`;
    - the resurrect price columns equal 1.14d's fixed formula (15, 2, 50000), so they need nothing;
    - `HiringMaxLevelDifference` and `equivalentcharclass` are engine columns, which 0205 reads.
  - Their AI params (2026-12-10, engine/patches/0206): D2R's Hireable AI reads monstats `aip1` as the range type (1
    ranged, 2 melee, 3 hybrid), `aip2` as the monstats skill slot of the basic attack and `aip3` as the mode of the
    basic attack without a skill (D2R 0x1405BEAC0, 0x1405BF6E0, 0x1405BF070), where 1.14d tests the class and only
    tells `aip1` 0 from not 0. Without 0206, D2R's tables would have sent the Rogue (`aip1` 1) into melee.
    `aip4` (whether the hireling's bonus damage applies to missiles) has no reader found yet, so it is inert.
  - The first version of this writer (#439) left 1.14d's SubType, Share, Resist, Resist/Lvl, weapon types and art
    columns empty. They now come from D2R's renamed columns or from 1.14d's row for that mercenary (fixed 2026-12-09).
- **The client columns** of the skill and missile rows the server passes took: 29 skill rows and 22 missile rows.
  These are client functions, missiles, sounds, overlays, `leftskill` and the client calcs and params.
  - Client starts 55 (Impale: its Param9 as the client's attack rate, matching the server's start 7) and 54 (the
    monster infernos) come with engine/patches/0204 (2026-12-09).
  - Held: missile client do 69 and 70 (corpseexplosion, vine beast death). These are D2R's timed versions of client do
    11, drawn on its own float clock (D2R 0x1401B69E0, 0x1401B6AD0), so 1.14d's do 11 stays until the client's visuals
    are ported.
- **Skill descriptions** (skilldesc, R6): written only with D2R's string files (`--strings`), since D2R's rows name
  its string keys. Without them, 1.14d's descriptions stay.
  - Run with the owner's D2R 3.4.95032 strings (2026-12-10, Claude): 219 of 1.14d's skilldesc rows written and 124 of
    D2R's description lines copied (`zz-d2r-lines.json`). D2R's line types 74-79 are the engine's since the Warlock's
    port. With the strings, 57 monstats rows are written in place of 41: the name and description keys come along.
  - A name key from D2R's other string files (`ui.json`, `mercenaries.json`, `levels.json`, `npcs.json`,
    `objects.json`) is looked up there too, and only that key is copied, into `zz-d2r-lines.json`. This brings the
    Desert Mercenary's and the Barbarians' D2R names (2026-12-10).
  - A description line's key must come from the copied files. The scrolls' and tomes' D2R line (`scrollbooktext`,
    "Quantity: %d of 20") stays out: 1.14d's line function 56 reads an item code there, so their 1.14d lines stay.
- **itemstatcost** (2026-12-10, Claude; `stat_changes`): 21 of 1.14d's rows.
  - Taken:
    - the description order (`descpriority`: the skill and aura lines move up two, the Sunder lines sit at 159);
    - `item_attackertakesdamage`'s event: being attacked in melee, not damaged, so thorns answer a blocked or missed
      swing too;
    - 16 send-param bits for skill_pierce and the masteries.
  - Kept as 1.14d has them, decided by Claude:
    - `descfunc` and `descval`. D2R writes nearly every line as function 19, its own string printed with the value,
      with the number inside the string ("%+d to Strength"). The engine keeps 1.14d's text for a stock key whose
      arguments differ (engine/patches/0020), so function 19 would print such a line without its number. 1.14d's
      function gives the same line.
    - damageresist's function 29 and percent strings: 1.14d has no function 29, so the line would vanish.
    - damagepercent's new line: 1.14d already shows enhanced damage from the item's min and max percent.
    - the resistances' `Save Bits` and `Save Add` (9 and 200 in D2R, 8 and 50 in 1.14d): saves made before would
      load with the wrong values.
- **Left for later:**
  - gems' letters, overlays' art paths, sounds' files and objects' art (R6);
  - misc's `pSpell`, which keeps 1.14d's numbering;
  - the shrine with no name, and inventory's Big Bank, which `--legacy-ui` already sets.

## R5: item level and socket display (2026-12-10, Claude)

The tool's manifest sets `showItemLevel` and `showMaxSockets` (engine/patches/0209, docs/MODDING.md).
- **Item level:** every item's tooltip shows "Item Level: N" above the Strength requirement.
- **Sockets:** an item with no sockets yet shows "Max Sockets: N", the most its type and level allow. This is what the
  cube's socket recipes and Larzuk can give it.
- **Decided by Claude:** 1.14d already shows "Socketed (N)" on a socketed item, so "socket display" was read as this
  most-sockets line. The owner may want another reading.
- **Wording:** both lines are English text written by the engine, with no string key, until R6 gives them keys.

## R5: the gem, material and rune tabs (2026-12-10, Claude)

The art is the owner's: the classic stash tabs made for his IblisRoW mod (D2R's
`mods\IblisRoW\IblisRoW.mpq\data\global\ui`), whose layout (`layouts\bankexpansionlayout.json`) gives D2R's 91
slots (35 gems, 23 materials, 33 runes) and the cube cover. `resurrected_tables.py --row-ui` copies the art into the
mod and writes the slots as the manifest's `advancedStash` (engine/patches/0210, docs/MODDING.md "Advanced stash").
The limit is 99, D2RLoader's `set_materials_limit`.
- **The Horadric Cube on these pages** (engine/patches/0211, 2026-12-10): it works as in D2R's Reign of the Warlock.
  The tool copies D2R's legacy `miniconvert` (from `--legacy-ui`) for its Transmute button.
- **The Withdraw button:** D2R's takes items from the previous season's stash, so it is left out.

## R5: the Advanced Stats page (2026-12-10)

D2R lists on it the stats its itemstatcost.txt marks with `advdisplay` (97 of them). The tool writes the column, an
engine column, and engine/patches/0212 adds the page.
- **Where it opens:** D2R has the page in HD only, and neither its legacy files nor the owner's IblisRoW mod have art
  for it. The owner chose a button on the classic sheet (2026-12-10). It sits at the sheet's foot, and the page is the
  classic font on a dark box.
- **What it lists:** each stat the player has, as the item line its description function writes.
- **Left out:** stats kept per layer (chance to cast, auras, reanimate).
- **Since 0213** (the owner, 2026-12-10, after a look at how other mods and games show such a page: PlugY's extra
  sheet pages, Project Diablo 2's and BH's 8 key, Diablo III's details list):
  - The **8 key** opens the page (and the sheet), turns it, and closes it after its last page, when the player has
    bound nothing else to 8.
  - The page opens **beside the sheet** when the right half of the screen is free; with the inventory, a store, the
    stash or the skill tree open it covers the sheet's middle, as before.
  - Lines come under **headings**: Speed, Offense, Defense, Recovery, Find and Other, by stat (strings
    `IblisAdvStatsSpeed` and the like, else English).
  - With the **mercenary's inventory** open, the key shows the mercenary's stats.

## R5: the loot filter (2026-12-10)

D2R's loot filter is ported from its client: profiles of show and hide rules that decide which items the Show
Items key labels (`LootFilter.cpp`, 0x1401C1120 and 0x1401BFE30; `LootFilterParser.cpp` for the profile code).
- **The rules:**
  - A quest item is always labelled.
  - An item an enabled show rule matches is labelled; otherwise one a hide rule matches is not; otherwise it is.
  - A rule tests rarity (with the ethereal/socketed box for low, normal and superior items) and quality (only in
    the categories whose QualityFilter is set). It matches the item's category or that category's parent, or its
    item code. A rule for gold piles shows those above its value, or hides those below it.
- **The data:** `tools/resurrected_tables.py` writes the manifest's `lootFilter` from D2R's itemuicategories.txt,
  itemtypes.txt's UICategory and the items' UICatOverride (47 categories, 67 types, 33 items).
- **Profiles:** D2R's own profile codes, so a code exported from D2R, or from a filter builder for D2R, works
  unchanged. They are kept in `LootFilter.json` beside the saves and chosen in chat (`/lootfilter`, docs/MODDING.md).
- **The screen (0217; Claude, 2026-12-10):** D2R's editor (lootfilterprofilepanelhd, its rule details and item
  panel), in the classic look as the Chronicle screen. **Since 0247 (the owner's ask, 2026-12-11):** the Chronicle's
  new look: its stone and gold edge, Font24 title and Font16 headings, the profiles and rules as rows, buttons as
  boxes, LoD's check boxes, the search box as the Chronicle's. The mouse wheel scrolls the profiles and rules here, and
  the Chronicle's categories and entries.
  - **Opening it:** the L key, when the player has bound nothing to L (free in 1.14d's default keys).
  - **Profiles:** listed, with New, Delete (asked twice, for D2R's delete prompt) and Off. The profile in use is the
    one edited. **Presets (0248; the owner asked for ready-made profiles, 2026-12-11; their rules are Claude's):**
    "Iblis: Hide Junk" (shows socketed/ethereal bases and jewelry, hides inferior gear and gold under 100),
    "Iblis: Midgame" (also shows rares, sets and uniques, hides plain gear and gold under 1,000) and "Iblis: Endgame"
    (shows elite socketed/ethereal bases, magic-or-better jewelry, sets and uniques; hides other gear, potions,
    scrolls, ammunition and gold under 5,000). A player with no LootFilter.json starts with them, none selected.
  - **Rules:** each enabled or not, Show or Hide, in order, with New, Delete, Up and Down.
  - **The chosen rule's tests:** D2R's rarity boxes (with ethereal/socketed), quality boxes, the equipment
    categories by parent, the other items' categories (not D2R's "dns"), and gold piles with steps of 100 and 1000.
  - **Saving:** each edit rewrites the profile's code in D2R's names and saves LootFilter.json.
  - **Left out, as the classic screen has no text box:**
    - Names: a new profile is "Profile N", renamed with `/lootfilter rename`; a rule is "Rule N".
    - D2R's item list for single item codes: a rule's codes are kept and counted, and come with an imported profile.
    - D2R's copy-rule button and the item pictures.
- **Unclear in D2R:** the items whose type has no UICategory (elixirs, ears, herbs, body parts, the torch) are left
  in no category, so only quest and gold rules reach them and they are always labelled. D2R's category for an empty
  cell is not shown by the code read.

## R5: the Chronicle (2026-12-10)

D2R's Chronicle lists the uniques, set items and runewords an account has found. The record is ported from D2R's
code (0215), and its screen in the classic look (0216).
- **Recording:**
  - A dropped set item or unique carries "Chronicle Data": the players in the game when it dropped (at most 8) and
    the monster that dropped it (`Chronicle.cpp`; the tooltip's 0x1402C23C0 shows "Eligible for Chronicle" on an
    unidentified one).
  - When an eligible player identifies it, it is recorded (0x1404247D0), and D2R's server tells the client (its
    message 0x87; here event 0x5A type 115).
  - A runeword is recorded when made.
  - The marks are not saved, so an item identified in a later game counts for no one.
  - A player on D2R's forum suspected as much: it "has to happen in the game it was found in".
- **Left out:** D2R's `disableChronicle` rows, through the manifest (5 set items, 24 uniques).
- **Totals:** the uniques the tables enable, every set item, and the runewords the tables complete, less those left
  out (408, 135 and 99 with D2R 3.4's tables). D2R's own totals come from code not yet read (0x1403D8FC0), so they
  may differ a little.
- **The record:** `Chronicle.json` beside the saves, one for the save folder (D2R keeps one per account). D2R's
  binary record (magic 0xC0EAEDC0, version 1, then per entry its id, monster and time) is not used: an entry here
  is kept by index name, so it survives the tables' rows moving.
- **Rewards (0243; the owner asked for all three, 2026-12-11):** D2R's are HD effects, so each is made from classic
  art: the Backlight (all uniques) is the Valkyrie's glow behind the player; the Footsteps (all set items) the game's
  unused footprint missile, coloured green with the poison colour shift; the Town Portal (all runewords) the player's
  own portals in gold (Claude's choices of glow and colours, 2026-12-11; the portal's colour is one constant,
  `IBLIS_PORTAL_SHIFT` in PalShift.cpp, and red, green, blue and pink rows were tried). The screen's top left line
  turns each off or on once earned, as D2R's Rewards page lets the player choose. They are drawn by each player's own
  client for himself: another player doesn't see them (D2R shows them to the party).
- **The screen (0216; Claude, 2026-12-10):** D2R has it in HD only, so it was the classic font on a dark box, as the
  Advanced Stats page. **Since 0244 (the owner's choice, 2026-12-11, of a mock-up):** D2R's layout built from LoD's own
  art (the quest log's stone, the front end's buttons, check boxes, text box and scroll arrows, the panels' close
  button), the text in LoD's Font24, Font16 and Font8 (0245: Exocet capitals at first, which the owner found rough), each entry with its picture shrunk to the row, View Rewards as a page of its
  own. D2R's Remaining box replaces the filter text; Discovered and Newest to Oldest went with it, as D2R's current
  screen has them no longer.
  - **Opening it:** the J key, when the player has bound nothing to J. J is free in 1.14d's default keys, and D2R's
    own Chronicle key is not in its strings.
  - **The layout follows D2R's:** the three lists (Uniques, Sets, Runewords) with their completion; categories on the
    left; the category's entries on the right, a found one by name with when, by whom and from what, one not found
    as D2R's "???".
  - **Kept from D2R:** the filter (All, Discovered, Remaining, Newest to Oldest) and the quality boxes (Normal,
    Exceptional, Elite).
  - **The groups:** the Uniques list by the loot filter's item categories (Armor > Helms and so on, D2R's
    item-names strings); the Sets list by set; the Runewords list by runeworduicategories.txt. A runeword takes its
    item types' own categories (itemtypes.txt's RunewordCategory1 and 2). A type with none takes the categories of
    the types under it: D2R's data puts Voodoo Heads under Body Armor, so taking every type under a shield runeword's
    "shld" would list Ancients' Pledge there.
  - **Left out at first:** the search box, the item pictures and the rewards button (since added: 0231, 0232, 0243). The box is translucent: D2GFX_DrawBox's
    modes 4 and 5 both darken rather than cover.
- **The pickup case is not ported:** 0x1404260B0 records an identified marked item a player picks up (one another
  player identified). Here, only identifying records.

## R2: D2R's new item rows

`resurrected_tables.py` adds D2R's rows that 1.14d's runes, sets, setitems, magicprefix, magicsuffix, automagic and
cubemain lack, each checked against what the game will have (1.14d's rows and the mod's own): a row naming a
property, a skill or state, a rune, an item, an item type or a set the game lacks is left out whole and listed, as are
the rows D2R itself switched off (disabled recipes, unspawnable affixes, an incomplete runeword). The skills a new row
may name are 1.14d's and the Warlock's, whose code is ported; D2R's other new skills (Mark of the Bear, of the Wolf)
are rows without code yet.

- **Keys:** D2R names an affix's levels alike (Chaotic for a charm and for a weapon), and a patch adds rows by key, so
  the second and later get a key of their own (`Chaotic#2`) with a string naming it as D2R does. cubemain's new rows
  are D2R's rows after 1.14d's 151 (D2R keeps 1.14d's first, reworded, so they are matched by place, not description).
- **Names:** sets', set items' and affixes' keys are their English names and the runewords' are `Runeword171` and
  on, so the mod's strings name them (`strings/00-names.json`); D2R's own string files (`--strings`) win where given.

What it adds with D2R 3.4's tables:
- 12 runewords: Hustle (armour and weapon), Mosaic, Metamorphosis, Ground, Temper, Hearth, Cure, Bulwark, Coven, Vigilance, Ritual.
- 3 sets and their 13 items: Warlord's Glory, Bane's Garments, Horazon's Splendor.
- 16 prefixes, 8 suffixes and 8 automods: the Warlock's skill-tab and class affixes (Chaotic, Sullied, Fiendish,
  Devil's, of Miasma Bolt, of Lethargy, ...) and D2R's magic and fire automods (of Shadows to of Nightmares, of Ember
  to of Inferno).
- 4 cube recipes: set items upgraded from normal to exceptional and from exceptional to elite.

Mosaic stays in the mod, though D2R retired it from ladder (the owner, 2026-12-10). Mosaic came in with its code (engine/patches/0132: D2R's item_charge_noconsume, finishing moves that may keep their
charges), and Metamorphosis with engine/patches/0133 (D2R's ItemUseRestrict: its Marks land only in their own form).
The six crafted Sunder charm recipes, their PreCrafted and Crafted charms and the Crafted charms' Grand Charm (cs2)
came in with the Herald treasure (engine/patches/0147, docs/HERALDS.md): the PreCrafted charms drop from Heralds, and
the cube finishes them. uniqueitems' `enabled` now follows D2R's `disabled`, and D2R's `spawnable` is the engine's
column of that name: a unique it leaves blank (the season-2 Sunder charms, the Colossal Jewels, the Crafted charms)
comes only from a treasure class or a recipe that names it.

## Property groups (2026-12-08)

D2R names a group of properties by one code (its propertygroups.txt: up to eight entries, each a property with a
parameter range, a value range and a weight, and a pick mode: 0 every entry, 1 N entries without repeats, 2 N entries
with repeats, N rolled from the slot's min and max). `resurrected_tables.py` copies the table into the mod and makes
each group whose entries name properties the game has a properties.txt row of its own (function 25, the group's row
as val1): 34 of D2R's groups. The engine's property function 25 (engine/patches/0135-property-groups.patch, read
from the mod's propertygroups.txt by `engine/platform/Mods.cpp`) expands the group on the item when it is made,
rolling each entry's parameter and value, modelled on D2R's own expansion (0x1403D4DB0 and the mode functions it calls); a skill name
as parameter is resolved to the skill. Decided by Claude (2026-12-08): the groups stay one code in the tables, as D2R
has them, rather than being written out into their entries, so a group that rolls (Piercerib's Fire or Cold Arrow)
keeps rolling. This carries Eternity's D2R numbers (`eternity-update`), Piercerib's bow skills, Wraithstep's Warlock
skill tab and Opalvein's random magic damage.

## Checked against 3.1.1's Debug (2026-12-27)

The original classes' server functions read against Iblis-2R-Debug's matched sources and 3.4's, class by class (the Warlock's are in docs/WARLOCK_PORT.md). The Paladin's file, SkilPal.cpp, and the Assassin's, SkillAss.cpp, are read (Blade Fury: 0852). The Barbarian's, SkillBar.cpp, is read too. D2R's extra check of the line to a Leap Attack's landing (`0x140A35960`) is called with nothing to look for, so there is nothing to port. The Amazon's, SkillAma.cpp, is read, with Zeal's and Fury's start and do in it; but for Jab's start and Inner Sight and Slow Missiles, whose functions aren't paired there. Her Decoy, Valkyrie, Multiple Shot, Guided Arrow, Charged Strike's bolts and Lightning Strike's chain are as D2R's. The Sorceress's, SkillSor.cpp, is read; the rest of it is as D2R's but for Telekinesis, which in 1.14d a player with a trade, a shop or an item on the cursor can't use, and the cast numbers D2R gives its missiles and states. The Necromancer's (SkillNec.cpp) and the Druid's (SkillDruid.cpp) are read too: 0843 to 0845 and 0846 to 0849. D2R has a table that gives a skeletal mage the element of the corpse he is raised from (3.4 `0x14164E3B0`), by montype.txt's `element` column, which is empty in every row of 3.4's: the element is random there, as here. Not looked at: the client's side of a Druid's change from form to form. MissMode.cpp, the server's missiles in flight: what every hit shares and the players' missiles are read (0850, 0851), and so are the monsters', the bosses' and the quests' own, which do as 1.14d's. SkillItem.cpp's effects of items (Crushing Blow, Open Wounds, Slow and the like) are read and do as 1.14d's too. SkillMonst.cpp, the monsters' skills, is read: 0854 and 0855. Not ported there: Andariel's spray makes up for the frames her swing skips (Debug `0x140E5D0C0`), and a nest may let out more than one monster at a time (`0x140E5E130`), which nothing read so far asks of it. The monsters' AI is read where Debug has it paired: the act bosses' and their minions' (AiBaal.cpp, the Ancients, Nihlathak, the uber bosses), what every AI shares (AiThink.cpp, AiUtil.cpp, AiGeneral.cpp, MonsterEval.cpp), and the pets', the traps' and the hirelings' targets; it does as 1.14d's. The ordinary monsters' own AI functions and the normal Diablo's have no paired source, so they are not compared. Two small things are not ported: D2R ends the opening of the Worldstone's stairs when Baal leaves (`0x140EF2870`), and his dead tentacles remove themselves (`0x140EF2E00`). SUnitDmg.cpp, the damage of every hit, is read: 0856 to 0858; its hit chance, resistances, critical strikes, poison, cold, stun and experience do as 1.14d's with 3.4's tables. MonsterUnique.cpp, the champions' and uniques' modifiers, is read, against 3.4's own copies where they are matched: 0859 to 0863; the picking of modifiers, the enchantments' damage, the minions, the explosions and the resurrecting do as 1.14d's with 3.4's tables. MonsterMode.cpp, Monster.cpp and MonsterSpawn.cpp (moving, hits, dying, regeneration, treasure, stats and spawning), and the making of dropped items in Items.cpp and ItemsMagic.cpp (quality, magic and gold find, sockets, ethereal, magic, rare, set, unique and superior items), are read: 0864 to 0866. Not ported there: D2R keeps the bodies of some summons to 60 (monstats2.txt `limitCorpses`, `0x140B99410`), and takes a Terror Zone's player count from a number kept with the zone when that is higher (`0x140D8A600`; what sets it was not read). Of the Horadric Cube, the traders and gambling, these are read too: how a recipe's items are matched, the shops' stock, the gambling stock and its odds, prices, repairs, identifying, healing and hiring from a trader; what a recipe makes has no paired source, so it was not compared. A recipe's condition "identified" (input flag 0x1000) is not ported: no recipe of 3.4 uses it. Of the item handling (ItemMode.cpp) these are read: worn items' stats, breaking, repairing, recharging, replenishing, stacking on pickup, books and scrolls, socketing, and what may be picked up. D2R moves items by checking the whole inventory at once, so its equipping and belt functions have no like in 1.14d and were not compared line by line. Small things not ported: what is left of a tome that filled another stays on the ground for a second click, and quest items on the ground go by the game's difficulty, not their own. The quests (about 560 paired functions): a script compared the numbers each function uses (quest states, message and class ids, codes), and the ones that differed were read, about sixty; the rest agree in their numbers and were not read line by line. Not ported: what D2R does when the last player leaves Duriel's Lair or the Plains of Despair after the quest (`0x140EA0480`, `0x140F25DA0`, no source), the Hellforge refusing everyone in a game whose maker had done the quest, and rewards handed out a moment after a save. The shared skill code (D2Common's and D2Game's Skills.cpp): the functions whose numbers differ were read, about forty: whether a skill can be used, its target, costs and delays, starting and carrying it out, the plain attack, throwing, kick damage, weapon masteries, auras from items and town portals; the only differences are parts no table of 3.4 uses (`prgchargestocast`, `restrict` 3). Of the units' code: teleporting, pets, corpses, dropping gold, and how monsters out of sight are stored and made again. Not ported: a killed hireling that is out of sight at that moment is removed at once in D2R (`0x140D78B10`). The player's code, by the same script (the functions whose numbers differ): starting and interrupting actions, running, stamina and regeneration, death and its gold, a broken or used-up weapon, using skills and orifices, parties, hostility, looting rights and shared experience; the objects' chests, barrels, caskets and shrines; and the units' speeds, reach and knockback. Not ported: D2R's server refuses an action while the one before still has frames to go, and holds one that comes up to 5 frames early (`0x140BE81C0`, `0x140DA6910`); 1.14d's starts it at once. That only takes up a slow connection's delay: D2R's client refuses a click during a swing or cast as 1.14d's does (`0x14039CB00`, `0x1404A0320`). Not compared: how characters are saved, which is the engine's own. Of the client these are read: giving commands and choosing targets, starting a skill, states' starts and colours, pets in the roster, and the skill screen's weapon, elemental, attack rating and summon numbers. Not ported there: the change of shape at the end of the Druid's cast and not in the middle of it (`0x140710410`), and a state given again that keeps its stats not starting its overlay again (`0x14070C850`). How monsters pick a target (AiUtil.cpp's choice, its overrides, threat and clear way) is read and matches. The mercenaries' equipment and the rules for two weapons are read (0886, 0887). To see in play: D2R's animation data gives the Frenzy Barbarian's swing two blows (frames 6 and 13 of 17); 1.14d's copy was not at hand to compare. Not ported: D2R's limit of 60 bodies of summoned and trap monsters (monstats2 `limitCorpses`, `0x140B99410`). What differed:

- **0830, Aura damage by distance.** In D2R's mode Holy Fire, Holy Freeze, Holy Shock and Sanctuary deal more damage the closer an enemy is: up to the row's "Area Damage % Range Scaling" more (100 in 3.4, so double) beside the Paladin, falling evenly to the plain damage at the aura's edge, as D2R's do (Debug 91923 `0x140E3B090`, 3.4 `0x14047EE30`). The mod's skills.txt had the numbers already; nothing read them. The damage the aura adds to his own attacks is not changed, and the monsters' copies have 0 there.
- **0831, An ally's aura and your passive.** Resist Fire, Cold and Lightning and Blessed Aim give a small passive bonus while they are not the active aura. The active aura takes it off its own Paladin, but 1.14d takes it off everyone the aura reaches, so a Paladin in a party lost his own passive to another's aura of the same kind. In D2R's mode only the aura's own unit gives it up (Debug 91923 `0x140E3A5A0`).
- **0832, The end of a charge.** In D2R's mode Charge ends as 3.4's does (`0x140480180`). One whose target has moved off strikes another enemy in reach where it ends, where 1.14d noted the new target but set no blow going. After the blow the swing goes on from the frame it is at, where 1.14d took it back to the blow's. A player's blow reaches a subtile further. The speed is the skill's calc2 on both sides (3.4 `0x14047F9F0`): the same for Charge, but no bonus for the monsters' SerpentCharge, whose calc2 is 0 in 3.4.
- **0833, The Dragon kicks.** In D2R's mode Dragon Talon gives each kick a swing of its own, deals it there and releases the charges after it (3.4 `0x14044C350`). In 1.14d the first kick was dealt at the start and landed with the second, a swing ahead of what the client shows, and the last kick released nothing, which matters since D2R 2.4, where a kick takes one charge. A lone kick rolls for its knockback like any last one. Dragon Tail's swing is timed again at its own rate and goes on when it misses (3.4 `0x14044EF50`), and its charges make it always hit: 0240 marked them only after its to-hit roll. A finisher that hits releases the charges even if its target is out of reach by then (Debug 91923 `0x140E4D0D0`).
- **0834, The Assassin's two-hit skills.** Fists of Fire, Claws of Thunder, Blades of Ice, Dragon Claw and Dragon Flight tell their first hit from their second. 1.14d goes by the number the hit's event has in the swing; in D2R's mode the hits are counted, as D2R's are, which only differs for a swing that was timed again (Debug 91923 `0x140E48950`, `0x140E4A2E0`, `0x140E4BE80`). A charge-up strike is no longer broken off at its start when its target is a little out of reach: the blow itself checks that (`0x140E48120`).
- **0835, Attack rating of missile skills.** In D2R's mode a player's missile carries the attack rating its skill gives (3.4 `0x1403AF750`, Debug 91923 `0x140BF0E50`, Strafe's `0x140E27360`). 1.14d never gave it to a missile, so the bonus on the skill page did nothing for Magic, Fire, Cold, Ice, Exploding, Immolation and Freezing Arrow, Plague Javelin, Strafe, and the Warlock's Echoing Strike and Mirrored Blades. Double Throw also gets the throwing mastery's attack rating, as a plain throw does (3.4 `0x1404702E0`).
- **0836, Whirlwind's strikes.** In D2R's mode a player's Whirlwind strikes as often as his weapon would reach its blow at his whole attack speed, gear, skills and all; with two weapons, the average of both (3.4 `0x140471860`, `0x140471AB0`, `0x140472400`). 1.14d went by steps of the weapon's own speed alone, from 4 to 16 frames. The first strike comes a frame after he starts, and he strikes where he stops too.
- **0837, Swings timed again.** In D2R's mode the speed a Frenzy hit gives counts for the rest of the same swing (3.4 `0x140470C90`), not from the next one. A swing timed again at its start keeps the numbers of its blows (Debug 91923 `0x140C9C9D0`): Double Swing goes by them, and since 0179 both of its blows had number 0, so both fell on the first target with the same weapon.
- **0838, Bash, Concentrate, Berserk and Double Swing.** In D2R's mode the flat damage of a strike counts in what the target loses (3.4 `0x14046E940`): 1.14d adds it after the total is made, so Bash's never took any life. Concentrate gives its defense and Berserk its state even when the target is gone, and Double Swing's second blow finds a target when the first's is gone (3.4 `0x14046F890`).
- **0839, Repeated attacks.** In D2R's mode the server takes Strafe, Fend, Zeal and Fury back for the next blow by the frames before the animation's blow (3.4 `0x14046D630`, `0x14046DA30`), as the client always has. 1.14d's server took it of the game's frames since the swing began, which is only the same at one attack speed: slower than that it struck before the picture did, faster than that after it. Zeal goes back the whole way, so its pace doesn't change. A later blow of Fend, Zeal, Fury, Frenzy or Double Swing also reaches as far as a hit does, one more than a swing starts with (Debug 91923's target filter 0x100000, `0x140BF8DB0`, `0x1407080E0`).
- **0840, The Amazon's thrusts.** In D2R's mode Power Strike and Charged Strike roll to hit with the skill's own attack rating, which 1.14d left out (3.4 `0x14046B2E0`). Those two, Impale, Lightning Strike, Zeal and Fury cost their mana when the target is gone by the start of the swing, and Strafe shoots on where it was aimed when no enemy is left in range (3.4 `0x14046D630`).
- **0841, The Warlock's hexes.** In D2R's mode the skill function behind Energy Shield, Blaze and the Warlock's three hexes ends the other states of the new state's group first (3.4 `0x140444BB0`, Debug 91923 `0x140E1F5F0`). 1.14d's doesn't, so Hex Bane, Hex Siphon and Hex Purge, which are one group in D2R's states.txt, could all be up together; the last one cast stays now. Energy Shield and Blaze have no group and don't change.
- **0842, Inferno's flames.** In D2R's mode a player's Inferno or Arctic Blast throws a flame every other frame, 12 a second, and the first at once. In D2R the client renews the cast every two frames and each renewal throws one flame (3.4 `0x140442CE0`, Debug 91923 `0x140E22370`); its skill page works out the damage a second from 12. 1.14d's server throws one every frame, about twice that. The engine counts the frames instead of waiting for the client's renewals, so that a late one doesn't break the stream.
- **0843, Sigil Rancor and Confuse.** In D2R's mode Sigil Rancor does what D2R's does (3.4 `0x14045BF30` and `0x14045BA10`, Debug 91923 `0x140E2EDC0` and `0x140E316B0`). Every monster in the sigil gets its damage and attack speed, the player's own pets and hireling included; an enemy turns on its own by the skill's chance (75 %), rolled once each time the state is put on it, and goes on for as long as it stands there. Before, the sigil ran 1.14d's Confuse: the damage was left out, pets got nothing, every enemy turned, and the difficulty cut the state's 12 frames (to fewer than the 6 between two pulses on Hell), so it flickered. Confuse itself is the same function: its chance is 100 %, and a confused monster thinks again at once.
- **0844, Corpse Explosion.** In D2R's mode the inner half of Corpse Explosion's blast, where its physical damage is dealt, counts as a landed hit (Debug 91923 `0x140E32170`), so what it strikes can flinch. In 1.14d it only takes the damage. The rest (its life, its two rings, the fire share, the lower level of the caster) already agreed.
- **0845, Poison Dagger's and Iron Golem's starts.** In D2R's mode a Poison Dagger stab whose target is gone is still a stab and costs its mana (Debug 91923 `0x140E2B9E0`; 1.14d's stops), and an Iron Golem can only be made of an item within 50 sub-tiles with nothing in the way, and one that can be worn or held (`0x140E2BDC0`).
- **0846, Raven.** In D2R's mode casting Raven at a monster sends every raven at it, until it is dead, out of a raven's sight (aip5, 35 sub-tiles) or another is chosen (3.4 `0x1404665B0`, Debug 91923 `0x140E55830` and the ravens' behaviour, `0x140EEF8C0`). 1.14d's ravens choose for themselves. D2R keeps the target with the player; here his Raven skill keeps it.
- **0847, Werewolf and Werebear.** In D2R's mode a Druid in one form who casts the other changes straight into it; only casting the form he is in turns him back (3.4 `0x140467040`; Param12 of the two skills). 1.14d turns him back from either, and he has to cast again. A mod's weapon-picked forms keep 1.14d's way.
- **0848, Rabies.** In D2R's mode Rabies always bites, and the bite is one blow with one roll to hit, the weapon's damage and the poison together; the plague goes on only when it lands (3.4 `0x140468500`, Debug 91923 `0x140E57310` and `0x140E57410`). 1.14d rolls when the bite starts and doesn't bite on a miss, then strikes two blows, each with a roll of its own, and infects before either.
- **0849, The forms' attacks without a target.** In D2R's mode Feral Rage, Maul, Fire Claws, Hunger and the forms' own attack go on, and cost their mana, when the target is gone (3.4 `0x140467A50`, `0x140468840`, `0x140468B10`; the forms' attack from Debug 91923 `0x140E59430`), and a miss of Fire Claws or Hunger is recorded as a miss. In 1.14d the swing stops, and those two misses leave no trace.
- **0850, The next-hit delay.** In D2R's mode a missile's next-hit delay belongs to the cast it came from (3.4 `0x140404CE0` and `0x1402CB400`; Debug 91923 `0x140C2FB30`, `0x1409A1EA0`, `0x1409A20F0`). In 1.14d a monster struck by one such missile (62 rows of D2R's missiles.txt: Tornado, Twister, Nova, Frost Nova, Shock Wave, Chain Lightning, Teeth, Multiple Shot, Miasma's clouds and more) can't be struck by any other, of any skill or player, until the delay is over: a second for Tornado's. So two Tornados, or a Nova and a Shock Wave, or two players, took hits from each other; each does its damage now. One cast still can't strike the same monster twice within its delay. Every cast gets a number, in a field of the unit 1.14d leaves unused; missiles take it from their caster, and theirs from them; a timed skill keeps one number, a skill an item sets off gets its own, each blade of Echoing Strike has its own and a new one as it turns back.

- **0851, Fist of the Heavens' own bolt.** In D2R's mode the holy bolt that Fist of the Heavens would send at the very unit it struck flies to the Paladin (Debug 91923 `0x140C3D670`), on the server and on the client; the others go at the units around, as before. 1.14d sends it at the unit struck.
- **0852, Blade Fury.** In D2R's mode a held Blade Fury throws a blade every 4 frames, as D2R's does (3.4 `0x14044DF40` and `0x14044E160`; Debug 91923 `0x140E4ADD0` and `0x140E4AB00`): the next blade is timed from when the last was due, where 1.14d times it from when it was thrown, a frame later, and so throws every 5. The blades carry the skill's own attack rating, 10 percent a level in 3.4's table, which 1.14d never gave them. The client draws them at D2R's count (Debug `0x14089DE10`). D2R's start never throws a blade itself; here it still may, by the same clock. A mod's held stream of arrows (0466) is as it was.
- **0853, Leap Attack up close.** In D2R's mode Leap Attack aimed at an enemy beside the player leaps, and lands just past it (Debug 91923 `0x1409D9520`); in 1.14d it only gives a plain blow. Aimed further off it lands where it is aimed, not two sub-tiles beyond. Server and client share the function. Monsters still strike a target beside them.
- **0854, Oblivion Knights' curses.** In D2R's mode each curse of MonCurseCast does its own (3.4 `0x14047C530`, Debug 91923 `0x140E62BA0`). 1.14d has Iron Maiden out of the list of curses but still in the switch that gives them their effects, so three of the five are one off: its Life Tap turns its bearer's blows on himself as Iron Maiden does, its Decrepify gives life to those who strike him, and its Lower Resist does nothing. Now Life Tap gives life and Lower Resist lowers the resistances. Decrepify does nothing, in D2R too: it reads a param7 that its row leaves empty.
- **0855, Monsters' flames up close.** In D2R's mode a monster's stream of fire, frost or lightning strikes along its whole way (3.4 `0x1404782B0`, Debug 91923 `0x140E634A0`). 1.14d counts the frame it can strike from by its row's range, 30, and then has it fly longer, so what is beyond 30 frames is passed at the start, beside the monster, without a hit. With 3.4's tables that is Diablo's lightning, 9 frames in Hell (skill level 10), and Nihlathak's Arctic Blast, 3; the others' streams are shorter than 30.
- **0856, Eldritch Blast's steal.** In D2R's mode a hit with hit flag 0x40 steals life and mana from its fire, lightning, magic and cold damage as well as its physical, up to the life its target has left (Debug 91923 `0x140C270C0`). In 3.4's tables only Eldritch Blast's row has the flag. Its steal is 5% of each, but 1.14d steals from physical damage alone and the skill deals magic, so the Warlock got nothing from it.
- **0857, A player's hit reactions.** In D2R's mode a player who has been in hit recovery, a block, a knockback or a dodge isn't put in another until 10 frames after that one ended (3.4's difficultylevels.txt `PlayerHitReactBufferVSPlayer` and `PlayerHitReactBufferVSMonster`, now engine columns; Debug 91923 `0x140C1F9A0`). The damage, the blocked and the dodged hits themselves are unchanged. A block or a dodge doesn't cut short an attack or a spell whose blow is still to come; a dodge then has its sound alone. An Amazon can leave the animation of Dodge and Avoid for a step, an attack or a spell (their Param8 is 2; `0x140BE81C0`), where 1.14d holds her in it to the end.
- **0858, Monster defence per hit.** In D2R's mode an item's change to a monster's defence per hit is made to the monster's own defence (Debug 91923 `0x140C26060`). 1.14d takes the defence with what auras and curses add to it or take from it and writes that back as the monster's own, so their part is counted again at each hit.
- **0859, Unique monsters' delayed abilities.** In D2R's mode the timer a modifier sets runs that modifier alone (Debug 91923 `0x140CB41E0`). 1.14d's timer runs every delayed modifier the monster has. So a Fire and Lightning Enchanted unique had its death explosion each time a blow put it in hit recovery, and a Fire and Cold Enchanted one died with two explosions and two novas.
- **0860, Mana Burn.** In D2R's mode a Mana Burn unique's blow takes a set number of mana points, 66% to 100% of its level's damage (3.4 `0x1403D6F00`): 63 to 96 at level 85 in Hell. 1.14d multiplies that by 256 twice, so one blow took all the mana almost anyone has.
- **0861, Berserker champions.** In D2R's mode every champion is 2 levels above its kind and gives 3 times the experience (3.4 `0x1403D5120`, `0x1403D5290`). 1.14d gives every unique 3 levels and 5 times the experience and then takes some back from champions, but not from Berserkers.
- **0862, Scarabs' lightning.** In D2R 3.4's mode a scarab lets its lightning out once in 10 frames at most (3.4 `0x1403D93F0`), as Lightning Enchanted uniques do in both games. 1.14d's, and 3.1.1's Debug, let it out for every blow that puts it in hit recovery.
- **0863, Terror Zone monsters' Cursed and Spectral Hit.** In D2R's mode any monster with Cursed or Spectral Hit uses it, but for a unique's minions (3.4 `0x1403D7AC0`, `0x1403D9690`). 1.14d leaves both to uniques and champions, so the monsters of a Terror Zone whose extra modifier was one of the two (5 chances each in 3.4's Hell pool of 90) had only its name. Cursed's chance is monumod.txt's: 75%, or 5% for a monster that has it from its zone.
- **0864, Super uniques' places.** In D2R's mode a super unique that finds no place to stand tries again, five times in all (3.4 `0x1403DBBA0`, Debug 91923 `0x140CA8180`). 1.14d tries once, so where the spot it is given and those around it were taken, the game went without it.
- **0865, Raised Fetish Shamans.** In D2R's mode a Fetish Shaman on a player's side leaves his body when he dies (Debug 91923 `0x140C1A570`). 1.14d lets a live fetish out of it, as out of a hostile one.
- **0866, Class affixes with an eighth class.** A magic affix may belong to a class: it goes on that class's items and on items of no class. The roll knew an item of no class by the number 7, but with the Warlock that number is 8 (engine/patches/0002), as D2R's is (Debug 91923 `0x140E7B110`). So in the Resurrected mod no knife, staff, wand, sceptre, glove, circlet, ring or amulet could roll a class's suffix (112 rows of 3.4's magicsuffix.txt that can drop name a class, those of the classes' own items with them), and a Warlock's own item could roll another class's. Three spots of the inventory's "I can't use this" speech had the same 7.
- **0867, Quest items in the cube's upgrades.** In D2R's mode a recipe that gives its item back changed (cubemain.txt's `mod`: the upgrades of unique, set and rare items) takes no quest item (Debug 91923 `0x140DB5450`). 1.14d's code has no such check: by the code, the Staff of Kings, the Horadric Staff and the Hellforge Hammer, normal uniques with nothing to be upgraded to, came out as a Hand Axe.
- **0868, Quest items of another difficulty.** In D2R's mode a quest item serves the quests and the cube's quest recipes (`op` 28: the Horadric Staff, Khalim's Will, the cow portal) of the difficulty it came from only (Debug 91923 `0x140C087C0`, `0x140DB5450`). 1.14d refuses an easier difficulty's but takes a harder one's.
- **0869, Class skills in an item's price.** The price a class skill adds is for the kinds of items that get class skills of their own; an item of no class adds none. With an eighth class "no class" is 8, and 0291 had dropped the check instead, so any item with such a skill cost more. It compares with the number of classes now, as D2R does (Debug 91923 `0x140A4CBA0`); a mod's first class still counts.
- **0870, A hire that finds no place.** In D2R's mode a hireling who finds no place to stand, by the trader or by the player, costs nothing: D2R takes the gold once he stands there (Debug 91923 `0x140DF5990`). 1.14d takes it first and keeps it.
- **0871, Restricted socket fillers.** In D2R's mode a type of socket filler that itemtypes.txt marks `Restricted` (3.4: the Colossal Jewels') goes once into an item, and one in all may be worn, the weapon switch counted: a second is refused in the socket, and an item that holds one can't be worn beside another (Debug 91923 `0x140A47FA0`, `0x140A48100`, `0x140A481F0`, `0x140A482B0`). Mercenaries have the same rule. Before, any number could be worn at once.
- **0872, Requirements met by worn items.** In D2R's mode a worn item whose strength or dexterity requirement is met only by its own bonus, or by items that need its bonus in turn, stops working. D2R takes everything worn off the stats and puts it back piece by piece (Debug 91923 `0x140C6DD00`); 1.14d asks each piece with all of them on. The engine reckons the same answer without taking anything off, so skills, auras and pets aren't disturbed.
- **0873, Life over an item refresh.** In D2R's mode life, mana and stamina are what they were after the worn items' stats are taken off and put on again, when their most hasn't changed (Debug 91923 `0x140C631F0`). 1.14d scales them down and up again and loses what the rounding takes.
- **0874, A finished quest's items.** In D2R's mode the items of a finished quest are taken away: a second Horadric Malus, Scroll of Inifuss, Horadric Staff and its parts, Lam Esen's Tome, Khalim's parts and Will, the Gidbinn, the Golden Bird and its figurine, the Hellforge Hammer and Soulstone, Malah's Potion; and a Book of Skill, Potion of Life or Scroll of Resistance that was used or never earned (Debug 91923, the quests' callbacks 13 and 14). When a player joins, each difficulty's items go by that difficulty's quests; 1.14d keeps them for good.
- **0875, Quest items of another difficulty, more.** In D2R's mode the Compelling Orb takes only this difficulty's Khalim's Will, and not from one who smashed it before (Debug 91923 `0x140F30320`); and a player who leaves with another difficulty's quest item isn't counted as having taken this one's (`0x140D9BF70`), which goes with 0868.
- **0876, A Herald left behind.** In D2R's mode a Terror Zone's Herald, and its minions, that everyone walked away from come back with their tier: its damage and life boosts, its treasure, and the Herald's mark that raises the next one's tier (Debug 91923 `0x140D82490`, `0x140CAB070`, `0x140CAAFF0`). Before, the engine made them again as an ordinary unique monster and minions.
- **0877, Minions left behind.** In D2R's mode a living minion that its owner has outrun, so that its surroundings are put away, goes to its owner when its pet type has pettype.txt's `warp` (golems, skeletons, revives, wolves, the Valkyrie, the Warlock's demons, a hireling), and what a bound demon raised goes to the demon (Debug 91923 `0x140D82C70`, `0x140D83E80`, `0x140E8EEB0`). 1.14d takes such a minion from the player for good, and puts a hireling away until he comes back.
- **0878, The Warlock's reach.** In D2R's mode the Warlock's blows, whose weapon floats before him, reach 2 further than another class's with the same weapon (Debug 91923 `0x1409FDC90`).
- **0879, Attack speed with two weapons.** In D2R's mode a Barbarian's or Assassin's skill that uses both weapons goes at the mean of the two attack speeds, each worked out with that weapon in hand, and any other blow goes by its own weapon (Debug 91923 `0x1409FA190`). In 1.14d it mattered which hand held which weapon.
- **0880, Attack speed in a shape.** In D2R's mode a werewolf's or werebear's attack takes as many frames as the Druid's own attack with his weapon would at his whole attack speed, up to a rate of 250 (Debug 91923 `0x1409FA190`). 1.14d counts only the weapon's own faster attack rate for that and stops at 175.
- **0881, Breath when walking, a party's experience.** In D2R's mode a player who is out of stamina gets it back while walking too (Debug 91923 `0x140BEA2D0`), where 1.14d waits until he stands; and a party's share of a monster worth millions of experience is worked out in 64 bits (`0x140C29730`), where 1.14d's overflows.
- **0882, Two portals in a row.** In D2R's mode a player who has just come through a town portal can't go through one again for three seconds, while his state `justportaled` lasts (Debug 91923 `0x140E85C60`). 1.14d gives him the state and lets him through.
- **0883, A monster's charge.** In D2R's mode the client draws a charging monster's run as long as the server makes it, 20 (Debug 91923 `0x14072CE90`, server `0x140E37610`). 1.14d's client goes to 30, so the monster could be drawn past where it is.
- **0884, Reach to a moving foe.** In D2R's mode a player's melee reach is 1 longer to a foe coming towards him and not to one walking away, and a moving monster's own reach is 1 longer, where a blow, leap, charge or whirlwind starts (Debug 91923 `0x1409F6A00`). 1.14d adds 1 for a foe moving any way where a plain blow starts, so a swing can start at one running off, and nothing for the other three.
- **0885, A Herald's hunt.** In D2R's mode a Terror Zone's Herald and its minions find a player without a line of sight to him (Debug 91923 `0x140CB44F0`), as other monsters do only in open places.
- **0886, The Frenzy Barbarian for hire.** In D2R's mode the Act 5 mercenary with Frenzy takes a one-handed sword in each hand (3.4 monstats.txt's arm types; Debug 91923 `0x140C698C0`, `0x140A43490`, `0x140A716B0`). A sword goes to the free hand, the right one first; with both full it takes the right one's place. The engine had his skills but 1.14d's rule for his class, which nobody could hire there: one axe and no sword. An axe he already holds can still be taken off him.
- **0887, A monster's two weapons.** In D2R's mode a mercenary or an Assassin's shadow with two weapons strikes with the first until the swing's last blow, and with the second there; an empty hand counts no weapon (Debug 91923 `0x1409FD420`, `0x140A06570`). The speed of a skill that uses both, and of a plain swing with two blows, is the mean of the two weapons' (`0x1409FA190`, `0x1409DCC30`). The first weapon's own numbers count as soon as it is put on (`0x140C6C720`, `0x140650F10`). 1.14d left the weapon and speed of a plain blow to the right hand's.
