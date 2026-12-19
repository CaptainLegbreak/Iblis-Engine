# Releases

Roadmap M8: one download per platform with the engine alone. A release holds the program, a player's README, the
licence and the notices: no game data, no mods, no build tools. On start the engine checks for the game's MPQs and
names any that are missing (engine/platform/GameFiles.cpp, engine/patches/0441).

| Version | Date | Commit | Downloads |
|---|---|---|---|
| 0.1.0 | 2026-12-18 | the merge of the release PR | Windows x64 (zip), Linux x64 (tar.gz) |

The version is `kEngineVersion` in engine/platform/Mods.cpp (what mods check against); a release bumps it in its own
PR first when it changes.

## Making one

From a clean checkout of main at the commit being released:

    python3 tools/x64_apply.py
    cmake -S . -B build && ninja -C build Game.exe     # Windows x64 (MSVC; here, the cross toolchain under Wine)
    bash tools/linux_build.sh                          # Linux x64
    bash tools/package_release.sh 0.1.0

`tools/package_release.sh` refuses a tree with changes, and writes `dist/IblisEngine-VERSION-windows-x64.zip`,
`dist/IblisEngine-VERSION-linux-x64.tar.gz` and `dist/SHA256SUMS-VERSION.txt`. The README in each is
`release/README.txt` with the version and commit filled in. `dist/` is build output: never committed.

Before publishing, each download is checked from a clean folder: unpacked next to a 1.14d install it reaches the
main menu; in an empty folder it names the ten missing MPQs.

## Publishing

The owner tags and publishes (sessions here can't push tags or create releases):

    git tag -a v0.1.0 <commit> -m "Iblis Engine 0.1.0"
    git push origin v0.1.0
    gh release create v0.1.0 --title "Iblis Engine 0.1.0" --notes-file <notes> \
        dist/IblisEngine-0.1.0-windows-x64.zip dist/IblisEngine-0.1.0-linux-x64.tar.gz dist/SHA256SUMS-0.1.0.txt

## Known limits (0.1.0)

- Linux: needs glibc 2.38 and GLIBCXX 3.4.30 (GCC 12) or newer, from `objdump -T` of the binary; SDL 3 is linked in.
  Built on Ubuntu 24.04. No cinematics, 3D sound or EAX; mods with native code (Windows DLLs)
  don't load.
- No macOS or ARM builds yet (M7).
