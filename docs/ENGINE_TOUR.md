# The screen tour

`tools/engine_tour.py GAMEDIR [OUTDIR]` plays a fixed route through the game's screens at 1920x1080 under Wine
and checks that nothing faults. The replay cases check the game's logic against stock 1.14d but draw nothing, so
the tour covers what they don't: menus, panels and the world at a high resolution.

The game runs with `-sdl -seed 1234` on a fresh Xvfb display, so the window is fullscreen and Rogue Encampment's
layout is the same each run. The route:

1. The main menu, character select, the class screen (it crashed before 0037), and back.
2. Into the game with the second character.
3. Inventory, inventory with character, character with skill tree, skill tree alone, quests, party, help, automap,
   automap with inventory, message log and skill select.
4. The stash: open it, pick up a scroll from the inventory, place it in the stash, and put it back.
5. The Esc menu, then Save and Exit back to the main menu.

Each step's screenshot goes to OUTDIR, with a contact sheet (`tour.png`) to look over. The report counts the faults
in the Wine log (`+seh`) and the entries in IblisCrash.txt. The tour fails if the game exited early or faulted.

It doesn't drive NPC stores or waypoints. NPCs walk about, so a fixed click misses them, and those were checked by
hand (Dec 2 2026: Charsi's and Akara's stores with tabs and items, the Rogue Encampment waypoint). It doesn't
fight either.

First run (Dec 2 2026, engine main after #83): 22 of 22 steps, no faults. Found by looking at the sheet: the help
screen (H) draws its labels and arrows at 800x600 places, not at the high-resolution control panel.

## Other sizes and flags

    python3 tools/engine_tour.py GAMEDIR OUTDIR --size 1366x768 --args "-sdl -hud"

`--size` sets the display's size and `--args` sets the game's flags (default `-sdl`; `-seed 1234` is always
added). The steps are written for 1920x1080 and moved to the size in use:

- menus are 800x600 scaled to fit;
- the game's frame fills the screen (with `-hud`, 600 rows at the screen's shape);
- side panels sit at the frame's edges, centred vertically;
- the belt and control panel sit at its bottom centre;
- world clicks are offsets from the player.

`IBLIS_TOUR_EXE` runs another exe instead of build/Game.exe, for example a delivered test build.

Run at 1024x768, 1280x720, 1280x1024, 1366x768, 1600x900, 1920x1080, 2560x1440 and 3840x2160, each plain and with
`-hud`, it found the crash on entering the game at some sizes (Iblis-64's 0047-pool-index). With that fixed, all
16 runs go 23 of 23 steps with 0 faults.

Under `-sdl` the tour expects the game's default, the classic zoom (docs/ENGINE_HUD_LAYER.md), also with a `-res` of the screen's shape; `-hudlayer` and `-nohudlayer` in `--args` move its clicks to those modes.
