# Platform plan: 64-bit, the platform layer, deterministic maths

Design only: no code is written from this until G1 (link) and G3 (replays) hold (docs/ROADMAP.md). It plans M3
(the SDL 3 platform layer, for Iblis Engine) and M7 (64-bit, ARM, Linux and macOS: the raw 64-bit port and Iblis
Engine, each a separate build, §1) so the work Codex is doing now (naming
structures, one declaration per function) is used for them, and so nothing done before then makes them harder.

Counts below are measured on Codex ce6a7ea (#561), from the engine's synced Source/ and from the import table of
the user's Game.exe.

## Principles

1. **Gameplay doesn't move.** Every step keeps M2's replays identical against stock 1.14d. A platform change that
   moves a replay is a bug in the change, not a new baseline.
2. **One seam per subsystem, at the seam 1.14d already has.** The game already talks to its renderers through a
   table of function pointers, to sound through D2Sound, to files through Storm, to the network through Fog's
   sockets and D2Net. The platform layer replaces what sits behind those seams; the game code above them stays a
   copy of Codex.
3. **Codex stays byte-exact.** Anything a platform needs that changes game source (a pointer kept in an `int`, a
   struct with a pointer that goes into a packet) is posted for the Codex lanes as a source fix that leaves the
   2005 build byte-identical, as the compile and link fixes are now. Engine-only code (the platform layer, the
   runtime replacements) lives in engine folders.
4. **Behind a switch until proven.** The Win32/DirectX path stays buildable next to the SDL path until the SDL
   path passes the same replays and M1's manual check.

## 1. What 64-bit needs

**Three separate builds** (the user, Nov 30 2026):

| Build | What it is | Measured against |
|---|---|---|
| **32-bit port** | 1.14d's code from Codex as a 32-bit Game.exe, 1:1 with stock (M1). The reference. | stock 1.14d, directly (the replay oracle loads stock into the same process) |
| **Raw 64-bit port** | The same game code built for x64, nothing added: same game, same rules, 64-bit. | the 32-bit port's replay goldens (= stock's) |
| **Iblis Engine** | Its own thing: the engine the Iblis mods run on (the platform layer, the new renderer, options, mod support). | stock's goldens for anything that claims 1.14d behaviour |

Each has its own CMake project, build directory and CI job; none waits on, carries or can break another. The 32-bit
port stays x86 only and keeps its link lists (`cmake/comdat_any.txt`, `link_*.txt`, `link_aliases.cpp`) to itself.
What they share is only:

- **Game source:** all take `Source/` from Codex through tools/codex_sync.py. A fix either 64-bit build needs goes
  into Codex under Codex's rules (the 2005 build stays byte-identical), so the 32-bit port compiles the same bytes
  either way.
- **The replay cases and goldens** from stock 1.14d.

Note for the raw 64-bit port: 1.14d's video, sound and graphics libraries (binkw32.dll, SmackW32.dll, glide3x.dll,
and D2DX) are 32-bit DLLs a 64-bit process cannot load, so even the raw build needs 64-bit replacements behind the
same seams (§2); those are the first pieces it shares with Iblis Engine's platform layer, as code each build
includes, not as a dependency between builds.



1.14d assumes 4-byte pointers throughout. Three kinds of change, in order of risk.

### 1a. Pointer-width structures

Most structures hold pointers (units, rooms, paths, inventories, the stat lists). On x64 they grow and every
offset after the first pointer moves. That is fine for structures that live only in memory, **if** nothing
depends on their size or offsets:

- **Size and offset checks.** Codex's byte-exact build is the reference for every 32-bit layout. Plan: Codex
  generates `static_assert(sizeof(...) == n)` / `offsetof` checks for the 32-bit build only, from its own data
  (they are true by construction there), so a layout change that breaks 1.14d is caught at compile time in both
  repositories. The 64-bit build skips them for in-memory structures and keeps them for wire and file layouts (1c).
- **Code that does arithmetic on layouts:** `(char*)p + 0x2C`-style field access, `sizeof` used as a constant
  in data tables, memcpy of whole structures between a pointer-holding struct and a buffer. Found by the audit
  below; each becomes a named field access in Codex.
- **Pointer arrays treated as integer arrays** (the data-cluster pattern: code reaching across neighbouring
  globals, docs/PORT_LINK.md `interior`). These are G1 work already; fixed by then.

### 1b. Pointers kept in integers

Measured: about **200 casts** of a `p`-prefixed value to `int`, `unsigned int`, `DWORD` or `long` in the game
source, plus every place a pointer goes into a 32-bit field: event and timer custom parameters
(`nEventCustomParam`), Storm's handles, the `void*`/`int` user data of Fog's linked lists and hash tables, message
`LPARAM`/`WPARAM` handling in D2Win, and the callback tables whose entries are cast through `EventCallbackFunction`.

- **Plan:** a read-only audit (F7 in docs/ARCHITECTURE.md) over the synced source, run with each sync: every cast
  between a pointer and a 32-bit integer type, every 32-bit field assigned from a pointer, every function-pointer
  cast through an integer. Output: a list per Codex module, posted like the link findings.
- **Source fix (Codex):** `intptr_t`/`uintptr_t` (identical to `int`/`unsigned int` on the 2005 build, so
  byte-exact) for values that can hold pointers; a field that holds a pointer gets the pointer type. Where a
  32-bit field must stay 32-bit (wire, save), store a handle or index, never a pointer (1c).
- **Inline assembly:** 15 lines in 7 files (Fog's exception handling and system info, D2Hell's fault handler,
  both SCmd.cpp files, the automap). x64 MSVC has no inline assembly: each becomes an intrinsic or plain C++,
  and none of them is gameplay.
- **Calling conventions:** `__stdcall`, `__fastcall` and `__thiscall` mean nothing on x64 (one convention). The
  interface refusals G1 removes (docs/PORT_LINK.md) are the ones that would also break on x64; once they are 0,
  no new class of mismatch appears.

### 1c. Wire and file layouts: packets and saves

These must stay byte-identical across platforms (M7's check: saves identical across platforms; a 64-bit client
plays against a 32-bit one).

- **Packets:** 29 headers with `#pragma pack` describe client/server messages. On x64 a packed struct with only
  fixed-size integer fields keeps its layout; one with a pointer, `long` (32-bit on Windows x64, 64-bit on Linux
  and macOS), `int` used for a size, or an enum (compiler-chosen size) does not. Plan: each packet struct uses
  fixed-width types (`uint8_t`, `uint16_t`, `uint32_t`), carries a `static_assert` of its 1.14d size on every
  build, and holds unit GUIDs (already 32-bit) rather than pointers. The packet replay case (REPLAY item 4)
  becomes the cross-platform check: the same scripted game's server messages, byte for byte, from 32- and
  64-bit builds.
- **Saves (.d2s):** written through BITMANIP's bit stream field by field, so the file layout doesn't depend on
  struct layout. What does: any header written with `memcpy` of a struct, checksums computed over a struct, and
  item records copied whole. Plan: the save round-trip case (REPLAY) runs on every platform and the file compared
  byte for byte with stock 1.14d's.
- **Data tables (.bin / .txt compiled):** read into structures whose layout matches the files. Those structures
  keep 32-bit fields and offsets; pointer fields that the loader fills after reading are kept out of the
  file-shaped part (a side table, or a pointer field rebuilt in a second pass), so the read layout is the same on
  every platform.
- **Storm's MPQ structures** (hash and block tables) are file layouts: fixed-width types, same rule.
- **`long`:** banned in wire and file structures (Windows LLP64 vs Unix LP64). `wchar_t` likewise (2 bytes on
  Windows, 4 on Unix): D2Lang's strings are 2-byte Unicode in memory and in packets (chat, names), so they become
  `char16_t`, never `wchar_t`.

## 2. The platform layer (M3)

Game.exe's imports, from the user's copy: KERNEL32 193 functions, USER32 61, GDI32 23, ADVAPI32 21 (registry and
service control), WS2_32 24, IMM32 11, CRYPT32 7, DDRAW 2, DSOUND 2, WINMM 1 (`timeGetTime`), binkw32 9, smackw32
6, ijl11 3, plus SHELL32, VERSION, PSAPI, WINTRUST and ole32. Glide (`glide3x.dll`) and Direct3D are loaded at
run time by their renderer modules; `dbghelp`/`imagehlp` by Fog's crash handler. The source declares about 280
distinct Win32 functions.

The layer is one library, `Source/Platform/` (engine-owned), with a small C interface per subsystem. SDL 3 is the
first implementation; the interface doesn't expose SDL types, so a console or web port could implement it again.

| Subsystem | 1.14d today | Seam the engine replaces at | Platform implementation |
|---|---|---|---|
| Video | D2Gfx picks one of four renderers (D2DDraw, D2Direct3D, D2Glide, D2Gdi), each a `D2GraphicsInterfaceStrc` of 54 functions (`pfInit`, `pfCreateSurface`, `pfStartDraw`, `pfEndDraw`, the cel, tile and shadow draws, gamma, palette) | A fifth implementation of that same interface | The Glide renderer's behaviour over SDL's GPU textures (§2a): indexed tiles and cels, palette and light in a shader, scaled once to the window. The draw routines are the game's own (D2CMP, D2Gfx); only the surface, palette and present move. The other four renderers stay in the Windows build until this one passes, then are retired |
| Window, messages | Win32 window, `WndProc`, D2Win's message hooks (`SMSGHANDLER_PARAMS`), IMM32 for IME | D2Win's message dispatch and D2Gfx's window creation | SDL window and events, translated into the message records D2Win's handlers already take, so the UI code above is unchanged. IME through SDL's text input |
| Input | `WM_KEY*`, `WM_MOUSE*`, `GetKeyState`, `GetAsyncKeyState`, cursor clipping | Same as above | SDL keyboard, mouse, and later gamepad (M4); key codes mapped to the VK codes the key config stores |
| Audio | D2Sound over DirectSound (primary and secondary buffers, 3D and EAX flags) | D2Sound's driver functions (buffer create, lock/unlock, play, stop, volume, pan, frequency) | SDL audio stream with a small mixer of the buffers D2Sound describes. EAX is dropped (setting off), as on any modern system |
| Files and MPQs | Storm's `SFile*` over Win32 file handles; game data read only through Storm | Storm's file I/O layer (open, read, seek, size, close) | Plain C file I/O for the MPQ containers; Storm's MPQ code (hash tables, decompression, the engine's own PKWARE routines) is unchanged. Path separators and case folding handled here |
| Movies | `binkw32` (9 imports) for the cinematics, `smackw32` (6) for older videos | The two import libraries the engine already links (PR #5) | An open decoder behind the same nine and six function names (FFmpeg's Bink and Smacker decoders, or libsmacker), so D2Win's cutscene code is unchanged; the player's own MPQs supply the files |
| Images | `ijl11` (3 ordinals) for JPEG screenshots | Same | A small JPEG/PNG writer |
| Time | `timeGetTime`, `GetTickCount`, `QueryPerformanceCounter`, `Sleep` | Fog's and D2Client's timing calls | `SDL_GetTicks`/`SDL_GetPerformanceCounter`; the 25 Hz tick stays the game's (docs/ARCHITECTURE.md §2) |
| Threads | `CreateThread`, critical sections, events, `Interlocked*` (Fog's async data loader, Storm, D2Net) | Fog's thread and lock wrappers, Storm's `SCritSect` | SDL threads, mutexes, conditions; `std::atomic` for the interlocked calls |
| Network | WS2_32 by ordinal (24), through Fog's socket wrappers and D2Net | Fog's `FOG_SOCKET_*` and D2Net's send/receive | SDL_net or plain BSD sockets (same API on all three systems). TCP/IP games first; Battle.net is out (Crossroads, M6) |
| Settings | Registry (`RegOpenKeyEx`, `RegQueryValueEx`, …) under `Diablo II` | Fog's and D2Launch's registry reads/writes | A config file next to the saves (TOML or INI), same keys and defaults |
| Crash handling | Fog's SEH filter, `dbghelp` minidumps, Fog's error dialogs | Fog's exception manager | Platform crash handler writing a log and a dump (F9) |
| Paths | `SHGetFolderPathA`, current directory | Fog's and D2Launch's path helpers | `SDL_GetPrefPath` for saves and settings, the install folder (the player's MPQs) found at first run (F8) |
| Not ported | Service control (ADVAPI32), `WinVerifyTrust`/CRYPT32 (signature checks on update files), PSAPI process info, the Warden module | — | Removed or stubbed: none is gameplay. Each removal listed in docs/DIFFERENCES.md |

### 2a. Presentation: the Glide look, scaled once

The goal for the engine's renderer is the best picture 1.14d itself gives, which is the Glide renderer's (and
D2DX's, which wraps it), not D2DDraw's. Nothing here changes what the game draws, only how it reaches the screen.

- **The Glide path's colour, not the palette path's.** Glide lights and blends in full colour: light falls off
  smoothly, transparent effects blend properly. D2DDraw and D2Gdi do both through the 256-colour palette, so light
  falls off in visible bands and transparency is dithered. The new renderer implements the Glide interface's
  behaviour (D2Glide's `D2GraphicsInterfaceStrc`, the same 54 functions) over SDL's GPU textures: tiles, cels and
  shadows uploaded as indexed textures, the palette and light applied in a shader, blends done by the GPU.
- **The game's frame at its real size, scaled once.** 1.14d draws 640×480 or 800×600. That frame goes straight to
  the window in one scale step, never through an intermediate resize. (D2R's legacy mode draws about 668×502,
  resizes it to 800×600, then again to the display; the 1.2× step in the middle makes pixels uneven and shimmer in
  motion. That is the mistake to avoid.)
- **Sharp bilinear for factors that aren't whole.** 800×600 to 1080 lines is 1.8×. A plain nearest-neighbour copy
  would make some pixels 2 wide and some 1. Instead: nearest-neighbour up to the next whole factor (2×, 1600×1200),
  then linear down to the window. Pixels stay even and crisp, and only their edges soften. Whole factors
  (e.g. 640×480 at 2× in 1280×960) use nearest-neighbour only.
- **Shape kept.** The default is 4:3 at its true shape with bars at the sides; nothing cropped, nothing stretched.
- **A pixel-perfect widescreen view, off by default.** 960×540 doubles exactly to 1920×1080 (and triples to 2880×1620,
  quadruples to 3840×2160). It shows a different slice of the world than 800×600, so it isn't 1:1 with stock and is
  an option, never the default.
- **The camera stays on whole pixels,** as 1.14d's does, so scrolling doesn't swim; the scale happens after.
- **Gamma and contrast** (the game's own settings) applied once, at the end, in linear-safe maths so the darks
  don't crush.
- **The window doesn't disturb the desktop.** A normal resizable window (or borderless full screen at the desktop's
  own resolution); the display mode is never changed, so other windows don't move.

Checked by screenshots: a fixed scene (the replay harness's level 4 game, a fixed camera) rendered by the engine
compared with the same scene through D2DX on stock 1.14d, at each scale.

**Order:** files and time first (the headless server, F4, needs only these and the network), then video and
input, then audio, then movies. Each step lands only when M2's replays pass and the M1 checklist passes by hand.

## 3. Deterministic floating-point maths across CPUs

The server's game logic must give the same results on x86 (x87 or SSE2), x64 and ARM64, and the same results as
1.14d.

### Where gameplay uses floating point

Measured in D2Game and D2Common: six files.

| Site | What | Risk |
|---|---|---|
| D2Game `UNIT/SUnitDmg.cpp` (party experience) | `(float)nExperience / (float)nLevelSum`, then scaled and cast to `int` | Rounding of a float product decides an integer experience value |
| D2Game `ITEMS/ItemMode.cpp` (3 sites) | `(float)nNew / nPrevious * nCurrent` rescaling a stat | Same |
| D2Game `ITEMS/Items.cpp` (drop chance) | `(double)nNoDrop / (nNoDrop + nChance)` raised per extra player | Decides item drops |
| D2Common `PATH/PathUtil.cpp`, `PathMisc.cpp` | path speed and radius as floats | Unit positions |
| D2Common `ENVIRONMENT/Env.cpp` | `cos`/`sin` of the day-night angle | Lighting only (client-visible, not server state) |

Plus the C runtime: float-to-int conversion (`_ftol2`), and `sprintf`/`strtod` where gameplay reads the result
(docs/RUNTIME.md lists them and checks each against 2005).

### Why it can differ

- **Intermediate precision.** The 2005 build is x87 with the precision control at 53 bits: an expression of
  `float`s is evaluated in double precision and rounded to `float` only when stored. SSE2 code (any x64 or ARM64
  build, and VS 2022 x86 unless `/arch:IA32`) evaluates `float * float` in single precision. Same source,
  different results.
- **Contraction.** A compiler may fuse `a * b + c` into one FMA instruction (one rounding instead of two). ARM64
  compilers do this by default.
- **Library functions.** `sin`, `cos`, `pow`, `exp` differ between C libraries and CPUs in the last bit.
- **Float to int.** `_ftol2` truncates; a different conversion path (or a rounding-mode change by a driver or a
  plug-in) changes it.

### Plan

1. **Pin the current build.** The engine builds `/arch:IA32` (x87, as 2005) for now, and the runtime replacements
   (docs/RUNTIME.md) already make the C library match 2005. M2's replays prove it.
2. **Make each gameplay site explicit, in Codex, byte-exact.** For each site above: write the operations at the
   precision 1.14d actually used (double intermediates, rounded to `float` where 2005 stored a `float`), with
   explicit casts. On the 2005 x87 build that compiles to the same bytes (Codex verifies); on SSE2/ARM64 it now
   computes the same values. Where an exact integer form exists (a ratio times an integer, then truncated), the
   integer form is used instead, checked against the float form over the whole input range in a test.
3. **No contraction:** `/fp:precise` (MSVC) and `-ffp-contract=off` (Clang, GCC) for the game libraries.
4. **Engine-owned transcendental functions** where gameplay needs them: a correctly rounded or table-based
   implementation shipped with the engine, checked against 2005's results on the inputs the game passes (the
   method docs/RUNTIME.md uses). The day-night `cos`/`sin` is client-only and can use the platform's.
5. **Pin the floating-point environment** at start and after any call into third-party code (drivers, audio):
   round-to-nearest, exceptions masked, and on x87 precision control at 53 bits.
6. **Check it:** every replay case runs on each build (x86 `/arch:IA32`, x86 SSE2, x64, ARM64) against the same
   golden outputs (F1); F2's per-tick state hash catches a divergence at the tick it happens. A new site using
   floating point in server code fails a source check in CI.

## 4. What Codex can start now

These are source-only changes that keep the 2005 build byte-exact and make M3/M7 cheaper. Each would be posted for
the Codex lanes once G1 is done, so they don't compete with it:

- Fixed-width types (`uint32_t`, `uint16_t`, …) in every packet and file-layout structure, with a size check
  (lane 1).
- `intptr_t` for the values the 64-bit audit finds holding pointers (lane 12, as a bulk pass).
- The six floating-point sites written with explicit precision (lane 13).
- The inline assembly (15 lines) as intrinsics or C++ (lane 13).
