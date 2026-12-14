# D2R accuracy audit (2026-12-08)

Checked: every feature the engine and the Iblis: Resurrected mod say they take from D2R (docs/DIFFERENCES.md, docs/WARLOCK_PORT.md,
docs/RESURRECTED.md). Each feature was compared with D2R build 93847's code (the D2RLoader image, disassembled) and D2R 3.4's tables
(the baseline the owner set in docs/RESURRECTED.md).

The audit was asked for by the owner. Claude made it.

A later audit compares the Warlock's functions with D2R 3.4's own code (build 95032, the retail image Iblis 2R
reconstructs): docs/WARLOCK_AUDIT_34.md (2026-12-14).

## How it was checked

- **Function coverage.** Every function number in D2R's skills.txt and missiles.txt (server and client start, do, hit and damage) was
  checked against the engine. A number counts as covered when the engine's tables have it, from 1.14d or from a port.
  The numbers no table has are listed under "Differs" and "Not ported". D2R's tables in its image were found by matching
  entries with known functions:
  - skill server start at `0x14238E710`;
  - skill server do at `0x14238EA00`;
  - missile server do at `0x142390E80`;
  - missile server hit at `0x142391030`.
- **Columns.** Every D2R-only column of the tables the mod writes was listed, along with the rows that use it.
- **Rows.** Every 1.14d row was compared field by field with D2R's row of the same key. Changes the mod doesn't carry are
  listed under "Planned".
- **Code.** Where a doc row said something was not traced, or the port was the newest, D2R's function was read and compared
  with the engine's code.

Not checked: features were not re-run in game for this audit, apart from the property groups (PR #338). D2R's
`desecratedzones.json` was not on the machines this audit could reach.

## Confirmed against D2R's code in this audit

| Feature | D2R | Result |
|---|---|---|
| Item casts keeping a skill's form (`ItemUseRestrict`) | The loader field list gives bit 33 of the flags at +0x24. The item-effect caster `0x140589930` tests byte +0x28 & 2 right after the ItemEffect check and calls `0x14033F6A0`. | Same place and same test as the engine. The restrict modes also match: 0 means not in a restricting state; 1 always passes; 2 means a restricting state plus one of State1-3. The doc row said "not traced"; it is now corrected. |
| Property groups | Expansion `0x1403D4DB0`, list builder `0x1403D2FD0`, modes `0x1403D1630` and `0x1403D18F0`. | Same rules as the engine: weights are at least 1; entries with no property are skipped; mode 0 gives every entry; modes 1 and 2 pick by cumulative weight, and mode 1 removes each pick. The parameter is rolled only when ParMin ≠ ParMax. One edge differs: D2R takes at least one pick when the slot's min equals its max, while the engine would give none for min = max = 0. No D2R row has a min and max of 0 on a group slot; the affixes use 0-1 and everything else 1-1. |
| Goatman Frenzy's server start 67 | `0x140569C30`: zeroes the used skill's +0x24 and returns 1. | The engine has no function 67. A missing start returns 1 there, so the skill is cast, but the counter isn't zeroed (see "Differs"). |
| Blood Oath's server start 66 | `0x14042FA90`: registers the skill's aura events. | The engine calls event 35 straight from the damage code instead. That is the same effect by another route; it has not been checked in a game. |

## Differs from D2R: features marked ported that lack part of D2R's code or data

Severity: **gameplay** changes what happens; **visual** changes only what is drawn.

1. **The Warlock's demons lack most of their passive bonuses (gameplay).** D2R's skills.txt gives the summons stats in
   `passivestat6`-`passivestat12`:
   - Summon Goatman: pierce damage immunity, damage resist, normal damage, crushing blow.
   - Summon Tainted and Summon Defiler: damage resist from Blood Oath, pierce fire or damage immunity.
   - Bind Demon: summon resist, pierce damage immunity, damage resist, normal damage.

   1.14d reads five passive stats, so the mod drops these columns, and the demons are weaker than D2R's. Several 1.14d
   skills gained bonuses in the same columns too, such as Valkyrie, Iron Golem, Revive and Shadow Warrior (R3).
   **Carried (engine/patches/0159, 2026-12-09).** The mod keeps passivestat6-14 and passivecalc6-14 as engine columns,
   and every engine reader of the passive stats reads 14, as D2R's do: the player's passive setup (`0x140337890`),
   the pet setter (`0x14055EF80`), the mastery lookup (`0x14033D7C0`), the druid's and Cloak of Shadows' lists, the
   client's description, and skillcalc's pst6-ps14. The 1.14d skills' new values still wait for R3, as their rows are
   1.14d's. D2R also changed the shadows' stats (`0x14056D770`, called with the owner): each aura and passive stat
   takes its own formula, evaluated for the owner, from skill level 1, where 1.14d gives every stat the second formula,
   evaluated for the shadow, from level 2. The engine does this in D2R's mode (`IBLIS_ModRotw`) only.
2. **Warlock skills can be cast without what D2R requires (gameplay).**
   - `requiresweapon` is dropped: Hex Bane, Siphon and Purge, Echoing Strike, Blade Warp, Cleave and Mirrored Blades.
     **Carried (engine/patches/0153, 2026-12-08).** It is bit 45 of D2R's skill flags. D2Common's weapon-type check
     (`0x14033F2C6`) wants an item of type 45 (weapon) in one hand.
   - `requirespettype` is dropped: Death Mark, Engorge, Blood Boil and Consume, which need a demon. **Carried
     (engine/patches/0153).** It is bit 44. Only D2R's client tests it (`0x14021B170`, after the use state): a player
     with no pet of the skill's pettype gets use state 9, voiced with the class's "can't use this yet" (engine/patches/0155).
   - `passivereqweaponcount` is dropped: Levitate and the Hexes. **Carried (engine/patches/0157, 2026-12-09).** D2R
     packs the count beside passiveitype into each passive stat's layer, `(count << 14) | itype` (`0x140337BE4`). Only
     two readers unpack it: the melee mastery reader (`0x14033D4F0`) and the path-velocity reader (`0x140347FE0`).
     Count 1 means one weapon (not dual wielding), and count 2 means two equippable melee weapons in hand
     (`0x1403487C0`). The engine packs the layer the same way, and its mastery reader unpacks it, so Levitate's
     mastery bonuses stop when two weapons are in hand. The Hexes' passive stats (magicmindam, item_tohit_percent and
     others) aren't read by layer anywhere in D2R, so their bonuses do nothing there; they stay inert here too
     (decided 2026-12-09, Claude, the owner agreeing). Not ported: Sigil Death's killed event, which also checks the
     count (`0x14034C5E0`), and the velocity reader, as no RotW skill gives a velocity passive.
   - `periodicClearAura` is dropped: Consume. **Carried (engine/patches/0163, 2026-12-09).** It is bit 46 of D2R's skill flags (its
     table loader's field list; byte 0x29 & 0x40). The earlier note that named `0x140583C44` read bit 29, ItemTgtDo.
     Its only reader is D2R's periodic skill callback (`0x140437460`, through `0x140432450`): where a periodic skill's
     runs stop, a skill with the flag also has its aura state and the state's stats taken off. The engine does the same,
     so Consume's bonus ends when its runs stop, not when its time runs out.
3. **Sigil Death misses its fourth aura event (gameplay).** D2R gives it `auraevent4` = install with function 34, and
   1.14d has three aura event slots. The other three events (damaged in melee, damaged by missile, killed) are carried.
   **Carried (engine/patches/0160, 2026-12-09).** The mod keeps `auraevent4` and `auraeventfunc4` as engine columns.
   D2R's event registration (`0x140438230`) doesn't keep an install (event 14, a row D2R added to events.txt): it runs
   the function at once, with no damage and the caster as the source. The engine does the same when a curse is put on
   a unit, so Sigil Death's mark kills a monster already at or below its threshold as the mark lands.
4. **Echoing Strike's hit is plain (gameplay).** Its missile's server hit 34 (`0x140460180`) has no engine function.
   D2R's hit does its own damage roll, a hireling stat, an event, and a per-game "hit already" record that lasts the
   missile's remaining frames. Its damage function 16 is a D2RLoader slot that is not in the image. The engine flies it
   as a plain missile with 1.14d's NextHit and NextDelay. The port doc's function table did not list hit 34.
   **Carried in part (engine/patches/0165, 2026-12-09).** What hit 34 adds that changes play is its event: after the
   damage, the first hit of each missile that lands raises event 15, "hextrigger", on the owner, with the unit hit.
   The Hexes register that event, so Echoing Strike hexes what it hits. The row's HitFlags (0x80) and ResultFlags go
   into the damage as D2R's hit adds them, so 1.14d's domissiledamage event no longer fires for it. The damage roll,
   the damagetargetac stat and the hit record stay the engine's generic ones, which do the same; damage function 16
   is still not in the image.
5. **The Colossal Ancients' throwing axe doesn't burst (gameplay).** Its server hit 60 (`0x1404607F0`) calls D2R's
   sub-missile helper `0x140463540` with 6 and sets result bit 2. The row's `HitSubMissile1` is `chargedbolt` with
   sHitPar1 5. The engine has no hit 60, so the axe hits without the bolts. **Fixed (engine/patches/0152, 2026-12-08).**
   The port doc lists this function as verified
   in the decompilation, but it was never put in the engine's table.
6. **Bind Demon's channel doesn't follow its target (gameplay, small).** Its missile's server do 4 (`0x140455750`) is
   empty in 1.14d and not ported. In D2R the missile tracks the bound unit: it ends when the unit dies or is in town,
   links like Miasma Chains (`0x140466A40`, `0x140466B40`), and is stopped with `PATH_SetVelocity`. The engine flies it
   plain.
   **Looked into (2026-12-09).** The engine never creates the channel at all, so it doesn't fly plain either. In D2R
   the caster's server start 64 makes it, and that slot (`0x14238E910`) is one D2RLoader replaced with its own code
   (`ServerSkillStartBindDemon`). D2R's start is not in the image, and server do 158 makes no missile. A port of do 4
   alone would never run. It was written and checked with `-testuse 382` on a Fallen: no channel appeared, so it was
   set aside. The D2RLoader rebuild's decompilation of D2RCore has that start: a channel state on the caster (stats
   350, 363, 84, 353 and 354), the channel missile, and its renewal each cast. Whether to port from that third-party
   source is the owner's call.
   **Carried (engine/patches/0170, 2026-12-09).** The owner matched the start's pieces against the image (Herald mask
   0x600, `0x14034C730`, D2RCore's MonPet helpers, the client voice line). The engine's start 64 (1.14d's
   `SKILLS_HasTarget`, MonFrenzy's) now takes a Bind Demon start for a skill with server do 158: D2R's target test,
   then the channel state 216 with its skill, tick count and target, renewed for 7 frames on the same target, and the
   skill's srvmissilea (the channel maker) toward the target. Missile server do 4 keeps the channel on the bound
   unit. Left out: the caster's sequence rewind to frame 8 on each renewal, the maker's longer life (the channel
   follows the state instead), monpet calc2's level-20 rows, and the client start 61.
7. **Goatman Frenzy's start 67 is missing (gameplay, small).** See above. **Nothing to port (2026-12-09, Claude).**
   Start 67 zeroes the used skill's +0x24 and +0x28 (one 8-byte store). Only D2R's own server do 9 (`0x140567E80`)
   reads them: it counts Frenzy's hits in +0x28 and keeps a target at +0x24. The engine runs 1.14d's do 9, which
   counts by the sequence frame and never reads those fields, so a start 67 would change nothing. If D2R's do 9 is
   ported, start 67 goes with it.
8. **The demon summons use 1.14d's Golem do 56 (gameplay, unmeasured).** D2R's do 56 (`0x14055C080`) is much larger.
   It checks a skills.txt field at +0x110, has a corpse path, summons through a parameter block (`0x1404350E0`) and
   unlinks a unit. docs/WARLOCK_PORT.md counts these three summons as "no new code", but a skill can keep its function
   number while D2R changed the function behind it. This audit did not trace what that changes for the demons.
   **Traced (2026-12-09, Claude): nothing to port for the demons.** D2R's do 56 does what 1.14d's does: the summon
   from skills.txt `summon` (+0x110), `pettype` (+0x112, 0 when out of range), `summode` (+0x113, 1 from 16), and
   `petmax` (+0x114) through the summon block (`0x1404350E0`). The stats are set by `0x14055B040`, which is 1.14d's
   `SKILLS_SetGolemStats`: base stats (`0x14055FB50`), the passive stats (`0x14055EF80`, 14 since engine/patches/0159)
   and the summon resistance (`0x14055EC60`, the same four resist stats from `passive_summon_resist`). The pet is then
   sent to the client and given the summon AI. The added part is a corpse path, for a skill with both TargetableOnly
   (bit 20) and TargetCorpse (bit 24): the target must be a usable monster corpse, the pet is placed on it, and the
   corpse is removed. No D2R row with do 56 has either flag (Clay, Blood and Fire Golem, and the three demons), so the
   path never runs.
9. **Sunder charms don't come from where D2R 3.4 drops them (gameplay).** The mod gives the six `cm3` uniques (Cold
   Rupture … Black Cleft) as charms that drop like any unique. In D2R 3.4's tables those rows are
   `firstLadderSeason`/`lastLadderSeason` 2, so outside that season they don't drop. 3.4's Sunder charms drop as
   "PreCrafted" charms from the Herald treasure class "Sunder Charms". They are then crafted in the cube into the
   "Crafted" charms, whose affixes are property groups (`Gelid-Affix1` …). The two doc rows also disagreed:
   - "Terror Zone treasure" said the charms drop only from Heralds;
   - "Sunder charms" said they drop like any other unique.

   Both rows now say what the mod does.
10. **Terror Zones read the "expansion" block, not "rotw" (to settle).** The engine reads `desecratedzones.json`'s
    `expansion` block and ignores `rotw`. Its note calls `rotw` "for its new campaign", and it says Heralds are only
    there. The owner's ruling is "Warlock-mode tables only" (docs/RESURRECTED.md). If `rotw` is Warlock mode, the
    engine should take that block's bounds and boosts, and its Herald tiers would bring Heralds (and with them the
    Sunder charms' drop) into scope. The file wasn't reachable for this audit, so this needs the owner's D2R file to
    settle.
    **Settled (owner, 2026-12-08): with the mod on, everything is Reign of the Warlock.** The file (from the owner's
    D2R) has both blocks. Their level bounds and boosts are the same, but only `rotw` Hell has Herald tiers (5, with
    their health, damage, minions and unique-mod counts), an always-unique-mod pool (unique mods 5, 6, 7, 9, 17, 18,
    25, 27, 28) and a chance boost for unique mod 30. The engine now reads `rotw` when the mod's manifest says
    `"d2rMode": "rotw"`. The Heralds, the unique-mod pool and the boosts are new systems, still to port.
11. **Client-side functions not ported (visual).** These are missing:
    - client start 54-61 (Consume 56, Mirrored Blades 57, Cleave and Goatman Cleave 59, Eldritch Blast 60, Bind Demon 61);
    - client do 98 (Sigil Death Explosion), 103 (Cleave), 104 (Echoing Strike, Blade Warp, Mirrored Blades) and 106 (Bind Demon);
    - missile client do 74-77 and client hit 5 and 65.

    The doc marks several of these "verified" or "not needed". They change animation and drawing, not results.
    **Client start 56 (Consume) carried (engine/patches/0167, 2026-12-09).** D2R's `0x1402B67E0` with its pet test
    `0x14013AC90`: the client starts the cast only when the target is one of the caster's pets of the skill's pet
    type, or of a pet type in the same nonzero group. With no pet type, any roster pet will do. Otherwise the cast
    doesn't start, as the server's start 69 would refuse it anyway.

## Reign of the Warlock mode in D2R's code (2026-12-08)

The owner's ruling is that, with the Resurrected mod on, everything plays as Reign of the Warlock. So this section lists
every place D2R treats a Reign of the Warlock game differently. D2R keeps the game's version in byte +0x106 of its game:
1 is the base game, 2 is Lord of Destruction, 3 is Reign of the Warlock. `0x1404040B0` tests for 3.

The list below came from three searches of the server code:
- the version byte compared with a constant (7 sites with 3, 1 with 2, 107 with 1);
- the version loaded into a register and compared;
- every caller of `0x1404040B0`.

| Where | What Reign of the Warlock changes | State |
|---|---|---|
| Tables (`0x140300A90`, the folder list beside `data\global\excel`) | Versions 1 and 2 load their tables from `data\global\excel\base\`, version 3 from `data\global\excel\`. | The mod's tables are the `excel` folder's, the one with the Warlock's rows. |
| Terror Zones (`0x14035E370`) | Version 2 reads `desecratedzones.json`'s `expansion` block, version 3 its `rotw` block. | Done (PR #340). Heralds, the unique-mod pool and boosts are still to port. |
| Damage (`0x14044DF10`, two calls) | The physical and magic damage entries get pierce stats 366 and 358. | Done (engine/patches/0136). |
| Bookshelves (operate function 26, `0x14058FF50`) | In Nightmare and Hell, a 1 in 10 roll (`0x140153B00`, 10) drops a Warlock book base in place of the tome or scroll: in Nightmare one of the ten normal and exceptional books (`wa1`-`waa`, Old Book to Possessed Grimoire), in Hell one of the five elite ones (`wab`-`waf`, Forgotten Volume to Blasphemous Grimoire). | Done (engine/patches/0138). |
| Staff mods (`0x14058AF50`, ItemsMagic.cpp, two calls; the audit first took it for the affix roll) | The class's skills are grouped by reqlevel and each staff-mod skill is drawn from the rolled tier's group, not by skill number. | Done (engine/patches/0141). |
| Heralds (`0x1404986C0`, `0x140498CE0`, `0x140498810`; the game's tokens and tier at +0x1a5c0 and +0x1a5c4) | Only the `rotw` block has Herald tiers. | Traced, with a plan: docs/HERALDS.md. |
| Saves and joining (`0x140421D20`, `0x14052F090`, `0x140484550`) | The item save's version handling, the corpse save, and the join answer. | Not gameplay: the engine keeps 1.14d's save and protocol. |

Not searched yet:
- D2Client's own checks;
- checks made through the character instead of the game (D2R gives Reign of the Warlock characters two more shared
  stash pages, which the mod already asks for).

## Known and documented differences (unchanged)

- Terror Zones: the engine picks the zone order, not D2R's online sequence. ConditionCalc isn't carried.
- Auto gold: reach is the server's pick-up reach, not D2R's range table.
- Bind Demon: D2R rolls every twelfth channel tick; the engine rolls every tick at a twelfth of the chance. monpet.txt's
  demon scaling isn't carried.
- Stop functions aren't carried. D2R adds `srvstopfunc` and `cltstopfunc` 1 to Whirlwind and Talic's Whirlwind;
  1.14d has neither column. This audit didn't trace what they do.

## Planned, not claimed: D2R's changes the mod doesn't carry yet

These belong to steps the plan hasn't reached (docs/RESURRECTED.md R3, R4, R6). They are listed so their size is known.

- **R3, skills:**
  - skills.txt: 341 of 357 of 1.14d's rows differ. 274 of these differ in `leftskill`; about 65 differ in Param/calc
    values.
  - New D2R function numbers on 1.14d skills: Frenzy and MonFrenzy start 67; Impale client start 55; Inferno-type
    client start 54; Holy Bolt's and Fist of the Heavens' damage 15; Corpse Explosion and the vine death client do.
  - `localdelay` on 27 skills and `globaldelay` on the two shape-shifts.
  - missiles.txt: 114 rows differ.
- **R4, mercenaries and monsters:**
  - hireling.txt: every one of 120 rows differs.
  - monstats.txt: 57 rows differ (life and names).
  - levels.txt: 19 rows differ (Hell unique counts, monster density).
  - npc.txt: 6 rows; superuniques: 2 classes; monumod: 3.
  - D2R-only monster and level columns.
- **R6, text and display:** skilldesc (219 rows), itemstatcost's descriptions (214), overlay, sounds.
- **Items:** D2R-only item columns such as `DropConditionCalc`, `UsageConditionCalc`, the Hratli and Anya vendor
  columns, `Transmogrify`, `spawnable` and `disabled`. The mod carries `diablocloneweight` through its own column.

## Doc corrections made with this audit

- docs/DIFFERENCES.md:
  - "Item casts keeping a skill's form": the check is now traced.
  - "D2R's item changes", "D2R's new items" and "Class items past 1.14d's seven": these still listed Eternity,
    Piercerib, Mosaic, Metamorphosis, Wraithstep and Opalvein as left out. Patches 0132, 0133 and 0135 carry them now.
  - "Terror Zone treasure" and "Sunder charms": now agree on where the charms drop.
- docs/WARLOCK_PORT.md: the D2R function table now lists missile server do 4 (binddemonchannel) and server hit 34
  (echoingstrike), and says that hit 60 isn't in the engine.

## Suggested next steps (one PR each)

1. Fill missile server hit 60 (the axe's bolts). It is a small port. Done (engine/patches/0152).
2. Carry the dropped skill columns that change play, as engine columns beside skills.txt the way `ItemUseRestrict` is:
   - `requiresweapon`, `requirespettype` and `passivereqweaponcount`, each with D2R's check traced first (done,
     engine/patches/0153 and 0157);
   - passive stats 6-14 (done, engine/patches/0159);
   - a fourth aura event (done, engine/patches/0160).
3. Port Echoing Strike's hit 34, Bind Demon's channel do 4 and server start 67.
4. Trace D2R's do 56 for the demons.
5. Owner's call: which `desecratedzones.json` block the mod follows (finding 10), and whether Sunder charms should
   follow 3.4 (Heralds and the cube) or keep dropping anywhere.
