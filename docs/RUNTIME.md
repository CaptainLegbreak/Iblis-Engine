# The C runtime (R1)

The stock 1.14d `Game.exe` carries its own C runtime: Visual C++ 2005's static libcmt, linked into the program.
The engine is built with Visual Studio 2022 and links that compiler's runtime (the static UCRT and vcruntime). Where
the two runtimes give different results on what the game passes them, the engine would play differently from 1.14d.
This page lists every runtime function the game's code calls, says what was tested and how, and what the engine does
where the results differ.

How it was tested: the replay harness's `crt` case (`tools/replay/crt_case.cpp`, docs/REPLAY.md) calls each function
on the same inputs twice. The oracle calls the stock `Game.exe`'s own libcmt at its 1.14d address (addresses from
Iblis Codex's link map, in `tools/replay/crt_points.h`), after Game.exe's own runtime has started as at a stock start.
The engine runner calls the engine's runtime, as the game's code compiled by VS 2022 reaches it (`engine_crt.c`, with
the engine's options). Results are printed exactly: integers in hex, doubles as their bits, strings and buffers byte
for byte. The intrinsic helpers the compiler calls (`__CIsin` and the rest, `__ftol2`, the 64-bit arithmetic) are
called through thunks with their own register conventions.

    replay_oracle.exe --game "C:\Games\Diablo II\Game.exe" --case crt > oracle.txt
    replay_engine.exe --case crt > engine.txt
    python tools\replay\compare.py oracle.txt engine.txt

Measured on the user's 1.14d `Game.exe`, MSVC 14.44 under wine, on a CPU with SSE2 (so 2005's math functions take
their SSE2 paths, as on any machine the game runs on today): 131,174 lines; after the engine's replacements below,
identical except the 10 lines listed under "What still differs".

## The functions the game calls

From the game's objects (Iblis Codex's 534 objects, every undefined symbol that the link resolves into a libcmt
object): 138 runtime symbols. They fall into these groups.

| Group | Functions | Where the game uses them | Tested | Result |
|---|---|---|---|---|
| Float-to-integer | `__ftol2_sse` (20 objects: D2Game Items, ItemMode, SUnitDmg; D2Common Env; D2Client; D2CMP; Fog Excel), `__ftol2` (Storm) | Every `(int)` of a float or double: damage, item and environment arithmetic | 6,563 values: specials (±0, ±inf, NaN, denormals), ±2^31, 2^32, ±2^63, halves, 4,000 random magnitudes 2^-40..2^40, 400 random bit patterns | Identical |
| x87 math | `__CIsin`, `__CIcos` (D2Common Env.cpp: the day cycle's light angle), `__CIsqrt` (D2CMP, D2Client, D2Sound), `__CIpow` (Fog Excel's gamma tables, D2Sound), `__CIlog`, `__CIlog10` (D2Sound), and the cdecl `sin`, `cos`, `sqrt`, `pow`, `log`, `log10`, `floor` (Fog) | Lighting angles, sound volume, gamma ramps | Each on 6,542 inputs: specials, quarter steps -10..10, 2,049 angles over 0..2π as Env.cpp passes them, 4,000 random magnitudes, 400 random bit patterns; `pow` also on every input `EXCEL_BuildGammaTable` gives it (gamma 1..400, 2..1,024 entries) and 4,100 more pairs | Identical, the intrinsic and the cdecl form alike |
| 64-bit integers | `__alldiv`, `__allmul`, `__allrem`, `__aulldiv`, `__alldvrm`, `__aulldvrm`, `__allshr`, `__aullshr` (D2Common Units, D2Game Clients, Task, MissMode, MonsterMode, MonsterUnique, PlrModes, PlrTrade, SkillAss, SkillNec; Fog; Storm SBig) | Frame counters, experience, gold, Storm's big numbers | 8,089 pairs (edges ±2^31, ±2^63, and random values of every width) and 408 shifts | Identical |
| Sorting, searching | `qsort` (D2Common ItemTbls: stat descriptions by priority, gamble.txt; Fog; D2Launch), `bsearch` (D2Lang) | Equal keys keep an order of the algorithm's own, which the game then uses | 289 sorts of 0 to 1,000 records of 12 bytes with many ties, comparators shaped like the game's (priority with ties), and all-equal keys; 103 searches | Identical |
| Random numbers | `rand`, `srand` (Bnclient, D2BNClient, D2Multi, D2Sound) | Battle.net, chat, sound variation. Gameplay rolls go through the game's own seed (`SEED_*`, the `rng` case), not `rand` | 8 seeds × 64 values | Identical |
| Memory | `memcpy`, `memmove` (on overlapping data: D2Common PathWF, StatsEx, D2Game MonsterRegion, Storm SMEM, Fog), `memset`, `memcmp` | Path and stat lists shifted in place | Every size 0..40 at every overlap -9..+9, both functions; memset at 4 alignments | Identical (both runtimes' `memcpy` on x86 copies overlapping data as `memmove` does) |
| Strings | `strcmp`, `_stricmp`, `strncmp`, `_strnicmp`, `strlen`, `strncpy`, `strncat`, `strchr`, `strrchr`, `strstr`, `strpbrk`, `strcspn`, `strtok`, `_strlwr`, `_strupr`, `_strrev` | Names, file paths, txt keys, Storm's `SStrCmp`/`SStrCmpI` (which return the value on) | 38 strings (ASCII, upper/lower, bytes ≥ 0x80) against each other at lengths 0..4, every character search, 7 tokenizer inputs | **Differed: `strncmp`, `_strnicmp`** (below); the rest identical |
| Characters | `tolower`, `toupper` (-200..399), `isspace`, `isdigit`, `isalpha`, `isalnum` (-1..255) | Parsing txt files and commands | Every value | Identical |
| Text to numbers | `atoi` (D2Common txt loading, Main, D2Client, D2Multi, D2Launch), `strtol`, `strtoul` (Storm SCMD and SREG, D2BNClient, D2Client), `sscanf` (Fog, D2Client, D2Launch) | Txt columns, command lines, registry values, addresses | 34 inputs (signs, whitespace, prefixes, every overflow edge) in bases 0, 10, 16, 8, 2, 36; `sscanf` `%d`, `%x`, `%d%s`, dotted addresses | **Differed: `strtol`/`strtoul` on overflow of a negative number** (below); `atoi`, `sscanf` identical |
| Numbers to text | `sprintf`, `_snprintf`, `vsprintf`, `_vsnprintf`, `_itoa`, `_ultoa`, `_i64toa`, `_ui64toa` | Names and messages; the game reads back none of the floating-point text (its only float formats are the `%.2f`/`%3.2f` cache statistics in D2Client's debug overlay) | 23 integer formats × 14 values, string formats, 11 float formats × 26 values, 2,000 random doubles, truncation at every length | **Differed: floating-point formats** (below); integer and string formats identical |
| Not compared | `exit`, `atexit`, `_purecall`, the exception-handling and security-cookie helpers, `_chkstk`, `malloc`/`free`/`realloc`/`calloc`, the file functions (`fopen` … `fflush`, `_wfopen`, `_fullpath`), `_time32`/`_time64`/`_localtime64_s`, `_beginthreadex`, `_set_se_translator` | Process exit, errors, memory and files: results are handles, addresses or times, not values the game computes from its inputs | — | Behaviour is the operating system's; covered by the boot test (R3) |

The floating-point environment the runtime starts the game with is the same on both sides: control word `027F`
(53-bit precision, round to nearest, all exceptions masked). The engine builds the game's code for the x87
(`/arch:IA32`), as the original was.

## What differed, and what the engine does

`Source/Runtime/runtime2005.cpp` holds the engine's versions. Every game source file is compiled with
`Source/Runtime/runtime2005.h` forced in (`/FI`), which renames the game's calls to them; the runtime libraries keep
their own copies for their own use. `tests/runtime2005_test.cpp` checks each against the stock runtime's results.

- **`strncmp`**: 2005 returns the difference of the first differing bytes (`strncmp("", "a", 1)` is -97); VS 2022
  returns -1, 0 or 1. Storm's `SStrCmp` returns that value to its callers.
- **`_strnicmp`**: the other way round: 2005 returns -1, 0 or 1 of the lower-cased bytes; VS 2022 returns their
  difference.
- **`strtol`, `strtoul`**: when a negative number overflows, 2005 negates the clamped value (`strtoul("-2147483648",
  0, 16)` is 1); VS 2022 returns `ULONG_MAX`. The engine's versions are 2005's algorithm.
- **Floating-point formats of `printf`**: VS 2022 rounds exactly and writes two-digit exponents (`%.2f` of 0.125 is
  `0.12`, `%e` of 1 is `1.000000e+00`); 2005 rounds the decimal digits half up and writes three-digit exponents
  (`0.13`, `1.000000e+000`). The UCRT's legacy printf options give 2005's results; the engine sets them before
  `main` for the C++ files (`runtime2005.cpp`) and the C files (`runtime2005_c.c`).

## What still differs

Ten lines of the 131,174, none of them anything the game does:

- `%hhd` (3 lines): 2005 doesn't know the `hh` size and prints the full int; VS 2022 prints a char. No format
  string in the game uses `hh`.
- `%f` of numbers of 1e17 and more (6 lines): 2005 prints 17 significant digits and then zeros, VS 2022 every
  digit. The game formats no float that large (its only float formats print cache sizes in KB).
- The x87 status word at the end of the run (1 line): 2005's math sets the sticky underflow flag on inputs where
  the engine's doesn't. The flags are masked and the game never reads them (no `_statusfp`, `_clearfp` or `_controlfp` anywhere in its code).

What this case doesn't cover: the code the compiler generates for the game's own arithmetic (evaluation order,
x87 spills, constant folding) is VS 2022's in the engine and VS 2005's in 1.14d. That is what the replay cases of
R2 (map generation, drops, combat, a skill, a save) compare, on the game's own functions.
