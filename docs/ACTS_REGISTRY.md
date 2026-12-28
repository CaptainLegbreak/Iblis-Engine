# Acts as a registry (design)

**Status: a mod can add an act** (engine/patches/0700, 2026-12-26; docs/MODDING.md, "Acts"). The table of 0400 to 0402, which nothing
but a count was read from, is gone. What replaced it is simpler than the design below:

- The game's record has eight act slots in place of five (`D2_ACT_SLOTS`, Include/D2GameStrc.h, 64-bit builds). The loops over the acts
  go through all eight, and an empty slot is passed over as before.
- A mod's act is numbered from 5 (the sixth). Its levels and town come from the manifest (`IBLIS_ModActOfLevel`,
  `IBLIS_ModActTown`, engine/platform/Mods.cpp).
- What 1.14d picks by act number (tiles, colours, light, weather, chests) it takes from a stock act, the new one's look
  (`IBLIS_ActLook`, `IBLIS_ActLookOfLevel`, D2Common DRLG/Drlg.cpp). `DRLG_GetActNoFromLevelId` gives the act itself.
- The save keeps 1.14d's form: a mod's act is never written (question 1 below, the lower-risk way).

Still open from this design: waypoints, quest pages, and a level chain or generator of the act's own.
The rest of this page is the design as written on 2026-12-14.

## What it enables

A mod that adds a whole area outside the stock five acts:

- **Iblis: Unearthed** — a restored, enlarged Act IV (its own two-part layout, nine waypoints, six quests).
- **The Darkening** — Diablo I's world reached from the Tristram ruins.
- **Uber Iblis: Adventure Mode** — one open-world "act" of ~255 cells, the registry's biggest user.

An area reached only by a portal (a side dungeon) needs none of this — it already works. The registry is for an area
that *is* an act, or sits in an act's level chain.

## What assumes exactly five acts today

From `Source/` (synced from Codex) and catalogued in [docs/LIMITS_AUDIT.md](LIMITS_AUDIT.md) / [docs/LIMITS_SITES.md](LIMITS_SITES.md).
The count itself is cheap; the structures sized and branched around it are the work. **144 hits in 53 functions**
(92 in D2Game, 39 in D2Common) outside the maze tables.

| Site | What it is |
|---|---|
| `D2Game/D2Game.h:631` `#define NUM_ACTS 5` | the count; loops in `Game.cpp` (1317, 1689), `Level.cpp` (187), the assert in `Clients.cpp:945` |
| `gnTownLevelIdsByAct[5]`, `gnFirstLevelIdByAct[6]` (per LIMITS_AUDIT) | the town level of each act and the first level id of each act (6 = five acts + a sentinel) |
| `gnStartingActTargetLevels[5] = { 1, 15, 20, 26, 32 }` (`Unknown_00570420.cpp:162`) | where a new character starts per act |
| per-act environment | light and day/night cycle branch on Act III/IV/V **by act number** (LIMITS_AUDIT §"Acts and how levels connect") |
| **save header** `PlrSave.cpp:1570` `if(nAct>=5 || nDifficulty>=3) return 9;` and `PlrSave2.cpp:1090` `if (nAct >= 5)` | the save refuses any act ≥ 5 |
| quests | per-act, C++ end to end: `sgQuestInit[37]`, client `gaQuestTable[41]`, 34 files in `D2Game/Quests` |
| level links | `Maze.cpp` 52 tables (previous / next / waypoint / special rooms per dungeon); `OutPlace.cpp` 6 tables laying an act's outdoor areas side by side |

### The real ceilings, separate from the count

Raising the act count does **not** by itself make room for a big world. Two widths cap content and must move for
Adventure Mode (the uber design flags both):

- **Level id width.** Adventure Mode adds several hundred levels (255 cells plus dungeons and Delves) to the ~138 the
  level table has today. Any save field or network message that stores a level id in **one byte** (cap 255) has to
  widen. This is the gating ceiling and is its own work item, independent of the act count. Done to 511 levels in
  engine/patches/0724-more-levels.patch: no save field holds a level id; what did in one byte was levels.txt's `Id`, a
  portal's destination, and the messages 0x07, 0x08 and 0x60.
- **Waypoint storage.** Waypoints are a flat flag set per difficulty, not a per-act array — the save carries
  `D2WaypointSaveFlagStrc waypoints[3]` (3 = difficulties; `PlrSave2.cpp:159`) and the live data is
  `pWaypointData[nDifficulty]` (`PlrMsg.cpp:515`, `ObjMode.cpp:684`). More acts means more waypoints, so the flag
  width grows.

## The registry

Replace the compile-time five with a runtime, append-only table, **seeded to exactly the stock five acts** from the
data that is hard-coded today:

```
struct ActDef {
    int   nTownLevelId;        // was gnTownLevelIdsByAct[act]
    int   nFirstLevelId;       // was gnFirstLevelIdByAct[act]
    int   nStartTargetLevel;   // was gnStartingActTargetLevels[act]
    int   nEnvironment;        // light / day-cycle profile, chosen by data not by act number
    int   nGenerator;          // how the act's levels are built (stock chains, or a new world generator)
    // level chain / links come from the existing Maze/OutPlace tables for the stock acts,
    // and from a mod-supplied table for a mod act
};
```

- A small fixed-capacity array (no STL — the game sources forbid it; a fixed `ActDef acts[NUM_ACTS_MAX]` with a live
  count), seeded in init with the five stock acts' current values so every read returns what the hard-coded tables
  return today.
- The `NUM_ACTS` loops and the per-act table reads become registry lookups. The per-act environment stops branching
  on act number and reads `acts[n].nEnvironment`, seeded so Acts III/IV/V keep their current profile.
- `NUM_ACTS_MAX` sets the new ceiling; the save/network act field widens to hold it (see Save below).

## How Adventure Mode plugs in

One appended `ActDef` whose `nGenerator` is the world-grid generator (reads the layout table, stitches edges, hands
each cell to the stock outdoor generator — a separate feature) and whose level chain is the ~255-cell table. It is
entered by a game-creation option, so it never exists in a default (stock) game. Its levels need the widened level id.

## Replay safety and defaults

The engine's contract is that with every option at its default the game plays as 1.14d and the replay cases stay
identical ([docs/X64_REPLAY.md](X64_REPLAY.md)). This design keeps that:

- **Default build = exactly the stock five acts, same order, same seeded data.** Every act-indexed read returns the
  same value it does today, so map generation, saves and the replays are unchanged. The registry is behaviour-neutral
  until a mod appends to it.
- **A new act only exists when a mod adds one** — that is a non-default option, so it gets its own row in
  [docs/DIFFERENCES.md](DIFFERENCES.md) and its own test, like every addition.
- **Stock saves are untouched.** Per the uber design, Adventure Mode keeps its discovered cells, waypoints and quest
  progress in its own per-character, per-difficulty data "without changing the campaign's save data"; the stock
  `.d2s` format and the `nAct >= 5` refusal stay as they are for unmodded characters. How a >5-act or Adventure save
  is framed is an open question below.

## Implementation plan (engine patches, later)

Sequenced so each step is build-checkable and replay-neutral until the last. Patch numbers come from a session's own
block (CLAUDE.md); a session takes the lowest free number in its block when it writes these.

1. **Registry scaffold, seeded to five** — introduce `ActDef acts[]` + live count, filled in init from the current
   per-act tables; nothing reads it yet. Behaviour-neutral. Check: builds (Linux), replays identical.
2. **Route reads through it** — the `NUM_ACTS` loops, the per-act tables and the environment branch read the registry.
   Still five acts, same data. Check: replays identical.
3. **Widen the ceilings** — level id width and the act field in save/network; waypoint flag width. Default data
   unchanged. Check: stock saves load/save byte-identical; replays identical.
4. **Mod hook** — the mod pipeline (E5 native mods) can append an `ActDef` with its generator and level chain. First
   consumer is a test act, then Unearthed's Act IV / Adventure Mode. Check: a test mod adds a sixth act and the game
   loads into it (the uber design's Phase-0 exit check); with no mod, replays identical.

Each step is one PR with a "What was checked" section. Steps 1–3 are replay-testable against stock 1.14d; step 4's new
act is tested as its own DIFFERENCES.md case, not against stock.

## Open questions for the owner

1. **Save framing for a mod act.** Keep the stock `.d2s` and `nAct >= 5` refusal exactly as they are and hold
   Adventure/new-act progress in a separate side file (the uber design leans this way), or widen the stock act field?
   The side-file route keeps stock saves untouched and is lower-risk.
2. **Is Adventure Mode a real act or a pseudo-act?** A real appended `ActDef` (shares waypoint/quest/town machinery)
   vs. a special mode that borrows Act 1's slot. Real act is cleaner for waypoints and the world map; pseudo-act
   avoids widening the act field.
3. **Waypoint widening.** Grow the existing flat flag set, or give a mod act its own waypoint block?
4. **`NUM_ACTS_MAX`.** The new ceiling — large enough for every planned new-act mod at once (Unearthed Act IV +
   Darkening + Adventure), or per-load-order?

## References

- [docs/LIMITS_AUDIT.md](LIMITS_AUDIT.md) — the limits catalogue; §"Acts and how levels connect" and the new-act row.
- [docs/LIMITS_SITES.md](LIMITS_SITES.md) — the `NUM_ACTS` site table.
- [docs/ROADMAP.md](ROADMAP.md) — the act-registry plan and the E5 native-mod milestone.
- [docs/MODDING.md](MODDING.md) — how mods layer data and native code.
- Uber Iblis: Adventure Mode design (Uber-Iblis repo, `docs/adventure-mode.md`) — §"Engine work in Iblis Engine".
