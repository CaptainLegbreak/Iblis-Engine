# Glide: 1.14d's perspective renderer, at the engine's size

`-3dfx` runs 1.14d's Glide renderer, with the Perspective option in Video Options. On x64 it needs a 64-bit
glide3x.dll in `Iblis64\` next to the exe (Iblis-64's x64/patches/0052): dgVoodoo2's `3Dfx\x64\Glide3x.dll`.
Windows has no 64-bit DirectX 6/7 Direct3D, so `-d3d` can't take this role there.

The engine gives Glide the classic zoom, as under `-sdl`. In game the screen is 600 rows at the desktop's shape (for
example 1066x600 at 16:9), or at the shape of the size chosen in Video Options, with `-hud`'s centred HUD, its panels
and its fixes. The menus stay 1.14d's 800x600.

- **D2Gfx (Window.cpp):** with `-3dfx`, the high-resolution size is worked out as under `-sdl`'s classic zoom. The
  desktop's size comes from `GetSystemMetrics`, and the Video Options resolution list is on.
- **D2Glide (`GLCORE_OpenDevice`):** for mode 3, Glide is opened at that size. Glide's own resolution constants stop at
  fixed sizes, so it uses dgVoodoo2's extended form: `grSstWinOpen` gets the size as `width | height << 16` and the
  refresh rate as `60 << 16`. Floor tiles are drawn as in mode 2.
- **dgVoodoo2 scales the picture to the screen.** In its `dgVoodoo.conf` (next to the exe and in `Iblis64\`), set
  `[General] ScalingMode = stretched_ar`, so the picture keeps its shape and fills the screen, and
  `[Glide] VideoCard = other_greater`, so the extended sizes are accepted. `3DfxWatermark = false` hides dgVoodoo2's
  logo. The mouse is mapped by dgVoodoo2's scaling.

`-hudlayer` has no effect under `-3dfx`. Checked under Wine with the counting Glide of Iblis-64's
x64/glide/test: the game opens Glide at 1066x600 on a 1920x1080 desktop (`grSstWinOpen` resolution `0x0258042A`) and
plays without a fault. dgVoodoo2 itself faults inside Wine's d3d11, so how it looks is checked on Windows.
