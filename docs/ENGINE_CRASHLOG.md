# The engine's crash log

Fog's crash handler writes `BlizzardError\<time>\` reports, but some ends never reach it on 64-bit Windows: a fault
Windows swallows in a callback, a fast-fail, or a quiet `exit()`/`ExitProcess` on an error path. The owner's Tab
crash (Dec 2 2026) left no report and no Windows Application Error event, which points to a quiet exit.

`engine/platform/CrashLog.cpp` installs itself before `main` (a static object) and appends to `IblisCrash.txt` beside
the exe:

- `---- started, Game base …` at each start.
- Each error exception (code `0xC…`, any thread, first chance), with the faulting address and the stack unwound from
  its context (`RtlLookupFunctionEntry`/`RtlVirtualUnwind`). The game's own handlers still run afterwards.
- `exit()` (an `atexit` entry), `ExitProcess` and `TerminateProcess` on the process itself (the exe's imports point
  at logging versions), `abort()`, a CRT invalid parameter and a pure virtual call, each with the caller's stack.

- A hang: a visible window of the game's that Windows calls hung (`IsHungAppWindow`, no messages taken for 5 seconds)
  for 10 seconds running gets `not answering for 10 s` and every other thread's stack, the main thread marked
  `(main)`. Each thread is suspended only while its stack is read, and the lines are written once all are resumed. When
  the window answers again, `answering again after N s` follows, so a slow load shows apart from a freeze. At most 4
  hangs a run; a watching thread checks once a second.

Addresses are `module+offset`. For the game's own frames the offset is an RVA: add 0x140000000 and look it up in the
build's `Game.map`. A normal quit logs `exit()` from `__scrt_common_main_seh` and `ExitProcess(0)`. At most 16
entries are written a run.
