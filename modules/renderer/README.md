# Renderer module: d3d.ren replacement

Ringmaster's own renderer DLL, so the game never touches DirectDraw/Direct3D 6-7
(which behave differently on every PC; see `docs/findings.md`). The engine/renderer
contract is mapped in `docs/renderer-interface.md`.

## Status: test build 7 (lightmaps)

A research build to check, on real PCs:
1. that an OpenGL context can be created on the game's window;
2. that the engine accepts our mode list, `Init` and function table;
3. how the engine drives the 2D functions (logged to `ringmaster_ren.log`).

2D works in software at 16-bit RGB565 (the engine's own format) and is shown with
OpenGL, scaled to the screen with the aspect ratio kept. 3D is stubbed (black),
and the video hooks return small stand-in DirectDraw objects (`fakedd.c`) so the engine's Smacker player can draw videos.

**2D size (test 89):** `ui.c` sizes the 2D screen to the monitor's shape and decides which part is shown where (HUD, 4:3 menus, movies). See docs/findings.md, "HUD and menus".

## Building

    make          # build/d3d.ren (needs i686-w64-mingw32-gcc)
    make test     # unit tests for the 2D copy/fill code, run natively
