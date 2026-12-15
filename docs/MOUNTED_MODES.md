# Mounted player modes (Uber Iblis Adventure Mode)

How the engine draws and runs a player on horseback, using the mounted art already built for all eight classes
(seven real + the Warlock placeholder): one DCC per component layer plus a COF per mode, with three mounted modes

| Mode token | Meaning | Horse (classic action) | Rider |
|---|---|---|---|
| `MN` | mounted idle | stand | class idle on the saddle |
| `MW` | mounted walk | walk | — |
| `MR` | mounted gallop | run | — |

8 directions, 10 frames per direction, weapon class `HTH` only (weapons hidden while riding; the dismount strike
draws them). AnimData rows `<class>MNHTH` / `MWHTH` / `MRHTH` (10 frames, speed 102) ship with the art.

## The invariant

With no player mounted the engine behaves exactly as 1.14d: every change here is inert until a unit is actually
mounted, so the 14 replay cases stay identical (docs/X64_REPLAY.md). Being mounted is the gate — there is no option
to read, the same way `showitems` and `item.requirement` do nothing without the mod data that turns them on.

## Why token-remap, not new player modes

The obvious design — add `PLRMODE_MOUNTEDIDLE/WALK/GALLOP` to `D2C_PlayerModes` — is wrong here. The 20-mode set is
hard-wired in `enum D2C_PlayerModes` (Source/Include/D2PlayerModes.h), `gaPlayerModesAnimModulators[20]`
(Units.cpp), `gadwModeTokens[20]` + `gnModeTokens` (D2Comp.cpp), `gaPlrModeTokens[20]` (GfxUtil.cpp) and a long tail
of `case PLRMODE_*` switches. Growing it from 20 to 23 touches all of that and risks the replays for a cosmetic set
of animations.

Instead the engine keeps `dwAnimMode` as the ordinary `NEUTRAL` / `WALK` / `RUN` while mounted (so movement,
pathing, velocity and net code are unchanged) and **remaps only the animation tokens** at the points where a mode
becomes a sprite/COF/AnimData name: idle/walk/run resolve under `MN`/`MW`/`MR` and weapon class `HTH`. The mounted
art's AnimData rows then drive the mounted timing. Non-movement modes (attack, cast, get-hit, skills, death) are not
remapped; entering one dismounts first (the dismount strike).

Mode-token values (packed little-endian, as `gadwModeTokens` stores them): `MN` = `0x20204E4D`, `MW` = `0x2020574D`,
`MR` = `0x2020524D`; `HTH` weapon class = `gadwWClassTokens[1]` = `0x20687468`.

## Hook points (named, from the current tree)

1. **Gameplay timing** — `DATATBLS_GetAnimDataRecord(pUnit, nClassId, nMode, nUnitType, pInventory)`
   (Units.cpp:361, called from COMPOSIT_SetMode at Units.cpp:1146, sets `pUnit->pAnimData`). When the unit is a
   mounted player and `nMode` is `NEUTRAL`/`WALK`/`RUN`, build the AnimData key under the `MN`/`MW`/`MR` token and
   `HTH`. This is what makes the mounted frame count and speed drive the gait.
2. **Weapon class** — `COMPOSIT_GetWeaponClassCode(pUnit, nUnitType, nClass, nMode, pInventory, pWeaponClassId)`
   (Composit.cpp:106). Mounted → return the `HTH` class, so every layer resolves to the `HTH` art regardless of the
   equipped weapon.
3. **Render tokens** — the composite path builders `D2COMP_BuildCofPath` / the per-layer `pGfxData->dwModeToken =
   gadwModeTokens[nMode]` (D2Comp.cpp) and `pToken->dwModeToken = gaPlrModeTokens[pToken->nMode]` (GfxUtil.cpp:2009).
   Mounted + mode in {NEUTRAL,WALK,RUN} → substitute the `MN`/`MW`/`MR` token.
4. **The horse** — component `S4` (token `LIT`) is listed in the mounted COFs and must be composited for a mounted
   player. For the seven real riders `S4` is the horse; the Warlock placeholder also puts the horse on `S4` and the
   hooded rider on `TR`. No per-class special-casing: the COF decides which layers draw.

All four read a single predicate, `IBLIS_IsPlayerMounted(pUnit)`, and a single token map,
`IBLIS_MountedModeToken(nMode)` (returns the `MN`/`MW`/`MR` token for `NEUTRAL`/`WALK`/`RUN`, else 0). Both live in
`Source/Include/IblisMounted.h`.

## Mounted state

A per-unit flag, cleared by default. Where it lives is settled in the storage patch (0403): either a free
`D2UnitStrc` flag bit or an Iblis side-table keyed by unit id (as the act registry keeps its own table), whichever
keeps `D2UnitStrc` byte-compatible with the replays. `IBLIS_IsPlayerMounted` reads it; until a mount sets it, it is
always false and every hook above is a no-op.

## Movement and actions while mounted

- **Speed:** mounted walk/run velocity is scaled by a mounted factor (tuned in the speed patch); the base `WALK`/`RUN`
  modes and their velocity code are untouched otherwise.
- **Dismount strike:** any mode that is not `NEUTRAL`/`WALK`/`RUN` (attack, cast, throw, kick, block, skills,
  get-hit, death) clears the mounted flag first, so the action plays with the normal on-foot art and the weapon
  drawn. Re-mounting is an explicit action.
- **Mount / dismount trigger:** a mount action (a mount item or skill, or a bound key) toggles the flag when the
  player is in town or idle. Details in the mount/dismount patch.

## Patch sequence (block 0400-0499)

- **0403** — `IblisMounted.h`: the predicate (returns false), the mode-token map, the token constants, and the
  mounted-flag storage. Behaviour-neutral: no live call sites, predicate false.
- **0404** — wire the token remap + forced `HTH` at the four hook points above, all guarded by the predicate (still
  inert, predicate false, so replays unchanged).
- **0405** — ensure component `S4` composites for a mounted player.
- **0406** — mount/dismount: the action that sets and clears the flag, plus mounted movement speed.
- **0407** — the dismount strike: non-movement modes dismount first.

## Test

- Default build, nobody mounted: all 14 replay cases identical to 1.14d (docs/X64_REPLAY.md).
- With a player mounted: idle/walk/gallop draw the `MN`/`MW`/`MR` art for the class, weapon class is `HTH`, the horse
  (`S4`) shows, equipped armor tiers and helms still show on the real riders (the Warlock placeholder shows the hood
  regardless); starting an attack or cast dismounts and the strike plays on foot.
- Added to docs/DIFFERENCES.md once 0406 makes mounting reachable in play.
