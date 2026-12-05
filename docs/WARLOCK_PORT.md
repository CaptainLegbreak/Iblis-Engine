# Porting the Warlock

The Warlock is Iblis: Resurrected's eighth class, D2R's (Reign of the Warlock). This page tracks its port to the
engine: what each step did, how to rebuild its tables, and what is still missing. The class itself is a mod; the
engine only gains what a mod needs to add a class.

## Steps

| Step | What | State |
|---|---|---|
| 1 | The class count comes from the tables, not a fixed 7 | done (engine/patches/0002) |
| 2 | A mod can add a class; an empty one is playable | done (engine/patches/0003, docs/MODDING.md "Classes") |
| 3 | The Warlock's tables, from the player's own D2R files | first part done: `tools/resurrected_tables.py` |
| 4 | The Warlock's skill code and the demon and pet framework | not started |
| 5 | Art, icons, skill tree panel, create-screen figure, sounds | character art, create screen, skill tree and icons done: `tools/resurrected_art.py`; sounds, items' art and spell effects not started |

## Step 3: the tables

    python3 tools/resurrected_tables.py --d2r D2R_EXCEL --base TABLES_114D --out Mods/iblis-warlock [--strings D2R_STRINGS]

- `D2R_EXCEL`: D2R 3.4's excel tables as text. `TABLES_114D`: the player's 1.14d tables as text (a profile whose
  mod has a patch table for each, run with `-modlog`, writes them to `ModMerged\`). Neither is committed, and
  neither is the mod it writes: it holds Blizzard's rows.
- It writes the class's manifest entry and patch tables with the rows D2R has and 1.14d lacks for 15 tables:
  playerclass, plrtype, charstats, events, itemstatcost, states, skillcalc, misscalc, overlay, missiles, monstats,
  monstats2, pettype, skilldesc and skills. Rows are added in D2R's order, so skills, states, missiles and monsters
  get D2R's numbers (the Warlock's skills are 373 to 402). Only the columns 1.14d's tables have are written.
- A row D2R renamed in place keeps its 1.14d name (Sword Mastery, the Nihlathak missiles, the second
  `cr_lancer8`), and new rows refer to it by that name. itemstatcost is the exception: its 22 unused stats that D2R
  turned into real ones are renamed, since the new skills name them.
- `--token` sets the class's animation token: the Necromancer's (`NE`) until the Warlock's art is installed.

With that mod in a profile (checked under Wine): the create screen offers the Warlock, the character has D2R's
starting stats and items, the skill tree shows its skills at D2R's places, the character saves and reloads, and
choosing and using a Warlock skill in town does nothing and does not crash.

## The 30 skills against 1.14d's function lists

1.14d fills skill server do functions 0 to 152, server start 0 to 65, client do 0 to 96 and client start 0 to 53,
and missile server do functions 0 to 37 and damage functions 0 to 14. A skill whose rows only use those numbers
runs on code the engine has; a higher number is code to port from the matched D2R functions. (From the tables and
the engine's lists, 2026-12-05. The missiles' hit and client functions are not in this count yet.)

**No new skill function numbers (11):** Summon Goatman, Demonic Mastery, Summon Tainted, Summon Defiler, Levitate, Hex Bane, Hex Siphon, Psychic Ward, Hex Purge, Enhanced Entropy, Apocalypse. Of these the three summons also need the demons' monster rows and
the pet framework, the masteries and Levitate their passive states, and the hexes and Apocalypse their aura states,
so "no new number" is not yet "works". Seen in game so far (in town, with the test mod): Miasma Bolt casts and
flies; Summon Goatman raises a goatman that stands by the Warlock (D2R's demon scaling from monpet.txt is not
applied); Hex Bane and Psychic Ward play the cast and do nothing visible (no target in town; their states and
effects are unchecked).

**Need new functions (19):**

| Skill | Skill functions past 1.14d's | Missile functions past 1.14d's |
|---|---|---|
| Death Mark | server do 155 | none |
| Blood Oath | server start 66 | none |
| Engorge | client do 102, server do 161 | none |
| Blood Boil | client do 105, server do 160 | none |
| Consume | client start 56, server do 159, server start 69 | none |
| Bind Demon | client do 106, client start 61, server do 158 | `binddemonchannelmaker` do 43 |
| Eldritch Blast | client do 109, client start 60, server do 165 | none |
| Echoing Strike | client do 104, server do 166 | `echoingstrike` damage 16, `echoingstrike` do 44 |
| Blade Warp | client do 104, server do 166 | none |
| Cleave | client do 103, client start 59, server do 164, server start 68 | none |
| Mirrored Blades | client do 104, client start 57, server do 166, server start 68 | none |
| Sigil Lethargy | client do 101, server do 157 | none |
| Ring of Fire | **ported** (engine/patches/0006): client do 99, server do 154 | **ported**: `ringoffire` damage 17 |
| Miasma Bolt | none | `miasmaboltcloud` do 41 |
| Sigil Rancor | client do 101, server do 157 | none |
| Flame Wave | client do 100, server do 156 | `flamewave` do 38, `flamewaveunveiling` do 42 |
| Miasma Chains | server do 167 | `miasmachains` do 45, `miasmachainscloud` do 41, `miasmachainscloudmaker` do 43, `miasmachainsmaker` do 43 |
| Sigil Death | client do 101, server do 157 | none |
| Abyss | none | `abysscenter` do 39, `abyssexplode` do 39 |

### How a D2R skill function is ported

The engine's lists have room past 1.14d's numbers (192 server do, 130 client do, 31 missile damage functions), so a
D2R function takes its own number: `SKILLS_RegisterSrvDoFunction`, `SKILLS_RegisterCltDoFunction`, or the damage
list directly. The code is written against the engine's source from the matched D2R function, next to the 1.14d
function it grew from. Ring of Fire (0006) is the model: server do 154 is Nova's ring with a missile count (the
skill's calc2, rounded up to a power of two, 1 to 64) and calc3 added to the velocity (D2R 0x140523DB0 and
0x140435AE0); client do 99 is its client side, written to mirror it (D2R's own is not matched yet); missile damage
17 takes the row's DmgCalc1 as a percentage of the damage (D2R 0x1404549F0). Not yet: the `fnum` missile calc
code that `ringoffire`'s DmgCalc1 uses (it reads as 0, so the ring does 100%), and D2R's cast id on the missiles.

## What the tables still point at that the engine lacks

- **Skill code.** The new skills call server do functions 154 to 171, server start functions up to 70, client do
  functions up to 109 and client start functions up to 61, and aura event functions up to 40. The numbers fit
  1.14d's function lists, where those entries are empty, so the skills do nothing. Step 4 fills them from the
  matched D2R functions.
- **Columns 1.14d doesn't read**: 90 of skills.txt's 322 (calc5 to calc10, Param9 to Param14, passivestat6 and up,
  `requirespettype`, `requiresweapon`, `localdelay`, …), 33 of monstats', 29 of missiles', and the tables only D2R
  has (monpet, moncalc). They are left out until the code that reads them is ported.
- **Sounds**: `tools/resurrected_sounds.py --sounds D2R_SOUNDS_TXT --base TABLES_114D --mod Mods/iblis-warlock --sfx
  D2R/data/global/sfx --sfx D2R/data/hd/global/sfx` (after the table tool) adds the rows of the 62 sounds the mod's
  tables name, with the rest of their groups (194 rows), and converts their FLAC files to the WAV 1.14d plays (mono,
  22,050 Hz) under the mod's `data\global\sfx`. Run with the player's D2R 3.4 files: 164 files converted; the 30
  not found are D2R's HD versions of stock sounds (the Tainted's fire, Vengeance), which weren't extracted, so those
  stay silent. In game (Wine, a null audio sink): casting plays his skills' WAVs from the mod. Before the client
  merged sounds.txt (engine/patches/0008-mod-sounds.patch), a cast crashed: the skill named a sound past the
  client's table. With `--voice warlock:necromancer` it also adds his voice and body sounds, each row
  the Necromancer has as necromancer_x that D2R has as warlock_x (86 names), from D2R's data/local/sfx; the table tool
  writes `"soundPrefix": "warlock"` so the game plays them in his place (engine/patches/0009-mod-class-voice.patch).
  Checked in game: casting until his mana ran out played his own "need mana" line from the mod.
- **Strings**: the tool names the new skills and the three skill pages (Demon, Eldritch, Chaos) itself
  (`strings/00-names.json`). Their descriptions, the class's and the items' text come from D2R's string files
  (`data/local/lng/strings/`: the legacy folder has none of the Warlock's), of which `--strings DIR` copies skills,
  item-modifiers, item-names, item-nameaffixes and monsters into the mod. Run with the player's D2R 3.4 files: of the
  224 string keys the Warlock's skilldesc and charstats rows name, all but 17 controller-only ones are there; his
  skill tree tabs read Chaos, Eldritch and Demon Skills. The skill descriptions were not seen in game: the test rig
  can't hover (the game ignores the scripted mouse moves).
- **Art**: `tools/resurrected_art.py --chars CHARS_WK --out Mods/iblis-warlock --ui UI_DIR --select SELECT_DIR`
  copies the classic Warlock's character folder (the IblisRoW mod's `data\global\chars\wk`, the standard for his
  look and timing), writes his animation records from its COFs, and copies his skill icons, skill tree panel and
  create-screen figure; `resurrected_tables.py --token WK` then points the class at them. Still the Necromancer's:
  his sounds, inventory layout and skill tab label places. His place on the create screen is the engine's default
  for the first added class: front left of the fire, clear of the stock figures and, when chosen, of the name box. The grimoires are in: `resurrected_tables.py` adds D2R's new item
  types (`warl`, `grim` and four more) and the 15 grimoire rows, taken with `--armor` from the IblisRoW mod's
  armor.txt so they name his own art, and `resurrected_art.py --items` copies the inventory and drop art. The tool
  writes their `component` as 7 (the shield's) where D2R has 10: 1.14d draws an off-hand item as the shield
  component, and the classic art has the books there, so with D2R's value he held nothing; with 7 the book shows
  in his off hand (checked standing, in six facings). Dropped from the pack, a grimoire plays its own flip
  animation and lies on the ground as a book. The violet rim on his weapons is in the classic art itself (the
  levitation glow, on every right-hand weapon sprite), not a palette fault. Walking, the book stays at his side;
  casting, he raises it open while the dagger floats above his shoulder. A scan of the 988 right-hand, left-hand
  and shield sprites for facings with nothing drawn found six (the Flail running, the four throwing potions
  standing in town, the oil potion walking in town), and the dagger is blank in some town-standing frames of one
  facing: small weapons the classic render hides behind his body. Not checked: blocking, a grimoire with a
  two-handed weapon. Not done:
  the other new items (misc.txt, uniques, sets), spell effects, the hand glow.
- **Casting**: Miasma Bolt works from the tables alone: like Fire Bolt it only names a missile, whose functions
  1.14d has. Checked in town with a test mod that sets `InTown` on the skill and `Town` on its missiles (a town
  otherwise refuses the skill and removes the missile at once): the server starts skill 395, the Warlock plays his
  cast animation and the bolt flies (holy bolt art, D2R's own legacy choice). Its impact cloud is not checked yet,
  nor any skill that needs new code.
- **Ids**: the generated rows carry the ids the game reads from columns D2R keeps only as comments (skills' `Id`,
  missiles' `Id`, monstats' `hcIdx`, states' `id`, itemstatcost's `ID`, pettype's `idx`). Without them every new
  skill had id 0.
- **Attack animations, weapon away from the hand (by design, not a fault)**: the Warlock levitates his weapon, so
  in attack 1 and attack 2 it leaves his hand at the hit frame, strikes ahead of him and returns. Measured on the
  files (2026-12-05): with a dagger (`a11ht`, right-hand layer `dgr`) it is at the hand for the first frames, then
  55 to 80 pixels from the right arm for six or seven frames, then back; every weapon class does the same, up to
  about 190 pixels for two-handed swords; the render's files (WQ, 19 frames) and the retimed copies the mod uses
  (WK, 16 frames) agree, and the engine draws them as they are. An earlier note here called this a fault; it was
  checked against a stock Amazon's thrust, which is not a fair comparison. Whether the flight path matches D2R's
  own animation has not been compared.
- Not checked: a Warlock skill used outside town, and the summons' rows (monstats) in play.
