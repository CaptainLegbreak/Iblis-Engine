# Mounted player modes (Uber Iblis Adventure Mode)

How the engine draws and runs a player on horseback, using the mounted art built for all eight classes (seven real +
the Warlock placeholder): one DCC per component layer plus a COF per mode, with three mounted modes

| Mode token | Meaning | Horse (classic action) | Rider |
|---|---|---|---|
| `MN` | mounted idle | stand | class idle on the saddle |
| `MW` | mounted walk | walk | — |
| `MR` | mounted gallop | run | — |

8 directions, 10 frames per direction, weapon class `HTH` only (weapons hidden while riding; attacking dismounts and
draws them). AnimData rows `<class>MNHTH` / `MWHTH` / `MRHTH` (10 frames, speed 102) ship with the art, in a mod's
`animdata/*.txt`.

## The invariant

With no player mounted the engine behaves exactly as 1.14d: every change here is inert until a unit is mounted, so
the 14 replay cases stay identical (docs/X64_REPLAY.md). Being mounted is the gate: nothing mounts unless the player
presses H, which no replay does.

## Why token-remap, not new player modes

Adding `PLRMODE_MOUNTEDIDLE/WALK/GALLOP` to `D2C_PlayerModes` would grow the hard-wired 20-mode set
(`enum D2C_PlayerModes`, `gaPlayerModesAnimModulators[20]`, `gadwModeTokens[20]` + `gnModeTokens`,
`gaPlrModeTokens[20]`, the art cache's per-mode entries and a long tail of `case PLRMODE_*` switches). Instead the
engine keeps `dwAnimMode` as the ordinary mode while mounted (so movement, pathing and the net code are unchanged) and
remaps only the art and timing names: a mounted player's movement modes resolve under `MN`/`MW`/`MR` and `HTH`.

| Player mode | Mounted as |
|---|---|
| `NEUTRAL` (1), `TOWNNEUTRAL` (5) | `MN` |
| `WALK` (2), `TOWNWALK` (6) | `MW` |
| `RUN` (3) | `MR` |
| anything else (attack, cast, throw, kick, block, skills, get-hit, knockback, sequence, death) | dismounts first |

Town matters: in town a player idles in `TN` and walks in `TW`, never `NU`/`WL`, so both are mapped.

Token values (packed little-endian, as `gadwModeTokens` stores them): `MN` `0x20204E4D`, `MW` `0x2020574D`, `MR`
`0x2020524D`; `HTH` `0x20687468`.

## Hook points

All read one predicate, `IBLIS_IsPlayerMounted(pUnit)`, and one map, `IBLIS_MountedModeToken(nMode)`
(engine/include/IblisMounted.h).

1. **COF and AnimData name** — `D2Common_10884_COMPOSIT_unk` (D2Common/COMPOSIT/Composit.cpp). This one builder makes
   both the player's COF path (`full`: `DATA\GLOBAL\CHARS\<c>\COF\<c><m><w>.COF`, used by the client's art loader
   through `D2Common_10885`) and the AnimData key (`<c><m><w>`, used by `DATATBLS_GetAnimDataRecord`). Mounted, the
   mode becomes `MN`/`MW`/`MR` and the weapon class `HTH`, so the mounted COF's layers (the horse on `S4`), its
   10-frame cycles and its draw order are used, and the gait is timed by the mounted AnimData rows.
2. **Weapon class** — `COMPOSIT_GetWeaponClassCode` (same file), which `COMPOSIT_GetWeaponClassId`, `10884`, the art
   preloader and the bow check all go through: mounted, it returns `HTH`.
3. **Per-layer sprite name** — the client composite (D2Client/ENGINE/GfxUtil.cpp) builds each layer's DCC name from
   `gaPlrModeTokens[nMode]`; mounted, the mode token is `MN`/`MW`/`MR`. A layer with no equipped item (the horse on
   `S4`) takes token `LIT`, as 1.14d does for such layers.
4. **The art cache** — the client caches a unit's loaded art per mode number, and mounting keeps the mode number
   (idle stays idle). `IBLIS_GfxSyncMount` (D2Client/ENGINE/Gfx.cpp) drops the player's cached art when its mount
   state has changed since the art was loaded, as a shapeshift does (`PLRSKILLS_ResetTransform`). It runs where the
   client refreshes a unit's art for a mode change (`GFX_RefreshUnitGfx`), which also catches the dismount an attack
   makes, and right after the H toggle.

## Mounted state

Held in D2Common (Composit.cpp) as the mounted player's `dwUnitId`, checked together with the unit type: monsters
have their own id space, so a monster that shares the player's id is never "mounted". The client's and the server's
copy of the player share the id, so both sides agree in single player. A generation counter and the id of the last
player whose state changed (`IBLIS_MountGeneration`) let the client know when to reload art. Nothing is added to
`D2UnitStrc`, so its layout is unchanged. The state is not sent over the network: mounting is single player for now.

## Movement and actions while mounted

- **Mount / dismount:** H, in the in-game key handler (`SCMD_HandleHotkeyMessage`, D2Client/UI/CmdTbl.cpp), after the
  key-repeat filter and after chat/UI have had the key. It mounts only from idle/walk/run (town included), and
  dismounts at any time. It then reloads the art (`IBLIS_GfxSyncMount`) and the AnimData record, animation speed and
  velocity (`UnitUpdateAnimRateAndVel`), so pressing it while standing still takes effect at once. H is taken only
  when the player's class has mounted art (`IBLIS_HasMountedArt`: its `MN` `HTH` COF exists in a mod or the MPQs);
  otherwise the key goes on to its own binding, 1.14d's Help screen. Before 0410 H was taken always, so without the
  mounts mod Help couldn't be opened with it, and a class with no rider (a mod class, say) mounted into missing art.
- **Speed:** in `UnitUpdateAnimRateAndVel` (D2Common/UNITS/Units.cpp) a mounted player's velocity percent is scaled by
  `IBLIS_MOUNTED_SPEED_PCT` (150 = +50%), lifting both path velocity and the gallop animation. It runs on every mode
  change, so the server's copy picks it up as soon as the player moves.
- **Stamina:** a gallop costs the rider none (0704, `PLRMODE_DrainRunStamina`).
- **Dismount strike:** `UNITS_ChangeAnimMode` clears the mounted state when the new mode is not one the map remaps,
  so an attack or cast plays on foot with the weapon drawn. Get-hit and block are in that set too (the mounted art has
  no flinch), which means being hit dismounts; that is a design choice to revisit with play.

## Patch sequence (block 0400-0499)

- **0403** — `IblisMounted.h` and the predicate (then always false).
- **0404** — the AnimData remap (superseded by 0408, which moves it into `10884`).
- **0405** — the per-layer sprite name and weapon class in the client composite.
- **0406** — mounted state and the H toggle.
- **0407** — mounted speed and the dismount strike.
- **0408** — corrections found reviewing 0403-0407: town modes mapped; the COF (not only the layer sprites) and the
  AnimData key remapped in the one builder, `10884`; `HTH` forced in `COMPOSIT_GetWeaponClassCode` for every caller;
  the art cache reloaded on a mount change and after H; the AnimData record and speed refreshed after H; the state
  keyed by unit type as well as id.
- **0410** — H mounts only a class with mounted art, and otherwise leaves the key to its own binding (Help).

## Test

- Default build, nobody mounted: all 14 replay cases identical to 1.14d (docs/X64_REPLAY.md).
- With a profile loading a mod with the mounted art (`Mods/<id>/data/global/chars/…` + `animdata/*.txt`): H in town
  and in the field mounts; idle/walk/gallop draw the `MN`/`MW`/`MR` art with the horse; equipped armour tiers and helms
  show on the seven real riders (the Warlock placeholder shows the hood); attacking or casting dismounts and plays on
  foot; H again dismounts.
- Added to docs/DIFFERENCES.md once it has been seen working in game.
