# Technical findings

Everything established so far about the game's internals. Addresses are for the **US 1.13** files unless noted; `client.exe` 1.13 loads at its preferred base `0x01CA0000` and `d3d.ren` at `0x10000000`.

| File (1.13) | MD5 | Notes |
| --- | --- | --- |
| `client.exe` | `2c78c7f70932…` | Engine. PE timestamp `0x3A831A25` (Feb 2001) |
| `cshell.dll` | `aac9b419fe8e…` | Client game code: HUD, menus, player |
| `d3d.ren` | `d1dfc4df3448…` | Renderer DLL |
| `object.lto` | `683102b9f61e…` | Game objects |
| `server.dll` | `1f2a62b8d14b…` | Server (runs locally in single player) |
| `psycho.exe` | `6f42d187acbb…` | Launcher (unchanged build since 1.1) |

Full SHA-256 lists: `patcher/manifests/`.

## Startup order (`client.exe`)

| Address | What happens |
| --- | --- |
| `0x1cb2b27` | Input init, including `EnumDevices` over **all** attached devices |
| `0x1cb2b92` | `default.cfg` executed |
| after | Command-line `+`/`++` settings, then (most likely) `autoexec.cfg` |
| `0x1cb2bb8` | Error log set up (`ErrorLog`) |

Input init runs **before any config is read**, so config files can't influence the startup crash. `cshell.dll` later executes `configs\<profile>.cfg`. The game rewrites `autoexec.cfg` on exit, and that file is read after `default.cfg`.

## Diagnostics built into the game

| Setting / source | Effect |
| --- | --- |
| `"ErrorLog" "1"` (storage `0x1d4b6b4`) | Copies every console line to `error.log` (name from `errorlogfile`), opened with mode `wtc` |
| `"AlwaysFlushLog" "1"` (`0x1d4b6b8`) | Flushes after each line, so the log survives a crash or End Task |
| `"RenderDebug" "5"` (`d3d.ren` `0x10166910`) | Shows the renderer's level-1 messages (filter at `0x1001aab0`), e.g. why devices are rejected |
| `OutputDebugStringA` (`client.exe` `0x1cc3710`) | printf-style debug output; prints `LithTech build %s initialized in %.2f seconds.` Visible with DebugView |
| `d3d.ren` | Prints `*** glup ***` once per display mode enumerated |

## Input (`client.exe`)

- `DirectInputCreateA(…, 0x700, …)`, falling back to version `0x300`. The only `DINPUT.dll` import.
- `EnumDevices(0, cb=0x1cd3c60, NULL, DIEDFL_ATTACHEDONLY)` at `0x1cd3c3c`. Each device becomes a `0x300`-byte heap record in a linked list (head `0x1d4ba5c`); the instance name is copied with a 100-byte limit to `+0x0c`, the GUID to `+0x70`, the type to `+0x80`.
- `enabledevice` handler `0x1cd3f40`: `##mouse` and `##keyboard` use `GUID_SysMouse` / `GUID_SysKeyboard`; `##joystick` is the first enumerated device of type 4. `CreateDevice` → `QueryInterface(IID_IDirectInputDevice2A)` → `SetCooperativeLevel` (joystick `EXCLUSIVE|FOREGROUND`, others `NONEXCLUSIVE|FOREGROUND`) → `SetDataFormat` → `Acquire`. The record's `+0x2f8` flag is set for `##mouse`.
- Joystick data format at `0x1d38338` is the standard `c_dfDIJoystick` (80 bytes, 32 buttons).
- Bindings rebuild the data format at `0x1cd6490`: one 4-byte slot per bound object. The mouse ends up as: Y axis `ofs 0` (type `0x101`), X axis `ofs 4` (`0x001`), button 0 `ofs 8` (`0x304`), button 1 `ofs 12` (`0x404`). `DIPROP_BUFFERSIZE` is 64.
- Per-frame read, `0x1cd4321`: `GetTickCount()` at `0x1cd42c3` is the frame's "now". `GetDeviceData` asks for 1 event if the `+0x2f8` flag is set (the mouse) and loops until it returns 0, otherwise 64 events at once. `DI_BUFFEROVERFLOW` only prints a console message.
- Axis filter, per binding, from `0x1cd43bc`:

```c
if (first) { rate = 0; span = 0; last_ts = device->last_now; }
else       { rate *= span; }
dt = ev.dwTimeStamp - last_ts;
if (span < 2 * frame_dt && dt <= InputRate) dt = InputRate;   /* InputRate at 0x1d4b668 */
span += dt; last_ts = ev.dwTimeStamp;
rate = (ev.dwData * 10000 + rate) / span;
/* end of frame (0x1cd45e3): output += rate * min(span, frame_dt);
   leftover span (and movement) carries into the next frame */
```

  `InputRate` defaults to 60, a 60 ms smoothing window. Both clocks are `GetTickCount` (~15.6 ms ticks).

- `SetCursorPos` / `ClipCursor` are only used to centre the cursor in the window on activation, not every frame.

- `rangebind` (0x1cbd020) first removes the trigger's record, then makes a new one with scale 1 (0x1cd5550). So an axis line in
  autoexec.cfg undoes the `scale` default.cfg gave it, unless its own `scale` follows; and the engine leaves `scale` out when it saves a 1
  (0x1cd5f40), so the loss is permanent. Without the mouse's 0.04625 everything, the menu cursor too, is 21.6 times too fast. The launcher did
  this on new installs when the first binding was changed (builds 56-58, PaulloDEC 22 Dec); `put_mouse_scale` in bindings.c prevents and repairs it.

### Problems found and fixed in `modules/dinput`

| Problem | Cause | Fix |
| --- | --- | --- |
| Crash or hang at startup, no window | Windows' DirectInput (`dinput.dll` 10.0.26100.8115, fault at `+0x12941`) overruns a table while parsing a HID device's controls during the all-devices `EnumDevices`. Shows as `DINPUT.dll` or varying `ntdll.dll` access violations, or a hang | Report only the system keyboard and mouse (`Mode=2`) |
| Laggy, uneven aim | `InputRate 60` smoothing plus coarse timestamps | `InputRate 1`, and one event per axis per frame stamped with the engine's own `GetTickCount` reading |
| Speed lurching in-game | DirectInput delivers movement in batches out of step with frames: ~11% of frames got almost nothing, ~9% double | Read the mouse with Raw Input instead |

## Renderer (`d3d.ren`)

- Exports `RenderDLLSetup`, `GetSupportedModes` (`0x1001a770`), `FreeModeList`.
- Display modes: `EnumDisplayModes` callback `0x1001a6c0`, 16 and 32 bpp only, one `0x1a4`-byte heap node per mode, strings capped at 99 characters.
- `SetRenderMode` at `0x1001a2d0`: builds the device list with `fcn 0x100310f0` (`DirectDrawEnumerateExA` with flags 7, falling back to `DirectDrawEnumerateA`; callback `0x10031160` creates each DirectDraw object and calls `GetCaps` with 0x17c-byte `DDCAPS`). It then tries the device the launcher named (mode record `+0xc9`), then every other device, through `fcn 0x1001f710`. If all fail: `Can't find any d3d devices to use!` then `SetRenderMode returned DE_UNABLETORESTOREVIDEO`.
- On the test PC every device fails on Windows' own DirectDraw; with dxwrapper (DirectDraw 7 → Direct3D 9) one is accepted. The difference between what each reports is the lead for a native fix.

## Launcher and CD check (`psycho.exe`)

- Settings live in `HKEY_CURRENT_USER\Software\Third Law Interactive\Psycho Circus Launcher\1.0`: `RezInstalled`, `MusicInstalled`, `MoviesInstalled`, `InstallPath`.
- The disc scan (`0x4018f0`) checks drives A to Z for a CD-ROM (`GetDriveTypeA == 5`) holding `\Psycho\PSYCHO.EXE`. At `0x403cc7` it is **skipped when all three `…Installed` values are set**; otherwise a missing disc shows a message box and stops.
- Engine command line: `CLIENT.EXE -windowtitle "The Nightmare Child" -rez "…psycho.rez" -exedir "…" ++RenderDll … ++screenwidth %i ++screenheight %i ++screendepth %i ++CardDesc …`. Screen settings on the command line override `default.cfg`.
- The `GetDriveTypeA` imports in `client.exe` and `server.dll` belong to the C runtime's `_stat`, not a disc check.

## Audio and video

- Sound: Miles Sound System 5.0f (1999), `mss32.dll` (about 60 functions used).
- Music: DirectMusic content (`.sty` styles, `.dls` instruments, `.tpl` templates) through `ima.dll`.
- Movies: 6 Smacker `.smk` files through `smackw32.dll`.

## Observed behaviour on the test PC (zoli's dxwrapper in place)

- In-game: a steady 60 fps (frames 16.7 ms, max about 19 ms).
- Menus: a steady ~44 fps (frames about 22.7 ms).
- Loading: long, irregular frames.
- Injected into the game: RivaTuner Statistics Server (`RTSSHooks.dll`), Bitdefender (`atcuf32.dll`, `bdhkm32.dll`), and a Windows compatibility shim (`AcGenral.dll`).

## 1.0 to 1.13 update contents

15 files added, 13 changed, none deleted (`patcher/manifests/us_1.0_to_1.13.json`). `KPCPatch.rez` (17 MB) holds the new data. `AphexInstallFull10b5.EXE` is a GameSpy Arcade installer and can be dropped. `Dedicated.exe`, `server.cfg` and `server_bighead.cfg` are multiplayer-only.

## Rainbow menus and videos (work PC, 14 Dec 2026)

Symptom: full-screen 2D art (menu backgrounds, videos) shows rainbow noise and is
squashed into the left half of the screen; text, buttons and the 3D world are fine.

Confirmed by simulation (YouTube reference frame → RGB565 → bytes copied row by row
into a 32-bit XRGB surface): the result matches the user's Print Screen exactly.
So the engine writes 16-bit pixels straight into a 32-bit screen surface.

Cause in `d3d.ren` 1.13, screen-format check at `0x1001a50f`–`0x1001a63d`:
- Gets the primary surface's DDPIXELFORMAT (`vtbl+0x54`) and counts mask bits
  (`0x1001ac40`).
- R=G=B=5 → sets `is555` (`0x10166884`) = 1. R=5,G=6,B=5 → `is555` = 0.
- Otherwise, if `dwRGBBitCount == 32` (`cmp [esp+0x2c], 0x20` at `0x1001a63d`),
  it **accepts the 32-bit screen silently** and leaves `is555` = 0, so the engine
  keeps believing the screen is 16-bit RGB565.
- Any other format → "Unknown DirectDraw surface format." (not seen in logs).
- `0x10022678` returns `is555` to the engine; the engine's 2D code formats its
  pixels from that.

Tests that made no difference: `"BitDepth"` in autoexec.cfg (not a real setting;
the game removes it), Windows "Reduced color mode 16-bit" compatibility option.

Fix direction: when the screen is 32-bit, give the engine a 16-bit RGB565 shadow
buffer for its 2D writes and convert to 32-bit when it's presented (or make the
renderer genuinely run a 16-bit display mode). The converting approach is more robust
on modern Windows and carries over to the planned OpenGL renderer.

Correction (same day): in-game the image fills the screen; only Print Screen
shows it half-width. Unpacking the screenshot as 16-bit words gives a full-width,
correctly laid out frame, so the work PC's screen is really **16-bit** and the
half-width/32-bit theory above described the capture, not the game. The remaining
suspect is the 555/565 answer the renderer gives the engine (render table +0xb0,
`d3d.ren` `0x10022678`); proxy v6 logs it and can override it.

Second correction (v6 log): the screen **is** 32-bit (`R 00ff0000 G 0000ff00 B 000000ff`),
and the renderer reports 565. The first-lock of the screen came 9 s in and fewer
than 1000 screen locks happened, so the menu art isn't drawn through LockScreen.

Real cause: render table `+0xb4` (`d3d.ren 0x10021900`, CreateSurface(w, h)) asks
DirectDraw for a system-memory surface (caps `0x840`, flags `7`) with **no pixel
format**, so it inherits the 32-bit screen format. The engine locks it (`+0xc0`),
takes the pitch from `+0xbc` (surface desc copied to obj+4 at creation), and
writes RGB565 with that 32-bit pitch: the half-width rainbow image. `+0xc8`
(`0x10020ec0`, "optimized" surfaces → textures, converting via `0x10020aa0` using
`is555`) reads the same surfaces back as 16-bit, which is why the glowing buttons
looked right, and why forcing 555 broke them.

Fix (proxy v7): while `+0xb4` runs on a 32-bit screen, add `DDSD_PIXELFORMAT`
RGB565 to `IDirectDraw7::CreateSurface` (vtable hook gated by a flag). Plus the
v5 LockScreen conversion for the engine's direct screen writes.

v7 result: 2D images became genuinely 16-bit (log), but the menu backgrounds
turned black and videos stayed rainbow. Why:
- Engine 2D draws to the screen with copy fn `0x1cb0d40`/`0x1cb0de0` take a fast
  path (`0x1cb0afa`) through render table `+0xd8` (`d3d.ren 0x10021bf6`): images
  with a texture version (obj+0x84) are drawn with Direct3D (glowing buttons);
  the rest go to `0x10021b14`, a plain DirectDraw `Blt` onto the back buffer
  (`0x10021bd7`, DDBLT_KEYSRC when transparent). DirectDraw doesn't convert
  formats, so 16-bit → 32-bit Blts fail silently: black.
- Videos (`0x1d1af50`): the engine gets the back buffer via `+0xa4`
  ("BACKBUFFER"), locks its own frame surface (created at `0x1d1aa17`, flags 7,
  caps 0x800, no pixel format, through the renderer's DirectDraw 7 object from
  `+0xa4`), calls `SmackToBuffer` with 565/555 flags from `+0xb0`, then `Blt`s it
  stretched onto the back buffer (`0x1d1b08c`).

Fix (proxy v8): DirectDraw vtable hooks. CreateSurface: on a 32-bit screen,
system-memory surfaces requested without a pixel format (not textures, primary,
back buffer, z-buffer) are created RGB565. Blt: 565 source onto 32-bit
destination is done in software (`blit_565_to_32`: nearest-neighbour stretch,
source colour key), anything else goes to DirectDraw.

## Conclusion of the colour investigation (14 Dec 2026)

Proxy v10/v11 diagnostics on the work PC: renderer fullscreen (windowed=0),
requested 1920x1080 16-bit; DirectDraw and Windows both report a real 16-bit 565
display; the renderer's back buffer is **32-bit**. DirectDraw's CreateSurface and
Blt are implemented by `C:\WINDOWS\SYSTEM32\AcGenral.DLL` — Windows'
application-compatibility shims, applied from the built-in database (no
compatibility options set on `client.exe`). So the rainbow 2D is Windows'
16-bit emulation interacting with the engine's direct 16-bit writes, and differs
per PC. Decision: stop patching DirectDraw; v0.1 replaces `d3d.ren` with our own
OpenGL renderer. See `renderer-interface.md`. Proxy screen hooks stay in the
code, off by default (`Fix32BitScreen=0`), with the diagnostics.

## Frame clock and mouse turning (14 Dec 2026)

- `default.cfg` can cap the frame rate with the engine's `MaxFPS` console variable
  (client.exe clamps it to 10..200; 0 = no cap). The options menu's "Limit Frame Rate"
  writes 30 or 0. A value of 60 held the game at 57-59 fps.
- With the cap raised, walking looked as smooth as the frame rate but turning the view
  looked like ~60 fps. client.exe reads `GetTickCount()` once per frame (0x1cd42c3) as
  the frame time, and the mouse code measures each frame's movement against the previous
  frame's reading. GetTickCount only changes every ~15.6 ms, so above ~64 fps the mouse
  effectively updated at ~64 Hz.
- Proxy v12 points client.exe's GetTickCount import at a 1 ms clock built on
  QueryPerformanceCounter (`[Proxy] PreciseTimer=1`). The mouse timestamps use the same clock.

## Frame monitor (renderer test 39, 18 Dec 2026)

F10 (ini `FrameMonitor` / `FrameMonitorKey`) shows a panel in the top-right corner, refreshed
4 times a second, with a graph of the last 240 frame times (0-50 ms; white line = typical frame,
red line = twice that). A frame is the time between successive SwapBuffers returns.
- FPS / FRAME: over the last 2 s. 1% LOW: the frame rate of the slowest 1% of frames. WORST: the
  longest frame in the last 2 s.
- JITTER: average change in frame time from one frame to the next (pacing; steady = near 0).
- HITCHES: frames in the last 10 s over twice the typical (median) frame and at least 4 ms over it.
- BUSY: frame time minus WAIT, i.e. the frame rate the work alone would allow (headroom with vsync).
- GAME: time outside the renderer's 3D and present (game logic, the game's 2D drawing through our
  blitter, and the MaxFPS limiter's sleep). 3D: RenderScene. 2D: converting / uploading the 2D
  layer and compositing (includes the monitor). WAIT: inside SwapBuffers (vsync and GPU).
The 5-second perf line in the log now also has the 1% low, jitter and hitch count.
- Test 40 adds a VIEW line: while the view is turning (over 20 deg/s), how many times per second
  the camera's orientation (SceneDesc +0xd0) actually changes, the share of frames where it didn't
  change at all (STILL), and UNEVEN = average frame-to-frame change in turn speed relative to the
  average speed. Scroll Lock (ini FrameTraceKey) logs the next 600 frames: frame time and view turn.
  Purpose: check the report that mouse look feels choppy while the frame rate is steady.
- 18 Dec: with the monitor, keyboard turning updates the view at the full frame rate (100/s) but
  mouse turning only ~60/s. Proxy v13 exports RingmasterMouseCounters (frames the game read the
  mouse, frames that got movement, raw reports from Windows); renderer test 41 shows them as
  "MOUSE IN n/S  REPORTS n/S" to tell whether the input side or the game side loses updates.
- Resolved the same day by installing proxy v13 alongside renderer test 41: mouse turning is
  smooth and the monitor agrees. v13 only adds the counters, so the installed proxy was most
  likely older than v12 (without the 1 ms frame clock, PreciseTimer). The proxy log's first
  line names the version ("kpc_dinput proxy vNN").

## Back-buffer count left unwritten: crash after a mid-game resolution change (18 Dec 2026)

RenderStruct +0xe4 is GetBackBufferCount(uint32_t *out): the original (d3d.ren 0x1002278e) reads
the primary surface's description and writes dwBackBufferCount (1 fullscreen, 0 windowed). The
engine passes it to cshell through ILTClient +0x1b8 (client.exe 0x1cb22b0); cshell 0x200e2770
prints "BackBufferCount: %i" in error.log and stores count + 1 in its screen-fade state, which
sizes a loop. Ringmaster only logged the call ("UnknownE4"), so cshell read stack garbage: 0 and
4 by luck at startup, but 64395512 after PaulloDEC's profile switched the resolution mid-game
(launcher test 1 had set autoexec.cfg to 1280 x 720; the profile said 1920 x 1080). cshell then
created surfaces until it overran memory (crash at cshell+0x23f19). Fixed in renderer test 56.
Also seen in that run: psycho.exe passes `+DisableJoystick 1` (a registry value left from the
crash tests); harmless while the proxy hides joysticks.

## Close pass, model lighting, alt-tab (18 Dec 2026, renderer test 57)

- **Close pass.** The original sorts objects flagged 0x40 ("really close": the first-person
  weapon and its effects) into their own visible sets (VS_MODELS_CLOSE, VS_SPRITES_CLOSE,
  VS_SPRITES_CLOSE_NOZ, VS_MODELS_TRANSLUCENT_CLOSE; d3d.ren 0x1002b6a0, 0x100267f0) and draws
  them after everything else (0x1002b9a0): clear the depth buffer over the view rect, set
  0x1016672c = 1 so every list draw takes its CLOSE list, draw models, canvases, sprites,
  translucent models. Ringmaster drew the weapon with the other solid models, so no-depth
  sprites (lens flares) drawn later covered it. Test 57 adds the same close pass.
- **Model lighting.** The original (0x10014a90) samples the light grid at the model's position
  (0x10010af0), and adds a light of that colour (grid / 255) 128 units from the model towards
  the camera (radius 262144), then up to 3 dynamic lights. Ringmaster used the lightmap of the
  BSP node's splitting polygon, which can be anywhere in the node: wrong places went dark.
  Test 57 uses the light grid's colour at the model (as an even colour; the original's
  front-lit shading per vertex is not copied yet). `[Display] ModelLighting=0` = old method.
- **Alt-tab.** The engine's window procedure (client.exe 0x1ca6be0) handles WM_ACTIVATEAPP:
  switching back runs 0x1cf34f0, which shuts the renderer down and starts it again (with
  ShowWindow SW_RESTORE), the same restart as a resolution change, where the unwritten
  back-buffer count (fixed in test 56) could crash. Test 57 logs "window activated /
  deactivated" to confirm.

## Model lighting, per vertex; alt-tab focus (18 Dec 2026, renderer test 58)

- Test 57's even grid colour made models never look shaded: in the level-1 snapshots the light
  grid (9 x 5 x 13 cells of 350 units) reads 255 at every model, and half its cells are 255.
  The original's shading comes from its software vertex lighting (d3d.ren 0x10013f16): no
  ambient; for each light (the grid colour placed 128 units from the model towards the camera,
  radius 512 as r^2 = 262144; then up to 3 dynamic lights), colour x (1 - d^2/r^2) x
  max(0, n . direction), summed, capped at 1, x 255. Normals are vertex bytes / 127. So faces
  turned away from the camera go dark, and dark grid areas dim the whole model. Test 58 does
  this per vertex.
- Alt-tab: switching away restarts the renderer (engine 0x1cf34f0); Ringmaster's Init pulled
  the window to the front every time, so the player could never leave (the cursor showed,
  centred, nothing else appeared). Test 58 only brings the window forward on the game's first
  start, and place_window no longer activates. The renderer log now continues across the
  engine's reloads (it was wiped on each one).

## Model lighting in the original: full research (18 Dec 2026, no code changed)

PaulloDEC reported test 58's per-vertex lighting looked wrong; this is the complete picture from the
original model draw (d3d.ren 0x1000fae0 onward), checked against d_ren's SceneDesc layout.

SceneDesc fields involved (d_ren names): +0x1c "model add" (RGB, the ModelAdd console command),
+0x28 "model directional add" (ModelDirAdd), +0x50 global light scale (copied to 0x10166580),
+0xe8 / +0xec model hook function and user data. In PaulloDEC's snapshots (level 1): model add and
directional add 0, light scale 1, no model hook.

Per model, two colours (0..255 per channel):
- **Ambient A** (0x1011f968): the object's colour bytes (+0x38..+0x3a; 0 if console variable
  0x100443cc is on and the object has flag 0x4 and alpha 255), + model add, + (unless object
  flag 0x200, "no light") the dynamic lights at the model's position (0x100164b0, the sprites'
  formula), x light scale, clamped 0..255. The model hook (if any) is then called with
  ModelHookData {object, flags 1, object flags, light_add = &A} and may change A.
- **Directional D** (0x1011f910): 0 for models with flag 0x8; otherwise the light grid at the
  model's position (0x10010af0) + model directional add, x light scale, then capped per channel
  at 255 - A (so A + D <= 255). (0x10011110 can then darken it for cloud shadows: a sky poly
  with flag 0x8000 above the model and the global pan texture.)

Vertex colour, models without flag 0x8 (0x1000f0a0): a table of 16 colours A + k x D/16
(k = 0..15); each vertex takes entry ((n . L x 1024) + 0x20000) >> 14, n = vertex normal bytes
(+-127), i.e. k = floor(8 x (n.L + 1)) clamped 0..15. So colour = A + D x k/16: facing the
light ~ A + D, facing away exactly A (black if A is 0). L is a fixed WORLD direction towards
the light: (0, 0.894, 0.447), i.e. from above and a little towards +z (startup constant
-(0, -2, -1)/sqrt 5 at 0x1011f998; it is taken through the context matrix 1 and back out
through the node matrices built with the same matrix, which cancels).

Models with flag 0x8 (player body parts, gibs, spawners in the snapshots) take a different
path (0x10010683 -> 0x10014d90 / 0x10014a90): per-vertex lights, the grid colour as a light
128 units from the model towards the camera (radius 512) plus up to 3 dynamic lights, each
colour x (1 - d^2/r^2) x max(0, n.l), no ambient seen in the loop (to finish: whether A is
added there).

So what test 57 and 58 got wrong: 57 used an even grid colour (no shape at all); 58 used the
flag-0x8 camera-side light for every model. Most models (enemies, pickups, props, the weapon)
should be lit from a fixed direction above, in 16 bands, plus the ambient A (often 0).

## Alt-tab: the engine is never told; launcher group boxes (18 Dec 2026, renderer test 60, launcher test 6)

- PaulloDEC's test 59 run (alt-tab tried in-game and from the menus, then Task Manager): the renderer
  log has **no WM_ACTIVATEAPP at all**, and the input proxy log shows the keyboard and mouse were
  never taken away by Windows. Even Task Manager coming to the front produced nothing.
- Why the cursor sits in the middle: the engine's main loop (client.exe 0x1ca6963..0x1ca699f)
  calls SetCursorPos(centre of the window) every frame while 0x1d41ac8 is set and 0x1d49f44 is 0.
  0x1d49f44 is the engine's "switched away" flag, set only by its WM_ACTIVATEAPP(FALSE) handler
  (0x1ca6d35) and cleared on reactivation. With no message, the cursor is pinned forever.
- The engine's window procedure does not swallow Alt+Tab: WM_SYSKEYDOWN only handles the console
  key; WM_SYSCOMMAND only blocks SC_KEYMENU (0xf100) and screensaver/monitor power. The window is
  an ordinary top-level window (CreateWindowExA, no parent, style 0x10810000).
- Cause still open. Test 60 logs every focus message reaching the window, reports which window
  Windows really has in front (a watcher thread, every 0.2 s), checks the window hook is still
  ours, and counts messages through the hook. If another program is in front for 0.4 s and the
  engine was never told, the watcher posts WM_ACTIVATEAPP(FALSE) itself (lParam 'RING'), and
  TRUE when the game is in front again ([Display] FocusFallback). On switching away in
  fullscreen the window is minimised, as DirectDraw fullscreen did ([Display] MinimizeOnSwitch).
  The watcher is stopped in DLL_PROCESS_DETACH, since the engine unloads the renderer on restarts.
- Launcher tab corruption: the pages had WS_CLIPCHILDREN, and with visual styles a group box
  paints only its frame, so the page never painted the area inside each group box; the previous
  tab showed through. Pages no longer clip children; group boxes clip their siblings instead.

## Alt-tab crash; levels whose chrome texture is missing (18 Dec 2026, renderer test 61)

- Test 60 log: about 0.4 s after start something wraps the game window on top of our hook
  (GetWindowLongPtrA returns ffff0b8d, a proc handle, so the layer was set through the wide API).
  Ordinary messages still reach us (~400 a second), but no WM_ACTIVATE/NCACTIVATE/ACTIVATEAPP/
  KILLFOCUS ever did: that layer appears to keep them. The watcher saw the browser come to the
  front and posted WM_ACTIVATEAPP(FALSE); the engine then ran its switched-away path
  (0x1ca6d0a: unbind textures, DeleteContext, Term) and **unloaded d3d.ren from inside that
  message**, so the return into ring_wndproc landed in freed code: the crash. With the old
  unhook it was worse still: the hook could not be removed under the other layer.
- Test 61: d3d.ren pins itself (GetModuleHandleEx PIN) and stays loaded for the whole run; the
  window is hooked once and never unhooked; texture names cached outside the engine's texture
  objects (falloff, canvas, frame monitor) are cleared when the GL context is deleted. The log
  now names the module that owns the layer on top of ours.
- Chrome missing after loading a level-2 save: not a Ringmaster fault. The level's
  WorldProperties EnvironmentMap is `Textures\Chrome.dtx` (four worlds in PSYCHO.REZ ask for
  it), which does not exist (only `textures\r1m2\CHROME.DTX` does); error.log shows
  "Couldn't find texture Textures\Chrome.dtx". cshell 0x200c83xx runs `EnvMap <value>` from
  the world properties (default `Textures\metal2.dtx` only when the property is empty), and the
  engine's EnvMap command (client 0x1cbd4c0) stores the failed load (0) at RenderStruct +0x100,
  so the original d3d.ren would draw no chrome there either. Possible fix for later: fall back
  to metal2.dtx when the named texture is missing.

## First alt-tab leaves the picture on screen (18 Dec 2026, renderer test 62)

- Test 61 (no crash): the layer on top of our hook is Windows' OPENGL32.DLL (wide proc
  5662f450). First alt-tab after start: no activation messages reached us; the watcher posted
  WM_ACTIVATEAPP(FALSE); the engine shut the renderer down and the window minimised, yet the
  last frame stayed on screen until Ctrl+Alt+Del. After coming back (Init #2) every later
  alt-tab produced real WM_NCACTIVATE / WM_ACTIVATE / WM_ACTIVATEAPP and worked normally.
  Reading: the driver held the first window in exclusive fullscreen (opengl32 keeping the
  activation messages and the scan-out), and the desktop switch ended it.
- Only the first start ran bring_to_front, which toggled HWND_TOPMOST on a window covering the
  monitor. Test 62 drops the toggle (AttachThreadInput + SetForegroundWindow remain) and adds
  [Display] Overscan=1 (window one pixel taller than the monitor) as a fallback to try.
- PaulloDEC (18 Dec): test 62 alone did not cure it; Overscan=1 did, and alt-tab now works from the
  menus and in-game. Overscan is now on by default (renderer test 63) and on the launcher's
  Display tab with MinimizeOnSwitch and FocusFallback. Worth watching: a window that is not an
  exact match may be composed by DWM instead of flipped, so check the frame monitor for added
  latency or pacing changes.

## Water (18 Dec 2026, renderer test 64)

PaulloDEC's snapshot looking down at water (R1M1 area, camera (2050, -433, -67)) and screenshots:
vanilla shows a textured, see-through surface; underwater a strong blue tint and a slow wavy
distortion of the world and the weapon. Ringmaster showed no surface and a white wash underwater.

- **The surface is a container, not a polygrid.** Object type 9 (CWater), world data with 56
  polygons; the top is `textures\r1m1\ct_water1.dtx` (plain 128x128 DTX, no animation or
  command string), surface flags 0x1089 (0x8 see-through). Client copy: flags 0x41210101,
  colour 255 255 255 alpha 178. Server copy (same world data, also in the level's node lists):
  flags 0x40000101, colour 0 0 0 alpha 255. In all 22 shared pairs only the client copy has
  object flag 0x200000.
- d3d.ren's type table (0x10046058, 20 bytes a type) gives type 9 the world-model handler
  (0x100305e0); type 7 is VS_POLYGRIDS (handler 0x1002d890), type 6 VS_PARTICLESYSTEMS.
  World models whose first polygon has surface flag 0x8 go to VS_WORLDMODELS_TRANSLUCENT
  (0x10030af1..0x10030b2e), drawn sorted by 0x10030ce0 / 0x10030d00.
- Ringmaster's object walk skipped type 9 altogether. Test 64 draws containers as world
  models; see-through ones (first polygon flag 0x8) after the solid scene, client copy only,
  blended by object alpha through glBlendColor (constant alpha), depth writes off.
- Polygrids exist only for the game's water-surface special effects (cshell 0x200596xx:
  CreateObject type 7, SetupPolyGrid, FitPolyGrid, SetPolyGridTexture, "FlowingWater" updates),
  driven by server messages; none at this spot. Still to do where levels use them.
- **Underwater, the game** (cshell 0x200cc990 each frame -> 0x200b9a10 per container at the
  camera) sets for water: a light scale (camera-FX object +0xd8..+0xe0 via 0x200b75b0, flag
  +0xd4), a light add (engine +0x250), fog on 0..2048 colour (191, 216.75, 242) via the Fog
  console variables, and a "warble" flag (+0x180); on leaving it runs `ModelWarble 0`. The
  white wash in Ringmaster is that pale fog without the blue light scale.
- **The original's warble** (d3d.ren console variables, table 0x10044xxx {name, ?, int*, float*,
  default}): WarbleScale 0x10166828 (0.92), WarbleSpeed 0x10166888 (25), WarbleWorld int
  0x10166928, WorldWarbleScale 0x100443c4 (16), WorldWarbleSpeed 0x100443c8 (90), ModelWarble int
  0x101668b0. Per-vertex warble (0x10011040): a 32-entry table (0x100114a0) of
  WarbleScale + (1 - WarbleScale) * sin(...) with phase advancing by WarbleSpeed * frame time
  (0x1001db66) scales each camera-space vertex before projection. World warble: 256-entry
  sin/cos tables x WorldWarbleScale (0x10016360), phase by WorldWarbleSpeed. WarbleWorld sets
  0x10166574. What turns them on underwater is not found yet: test 64 logs these variables, the
  scene's light colour/scale/add (+0x38..+0x64) and the FOV whenever they change.
- Also resolved: the model-lighting unknown console variable at 0x100443cc is **TintModels**
  (default 1).
- Test 64 feedback: the surface appeared but the pier and other things showed through or under
  it. Cause: many flag-0x8 world models (pier planks, fences, grates: colour 0 0 0, alpha 255,
  texture holes) went to the see-through pass without depth writes. Test 65 blends only world
  models with object alpha < 255; the rest stay solid with alpha testing.
- Underwater log (test 64): WarbleWorld / ModelWarble stay 0; the fog switches to 0..2048,
  colour (191, 216, 242); the scene's **light add** (SceneDesc +0x5c..+0x64) becomes
  (0, 0.1, 0.35); and the game changes the **FOV** each frame (1.5708/0.8836 -> 1.6736/0.9414
  ...), which is the wave. Above water the light add also flashes (0, 0, 0.24 fading to 0).
- The original draws the light add (d3d.ren 0x1001c5e9..0x1001c7a7) when any component exceeds
  0.001: a 4-vertex fan over the view, colour = add x 255, depth off, SRCBLEND ONE / DESTBLEND
  ONE. Test 65 does the same after the close pass (so the weapon is tinted too).
- Hor+ rebuilt the vertical angle from the horizontal one alone, dropping any separate change
  the game makes to it. Test 65 carries over changes of the game's vertical/horizontal ratio
  relative to the ratio that has held for 60 frames.
- Test 65 feedback: water still showed through walls and floors from a distance. Cause: the
  close (weapon) pass clears depth and reruns phases 2 and 3; see-through world models now
  belong to phase 3, so the water was drawn again over the cleared depth. Test 66 keeps world
  models out of the close pass.
- Test 66: placement right, but the surface too bright and too opaque. PaulloDEC's screenshots (same
  spot): vanilla water RGB mean (11, 59, 51), spread ~11; Ringmaster (18, 95, 82), spread ~31.
  ct_water1.dtx has DTX flags 0x0a (alpha mask): 4-bit alpha averaging 0.755 (5-95% 0.67-0.87).
  Test 67 blends see-through world models by texture alpha x object alpha (unit 0 combine,
  alpha = TEXTURE x CONSTANT), ~0.53 for the water, alpha test off for the draw.
- Test 67 looked unchanged to PaulloDEC: the change in opacity (0.7 -> ~0.53) was small next to the
  real difference, brightness. The original's translucent world-model walk (0x10030db0) builds
  each vertex from the polygon's own vertex colour through the light-scale tables
  (0x10166cac/dac/eac = i x light scale, built at 0x1001d847) and alpha 0x101666f0, which is only
  ever set to 0xff; no lightmap is applied and no blend states are set (the pass at 0x1002be5f
  follows the line-system passes and inherits their source-alpha blending). So on screen:
  texture x white, blended by the texture's own alpha; object alpha unused. ct_water1 texture
  colour (palette order bytes 1-3) averages (4.8, 71.8, 52.1); x its alpha (3.6, 54.2, 39.3),
  spread (9.1, 11.7, 10.1); vanilla measured (10.6, 59.1, 51.0), spread (9.0, 11.7, 11.2).
  Ringmaster lightmapped the surface with Saturate x2 (95 green). Test 68 draws see-through
  world models without lightmaps, vertex colours, texture alpha only.

## Decompilation of the original renderer (19 Dec 2026)

Ghidra 12.2 headless over d3d.ren with the known names applied (`tools/ghidra/`); the full results
are in `docs/render-state-map.md`. Corrections and additions to the notes above:
- d3d.ren is Direct3D 6 (IDirect3D3 / IDirect3DDevice3), pre-transformed vertices (FVF 0x1c4).
- 0x10035980 is not a light walk: it is the generic visible-list iterator (`VisList_ForEach`:
  calls a draw function per entry, filters on flag 0x1 / mirror 0x400). It does **not** sort, so the
  translucent world models (0x10030ce0) are drawn in list order, not sorted. Sprites are sorted
  (0x1002fed0).
- The original never writes ALPHAFUNC or ALPHAREF, so its alpha test (default ALWAYS) never
  rejects anything; holes come from blending.
- Alpha-mask textures are created ARGB4444 when the device offers it (0x10022d50).
- Water: blend states settled (texture alpha, SRCALPHA / INVSRCALPHA, z writes off, inherited from
  0x1001ade0 via the line systems, which restore DESTBLEND). Ringmaster's opaque look: the server
  copy of the container (alpha 255) is drawn as a solid world model since test 65.
- The original's node object walk (0x100362f0) stops at the first object with +0x13c != 0 and skips
  flag 0x1000. Confirmed with the 19 Dec pier snapshot: +0x13c is set on every **server** copy and
  node lists hold the client's objects first. **Correction to the 18 Dec water notes above:** the
  white, alpha-178 container (flags 0x41210101, flag 0x200000) is the server's copy; the black,
  alpha-255 one (flags 0x101) is the client's and the one the original draws. Ringmaster test 69
  walks the lists as the original (render-state-map.md).
- Console variables: the full table (109 entries) is in `tools/ghidra/cvars.tsv`. The float at
  0x10166920, called the mirror flag above, is the `VisInterval` variable in that table.
- Line-system segment flag bit 0 is not "draw": clear means a one-pixel line from vertex 0 to 1
  (0x100279b0), set means the ribbon fan. 0x1002b6a0 is the model object handler (solid /
  see-through lists by object alpha), not a close-object sorter. Render table +0xf4 / +0xf8 are
  SetSkyBox / EnableSkyBox (renderer-interface.md corrected).
- Model lighting correction (19 Dec): with object flag 0x200 the original uses **no** light grid:
  D = (255 - A) x light scale (0x1000fae0). The "Model lighting in the original" section above has
  D from the light grid for all models; that holds only without 0x200. Flag-0x8 models' dynamic
  lights use radius 2r and colour byte / 255. The original culls model back faces. Details:
  render-state-map.md, "Model lighting, checked against the code".
- Field of view (19 Dec): the game always sets fov y = fov x x (height / width) linearly (all 120
  logged pairs: 0.5625 at 16:9, through cutscene zooms and the underwater wave). Test 65's Hor+
  "carry the game's vertical change" (tan ratio, re-based after 60 still frames) was a misreading
  and made cutscene framing pop when a zoom settled; removed in test 73 (Hor+ from fov x alone).
- Draw order: see-through models before see-through world models (original rows 8 and 13); in one
  mixed pass the intro's crystal ball covered the see-through pillars (world model at (88, 448, -93),
  first surface 0x1089). Test 73.
- Decals (19 Dec): the one-frame splats are expected. The original clips each flat sprite to the
  polygon at +0x154 and, with flag 0x4, keeps the clipped copy in its own pool of 1024
  (cv_SurfSprites), drawn every frame from the polygons. Test 75 implements this.
  render-state-map.md, "Decals".
- Black splat cards (test 75 feedback): 5 of 40 logged splats use a 32x32 SPRITETEXTURES\SPLATS
  texture without an alpha mask (TextureData +0x14 bit 0x2 clear). The original has no colour key for
  3D textures (SetColorKey only on 2D blit surfaces, 0x10021900 / 0x10021b14; COLORKEYENABLE stays 0)
  and no texture-dependent blending in its sprite or decal drawers, so these would be cards there
  too. Ringmaster's older note calling the canvas keying "like the original's colour key" was wrong.
  Test 76 keys black on flat sprites and decals with no alpha mask ([Display] KeyFlatSprites=1).

## Bindings, the mouse wheel and the controls menu (20 Dec 2026, research only, no code changed)

Engine side (`client.exe`):

- Console commands: `AddAction`, `EnableDevice`, `RangeBind`, `RangeScale`, `Scale`, `Bind`,
  `ListInputDevices`. Trigger aliases `##x-axis`, `##y-axis`, `##z-axis` exist alongside the
  DirectInput object names (`X axis`, `Z axis`, ...).
- Writer `0x1cd5f40` (saves the binding table to autoexec.cfg): `AddAction <name> <n>` for each
  action, then per enabled device `enabledevice`, one `rangebind "<dev>" "<trigger>" [low high
  "<action>"]...` per trigger, then `scale` or `rangescale`. Each trigger record keeps a list of
  `{float low, float high, ?, action*, next, convar*}` at `+0x138`. Keys are written with
  `0.000000 0.000000` (no range).
- Per-frame evaluation `0x1cd4220`. Trigger object type at `+0xe4`: 0 button, 2 absolute axis,
  3 relative axis (mouse), 4 POV. Relative axes go through the same `InputRate` filter as mouse
  look (findings above), are scaled by `+0x108`, and reset to 0 at the end of the frame. For an
  action with a non-zero range the action bit is set when `low <= value <= high` that frame
  (`0x1cd4b46`); with a zero range the action is on whenever the value is non-zero. Action
  index -1/-2/-3 feeds the three look axes directly; other negative indices set a console
  variable ("abs/rel Trigger ... set console var").
- So the wheel should bind with no engine change, e.g.
  `rangebind "##mouse" "##z-axis" 0.1 1000 "NextWeapon" -1000 -0.1 "PrevWeapon"`
  (untested in game). Catch: the input proxy merges axis events per frame (coalesce.c), so
  wheel notches in neighbouring frames read as one held press and the weapon changes once.
  The proxy would need to hand the wheel over one notch per press, with an empty frame between.
- The input proxy already delivers buttons 0-4 (left, right, middle, side 1, side 2) and the
  vertical wheel from Raw Input (`rawdecode.c`; SysMouse instances X=0, Y=1, wheel=2,
  buttons=3..7). Raw Input reports no more than five buttons; extra buttons on gaming mice
  usually arrive as keys from vendor software. The horizontal wheel (`RI_MOUSE_HWHEEL`) has no
  DirectInput SysMouse object, so it would need proxy-made objects.
- Keys bind by DirectInput's object name, which is in the Windows display language
  ("Leertaste" on German Windows). A launcher writing English names needs the proxy's planned
  fixed English key names first.

Menu side (`cshell.dll`; corrected 22 Dec, see "Controllers and bindings" below: it does know the
wheel, for movement actions only):

- Knows the mouse as `Left/Right/Middle Mouse Button` (+ double-click); no side buttons. Writes `rangebind "Keyboard" "%s" 0.0 0.0 "%s"`, `bind "Mouse" "%s" "%s"` and
  `rangebind "##joystick" ...` (joystick axes with two ranges).
- Clearing an action (`0x2001c080`) walks every binding the action has and clears it by
  device type (1 keyboard, 2 mouse, 4/8 joystick), so it also clears wheel and side-button
  bindings it cannot show. `bind "Mouse" "<trigger>" ""` on the wheel would likely drop both
  wheel directions. Still unchecked: how the menu's list shows a binding it cannot name.

## Texture filtering in the original (21 Dec 2026)

- `0x1001f230` (per frame, when the value changes): stage 0 MINFILTER and MAGFILTER = POINT (1)
  or LINEAR (2) from the console variable `Bilinear`; MIPFILTER = 2 (D3DTFP_POINT) always, so the
  original never blends between mipmap levels. MIPMAPLODBIAS from `MipmapBias`.
- `Bilinear` defaults to 1 (variable table entry `0x10044484`: name, storage `0x10166770`,
  default 1.0). So the original look is bilinear with nearest-mipmap selection
  (GL_LINEAR_MIPMAP_NEAREST); `Bilinear 0` gives GL_NEAREST_MIPMAP_NEAREST.
- `r_StartOptimized2D` / `r_EndOptimized2D` switch to POINT for 2D blits when `FilterOptimized`
  is 0 and back to LINEAR afterwards; `MipmapOffset` (Tex_Build `0x10025010`) skips top mipmap
  levels per texture group. Neither applies to Ringmaster's 2D layer or texture upload.
- Ringmaster before renderer test 87 always used trilinear (GL_LINEAR_MIPMAP_LINEAR). Test 87
  adds `[Display] TextureFilter` (0 nearest, 1 bilinear as the original, 2 trilinear, 3-6
  anisotropic 2x-16x), applied to game textures only; lightmaps and the 2D layers stay LINEAR.

## Gamma and monitor choice (21 Dec 2026)

- Original gamma (d3d.ren `0x1001f0e0`, every frame): reads console variable `Gamma`; when it
  changed, and only in fullscreen (`DAT_10167098 == 1`), builds the DirectDraw gamma ramp
  `ramp[i] = pow(i * (1/255), Gamma) * 255`, the same for red, green and blue (constants
  `0x10042278` = 1/255, `0x10042270` = 255; pow at `0x10038fe0` with x = i/255, y = Gamma).
- Game menu (cshell `0x20032250`): Gamma clamped 0.05..2.0; slider = 100 - Gamma * 50 (50 = 1.0;
  higher slider = lower Gamma = brighter).
- Ringmaster (renderer test 88): same curve as a GLSL pass over the finished frame (3D + 2D),
  before the F12 screenshot and the frame monitor; windowed too; skipped at Gamma 1.0; the
  desktop's gamma ramp is never touched. Launcher: Brightness dropdown on the menu's 0-100 steps.
- Monitor: the original used the primary display only. Ringmaster `[Display] Monitor` = Windows
  device name (`\\.\DISPLAYn`), empty or not connected = primary; borderless window covers that
  monitor, windowed mode is centred on its work area, GetSupportedModes lists its own modes.
  On a portrait monitor the game's picture keeps its aspect (letterboxed).

## Controllers and bindings (22 Dec 2026)

Addresses: `client.exe` 1.13 and `cshell.dll` 1.13 (stamp 0x3A8486D3, SizeOfImage 0x1EB000, base
0x20000000; the engine loads it from a copy with a temporary name).

Engine:

- `0x1cd4220` reads the **mouse one event at a time** and evaluates the bindings after each; the
  action bits are OR'd over the frame. A **joystick** (type 4) gets `Poll`, then up to 64 events in
  one go, evaluated once; button releases are applied after that. So down + up in one batch still
  counts as a press, but up + down in one batch is lost. `JoystickDisable` (`0x1d4b648`) skips the
  device altogether.
- Bindings find their object by name, ignoring case (`0x1cd5c60`). `##N` matches by DirectInput
  instance, which for keys is the DIK code: language-independent, so the launcher writes that when
  it adds a key. Also `##joybutton N`, `##x-axis` etc.
- `RangeBind` (`0x1cbd020`) clears the trigger and then adds the triples given, so the last line
  for a key wins. `Scale` is `0x1cbd0e0`. An action number of -10000 or less sets a console
  variable named after the action (`0x1cd534b`): that is how `AxisYaw` / `AxisPitch` work.
- **A cleared key comes back.** The writer (`0x1cd5f40`) saves a cleared key as an empty line once;
  on the next start `rangebind dev key` with nothing after it leaves no trigger to save, so the
  line is gone the time after, and default.cfg's binding for that key applies again.
  `rangebind dev key 0 0 ""` leaves a trigger that is remembered. The launcher writes that form for
  every key default.cfg binds and autoexec.cfg doesn't mention.

Game (`cshell.dll`):

- Look update `0x200e4840`: `AxisYaw` / `AxisPitch` x `c_JoySensitivity` (options object
  `*(0x201d30e4)` + 0x418) x 0.1 x 0.05 radians **per frame, with no frame time** (original bug:
  a stick turns four times as fast at 240 fps as at 60). `c_JoyDeadZone` defaults to 0.01.
  `c_MouseInvert` (options + 0x7c) flips the stick's pitch as well as the mouse's.
- `AxisForwardBackward` and `AxisLeftRight` are read and thrown away: the game has no analogue
  movement. Its only two speeds are run and walk (action 11, `Slow`; `c_AlwaysWalk` swaps them,
  `0x200baa80`).
- Game state `*(0x201c8de8)` + 0x1398: 1 playing, 2 menus, 3 opening movies, 0xf end movie, the
  rest loading or paused. Byte `0x201d7bb8`: an in-game panel with keys of its own. Byte
  `0x201c4824`: a cutscene that Space skips. Every menu takes arrows, Enter and Esc from
  WM_KEYDOWN (`0x200ccab0`).
- The game's own controls menu ignores joystick presses, takes the wheel for movement actions only
  (as `rangebind "##mouse" "Wheel" -120 -10 "X" 10 120 "Y"`), and clearing an action there clears
  all of that action's bindings, the controller's included. The launcher keeps its own copy of the
  controller layout (ringmaster.ini) and puts it back.

What Ringmaster does (`modules/dinput`, v14):

- The controller (XInput, read on its own thread) is shown to the engine as its one joystick,
  "Ringmaster Controller". Stick directions and triggers are buttons there; look is two axes.
- The look axes are corrected for frame time and for `c_JoySensitivity`, so `LookSpeedX=220` is
  220 degrees a second at any frame rate. Needs `scale "##joystick" "Pad Look X" 0.001`.
- A gentle tilt of the move stick is a button of its own, bound to `Slow`.
- In menus, cutscenes and movies the pad is sent as key presses to the game window instead. The
  game state is only read, never written, and only when the file's stamp and size match 1.13;
  with any other cshell.dll the controller still works in play.
- A button held while the mode or the window focus changes doesn't count until it's let go.
- The wheel is handed over one notch per press, 60 per event (inside the game's own 10..120), with an
  empty read between and at most six waiting.
- Objects can also be found by English names on a non-English Windows.

Checked: unit tests, and the real proxy code in a Wine harness that repeats the engine's reads
(`modules/dinput/test/wine`). **Not checked without the game:** the memory addresses above in the
running 32-bit game, which way is up on the look stick, and real controllers.

### PaulloDEC's own config files (22 Dec 2026)

- Player profiles do hold key bindings: `profiles/<name>.cfg` and autoexec.cfg are written with the
  same content. The launcher writes both.
- The original default.cfg enables the joystick and binds its `##x-axis` / `##y-axis` to stepping and
  walking (`AxisLeftRight` + `StrafeRight` / `StrafeLeft` ranges, and so on). `##x-axis` matches by the
  object's type GUID (`0x1cd5c60`), not by name, so the look stick no longer claims to be an X / Y axis
  (proxy v15); otherwise those lines would sit on it until the launcher's own had been written.
- default.cfg binds keys by number (`##17`); the game's menu writes names (`W`). An existing trigger is
  found by the name it was typed with **or** its DirectInput name (`0x1cd5220`): `"W"` replaces an
  earlier `"##17"`, but `"##17"` doesn't replace an earlier `"W"`, and the key would do both. The
  launcher keeps each file's spelling, then autoexec.cfg's, then default.cfg's, then uses the number.
- default.cfg has no key for next / previous weapon, Rage Orb or Help.

### PlayStation 4 / 5 controllers (22 Dec 2026, proxy v15, launcher test 16)

- Read as plain HID devices (`padsrc.c`), found through the raw input device list: Sony 054C with
  05C4, 09CC (PS4), 0BA0 (its USB adapter), 0CE6, 0DF2 (PS5, Edge). Nothing is written to them.
- Report forms (`dspad.c`; layouts checked against Linux's hid-playstation.c and SDL): PS4 0x01 over USB
  and short Bluetooth, 0x11-0x19 full Bluetooth; PS5 0x01 over USB (64 bytes) with a different order
  from 0x01 over Bluetooth (10 bytes, 78 as Windows pads it), 0x31 full Bluetooth. Windows starts
  Bluetooth ones in the short form; Steam and others switch them to the full one.
- With several controllers the last one touched is used, after the other has been still for half a
  second; they are never mixed, since tools such as DS4Windows show one pad twice.
- Checked with a pipe standing in for the controller, in 32-bit Wine. Not checked: a real one, and how
  fast Windows reports a Bluetooth controller switched off mid-press (until then its last state holds).

## Sound and music (22 Dec 2026, research only, no code changed)

From client.exe and cshell.dll 1.13. Not looked at: the sound and music files themselves, mss32.dll.

**Effects** (Miles 5.0f through DirectSound):
- `cshell 0x200dc510` opens 44.1 kHz, 16-bit, stereo (0xac44, 0x10); `client 0x1d124e0`. Voices from
  autoexec.cfg: `MaxSWVoices` 32, `Max3DVoices` 16. The engine caps the total at 128. When voices run out,
  the lowest-ranked sound (priority plus volume / distance) gives way (`0x1d13bb0`).
- Default provider "None" = the engine's own stereo (`0x1d11b40`): volume linear between the inner and
  outer radius; pan clamped to 75% either side; sounds behind up to 25% quieter. That is the only rear cue.
- **Playing sounds are refreshed every 100 ms only.** `0x1d13c2b add edi, 0x64` (file 0x73c2b, bytes
  83 C7 64) sets the next time; the flag +0x648 gates volume, pan, 3D position and listener
  orientation. So pan and volume move in ten steps a second, whatever the frame rate.
- Reverb: set once at start-up, volume only (`ReverbLevel`), environment 0. No level or event changes the
  environment, so EAX has nothing level-specific to bring back.
- 3D providers are Miles plug-ins (.m3d) from 1999, matched by name (`0x1d13050`).

**Music** (DirectMusic, driven by cshell itself, `0x200ce646` / `0x200ce869`):
- Interactive: groove / intensity / transitions from game events; not a recording.
- The synth port is opened with only the channel groups set (`dwValidParams` 2, one group), so sample rate
  and voice count are Windows' defaults. The documented DirectMusic default is 22050 Hz (stated for
  DMUS_AUDIOPARAMS; for this port it is inferred, to be read back at run time).
- Asking for 44100: `dwValidParams` 0x0A and `dwSampleRate` at +0x14, before CreatePort (`0x200ce920`).
- Risk: DirectMusic is a legacy component. Others report missing tracks in Drakan on Windows 11 23H2 and
  one user on Windows 10; not seen here. Under Wine / Proton its support has long been partial: test on
  the Steam Deck.

Built 22 Dec (proxy v16, launcher test 17), in memory only (`modules/dinput/gamefix.c`): refresh every
10 ms, and the synth asked for 44100 Hz (`DMUS_PORTPARAMS_SAMPLERATE` is 8), falling back to the game's
own request unless Windows answers exactly S_OK. Checked by running the real cshell.dll's music start-up
in 32-bit Wine: before, 22050 Hz; after, 44100 Hz.

## Object-list scenes: everything but the models (22 Dec 2026, renderer test 92)

The information panel (crystal ball) is an object-list scene. Its black backdrop is a line system (cshell `0x200a4d60`:
object type 8, flag 0x40, one quad, all corners black, alpha 1) sized to the panel every frame (`0x200a59a0`). Ringmaster
drew only the models of such scenes, so the level showed through. The original sends every listed object through its type's
handler. Now also line systems, canvases and sprites, in the original's order (`list_effects`): for "really close" objects
(flag 0x40) line systems come before see-through models (`DrawClosePass` 0x1002b9a0), so the ball stands in front of the
backdrop. The same applies to character select, the intermission and the first-person weapon's list. Still left out there:
particle systems and polygrids. The backdrop fits its view exactly (`0x200a75a0`: view size at distance 150), so
`PortraitZoomOut` must not touch this scene: it left a 9% gap and a small ball in tests before 93.

## Save-game thumbnails (22 Dec 2026, renderer test 91)

The game asks the renderer for a picture of the screen (engine table +0x1c0 -> client `0x1cb22d0` -> renderer table +0xec;
file, 242, 182) when the menu opens in a level (`savescreen.pcx`, next to CLIENT.EXE), on a save from play (`0x200ae823`) and
on the third frame of a level (`AutoSave.pcx`). Saving from the menu copies savescreen.pcx beside the save (`0x2002e533`).
The original (d3d.ren `0x10021c36`) locks the primary surface, i.e. the monitor, assumes 16-bit pixels, and writes a
256-colour PCX; on a 32-bit desktop that gives garbled colours. Ringmaster's function was an empty stub until test 91, so
the old file was copied to every save. Now: the middle 4:3 part of the level's last frame, kept in a texture
(renewed every 250 ms), averaged down, median cut, same PCX layout (`thumb.c`; the engine's reader is client `0x1cdd390`).
Saves made earlier keep their old picture until saved again.

## Text over the game (22 Dec 2026, proxy v19)

Captions, middle messages, the message list and multiplayer's text line go through `0x200b2940`, which lays out on 640 x 480
and stretches each letter by width / 640 and height / 480. Captions: font interface/arial.pcf, centred on line 452
(`0x200d5bf0`), wrapped at 480. On 1720 x 720 that is 2.7 x 1.5: wider than the cutscene's 16:9 picture. The four calls
(`0x200d6101`, `0x200d62f8`, `0x200d6483`, `0x200ad5c6`) now go to `uiscale.c`: letters 1:1 like the rest of the HUD (so
HUD size scales them), captions and messages centred, the list at the bottom left.

## Character select blink (22 Dec 2026, proxy v18)

One second after the screen opens (page +0x8d8 = opening time + 1), its draw function `0x20008b90` starts the lights'
1.5 s fade and returns without drawing that frame (`0x20008ba6`-`0x20008c21`). In the original the back buffer still held
an earlier picture; Ringmaster's starts black, so the 3D scene vanished for one frame. `gamefix_charselect` replaces
that piece (`0x20008bce`, 86 bytes) with the same fade set-up that carries on to the normal drawing.

## HUD and menus (22 Dec 2026)

**HUD panels** (cshell `0x2009ff00` base class; eleven kinds: health, ammo, armor, weapons, inventory,
clue, state, score, time, stats x2, info):
- Laid out on a 640 x 480 sheet but **anchored to the real screen**: `0x200a0090` sets the anchor,
  `0x200a0110` turns it into pixels every frame from the live screen size (+0x210 width, +0x20c height).
  8 = right edge, 2 = bottom, 0x40 = centred as a 640-wide group, 0x10 / 0x20 = in proportion.
- Bottom group (state, health, weapons, armor, clue): 0x40, so together in the middle. Inventory, score, time,
  stats: 0x10, so they spread with the width. Info (messages): right / proportional.
- Art and fonts are drawn 1:1, never scaled. So the 2D screen's height alone decides the HUD's size:
  480 = original size, 720 = two thirds, 1440 = one third.
- So a 2D screen with the monitor's shape and a chosen height gives a correctly placed HUD of any size,
  with no change to the HUD code. Ringmaster's 2D layer is already separate from the 3D resolution, and
  the renderer supplies the mode list (`GetSupportedModes`), so any size can be offered.
- `Increase` / `DecreaseHudDisplayLevel`: six presets of visible panels (table `0x20113530`).
- Monster health bars (`0x200b8dc0`): right edge, 1:1. Crosshair (`0x200e2d80`): centre, 1:1.

**Menus** (`0x2002a5f0` on): background drawn from its own size to the whole screen (stretched); positions
x * width / 640, y * height / 480 (`0x2002ae50`, 29 callers); fonts 1:1. Right at 4:3 only; on wider
screens stretched, with text that doesn't grow with the art. Size is re-read when the menu opens
(`0x2002bea0`). They need a 4:3 2D screen while the HUD needs the monitor's shape: change the 2D screen
size when the game goes between menu and play, or map the menus' drawing into a centred 4:3 area.

**Target marker** (`0x200e3da0`): projects the target with the game's own field of view, which doesn't know
about Ringmaster's widened view. By the numbers it lands too far from the centre at 16:9 (about a third,
sideways); not yet seen in the game.

**How Ringmaster does it** (renderer test 89, input proxy v17; `modules/renderer/ui.c`, `modules/dinput/uiscale.c`):
- The engine takes the 2D size from the renderer: client `0x1cf34f0` writes the mode's size to rs +0x40 / +0x44,
  then calls `r_Init`, which may write another. Everything (cameras, movies, `GetSurfaceDims` of the screen) reads
  those. So the 2D screen has the monitor's shape and 72000 / HudSize lines: 1720 x 720 on 3440 x 1440 at 100%.
  The game's ScreenWidth / ScreenHeight only size the window in windowed mode.
- Menus: while one is up the game is told the screen is 640 x 480 (engine table +0x174 for the screen surface, and
  the sizes cached at screen object +0x1fc..+0x210 and menu +0xfd8..+0xffc). It draws in the top left corner; the
  renderer shows only that part, 4:3, full height. In proxy, not renderer: the engine unloads d3d.ren on a restart.
- Which: game state (shell +0x1398) 1 playing, 6 paused, 7 multiplayer screen = real size; others = menu; also menu
  open (menu +0xfd0 == 2), in-game book (byte `0x201d7bb8`), screen object (shell +0x138c, kind at +4) 2 or 5.
  The intermission and character select are menu pages.
- Hooks (cshell): menu open / close `0x2002a6f0` / `0x2002ad20`, book `0x200dd160` / `0x200dd420`, screens `0x200ad1b0`,
  frame `0x200cd990`, panel position `0x200a0110`, monster bars `0x200b8dc0`. All or nothing, bytes checked first.
- Movies: the player stretches or centres them on the 2D screen; the stand-in DirectDraw notes where, and the
  renderer shows just that rectangle in the movie's own shape until the game draws something else.
- Cutscenes force a 16:9 picture (`0x200d33c0`, `0x200d3540`): on ultrawide that has bars at the sides. Kept, and
  given the widened view like any main view.
- Ultrawide: panels anchored to the sides move into the middle 16:9 part (`HudMiddle`).
- Target marker: the camera field of view the crosshair code asks for (engine table +0x2d4) is answered with the
  picture's real one.
- Enlarging: Catmull-Rom limited to the neighbouring colours (`UiFilter` 1), premultiplied so there is no dark rim.
- Sliding panels (`0x200a0420`): +0x68 = pixels still to go, of the width +0x48; the information panel waits with 29%
  showing (`0x200a56c0`). On ultrawide it moves at the real edge up to there, then on to its place (proxy v18).
- A page drawn over a movie frame in the same frame ends the movie view (renderer test 90): the likely cause of the
  one wrongly shaped frame when the last intro movie is skipped.
- Confirmed by PaulloDEC on 3440 x 1440 (22 Dec): HUD, menus, character select, movies, loading, alt-tab.
- Known limit: multiplayer's score table (kind 4) still stretches sideways over the game.
- Checked with the real cshell.dll in Wine (`modules/dinput/test/wine/wideui_test.c`) for seven screen shapes. The
  whole game has not been run here.

## Level survey (22 Dec 2026)

All 59 levels read from PaulloDEC's collection (`tools/collect_levels.py`; the patch's version where both exist): objects,
brush models, 206,606 surfaces, texture headers. Not read: the main geometry of R2M1A (its brush models are).

**Level file (version 127).** Header u32 version, object position, render position. Objects: u32 count, each u16 length,
class name, properties {name, u8 type, u32 flags, u16 length, data}. Render part: main model, then u32 count and the
brush models; each model starts with a u32 pointer to the next. After the 12 counts ([1] points, [2] planes, [3] surfaces,
[5] polygons, [7] vertices) and the texture names: two bytes per polygon (vertices, extra), ..., planes (16 bytes),
surfaces (nine vectors less three floats: O P Q, two lightmap vectors, colour; u16 texture, u32 plane, u32 flags, u32,
u8 has effect, effect name, arguments, 4 bytes), polygons (u16 u16, u32, u32, u32 surface, then u16 point + 3 colour
bytes per vertex), and further on the points (12 bytes).

**Used, and drawn since renderer test 97**
- Pan: 1,701 surfaces in 49 levels, most in the sky (drawn from live data, so they did move). Not in the sky, and frozen until
  test 96: R1M3A/B/C water, R2M3C and R4M4A tent cloth, R3M1A soul soup and glass, R3M1B water, R4M3A/B and R4M4A/B lava,
  R5M1B membranes, R2M4C. Warble: R1M4A (four curtains), R5M1B. Rotate: R5M1B only. The engine rewrites the polygons' texture
  coordinates each frame (snapshots s_few 2 to 4).
- Sprite textures on level surfaces (surface flag 0x4000, `0x1cb6060`; the engine swaps surface +0x44, `0x1ca4680`):
  R3M4A (617 surfaces: steps, poles, eyes), R3M2B, R3M4B.
- Particle systems (object type 6): 25, all falling confetti (frost2.dtx in two bright colours), in R1M4A, R1M4B, R4M4B, R5M1A,
  R5M1B. Original: `0x1002c150` -> `0x1000ab00` -> `0x1000b260`. Not used: flag 2, a black copy on the floor.
- Darkening lights (colour byte b counts as 2b - 255): CDynamicLight with colour 0 0 0 and a flicker in R1M0, R1M4C,
  R2M0, R4M0. Lights with weak channels subtract those too.

**Used, open**
- CastShadows is set on every dynamic light: model shadows from them are not looked into.

**Not used by any level**
- Mirror scroll, spin, warble, rainbow, pulsate, env map, translucent, upside down, FOV warble; the Portal effect.
- Detail textures (no texture names one; DetailLevel is 0 throughout) and bump maps (console variable BumpMap is 0).
- Cloud shadows (PanSky, texture SkyPan) are switched on in R2M1B, R2M1C, R2M2A, R3M2A, R3M2B, R4M1C, but the surface flag they
  need (0x8000) is only on invisible sky surfaces (R2M1B, R4M1B) and on six in R4M4A, where PanSky is off. So nothing
  shows, on the level or on models (`0x10011110`). SetSoftSky does nothing in d3d.ren.
- SkyPanning is 0 everywhere.

## Mirrors: reflection or sky (22 Dec 2026, renderer test 98)

PaulloDEC, with a screenshot of the original: the mirrors that end ordinary levels reflect the room and the player; the one in the
fortune teller cutscenes shows the sky. Tests 47 to 97 showed sky in every mirror without an argument. The original has no such
distinction. What happens:

1. It finds the visible polygons (`0x10036db0`), then draws each mirror's reflected view (`0x10011b10`) from that same list.
2. Then the main view's sky (`0x1002deb0`), with the depth test off, over **one rectangle around every visible sky surface**
   (`0x1002db10`: surfaces with flag 0x10 in the leaves the visibility data gives, clipped to the view, not tested for being
   hidden or facing away). Then the level. Whatever part of a mirror lies in the rectangle is painted over with sky.

The tent is open to the sky, so there the rectangle is the whole view. Checked with the level files' visibility data for every
mirror in the game, from cutscene cameras and from up to 870 views in front of each:
- whole glass in the rectangle: R1M0 and R2M0 always, R4M0 from every camera (97% of the other views);
- R3M0: 2 of 12 cameras; R1M1B, R1M4C, R3M3C, R3M4B: partly, in a few oblique views;
- all others: never. So R1M4C, R2M4C, R3M4B and R4M4B, which have a copy of the tent, reflect it.

Ringmaster (`mirror_shows_sky`): sky when the whole glass is in the rectangle, else the reflection, with the reflected sky behind
it. The original's square patch of sky in partly covered mirrors is left out on purpose.
Also from the original: "rotate" mirrors (R2M2C, R3M3C, R4M2C) turn at 0.3927 rad/s; the glass texture only on Overlay mirrors
(`0x100135f0`); surface flag 0x400000 = not drawn in mirror views (88 surfaces in 7 levels, `0x10036df0`).

**Level surfaces are one-sided**: drawn only with the camera in front of their plane (`0x10036df0` level, `0x10030900` solid world
models; not see-through ones, `0x10030db0`). Ringmaster drew both sides until test 97. Every polygon's winding agrees with its
plane in nine snapshots, so GL face culling does it; reversed in mirrors.

Visibility data in memory: see `visible_sky` in world3d.c. In the level file: per leaf u16 count of lists (0xffff = same as leaf u16),
each {u16 portal, u16 size, bits}, then u16 count and node numbers (u32) of its polygons, u32. The bits follow the node tree
with the empty stretches skipped (a node without a leaf and with only one side leading to leaves).

## Dark heads in mirrors: the reflected eye (22 Dec 2026, renderer test 102)

PaulloDEC: the player's head in mirrors is much darker than the body. The original replaces the whole view with the reflected
camera for a mirror's scene (0x10011b10 -> 0x10016c90, which writes the eye to 0x1016653c), and the light of the player's body
parts (flag 0x8, 0x10014a90) stands 128 units from the model towards that eye: on the glass's side. Ringmaster kept the
player's own eye. In PaulloDEC's snapshot that is 14 units above and behind the head, direction (-0.04, 0.77, -0.63), so the face was
lit from behind; from the reflected eye it is (-0.01, 0.19, 0.98). Head, torso and legs from the snapshot drawn with both eyes
show it. `mirror_eye()` now sets `g_cam_pos` for the reflected scene, which also makes back-face culling of models, ribbons,
decal facing, chrome panning and blob shadow distance right there (all read 0x1016653c in the original).

## Characters turning in jumps (22 Dec 2026, input proxy v21)

PaulloDEC: cutscene characters turn "in big chunks" while everything else is smooth. An engine fault, in the retail 1.13 files.

- Actors turn on every server frame (object.lto 0x1006c410: yaw rate x time since the last update; next update in 0.001 s, creature
  +0x74), but reach the picture `updaterate` (30) times a second.
- The engine smooths between updates when `prediction` is 1 (default.cfg): client.exe 0x1cf2220 (position) and 0x1cf2390 (rotation) queue
  the new value, 0x1cf2500 moves there over 1.1 updates.
- The full object update (0x1d0a710) asks for a jump with `flags & 0x200` (teleport) for a position (0x1d0ae98), but `flags & 0x204` for a
  rotation (0x1d0b0bb). 0x4 means "there is a rotation in this update", so it is always set there: every turn jumps. The light
  update (0x1d0c210) smooths both, but carries a rotation only for objects with net flag 0x4 (server object +0x13c, +0x52), and object.lto
  sets only 1 (animation) and 2 (position).
- Fix (`gamefix_turns`, `[Game] SmoothTurns=1`): that one call goes through a check. Models (type 1) are smoothed unless the update is a teleport
  or the jump is over 45 degrees. World models are left alone: a jump and a smooth turn differ in whether they push the player.
- Test (`gamefix_test.c`, the real client.exe code at 30 updates and 100 frames a second, 90 degrees a second): before, 3 degrees at a time
  with 98 of 139 frames standing still; after, at most 1 degree and no frame without movement.
- Proxy v22: PaulloDEC found v21 smoother but not at the screen's frame rate. Right: rotations are packed to 6 bytes (0x1cd1e60 / 0x1cd26f0, two axes,
  steps of up to a degree), and the engine's 1.1 updates hurry and wait with each one. Measured with the engine's code at 100 fps, an update
  every fourth frame: a 30 degree a second turn ran at 13 to 51 (26% uneven), a 90 degree one 17% uneven. Spread over 3 updates
  (`TURN_UPDATES`): 7% and 2.5%, about 60 ms later on screen. The 45 degree test now compares with the last rotation sent, not the one shown.

## Views sliding out of a picture with bars (22 Dec 2026, renderer test 104)

The information panel's ball is a 3D view whose rectangle goes past the right edge of the 2D screen as the panel slides. The
monitor's edge cut it off; with `PictureShape` it showed on the black bar. `present()` clears the bars after the 3D views.

## Decals after loading a save in the same level (22 Dec 2026, renderer test 105)

PaulloDEC: blood from before the load stays. On such a load the server keeps the level in memory (client.exe 0x1d07510 with its argument set) and
calls 0x1ca2ec0: it frees every polygon's decal list and calls render table +0xe8, where the original empties its pool (0x1001a6b0 ->
0x10016170). Ringmaster ignored that call (logged as "UnknownE8") and emptied its pool only when the level's address changed, which it
doesn't here. Now `w3d_level_reset()`; it also makes the chrome fallback look again, since the game sets its environment map anew.

## Lightning to the middle of the level (22 Dec 2026, a bug in cshell 1.13)

PaulloDEC saw a bolt in R2M1 that vanished when he came near. His snapshot: a line system from (-45, 317, 896), the enemy spawner `Ronkeklut`, to exactly
(0, 0, 0), and a glow sprite at each end. The effect (vtable 0x200fe280) was type 0x19, object to object, `#Base3` to `#Top4`, second object 0.

- An enemy spawner is two models, a base and a top, with arcs between them sent by the server as effect messages: 0x19 object to object,
  0x1a place to place, 0x1b object to place. One handler, cshell 0x20060c50.
- The server sends each PC only the objects near it. From far away the base was there and the top wasn't, so the message's second object read as 0.
- The handler leaves if the first object is missing (0x20060c72) but doesn't check the second. The update (0x20061490) then asks a missing object
  for its position, and the far end stays at the zeros it was made with. Nearer, the top exists and the arcs are right.

`gamefix_lightning` (proxy v23) leaves the handler when a 0x19 message has no second object, after the whole message is read. Tested by calling the
real handler before and after, for all three kinds (`gamefix_test.c`).

## Steam Deck, Wine and Proton: whose dinput.dll (22 Dec 2026, launcher test 24, renderer test 107)

PaulloDEC's first run on the Deck (folder copied over, Ringmaster.exe added to Steam): launcher fine, movies fine at a steady 60 fps on Mesa (radeonsi), no
controller, then a crash in ntdll's heap as the profile screen appeared. Log: "a dinput.dll older than Ringmaster v13 (or not Ringmaster's)".

- Wine loads its built-in dinput.dll although ours is in the game folder (GetModuleFileName even names ours, so the path proves nothing;
  the missing dinput_proxy.log does). Reproduced in Wine 9. Proton sets `dinput=n,b` itself for single games only, by Steam id.
- The launcher now writes `HKCU\Software\Wine\AppDefaults\client.exe\DllOverrides`, `dinput` = `native,builtin`, before it starts the game (only
  when ntdll has `wine_get_version`). WINEDLLOVERRIDES in the child's environment would not do: Wine reads it from the Unix side.
  By hand, the same as a Steam launch option: `WINEDLLOVERRIDES="dinput=n,b" %command%`.
- The crash at the profile screen stays with our file loaded (PaulloDEC, 22 Dec, by the launch option; controller fine). So it isn't input. The log ends
  in ntdll's heap between throwing away the first menu page and drawing the next, where Windows goes on normally.
  Looked for in the real game under Wine 9 (`tools/menu_rig`, `tools/heapguard`): not one access outside a block or after free in the game, our
  DLLs or Wine's DirectMusic up to and on that screen. But there the menu music fails to start (E_FAIL, "Invalid intensity (1)"), and
  Wine's DirectMusic is full of stubs. Proton's is newer and gets further, and the menu music starts at that very screen: first suspect, not proven.
  Renderer test 108 logs who called ("CRASH: called from") and which sound parts are loaded.
- (23 Dec: "composed while it plays" below is too strong. The files hold finished patterns, picked at random: docs/music-plan.md.)
- **The music it is** (PaulloDEC, 22 Dec: with Music off no crash, and the game plays well). All of the game's music is composed while it plays
  (styles, chord maps, templates; cshell creates IDirectMusicComposer for it). Wine's `ComposeSegmentFromTemplate`, in Valve's proton_10.0 and
  proton_11.0 source alike, checks its arguments and returns a copy of the template; chord maps aren't loaded at all. So even without the crash
  there would be no proper music. The exact bad call inside Proton was not found, and not needed.
  Proxy v24 therefore makes the function that opens DirectMusic (cshell `0x200ce646`) report failure under Wine; the game then goes on without
  music by its own way (the same as on a PC whose DirectMusic doesn't start), and sound still starts. `[Sound] MusicUnderWine=1` tries it anyway.
- HUD not crisp on the Deck: two causes. The 801 lines below, and the HUD's size: 720 lines enlarged 1.11 times to 800, so about every ninth pixel is a mix
  of two. With crisp pixels `ui_whole` (ui.c, renderer test 109) takes a 2D screen that is enlarged a whole number of times when one is within 15%
  of the size asked for: Deck 1280 x 800 (once), 2560 x 1600 twice. Unchanged where it was whole already (1440 and 2160 lines). 1080 lines is 1.5 times at
  100%, too far to change unasked; HUD size 133 gives exactly 2. Menus fill the height (480 lines), so on the Deck they stay at 1.67.
- Launcher font: Wine has no Segoe UI and took a serif, unsmoothed because that font's `gasp` table asks for none at small sizes (Wine obeys it, whatever
  quality is asked for; Liberation Sans is no better). The launcher now carries Selawik (`modules/launcher/font`, Microsoft, SIL OFL 1.1, Segoe UI's
  letter widths, smoothing at all sizes) and uses it when Segoe UI is missing.
- Overscan (one pixel taller, against exclusive fullscreen in Windows drivers) is off under Wine: it made the Deck scale 801 lines into 800.

## Proton in Game Mode and our own windows (launcher, 23 Dec)
- **Font**: Proton's `wine.inf` replaces Segoe UI with Times New Roman (`HKCU\\Software\\Wine\\Fonts\\Replacements`), and a font enumeration still finds "Segoe UI". So the launcher takes Selawik whenever it runs on Wine.
- **Outlines and scroll bars**: under gamescope (window manager "steamcompmgr") `handle_nc_calc_size` in Proton's win32u returns before making any non-client area, for child windows too (all but pop-up tool windows).
  Number boxes lose their outline, pages and lists their scroll bars. `ui_edge` in launcher.c makes the area itself when the system didn't. Build with `-DTEST_NO_EDGE=2` to see the fault, `=1` the cure, without a Deck.

## Sky fog and SkyFog; dithering (23 Dec 2026, renderer test 110)
- **PaulloDEC's bug**: Beastmaster's fortune teller intro looks at a green sky, which snapped to dark blue and black after a moment.
- The original's `DrawSky` (d3d.ren `0x1001eed0`) only swaps the fog distances to SkyFogNearZ / SkyFogFarZ. Whether there is fog is FogEnable's business alone. d3d.ren has no
  `SkyFog` variable at all, and neither has client.exe: it is cshell's own. With SkyFog 0, cshell (`0x200d2aa0`) just doesn't send new sky distances, so the last ones stay.
- Cutscene scripts change the level's fog with `fog_fade <s> on <near> <far> <r> <g> <b> <sky on|off> [<near> <far>]` (in KPCPatch.rez: `fog_fade 1 on 1 4000 22 99 46 off`, and more with
  `off`). Ringmaster took that `off` for "no fog on the sky". Now as the original, for every level and script; also no fog when near = far (`0x1001f230`).
- Levels with fog but SkyFog off now have fog on the sky too, at whatever distances were set last (0 to 2000 if none ever were), as in the original.
- **Colour steps on dark, fogged buildings**: not a fog fault. The surfaces run from about 18 to 25 of 255 in green, so 8 bits have only seven shades for them. The original had
  Direct3D's dithering on (`cv_Dither`, DITHERENABLE). The 3D picture now has 10 bits a colour (GL_RGB10_A2, the same memory) and is dithered to the window's 8 with a pattern that stands
  still, under 3/8 of a step either way, so plain colours come out unchanged. At 100% without antialiasing the picture is made for this alone. `[Display] Dithering`, launcher: Graphics.
  2 bits of alpha are enough: the original's 16-bit screen had none.

## Rooftop skylight that looks unfinished (23 Dec 2026, snapshot from a multiplayer map): original behaviour
PaulloDEC: from one angle the flat top of a rooftop skylight is missing, and the far glass can't be seen through the near glass. The skylight is ordinary level geometry
(surface flags 0x1081) of five surfaces, all facing outwards: two sides of glass (`swwin1`, x -3032..-2972 and -2932..-2872), the top (`swoutwal1`, y 264) and two ends. There are no inner faces.
Distance of the eye (y 255.3) from each plane: near glass +67.9 (drawn), far glass -104.6, top -8.7 (both seen from behind, so not drawn). The original's test for level surfaces is the
same (`0x10036df0`: drawn only when more than 0.01 in front), and it has no exception for textures with holes. So not a fault; the top appears once the eye is above 264.

## Movies switch, Damage bars, Mirror weapon (23 Dec 2026, checked for the launcher clean-up)
- **`c_DisableMovies` only skips the start-up movies.** It is read in one place, the client's start (`0x200c74c0`): 0 plays Gathering, LithTechLogo, ThirdLaw, IntroCine and blank in turn
  (`0x200c8910`), anything else goes straight to the menu. The end movie (EndCine, `0x200c88b0`) is started by a message from the server and never looks at the switch. No other movies exist.
- **`DamageBars` is not an on/off switch**, and the launcher has it the wrong way round. object.lto `0x100fb650` names the values: 0 all, 1 no horde, 2 bosses only, 3 or more none.
  `0x100ea7c0` shows a bar when the enemy's class is at least that number, in single player only by the look of its test. The default 0 therefore shows most; the launcher's tick (1) shows fewer.
- **`[Debug] ViewModelFlip` does nothing to the weapon in play.** It is used only for object lists (draw mode 2) with a level loaded; the weapon is an ordinary level object with the
  "really close" flag and goes through `draw_world_models` with `ModelFlip`. A left-handed weapon needs the whole close pass mirrored (projection x -1, face winding turned), so that muzzle
  flashes stay on the barrel. Shots and tracers belong to the level and would still start from the right.

## Crosshairs (23 Dec 2026, proxy v29, launcher test 31)
- `c_Crosshair` is 0 to 2 (`0x200e3140`, re-read every frame, so a change shows at once): 0 none, 1 `interface/crosshairs/default/`, 2 `interface/crosshairs/triangle/`. Anything else is ignored.
  A third set, `custom/`, is in the table of names (`0x20123f8c`, 8 pointers a set, the first set empty) but the loop that reads it stops one set short (`0x200e2ff8`).
- A set is 8 pictures, and all must load or there is no crosshair (`0x200e3020`): neutral; target_near + target_near_center; target_locked + target_locked_center; clue_near; clue_locked; timer.
- Which one (`0x200e3390`, 20 times a second): five rays, the middle one and four 25 units above, below, left and right of it. Middle ray on an enemy: target_locked; an outer one: target_near;
  the same with clue_ for clues; else neutral. timer isn't chosen here. The `_center` pictures are a second piece, drawn on top; with auto-aim it moves onto the target (`0x200e3da0`).
- Drawing (`0x200e2d80`): in the middle, at the picture's own size (any size), magenta (255, 0, 255) see-through, no half-transparency. It is part of the 2D screen, so HUD size and UiFilter apply.
- **More than two** (`gamefix_crosshair`): our dinput.dll points the 8 names of set 2 at `interface/crosshairs/<name>/` right after cshell.dll loads, before the game copies them; `[Game] Crosshair` = name,
  c_Crosshair = 2, both set by the launcher's one list. Missing pictures: locked by near, near by neutral, `_center` by `blank.pcx`. Checked with the game's own loader in Wine (`modules/dinput/test/game/crosshair_probe.c`).
- Ours: `tools/make_crosshairs.py` draws them into `modules/crosshairs`; the installer puts them there when missing.
- The originals are in psycho.rez (`tools/collect_crosshairs.py` copies them out): default and triangle, 8 each, 16 x 16; no custom. Grey (191), red (223, 0, 41), green (0, 159, 98); triangle: red (255, 0, 0).
  The triangle's neutral.pcx is the very same file as the default's (so are both `_center` pictures and the timer): aiming at nothing it shows the default cross. The original's artwork, not a fallback.
  Since proxy v30 `gamefix_triangle` uses our `triangle_neutral.pcx` for that one picture, unless there is a `triangle\neutral.pcx` in the game folder.

## The screen's clear colour: black sky in a foggy level (26 Dec 2026, renderer test 112)
- **PaulloDEC's bug**: Waste Wharf 1 (the Celestial's first level) is thick grey-white fog in the original, sky included. Ringmaster fogged the level and left the sky black.
- The renderer's Clear (`0x1001bd00`) has a **third argument**: float rgb[3], 0..1, NULL = black. client.exe passes it on (`0x1cac054`). In some levels cshell calls ClearScreen(NULL, 3, camera +0x57c) every frame
  (`0x200e2c30`; which ones: see "A black bar in Midway 1's sky"), and its fog function (`0x200d2aa0`) sets that colour to FogR/G/B / 256, or to 0 0 0 when fog goes off. So wherever no sky is drawn, the fog's colour shows. Ringmaster took two arguments.
- Now the level's view starts from that colour (`w3d_clear_rgb`), at every 3D resolution. Black with `[Display] Fog=0`. The log has `Clear: colour`.
- Not seen in the level itself: the level files weren't in the workspace, so that this level draws no sky there is inferred from the black.

## Whole windows drawn broken: holes in a texture on solid surfaces (26 Dec 2026, renderer test 113)
- **PaulloDEC's bug**: in the flythrough of the first level, two doors with a corridor between them, both with the purple window. The original: near one broken (the camera flies through), far one whole. Ringmaster: both broken.
- Snapshot: **one texture** (128 x 64, with holes in its mask) on both. Near: one see-through brush (surface flags 0x1089). Far: the same kind of brush, and right in front of it a solid pane (0x1081, z 1287..1289).
  The level itself has 16 more surfaces with this texture.
- The original has blending off for the level and for world models whose first polygon lacks flag 0x8, and its alpha test lets everything through (render-state-map.md), so the mask counts for nothing there. Even flag 0x8 on a surface of the
  level or of a solid world model changes nothing (`0x10036df0`, `0x10030900` don't look at it). Ringmaster cut the holes out with an alpha test on every surface.
- Now `draw_bsp` draws solid surfaces without the alpha test. The antialiasing of holes on them (`cut_smooth`) is gone with its reason; fences are see-through brushes and were blended already (test 106).
- Checked by drawing the snapshot again before and after (`scene_replay.c`, which now shows holes in textures whose pixels aren't in the snapshot).
- Breaking windows (CWindow, object.lto): one brush, shown or hidden (flags 0x2001): break `0x100483b0`, hide `0x10048620`, reset `0x10048580`, show `0x10048670`; +0x279 broken, +0x154 hidden. Not involved here.

## Fog on sprites and portal frames; tooltip text (26 Dec 2026, renderer test 114, proxy v31)
- **Lens flares glowing black in Waste Wharf 1** (PaulloDEC): flares are blended normally (flags 0xa3, no 0x10), but Ringmaster fogged every sprite towards black, a habit of its own for added glows. A flare 1219 away in fog 32-1632 was three
  quarters black. The original has one fog colour for everything (`0x1001f230`; DrawSky changes only the distances), so blended sprites go to the fog's colour, and added ones have that colour added: PaulloDEC's screenshot of the
  original shows far flames in the pale fog as pure white. Now the same. Line systems are drawn without fog (`0x10027890`), canvases with flag 0x80 too (as before). All sprite textures in three snapshots have an alpha mask, so no squares show.
  Blending itself was right: 0x10 = source alpha / one, otherwise source alpha / inverse.
- **Mirror frame not fogged** in the Celestial's fortune teller scene (PaulloDEC): the frame round the portal is a see-through world model, drawn after the mirrors, and `draw_mirrors` ends with the fog off (`draw_sky` too). Everything see-through
  and every decal in a view with a mirror was unfogged. Fog goes back on after it.
- Checked by drawing both snapshots again; `scene_replay.c` takes the fog from a `fog.txt` now.
- **Tooltip letters run together** (PaulloDEC): the engine draws this text with TextOut (Arial 12 x 5, cshell `0x200240ad`) into its own bitmap and paints every pixel that isn't 0 (client.exe `0x1d19be0`). Windows smooths letters today, so their faint
  edges became solid. The proxy catches client.exe's CreateFontA and asks for NONANTIALIASED_QUALITY (`gamefix_font`). The original has the same fault on a modern Windows.

## Smoothness measured with CapFrameX (26 Dec 2026, build 82)
PaulloDEC's PC: RTX 3080 Ti, Ryzen 5700X, 4K 120 Hz, 3D at 150% with 2x antialiasing, VSync on, first level, about 2 minutes a run. "Layered" = NVIDIA Control Panel, Vulkan/OpenGL present method, Prefer layered on DXGI Swapchain.

| Run | frames held for two refreshes, per s | until displayed, median / 95th percentile | presents within 1 ms of the median |
|---|---|---|---|
| Native, cap 120 | 2.2 to 2.6 | 11 / 18 ms | 97% |
| Layered, cap 120 | 0.07 | 2.1 / 9.5 ms | 79% |
| Layered, cap 120, no overscan | 0.04 | 2.4 / 7.9 ms | 81% |
| Layered, cap 117 | 0.07 | 0.7 / 1.8 ms | 97% |

- Native goes through the desktop compositor (Composed: Copy with GPU GDI); layered goes straight to the screen (independent flip), with overscan too.
- The screen refreshes at about 119.95 Hz, so a cap of 120 slowly fills the queue: the delay climbs to 10 ms and drops back. 117 ends that. Variable refresh looks active in the layered runs (inferred from the timing).
- 3D time on the processor: 4.8 ms average at 120 (no overscan), 3.5 at 117; part of the first was probably waiting for the full queue.
- Not measured: the engine's clock is timeGetTime in whole ms (client.exe `0x1cc3db0`), so steps are 8 or 9 ms at 120 fps.
- **Black flashes with layered** (PaulloDEC, in Ringmaster, Invaluable and other community ports, not in commercial games): the bottom half or third black for moments, with a checkerboard of black squares at the edge, a few seconds at a time, minutes
  apart; not seen with native. The driver goes back to layered after every restart. **A guess, not tested**: the screen shows a frame before the graphics card has finished it. The card draws in square tiles, and `present()` clears the window to
  black right after the swap and fills it only at the very end of the next frame, so an unfinished one would be black with a tiled edge.
- Since test 115 (`LateClear`): after the swap only the depth is cleared. The window goes black just before the first drawing into it (`os_black_now`), and not at all when the 3D view's own picture covers it (`os_end`), which is the usual case
  (antialiasing, dithering or another 3D resolution). A frame shown early would then hold an older picture. How frames are handed to the driver is unchanged.

## An active spawner whose top half hasn't risen (26 Dec 2026, R2M2): the game's own behaviour, nothing changed
- **PaulloDEC's report**: a spawner that makes enemies but looks shut. Snapshot: the server's own object is there too, so it isn't the drawing. CSpawner (object.lto, update `0x1009b060`) +0x2b8: 0 dormant, 1 rising, 2 active, 3 dying. This one is 2.
- Awaken (`0x1009b9f0`) takes gravity (flag 0x20000) off the top and starts it upwards; state 1 (`0x1009b810`) adds 350 a second to its speed until it is 128 above the base **or 3 seconds are up**, then stops it where it is and goes active for good.
  Its top should be at y 374; it is at 273.5 (closed: 255) and 4 units off to the side.
- The spawner stands on a walkway between two rails 112 apart, and the top is 112 wide. The snapshot's collision data run through the original code (`tools/physics_replay.py`):
  nothing in the way: up in 0.77 s at every rate from 10 to 500 fps, and with uneven frames; 0.01 to the side: never moves; a character standing on it: held down for the whole 3 s; a character landing on it on the way up: stopped at 265 to 278.
- So somebody was probably on it or landed on it as it woke. Not reproduced: the 4 units sideways (perhaps enemies, which appear at y 310, right on a top that is stuck). Not checked in the original game, but this is all original code that Ringmaster doesn't touch.

## An empty mirror and a picture in front of the glass (27 Dec 2026, R2M2, renderer test 116): both ours
- **Mirror**: `mirror_scan` remembered at most 64 pieces of level (BSPs); R2M2 has 122. After 64 had been seen, a new piece's mirror was never found, and as mirror surfaces are left to `draw_mirrors`, nothing was drawn: an empty frame.
  Alt-tab emptied the list. Now a table of 4096 by address. Any level with more than 64 pieces could lose its end mirror, depending on the way walked.
- **Picture**: broken pictures (`ct_pict2`) and glass cases (`ct_glassreinforced`) are see-through world models. `draw_see_through` draws the solid part before all glass, with the alpha test telling the two parts apart. `draw_decals` left the alpha test off,
  so from the first splat in a level onwards every see-through world model was drawn whole, twice, in list order: the picture on top of the glass, and holes in fences wrote depth. The fence fix of 22 Dec was undone by blood in the same way.
  Now `draw_decals` puts the state back and `wm_blend_begin` sets the alpha test itself.
- Soft edges and glass against glass are still in list order, as in the original (`0x10030ce0`).
- In a replay (`scene_replay.c`), splats aren't in the snapshot's scene: set `g_ndecal` to 1 to see what they change.

## Less work a frame (28 Dec 2026, renderer test 117)
From Transfusion (Blood II, whose renderer is a copy of this one), its test 12. `glstate.h` keeps the OpenGL state instead of asking the driver, what is outside the picture is left out (`points_out`, `box_out`, `ball_out`),
the level's object lists are walked once a view (`objs_list`), and a particle system is one call. In `world3d.c` every change to a tracked state must go through the macros; use `glMultMatrixf`, not `glTranslatef` or `glRotatef`.
- **Checked on seven of PaulloDEC's snapshots**, 73 directions each (24 round, 3 up and down, and his own), old against new: no pixel differs, also with time running (two have mirrors, one with the player in it). A view test narrowed to 0.8 on purpose shows up at once.
  With `-DGLS_CHECK` the kept state never differs from the driver's. Not covered: water, cutscenes, character select, intermission, canvases.
- Average a view, before and after: questions to the driver 222 and under 1 (68 to 501 before; most in the end mirror's room of R2M2), models 68 and 18.
- **Before, on PaulloDEC's PC** (build 84, busy fights, layered, cap 117, 71 s): 3D 5.3 ms on average and up to 6.0 in five seconds, 6.7 to 7.4 of the 8.5 ms busy, 18 pictures on screen for more than 12.5 ms, 76% of presents within 1 ms of the median (97% in the first
  level), graphics card busy 3.4 ms. The unevenness goes with the processor's time.
- **After, on PaulloDEC's PC** (build 85, the same fights, 68 s): 3D 4.2 ms on average (5.3 before), 5.5 of 8.5 ms busy (6.7), 1 picture on screen for more than 12.5 ms (18), longest present 13.9 ms (18.6), presents within 1 ms 79% (76%), graphics card 3.4 ms (same).
  By part: level 2.7, models 1.0, sprites 0.2, everything else 0.25. The level is a handful of draws from one vertex buffer, so most of its 2.7 ms is probably the driver waiting, not work (not measured).

## The game's crash on quitting (28 Dec 2026, proxy v32)
- **PaulloDEC's log** (build 85, at the very end): c0000005 at cshell `0x20023e81`, writing 045ba130, just after the level was closed; then once more while the first was being dealt with.
- When the menus are taken down (`0x2002a560`), the object with their cursor and crosshair pictures (0xa4 bytes, interface +0x18) is deleted first, then the open page. Character select's end (`0x200088a0`), always part of it, still clears four fields of that object (`0x20023e70`).
  So the game writes to freed memory whenever it is quit from the menus; it crashes only if Windows has taken that memory back. In the official 1.13 file; not ours. (Leaving a menu during play deletes the page first: no fault.)
- `gamefix_quit`: the object is closed as before, but its memory isn't given back (164 bytes each time). `gamefix_test.c` runs the game's own function before and after.

## Crash at the first lightning bolt in build 86 (29 Dec 2026, proxy v33)
- **Our own fault, in proxy v32 / build 86 only.** Log: c0000005 at `d3d.ren + 0x60db5`, inside the renderer's colour table (data, not code), called from cshell `0x20080077` (making a special effect). `0x60db5` is where
  `gamefix_lightning`'s detour returns to in *cshell.dll*.
- Adding `gamefix_quit` below an `if` without braces left the lightning fix running for every DLL. It changed nothing in them, but rewrote the shared detour before finding that out, so it returned into the last DLL loaded: the renderer, loaded after the game's code at every start.
- Now: one braced block for the game's code; the detour is only made after the old bytes were found, and every one gets memory of its own. `-Wno-misleading-indentation`, which had hidden the compiler's warning, is gone from the Makefile.
  `gamefix_test.exe client.exe cshell.dll install d3d.ren` loads DLLs in the game's order and fires a bolt: crashes with v32, passes with v33.

## The whip's rope and the roof ornament (30 Dec 2026, renderer test 119)
- **Rope of the whip**: the weapon's own line system (object flags 0x43, texture SPRITETEXTURES\WEAPONS\SCOURGEBEAM.DTX). The original's line-system drawer (`0x100279b0`) uses only the vertices' colour, 0.8 everywhere, so the rope is
  equally bright in the dark. An improvement, not a restoration: it now takes the light of the handle's formula at the same spot (light grid x 0.75 + dynamic lights). `[Display] WhipLighting=0` = as before. Other line systems (trails, tracers) stay unlit.
- **Ornament on the roofs of Waste Wharf 1 (R3M1A)**: world model with surface flag 0x1088, texture GD_TOPPOINT.DTX, which has no alpha mask (`gd_points.dtx` beside it does), so the original draws a black square. An artwork mistake; its mask is made when
  the texture is loaded, from the black connected to the picture's edge. By name only: CT_PICT4 (a painting) and SBDECAYWAL1 (a wall) are on see-through surfaces without a mask too and are right. `[Display] FixTextures=0` = as the original.
- A texture's file name: SharedTexture `+0x2c` -> record, `+0x1c` -> "TEXTURES\R3M1\GD_TOPPOINT.DTX".
- Checked: 511 views of 7 snapshots, only the whip's rope differs (three pixels elsewhere are x87 rounding: none with SSE maths).

## Lens flares through walls (30 Dec 2026, proxy v34)
- Seen in Waste Wharf 2 (R3M1B): flare at (-569, 52, -1984) through a wall 248 units in front of it. **The original's bug**, in the game code, not the renderer (flares are drawn without the depth test on purpose, flag 0x80).
- Four times a second a flare (cshell `0x20056010`; the second kind `0x20056f70`) calls IntersectSegment (client table +0x118, `0x1ca8230`) from itself to the camera and fades out unless the first thing hit is the player. The tree walk `0x1cd8af0` only
  counts a wall on the way from its front to its back, so walls whose back is towards the flare aren't there. Query: from[3], to[3], +0x24 flags (1 objects, 4 polygons), +0x28 filter, +0x2c its data, +0x30 surface mask (0x6003 here; without it nothing is hit).
- `gamefix_flares` sends both calls through `flare_line`, which also draws the line from the camera, against the level only, and takes a wall there as "blocked" if the flare is more than 64 units behind its plane. Not simply turned round: flares sit
  4 to 20 units inside their own lamps. Measured over 7 captures, 70 flares from up to 91 places each: the wall in between is 4-20 units or 248 and more in front of the flare, nothing in the middle.
- Checked with `tools/flare_replay.py` (the game's own code on a snapshot): only the reported flare changes, of 14 in three captures.

## Invisible enemies (31 Dec 2026, renderer test 120)
- Reported in R3M2A: Headless enemies half see-through, wearing their normal skin. A spawner with `SpawnInvisible` (object.lto `0x10093e90`) gives its creature object flag 0x20 (environment map), flags2 0x60 (0x20 moving, 0x40 environment texture only),
  `skins/invismap.dtx` as environment texture (object +0x19c) and colour 1 1 1 0.75 (187 on the client). So they are meant to be see-through, but clad in that texture alone.
- **Our fault**: test 53's chrome had `alpha == 255` as a condition; the original (`0x1000fae0`) has none. Dropped. INVISMAP has an alpha mask; texture alpha x object alpha, as the original's stage 0.
- Lightning in front of them is the original's: see-through models write no depth, and line systems come after them (`0x1002bdc0`). Overlapping parts and enemies too: list order, no sorting (`0x1002b840`).
- Checked: 9 snapshots x 73 views, only this scene changes. The real look of INVISMAP can't be seen here (its picture isn't in the snapshot).

## A black bar in Midway 1's sky (1 Jan 2027, R3M4A, renderer test 121): a gap in the level, now hidden
- Seen at the start of the level: a long thin dark bar in the sky. The level's sky box has a slit 25 units high: its ceiling ends at z 704, the far wall stands at z 729 (x -5433 to -3015). Redrawn from the snapshot with one sky piece at a time.
- cshell (`0x200cd910`) clears the picture to the fog's colour only if `0x201d1698` and `0x201d16bc` are both 1 (Waste Wharf) or `c_ClearScreen` is set; otherwise it calls ClearScreen(0, 2, 0), depth only. Midway 1: 1 and 0.
  So in the original the slit keeps what the frames before left there, fogged sky, and hardly shows. Ringmaster starts every frame from black.
- Now a frame of a foggy level that the game didn't clear itself starts from the fog's colour (`w3d_clear_asked`). Levels without fog are as before.
- Compared over 11 snapshots x 73 views: only gaps differ. `dark_lens_flare` differs a lot in the replay, because the game clears that level itself and the replay doesn't know.

## A spawner's top spinning wildly (1 Jan 2027, R3M3, dinput v35): a fault of the game, fixed
- Seen once in the whole campaign: the top stays in place and flickers through all directions. Snapshot, server's spawner: turning speed (+0x2d4) -2501.27 (normal 0 to 4.71), wobble (+0x2e4) 208.41 (at most 1.18). Both are one step of -530.8 s.
- CSpawner's update (object.lto `0x1009b060`) steps by now (+0x300) less then (+0x304). The clock starts again when a saved game or stored level is loaded (this one stood at 39.7 s, with times of 73 and 247 s still in the objects).
  The code that runs then (`0x1009b017`) sets +0x300 and +0x308 anew but forgets +0x304. A dormant spawner puts it right in its first quiet step; one that wakes before that gets the whole difference. It then needs just as long to recover, here nearly 9 minutes.
- Fix: `gamefix_spawner` at `0x1009b187`: "then" is never later than "now", and impossible values from a saved game are put right. The first game fix in object.lto; client.exe loads it through the same LoadLibraryA.
- `gamefix_test.exe client.exe object.lto spawner` runs the real code: unpatched with the clock set back, -2501.24 and 208.44; patched, 0 and 0.001; ordinary steps give the same numbers as before.

## Black cards in the blood of the Celestial's last boss (1 Jan 2027, renderer test 122)
- Snapshot: 472 blood sprites in the air, flags 0x3 (not lying on a surface), 253 with SPRITETEXTURES\SPLATS\SPLAT1.DTX (has an alpha mask) and 219 with SPLAT2.DTX (has none). It is the texture of test 76, which only keyed flat sprites and decals.
- The original has no key for either, so by its code these are cards there too (not seen in the original). Now a sprite in the air is keyed when its texture has no mask, has "SPLAT" in its path, and isn't an added one; other mask-less pictures stay whole. Same switch: `[Display] KeyFlatSprites`.
- `world_test.c`: four checks, the first fails with test 121. `scene_replay.c` can't show it (made-up textures).

## An exit that took 9 seconds (1 Jan 2027, build 91): a debugging stop left in the engine, fixed in proxy v37
- The player thought the game had crashed on leaving. Renderer log: level closed at 667.46 s, Term at 676.39 s, unloaded normally; in all earlier logs these are about 0.05 s apart. No CRASH line, and no other window came to the front.
- The focus watcher's line comes every 5.02 s all session, but the last two after 7.4 and 5.4 s: its thread only sleeps and looks, so the whole process (or PC) seems to have been held up. dinput_proxy.log wasn't sent.
- dinput_proxy.log of that run (its clock is about 0.2 s ahead): no watchdog line (it needed 8 s); "[music] sound device gone: opening it again" at 671.17, 0.05 s after the renderer's watcher came back 2.4 s late. Two threads
  that have nothing to do with each other, held up until the same moment: the whole process stood still, and the music line is a result of it. The main thread then stayed away until 676.57 (5.4 s more): where is unknown.
  Either something outside paused the process (Windows' error reporting, a scanner, an overlay) or the PC itself stalled. Next: Windows' Reliability Monitor for that minute.
- For next time: the recorder takes every error code c....... (it took four kinds), and the watchdog looks after 3 s already (was 8). Ask for dinput_proxy.log of the same run.
- **Windows' Reliability Monitor had it**: three reports in that minute, the one opened says code 80000003 in CLIENT.EXE + 0x14be1. That is an `int3` in the engine's "take this object out of the world" (`0x1cb4bd0`): it stops when the object
  is marked as gone already (+0x2c, top bit). Windows writing its reports is what froze the process.
- Which object, and who asked: unknown (the game's DeleteObject, `0x1cadd1f`, goes there; the game code has 147 calls of it). A game fault or a side effect of ours can't be told apart from this.
- Fix: `gamefix_twice` at `0x1cb4bd8`: such a call does nothing, and the log says "an object taken away twice (type t), asked by module+offset". Test: `gamefix_test.exe client.exe - twice`, on the real code: unpatched it stops at +0x14be1.
- The renderer's recorder now takes 80000003 too.

## The game's own option pages (2 Jan 2027, dinput v38, renderer test 124, launcher test 35)
Every page opened and changed in the real menus under Wine (`tools/menu_rig/visit.sh`: what each key press changes in autoexec.cfg and the profile). The launcher closes when the game starts, so the two never write at the same time.
- **Opening a page changes nothing**, except Detail: it stores Particles as 0.75, its "High". The launcher took anything but 1 for off; now a list.
- **Work, and agree with the launcher**: mouse sensitivity, invert, mouse look, input rate, brightness (live), sound and music, subtitles, speech, hint time, field of view, damage bars, weapon order, blood, limbs, detail switches.
  Video > Apply and Test restart the renderer safely; the resolution only matters in a window.
- **Did nothing, or not what they said:**
  - Unused by Ringmaster: T junctions, triple buffering, multi texturing, optimized surfaces, light maps, texture quality, renderer, video device, bit depth. Now "(unused)".
  - Draw Mirrors was ignored, and Enable Fog and Environment Mapping were switches of their own, unseen by the launcher. Global Detail Medium turns Environment Mapping off, Low also mirrors. Now there is one switch each:
    `c_EnableFog`, `c_DrawPortals`, `c_EnableEnvMap`; the launcher shows those, the renderer also follows `DrawPortals`, and an "off" in ringmaster_ren.ini moves over at the launcher's next save.
  - Crosshair: only None and Default, and a Ringmaster crosshair (type 2) was shown as None. Third entry with its name (`0x20016655`).
  - Joystick page: its dead zone swallows slow turns of the look stick, and its "button 0" is the controller's first button, so it broke the launcher's layout. Its writes are dropped (`0x20019440`, sliders `0x20019cf0` and `0x20019de0`), and it points to the launcher.
  - Mouse wheel: changing one direction lost the other, and up and down are the wrong way round. When a page is shown its lists go back to the first entry without showing it (`0x20025fac`, taken out); the wheel's own writer is ours now (`0x20024750`).
- Texts are exchanged by number in cshell's LoadStringA. Widths were checked with a stand-in font, wider than the game's own is likely to be.
- Not checked: 3D Sound (needs Windows' sound), the Keys page's list with a real keyboard, a real level with the new mirror switch.
