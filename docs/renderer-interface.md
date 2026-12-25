# The renderer interface (d3d.ren, US 1.13)

Ringmaster v0.1 replaces `d3d.ren` with its own renderer, so the game never
touches DirectDraw/Direct3D 6-7 (and Windows' compatibility shims for them).
This file maps the contract between the engine (`client.exe`) and a renderer
DLL. First pass, 14 Dec 2026; confidence is marked.

**Why:** the same DirectDraw layer fails differently on each PC.
- Home PC: "Can't find any d3d devices".
- Work PC: Windows applies compatibility shims (`AcGenral.dll` wraps
  DirectDraw), so a real 16-bit 565 display gets a **32-bit** back buffer and
  32-bit system-memory surfaces, while the engine writes 16-bit pixels: rainbow
  menus and videos. Confirmed by proxy v10/v11 diagnostics; no compatibility
  options were set on `client.exe` (built-in Windows database).
- Both: high-resolution mode changes fail.

## Prior work

**d_ren** (github.com/Five-Damned-Dollarz/LithTech-1-Renderer, D/Vulkan, 2021–22,
no licence stated) reverse-engineered the LithTech 1.0 renderer interface and has a
`LITHTECH_1_5` variant. Its 1.5 layout matches every offset found independently in
KPC's binaries above, and supplied names for the entries marked "d_ren". Used as a
reference only; no code taken. Notable points from it:
- `Init(RenderStructInit*)`: the `RMode` (0x1a4 bytes) then the main window
  (`+0x1a4`); returns 0 OK, 1 pixel-format error, 10 DirectDraw failure.
- `GetHook` must serve "LPDIRECTDRAW" and "BACKBUFFER" for Smacker video.
- The author reports OpenGL could not get a context on Shogo's window (so used
  Vulkan); KPC's window is a plain class (style `0x0b`, black brush, style
  `0x10810000`, created at `client.exe 0x1ca68ab`), and the engine imports no
  graphics API itself. Test build 1 checks this directly.
- A 5000-pixel surface limit in the engine (KPC: `0x1caf8fd`).

Also relevant: the GPL "Jupiter Ex" LithTech source (much newer engine; names
only) and Monolith's Shogo/Blood 2/NOLF game-code releases (the cshell side:
camera/FOV, HUD).

## How a renderer is loaded

1. The engine loads the DLL named by `renderdll` and calls its exports:
   `GetSupportedModes`/`FreeModeList` (mode list) and `RenderDLLSetup(RenderStruct *)`.
2. The engine's RenderStruct lives at `client.exe 0x1d4c608`; `0x1d4aca8` points
   at it. `+0x00..+0x58` are filled by the engine (callbacks and shared data);
   `RenderDLLSetup` fills `+0x5c..+0xf8` (renderer functions). All functions are
   `__cdecl`.

## Engine → renderer (filled by the engine)

| Offset | What | Confidence |
|---|---|---|
| +0x00 | GetAttachmentObject | d_ren |
| +0x04 | GetTexture(SharedTexture*, …) → texture data | d_ren |
| +0x08 | FreeTexture | d_ren |
| +0x0c..+0x18 | palette helpers | d_ren (guesses) |
| +0x1c | RunConsoleString | d_ren |
| +0x20 | CPrint (console print) | d_ren |
| +0x24 | GetParameter(name) → handle (renderer reads console variables: "windowed", "SysMem", "WorldWarbleSpeed", …) | high |
| +0x28 | Parameter value as float | high (d_ren agrees) |
| +0x2c | Parameter value as string | high |
| +0x40, +0x44 | Screen width, height (renderer writes them; PsychoFixer reads `0x1d4c648`/`0x1d4c64c`) | high |
| +0x30 | (does nothing in d3d.ren) | d_ren |
| +0x34..+0x3c | 1.5-only: small alloc/free + unknown | d_ren |
| +0x48 | is_init | high (d_ren 1.5 assert) |
| +0x4c..+0x58 | stats (texture/lightmap memory) | d_ren |

## Renderer → engine (filled by `RenderDLLSetup`, `d3d.ren 0x1001a860`)

| Offset | d3d.ren | Name (engine context) | Notes |
|---|---|---|---|
| +0x5c | `0x1001a1b0` | Init(RMode*) — `r_InitRender` | Reads `windowed`; sets mode; always asks DirectDraw for **16-bit** (`0x10166778 = 16`) |
| +0x60 | `0x1001a160` | Term — `r_TermRender` | |
| +0x64 | `0x100305d0` | SetSoftSky (no-op in D3D) | |
| +0x68 | `0x100256f0` | BindTexture | "Uploading a (%dx%d) texture" |
| +0x6c | `0x100257e0` | UnbindTexture | |
| +0x70 | `0x10025800` | QueryDeletePalette | |
| +0x74 | `0x10025880` | SetMasterPalette | "Unable to set master palette" |
| +0x78 | `0x10020300` | CreateContext(RenderContextInit*) (allocates 0x448) | |
| +0x7c | `0x10020360` | DeleteContext | |
| +0x80 | `0x1001bd00` | Clear(Rect*, flags: 1 colour, 2 depth, float rgb[3] or NULL = black) — "ClearScreen" | |
| +0x84 | `0x10020980` | Start3D | |
| +0x88 | `0x100209b0` | End3D | |
| +0x8c | `0x100209e0` | IsIn3D | returns flag `0x10167240` |
| +0x90 | `0x10021270` | StartOptimized2D | |
| +0x94 | `0x10021330` | EndOptimized2D | |
| +0x98 | `0x100213e0` | IsInOptimized2D | flag `0x10167244` |
| +0x9c | `0x1001d420` | RenderScene(SceneDesc*) (world + objects) | the big one; SceneDesc carries view rect, **fov_x/fov_y**, camera position/rotation, object list, model hook |
| +0xa0 | `0x10020450` | RenderCommand (console: LISTDEVICES, …) | |
| +0xa4 | `0x1001a000` | GetHook(name) | "BACKBUFFER" → screen surface, "LPDIRECTDRAW" → DirectDraw (used by the video player) |
| +0xa8 | `0x1002267e` | SwapBuffers / Flip | gamma ("Gamma") |
| +0xac | `0x10020970` | GetInfoFlags (returns 0) | |
| +0xb0 | `0x10022678` | GetBufferFormat: 0 = 565, 1 = 555 | engine and Smacker draw 2D in this layout |
| +0xb4 | `0x10021900` | CreateSurface(w, h) | 2D image (system memory, no pixel format) |
| +0xb8 | `0x100219cb` | DeleteSurface | |
| +0xbc | `0x100219ec` | GetSurfaceInfo(s, &w, &h, &pitch) | |
| +0xc0 | `0x10021a1c` | LockSurface(s) → pixels | engine writes RGB565 with the returned pitch |
| +0xc4 | `0x10021a52` | UnlockSurface(s) | |
| +0xc8 | `0x10020ec0` | OptimizeSurface (make a texture version; reads as 16-bit via `0x10020aa0`) | |
| +0xcc | `0x10020e50` | UnoptimizeSurface | |
| +0xd0 | `0x10021a68` | LockScreen(l, t, r, b, &ptr, &pitch) | engine halves the pitch: 16-bit |
| +0xd4 | `0x10021aec` | UnlockScreen | |
| +0xd8 | `0x10021bf6` | BlitToScreen(params) | texture version → D3D quad; else DirectDraw Blt (`0x10021b14`), colour key |
| +0xdc | `0x10022458` | MakeScreenShot — "Screenshot", `%s%d.bmp` | |
| +0xe0 | `0x1001ab80` | ReadConsoleVariables | |
| +0xe4 | `0x1002278e` | 1.5-only, 1 arg (d_ren guesses GetBackBufferCount; engine wrapper `0x1cb22b0`) | unsure |
| +0xe8 | `0x1001a6b0` | Level reset, no args (d_ren: "glup"): empties the surface-sprite (decal) pool. Called by client.exe 0x1ca2ec0 when a level is unloaded or restarted in place | findings.md, "Decals after loading a save" |
| +0xec | `0x10021c36` | (file, w, h): the screen as a 256-colour PCX: save-game thumbnails | findings.md |
| +0xf0 | `0x100209f0` | SetEnvironmentMapTexture | |
| +0xf4 | `0x10020a00` | **SetSkyBox**(SharedTexture *tex[6]): copies six pointers (DN, LF, FR, RT, BK, UP) | corrected 19 Dec (was "global pan") |
| +0xf8 | `0x10020a20` | **EnableSkyBox**(byte): the box is drawn while 1 | corrected 19 Dec (character select sets 1) |

## The video player bypasses the interface

`SmackVideoInst` (`client.exe 0x1d1a8b0`–`0x1d1b190`) asks `GetHook("LPDIRECTDRAW")`
and `GetHook("BACKBUFFER")`, creates its own DirectDraw surface, decodes into it
as 16-bit (`Is555` picks 555/565) and `Blt`s it to the back buffer. Our
renderer must therefore either hand out DirectDraw-compatible objects for these
two hooks or the video path gets its own small replacement (preferred: return
NULL → find what the engine does then, or patch `SmackVideoInst` to draw through
`CreateSurface`/`BlitToScreen`).

## Plan for our renderer

1. **2D first:** Init/Term, Clear, CreateSurface/Lock/Unlock (16-bit RGB565 in
   our own memory), BlitToScreen, LockScreen (16-bit shadow), SwapBuffers. The
   screen is an OpenGL texture drawn to the window, so any resolution/aspect
   works. Goal: launcher → menus correct on both PCs.
2. **Videos:** the `GetHook` question above.
3. **3D:** textures (BindTexture), Start3D/End3D, RenderScene — the bulk of
   the work; needs the world/object data structures mapped.
4. Then widescreen (Hor+ FOV, centred 2D) on our own terms.

## SceneDesc (KPC 1.5, confirmed from test-4 log)

Matches d_ren's 1.0 layout exactly (0xf0 bytes):

| Offset | Field | Example (level) |
|---|---|---|
| +0x00 | draw mode (1 normal, 2 object list) | 1 |
| +0x04..+0x18 | six pointers to tick counters (debug timing) | |
| +0x34 | render context (ours, from CreateContext) | our pointer |
| +0x38 / +0x44 / +0x50 | global light colour / direction / scale | scale (1,1,1) |
| +0x68 | frame delta (s) | 0.016 |
| +0x6c | frame ticks | |
| +0x70..+0x9f | unknown matrix (9 floats) + vector (3) | |
| +0xa0 / +0xa4 | array pointer / count (≤30?) | count 5 |
| +0xa8 | view rect (x1, y1, x2, y2) | 0,0,1920,1080 |
| +0xb8 / +0xbc | fov x / fov y (radians) | π/2, 0.884 (Vert- at 16:9) |
| +0xc0 | far clip | 10000 |
| +0xc4 | camera position | (744.5, 210.4, 1361.7) |
| +0xd0 | camera rotation quaternion (x, y, z, w) | unit length |
| +0xe0 / +0xe4 | object list head / count (draw mode 2) | 22 objects at character select |
| +0xe8 / +0xec | model hook function / user data | |
