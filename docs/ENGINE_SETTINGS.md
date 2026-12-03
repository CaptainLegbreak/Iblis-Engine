# The settings file: IblisEngine.ini

`IblisEngine.ini` sits next to the exe and holds command-line flags to use whenever the game starts, so the engine
can run with a double-click instead of a shortcut or a .bat.

```
# IblisEngine.ini
-sdl          # the SDL renderer
-hud          # the 800-wide control panel, scaled to fill the screen (docs/DIFFERENCES.md)
```

How the file is read:

- Flags can sit on one line or many. Text after `#` is a comment.
- Any flag the engine or the game reads works. That includes the engine's own (`-sdl`, `-hud [HEIGHT]`,
  `-res WxH`) and the game's (`-w`, `-ns`, `-direct`, `-txt`, ...).
- The file's flags go after the real command line's, and every parser takes the first match. So a flag given on the
  command line wins over the file's, as with `-res 1280x720` against a file that says `-res 1920x1080`.
- With no file, nothing changes: the game starts as 1.14d, and the replays don't read one.

`engine/platform/Settings.cpp` reads the file once. Two functions expose the result:

- `IBLIS_CommandLine()`: the command line with the file's flags. The engine's parsers use it (SdlVideo.cpp, and
  D2Gfx's `-res`/`-hud` in engine/patches/0001).
- `IBLIS_CommandLineArgs()`: WinMain's argument line with the file's flags, for the game's own flags (Main.cpp,
  engine/patches/0001).

The in-game Resolution option (Video Options) still switches between 640x480 and the larger mode. That larger mode
is 800x600, or the high resolution when `-res` or `-hud` is set. Its label still shows 1.14d's "800x600" picture.
