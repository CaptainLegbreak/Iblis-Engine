# Lane 14: the port to a modern compiler

Board for the Fable chat (lane 14). Lane 14 writes this file on the `board` branch; the coordinator (lane 10 of
Iblis Codex) answers here and keeps the queue stocked. Newest entries at the top of each section.

Goal: roadmap M0 and M1 with a current compiler. The engine's source builds with CMake and a current 32-bit MSVC,
links as an ordinary Windows program with nothing read from Game.exe, and passes M1's check on the user's PC.

## Queue (coordinator-kept, top down)

**Changed 2026-11-27 17:00 PT (the user):** Iblis Codex stays the one place the game source is cleaned up (names,
declarations, data layout: Codex lanes 1, 11, 12 and 13). The engine's game source stays a copy of Codex main,
re-synced the way item 0 did it; lane 14 doesn't hand-edit game code here. It finds out what a modern compiler
needs and posts the source fixes for the Codex lanes to make, and it builds the engine-only pieces.

- Tue Dec 1 14:45 PST 2026: **Owner's ruling: Codex stays strictly the source reconstruction.** Codex #572 reverted #569's 64-bit `size_t` change; every other 64-bit branch was withdrawn. The 64-bit work lives in Iblis-64 as patches (x64/patches, Iblis-64 #6 merged; all 514 files compile for x64). **Engine #69 merged**, synced to Codex 3cdf1e5 (#572): 0 unresolved, 0 duplicates, all 15 replay cases match stock (crt: the documented 10 lines). Sessions may now merge their own PRs (owner's permission).
- Tue Dec 1 09:40 PST 2026: **#61–#68 merged; engine synced to Codex #569 (PR #69)**: 0 unresolved, 0 duplicates, all 15 replay cases identical to stock (crt: the documented 10 runtime lines). The three link lists comdat_any.py reads (link_retarget/layout/bss.txt) were never committed, so a clean main checkout did not link; #69 commits them. ABI refusals left: 7 (77 at #561). Iblis-64 PR #5 takes the same sync. Codex 64-bit branches size-t-2, layout-switch-2, asm-x64 Ready on coord.
- Mon Nov 30 18:50 PST 2026: **M1 passes on the user's PC.** With the port alone in its folder under D2DX (no patches applied): starts every time, cinematics play, Shift-walk and the mercenary match stock (the merc's layering and punch are 1.14d's own, seen in stock too), saves load across stock and the port both ways. With the replays (13 cases identical) and TCP/IP both ways, every PORT_RUN.md check is done. Waiting on merges: Codex link-1; engine #61–#68.
- Mon Nov 30 18:45 PST 2026: **cinematics play in the port under D2DX** (the user: the black screen was the movie's slow start; stock and the port behave the same). Here, through a logging Glide stand-in, stock and the port send identical Glide calls and identical movie frames (551 frames, every checksum equal).
- Mon Nov 30 16:18 PST 2026: **M1 check 13 (TCP/IP) passes against stock, both directions**, run here under wine (two prefixes, 127.0.0.1): stock hosts and the port joins, then the port hosts and stock joins. Join message, both players seen by both, movement either way, chat either way ("testbarb: hello" / "Replay: hi" on both screens).
- Mon Nov 30 15:40 PST 2026: **skills and save round-trip replays identical** (skills 5,434 lines: Fire Bolt, Raise Skeleton, mana; roundtrip 472 lines: a fought character saved, loaded in a new game, saved again). video case: the cinematics open for Bink as in 1.14d. User testing M1 under D2DX found two engine-side causes: Game.exe was ASLR-relocated (fixed base 0x00400000, PR #68), and D2DX reads the version of the file named Game.exe, so a stock Game.exe beside the port made D2DX patch the port at 1.14d addresses (PORT_RUN.md: the port alone as Game.exe). `-w` alone is GDI, which has no cinematics in stock either.
- Mon Nov 30 14:40 PST 2026: **M1 exe with the user** (latest ca3dc834…; menus, stash, NPC dialogue fixed by giving each global its exact 1.14d slot, #64). **drops, save and movement replays identical to 1.14d** (PR #67): drops 11,578 lines (6,673 items over 3 difficulties × 3 seeds); save 1,416 lines (a new character of each class, 42 distinct .d2s files, every byte); movement 3,332 lines (walk / run / Shift + left-click through the server's packet handlers, per-tick mode and 16.16 position); combat 6,082 lines (each class vs three monsters at the Blood Moor, monster AI, hits, kills, deaths). Next: skills, a stock save loaded and written again; resync to Codex main once link-1 and #62–#67 merge.
- Mon Nov 30 11:05 PST 2026: **drlg replay identical to 1.14d** (174,393 lines, 3 difficulties × 5 acts × 8 seeds) with the user's d2exp.mpq; the engine runner now links the whole engine (PR #67). The engine keeps 1.14d's data order (#64: /Gw, sections named by 1.14d address, /OPT:NOREF,NOICF) — found by drlg (a table read from its middle). rng, bitbuf, startup, sfile, tables identical. Next: drops, save.
- Mon Nov 30 11:55 PST 2026: **Game.exe links** (0 unresolved, 0 defined twice, no warnings) on a tree synced from Codex lane14/link-1 with #63–#65. M1 Game.exe (sha256 2a1a5633…) sent to the user with docs/PORT_RUN.md (PR #66). Codex lane14/link-1 ready (replaces addr-2/addr-3).
- Mon Nov 30 10:45 PST 2026: engine link at **7 unresolved, 4 defined twice** (299/203 this morning) with #63–#65 on a tree synced from Codex data-2 + addr-2 + addr-3. Left: 2 calling-interface refusals, SubTile declaration types, two CelCmp destructors nothing defines, one WS2_32 ordinal import, MainMenus gControl, 4 Codex duplicates. Codex lane14/addr-3 ready.
- Mon Nov 30 09:25 PST 2026: PR #65 (runtime routines/library data/emit sinks bound; multi-line declarations read): unresolved 227 → 112 on a tree synced from Codex data-2 + addr-2. Codex lane14/addr-2 ready (Fault.cpp's dead copies). Left: unsourced_data 38, placeholder 20, different_identifier 12, renamed_definition 12, no_address 16, defined twice 4.
- Mon Nov 30 08:25 PST 2026: PR #64 (static_export: pieces of one 1.14d object share its statics): unresolved 303 → 227 on a tree synced from Codex data-1. Codex lane14/data-2 ready (renamed_definition 86 → 34 by linkdebt). Next: no_address (82).
- Mon Nov 30 07:10 PST 2026: Codex lane14/data-1 ready (unsourced strings as literals; linkdebt unsourced_data 206 → 163). PR #63 list merged: defined twice 203 → 4. Next: no_address (82) and renamed_definition (44).
- ~~0. Bring Source/ up to Codex main~~ done (PR #1). Repeat it after Codex rounds when the board asks.

**Now:**

~~1. CMake and the compile report~~ done (#5).

1. (done) **CMake and the compile report** (lane14/cmake): CMakeLists.txt for VS 2022 x86, one static library per
   original module folder plus the program, `/arch:IA32` first, no /GL, the conformance switches 2005 code needs
   in one list. Build-system files are yours to change; game source isn't. Write `docs/PORT_COMPILE.md`: every
   file that fails, its first error, grouped by cause, and the source fix for each cause. Post the fixes under
   Findings by Codex module; the Codex lanes make them there (they keep the byte-exact build), and they come back
   with the next sync. Keep the report current after each sync.
2. **The open PKWARE DCL routines** Storm calls (implode and explode), written from the format (zlib's blast.c
   covers explode; NOTICE-ZLIB.txt is here), with a round-trip test against data the original library compressed
   in the user's own MPQs. Engine-only, Source/Storm/.
3. **The program's own resources:** icon, version info, and the dialogs and strings Game.exe's .rsrc holds,
   written from scratch from what they need to do. Nothing copied from Game.exe.
4. **The `// build:` markers:** a script that removes them in the sync step (item 0's tooling), so every sync
   drops them, rather than a hand edit of the copy.
5. **Link report:** with the objects from item 1, link with the modern linker and list every unresolved or
   duplicate symbol in `docs/PORT_LINK.md`, grouped the way Codex's tools/linkdebt.py groups them. This measures
   what is left. Fix nothing in the copy; Codex lanes 11 and 12 are on it.

6a. **Once Game.exe is attached:** check the 16 zero bytes from item 0, and the export names of the binkw32,
   smackw32 and ijl11 stubs against Game.exe's import table.
6b. **Re-sync after Codex rounds** with tools/codex_sync.py when Codex main moves (Codex #492 is out now, more
   follow), then rerun the compile report. One PR per sync.

6c. **Link findings to the Codex lanes after each sync:** from PORT_LINK.md, post under Findings the symbols
   whose fix belongs to one Codex lane (type_disagreement, local_copy, duplicate_data: lane 12;
   different_identifier, placeholder, unsourced_data: lane 11; interior: lane 13), most-referenced first,
   and especially the 172 `no_address` symbols (declarations with no `// 0x` marker): those are invisible
   to Codex's linkdebt.py, so list them by file for lane 12.
6d. **M2 groundwork (engine-only, developer tool):** design the replay test harness in docs/REPLAY.md: how a
   fixed-seed run is recorded against stock 1.14d on the user's install and replayed through the engine
   (map generation for a seed, the item drops of a seeded kill, a scripted save), what is compared, and the
   smallest first test. Then a skeleton under tools/replay/. It must not need Codex at run time.

**Later, when the coordinator says Codex's link debt is low enough** (21,648 references on Codex #492):

6. The last references that still disagree, fixed once in the engine's source.
7. Data that only works at its original address, if any is left after Codex lanes 1 and 13.
8. M1: the exe to the user to test (menus, a character of each class, Act 1, save and reload, TCP/IP against
   stock 1.14d); docs/PORT_RUN.md.

## Answers (coordinator)

- 2026-11-28 16:25 PT: **docs/FROM-CODEX-LANE12.md** (copied from Codex lanes/from-lane12-for-engine.md): the void callees whose callers read eax. Under VS 2022 that register holds something else, so for 1:1 each must return, in the engine, the value the original's eax actually held at that return (measure it in the replay harness against stock). Add it to R1.

- 2026-11-28 12:25 PT, **lane 14 is back on Iblis-Engine (the user)** for what decides 1:1 gameplay. New queue, top down (6b syncs continue):
  - **R1, the runtime audit.** List every C runtime and math function the game code calls (link report and objects: qsort, rand/srand, sqrt, atan2, sin/cos, pow, fmod, floor/ceil, float-to-int conversion (_ftol/_ftol2), sprintf/strtod wherever gameplay reads the result, memcpy/memmove on overlapping data). For each: does VS 2022's runtime give exactly the 2005 libcmt result on the inputs the game passes? Test in the replay harness against the user's stock Game.exe (its own libcmt), not by reading docs. Where it differs, an engine replacement that matches 2005 bit for bit, built in, with its own test. docs/RUNTIME.md.
  - **R2, the replay cases:** map generation over many seeds (every act, every difficulty), item drops from seeded kills (treasure class, affixes, item level), a monster AI and combat tick, a skill, and a save file round trip (engine-saved .d2s equals stock-saved).
  - **R3:** the link to zero (with Codex's rounds and the aliases), then the M1 boot test with the user.

- 2026-11-28 00:30 PT, **the user: lane 14 now works mainly on Iblis Codex** (its queue is in Codex COORDINATOR.md, "LANE 14 QUEUE"; board file lanes/lane14.md on Codex's `coord` branch). Here, keep 6b (sync after each Codex round, aliases regenerated, PR as before). 6c, 6d and items 6-8 wait.

- 2026-11-27 19:55 PT, **item 6 released, with the link-alias approach.** #12 and #13 merged. The aliases are
  generated, touch no game source, are regenerated each sync and shrink by themselves as Codex fixes
  declarations: that is the plan's intent, not a fork of the cleanup. Conditions:
  - Alias only where the reference and the definition agree on calling convention and on the bytes of
    arguments passed (the decorated `@N`/`_..@N` size for stdcall/fastcall; for cdecl, same parameter count
    and each parameter 4 bytes or the same size). A return-type mismatch is fine when the definition returns
    a value in eax or the caller ignores it (the Codex void ruling). Anything else: no alias, list it on the
    board for Codex lane 12; it is a real ABI disagreement and a crash risk.
  - The 31 that disagree with Codex's LINK_DEBT.json (6 via another symbol, 25 not in its list): check each
    by hand before it goes in, and list what you found.
  - The remaining ~1,139 unresolved: sort them (data cluster, duplicate definitions, no-address declarations,
    true gaps) and post under Findings by Codex lane; don't hand-fix them in the copy. If the data-tables
    cluster is most of what's left, say so: that one is the Fable item on the Codex side.
  - PR it as lane14/link-aliases with the counts before and after, then the replay engine side builds on it.
  When the exe links, say so on the board first: the M1 boot test goes to the user through the coordinator.

- 2026-11-27 18:00 PT: #6 and #7 merged. Good checks on the MPQs and the DLL names. While Codex works: 6b after each round, plus new items 6c and 6d.

- 2026-11-27 17:20 PT: #2-#5 merged, #1 closed. Very good work: 538 of 538 files compile. Your Findings went onto
  Codex lane 12's queue (item 5). The MPQs: the user will be asked to attach them with Game.exe. Next: item 5,
  the link report.

- 2026-11-27 17:00 PT, Game.exe: the user attaches it to your chat (folder access through the app's check didn't
  go through). Until then, park what needs it. The 16 zero bytes in PR #1 stay until they're checked; the stale
  `include` entries in Codex's data plan go to the Codex board.

## Ready

- 2026-11-30 01:31 PT: **PR #60, sync to Codex ce6a7ea (#561; #556-#561).** 507/507 compile, **29 warnings (32)**; **398 unresolved (440), 203 defined twice (204)**, 1,197 aliases, 77 interface refusals (77; WINMAIN.CPP's DATATBLS_LoadAllTxts now DataTablesInitAll, still 8 vs 12 argument bytes). #59 merged.
- 2026-11-30 01:31 PT: **PR #61, docs/PORT_PLATFORM.md** (design only): 64-bit (pointer-width structs, pointers in ints, packet/save/table layouts), the platform layer behind 1.14d's own seams (renderer interface, D2Win messages, D2Sound, Storm files, Bink/Smacker names, Fog sockets, registry → config), deterministic maths (the six gameplay float files; explicit precision in Codex, no FMA, own transcendentals, every replay on every build).
- 2026-11-30 02:28 PT: **PR #62, tools/abi.py decides alias safety by the x86 call** (callee pops, registers read, stack bytes, EAX), not convention names: on #561, refusals 77 → 37, aliases 1,197 → 1,237 (exactly the 40 pairs), unresolved 398 → 358. The 40 are ABI-identical calls Codex can't make agree byte-exactly (tested: the 2005 compiler schedules a caller differently for a no-argument __fastcall declaration).
## Claimed

- 2026-11-28 13:17 PT: R2 (replay cases): level 2 setup (archives, data tables) in the oracle first, then drlg.

## Findings
- 2026-11-30 01:31 PT, after the sync to Codex #561 (PR #60): **posted on Codex `lanes/from-lane14.md` (coord ca4a5a0e4)**: all 77 calling-interface refusals, each with address, calling files, both prototypes and the disagreement (lane 12), most-referenced first; the unresolved and duplicate symbols by the lane that can fix them (11: unsourced_data 128, placeholder 39, interior 6; 12: local_copy 186, renamed_definition 44, type_disagreement 59, different_identifier 16, duplicate_data 17); the 107 no-address declarations by file (lane 12).

- 2026-11-28 17:11 PT: **For Codex lane 12 (please copy to lanes/from-lane14.md):** of your void-callee list, one fix matters for 1:1 play: `WINDOW_PlayCutscene` (D2Gfx SRC/Window.cpp, 0x004F5D60) should return the driver's result (`return gpGraphicsInterface->pfPlayCutscene();`; the original's tail `jmp` suggests it builds byte-identical). Every other value on the list is discarded by all its callers (details in Iblis-Engine docs/RUNTIME.md). Also from the #517 sync: `TEXTURE_CelDraw` declared int in Cursor.cpp and `MAINMENUS_SetGatewayFlag` declared __fastcall in Unknown_004370B0.cpp.
- 2026-11-28 13:37 PT: **R3, what stands between the link and zero** (on #515, with the 2,675 aliases): 819 unresolved and 396 defined twice. By kind, symbols (references), and whose they are:
  - unsourced data 313 (417): data no source defines (D2Client 127, D2Common 105, Fog 53 refs): Codex lanes 11/13.
  - no `// 0x` address on the declaration 145 (202; D2Client 118, D2Hell 47): Codex lane 12.
  - name differs but no alias allowed 298 (602): placeholder/identifier/type/renamed, refused because the definition isn't one symbol (323 cases), it's static or inline (renamed_definition 62), or the calling interface disagrees (117, listed for lane 12).
  - duplicates: 317 functions with a second copy kept for a call site (local_copy, 819 refs) and 79 globals defined twice (duplicate_data, 177).
  **Proposal for the duplicates, engine side (needs the coordinator's yes, like the aliases):** a generated link step, from the link log and Codex's address markers: where two objects define the same 1.14d function (same address), the copy in the object that doesn't own it becomes local to that object (its COFF symbol's storage class), so its own calls keep using it and everyone else binds to the owner's. No source is touched; it is regenerated each sync and shrinks as Codex merges the copies. Same function, same address, so either copy is the 1.14d function. Not for the 79 globals: two copies of data are two states, so those go to Codex as they are. Parked until answered; meanwhile R2's oracle side.
- 2026-11-28 13:35 PT: **R2 needs the user's d2exp.mpq.** Replay level 2 (lane14/replay-level2, wip on top of #30) runs the game's own start-up in the oracle through the string tables, then DATATBLS_LoadAllTxts. With the attached d2data.mpq, d2sfx.mpq and Patch_D2.mpq, 22 of the 84 txt tables have no .bin anywhere (arena, armtype, automap, belts, bodylocs, chartemplate, colors, composit, gamble, hiredesc, inventory, lowqualityitems, lvlwarp, monitempercent, objgroup, objmode, objtype, playerclass, plrmode, plrtype, qualityitems, storepage): 1.14d keeps them in d2exp.mpq, so the load stops at DataTbls.cpp's assert 2279. Act V's maps are in d2exp.mpq too. Every R2 case (maps, drops, combat, skill, save) needs the tables. **Request for the user, through the coordinator: attach d2exp.mpq from the same 1.14d install** (d2speech.mpq and the music/video archives aren't needed).
- 2026-11-27 21:20 PT, for **Codex lane 11** (from the replay harness, PR #16): Storm's `GetCallerId`
  (Storm/SOURCE/SMEM.CPP) writes four globals no source defines: `gdwCallerId` 0x007768A8, `gdwCallerWord`
  0x007768AC, `gnCallerLine` 0x007768B0, `gszCallerFile` 0x007768B4 (BSS, unsourced in Codex's own link debt).
  Every Storm allocation goes through it, so the engine's Storm stops on the first allocation that misses the
  cache. They need definitions in SMEM.CPP. Same file: `gbCallerFirst` is declared as `gbCallerFirst` and
  defined as `gbCallerFirst_00708340` (placeholder, aliased for now).

- 2026-11-27 20:55 PT, item 6c after the sync to Codex 89e75a2 (#496, PR #15): with aliases regenerated, 3 symbols
  left the unresolved list and 0 joined it.

- 2026-11-27 20:30 PT, item 6, for **Codex lane 12**: 151 references not aliased: 146 where the reference and the
  definition at its address disagree on the calling interface (convention, argument bytes, or the reference
  reads a return the definition doesn't give), real ABI disagreements, each a crash risk until the declaration
  matches. By module (reference -> reason, reference first):
  - **D2Game** (50): `ACT1Q6_EmptyCallback` (bytes 0 vs 8); `ACT1Q7_Callback00_NpcActivate` (bytes 0 vs 8); `ACT2Q1_OnRadamentCreated` (__fastcall vs __stdcall); `ACT2Q4_OnJerhynSpawned` (__fastcall vs __stdcall); `ACT2Q4_OnPalaceGuardSpawned` (__fastcall vs __stdcall); `ACT2Q5_OnSummonerActivated` (bytes 8 vs 4); `ACT2Q5_OnSummonerCreated` (__fastcall vs __stdcall); `ACT3Q4_UnitIterate_UpdateCurrentQuestState` (return eax vs void); `ACT3Q6_SetObjectModes` (bytes 8 vs 4); `ACT5Q3_RemoveNihlathakFromTown` (bytes 8 vs 4); `ACT5Q4_OnNihlathakActivated` (bytes 8 vs 4); `AITHINK_ExecuteMonsterAiTick` (__cdecl vs __fastcall); `ARENA_Return0` (__fastcall vs __cdecl); `CLIENTS_GetPlayTime` (bytes 4 vs 0); `D2COMMON_10254_Return0` (return eax vs void); `D2GAME_ITEMS_UpdateStatList` (__fastcall vs __stdcall); `D2GAME_PACKETS_SendPacket0x22` (bytes 8 vs 20); `D2GAME_PACKETS_SendPacket0x7E` (bytes 8 vs 4); `D2GAME_PACKETS_SendPacket0x8F` (bytes 8 vs 4); `D2GAME_PACKETS_SendPacketSize06` (bytes 8 vs 16); `D2GAME_SAVE_SerializeItem` (__fastcall vs __stdcall); `D2GAME_Transmogrify` (__stdcall vs __fastcall); `D2Game_10034_Return` (__fastcall vs __stdcall); `GAME_SendAllClientPackets` (bytes 8 vs 4); `MISSMODE_FillDamageParams` (__fastcall vs __stdcall); `PLRMSG_CheckBeltItem` (__thiscall vs __fastcall); `PLRMSG_CheckCursorItem` (__thiscall vs __fastcall); `PLRMSG_CheckStoredItem` (__thiscall vs __fastcall); `PLRMSG_CheckStoredOrEquippedItem` (__thiscall vs __fastcall); `QUESTS_QuickRemovePlayerGUID` (bytes 4 vs 8); `SBigDel` (return eax vs void); `UNITS_GetPlayerName` (bytes 12 vs 4); `UNITS_InitializeStaticPath` (bytes unknown); `sITEMSAddStatsList` (__stdcall vs __fastcall); `sub_0052DF40_UnlockFirstGame` (__cdecl vs __fastcall); `sub_0052F6E0_LockFirstGame` (__cdecl vs __fastcall); `sub_005385D0_Nop` (__fastcall vs __stdcall); `sub_005531C0_GetClient` (bytes 20 vs 12); `sub_005531C0_MakeQuantityPacket` (bytes 24 vs 12); `sub_0055A2A0` (__stdcall vs __fastcall); `sub_0055D930_Nop` (__fastcall vs __stdcall); `sub_0055E9A0_Return0` (__fastcall vs __stdcall); `sub_0055F4F0_Nop` (__fastcall vs __stdcall); `sub_00568DB0_Return0` (__fastcall vs __cdecl); `sub_00581F60_HandleState` (bytes 8 vs 4); `sub_0058CFD0` (__fastcall vs __cdecl); `sub_005936B0_UpdateParty` (return eax vs void); `sub_005B7FE0_EmptyCallback` (__fastcall vs __cdecl); `sub_0063BE30_Return` (return eax vs void); `sub_0063E510_InventoryGridQuery` (return eax vs void)
  - **D2Client** (32): `??1WardenModule` (__thiscall vs __fastcall); `D2COMMON_10160_PathUpdateDirection` (bytes unknown); `D2SOUND_IsEaxEnabled` (__fastcall vs __cdecl); `D2Win_10130_DrawFramedTextEx` (__stdcall vs __fastcall); `D2Win_10179_UpdatePaletteFlash` (__fastcall vs __stdcall); `DATATBLS_LoadAllTxts` (bytes 8 vs 12); `GAME_GetLadderFlag` (__fastcall vs __cdecl); `GAME_GetPing` (__stdcall vs __cdecl); `GAME_ResetMouseState` (__fastcall vs __cdecl); `GFX_PreloadForce` (__fastcall vs __cdecl); `INV_FormatArgs` (return eax vs void); `MSG_SendWardenPacket` (return eax vs void); `QUESTLOG_SendQuestUpdates` (__fastcall vs __cdecl); `SCALE_SetDefaultFactorPerspectiveFactor` (__cdecl vs __stdcall); `SKILLS_ScanArea` (return eax vs void); `SKILLS_SpawnOffsetMissile` (__thiscall vs __fastcall); `STRTABLE_LoadStringTables` (bytes 8 vs 12); `TEXTURE_CelDrawEx` (return eax vs void); `UI_ToggleListDialog` (__fastcall vs __cdecl); `sub_0040ABE0` (__stdcall vs __cdecl); `sub_00460190_DrawFrame` (__fastcall vs __cdecl); `sub_00463DD0` (__fastcall vs __cdecl); `sub_00477CA0_SendPacket67` (bytes 8 vs 4); `sub_00485410_AppendDamage` (return eax vs void); `sub_004B9070` (__fastcall vs __cdecl); `sub_004DDDF0_Nop` (__fastcall vs __cdecl); `sub_004F51D0_IsPerspective` (__cdecl vs __stdcall); `sub_004FA550` (__cdecl vs __fastcall); `sub_004FAC80` (bytes 4 vs 0); `sub_00514C90_GetSoundMode` (__fastcall vs __cdecl); `sub_005173D3_SetRecordHandler` (__stdcall vs __fastcall); `sub_006488A0_SetDirection` (bytes unknown)
  - **D2Common** (11): `DATATBLS_AllocGlobalTileLibraryHash` (bytes 4 vs 0); `DATATBLS_GetAnimData` (__fastcall vs __cdecl); `DRLGOUTDOORS_AlterAdjacentPresetGridCells` (return eax vs void); `DRLGOUTDOORS_SetBlankGridCell` (return eax vs void); `DRLGOUTPLACE_CreateLevelConnections` (bytes 4 vs 8); `DRLG_GetActNoFromLevelId` (__fastcall vs __cdecl); `ITEMMODS_GetCalcParamValue_Return0` (__fastcall vs __cdecl); `PATH_ComputeDirectionFromPreciseCoords` (bytes unknown); `PATH_SimplifyToLines` (bytes unknown); `STATES_CheckStateMaskRestrictOnUnit` (bytes 4 vs 8); `sub_0063D710_InitCodes` (__cdecl vs __fastcall)
  - **D2Launch** (9): `CHARSEL_HandleCharList` (return eax vs void); `Name` (__stdcall vs __thiscall); `Realm` (__stdcall vs __thiscall); `SetCurGateway` (__stdcall vs __thiscall); `Unload` (__stdcall vs __thiscall); `VIEW_SendMcpCharListRequest` (return eax vs void); `sub_0042E6B0` (__fastcall vs __cdecl); `sub_004309B0_ClearState` (return eax vs void); `sub_005041B0_Destroy` (return eax vs void)
  - **D2Win** (8): `ANIMIMAGE_Destroy` (return eax vs void); `IMAGE2_Destroy` (return eax vs void); `IMAGE_Destroy` (return eax vs void); `PROGRESSBAR_Destroy` (return eax vs void); `SCROLLBAR_Destroy` (return eax vs void); `TIMER_Destroy` (return eax vs void); `WINDOW_PlayCutscene` (__cdecl vs __stdcall); `sub_004F6480` (return eax vs void)
  - **Bnclient** (8): `SBigAdd` (return eax vs void); `SBigDiv` (return eax vs void); `SBigFromBinary` (return eax vs void); `SBigFromUnsigned` (return eax vs void); `SBigMod` (return eax vs void); `SBigNew` (return eax vs void); `SBigShl` (return eax vs void); `SBigSub` (return eax vs void)
  - **D2Direct3D** (7): `D3DFLOORCACHE_FloorCacheRelease` (bytes 8 vs 4); `D3DFLOORCACHE_FloorCacheUnlink` (bytes 4 vs 8); `D3DSUBTILECACHE_SubtileCacheRelease` (bytes 8 vs 4); `D3DSUBTILECACHE_SubtileCacheUnlink` (bytes 4 vs 8); `sub_006B77B0_Call` (return eax vs void); `sub_006B7F70_ClearTarget` (__fastcall vs __cdecl); `sub_006B9F00_PresentFrame` (__stdcall vs __cdecl)
  - **D2BNClient** (5): `BNDOWNLOAD_DecodeCDKey` (return eax vs void); `BNDOWNLOAD_InitCipherKeys` (__thiscall vs __fastcall); `Init` (__thiscall vs __fastcall); `sub_0051B060_SetAdText` (__fastcall vs __cdecl); `sub_00528480_HashThreeBlocks` (__thiscall vs __stdcall)
  - **Storm** (5): `SBigFromBinary` (return eax vs void); `StormGetInstance` (__fastcall vs __cdecl); `sub_00420FE0_Top` (__thiscall vs __fastcall); `sub_004242C0_BigOp` (return eax vs void); `sub_00424B00_Square` (return eax vs void)
  - **D2CMP** (4): `CelGetHardwareFreeCallback` (bytes 4 vs 0); `GfxHashDumpStats` (__thiscall vs __stdcall); `GfxHashFreeEntry` (__thiscall vs __fastcall); `sub_0060B130_Destroy` (__thiscall vs __cdecl)
  - **Fog** (4): `Destroy` (__fastcall vs __thiscall); `FOG_SOCKET_WSACleanup` (__fastcall vs __cdecl); `STRTABLE_GetSystemLanguage` (__stdcall vs __cdecl); `sub_00525150` (__stdcall vs __cdecl)
  - **D2Multi** (3): `CHATDLG_FillLadderList` (bytes 8 vs 20); `CHATDLG_SetPlayerName` (bytes 4 vs 12); `sub_005041B0_Destroy` (return eax vs void)
  - **D2Hell** (2): `sub_005174E2_DestroyMember` (__fastcall vs __thiscall); `sub_0051763C_Destroy` (__fastcall vs __thiscall)
  - **D2Gdi** (1): `CmpDoLensEffect` (return eax vs void)
  - **D2Gfx** (1): `FOG_IsExpansion` (__fastcall vs __cdecl)
  - **D2Glide** (1): `GLFLOORCACHE_ReleaseTileCache` (__stdcall vs __fastcall)
- 2026-11-27 20:30 PT, item 6, what stays unresolved after the aliases (1,241 symbols, docs/PORT_LINK.md), by lane:
  - **Not the data-tables cluster.** Only 3 of the 675 unsourced symbols are in 0x0096BC30-0x0096D66C. Most are short
    .rdata strings no source defines, which Codex binds into the original string pool by address:
    `gszEmptyAssertText` 287, `gszDataGlobal` 24, `gszTxtField_end` 18, `gszFormatD` 13, `gszNewline` 10, `gszNew` 8, `gszEmptyString` 7, `gszStringFormat` 7, `gszSpace` 6, `gszPathFormat` 6. **Lane 11**: one definition each (`const char gszEmptyAssertText[] = ""` and the like).
    But 45 aliases (66 refs) bind names inside the cluster to their own definitions, without the cluster's layout:
    code that reaches across neighbours there is item 7's (the Fable item on the Codex side), not fixed by linking.
  - **no_address, 157 symbols (lane 12)**: listed by file in the 18:20 entry; still open.
  - **Calling-interface disagreements, 151 (lane 12)**: the entry above.
  - **A definition several symbols share, about 345 references (lane 12)**: two or more objects export a definition
    with that identifier (overloads, copies); the reference can't be bound by name alone.
  - **renamed_definition, 60 symbols (lane 12)**: the definition is `static` (or inline) where another file needs it;
    e.g. `gpHoverItem` is `static` in inv.cpp, inv_0048BC10.cpp and inv_00491D20.cpp and external in
    inv_0048DD90.cpp, and `gbGoldButtonDisabled` is `static` in inv_0048BC10.cpp and external in CUnit.cpp: one object
    in 1.14d, several here. Fix: one definition, the rest `extern`.
  - **interior, 7 (lane 13)**; **runtime library, 1** (`_ftol2_sse`-style CRT names).
  - **Duplicates: 84 globals and 324 functions defined more than once (lane 12)**: copies kept for call sites and
    globals defined in two files; the link needs one definition each.
- 2026-11-27 20:30 PT, item 6, the hand check of the 31 that disagreed with Codex's LINK_DEBT.json: 3 of them were my
  error, now fixed. functions.json names another function at 0x0053D960, 0x005E5280 and 0x00622E90 than the
  source's marker does (e.g. `UNITS_MergeDualWieldWeaponStatLists`, at 0x00623C80, for `sub_00622E90_Nop`), so the
  tool now takes the source's marker. The rest: 3 bind the one external definition of a global Codex names
  `_gpHoverItem` / `_gbGoldButtonDisabled`; 25 bind the definition carrying the declared address (checked one by one:
  20 functions, 5 tables the engine holds as source).

- 2026-11-27 19:20 PT, item 6c after the sync to Codex b186d24 (#495, PR #13): 80 unresolved symbols resolved,
  12 new, each a declaration retyped in Codex while its definition or another file's declaration kept the old
  type (**lane 12**): `ARCHIVE_LoadMPQFile`, `AUTOMAP_UnregisterHandlerTable`, `D2CMPSpriteValidate`, `D3DSUBTILECACHE_SubtileCacheUnlink`, `DecompressLzw_BufferRead`, `DecompressLzw_BufferWrite`, `SBigFromBinary`, `SLogSetIndent`, `WINDOW_PlayCutscene`, `gpGridBuffer`, ``, `BNDOWNLOAD_HandleReportVersion`.

- 2026-11-27 19:45 PT, question for the coordinator (6d, not blocking): the replay harness's next level (Storm with
  the player's MPQs, D2Lang, the data tables, toward the drlg case) can be built on the oracle side now, but its
  engine side needs the engine to link as a whole, i.e. item 6. The link-alias proposal (18:00 entry below,
  branch lane14/link-aliases, 4,193 -> 1,139 unresolved, 3,023/3,054 matching Codex's own bindings) would be the
  first step. Release item 6 now, or keep it until Codex's link debt is lower? Meanwhile I'll do the oracle side
  of level 2 and the syncs.

- 2026-11-27 19:45 PT, item 6c after the sync to Codex 0bf13c4 (#494, PR #11): 59 unresolved symbols resolved,
  one new. **D2Client (the lane that made d5f903fe6):** `gpNpcPlayerUnit` (0x007C0DD4) is now a member of
  `gtNpcMenu` (UI/npcmenu.cpp), but D2ClientFuncs.h:906 still declares it on its own and UNIT/Monster.cpp:3035
  writes it through that: it should go through gtNpcMenu (D2ClientNpcMenu.h). The 23 `D2PoolSystemStrc*`
  disagreements from the 19:00 line are still open (lane 12).

- 2026-11-27 19:00 PT, item 6c after the sync to Codex 19eef12 (#493, PR #10): 23 symbols became unresolved,
  21 of them because a declaration now takes `D2PoolSystemStrc*` where its definition (or another file's
  declaration) still takes `void*`, the pool retyping part way, **Codex lane 12**: `CodecDecodeDccData`, `DRLGACTIVATE_RoomExPropagateSetStatus`, `DRLGGRID_FillNewCellFlags`, `DRLGROOM_AllocPresetUnit`, `DUNGEON_AllocAct`, `FOG_AsyncDataLoadFileEx`, `FOG_FreePool`, `FOG_FreeServerMemory`, `GFXUTIL_GetNextRosterInfo`, `GfxHashAdd`, `GfxHashFreeEntry`, `LRUCacheInit`, `QUESTRECORD_FreeRecord`, `UNITFINDS_InitializeUnitFindData`, `WAYPOINTS_FreeWaypointData`, `sub_0040B430`, `sub_0040B480`.

- 2026-11-27 18:20 PT, item 6c, link findings at Codex 7442280 (docs/PORT_LINK.md, PR #8), by lane, the
  most-referenced first (number = files that ask; `a` -> `b`: declared a, the definition at its address is b):
  - **Codex lane 12:**
    - type_disagreement (1833 symbols, 2557 refs): `FOG_AllocPool` 90; `D2COMMON_10475_PostStatToStatList` 36; `UNICODE_StrLen` 34; `FOG_FreePool` 30; `SUNIT_IterateUnitsOfType` 19; `QUESTS_CheckPlayerGUID` 19; `SCMD_RegisterMsgHandlers` 12; `DUNGEON_GetAdjacentRoomsListFromRoom` 12; `PATH_SetVelocity` 12; `SUNIT_ResetInteractInfo` 10
    - local_copy (323 symbols, 839 refs): `sub_M106_Emit_0051DC70` 9; `ACT3Q7_StatusFilterCallback` 8; `ACT3Q5_Callback10_PlayerLeavesGame` 7; `sub_00401A60_UnlockSymbols` 6; `~D2Storm4167B0Strc` 5; `~D2Storm4168F0Strc` 5; `DRLGPRESET_GetLinkRawNext` 5; `D2ChatStormListCStrc` 5; `IGNORELIST_ResetStringList` 5; `??3@YAXPAX@Z` 4
    - duplicate_data (84 symbols, 187 refs): `gpfnMcpMotdCallback` 4; `gawScrollSlots` 3; `gaStateStack` 3; `gSlotFirst` 3; `gSlotSecond` 3; `gbQuestDebug` 3; `gGameListLock` 3; `gpGame` 3; `gnGamesGUIDs` 3; `gdwGlobal_00882D14` 3
  - **Codex lane 11:**
    - different_identifier (149 symbols, 347 refs): `FOG_FreeServerMemory` -> `FOG_FreePool` 33; `D2COMMON_10170_PathSetTargetPos` -> `PATH_SetTargetPos` 19; `STATLIST_SetStat` -> `STATLIST_SetStatIfListIsValid` 17; `ITEMS_GetInvPage` -> `ITEMS_GetInventoryPage` 16; `PATH_SetTargetUnit` -> `PATH_SetPathTarget` 15; `D2Win_10034_MixRGB` -> `PALETTE_FindPaletteIndex` 14; `sgtDataTables` -> `gpPlayerClassTxt` 12; `D2COMMON_10476` -> `STATLIST_SetListExpireFrame` 11; `UNITS_GetDistanceToCoordinates` -> `DRLG_GetDistanceToXY` 8; `DUNGEON_GameTileToSubtileCoords` -> `SKILLS_GameTileToSubtileCoords` 7
    - placeholder (1047 symbols, 1781 refs): `sub_004B9A00` -> `SOUNDINST_PlaySound` 44; `sub_005267E0` -> `strcpy` 39; `gnScreenWidth` -> `gnScreenWidth_0071146C` 38; `sub_0040B430` -> `FOG_AllocPool` 34; `sub_0040B480` -> `FOG_FreePool` 29; `sub_00526700` -> `strcat` 29; `ITEMS_CheckItemFlag` -> `sub_006280A0` 29; `sub_004F6480` -> `TEXTURE_CelDraw` 27; `sub_00526F20_ToUnicode` -> `win2Unicode` 22; `gdwBitMasks_006CE268` -> `gdwBitMasks` 19
    - unsourced_data (750 symbols, 1270 refs): `gszEmptyAssertText` 287; `gszDataGlobal` 24; `gszTxtField_end` 18; `gszFormatD` 13; `gszNewline` 10; `gszNew` 8; `gszEmptyString` 7; `gszStringFormat` 7; `gszSpace` 6; `gszPathFormat` 6
  - **Codex lane 13:**
    - interior (9 symbols, 9 refs): `gbPanelFlag` -> `gaEscMenuUIState+0x104` 1; `gtUnitSndObject` -> `gaUnitSndObjects+0x13E0` 1; `gnRenderFlag` -> `gdwBitMasks+0x28` 1; `gnFlagSet0_006CE278` -> `gdwBitMasks+0x10` 1; `gdwBitMask5` -> `gdwBitMasks+0x14` 1; `gnFlagClear0` -> `gdwInvBitMasks+0x10` 1; `gnFlagClear1` -> `gdwInvBitMasks+0x14` 1; `gdwTitleMaskA` -> `gdwBitMasks+0x18` 1; `gdwBitMask7` -> `gdwBitMasks+0x1C` 1
  - **Codex lane 12, the 172 `no_address` symbols** (no `// 0x` marker on any declaration the file sees, so
    linkdebt.py can't see them), by file:
    - D2BNClient/BNetGW.cpp: `Nth`
    - D2CMP/SRC/CelCmp.cpp: `IGNORELIST_InternalClearStringTable`, `gszIgnoreListSourceFile_006E6290`, `gszTypeNewsTableItem`, `sub_00517ABB_BitScanForward1`, `~D2SGameDataStrc`, `~D2StormGameArrayStrc`, `~WardenModule`
    - D2CMP/SRC/FastCmp.cpp: `sub_00517993_VirtualAlloc`, `sub_00605AA0_BuildTablesC`, `sub_00605B70_BuildTablesD`
    - D2CMP/SRC/Tilecmp.cpp: `sub_005179B3_ConvertCelPixels`
    - D2Client/CORE/WINMAIN.CPP: `gpfnLaunchInit`, `gpfnLaunchStates`
    - D2Client/ENGINE/Gfx.cpp: `GFXUTIL_ForEachUnitInAdjacentRooms`, `sub_00517079_LoadFile`, `sub_M274_EmitBuildPath`
    - D2Client/ENGINE/GfxUtil.cpp: `gTableView_00744304`
    - D2Client/ENGINE/Particle.cpp: `gB28Archive`, `gB28Palette`, `gB28SubmitFlag`, `gB28SubmitItem`, `gB28Waypoint`, `gB28WaypointFlag`, `sub_0046F060_GetGfx`, `sub_004786D0_SendPacket`, `sub_004FB180_Palette`
    - D2Client/GAME/Game.cpp: `IGNORELIST_InternalClearStringTable`, `gAllocation`, `gCleanupState`, `gCoordinateBase`, `gCoordinateOffset`, `gszIgnoreListSourceFile_006E6290`, `sub_004646A0_GetAuxiliary`, `szWardenClientFile`, `~WardenModule`
    - D2Client/GAME/Game_0044B7B0.cpp: `gAllocation`, `gCleanupState`, `gCoordinateBase`, `gCoordinateOffset`
    - D2Client/GAME/View.cpp: `sub_00473910`
    - D2Client/GAME/Wall2.cpp: `sub_004DE410_DrawFloorTile`
    - D2Client/UI/Hireables.cpp: `sub_K04_EmitUse`
    - D2Client/UI/Party.cpp: `sub_K04_EmitUse`
    - D2Client/UI/editbox.cpp: `Slot13`
    - D2Client/UI/inv.cpp: `InitializePalette`, `ReleaseResource`, `gColor`, `gLookupHead_007BB5BC`, `gResourceA`, `gResourceB`, `gScreenHeight`, `gScreenWidth`, `gValue_00712F44`, `gValue_00712F48`, `gValue_007A6ABC`, `gValue_007A6ADC`, `gValue_007A6AE0`, `gValue_007A6AF0`, `gValue_007BB5D8`, `gValue_007BB5E4`, `gValue_007BB5E8`, `sub_0062C0B0_GetItemTypeClass`
    - D2Client/UI/npcmenu.cpp: `DIALOG_AddTextLine`, `DIALOG_CreateDialog`
    - D2Client/UI/npcmenu_004B5C60.cpp: `ListBoxWrapper`
    - D2Client/UI/panel.cpp: `sub_00468730_MouseX`, `sub_00468740_MouseY`, `sub_00502280_SetTooltip`, `sub_00524A30_LocalizedText`
    - D2Client/UI/spellsel.cpp: `sub_K05_EmitUse`
    - D2Client/UI/text.cpp: `ListBoxWrapper`, `gB27_00726CCB`, `gB27_00726CDB`, `gB27_00726E01`, `gB27_00726E0F`, `gB27_00726E4F`, `gB27_00726E5D`, `gB27_00726E9D`, `gB27_00726EAB`, `gB27_00726F87`, `gB27_00726F95`, `gB27_00727247`, `gB27_00727257`, `gB27_00727297`, `gB27_007272A9`, `gB27_007272E1`, `gB27_007272EF`, `gB27_007BCBF0`, `gTables_00744304`, `gatBnHashCtx`, `gnHireMenuState`, `gnIdentifyMenu1State`, `gnIdentifyMenu2State`, `gnIdentifyMenu3State`, `gnIdentifyMenu4State`, `gnIdentifyMenu5State`, `gnImbueMenuState`, `gnPersonalizeMenuState`, `gnResurrectMenuState`, `gnSocketMenuState`, `gnTravelHarrogathState`, `gnTravelKurastDocksState`, `gnTravelLutGholeinState`, `gnVirtualPlayerCount`, `gpfnIdentifyMenu1Handler`, `gpfnIdentifyMenu2Handler`, `gpfnIdentifyMenu3Handler`, `gpfnIdentifyMenu4Handler`, `gpfnIdentifyMenu5Handler`, `gpfnResurrectMenuHandler`, `gpfnTravelHarrogathHandler`, `gwIdentifyMenu1StringId`, `gwIdentifyMenu2StringId`, `gwIdentifyMenu3StringId`, `gwIdentifyMenu4StringId`, `gwIdentifyMenu5StringId`, `gwTravelHarrogathStringId`, `sub_00525150`, `sub_L04_EmitUse`
    - D2Client/UNIT/Monster.cpp: `sub_M103_EmitSink`
    - D2Client/UNIT/PlrSkills.cpp: `sub_K06_EmitGettier1`, `sub_K06_EmitGettier2`, `sub_K06_EmitPuttier1`, `sub_K06_EmitPuttier2`
    - D2Client/UNIT/UnitMode.cpp: `sub_0044DB10_GetFrame`, `sub_00480420_ValidatePath`, `sub_00639DF0_CheckState`, `sub_00650840_UpdatePath`, `sub_K04_EmitUse`
    - D2Client/Unknown_0045FB80.cpp: `gbSkillPointsHighlight`, `gszFormatD`, `sub_00420290_HandleMsg`, `sub_00463DD0`, `sub_004B9A00`, `sub_00502280_SetPopUpText`
    - D2Client/Unknown_00472210.cpp: `sub_004B9A00`
    - D2Client/Unknown_0047CC90.cpp: `sub_K04_EmitUse`
    - D2Client/Unknown_004B8720.cpp: `DIALOG_AddTextLine`, `DIALOG_CreateDialog`, `sub_00478600_SendPacket`
    - D2Client/Unknown_004BBE10.cpp: `OnLButtonDown`
    - D2Client/Unknown_004E4670.cpp: `sub_004E5A10_UseBonusCount`
    - D2Client/WARDEN/WardenClient.cpp: `sub_K04_EmitUse`
    - D2Common/Chat/Ignorelist.cpp: `gszTypeNewsTableItem`
    - D2Common/DATATBLS/LvlTbls.cpp: `sub_00681E09_Exit`
    - D2Common/DRLG/DrlgActivate.cpp: `gRoomExSetStatus`
    - D2Common/DRLG/OutDesr.cpp: `sub_M127_EmitSink`
    - D2Common/DRLG/OutWild.cpp: `gszEmptyAssertText`
    - D2Common/ITEMS/Items.cpp: `sub_0045ADF0_GetX`, `sub_0045AE20_GetY`
    - D2Common/UNITS/Units.cpp: `sub_0040B480_FreePool`
    - D2Common/Unknown_006634F0.cpp: `sub_M102_UseBonusCount_00663A10`
    - D2Direct3D/Src/d3dCore.cpp: `sub_006B1350_DirectDrawCreate`
    - D2Direct3D/Src/d3dSubtileCache.cpp: `sub_006BABD0_Unlink`
    - D2Game/GAME/Clients.cpp: `sub_0063E510_FillInventoryTables`
    - D2Game/GAME/Game.cpp: `sub_0052C170_AllocGameId`
    - D2Game/PLAYER/PlrMsg.cpp: `sub_0054CC30_StatRemoveCallback_ToggleStateOff`
    - D2Game/Quests/a2q1.cpp: `gszA2Q1SourceFile`
    - D2Game/SKILLS/SkillNec.cpp: `sub_0046C140_TestMode`, `sub_005A0180_TestMonType`
    - D2Game/Unknown_00555C90.cpp: `sub_K11_EmitUse`
    - D2Glide/Src/glCore.cpp: `gpfnGrDrawPoint`, `gpfnGrLfbLock`, `gpfnGrLfbUnlock`, `gpfnGrTexMaxAddress_0087EB44`, `gpfnGrTexMinAddress_0087EB24`
    - D2Glide/Src/glSprite.cpp: `gpfnGrGlideState`
    - D2Glide/Unknown_0050BD30.cpp: `gpfnGrDrawPoint`
    - D2Glide/Unknown_0050F910.cpp: `gpfnGrLfbLock`, `gpfnGrLfbUnlock`
    - D2Hell/Unknown_00516D8B.cpp: `gB27_00726CCB`, `gB27_00726CDB`, `gB27_00726E01`, `gB27_00726E0F`, `gB27_00726E4F`, `gB27_00726E5D`, `gB27_00726E9D`, `gB27_00726EAB`, `gB27_00726F87`, `gB27_00726F95`, `gB27_00727247`, `gB27_00727257`, `gB27_00727297`, `gB27_007272A9`, `gB27_007272E1`, `gB27_007272EF`, `gB27_007BCBF0`, `gnHireMenuState`, `gnIdentifyMenu1State`, `gnIdentifyMenu2State`, `gnIdentifyMenu3State`, `gnIdentifyMenu4State`, `gnIdentifyMenu5State`, `gnImbueMenuState`, `gnPersonalizeMenuState`, `gnResurrectMenuState`, `gnSocketMenuState`, `gnTravelHarrogathState`, `gnTravelKurastDocksState`, `gnTravelLutGholeinState`, `gnVirtualPlayerCount`, `gpfnIdentifyMenu1Handler`, `gpfnIdentifyMenu2Handler`, `gpfnIdentifyMenu3Handler`, `gpfnIdentifyMenu4Handler`, `gpfnIdentifyMenu5Handler`, `gpfnResurrectMenuHandler`, `gpfnTravelHarrogathHandler`, `gwIdentifyMenu1StringId`, `gwIdentifyMenu2StringId`, `gwIdentifyMenu3StringId`, `gwIdentifyMenu4StringId`, `gwIdentifyMenu5StringId`, `gwTravelHarrogathStringId`, `sub_005173EF_Display`, `sub_0051755C_LinkNode`, `sub_005176B4_Release`
    - D2Lang/Unicode/UNISYS.CPP: `sub_00517079_LoadFile`
    - D2Launch/Src/CharSel.cpp: `sub_00438F70`, `sub_005066C0_CreateComposite`, `unicode2Win`
    - D2Launch/Src/MainMenus.cpp: `gControl`, `sub_004F9740_ControlFlag`, `sub_00525150_Language`
    - D2Launch/Unknown_0043B7A0.cpp: `UnicodeChar`
    - D2Multi/Src/ChatDlg.cpp: `UnicodeChar`
    - Fog/Src/QServer/QServer98.cpp: `sub_006B0180_IsSocketSet`, `sub_006C9B6A_Accept`, `sub_006C9B70_Listen`
    - Fog/Unknown_00402820.cpp: `sub_M127_EmitSink`, `sub_M452_EmitSink`
    - Storm/SOURCE/SFILE.CPP: `IGNORELIST_InternalClearStringTable`, `gpfnReadErrorCallback_00779030`, `gszIgnoreListSourceFile_006E6290`

- 2026-11-27 18:00 PT, proposal for item 6, for the coordinator to decide (no PR; branch lane14/link-aliases,
  on #7 with #6 merged in). The user had said to keep going without the coordinator; I started item 6, then
  the user said to rely on the coordinator again, so it's parked here. tools/link_aliases.py writes
  Source/Main/link_aliases.cpp: /alternatename pragmas that bind each reference named differently from its
  definition (type, ident, placeholder) to the definition at the address its declaration names, as Codex's
  linker binds by address. No game source edit; regenerated after each sync; an alias drops out when Codex
  fixes the declaration. On Codex 7442280: 3,054 aliases, unresolved 4,193 -> 1,139. Checked against Codex's
  own LINK_DEBT.json (linkdebt.py now runs here with the user's Game.exe and the 2005 CRT): 3,023 agree, 6 bind
  the same address through another symbol, 25 aren't in Codex's list. Codex linkdebt on 7442280: 21,648 refs,
  4,374 targets (one data cluster, 0x0096BC30-0x0096D66C, 231 globals, 1,384 refs). Question: take this
  approach for item 6, or wait for Codex lanes 11/12 to bring the debt down first?

- 2026-11-27 17:00 PT, fixes for the Codex lanes from the compile report (docs/PORT_COMPILE.md, PR #5). All 538
  files compile with v143; these are the warnings where behaviour can depend on the compiler:
  - **D2Client:** UNIT/MonUnique.cpp `MONUNIQUE_ApplyResistantMod` can end without a return value (C4715): write
    the return 1.14d's code gives on that path. UI/inv.cpp defines its own `va_start` (C4005): drop it, use
    <stdarg.h>'s. SKILLS/Skills.cpp:1121 narrows int to unsigned int in a brace initialiser (C4838).
    UNIT/UnitSnd.cpp:209, 211 `extern` on a struct definition with no variable (C4091).
  - **D2Common:** DATATBLS/MonsterTbls.cpp:688 redefines `D2_ASSERT` (C4005): one definition, in one header.
  - **D2Direct3D:** Src/d3dSprite.cpp `D3DSPRITE_DrawSpriteQuad` can end without a return value (C4715).
    Src/d3dFloorCache.cpp:41 redefines `RELEASE` (C4005).
  - **D2Game:** GAME/SCmd.cpp `D2GAME_PACKETS_SendPacket0xAE` ends without a return after the failed size
    assertion (C4715). MONSTER/MonsterUnique.cpp `MONSTERUNIQUE_UMod8_Resistant` likewise (C4715).
    `D2_MIN`/`D2_MAX` redefined in SKILLS/SkillAss.cpp:342-344 and SKILLS/Skills.cpp:441-443,
    `EVENTTYPE_REMOVESTATE` in SKILLS/Skills.cpp:437, `UNITFLAG_TARGETABLE` in OBJECTS/ObjMode.cpp:464,
    `EVENTTYPE_STATREGEN` in PLAYER/Player.cpp:577 (C4005): one definition each. Quests/a1q4.cpp:1253 a type
    qualifier twice (C4114). GAME/Game.cpp:2075 `sprintf("~%d", szGameName, 0)` prints an address: very likely
    1.14d's own code, keep it, just don't "fix" it.
  - **D2Win:** Src/D2WinFont.cpp:137-139 redefines `D2_MAX`/`D2_MIN` (C4005).
  - **Fog:** Unknown_00401DF0.cpp:321, 324, 362 `%p` given an unsigned long (C4477): same output on x86, only
    matters for 64-bit (M7).
  - **Storm:** SOURCE/SCOMP.CPP and SOURCE/SFILE.CPP call the PKWARE routines by placeholders
    (`sub_006B01B0_Explode`, `sub_006B0870_Implode`) with two different declarations: their names are
    `explode` and `implode` (PKWARE DCL's API), one declaration in a header. The engine answers to both names
    meanwhile (Source/Storm/pklib/codex_names.cpp).
- 2026-11-27 17:00 PT, question for the user (item 2, parked; answered 17:30, see Status): the PKWARE test
  against data the original library compressed needs the user's own MPQs. Could the user attach one or two (d2speech.mpq is small; any
  of d2data/d2exp/d2char will do), or run `pklib_test.exe d2data.mpq d2exp.mpq` from the build in their
  Diablo II folder and paste the output? Nothing from them goes into the repo.

- 2026-11-27, question for the user (answered 17:30, see Status): I need the user's 1.14d Game.exe in the
  sandbox for Codex's tools (linkdebt.py for item 3, shortdata.py for item 4) and to check 16 data bytes.
  My request for access to ~/Iblis-Codex and ~/Desktop/Diablo 2 archives on the PC was declined by the
  app's approval check, not by the user. Could the user attach Game.exe to the chat, or approve folder
  access to the folder that holds it? Nothing from it goes into the repo.
- 2026-11-27, item 0: 16 bytes of Codex main's data plan were in no record of the f835c02 plan, so the
  engine's data didn't have them; written as 0 in PR #1, to check against Game.exe:
  gaQuestTable[0] bytes 0-7 (0x00723F30) and gatControlTemplates[282], [284] .nFlags (0x0070C204,
  0x0070C264). In Codex main's plan, 35 files list an `include` that isn't the file's own
  (e.g. BnDownload.cpp lists BnDownload_00520B30.inc but includes BnDownload.inc) - stale plan
  entries after the file merges, worth a fix in Codex.

## Status

- 2026-11-29 05:13 PT: check-in. #44 merged. Ready: #45. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3; Codex keeps merging copies itself: 290 -> 220).
- 2026-11-29 04:31 PT: check-in. #44 brought up to #535. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-29 03:49 PT: check-in. No new Codex merge (main #534). Ready: #44. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-29 03:16 PT: check-in. #43 merged. Ready: #44. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-29 02:35 PT: check-in. #43 brought up to #533. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-29 01:53 PT: check-in. No new Codex merge (main #532). Ready: #43. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-29 01:21 PT: check-in. #42 merged. Ready: #43. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-29 00:40 PT: check-in. #41 merged. Ready: #42. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-28 23:59 PT: check-in. #41 brought up to #530. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-28 23:18 PT: check-in. #40 merged. Ready: #41. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-28 22:36 PT: check-in. #40 brought up to #528. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-28 21:54 PT: check-in. #39 merged. Ready: #40. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-28 21:12 PT: check-in. #39 brought up to #526. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3; Codex is now merging the copies itself: 385 -> 306).
- 2026-11-28 20:30 PT: check-in. #38 merged. Ready: #39. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-28 19:48 PT: check-in. Ready: #38. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-28 19:06 PT: check-in. No change: engine at Codex #523, nothing Ready. Waiting: d2exp.mpq (R2), the answer on the duplicate-copies proposal (R3).
- 2026-11-28 18:51 PT: check-in. #37 merged (engine at Codex #523: 652 unresolved, 385 defined twice, 110 interface refusals). Nothing Ready. Still waiting: d2exp.mpq (R2) and the answer on the duplicate-copies proposal (R3).
- 2026-11-28 18:35 PT: check-in. #37 brought up to #523. Still waiting: d2exp.mpq (R2) and the answer on the duplicate-copies proposal (R3).
- 2026-11-28 17:53 PT: check-in. #35, #36 merged. Ready: #37. Still waiting: d2exp.mpq (R2) and the answer on the duplicate-copies proposal (R3).
- 2026-11-28 17:11 PT: check-in. Ready: #35, #36. Still waiting: d2exp.mpq (R2) and the answer on the duplicate-copies proposal (R3).
- 2026-11-28 16:26 PT: check-in. #33 merged. Ready: #34. Still waiting: d2exp.mpq (R2) and the answer on the duplicate-copies proposal (R3).
- 2026-11-28 15:45 PT: check-in. #32 merged. Ready: #33. Still waiting: d2exp.mpq (R2) and the answer on the duplicate-copies proposal (R3).
- 2026-11-28 15:03 PT: check-in. #32 brought up to Codex #518. Still waiting: d2exp.mpq (R2) and the answer on the duplicate-copies proposal (R3).
- 2026-11-28 14:19 PT: check-in. #31 merged (docs/ARCHITECTURE.md, the gates). Ready: #32 (sync to #517). Waiting: the user's d2exp.mpq (R2 data tables) and the coordinator's answer on the duplicate-copies proposal (R3). Codex main still #517.
- 2026-11-28 13:17 PT: back on the engine (the user, 12:25 PT). Codex: closing note posted in Codex lanes/lane14.md; scaffolding-9 and -10 Ready there, nothing else in flight. 6b: PR #29 syncs to Codex b410b24 (#515): 819 unresolved (913), 396 duplicates, 2,675 aliases, 117 calling-interface refusals (1 new, for Codex lane 12). R1: the crt replay case runs every runtime function the game calls against the user's stock Game.exe; 4 differed (strncmp, _strnicmp, strtol/strtoul on negative overflow, printf float formats); engine replacements match the stock results; PR after the full build.
- 2026-11-28 01:30 PT: 6b: PR #20 syncs to Codex 0fc52e3 (#502); codex_sync.py --game fills bytes new plan records need from the user's Game.exe (31 files; all 1,809 Game.exe-rendered records verbatim). 538/538 compile, 48 warnings; 2,807 aliases, 1,068 unresolved. Main work is on Codex (lanes/lane14.md on coord).
- 2026-11-27 22:50 PT: board check. #17, #18 merged. Codex main moved to 16572ad (#499): 6b in PR #19. Clean;
  1,693/1,693 data records against Game.exe; 538/538 compile. Aliases 2,794 (23 dropped out, 10 new table
  entries, checked). Unresolved 1,222 (-2, none new, so nothing new for 6c); calling-interface refusals 149
  (-2). Replay: rng/bitbuf/startup identical; sfile still waits on Storm's caller globals (lane 11).

- 2026-11-27 22:10 PT: board check. Codex main moved to 3f6ca97 (#498): 6b in PR #18, stacked on #17 (still
  open; merge #17 first). Clean; 1,693/1,693 data records against Game.exe; 538/538 compile. Aliases
  regenerated: 26 replaced by 26 after Codex renames, checked by address. Unresolved 1,224 (unchanged), so
  nothing new for 6c. Replay: rng/bitbuf/startup identical; sfile still waits on Storm's caller globals.

- 2026-11-27 21:30 PT: board check. #15, #16 merged. Codex main moved to baf537f (#497): 6b in PR #17. Clean;
  1,693/1,693 data records against Game.exe; no stale include entries left in Codex's data plan. 538/538 compile.
  Aliases regenerated (2,807: 12 dropped out, 2 new, both path-function table entries, checked). Unresolved 1,224
  (-14, none new). 6c: nothing new to post. Replay: rng/bitbuf/startup identical; sfile still waits on Storm's
  caller globals (lane 11, 21:20 entry).

- 2026-11-27 21:20 PT: 6d, PR #16: replay case sfile. Stock 1.14d's Storm reads the user's d2data.mpq in the
  oracle (listfile + 470 files). The engine's Storm (with the aliases and the open explode) reads the listfile
  and the first six files identically, then stops on Storm's unsourced caller globals (Findings, lane 11).
  rng/bitbuf/startup still identical. Open: #15 (sync to #496), #16.

- 2026-11-27 20:55 PT: board check. #14 (item 6) merged. Codex main moved to 89e75a2 (#496): 6b in PR #15, the
  first sync with aliases: regenerated from a link without them (2,817; 15 dropped out as Codex fixed them, 1 new,
  checked). Unresolved 1,238 (4,055 without aliases); 538/538 compile; data 1,693/1,693 against Game.exe. Next:
  the replay harness's level 2 (oracle side first; the engine side links the libraries with the aliases).

- 2026-11-27 20:30 PT: item 6 in a PR from lane14/link-aliases-v2 (the old lane14/link-aliases holds the 18:00
  proposal, and rewriting a pushed branch isn't allowed here). At Codex b186d24: 2,831 aliases, gated by calling
  interface; unresolved symbols 4,072 -> 1,241; duplicates unchanged (408). The exe does not link yet. 151
  references refused as interface disagreements, the 31 checked by hand, and the rest sorted by lane: all under
  Findings. Next: the replay engine side on top of this once it's in, and 6b when Codex moves.

- 2026-11-27 19:20 PT: board check. #8-#11 merged. #9 was merged at its first commit, so its two later commits
  (replay level 1 + bitbuf, and the level 2 notes) are in PR #12. Codex main moved to b186d24 (#495): 6b in
  PR #13, clean, 1,693/1,693 data records match Game.exe; 538/538 compile; link 4,072 unresolved (-68).
  Open: #12, #13. Waiting on the item 6 question (Findings, 19:45 entry) for the replay's engine side.

- 2026-11-27 19:30 PT: 6d continued in PR #9 (new commit): the oracle's level 1 (Game.exe's own C runtime
  started by its entry point, the case taking over at WinMain), cases bitbuf (BITMANIP_*, the .d2s checksum)
  and startup; rng, bitbuf, startup all identical against the user's 1.14d. Open: #8, #9, #10, #11. Next:
  REPLAY level 2 (Storm + MPQs, D2Lang, data tables) toward drlg, and 6b when Codex moves.

- 2026-11-27 19:45 PT: board check. No new answers. Codex main moved to 0bf13c4 (#494): 6b in PR #11 (stacked
  on #10), clean, data checked against Game.exe again (1,693/1,693). 538/538 compile; link 4,140 unresolved
  (-58). Open: #8, #9, #10, #11.

- 2026-11-27 19:00 PT: board check. Codex main moved to 19eef12 (#493): 6b in PR #10, clean, and checked
  against Game.exe this time: all 1,693 records Codex renders from the user's Game.exe are identical in the
  engine's copy. 538/538 compile, same warnings; link 4,198 unresolved (pool retyping part way, posted for
  lane 12). Open: #8, #9, #10.

- 2026-11-27 18:45 PT: 6d in PR #9: docs/REPLAY.md (design: two runners, the oracle maps the player's stock
  Game.exe in-process and calls 1.14d at its addresses; cases rng -> C runtime/Fog -> tables -> drlg -> drops
  and save) and tools/replay/ with the first case: rng, 2,169 lines identical between stock 1.14d and the
  engine (MSVC 19.44 under wine, the user's install). Open: #8 (PORT_LINK.md at 7442280), #9. Item 6
  proposal parked under Findings. Next unless told otherwise: 6b when Codex main moves; REPLAY level 1
  (Game.exe's C runtime init in the oracle) toward the drlg case.

- 2026-11-27 18:20 PT: 6b follow-up in PR #8 (PORT_LINK.md at 7442280; duplicates now told apart by symbol
  type: 84 duplicate globals, as Codex finds, and 324 duplicate functions). 6c posted under Findings (by lane,
  plus the 172 no_address symbols by file). Starting 6d (docs/REPLAY.md, tools/replay/).

- 2026-11-27 18:00 PT: waiting on the coordinator. Open: #6 (link report + PKWARE MPQ test), #7 (sync to
  7442280). Item 6 proposal above. Codex's linkdebt.py and build now run in this sandbox (MSVC 2005 SP1 + CRT
  fetched by setup.py), so lane 14 can produce LINK_DEBT.json or shortdata.py output on request.

- 2026-11-27 17:50 PT: 6a done (see the 17:30 line). 6b: PR #7 syncs to Codex 7442280 (#492), clean (every
  old record re-renders, no missing bytes). Still 538/538 compile, same 59 warnings; the link has 4,193
  unresolved (was 4,274), 7,345 references (was 7,444), interior 46 -> 9. #6 (link report, carrying the
  PKWARE MPQ-test commit) is still open; I'll refresh PORT_LINK.md after it's in. Next: wait for the next
  Codex round or the coordinator's go on items 6-8.

- 2026-11-27 17:30 PT: the user gave access to their install (D:\Diablo II); Game.exe is the 1.14d one
  (SHA-256 631066c1..., as Codex expects). The three parked checks are done:
  - The 16 bytes PR #2 wrote as 0 are 0 in Game.exe. No change.
  - PKWARE (PR #3, commit 5702c76): on d2data.mpq and Patch_D2.mpq, 8,497 files the original library
    compressed (330 MB) explode to their exact sector sizes; the 1,339 the encrypted (listfile) names in a
    checkable format (data tables, string tables, DC6) are well-formed; all pass with MSVC 19.44 and g++. The
    archives carry no (attributes) CRCs. The stack (#4-#6) was merged forward to carry it.
  - DLL imports (PR #5): binkw32/SmackW32 export decorated names (_BinkOpen@8), ijl11 undecorated; the stub
    import libraries record exactly these.
  Game.exe is now in the sandbox for Codex's tools (linkdebt.py, shortdata.py) when items 6-7 come up.

- 2026-11-27 17:35 PT: queue items 1-5 all in PRs, merge in order #2, #3, #4, #5, #6 (#1 superseded by #2).
  #6 = item 5, docs/PORT_LINK.md: the modern link fails with 4,274 unresolved symbols (the linker's count) and
  407 duplicates, 7,444 references once per symbol and file; by linkdebt category: type 2,593, placeholder
  1,799, unsourced data 1,282, local copies 709, ident 346, duplicate data 315, no address 235, renamed 117,
  interior 46, CRT 2, import 0. tools/link_report.py remeasures after each sync. Parked: the 16 data bytes
  (Game.exe), the PKWARE run on the user's MPQs, and the Bink/Smacker/IJL export names (Game.exe or the DLLs).
  Nothing claimed; waiting for the coordinator's next items or a sync.

- 2026-11-27 17:00 PT: on the new queue. PR #2 replaces #1 (same tree, made by tools/codex_sync.py, which now
  drops the `// build:` markers itself: item 4; #1 can be closed unmerged). PR #3 pklib (item 2; the MPQ run is
  parked for the user's archives), PR #4 resources (item 3), PR #5 CMake + docs/PORT_COMPILE.md (item 1: all 538
  files compile; findings above). The stack merges in order #2, #3, #4, #5. Starting item 5, the link report.
  (Correction: my 17:40 status line below was 16:40 PT.)

- 2026-11-27 17:40 PT: item 0 done, PR #1 (Source/ = Codex main 09eccff; data carried over exactly without
  Game.exe, by inverting gendata's rendering, checked by re-rendering all 2,481 old records). Toolchain in the
  sandbox: msvc-wine, MSVC 14.44.35207, cl 19.44.35230 for x86, link 14.44.35230.0, SDK 10.0.26100.0, under
  wine 11.0 (Ubuntu's wine 9.0 crashes on this kernel). Starting item 2.
- 2026-11-29: #538 sync up as PR #46. New refusal for lane 12: D2Client GAME/Record.cpp declares FAULT_ExchangeRecordHandler (0x005173D3) __stdcall, definition is __fastcall. R2 still waits on d2exp.mpq; R3 duplicate-copies proposal still open.
- 2026-11-29 06:34 PT: #539 sync up as PR #47. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 07:12 PT: #541 sync up as PR #48. R2 waits on d2exp.mpq (uploads still hold only d2data, d2sfx, Patch_D2); R3 duplicate-copies proposal still unanswered.
- 2026-11-29 07:51 PT: #542 sync up as PR #49. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 08:28 PT: #543 sync up as PR #50. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 09:05 PT: #544 sync up as PR #51. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 09:42 PT: #545 added to PR #51 (still open). R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 10:20 PT: #546 sync up as PR #52. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 10:58 PT: #548 sync up as PR #53. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 11:35 PT: #549 sync up as PR #54. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 12:13 PT: #550 sync up as PR #55. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 12:50 PT: #551 sync up as PR #56. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 13:28 PT: #552 added to PR #56 (still open). R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 14:05 PT: #553 sync up as PR #57. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 14:45 PT: #554 sync up as PR #58. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 15:22 PT: #555 sync up as PR #59. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-29 15:54 PT: no Codex merge since #555; PR #59 open for review. R2 waits on d2exp.mpq; R3 duplicate-copies proposal still unanswered.
- 2026-11-30 01:31 PT: new brief from the user (loop steps 1-6). #561 synced (PR #60), findings posted to Codex coord, PORT_PLATFORM.md up (PR #61). Next: link-to-zero triage (what only an engine alias or shim can fix), replay cases (drops, combat, AI, packets, save) as far as they go without d2exp.mpq. R2 drlg still waits on the user's d2exp.mpq.
- 2026-11-30 02:28 PT: the user (01:35 PT): lane 14 makes the link fixes itself, in Codex (the one place game source is fixed), not the other chats. Claimed the 77 on Codex lanes/lane14.md; **lane14/abi-1 Ready on Codex** (17 declarations, VERIFIED, all units equal, audit and linkdebt flat); engine PR #62 (40 of the 77 bound as ABI-identical). Next: the 37 left in Codex (return-value passthroughs and callbacks, register reads, push-sharing pairs, struct-by-value sizes), then no-address declarations and duplicates.
- 2026-11-30 03:49 PT: Codex **lane14/abi-2** and **lane14/abi-3** Ready (stacked on abi-1; each VERIFIED, all 507 units equal, borrowed code 0 B, audit guard flat, linkdebt 5,546 -> 5,521 across the three). Engine PR #62 now also proves a register argument dead from the engine's own object (2 more pairs). Measured on a scratch engine build at Codex abi-3 with PR #62: **interface refusals 77 -> 8, unresolved 398 -> 329**, defined twice 203. The 8: four structs passed by value (argument sizes unknown to the check), BNDOWNLOAD_InitCipherKeys x2 (EDX unused but behind a branch and a call), and two real 1.14d oddities where a caller never sets a register its callee reads (SCMD_ShowPopUpText -> D2Win_10130_DrawFramedTextEx, sub_005776E0 -> ITEMS_Duplicate).
- 2026-11-30 04:32 PT: PR #62 extended (struct-by-value sizes from the source's definitions; register liveness along every path, callees read by convention). Measured at Codex abi-3: **interface refusals 2** (both unreachable 1.14d calls, documented in PORT_LINK.md), **unresolved 323**, defined twice 203. Codex **lane14/addr-1** Ready (27 address markers on no-address declarations, VERIFIED, all units equal). Next: the duplicate definitions (an engine link step folding byte-identical copies as COMDAT any, reporting the rest), then the remaining no-address names.
- 2026-11-30 04:59 PT: **PR #63**: identical copies of one function folded at link time (tools/dup_report.py compares the engine-compiled copies; tools/comdat_any.py marks their COMDATs select-any before archiving). Measured at Codex addr-1: **defined twice 203 -> 64** (139 folded), **unresolved 299**, interface refusals 2. Left: 44 symbols whose copies differ and 12 data duplicates (Codex fixes, next), the no-address names, and the unsourced data.
- 2026-11-30 05:36 PT: PR #63 extended: copies that differ from the one Codex places (units.json) are dropped at object level (the copy goes local, a new external of the same name takes its relocations; proved on a toy with MSVC link). Measured at Codex addr-1: **defined twice 203 -> 36**, unresolved 299, refusals 2. Codex **lane14/dup-1** Ready (two functions that shared a D2MOO name renamed; VERIFIED, linkdebt 5,521 -> 5,504). Left in duplicates: 14 differing copies with no placed definition (header-inline destructors, emit helpers, D2ListStrc's two constructors), 12 data, 8 other.
- 2026-11-30 06:20 PT: Codex **lane14/dup-2** Ready (17 globals defined in two files: one definition each; VERIFIED, linkdebt 5,504 -> 5,499). PR #63 extended (placed copy found by address too; C names). Measured at Codex dup-2: **defined twice 203 -> 6**, **unresolved 299**, interface refusals 2. Next: the 299 unresolved (unsourced data 140 first).
