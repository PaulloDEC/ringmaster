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
| +0x00..+0x3c | Engine callbacks, set at `0x1cf31fc`–`0x1cf3297` (`0x1cf2ad0`, `0x1cf32b0`, … `0x1cf34d0`) | to map |
| +0x14 | Callback used by `+0x70` (texture related) | low |
| +0x24 | GetParameter(name) → handle (renderer reads console variables: "windowed", "SysMem", "WorldWarbleSpeed", …) | high |
| +0x28 | Parameter value as float | medium |
| +0x2c | Parameter value as string | high |
| +0x40, +0x44 | Screen width, height (renderer writes them; PsychoFixer reads `0x1d4c648`/`0x1d4c64c`) | high |
| +0x48 | set by the engine | to map |

## Renderer → engine (filled by `RenderDLLSetup`, `d3d.ren 0x1001a860`)

| Offset | d3d.ren | Name (engine context) | Notes |
|---|---|---|---|
| +0x5c | `0x1001a1b0` | Init(RMode*) — `r_InitRender` | Reads `windowed`; sets mode; always asks DirectDraw for **16-bit** (`0x10166778 = 16`) |
| +0x60 | `0x1001a160` | Term — `r_TermRender` | |
| +0x64 | `0x100305d0` | (no-op in D3D) | called near sky/env texture setup |
| +0x68 | `0x100256f0` | BindTexture | "Uploading a (%dx%d) texture" |
| +0x6c | `0x100257e0` | UnbindTexture | |
| +0x70 | `0x10025800` | texture query (uses engine +0x14) | to map |
| +0x74 | `0x10025880` | SetMasterPalette | "Unable to set master palette" |
| +0x78 | `0x10020300` | CreateContext (allocates 0x448) | medium |
| +0x7c | `0x10020360` | DeleteContext | medium |
| +0x80 | `0x1001bd00` | Clear — "ClearScreen" | |
| +0x84 | `0x10020980` | Start3D | |
| +0x88 | `0x100209b0` | End3D | |
| +0x8c | `0x100209e0` | IsIn3D | returns flag `0x10167240` |
| +0x90 | `0x10021270` | StartOptimized2D | |
| +0x94 | `0x10021330` | EndOptimized2D | |
| +0x98 | `0x100213e0` | IsInOptimized2D | flag `0x10167244` |
| +0x9c | `0x1001d420` | RenderScene (world + objects) | the big one; "tried to render 3D while in optimized 2D mode" |
| +0xa0 | `0x10020450` | RenderCommand (console: LISTDEVICES, …) | |
| +0xa4 | `0x1001a000` | GetHook(name) | "BACKBUFFER" → screen surface, "LPDIRECTDRAW" → DirectDraw (used by the video player) |
| +0xa8 | `0x1002267e` | SwapBuffers / Flip | gamma ("Gamma") |
| +0xac | `0x10020970` | returns 0 | to map |
| +0xb0 | `0x10022678` | Is555 (screen 16-bit layout) | engine and Smacker draw 2D in this layout |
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
| +0xe0 | `0x1001ab80` | to map | |
| +0xe4 | `0x1002278e` | to map (screen desc; engine calls once at `0x1cb22c1`) | |
| +0xe8 | `0x1001a6b0` | debug ("*** glup ***") | |
| +0xec | `0x10021c36` | to map (saves PCX; engine `0x1cb22eb`) | |
| +0xf0 | `0x100209f0` | set a global (`0x101671fc`) — sky/shadow texture setup | |
| +0xf4 | `0x10020a00` | sky/shadow texture setup | |
| +0xf8 | `0x10020a20` | set a flag (`0x10166fac`) at init | |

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
