# How the community widescreen fix works (and how Ringmaster will do it)

This is a study of zoli's widescreen fix (`PsychoFixer.asi`, built 2026-11-22,
md5 `a1843311f764537e60cdd36056bfa7a8`). The aim is to understand *what* it
changes so Ringmaster can do the same job with its own code. Nothing from
PsychoFixer is copied or shipped.

All addresses are for the US 1.13 binaries at their preferred bases
(`client.exe` 0x01CA0000, `cshell.dll` 0x20000000, `d3d.ren` 0x10000000).

## How PsychoFixer finds things

It is an ASI plugin (loaded by dxwrapper's ASI loader). On load it:

1. Searches the game modules for 42 byte patterns ("signatures").
2. Reaches `cshell.dll` through its `GetClientShellFunctions` export and the
   renderer through `RenderDLLSetup`, so it catches both as they load.
3. Installs inline hooks (safetyhook) at the matched sites.
4. Writes a log and disables any feature whose patterns are incomplete.

**Every one of the 42 patterns matches the 1.13 binaries exactly once.**
Method: turn each
pattern into a regex and search each module's `.text` section.

## The engine's client interface (key to everything)

The game's code (`cshell.dll`) talks to the engine through a big
function table (LithTech's `ClientDE`). The engine fills the table at
`0x1cab800`–`0x1cabc50` and `0x1cb0100`–`0x1cb0230`. Each function prints its
own name on error, which is how these were identified. The slots that matter
for widescreen:

| Slot | Engine function | What it is |
|---|---|---|
| +0x148 | `0x1cb0720` | GetScreenSurface |
| +0x154 | `0x1cb07c0` | CreateSurface(w, h) (limit 5000×5000) |
| +0x158 | `0x1cafc80` | DeleteSurface |
| +0x170 | `0x1d19910` | (renderer-side; billboard/sprite related) |
| +0x174 | `0x1cb0800` | GetSurfaceDims(surface, &w, &h) |
| +0x180 | `0x1cb0890` | DrawSurfaceSolidColor |
| +0x184 | `0x1cb11e0` | DrawSurfaceToSurface |
| +0x188 | `0x1cb1250` | DrawSurfaceToSurfaceTransparent |
| +0x18c | `0x1cb1300` | ScaleSurfaceToSurface |
| +0x190 | `0x1cb1660` | ScaleSurfaceToSurfaceTransparent |
| +0x194 | `0x1cb1710` | ScaleSurfaceToSurfaceSolidColor |
| +0x1ac | `0x1cb1f40` | FillRect |
| +0x2d8 | `0x1cae7b0` | SetCameraFOV(camera, fovX, fovY), radians, clamped 0.01–2π, stored at camera+0x150/+0x154 |
| +0x2e0 | `0x1cae8c0` | SetCameraRect(camera, fullscreen, l, t, r, b), stored at camera+0x158/+0x140.. |
| (n/a) | `0x1cac100` | RenderCamera |

cshell calls GetSurfaceDims 37 times, SetCameraFOV 5 times and SetCameraRect
4 times.

## Why the game looks wrong in widescreen

* **FOV is "Vert-".** cshell works out the vertical FOV from the horizontal
  one in proportion to the screen shape (e.g. `0x200a7560`:
  `fovY = fovX × height / width`). At 4:3 that gives the intended picture. At
  16:9 the horizontal view stays the same and the top and bottom are cut off.
* **The HUD and menus are laid out in screen pixels.** cshell asks the engine
  for the screen size (GetSurfaceDims on the screen surface) and positions
  everything against it. Art made for 640×480 ends up stretched or scattered.
* **Full-screen videos** are drawn to the whole render area
  (`0x1d1b043`–`0x1d1b08c`, which reads the render size from
  `0x1d4c648`/`0x1d4c64c`), so they stretch.
* **Coronas, sprites and particles** are sized in screen space assuming 4:3.
* **The in-game display menu** lists only the modes it knows about.

## What PsychoFixer changes, feature by feature

| Feature | Sites hooked | What it does |
|---|---|---|
| Render size | client `0x1d1b043` | Reads the render width/height globals `0x1d4c648`/`0x1d4c64c` ("Using game render dimensions at…"). Everything else uses these. |
| FOV (Hor+) | cshell `0x200d3500`, `0x200d3521`, `0x200d3540` (player camera update), `0x2002c3e1`, `0x2002c442` (another camera), `0x200a7404`; Hawk Eyes zoom at `0x200ab020`, `0x200aae46`, `0x2009f3b9` | Intercepts the SetCameraRect/SetCameraFOV calls and replaces the FOV pair with a Hor+ one (keeps the 4:3 vertical view, widens the horizontal). Optional `FOVFactor`, applied only to the player camera, and only if cutscene detection works. |
| Cutscene borders | cshell `0x2006ed62`, `0x2006f573` (cutscene state) | Detects cutscenes so their letterbox and FOV aren't disturbed; option to remove the borders. |
| Full-screen video | client `0x1d1b086` (the blit inside the video draw) | Draws movies at 4:3, centred, instead of stretched. |
| Menus and HUD | All the 2D slots above (+0x148, +0x154, +0x158, +0x174, +0x180–+0x194, +0x1ac) and client `0x1cac100` | "Centred 640×480 menu/HUD scaling": the 2D layer is presented to cshell as a 640×480 screen, and every draw is scaled and moved into a centred 4:3 area of the real screen. |
| Sprites, particles, coronas | client `0x1d19910`, `0x1cd4581`; cshell `0x20023ea0`, `0x20024590`, `0x200d3790`, `0x200e2ad0`, `0x2002b08f`, `0x2006ed62`; d3d.ren `0x1002e972`, `0x1002f0dd` | Corrects their on-screen size for the wider projection, so they don't look squashed or oversized. |
| Resolution list | cshell `0x20032e20`–`0x20034247` (the display options menu, which also lists `d3d.ren`, `soft.ren`, `softdib.ren`) | Adds modern and widescreen resolutions to the in-game list. |
| (not widescreen) | — | "Mouse button release recovery". Ringmaster's input proxy already covers mouse input. |

PsychoFixer depends on dxwrapper for the renderer to start at all. That is the
same "Can't find any d3d devices" problem Ringmaster has to solve on its own
(see `findings.md`).

## Ringmaster's own approach

Same results, our own code, and fewer moving parts:

1. **Loader.** Our `dinput.dll` is already loaded by `client.exe` before the
   game shell. It will also install Ringmaster's engine patches, so no ASI
   loader is needed. The patches check the 1.13 file hashes first and do
   nothing on any other build (we only support US 1.13, so we can use fixed
   addresses instead of pattern searching).
2. **FOV, in one place.** Instead of hooking five cshell call sites, patch the
   engine's SetCameraFOV (`0x1cae7b0`). For a camera whose rect fills the
   screen at aspect A, take the horizontal FOV cshell intended for 4:3 (fx),
   then:
   * `fovY = 0.75 × fx` (what the game itself uses at 4:3), and
   * `fovX = 2·atan(tan(fx/2) × A / (4/3))`.

   At 4:3 this gives the original picture exactly; wider screens just see more
   to the sides. Cameras with a smaller rect (letterboxed cutscenes, the
   in-HUD views) are left alone. Hawk Eyes zoom goes through the same call, so
   it scales along.
3. **2D layer.** Hook the 2D slots in the interface table (one pointer swap
   each, after the engine fills it): report a 640×480 screen to cshell and
   scale/centre every draw. Pillarbox colour is black.
4. **Videos.** Fit the video into a centred 4:3 rectangle at `0x1d1b086`.
5. **Sprites/coronas.** Scale by the same Hor+ factor. Needs in-game testing
   to tune, so it may land after the first release.
6. **Resolution list.** Feed the native modes from our renderer fix, so the
   menu offers whatever the monitor supports.

Order of work for Ringmaster v0.1: renderer starts natively → render size and
FOV → 2D layer → videos → sprites/coronas → resolution list.
