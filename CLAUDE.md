# Iblis Engine: rules for sessions working here

- This is Iblis Engine (README.md): the engine the Iblis mods run on, based on Iblis-64 (the 64-bit build of 1.14d;
  its 32-bit 1:1 port, dropped on 2026-12-05 and restored on 2026-12-06, comes here with each merge: x86/, built with
  -A Win32, untouched by the engine's patches). The port's work is done in Iblis-64 and pulled here with a merge of its main;
  the engine's own work (renderer, options, mods) is done here and never goes back. Native resolutions, the scaled
  HUD and the SDL platform layer moved down to Iblis-64 on 2026-12-05 (the owner's call; its x64/patches/0054 and
  engine/platform/SdlVideo.cpp, Settings.cpp): change them there.
- With every option at its default the game plays as 1.14d: the replay cases against stock 1.14d stay identical
  (docs/X64_REPLAY.md). Every addition is an option, listed in docs/DIFFERENCES.md.
- Iblis-Codex stays strictly the 1.14d source reconstruction (the owner's ruling): nothing from here goes into it.
- Source/ is a copy synced from Codex (through Iblis-64): don't hand-edit it. Changes to the game source are
  patches: the 64-bit port's in x64/patches/ (from Iblis-64; change them there), the engine's in engine/patches/,
  applied after them.
- Never commit Blizzard data: no game files, art, sound, video, MPQ/CASC contents, keys. Never commit build
  output.
- One PR per step, each with a "What was checked" section. Sessions may merge their own PRs once the checks pass
  (the owner's permission, Dec 1 2026).
- No C++ standard library in the game sources (x64/tree/Source, so every patch): no `<vector>`, `<unordered_map>`,
  `<string>` or the like. The Linux build compiles them in MSVC-compatible mode, where those headers fail (clang:
  `char16_t` undeclared). Use fixed arrays or the game's own allocators, and build for Linux before opening a PR
  (`bash tools/linux_build.sh`). The owner's ruling, Dec 9 2026, after 0178 and 0190 broke the Linux build.
- Patch numbers come in blocks, one per session (the owner's ruling, Dec 9 2026): 0200-0299, 0300-0399 and 0400-0499,
  each session's own. Take the lowest number in your block that isn't on origin/main or in one of your open PRs, and
  don't renumber when another block's number is used meanwhile. Patches apply in numeric order: before a PR, merge
  origin/main, apply the whole set (tools/x64_apply.py), rebuild, and refresh yours on top of another block's patch
  that touches the same lines.
