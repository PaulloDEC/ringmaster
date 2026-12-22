# Ringmaster.exe launcher: spec (18 Dec 2026)

**For now the launcher is Paul's testing tool** (Paul, 18 Dec): testing and debug settings are shown
openly, and defaults favour testing (frame-rate cap off). If the project reaches a releasable
state, the launcher gets a pass to hide those and set safer player defaults.

Background: docs/settings-audit.md (what each setting does) and docs/launcher-plan.md (decisions).
This draft covers the launcher; the patcher part (first run, 1.0 to 1.13) gets its own section
later.

## 1. How it starts

- `Ringmaster.exe` lives in the game folder, next to CLIENT.EXE and psycho.exe.
- Normal start: the launcher window opens.
- **Direct start** (Steam Deck, shortcuts): if "Start the game directly next time" is ticked, or
  it's run with `-play`, it applies the saved settings and starts the game with no window.
  Holding **Shift** while it starts, or running it with `-settings`, opens the window anyway.
- It starts the game the way psycho.exe does (docs/launcher-plan.md, step 1), then exits.
- If CLIENT.EXE, psycho.rez or KPCPatch.rez are missing, it says which file and where it looked,
  and Play stays disabled.

## 2. Window

Plain Windows dialog, resizable, sharp at any Windows scaling. Tabs along the top, then a bottom
bar with **Play**, **Save**, **Close**. Play saves first. Close asks if there are unsaved changes.

A setting marked *(later)* is shown disabled with "coming in a later Ringmaster version" until the
renderer work it needs is done. One whose value is currently different from Ringmaster's default
shows a small marker.

### Tab: Display

| Control | Choices | Stored as | Default |
|---|---|---|---|
| Mode | Fullscreen (borderless) / Windowed | autoexec `Windowed` 0 / 1 | Fullscreen |
| Picture shape | Fill / 16:9 / 16:10 / 4:3, black bars where the screen differs | ringmaster_ren.ini `PictureShape` | Fill |
| Smooth turning | on / off | dinput_proxy.ini `[Game] SmoothTurns` | on |
| Monitor *(later)* | list of monitors | ringmaster_ren.ini | primary |
| Window size (windowed only) | list from Windows' modes (+ common sizes) | autoexec `ScreenWidth`, `ScreenHeight` | the monitor's resolution |
| HUD size | 50-150 % (100 = as at 1280 x 720) | ringmaster_ren.ini `HudSize` | 100 |
| HUD on ultrawide screens | Near the middle / At the edges | ringmaster_ren.ini `HudMiddle` 1 / 0 | Near the middle |
| Menu and HUD scaling | Smooth / Crisp pixels | ringmaster_ren.ini `UiFilter` 1 / 2 | Crisp pixels |
| Widescreen view | Fill the screen (Hor+) / Original | ringmaster_ren.ini `HorPlus` 1 / 0 | Fill |
| Field of view | 70-120 (4:3 horizontal degrees) | autoexec `c_FOV` | 90 |
| VSync | On / Off / Driver decides | ringmaster_ren.ini `VSync` 1 / 0 / -1 | On |
| Frame-rate cap | 0 (off) or fps | ringmaster_ren.ini `FrameCap` (precise); Check tab keeps engine `MaxFPS` off | Off |

Fullscreen always uses the monitor's full resolution; menus are always 4:3 at full height.

### Tab: Graphics

| Control | Choices | Stored as | Default |
|---|---|---|---|
| Brightness *(later)* | slider | autoexec `Gamma` | 1.0 |
| Anti-aliasing | Off / 2x / 4x / 8x | ringmaster_ren.ini `Antialiasing` 0 / 2 / 4 / 8 | 2x |
| Texture filtering | Nearest / Bilinear (original) / Trilinear / Anisotropic 2x, 4x, 8x, 16x | ringmaster_ren.ini `[Display] TextureFilter` 0-6 | Anisotropic 8x (5) |
| 3D resolution | 50-400 % or 240-720 lines, each with its size in pixels | ringmaster_ren.ini `Resolution3D` | 100 |
| Low-resolution scaling | Smooth / Crisp pixels | ringmaster_ren.ini `Filter3D` 1 / 2 | Smooth |
| Detail level | Low / Medium / High (the game's Global Detail) | autoexec `c_GlobalDetail` | High (2) |
| Particles, special effects, weapon effects, head bob, screen flashes | on / off each | autoexec `c_Detail...` | on |
| Water ripples | on / off | autoexec `c_DetailPolyGrids` | on (note: water not drawn yet) |
| Original effects group: fog, mirrors, chrome, lens flares, dynamic lights, blob shadows, sprite lighting, sky parallax, sharp sky, game-drawn effects (canvases), sprite blending | on / off each; on = drawn the way the original renderer drew it, off = left out or simplified, for comparison | ringmaster_ren.ini `[Display]` | on |
| Blood | on / off | autoexec `c_AllowBlood` | on |
| Gibs | off / low / high | autoexec `GibDetail` | 5 |

### Tab: Sound

| Control | Stored as | Default |
|---|---|---|
| Sound on / off, volume | autoexec `c_DisableSound`, `c_SoundVolume` | on, 80 |
| Music on / off, volume | autoexec `c_DisableMusic`, `c_MusicVol` | on, 50 |
| Movies on / off | autoexec `c_DisableMovies` | on |
| Speech, subtitles | autoexec `c_SpeechEnabled`, `c_Subtitles` | on, on |
| 3D sound | autoexec `3DSoundProvider` / `3DSoundProviderName` | None (until tested) |

### Tab: Controls

| Control | Stored as | Default |
|---|---|---|
| Mouse sensitivity | autoexec `c_MouseSensitivity` | 1.0 (the original: 2.5) |
| Invert mouse | autoexec `c_MouseInvert` | off |
| Mouse look | autoexec `c_MouseLook` | on |
| Always walk | autoexec `c_AlwaysWalk` | off |
| Key bindings | on the Bindings tab (added 22 Dec) | |
| Controller | on/off, menus, look speed (two), response, invert, swap sticks, dead zones (two), trigger point, gentle tilt | dinput_proxy.ini `[Controller]` |

### Tab: Bindings (22 Dec)

Default keys for a game that never ran (and "Reset keys..."): the original's, with WASD to move, E swim up, Q Hawk Eyes, R Rage Orb (the
original has no key for it), G Jack-in-the-box, wheel down / up next / previous weapon. F and Look up have nothing. Existing bindings are
never changed.
A table: action, keyboard / mouse, second key, controller. Double-click (or Space) and press the
key, button, wheel direction or controller button; Delete clears. A key already in use is moved
only after asking. The look stick, Start (menu) and the console key can't be bound. Buttons put
the keys back to default.cfg's and the controller back to Ringmaster's layout. Written to
autoexec.cfg, and to the player profile when that has bindings; the controller layout is also
kept in ringmaster.ini `[Controller] Layout` and put back when the game drops it.

### Tab: Game

| Control | Stored as | Default |
|---|---|---|
| Crosshair | autoexec `c_Crosshair` | on |
| Auto-switch weapons, auto-aim | autoexec `c_AutoSwitch`, `c_AutoAim` | on, off |
| HUD elements | autoexec `c_Hud...` | all on |
| Hint box time | autoexec `c_HintBoxTime` | 3 s |

(Skill is chosen in-game per new game, so it isn't here.)

### Tab: Check

The safety page.

- **Changed from Ringmaster's defaults**: every setting whose value differs (any file),
  with its file, current value and default, and a "reset" button per line.
- **Problems**, each with a "Fix" button:
  - required values wrong (`CanvasParticles`, `RenderDLL`, proxy Mode / mouse settings);
  - dead renderer switches not at their defaults (`c_Enable...`, `MaxTextureSize`);
  - default.cfg different from the shipped file (offer to restore it, keeping a backup);
  - Ringmaster files missing or out of date (d3d.ren, dinput.dll, their versions).
- **Reset everything to Ringmaster defaults** (keeps key bindings, profile and save name).
- **Open the game folder** and **Open the backups folder**.

### Tab: Testing (always shown for now)

The frame monitor and its keys, snapshot, logging (renderer, proxy, error.log), and the
`[Debug]` renderer settings, each with its plain description from the ini files.

## 3. Files

- **Reads** autoexec.cfg, ringmaster_ren.ini and dinput_proxy.ini each time the window opens, so
  changes made in the game's own Options menus show up.
- **Writes** only the lines it changes. Unknown lines and key bindings are kept as they are, in
  their order.
- **Backups**: before the first change in a session, copies each file it will change into
  `Ringmaster backups\<date time>\` in the game folder; the last 20 sessions are kept.
- The game rewrites autoexec.cfg when it exits, so the launcher writes before starting the game,
  and the game keeps those values.
- Its own settings (direct start, last tab) go in `ringmaster.ini`.

## 3a. Shortcuts (agreed 18 Dec)

- Button on the Check tab: **Create desktop shortcut** (`Ringmaster.exe -play`, game icon).
- Button: **Add to Steam** as a non-Steam game with `-play` (for the Steam Deck), writing Steam's
  shortcuts file for each Steam user found, with a backup, and only while Steam is closed.

## 4. Not in this version

- Multiplayer settings.
- Translations.

## 5. Review answers (Paul, 18 Dec)

1. Tabs: agreed as drafted.
2. Original effects: a clearly marked group on the Graphics tab, shown openly for now; may be
   hidden by default later.
3. Frame-rate cap: off by default.
4. Desktop shortcut and Steam entry: yes (section 3a).
