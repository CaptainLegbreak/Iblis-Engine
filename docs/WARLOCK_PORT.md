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

## Which function each new number calls

D2R's own function lists, read from the decoded build 93847 image the Iblis-Resurrected repo matches against
(D2RLoader's copy, the SHA-256 in that repo's build/config.json; the image is never committed). The lists are
pointer tables in its `.data`, slot 0 empty:

| List | Address | Slots |
|---|---|---|
| server start | `0x14238e710` | 94 |
| server do | `0x14238ea00` | 191 |
| client do | `0x14235f7d0` | 132 |
| client start | `0x14235f580` | 74 |
| missile server do | `0x142390e80` | 54 |
| missile server hit | `0x142391030` | 72 |
| missile server damage | `0x142391270` | 35 |
| missile client do | `0x142358430` | 92 |
| missile client hit | `0x142358710` | 81 |
| skill event | `0x14238e5c0` | 41 |

(Server do 154 is `0x140523db0`, the Ring of Fire function ported in engine PR #130, and 158 is `0x140520cf0`, as an
earlier note on the image had it.) The installed D2R.exe (3.4.95032) has the same lists, but its code is encrypted on
disk, so its functions can't be read.

Every number the Warlock mod's tables use past 1.14d's lists, with the function it calls and that function's state in
Iblis-Resurrected (verified: a source that compiles to the image's bytes; submitted: waiting for the verifier; parked:
tried and set aside; not started). A D2RLoader slot is a table entry D2RLoader points at its own code; the image has no
function there, so its behaviour has to come from D2R's own (3.4) code or be written from the skill's description.

| Function | Used by | 93847 address | Resurrected |
|---|---|---|---|
| server start 66 | Blood Oath | `0x14042fa90` | not started |
| server start 67 | Goatman Frenzy | `0x140569c30` | verified |
| server start 68 | Cleave, Mirrored Blades, Goatman Cleave | `0x140569b20` | verified |
| server start 69 | Consume | `0x140524740` | verified |
| server start 70 | Health Link | `0x140524820` | verified |
| server do 153 | Sigil Death Explosion | `0x1405241e0` | verified |
| server do 154 | Ring of Fire | `0x140523db0` | verified |
| server do 155 | Death Mark | `0x140521ec0` | verified |
| server do 156 | Flame Wave | `0x1405227b0` | verified |
| server do 157 | Sigil Lethargy, Sigil Rancor, Sigil Death | D2RLoader slot; 3.4 `0x140451500` | read from the retail 3.4 image (ported, engine/patches/0256) |
| server do 158 | Bind Demon | `0x140520cf0` | parked |
| server do 159 | Consume | `0x140521970` | parked |
| server do 160 | Blood Boil | `0x140520f80` | verified |
| server do 161 | Engorge | `0x140522390` | verified |
| server do 162 | Health Link | `0x140522a70` | verified |
| server do 163 | (not the Warlock's) | `0x140520a00` | verified |
| server do 164 | Cleave, Goatman Cleave | `0x140521750` | parked |
| server do 165 | Eldritch Blast | `0x140523690` | verified |
| server do 166 | Echoing Strike, Blade Warp, Mirrored Blades | `0x140522e70` | verified |
| server do 167 | Miasma Chains | `0x140522cd0` | verified |
| server do 168 | Talic's Whirlwind | `0x140567740` | verified |
| server do 169 | UberAncientsHeal | `0x14057d030` | verified |
| server do 170 | Korlic's Leap Attack | `0x140567650` | verified |
| server do 171 | Charged Bolt Disk | `0x140579280` | verified |
| client do 97 | Colossal Volcano | `0x1402b2120` | not started |
| client do 98 | Sigil Death Explosion | `0x1402b5930` | verified |
| client do 99 | Ring of Fire | `0x1402b6300` | verified |
| client do 100 | Flame Wave | `0x1402b5cd0` | verified |
| client do 101 | Sigil Lethargy, Sigil Rancor, Sigil Death | `0x1402b6450` | parked |
| client do 102 | Engorge | `0x1402b5ab0` | parked |
| client do 103 | Cleave, Goatman Cleave | `0x1402b5030` | verified |
| client do 104 | Echoing Strike, Blade Warp, Mirrored Blades | `0x1402b5f40` | verified |
| client do 105 | Blood Boil | `0x1402b4f40` | verified |
| client do 106 | Bind Demon | `0x1402131c0` | parked |
| client do 108 | Charged Bolt Disk | `0x1402b7420` | verified |
| client do 109 | Eldritch Blast | `0x1402b5a30` | verified |
| missile server do 4 | binddemonchannel | `0x140455750` | verified (ported, engine/patches/0170) |
| missile server do 37 | miasmaboltcloudmaker | `0x140454d30` | verified |
| missile server do 38 | flamewave | `0x140455290` | verified |
| missile server do 39 | abysscenter, abyssexplode | `0x1404576b0` | verified |
| missile server do 41 | miasmaboltdot, miasmachainscloud, miasmaboltcloud | `0x140455690` | verified |
| missile server do 42 | flamewaveunveiling | `0x1404550f0` | verified |
| missile server do 43 | miasmachainsmaker, miasmachainscloudmaker, binddemonchannelmaker | `0x140455880` | parked |
| missile server do 44 | echoingstrike | `0x140457a10` | verified |
| missile server do 45 | miasmachains | `0x140457b10` | parked |
| missile server hit 34 | echoingstrike | `0x140460180`; 3.4 `0x1403FD360` | verified (ported, engine/patches/0165); 3.4's, which turns the blade, read and ported (engine/patches/0255) |
| missile server hit 60 | colossal throwing axe | `0x1404607f0` | verified (ported, engine/patches/0152: hit 38's burst with result bit 2) |
| missile server damage 16 | echoingstrike | D2RLoader slot; 3.4 `0x140401010` | read from the retail 3.4 image: what 0165 does, for 3.4's row (0255) |
| missile server damage 17 | ringoffire | `0x1404549f0` | verified |
| missile client do 71 | flamewave | `0x1401b4c70` | verified |
| missile client do 73 | flamewaveunveiling | `0x1401b4ac0` | verified |
| missile client do 74 | miasmachainscloud, binddemonchannel | `0x1401b50f0` | verified (ported, engine/patches/0255) |
| missile client do 75 | echoingstrike | `0x1401b5170` | verified (ported, engine/patches/0255) |
| missile client do 76 | miasmachains | `0x1401b52a0` | parked (its follow ported from what it calls, engine/patches/0255) |
| missile client do 77 | heraldspawner | D2RLoader slot; 3.4 `0x14012F750` | found in the retail 3.4 image, not read yet |
| missile client hit 65 | miasmachains | `0x1401b5280` | verified (ported, engine/patches/0255) |
| missile client do 67 | miasmaboltcloudmaker | `0x1401b6c00` | verified (1.14d's do 67 does the same) |
| client start 56 | Consume | `0x1402b67e0` (engine/patches/0167); Iblis-Resurrected's priority list reads `0x1402b9880` | parked; `0x1402b9880` verified (a SkillsEMon.cpp function: one reading is wrong, to settle against the image) |
| client start 57 | Mirrored Blades | `0x1402af700` | verified; 3.4's (0x1401FE910) ported in 0278: the swing and mirror count for the drawing, then start 27 |
| client start 59 | Cleave, Goatman Cleave | `0x1402afa90` | verified (ported, engine/patches/0255: the same function as start 55) |
| client start 61 | Bind Demon | `0x1402b68c0`; 3.4 `0x1401FF960` | 3.4's ported (engine/patches/0800): the target test and its refusal; client start 58's part is not |

## Testing outside town

`-testlevel 38 -testdummy 2 -testskills 5` (docs/MODDING.md, "Test switches") puts the Warlock in Tristram with
all his skills next to a stunned skeleton. Doing so found two crashes, both fixed: his demons' AI (`GenericPet`) is
one D2R added, so `resurrected_tables.py` gave them the Necromancer's pets' (`NecroPet`) until it was ported (engine/patches/0076,
"The demons' AI" below; the Colossal Ancients' AIs still get the Ancients'); and a missile whose function is one of D2R's not yet ported called an empty slot (Miasma Bolt's
hit and cloud), so those slots now do nothing until a port fills them. Hotkeys can be set in the test save with a
script (the d2s header's skill keys at 0x38 and right skill at 0x7C, then its checksum); selecting skills by
scripted clicks on the skill menu was not reliable.

Summoning his demons raised the monster one row before each (Summon Goatman a suicide minion, which ran off and
died, leaving the pale bodies; Summon Tainted a goatman): 1.14d's monstats.txt names cr_lancer8 twice, so names
past it reach the row before. Since engine/patches/0026 the rows a mod adds are reached at their own number, and
the goatmen stand by him in D2R's demon red (monstats2's `Utrans` 5).

Blood Boil (engine/patches/0031) follows D2R's server do 160 and its pet callback: each demon gives up calc1, calc2
or calc3 percent of its life (one, two or three demons; a demon the cost would kill is left out) and bursts, the
skill's fire and physical damage (with its synergies) striking everything within the aura range of it, once per cast
however many bursts reach a unit (D2R's next-hit delay). The client puts `bloodboilexplode` at each demon it bursts.
Checked in game: the bursts at each goatman and the dummy's life dropping once per cast. The client's demons come
from the party roster, which x64 never filled until Iblis-64's 0056 (the unit lists).

Engorge (engine/patches/0033) follows D2R's server do 161 and its pet callback (parked; its source is clear): the
Warlock feeds a corpse to his demons, each healing calc1 percent of its life and getting the skill's aura state for
auralencalc frames with its aura stats; the corpse is used up. Checked in game at level 10: 39% healed, the state on
for 800 frames, damage reduction up. The client's missiles (from the corpse to each demon, and one on the corpse)
were not seen: the test rig casts on the server only.

The Sigils (engine/patches/0033, and 0256 from 3.4's own do 157: below): D2R's server do 157 is in a slot D2RLoader replaced in 93847, so it followed the tables.
The cast sets a sigil missile (srvmissilea/b/c by prgcalc1: small, medium, large at levels 1, 10, 20) on an open spot
where the Warlock aims; the missile (missile server do 14, 1.14d's Grim Ward) runs skill do 30 (Lethargy, Death: as a
curse on enemies) or 61 (Rancor: on every monster, friend or foe; engine/patches/0843) every 6 frames for 100+25 per level frames, with the skill's aura target
state and stats. The client draws cltmissilea/b/c there. Checked in game: the sigils pulse and enemies in Lethargy's
take its state.

**3.4's own do 157** (build 95032 `0x140451500`, read from the retail image; engine/patches/0256) differs in three ways,
now followed:
- The sigil goes where the Warlock aims, not on an open spot near it: the cast fails when that spot is blocked
  (collision mask 5 over the missile's Size, `0x1403B65F0`) or more than 100 subtiles away.
- **Missile Limit** (calc3, 1 for each Sigil): the Warlock keeps at most that many missiles under the skill's aura
  state, `sigil`, which the three share, so a new sigil of any kind ends the old one at once (its frames left made 0).
  3.4 keeps them as stats 354 and 355 on the state's list (`0x1402967B0`, `0x1402961C0`); here they are found among
  the game's missiles (the caster's, of a do 157 skill with that aura state), the one with the fewest frames left
  ended first.
- The Warlock has the `sigil` state while a sigil lasts: its list ends with the newest sigil, and event 12 removes it.
  The state has no stats or art in 3.4's states.txt.
Before 0256 every cast added a sigil, so several could stand at once.

Sigil Death's mark (engine/patches/0035): D2R's event function 34 (verified) runs on the mark's install and each hit
the marked monster takes, and kills it when the hit leaves it at or below calc1 percent of its life (calc2 for a
boss); event 33 (not matched; written from what it calls) casts the skill's sumskill1, Sigil Death Explosion, at
sumsk1calc's level on the body when it dies, with the mark's caster (the Warlock, through the sigil missile); and
server do 153 (verified) is the corpse explosion of 1.14d on that body. D2R marks the killing hit with a result
flag 1.14d doesn't have; here the hit's total damage is raised to the monster's life, which the damaged events see
before it is taken. Checked in game: the marked dummy brought to 10% died of the next hit and the explosion followed. The mark's install, D2R's fourth aura event, came with engine/patches/0160: a monster already at or below the
threshold dies as the mark lands.

Consume (engine/patches/0036; 1.14d's start-function list gets D2R's numbers 66 to 70 through
`SKILLS_RegisterSrvStartFunction`): the start function wants one of the Warlock's own demons as the target; the do
function gives him the skill's aura state for auralencalc frames with its aura stats, keeps the demon's pet type in
it, and takes calc1 (100) percent of the demon's life. On the skill's periodic runs the state ends once that pet type
is back to its full number. D2R's monpet.txt bonuses from the consumed demon come with engine/patches/0225 (2026-12-10): the stats each bound
demon's row gives, added to the state's list.
Checked in game at level 5: the state for 3000 frames, +9% life, faster movement, and its end when a new goatman came.

Health Link, the Defiler's skill (engine/patches/0038): server start 70, server do 162 and event function 38 (all
verified, the shared hit's callback from its parked source). The Defiler links its target and up to calc3 more
enemies within the aura range (the link state, auralencalc frames, with absorbdamage firing event 38); a real hit on
a linked unit is shared: each other linked unit within calc2 subtiles takes calc1 percent of it from the same
attacker, and a shared hit doesn't share again. Checked in game: the link and event 38 on hits (47%, 4 subtiles with
Summon Defiler at 10); the sharing itself not seen (the test rig has one target).

## Porting order

Each Warlock skill with every new function it reaches: its own server and client functions and, through its
missiles and their sub-missiles, theirs (built from the mod's tables and the list above). A skill is ready to port when
each of those has a verified Iblis-Resurrected source. Ring of Fire is ported (engine PR #130), Death Mark
(engine/patches/0010) and Eldritch Blast with the hexes' event 36 (engine/patches/0018).

| Skill | State | New functions it needs (their state in Iblis-Resurrected) |
|---|---|---|
| Death Mark | **ported** (0010) | server do 155 (verified) |
| Eldritch Blast | **ported** (0018, 0023) | server do 165 (verified); client do 109 (verified) |
| Ring of Fire | **ported** (0006) | server do 154 (verified); client do 99 (verified); ringoffire: missile damage 17 (verified) |
| Blood Oath | **ported** (0050; not checked in a game) | event 35 (verified), called from 1.14d's damage pipeline; server start 66 (registers it; not needed here) |
| Engorge | **ported** (0032) | server do 161 (verified); client do 102 (parked, ported from its source) |
| Blood Boil | **ported** (0031) | server do 160 (verified); client do 105 (submitted) |
| Consume | **ported** (0036) | server start 69 (verified); server do 159 (parked, ported from its source) |
| Bind Demon | **ported, in part** (0049) | server do 158 (parked, ported from its source, with monpet.txt's bind chance); client do 106 (parked, not ported); binddemonchannelmaker: missile server do 43 (0043); binddemonchannel: missile server do 4 (0170), missile client do 74 (verified; 0255) |
| Echoing Strike | **ported, in part** (0047) | server do 166 (parked, ported from its source); client do 104 (verified, not needed: the server's missiles reach the clients and are drawn); echoingstrike: missile server do 44 (verified; the return trip, 0073; its re-aim period, 0255); missile client do 75 (verified; 0255); missile damage 16 (loader, not ported) |
| Blade Warp | **ported** (0047, 0048) | server do 166; bladewarp's server hit 42 (parked, ported from its source) |
| Cleave | **ported** (0045) | server start 68 (written from its two calls); server do 164 (parked, ported from its source); client do 103 (verified, not ported: the client swings without it); client start 59 (verified; 0255) |
| Mirrored Blades | **ported** (0047) | server start 68 (0045); server do 166; sequence 25 (0045); client start 57 (0278); client do 104 (not ported) |
| Sigil Lethargy | **ported** (0033, 0256) | server do 157 (loader slot in 93847, written from the tables; 3.4's read from the retail image, 0256); client do 101 (parked) |
| Miasma Bolt | **ported** (0042) | miasmaboltcloudmaker: missile server do 37 (verified); miasmaboltcloud: missile server do 41 (parked, ported from its source); miasmabolt: missile server hit 41 (written from what it creates) |
| Sigil Rancor | **ported** (0033, 0256) | server do 157 (loader slot in 93847, written from the tables; 3.4's read from the retail image, 0256); client do 101 (parked) |
| Flame Wave | **ported** (0040) | server do 156 (parked, ported from its source); client do 100 (parked, ported from its source); flamewaveunveiling: missile server do 42 (verified); flamewaveunveiling: missile client do 73 (verified); flamewave: missile server do 38 (verified); flamewave: missile client do 71 (parked, ported from its source); the layouts they call (written from their disassembly) |
| Miasma Chains | **ported** (0043, 0078) | server do 167 (verified); miasmachainsmaker and miasmachainscloudmaker: missile server do 43 (parked, written in part from its disassembly; the missile limit, 0078); miasmachains: missile server do 45 (parked, written from its disassembly, 0078); miasmachains: missile client do 76 (parked; its follow, 0255); miasmachains: missile client hit 65 (verified; 0255); miasmachainscloud: missile client do 74 (verified; 0255); miasmachainscloud: missile server do 41 (0042) with D2R's link pulse (0078) |
| Sigil Death | **ported** (0033, 0035) | server do 157; client do 101; events 33 and 34; Sigil Death Explosion's server do 153 (verified) |
| Abyss | **ported** (0044) | abysscenter, abyssexplode: missile server do 39 (parked when ported, written from its disassembly; verified since, and checked against it in 0255) |
| Summon Goatman | no new code | - |
| Demonic Mastery | no new code | - |
| Summon Tainted | no new code | - |
| Summon Defiler | no new code | - |
| Levitate | no new code | - |
| Hex Bane | **ported** (0018) | event 36 (parked, ported from its source) |
| Hex Siphon | **ported** (0018) | event 36 |
| Psychic Ward | no new code | - |
| Hex Purge | **ported** (0018, 0024) | events 36 and 39 |
| Enhanced Entropy | no new code | - |
| Apocalypse | no new code | - |

Two things the sources show that the port has to keep:

- Eldritch Blast's server do (165) and client do (109) act only when the unit's extra flag 0x20000000 is set (unit
  +0x128 in D2R's layout), and return at once otherwise. D2R sets that flag around the periodic skill run
  (`0x1404372e8`, 1.14d's `SKILLS_EventCallback_PeriodicSkillAura`): Eldritch Blast is a periodic skill (perdelay
  30) whose server start 28 gives the Warlock its aura state, and each run then blasts hexed enemies. The engine marks
  that run with a counter instead of the unit flag (`SKILLS_IsPeriodicSkillRun`, engine/patches/0018).
- A D2RLoader slot (the Sigils' server do 157, Echoing Strike's damage 16) has no function in the 93847 image (3.4's are read from the retail image: "D2R 3.4's own functions"); those
  behaviours have to come from D2R's 3.4 code or the skill's description.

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
  22,050 Hz) under the mod's `data\global\sfx`. Rows whose file is D2R's HD take on a stock sound (the Tainted's
  fire, Soaring Strike's impact: 30 files) play 1.14d's own sound for it, which every install has: the stock row whose
  `Redirect` names that HD group (sorceress_fireball_impact_1, boom1.wav), its members in turn where D2R's HD group
  is longer. Run with the player's D2R 3.4 files (`--sfx` global, hd\global and local\sfx): 249 files converted,
  30 stock sounds in place of HD ones, and `none` (D2R's deliberate silence, one of his death cries) left silent.
  In game (Wine, a null audio sink): casting plays his skills' WAVs from the mod. Before the client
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

## Eldritch Blast and the hexes (engine/patches/0018)

- **The hexes** (Hex Bane, Hex Siphon, Hex Purge) keep 1.14d's server do 23, which puts the hex's state on the Warlock
  and registers its aura events (`domeleeattack`, `domissiledamage`) with event function 36. 1.14d's event list
  (`gpfnSkillEventCallbacks`, 50 slots) is fixed data whose slots from 32 on are empty, so the engine keeps the event
  functions D2R added in a list of its own (`SKILLS_RegisterEventFunction`), used where 1.14d's slot is empty. Event 36
  (D2R `0x14051FDA0`, parked in Iblis-Resurrected one byte off; ported from that source): the unit hit gets the hex's
  aura target state (the debuffs, group 7) for the hex's calc1 frames, with its aura stats and the skill and level
  recorded, replacing another hex of that group; calc3 goes in as charges.
- **Eldritch Blast**, server do 165 (D2R `0x140523690`, its target callback `0x140523AB0`, both verified): on each
  periodic run, every unit within the aura range (5) carrying a state of the aura target state's group gets the
  skill's magic damage (with its synergies), calc1/calc2 as life and mana steal, its hexes renewed for their hex
  skill's calc1 frames, and the srvoverlay (`surge_hex_explode`). Not in town. Its hits carry hit flag 0x20, so they
  fire the Warlock's event 36 again, as in D2R.
- **Checked** with `-profile wcast -testlevel 2 -testdummy 2 -testskills 10 -testcast 385,0,384,0,0`: Hex Bane on the
  dummy for 150 frames on each hit, every periodic run hitting it (about 390 magic damage at level 10 with the Blade
  Warp and Hex Purge synergies) with the overlay, no faults.
- **The nova** (engine/patches/0023): D2R's client runs a periodic skill's client do itself, every perdelay frames
  while the unit has the skill's aura state; 1.14d's client has no such run. The engine adds it, for player units and
  for client do functions D2R added only, and client do 109 does there what client do 25 does (1.14d's
  `MISSILE_StartMissileEffect`, Nova's ring): `eldritchblastnova`, War Cry's shockwave art, so orange in 1.14d's art.
- **Hex Purge's explosions** (engine/patches/0024): event 36 also gives a unit it puts `hexpurgedebuff` on Hex
  Purge's Param1 (39) as the event function for its `damagedbymissile` and `damagedinmelee` events, ended with the
  state (D2R also gives it `hextrigger`, which 1.14d never fires). Event 39 (D2R `0x1405202B0`, verified): calc2 percent
  of the time the unit damaged explodes, the skill's damage to every unit within the aura range of it, the srvoverlay
  (`hex_purge_explosion`) on it, and a charge (calc3) spent; the last ends the hex. Checked with `-testcast
  389,0,0,0,0,0`: hexed on each hit, exploding at 83% (level 10, with its Param10 synergy), a charge spent each time.
- **Synergies** written with Param9 and above work (engine/patches/0022): Hex Bane's debuff lasts 150 frames plus 5
  per Eldritch Blast level.

## Flame Wave (engine/patches/0040)

D2R's Flame Wave is a line of fire waves that opens beside the Warlock and then rolls toward the target point.
The cast (server do 156, client do 100) sends the skill's missile, `flamewaveunveiling`, toward the point; calc1 (6 at
level 10) gives it its lanes a side (at most 15) and calc2 (17) a delay, with which the missile holds still
(velocity 1). D2R packs those values into four bytes of the missile's data (its +0x3C); the engine keeps them in a
field it adds, `D2MissileDataStrc::nIblisWave` (Include/IblisFlameWave.h has the layout).
- **Unveiling** (missile server do 42, client do 73): every Param1 frames (1) it adds Param2 (2) lanes a side, first
  the centre, each a `flamewave` from its spot beside the line toward the same offset from the point. Lanes stop at a
  wall (collision mask 5, counted outward from the centre); the outermost lanes' fires last a frame less.
- **A lane** (missile server do 38, client do 71): it waits its delay, then takes its row's speed (24) and, on every new
  subtile, leaves `flamewavefire` with its range (7) and, where D2R's 9x9 table (0x142381DE0, row the step mod 9,
  column the step plus the lane mod 9) says so, `flamewavelingerfire` for the fire's range plus Param2 (75 frames).
- Left out, as 1.14d has no field for them: the frame stamp D2R gives each fire (0x1403BD8A0, 0x1403BD340) and the
  light/animation value the client fire copies from its lane (0x140193A80).
- **Checked** with `-profile wcast -testlevel 38 -testdummy 2 -testskills 10 -testcast 398,0,0,0` and a temporary
  log: 13 lanes in three steps (5, 4, 4), each waiting 17 frames, then fires of range 7 (6 on the outer lanes) on each
  subtile and lingering ones of 75 frames. The client side, cast from a temporary right-click hook (the test switches
  do not run a client do): the wave of big fire rolls out and leaves small lingering fires, no faults.

## Miasma Bolt and missile ranges as formulas (engine/patches/0042)

- **Ranges as formulas.** D2R made missiles.txt's Range a formula column: `par4+min(...)` (the Miasma clouds),
  `skill('Miasma Chains'.len)`, `par1+2`, `100+(lvl*25)` (the Sigils). 1.14d reads the column as a number, so those
  missiles lasted their leading digits or no frames at all. The engine also compiles a Range that is not a plain
  number as a missile formula (D2Common/DATATBLS/MissileTbls.cpp, `IBLIS_MissileRangeCalc`), and both create
  functions use it in place of Range + LevRange. Stock rows hold numbers and are untouched. The Sigils now last
  100 + 25 per level frames, as in D2R, where they had 100.
- **The bolt** (`miasmabolt`, 1.14d's do 1) on a hit runs server hit 41 (D2R `0x140456270`, not matched yet): its
  hit sub-missile, `miasmaboltcloudmaker`, at the unit hit. D2R's also copies more of the bolt's state across.
- **The maker** (server do 37, D2R `0x140454D30`, verified; 1.14d's do 37 was an empty slot): on the frame Param1
  names (1) it drops `miasmaboltcloud`, then moves as do 1.
- **The cloud** (server do 41, D2R `0x140455690`, parked, and its pulse `0x140466EA0`, from the disassembly): every
  InitSteps frames (25) the cloud's damage, with its row's hit and result flags, to the units the skill's aura
  filter allows within its stream range (at least 1), as 1.14d's do 3 family pulses, through
  `SKILLS_ApplyAreaDamage`. ClientSend shows it on the client. D2R gives a row with Param1 set
  (`miasmachainscloud`) another pulse (`0x140466530`), not read yet; that row gets this one meanwhile.
- **Checked** with `-profile wcast -testlevel 38 -testdummy 2 -testskills 10 -testuse 395,0,0,0` and a temporary
  log: the bolt hits the dummy, the maker drops the cloud, the cloud lasts 100 frames (50 + Enhanced Entropy 10 × 5,
  from its Range formula) and pulses at frames 0, 25, 50 and 75. Not checked: the cloud's art on screen (none showed
  in the shots).

## Miasma Chains (engine/patches/0043, 0078)

- **The cast** (server do 167, D2R `0x140522CD0`, verified): `miasmachainsmaker` from the caster toward the target
  point.
- **The makers** (server do 43, D2R `0x140455880`, parked): on their one frame they create their first sub-missile
  from where they are toward their path's target unit (else its point); Param4 set (the chains maker) makes it end on
  reaching the point (1.14d's create flag 0x400). The missile is sent to every client, ClientSend or not, as D2R's
  maker sends its own batch of packet 0x73 (`IBLIS_MissileSendToClients`). Not ported yet: D2R's choice of target by
  Param1/Param2 (`0x140466820`) and the batch's extra fields.
- **The target** (engine/patches/0051): the cast passes its target unit to the maker, and the maker passes it on to
  the chain, so the chain's path carries the unit (1.14d's `PATH_SetPathTarget`) and aims at where it stands, as
  D2R's chains are bound to a unit rather than a point.
- **The chains** (`miasmachains`, server do 45, D2R `0x140457B10` / `0x140466B40`, engine/patches/0078): bound to
  their unit, they re-aim at it every frame (D2R's period is an unnamed missiles.txt byte; 1 here) and end on reaching
  it (the maker's Param4). The chains maker's CltCalc1, "if greater than 0, missile limit" (min(5 + lvl/4, 10)), caps
  how many chains its owner has in flight around him: past it the maker makes none. On a hit, server hit 41 (0042)
  drops `miasmachainscloudmaker`, whose do 43 drops `miasmachainscloud` on the spot; the cloud lasts its Range formula
  (100 frames with Enhanced Entropy 10) and pulses with do 41 every 25 frames.
- **The link, since engine/patches/0816:** its far end, its width and what breaks it are D2R's; see 0816 at the end of
  this file. What follows is how 0078 had it.
- **The link** (engine/patches/0078; D2R's pulse `0x140466530` through `0x140466310`, from their disassembly): the
  cloud's row has Param1 ("if>0 damage is applied on the link"), so each pulse hits every unit the skill's aura filter
  takes along the line from the cloud's owner (the anchor: the makers' Param1 0, "Source") to the cloud, within its
  Radius: the miasma between the Warlock and what the chain hit, as D2R's description says. The link is cut (no
  damage) while the owner is farther from the cloud than its length (the cloud maker's SrvCalc1, 40). Not ported:
  the other anchor types (Param1 1-7; no row uses them), "cut link on death / on teleport" (Param3, Param5: 0 in D2R's
  rows) and the chains' own link damage (their Param2: 0).
- **Checked** with `-testuse 399,0,0,0,0,0,0` and a temporary log: the maker, the chains' hit, the cloud maker and
  four cloud pulses, in order, no faults. Since 0078, with `-testuse 399` and a temporary log: 14 casts at level 10
  (limit 7), each cloud's pulses hit the dummy along the line from the Warlock to it; all 14 replay cases identical.

## Abyss and missile Radius (engine/patches/0044)

- **Radius.** D2R's missiles.txt has a Radius column, a formula (the Miasma clouds 2 to 4 by Enhanced Entropy's
  level, Abyss `min((par3+(sksrc('Enhanced Entropy'.lvl)/par5)),11)`, the Sigils 4/6/8). `resurrected_tables.py`
  now writes it; the mod loader keeps it beside the table (engine/platform/Mods.cpp, `IBLIS_ModMissileRadius`), the
  table loader compiles it as a missile formula, and both create functions put its value in the missile's stream
  range, where D2R's missile functions read it (the Miasma clouds' pulse, 0042). Rows without it (every stock row)
  are untouched. D2R's `sksrc` (the skill of the missile's source), which 1.14d's formulas lack, is written as `skill`
  by `resurrected_tables.py`: the same for a missile its caster owns (Abyss: 9 at Enhanced Entropy 10).
- **Abyss** (`abysscenter` and `abyssexplode`, server do 39, D2R `0x1404576B0`, parked; from the disassembly): every
  Param1 frames (12) the missile's damage, with its row's hit and result flags, to the units within its Radius (unit
  filter 0xA783 as D2R passes); result flag 0x40 only on the first pulse, as D2R clears it after. The cast is
  1.14d's start 14 and do 28; `abysscenter`'s hit 11 is 1.14d's.
- **The pull** (engine/patches/0815): Param3/Param4, D2R's "pull range", feed the Radius, and the first pulse's result
  flag 0x40 moves the units it hits to the missile's spot. Notes here from 2026-12-06 said nothing moved them; that
  missed the flag's part in the hit reaction (Debug 91923 `0x140C1F9A0`).
- **Checked** with `-testuse 402,0,0,0,0,0,0` and a temporary log: `abysscenter` lasts 50 frames (Range `par2`) and
  pulses at frames 0, 12, 24, 36, 48 (the first with result flags 0x45, then 0x05), then `abyssexplode` once.

## Cleave, D2R's sequences and skills' calc5-calc10 (engine/patches/0045)

- **Sequences 24 to 26.** D2R's player sequence table has three more (Cleave's is 24), each a set of frames per
  weapon class; 1.14d's table stopped at 23, so a skill with seqnum 24 read past it. The engine adds D2R's three,
  read from its table (`0x142386650`), and a sequence past the table has none.
- **calc5-calc10.** D2R's skills.txt has six more formulas (Cleave: calc5 the slices of the circle it strikes, calc6
  the slices in the circle, calc7 a range bonus). `resurrected_tables.py` writes them; the mod loader keeps them
  beside the table (`IBLIS_ModSkillExtraCalc`), the table loader compiles them with each row's calc1
  (`IBLIS_SkillExtraCalc`). Rows without them (every stock row) are untouched.
- **The start** (server start 68, D2R `0x140569B20`): calc3 as the swing's attack rate, through 1.14d's
  `SKILLS_ApplyAttackRateModifier` (as Dragon Tail's start). D2R then times the swing's events again from frame 0
  (`0x140490EF0`). Since engine/patches/0179 (2026-12-09) the engine does that through 1.14d's
  `D2GAME_SKILLS_RewindSkillEx(pGame, pUnit, 0)`. D2R's Double Swing uses this start too.
- **The swing** (server do 164, D2R `0x140521750`, parked): every unit the skill's aura filter allows within the
  melee search range (melee range + 4, D2R's `0x1402153E0`) plus calc7, whose bearing lies within calc5/calc6 of the
  circle around the bearing to the target, takes a melee hit as 1.14d's Whirlwind deals one (to-hit, calc1 percent
  damage, calc4 elemental, source damage). The arc test is an angle compare, not D2R's slice table (`0x1403C4C50`).
- **Checked** with `-testuse 391,391,391,0` and a temporary log: the sequence reaches its event, the do runs with an
  arc of 20 of 30 slices and a range of 4, and the dummy beside the Warlock is struck each time (missed at level 1).

## Echoing Strike, Blade Warp, Mirrored Blades (engine/patches/0047, in part)

D2R's server do 166 (`0x140522E70`, parked, with `0x140523370` and `0x1405230A0`, parked; from their sources):
- calc5 attacks (none, no cast); calc6 the damage percent the others take, all but the first when Param11 is set.
  1.14d's `clc` reads calc1-calc4 only, so `resurrected_tables.py` writes a calc5-calc10 that names another of them
  with that formula in its place (Echoing Strike's calc6, `(100/clc5)/2`, 16 at level 10).
- **Echoing Strike, Blade Warp** (a missile): calc5 of it toward the target point, the first on the line, the others
  stepped to either side (1, -1, 2, -2...), lobbed when the skill lobs; calc6 - 100 to their damagepercent (D2R
  scales a missile damage stat of its own). `echoingstrike`'s return trip is engine/patches/0073 (below); its damage
  function 16 (a loader slot) is not ported; `bladewarp`'s hit 42 is engine/patches/0048 (below).
- **Mirrored Blades** (no missile): calc5 melee hits on the target, as 1.14d's Whirlwind hits, all but the first with
  the skill's source damage scaled by calc6. D2R's ranged-weapon branch is not ported.
- **Checked** with `-testuse 388`, `392,392` and `390` and a temporary log: Echoing Strike sends 3 missiles at 16%
  for the echoes, Mirrored Blades strikes 4 times at 97%, Blade Warp sends its one missile; no faults.

## Echoing Strike's return trip (engine/patches/0073)

D2R's missile server do 44 (`0x140457A10`, verified): while the missile's flag 4 (missile data +0x30 in D2R; the
engine's `nIblisReturn`) is set, it re-aims at its owner every InitSteps frames (5 for `echoingstrike`; D2R's record
byte +0x15D, InitSteps by its place: engine/patches/0255; every frame before), then moves as do 1. D2R sets the flag outside the image (the missile's
damage function 16 is a D2RLoader slot); the skill hits on the way out and on the way back in D2R, so the engine sets
it when the outward flight would end: the blade turns back with its full range again, can hit what it hit on the way
out (NextHit, NextDelay 20), and ends at the caster (as its range ending would: AlwaysExplode, so the hit handler).
**Superseded by engine/patches/0255** (3.4's own code, read from the retail image): the blade turns in hit 34, when its
frames run out or it hits a wall, for the time it takes to reach its owner (see "The Warlock's client missile
functions").
Damage function 16's other part, D2R's "chance of pulling targets on the return trip" (DmgCalc1), is empty in D2R's
own file and not ported.
- **Checked** with `-profile wcast -testlevel 38 -testdummy 2 -testskills 10 -teststat 19,5000 -testuse 388 -modlog`
  and a temporary log: 21 casts, 46 blades turned back, 30 came home; the dummy took 10 hits against 2 with the return
  switched off in the same run length; no faults.

## Echoing Strike's hit (engine/patches/0165)

D2R's missile server hit 34 (`0x140460180`), echoingstrike's: after the damage, which takes the row's HitFlags (0x80)
and ResultFlags, the first hit of each missile that lands raises event 15 ("hextrigger") on the owner with the unit
hit, so the Warlock's Hexes (auraevent3) hex it. Hit flag 0x80 keeps 1.14d's domissiledamage event (the Hexes'
auraevent2) from firing, as in D2R. The damage itself stays the generic missile hit's.
- **Checked** with `-profile res -testlevel 2 -testdummy 2 -testskills 10 -testcast 385,388,388,388` and a temporary
  log: one hextrigger per blade that hit, Hex Bane's state on the dummy each time, the dummy's life falling, hit flags
  0xA0, and no domissiledamage event (8 of them before the row's flags were added).

## The demons' AI (engine/patches/0076)

D2R gives the Warlock's three demons (wargoatman, warbighead, warputriddefiler, and no other monster) one AI of its own,
monai.txt's `GenericPet` (D2Game\src\Ai\AiPet.cpp; the think step `0x1405D2F70`). The engine runs it natively
(`IBLIS_AiGenericPet`, appended to AiThink4.cpp) for any monai row of that name, which `resurrected_tables.py` now adds.
It reads the monster's aip1 to aip7 as D2R's twenty pet parameters, three to a column (D2R's own monai.txt names them):
leash / warp / close distance; ambient wander chance / swarm cutoff / flags; skill gather type / allow skill bonuses /
skill choose type; the plain attack's mode / aitype / bonus; the melee sweet spot min / max / bonus; the ranged sweet
spot min / max / bonus; a random and a progressive bonus. Each think:

- **Follow** (`0x1405D3170`): an owner farther than the leash distance is followed first; past the warp distance the
  pet warps to him, past 10 subtiles or in another level it follows his trail, by a moving owner it keeps up, within
  2 subtiles it steps aside, else it idles near him. The moves themselves are 1.14d's pet moves (`0x5E3EA0`), which
  D2R's `0x1405D6910` keeps case for case.
- **Fight** outside town (`0x1405D3530`): the pet's monstats skills (and its plain attack when aip4(N) names an
  aitype) become actions; units within 32 subtiles are sorted out as candidates (`0x1405D4960`, `0x1405D4F30`): the
  nearest in sight for melee skills (aitype 4, 12), the nearest in the ranged band for aitype 5, the unit of the
  nearest 8x8 cell for area skills (3, 11), the nearest enemy not yet in a link's target state for aitype 2 when the
  flags have 2, and the counts near the pet and its owner. Each action is scored (`0x1405D5C00`): reqlevel / 4 +
  aibonus + skill level, -5/-10/-20 for the target's 33/66/100 resistance to the skill's element (as much more when
  it is negative), then by aitype: melee +10 inside half the melee sweet spot plus the melee bonus; ranged -10 there
  and -5 with an enemy within 5 subtiles, plus the ranged bonus; a link or a buff whose target lacks its state runs at
  once. One action is picked (`0x1405D3390`; a random pick weighted by score, or the best first when the skill choose
  type is 0) and run (`0x1405D41B0`, `0x1405D3DA0`): a melee skill walks or runs to its target first, a ranged one
  backs off inside the band's minimum or closes in from outside it. The same skill on the same target is used again
  (scored at once) for up to 25 thinks in a row while the target is still a candidate, rechecked every sixth think
  (wrong: only while the pet walks to it; engine/patches/0804, below).
- **Auras** (aitype 6; the Tainted's Resist Fire) stay on: the pet's right skill is set to it.

Not ported: the skill gather types 1 and 2 (the pet's whole skill list; the demons use 0, their monstats skills), the
swarm cutoff's count of the other pets' targets (0 for all three), the progressive bonus (no progressive demon skill),
D2R's check for a pet standing on an occupied spot (its collision mask has no sure 1.14d match), and the corpse and
owner-protect target modes (aitype 7, 13), kept simple. The AI's memory (target, last skill, repeats, think counter)
lives in the AI control's three parameters.
- **Checked** with `-profile wcast -testlevel 38 -testdummy 2 -testskills 10 -teststat 19,5000 -testuse 373,376,377
  -modlog` and a temporary log: in 60 seconds the goatman used Stun, Berserk, Frenzy, Cleave and its plain attack on
  the dummy, each kept for a run of thinks; the Tainted cast Fire Ball from 3-4 subtiles; the Defiler cast Health Link
  three times and otherwise followed; no faults. The tick's own target search idles a monster with no target in
  sight, so the AI's table entry has none (it finds its own); all 14 replay cases identical.

### How the demons choose, against D2R's source (engine/patches/0804)

Iblis-2R-Debug has the Debug build's whole AiPet.cpp (91923) matched. Read against it, 0076 differed in these points, now
D2R's. (2026-12-27, Claude. 93847's verified `0x1405D3390` has the same fallback; 3.4's `0x1404BC9C0`, which runs an
action, is another version than 3.1.1's and has no source yet.)

- **A used skill isn't kept.** D2R keeps a chosen skill for the next think only while the pet walks to its target, or when
  the skill has the repeat flag. 0076 kept it after its use too, up to 25 times in a row, so a demon used one skill over and
  over. (`0x140F05760`)
- **Its target** is checked alone, against the kept skill's kind; every sixth think it must be the one chosen afresh.
- **A buff** (aitype 1) is never tried at an enemy: it waits for a think without a target.
- **The plain attack** or the skill Attack is the fallback when the rolled skill can't be used, not the first skill listed.
- **The way to a target:** at a run when the monster can, with three more tries round what is in the way.
- **With no target**, the pet steps off a spot a missile covers (collision mask 0x40).
- aip2(H)'s flag 1 (don't prefer the strongest) and aip3(N) (skill levels with bonuses) are read.
- Aitype 8 (heals) is new; 12 (drains: not under 25 percent drain, sooner when hurt) and 13 (leaps: not within reach, to the
  enemy nearest the owner when hurt or crowded) are scored as D2R's.
- **Still not ported:** aitype 7 (teleports), corpse targets, buffs for the owner and other pets, summons' pet limits,
  gather types 1 and 2, the swarm cutoff and progressive skills. No 3.4 row reaches any of them: the three demons are the
  only monsters with this AI, and their skills are aitype 2, 4, 6 and 11 with none of these set (read 2026-12-27). The
  level's sight range for a melee target is engine/patches/0818.
- **Following (engine/patches/0805):** the moves are D2R's own (`0x140F00380`), not 1.14d's pet moves as 0076 had them.
  Catching up, a demon makes for where the owner is going, at a run when it can, with aip1(H)'s extra speed (0076: a walk
  along his trail at a random 40 to 79 percent); it strolls at aip2's chance (0076: 10 percent). The warp is still 1.14d's.
  Not ported: move 4 (stepping aside from a spot in D2R's player data). Checked with the same stand-ins: from 40 subtiles
  away it is back in 7 thinks, 6 of them at a run with +60, where it took 11 at a walk.
- **Checked:** the AI compiled with stand-ins for the game, before and after, over 400 thinks beside two enemies: before, one
  skill 374 times of 395; after, the attack and three skills 76 to 116 times each. Not checked in play.

## The Colossal Ancients (engine/patches/0083)

D2R's Colossal Summit fight (D2R's `Ai\AiColossal.cpp` and the altar and statues of its `ObjMode.cpp`), ported from the
build 93847 image (the notes in iblis-resurrected's queue cover each function), in AiThink4.cpp:

- **The objects.** The statues (objects.txt rows 584-586, InitFn 80) register with the fight; the altar (583,
  OperateFn 74, D2R 0x140590B00) puts each into its awakening mode (3) and the altar into mode 1. When a statue's
  awakening ends (its mode 3 frame count; D2R 0x140595000) its Ancient spawns there (Talic `colossal1`, Madawc
  `colossal2`, Korlic `colossal3`, found by their monstats Id) and the statue goes to mode 4. The fight's state is
  per game.
- **The phase** (0x14059CA10): stat 210 (`ua_escalation`) rises to 1 at aip7(H) percent life (66) and 2 at aip7(N) (33),
  never below the number of fallen brothers and never down; stat 211 (`ua_defeated`) counts the fallen.
- **Each Ancient's AI** (Talic 0x14059BA50, Madawc 0x14059B200, Korlic 0x14059AD00): the Arreat Ancients' with the fight on
  top: the aura kept on, the enchant cast when its state is off (Madawc's storm and Korlic's Blizzard from the second
  phase), UberAncientsHeal once after the first brother falls and once after the second, Nest on a random wait of
  aip7(H) to aip8(H) frames up to aip6(H) summons, and in the attacks an escalation summon from the first phase
  (Talic's whirlwind also has its calc5 chance of its calc7 skill, Colossal Volcano, from the second). The
  barbarians' (0x14059A7F0, 0x14059A610, 0x14059A340) whirl, throw and frenzy as their rows say.
- **A death** (0x140599BD0): if others live it summons aip6(N) barbarians (to the cap) and the last survivor summons
  once more (0x14059C770); the last death kills every summon and casts the row's Skill7.
- **A player joining** (D2R's call from Clients.cpp) starts the fight over: Ancients and summons removed, statues and
  altar back to rest.
- The aip columns are read at Hell's column, as D2R reads its row's +0x94 on directly.
- **Art.** A skill whose mode (or sequence's modes) the monster's monstats2 lacks is cast at once, without the
  animation: the mod's art for Talic and Korlic has no SC, and D2R's spawner sequence plays S1. Self-buffs (the
  enchants, Madawc's storm) are cast on the Ancient himself.
- **The Colossal Summit** (engine/patches/0097; levels.txt 137, a copy of the Arreat Summit): the mod's level row
  (numbered by the engine after 136) and its lvlprest row, which points at the Arreat Summit's own map
  (`Expansion/mountaintop/MtnTop.ds1`; D2R's copy, `Garden/ColossalSummit`, is not a 1.14d file) and is entered as
  that level is (Position 0; D2R's row says 1, for a tile its own map has). In a level whose LevelName is
  `ColossalSummit`:
  - the Arreat altar and statues (objects 546, 474-476) become the mod's rows of the same names past 582 (D2R's
    ColossalAltar, colossal_statue_1 to 3), and the Worldstone Keep door (547) is left out;
  - its warp tiles lead nowhere (the row has no warps): they are plain tiles, as 1.14d leaves Pandemonium Run 1's.
  The way in is D2R's cube recipe: the five statues (misc.txt `ua1`-`ua5`, Hell only) give `"Red Portal,lvl=137"`,
  which the engine now reads (`Red Portal` output type 4, `lvl=` an output's level): a red portal beside the player
  to that level, with its partner there, when he stands in its act (Act 5), as the Cow Portal's opens. D2R's
  PreventTownPortal and its level group have no 1.14d column. The statues drop from the Hell act bosses, more often
  terrorized (`tools/resurrected_tables.py` carries D2R's treasure classes, docs/DIFFERENCES.md "D2R's treasure
  classes"); `-testportal 137` opens the portal for testing.
- - **The reward** (engine/patches/0101): each Ancient is spawned with no treasure (UNITFLAG_NOTC, as D2R's 0x14059ABA0
  registers it), and the last one standing gets its treasure back (0x140599E62), so only the last kill drops: Uber
  Talic, Uber Madawc or Uber Korlic, one of that Ancient's two Colossal Jewels (Talic: Defender's Bile, Defender's
  Fire; Madawc: Guardian's Light, Guardian's Thunder; Korlic: Protector's Stone, Protector's Frost). The table tool
  carries the jewel base (misc.txt `cjw`, its type `cjwl`), the six uniques, the three classes, and the monsters'
  treasure columns, which D2R names by kind (TreasureClass, ...Champ, ...Unique, ...Quest for 1.14d's
  TreasureClass1-4): the monsters the mod adds had none before.
- - **The fight's skills** (engine/patches/0094, SkillBar.cpp and the client's Missile.cpp):
  - server do 168, Talic's Whirlwind (0x140567740): calc3's chance (100 from the first phase) of calc6's skill (Fire
    Twisters) at calc2's level, cast where he stands as an item proc is (D2R 0x14056B020, `IBLIS_CastSkillAtSelf`),
    then Whirlwind's do function (76);
  - server do 169, UberAncientsHeal (0x14057D030): life up to calc1 percent of the maximum (75 after the first
    brother falls, 100 after the second), never lowered;
  - server do 170, Korlic's Leap Attack (0x140567650): Leap Attack's do function (78), then calc5's skill (Cold
    Fissure from the first phase) at calc6's level where he lands;
  - server do 171, Charged Bolt Disk (0x140579280): calc1 (32) of its missile around Madawc in the classic missile
    pattern (`SKILLS_CreateMissilePattern`, the same offsets in D2R), each on a charged bolt's path (D2R's missile
    init 6);
  - client do 108 is 171's client side; client do 97 (Colossal Volcano, 0x1402B2120) only checks the skill has a
    missile and a target point (D2R also tests the point's collision); the server's Volcano (123) makes the missiles.
  - calc5-calc10 are read from the table the engine keeps beside skills.txt (engine/patches/0045), also in the AI's
    escalation-2 cast (it read past calc4 before this).
- `tools/resurrected_tables.py` now adds the six monai rows (`NATIVE_AIS`; no stand-in AIs are left) and carries the
  whole monseq.txt with D2R's new sequences appended.

## Blade Warp's warp (engine/patches/0048)

`bladewarp`'s server hit 42 (D2R `0x140460A40`, parked; from its source): its living owner teleports to where the
missile hit, where the level allows teleporting (on a Teleport 2 level not onto a blocked spot, mask 0x804), then the
hit explodes as 1.14d's hit 44 (Exploding Javelin) does, over the hit's range or the skill's aura range (Param1,
4). D2R skips the warp for a missile with a flag of its own (0x40000) that nothing here sets. Checked with
`-testuse 390` in Tristram and the Blood Moor and a temporary log: the Warlock lands where the blade hit.

## Bind Demon's channel (engine/patches/0170)

D2R's server start 64 for Bind Demon is a slot D2RLoader replaced (`ServerSkillStartBindDemon`); matched from its
D2RCore decompilation with the image functions it calls (the owner's matching, 2026-12-09):
- **The target test**, in D2R's order:
  1. the skill's aura state in range;
  2. a monster;
  3. of alignment 0;
  4. not a Herald or a Herald's minion (D2R's type flags 0x200 and 0x400; here the heraldtier stat);
  5. with a monpet.txt bind chance (the engine's bindhp column);
  6. not a hireling;
  7. targetable as `0x14034C730` with its first check: not attached (143) or uninterruptable (54), with monstats and
     monstats2 rows, a walk mode (monstats2 mode flags WL), and attackable or dead;
  8. monpet's calc2 gate: Bind Demon's base level 15 for a unique or minion and 10 for a champion; the 22 superuniques
     monpet names have their own rows (base level 20, their own chance, cap and Consume bonuses), carried as
     superuniques.txt engine columns since engine/patches/0226 (2026-12-10).
- **The channel.** The caster gets state 216 (`skill_channeling`) for 20 frames, with stats 350 (the skill), 363 (the
  tick count, from 1) and 84 (the target's GUID). The skill's `srvmissilea`, `binddemonchannelmaker`, is made from
  the caster toward the target, and its do 43 makes `binddemonchannel`. A start on the same target renews the state
  for 7 frames and counts a tick; on another target the state ends and the start fails.
- **Missile server do 4** (`0x140455750`): the channel is stepped onto its bound unit each frame (`D2Common_10230`),
  with no velocity. In town it does nothing more. Its life is kept by the start and the state's end, as 3.4 keeps it
  (engine/patches/0258; until then it lasted while its owner had state 216).
- **Not ported:**
  - the caster's sequence rewind to frame 8 on each renewal (`UNITS_SetCurrentSequenceFrame`, `0x140490EF0`);
  - client start 58's overlay, sound and client state, which client start 61 goes on to when the target passes. The
    test itself and the line on a refusal are engine/patches/0800 (below).
- **D2R 3.4's own start 64** (read from the retail image, engine/patches/0257): `0x140452F50` refreshes the caster's
  path target (`0x140378760`: dropped if gone, or if it is an item equipped or in a belt (modes 1 and 2)), takes it
  unless it is the caster, tests it (`0x140296EC0` with the level gate on) and runs the channel (`0x1403B7810`).
  - **The target test** is the eight steps above. Its monpet row: a superunique's (monster type flag 2) comes only
    from superuniques.txt's own link, which 3.4's monpet loader (`0x1402BB710`) sets for the superuniques monpet
    names and leaves unset for the rest; any other monster's from its monstats row. A superunique monpet does not
    name cannot be bound, whatever its monster: 0257 does so (`SKILLS_IblisBindHpOf`, in the start's test and in do
    158), where 0226 let it take its monster's row. The row's `bindchancecalc` (+0x74) must be set, as the engine's
    bindhp.
  - **The channel**, as the engine's: a player only; the state 216 list (20 frames, event 12 at its end) with stats
    350, 363 (1) and 84 (the target's GUID); a start on the same target renews it for 7 frames and counts a tick, on
    another ends the state and fails.
  - **The channel's missile** (engine/patches/0258): the list names a missile by stats 353 and 354
    (`source_unit_type`, `source_unit_id`; `0x1402DD4B0` writes them and marks the missile with data flag 8). The
    start names the maker it makes; the maker's do 43 hands each missile it makes to a callback (`0x1404035E0`),
    which names that missile, the channel, in the maker's place when the maker was the named one. A renewal finds
    the named missile (`0x1403B7670`): it gives it 7 more frames when it has fewer left than it has lived plus 7, or,
    when it is gone, makes a maker again. The list's remove callback (`0x1403B7730`) ends the state, sets the
    caster's flag 0x40 (1.14d's `UNITFLAG_SKSRVDOFUNC`, the do function done) when it is still using the skill, and
    leaves the named missile one frame. The channel's own life is its range, 100 frames. 0258 does all of this; from
    0170 to 0258 the channel lasted while its owner had state 216 (its do 4, which no longer checks the state).
  - **Left as they are:** the maker is made at the target (origin the target, create flag 1, no target unit) with
    its target's type and GUID in its missile data (+0x28, +0x2C), which 3.4's do 43 (`0x140402F00`, 1,755 bytes)
    reads with the row's anchor type (Param1); the engine made it at the caster toward the target until engine/patches/0825, and its do 43
    takes the maker's path target. A renewal rewinds the caster to frame 8 (`0x140379390`, D2R's
    `D2GAME_SKILLS_RewindSkillEx`); the client would have to do the same, and D2R's client start 61 does not show it.
- **Checked** with `-profile res -testlevel 2 -testdummy 19 -testskills 10 -testuse 382` and temporary logs: the
  start took the Fallen dummy, the maker (723) made the channel (724) aimed at it, and the channel stood on the
  dummy's spot until the state ended 20 frames later. Some runs never started the cast (see the PR).

## Bind Demon's client start (engine/patches/0800)

D2R's client start 61 (3.4's `0x1401FF960`, from Iblis-2R's `refs/d2r95032/1401FF960.cpp`, whose names are inferred)
runs the server's target test (`0x140296EC0`) on the client. On a target that can't be bound, or none, the player says
his "I can't" line (speech 0x14) and the start fails, so the client drops the cast. Before 0800 the engine's client had
no start 61 and played the whole cast on a target the server refused. (2026-12-27, Claude.)

- **The test** is the server's (0170, 0226, 0257) with what the client has: the spawn packet carries the champion,
  unique, superunique and minion flags and the superunique's number, and the mod's columns are the same tables.
- **Left to the server:** a Herald (its stat isn't sent) and whether the target can be attacked. On those the client
  still plays a cast the server refuses, as before.
- **Only the player's own cast is tested.** D2R tests every unit's; here another player's base skill level isn't known.
- **On success** it goes on to client start 58's function: engine/patches/0801 (below).
- **Checked:** the two tests, taken from the patched tree and compiled with stand-ins for the game's functions, over
  884,736 combinations of target, rank, base level and row: the client never refuses a target the server takes, and is
  looser only for a Herald or a target that can't be attacked. Not checked in play (no game files in the session).

## Bind Demon's channel held (engine/patches/0801)

D2R holds the channel while the button is down by going back to frame 8 of the cast at each renewal, on both sides. The
sources are the Debug build's (91923), matched in Iblis-2R-Debug: the server's channel `0x140BF4EE0`, client start 58
`0x140706DC0` and client do 106 `0x140707000` (3.4's: `0x1403B7810`, `0x1401BD070`, `0x1401BD3E0`; 3.4's are other
versions, not compared here). It is how 1.14d holds Inferno, with state 216. (2026-12-27, Claude.)

- **Client start 58:** the skill's prgoverlay and prgsound as the channel starts, and state 216 for 20 frames. A renewal
  goes back to frame 8, for 7 frames, and gives the state 7 more.
- **Client do 106:** the skill's cltmissilea toward the target for calc1 frames, and another player's cast held.
- **The server's renewal** goes back to frame 8 (`D2GAME_SKILLS_RewindSkillEx`), which 0170 to 0258 left out.
- **Only in a sequence that acts past frame 8** (Inferno's acts on 10). Both sides ask the same test; with any other
  animation they do as before 0801.
- **What it changes in play:** a held Bind Demon rolls once for each renewal (about 7 frames), where each took the whole
  cast, so it binds sooner.
- **Checked:** in 1.14d's Inferno sequence, with the engine's own rewind function compiled with stand-ins, a renewal acts
  2 frames later and ends at 7, the client's length. Not checked: in play, and that Bind Demon's row uses such a sequence.

## The Sigils drawn as the server sets them (engine/patches/0802)

Client do 101 now does what the server's do 157 does (0256) and D2R's client does (Debug 91923 `0x1408A0FB0`, matched in
Iblis-2R-Debug; 3.4's `0x1401FD9C0` is another version, not compared). (2026-12-27, Claude.)

- **Where:** the spot he aims at; none when it is blocked or more than 100 subtiles away. The client looked for an open
  spot near it before, and drew a sigil where the server had set none.
- **How many:** calc3's limit ends the oldest at once. Before, an old sigil stayed drawn after the server had ended it.
- **Checked:** the limit, compiled with stand-ins: the caster's older sigils end, and the new one, another player's and
  another skill's missiles stay. Not checked in play.

## Bind Demon (engine/patches/0049, in part)

D2R's server do 158 (`0x140520CF0`, parked; from its source) with D2R's monpet.txt (a table 1.14d lacks):
- **Which monsters.** monpet.txt lists the monsters Bind Demon can take; their `bindchancecalc` varies only by the
  life percent below which they can be taken. `resurrected_tables.py` writes that as the engine's monstats column
  `bindhp` (patches/update/monstats.patch.txt, by `*row`: a few Ids are in monstats.txt twice), which the mod loader
  keeps beside the table (`IBLIS_ModMonsterBindHp`); 148 of monpet's 171 monsters are in the 1.14d table.
- **The roll** (monpet's calc1-calc4, as one formula): below bindhp percent of its life, a champion only from Bind
  Demon level 10 and a unique or minion from 15, the chance is dm34 of Param3/Param4 (12 to 64) + Death Mark's level
  + the missing life percent / 5 (/ 10 a champion, / 20 a unique or minion; since engine/patches/0267, a superunique
  with a monpet row of its own divides by that row's number, 25 to 50, the superuniques column `bindhpdiv`). D2R rolls
  on every twelfth tick of the channel; this rolled on each with a twelfth of the chance until engine/patches/0823, which
  rolls as D2R does and divides by 5 for a unique or minion, as D2R's compiled formula does.
- **Taken**, the monster leaves its leader and becomes the caster's pet of the skill's pet type (`binddemon`, petmax
  1), as Revive's pets are made (summon passive stats, the pet list, summon AI). Not ported: D2R's removal of the
  monster from its spawn region, the client do 106 (the held cast animation).
- **Its life** (engine/patches/0074): monpet's BoundStat1 caps a bound demon's max life, every monster's at one of
  four values (12,000, 13,200, 13,600 or 20,000) plus a twentieth of it for each player past the first (D2R's
  monster_playercount; here the game's player count). `resurrected_tables.py` writes the two numbers as the monstats
  columns `boundmaxhp` and `boundmaxhpplayer` (148 monsters); the mod loader keeps them (`IBLIS_ModMonsterBoundMaxHp`).
  Checked with `-testlevel 38 -testdummy 19 -testdummystat 6,3840000 -testskills 10 -testuse 382` and a temporary
  log: the Fallen dummy (100,000 life) was bound and its max life became 12,000; no faults.
- **Checked** with `-testlevel 2 -testdummy 19 -testskills 15 -testuse 382` (a Fallen) and a temporary log, the
  dummy's life lowered and the roll forced: bindhp 99, chance 82, bound, no faults.

## Blood Oath (engine/patches/0050)

D2R's event 35 (`0x14051F4D0`, verified), which D2R fires on its absorbresisteddamage event once Blood Oath's start
(server start 66, `0x14042FA90`) has registered it. 1.14d has neither, so `SUNITDMG_ExecuteEvents` calls it
(`IBLIS_BloodOath`) on every hit a player takes, just before the life is drained: a player with Blood Oath (the
skill whose srvstfunc is 66) moves calc1 percent of the hit (at most 100) to its pets of the skill's pet type
(demon), at most calc2 (3) of them, shared evenly; each takes its share as a hit from the attacker. Stock rows have
no srvstfunc 66, so nothing changes without the mod. Not checked in a game yet: the test switches have no way to
have the player struck with demons out; the replay cases are unchanged.

## Skill descriptions (engine/patches/0020)

D2R's skilldesc rows fill most numbers into their string's own codes (`Duration: %d seconds`), with line types 36, 74,
75, 76, 78 and 79; 1.14d's code fills a number before or after its text, and its 1.14d strings for the same keys say
"seconds". `resurrected_tables.py` writes the Warlock's 36 lines (and a 74 that divides) as 136, the engine's number
for D2R's 36, and points every line of those types at a copy of D2R's string under `D2R.<key>`
(`strings/zz-d2r-lines.json`), so stock skills keep 1.14d's text for the same keys. Hovering a Warlock skill halted
the game before: 1.14d's formatter stopped on D2R's `%+d`. Param9 and above work since engine/patches/0022 (synergies read +35%, Eldritch Blast's
Hex Duration +0.2 seconds per level). The Warlock's skill tree art leaves its close button's square in other columns
than the Necromancer's, so the button sat on a skill (Demon page) and left an empty square: `resurrected_tables.py`
finds each page's square in the art and writes `skillTreeClose` (engine/patches/0028).


## The Warlock's client missile functions (engine/patches/0255)

Every missile function the Warlock's rows name past 1.14d's lists now has its server side; this fills the client's,
from D2R build 93847's functions as Iblis-Resurrected matched them (2026-12-14):

- **Client do 74** (`0x1401B50F0`, verified), `binddemonchannel` and `miasmachainscloud`: a missile with a home unit
  (its missile data's home type and id) is put on that unit's spot each frame, then moves as do 1. 1.14d's client never
  learns a missile's home, so packet 0x73's dword at +0x01 (sent as 0 and never read by 1.14d) carries it when one of
  D2R's makers sends a missile whose row runs client do 74 (`IBLIS_MissileHomeCode`, from the server missile's path
  target: the unit Bind Demon's channel is bound to; the type in the top three bits, the id in the rest). The client
  sets the home with 1.14d's `MISSILE_SetHomeType`. Bind Demon's channel now stands on its demon on the client as it
  does on the server (do 4, 0170), where before it stood where it was made.
- **Client do 76** (`0x1401B52A0`, parked with no source: from the functions it calls), `miasmachains`: the same
  follow, then do 1. Left out: a callable over the owner that D2R hands its effect code with a value for the owner's
  mode (`0x1403BC780`).
- **Client hit 65** (`0x1401B5280`, verified), `miasmachains`: the chain takes the unit it hits as its home. The row
  has no ClientCol, so the client's chain seldom hits anything itself; as in D2R.
- **Echoing Strike's way back, from 3.4** (build 95032, the retail image: server hit 34 `0x1403FD360` with
  `0x1402D8770`, damage 16 `0x140401010`, do 44 `0x140404870`). In 3.4 the hit function is what turns the blade.
  Called with the unit hit, or with none when its frames run out or it runs into a wall:
  - in a town it ends;
  - on its way out a unit hit while frames remain takes the damage and the blade flies on;
  - when its frames run out or it hits a wall it turns: the return flag set (+0x30 = 4), its frames, total and left, made
    the time to its owner at its speed, `(min(distance, 50) << 16) / (velocity << 4)`, at least 1, its path aimed at
    its owner and recalculated, and a new cast id (so it can hit the same units again; NextHit does that here);
  - on its way back a unit hit while frames remain takes the damage; a wall, or its frames running out, ends it.
  Damage 16 adds the row's HitFlags and ResultFlags and raises the hextrigger event once per blade, which 0165 does.
  Its other two parts are empty in 3.4's row: a pull chance on the way back (DmgCalc1, result flag 0x40, which 1.14d
  doesn't read) and weapon wear on the first hit (dParam1). Do 44 only re-aims while the flag is set. Before, the
  engine turned the blade where its frames ran out with its full range again and ended it at its owner; now it does
  3.4's, and the blade also turns at walls.
- **Client do 75** (`0x1401B5170`, verified), `echoingstrike`: while its return flag is set, the blade re-aims at its
  owner every InitSteps frames, then moves as do 1. The client copy turns as 3.4's hit 34 does when its frames run
  out (out of town), so both copies fly the same way back. A wall ends the client copy (1.14d's CltDoCommon removes it
  on the collision) where the server's turns.
- **InitSteps.** Server do 44 and client do 75 read D2R's record byte +0x15D for the re-aim period. It is InitSteps:
  1.14d's +0x135 moved by the 0x28 bytes D2R adds before it (HitFlags +0xA8 to +0xD0 and KnockBack +0xAE to +0xD6
  moved the same), and the verified do 41 takes the Miasma clouds' 25-frame pulse from it. Do 44 re-aimed every frame
  before; it now does every 5 (`echoingstrike`'s InitSteps).
- **Client start 59** (Cleave, Goatman Cleave): D2R's slot 59 holds `0x1402AFA90`, the function its slot 55 holds,
  which engine/patches/0204 ported as `SKILLS_CltSt55_ParamAttackRate` (the skill's Param9 as the client's attack rate
  for the swing). Iblis 2R has its 3.4 match (`0x1401F8DA0` in build 95032, submitted). Cleave and Goatman Cleave's
  client start was empty before, so the client swung at the plain rate.
- **Client do 67** (`0x1401B6C00`, verified; `miasmaboltcloudmaker`) is 1.14d's do 67 with D2R's cast id and frame
  stamp: nothing to port (1.14d's `MISSILE_GetRemainingFrames` counts the frames flown, as D2R's elapsed count does).
- Checked against sources verified since they were ported: server do 39 (Abyss: the code's old note of a pull left
  out is gone, as its callback only deals damage; wrong, see 0815), do 41 and its pulse (the Miasma clouds), client do 71 (Flame
  Wave's lanes), server start 68 and server do 166: the ports do what the sources do, less D2R's hit class on the
  damage, its cast ids and its frame stamps.
- Still without code: client do 77 (`heraldspawner`; 3.4's is `0x14012F750`, found but not read yet).
- **Checked:** the whole patch series applies; the Linux build compiles every game file and links, with the new
  functions in the program. Not checked in play (the session had no Wine and no game files): the channel on its
  demon, the blades' turn and way back on server and client, Cleave's client swing rate.

## D2R 3.4's own functions, from the retail image (2026-12-14)

The owner's decoded copy of the retail 3.4 `D2R.exe` (build 95032; its `.text` is the code Iblis 2R matches against,
its `.data` a different dump's) has every function slot that D2RLoader replaced in 93847. The tables, by their entry
sizes against 93847's (Iblis-Resurrected's function-table pairs):

| List | 3.4 address |
|---|---|
| skill server start | `0x14164C710` |
| skill server do | `0x14164C9F0` |
| skill event | `0x14164C5B0` |
| object operate | `0x14164D540` |
| missile server do | `0x14164D980` |
| missile server hit | `0x14164DB40` (76 slots) |
| missile server damage | `0x14164DDA0` |
| missile client do | `0x141611EF0` |
| missile client hit | `0x1416121D0` |

The slots 93847 lacked: server start 64 `0x140452F50` (Bind Demon), server do 157 `0x140451500` (the Sigils, ported in
0256), missile damage 16 `0x140401010` (Echoing Strike, 0255), missile server hit 49 `0x1403FF9B0` and client do 77
`0x14012F750` (the Herald spawner). Read so far:
- **Server start 64** is short in 3.4: a target test (`0x140296EC0`, 388 bytes) and then the channel (`0x1403B7810`,
  1,531 bytes). Checked against the engine's start 64 (0170) in engine/patches/0257; "Bind Demon's channel" below
  has what differs.
- **Server hit 49** (Herald spawner) has two ways: a Herald the Terror Zone system queued for the missile's level (a
  list on the game per level, the entry found by the missile's id: the monster and its parameter, spawned at the
  missile's spot when the missile is in that level, else kept for later), or the row's SHitCalc1 as a monstats index at
  sHitPar3's tier (0: the game's current tier; empty in 3.4's row). The engine's hit 49 (0143) brings one of the level's
  monsters at the game's Herald tier; matching 3.4's needs the Terror Zone queue, docs/HERALDS.md.

## Client functions left as they are (2026-12-06)

- **Client do 104** (Echoing Strike, Blade Warp, Mirrored Blades; `0x1402B5F40`, verified, which hands the count and
  missile to `0x1402B6060`, parked at 656 of 667 bytes): it fires the client's own copies of the skill's missiles in a
  fan, every other one stepped to alternating sides. The engine's server do 166 makes those missiles and 1.14d sends
  them to the clients, so they are drawn without it (`-testuse 388`: the streak flies from the Warlock to the dummy).
- **Cleave's client start** (`0x1402B5030`, verified) sets the unit's flag 0x40 and calls `0x1402B5080`, which
  drives D2R's HD effect renderer (three engine vtable calls, parked for that reason): nothing 1.14d can draw.

## Checked against 3.1.1's Debug (2026-12-27)

The Warlock's server functions read against Iblis-2R-Debug's matched sources; what differed:

- **0806, what Blood Boil and Consume cost the demon.** Blood Boil's and Consume's cost goes in the hit's total, which is what `SUNITDMG_ExecuteEvents` takes from life, as D2R's shared helper has it (Debug 91923 `0x140DE4800`). It was put in the physical damage, which only a missile's hit adds up, so Blood Boil cost the demons nothing and Consume left its demon alive.
- **0807, what Sigil Death counts of a hit.** Sigil Death's mark (event 34) subtracts the hit's total from the life left, as D2R's (Debug 91923 `0x140DDE210`; 3.4's `0x1404517E0` is the same code). It subtracted only the physical part, so a hit of fire, cold, lightning, magic or poison that left the monster under the threshold did not kill it.
- **0808, death Mark's order.** The demons Death Mark teleports take the marked unit as their target, as D2R's do (93847 `0x140520930`, Debug 91923 `0x140DE3AE0`; D2R's pet AI keeps its target in the same place, `0x140EFF030` and `0x140EFF0D0`). They chose for themselves. The mark also lands only on a unit the caster can attack (93847 `0x140521EC0`); it could land on a friend. An order only reaches a monster whose monstats row has switchai, as in D2R; whether the demons' rows do was not checked. 3.4's versions are marked changed and were not compared.
- **0809, consume's attack rate bonus.** A consumed demon's attack rate bonus (stat 68) is also given as stat 69, the other animations' rate, and the Warlock's speeds are worked out again after the bonuses, as D2R's (Debug 91923 `0x140DE0D20`). The speeds were worked out before the bonuses went in. 3.4's version is marked changed and was not compared; which demons give the bonus was not looked up (no tables in the session).
- **0810, a bound demon's level and regeneration.** A demon above its master's level comes down to it, and its regeneration is worked out from its life after the cap; none for a champion, unique, superunique or minion, as calc7 says (1 none, 0 this rule), as Debug 91923's `0x140DE3EE0`. It kept the regeneration of its uncapped life. This follows 3.1.1; 3.4's function has not been compared. Left out: calc2 to calc5, which 3.1.1 reads as monster modifiers given to the bound demon; Bind Demon's row is needed to know if they are used.
- **0811, Where Echoing Strike's later blades aim.** Echoing Strike's blades after the first start a step to the side and aim at the same point as the first, as D2R's do on the server and the client (Debug 91923 `0x140DE6AF0`, `0x1408A2DF0`). Their aim was stepped to the side too, so they flew side by side and passed a lone target. 3.4's two missile makers are the same code as 3.1.1's; the function that calls them has not been compared on this point.
- **0812, Mirrored Blades with a bow or crossbow.** With a bow or crossbow, a skill with server do 166 and no missile of its own fires calc5 of the weapon's arrow or bolt in the blades' fan, as D2R's (Debug 91923 `0x140DE34B0`, client `0x1408A1D50`); the first uses ammunition unless it is a magic arrow. It struck the target as in melee, from any distance. The client's do 104 draws the arrows; it was not ported. Whether Mirrored Blades' row allows a bow was not checked (no tables in the session). Arrows on the special path type D2R aims for separately (17) are left out.
- **0813, The Warlock's demons as one pool.** Pet types with the same `pool` in pettype.txt share one limit, the highest of theirs, and all their pets count to it, as D2R's do (Debug 91923 `0x140D78D60`, `0x140D79090`): a new pet sends away the oldest of its own type, then the other types' (`0x140D79DD0`). Death Mark, Blood Boil, Engorge, Consume and Blood Oath take every pet of their type's pool, their own type first, on the server and the client; so do the client's check that a skill has its demon and Consume's end (`0x140D78980`). The engine did not read `pool`: each type had a limit of its own, those skills took the one type, and Consume's client start went by `group`, the column beside it. `group` still works as 1.14d's. The table tool now carries the column. **The mod's tables must be made again with `tools/resurrected_tables.py` for this to do anything.** Which types D2R's 3.4 table puts in a pool was not checked (no tables in the session). Left out: D2R keeps pets it restores with a loaded game past a limit of 0.

- **0814, The powers Bind Demon gives.** A demon Bind Demon takes gets the monster modifiers the skill's calc2 to calc5 name, as D2R's does (Debug 91923 `0x140DE3EE0`): in 3.4's row extra strong from level 5, extra fast from 10, spectral hit from 15 and an aura from 20. One it already has is not given again. A plain monster gets a name seed first, which picks its aura. 3.4's function has not been compared, only its row.
- **0815, Abyss's pull.** Abyss's first pulse moves the units it hits to its centre, as D2R's does: its row's result flag 0x40 is the knockback mode with the missile's spot as the place to go (Debug 91923 `0x140C1F9A0`, `0x140C459A0`). A monster with no knockback mode takes hit recovery instead, and so does a player with Cannot Be Knocked Back. The engine's notes said there was no pull; they were wrong, and are corrected. The flag does nothing for any other hit, as in 1.14d. D2R's shorter time between a player's hit reactions is not ported. 3.4's functions have not been compared, only its rows.
- **0816, Miasma Chains' link.** The miasma a chain leaves runs to the spot the Warlock stood at when the chain hit, not to wherever he is now; it hits the units standing on that line, by their size and the link's (3.4's row: 2, then 3 from Enhanced Entropy 10), where it hit all within the cloud's radius of 2 to 4. A linked missile (the chains, their cloud, Bind Demon's channel) goes when its link breaks: an owner gone or in town, ends more than 40 subtiles apart, or, for the Miasma ones, a wall between them, looked for every 5 frames. As D2R's (Debug 91923 `0x140C449A0`, `0x140C46430`, `0x140C31390`, `0x1409EF0A0`). The client isn't told when the server ends a link, so its picture can outlast it. 3.4's functions have not been compared, only its rows.
- **0817, A bound demon's side.** A demon Bind Demon takes changes sides, as D2R's does (Debug 91923 `0x140DE3EE0`): the Warlock is its owner, it has the players' alignment, gives no experience or treasure, drops its target, takes his Summon Resist, and thinks again 15 frames later. Before this it was put in the pet list but had no owner and stayed a monster of the hostile side. It keeps its own monster's AI, run inside D2R's for a bound demon (`0x140EFEA20`): past 28 subtiles it goes to him, warping past 50, and with no enemy within 32 it follows him. D2R's think step reads a kind for this AI from a table that has not been read; it is taken to be 0 (it runs with no target too). In a special state (terror) D2R's does nothing, where this runs the state's own AI. 3.4's functions have not been compared.
- **0818, How far the demons see a melee target.** A Warlock's demon takes a melee target farther than the level's MonSpcWalk only when it has a clear way to walk to it, not just a clear line, as D2R's (Debug 91923 `0x140F027A0`) and as 1.14d's own monsters do. 3.4's function has not been compared.
- **0819, A bound demon and the quests.** As it is bound, a monster is counted among its level's killed, the quests hear of it as a kill by the Warlock, and it stops being any quest's monster, as D2R's (Debug 91923 `0x140DE0780`). Its real death counts for neither, as a pet's doesn't, so a quest that wants every monster of a place dead (Den of Evil) could have been left unfinished. D2R also sets two marks on the demon (its unit flag 0x800 and its summoner flag 8) which are not set here. 3.4's function has not been compared.
- **0820, A bound demon between games.** A Warlock's bound demon is saved with him and comes back when he next enters a game, as D2R's does (Debug 91923 `0x140DCB020`, `0x140DCB610`, `0x140DD10B0`, `0x140DD0990`): the same monster with its name, rank, modifiers and stats, its life full. It is kept in a file of its own beside the save, `<name>.bound-demon.state`, so the .d2s stays 1.14d's; in a TCP/IP or open game it travels behind the save as the mods' state does (0531). A demon that has died, or whose master no longer has Bind Demon, does not come back. D2R keeps only the stats itemstatcost marks for saving and builds the rest anew; this keeps all of the demon's own stats. 3.4's save format has not been compared, and this is not D2R's own save section.
- **0821, What a bound demon raises.** What a bound Fallen Shaman, Fetish Shaman or Vile Mother raises or spawns belongs to the demon and fights on the Warlock's side, as D2R's does (Debug 91923 `0x140DE0A60`, `0x140E5F9A0`, `0x140E5E130`): no experience or treasure, Bind Demon's `auratargetstate`, counted among its level's killed; it follows the demon, goes with it to another place, and dies when the demon does. The demon raises none while it has its number living (`numunderlings`, 5 or 7; without it, half of PartyMin and PartyMax). A bound Vile Mother spawns at all, and a bound Putrid Defiler impregnates nobody. This replaces 0242's own logic, which made them the player's pets: it looked for the owner where Bind Demon doesn't store him, so it never ran. A shaman raised by a bound shaman is not itself bound and raises for the monsters, as Debug's code reads. 3.4's functions have not been compared.

- **0822, A bound boss's death.** A bound demon that is a quest's boss (Blood Raven, Andariel, Izual and the like) dies without the quest's death effects, as D2R's does (Debug 91923 `0x140CB20B0`). 3.4's function has not been compared.
- **0823, Bind Demon's roll.** Bind Demon rolls for a monster on every 12th tick of its channel, at the whole chance, against the caster's own seed, taken at the chance or under it (Debug 91923 `0x140DE3D30`; 3.4's monpet.txt calc1), where the engine rolled a twelfth of the chance on every tick. So a channel held for less than 12 ticks binds nothing. And the missing life adds a fifth of its percent for a unique or a minion, as for any monster, not a twentieth: monpet's calc4 writes `elte==1+elte==4`, which the formula compiler reads as `(elte==(1+elte))==4`, never true (3.4's compiled formula was decoded and has it so). A champion's tenth and the 22 superuniques' own numbers stay. A cast that can't be held keeps the old roll. 3.4's own function has not been compared.
- **0824, A bound demon's name and powers on screen.** When a demon is bound, the clients near are told its new name, rank and modifiers, as D2R's are (Debug 91923 `0x140DE0780`, `0x140E9EAB0`, `0x1404F8A20`, `0x140691E80`). Before, a client that already saw the monster kept its old name and showed none of the powers Bind Demon gave it until it came into view again. D2R's longer packet is sent as two of 1.14d's 0x57 of the same size, of kinds 1.14d's client passes by. The demon's color isn't changed on screen. 3.4's functions have not been compared.
- **0825, Bind Demon's channel on its target.** Bind Demon's channel is made at the demon, as 3.4 makes it (`0x1403B7810`), where the engine made it at the Warlock. On screen it and Miasma Chains' cloud now keep to the monster they are on: since 0255 the client looked the monster up among the units it makes itself, not those the server sends, so it never found one, and they stayed where they were made (the channel on the Warlock). The line between the Warlock and the demon needs an `IblisBeam` cell on the missile's row, which this doesn't add.
- **0826, The Warlock's chains end on screen.** The clients are told when the server ends a missile that keeps to a unit (Bind Demon's channel, Miasma Chains' cloud), as when a link breaks. D2R's clients know the server's missiles by their ids; 1.14d's make copies of their own, which went on until their time was up, so the channel stayed on the demon up to four seconds after it was let go. Bind Demon's channel also lasts on the client as long as its owner channels. The message is 1.14d's own missile packet (0x73) with 0xFFFF frames. The Miasma Chains missiles themselves (client do 76) still run out on their own, and a missile whose monster is already gone isn't told of. This is the engine's own message, not D2R's.
- **0827, A state overlay's pair.** `IblisPair` (0271: a second overlay started with the first, so that an effect can have one half behind the unit and one over it) now works for a state's overlays, not only for a skill's cast overlay: a looping one's pair loops with it and ends with it, and the pair of a state's cast overlay plays once. The Warlock's rebuilt effects for Consume, Death Mark, his demons and the hex enchants are made in such halves.
- **0828, Miasma Chains that break in flight.** A flying chain whose link breaks (its caster too far away, a wall between, or in town) is taken off the screen, where the client went on flying its copy until it ran out. Such a chain keeps to no unit, so the client takes the copy nearest to where the server's was, at most 6 subtiles off and with about the same time left. A chain that hits or runs out isn't told of: the client ends that one by itself.
- **0829, A bound demon's aura.** D2R 3.4 sets an aura-enchanted demon's aura again as the last step of binding it (`0x1404527B0`; 3.1.1 doesn't), after a demon above its master's level has come down to it. The engine had the aura at the demon's old level. A demon that comes back with its master gets its aura by the level it was kept with; that part is the engine's own choice, as 3.4's source for it isn't known. The rest of 3.4's binding (the test, the roll, the takeover, the powers, the regeneration), as far as its reconstructed source goes, does what the engine does.
