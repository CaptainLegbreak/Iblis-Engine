# -hudlayer: the world at full resolution under a big HUD

`-sdl -hudlayer` keeps `-hud`'s large HUD at every resolution while the world is drawn sharp at the full
resolution, as in Resurrected. The world is the desktop's size, or the size chosen in Video Options.

How it works:

- **The game itself runs as under `-hud`.** Its screen is 600 rows at the world's shape (for example 1066x600 for
  1920x1080). Every panel, the control panel, the menus, the mouse and all of `-hud`'s fixes work in that screen
  unchanged.
- **The world is drawn first, into its own frame at the world's size** (`GAME_DrawWorldLayer` in D2Client's
  Game.cpp). While it draws, the screen size, the automap size, the view's rectangles and position, the player's
  screen origin and D2Gfx's drawing bounds are the world's. Afterwards they go back to the game's own.
  - D2Gdi's `IBLIS_GDI_BeginWorld`/`EndWorld` swap the renderer's target.
  - D2Gfx's `IBLIS_SetDrawBounds` sets the drawing bounds.
- **The HUD frame then starts as the world scaled down into it** (nearest pixel), so the HUD's translucent pieces
  blend with the world as before. A copy of that start is kept, and the HUD draws as usual.
- **SDL shows both** (`IBLIS_SDL_PresentLayers`). The world frame is scaled to the screen rectangle (1:1 at the
  desktop's size). The HUD frame goes over it, scaled to the same rectangle. Its pixels that still equal the copy are
  see-through, so the sharp world shows there; the rest are the HUD's.
- **The mouse stays in the game's screen.** Where it becomes a world position, that is selection
  (`SELECT_AdjustCursorPerspective`) and click targets (`AUTOMAP_ScreenToMap`), `IBLIS_HudToWorldPoint` moves it
  onto the world's screen first.

## Labels that follow the world

Hover names, life-bar names, warp names, item labels on the ground (Alt) and overhead text are drawn with the HUD,
at positions worked out the 1.14d way: a world position less the HUD screen's origin or view position. Each is
moved to where that world position shows (`IBLIS_WorldToHudPoint`), so it sits on its unit at the HUD's size. A
height above the feet (monster heights, the name's 0x48) is scaled the same way (`IBLIS_WorldToHudLength`). The
sites are UI_DrawUnitHover's position and its heights in ui.cpp, the ground item labels in showitems.cpp, and the
overhead texts in text.cpp.

Without `-hudlayer` nothing here runs.
