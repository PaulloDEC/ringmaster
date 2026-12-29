# Settings audit (18 Dec 2026)

Every setting that can affect a Ringmaster test run: where it lives, what reads it, and what it
does with Ringmaster's renderer and input proxy installed. This is the groundwork for the new
launcher, which should show only the settings marked **Works** and own all the rest.

Status key:

- **Works**: read by code that still runs, and does what it says.
- **Game-side**: read by the game's own code (cshell.dll); not individually traced, expected to work.
- **Ringmaster**: superseded by a Ringmaster setting (named).
- **Dead**: only the original renderer read it; Ringmaster ignores it. Harmless.
- **Missing**: did something in the original that Ringmaster doesn't do yet.
- **Required**: must have a particular value for Ringmaster to behave.
- **Test**: may misbehave on modern Windows; not yet tested.
- **MP**: multiplayer only (out of scope).

## 1. Where settings come from, and who wins

| Source | Written by | Read by |
|---|---|---|
| Registry `HKCU\Software\Third Law Interactive\Psycho Circus Launcher\1.0` | original launcher (psycho.exe) | launcher only |
| Launcher command line (`CLIENT.EXE -rez ... ++screenwidth ... +EnableFog 0 ...`) | launcher | engine (client.exe) |
| `default.cfg` | shipped, never changes | engine, at start |
| `autoexec.cfg` | **the game, on exit** (every `c_` option and other saved variables) | engine, at start |
| In-game Options menus | player | the game; saved to `autoexec.cfg` |
| `ringmaster_ren.ini` | player | Ringmaster renderer, at start |
| `dinput_proxy.ini` | player | Ringmaster input proxy, at start |

Load order (client.exe 0x1cb2b92..): `default.cfg`, then `autoexec.cfg`, then the command line.
The command line wins.

### Profiles (found 18 Dec, after a crash)

Each player profile has its own `profiles\<name>.cfg` in the game folder (cshell 0x200cc2c0:
`%s%sprofiles`, `%s\%s.cfg`). It is a full copy of the saved variables, written with the
engine's save-config call (ILTClient +0x64), so it holds the same settings as autoexec.cfg. When
the profile is picked, the game runs it ("Executed user profile") over the values loaded from
autoexec.cfg, then saves it again. So **in play the profile's values win**; autoexec.cfg's only
apply until a profile is picked. If the two disagree on the resolution, the game switches mode
mid-game. The active profile is `c_ProfileName` in autoexec.cfg.

The launcher (test 2) therefore shows the active profile's values, writes every change to both
files, and the Check tab lists any setting where autoexec.cfg and the profile disagree.

### How old-launcher changes stick (the testing hazard)

The launcher's Advanced options reach the game like this:

1. registry value, e.g. `EnableFog`;
2. the command line, as `+EnableFog 0`;
3. cshell's option `c_EnableFog`;
4. saved into `autoexec.cfg` when the game exits;
5. turned into an engine or renderer command by cshell's apply function (0x200dbc90).

**The launcher only passes options that differ from its defaults** (psycho.exe 0x406190). So if an
option is changed and later changed back, the launcher simply stops passing it, while the changed
value stays saved in `autoexec.cfg` and keeps applying. In-game options are saved the same way.
A setting touched once can therefore quietly stay in force in every later test. The new launcher
must write `autoexec.cfg` values directly (and back the file up first) rather than rely on
command-line overrides.

## 2. Original launcher (psycho.exe)

| Launcher option | Becomes | Status with Ringmaster |
|---|---|---|
| Display: Resolution | `++screenwidth/height` | **Works** (see section 4) |
| Display: Renderer / display | `++RenderDll`, `++CardDesc` | RenderDLL must stay `d3d.ren` (Ringmaster's); CardDesc **Dead** |
| Display: colour depth | `++screendepth` | **Dead** (Ringmaster's output doesn't depend on it) |
| Disable Sound / Music / Movies | `c_DisableSound` / `c_DisableMusic` / `c_DisableMovies` | **Game-side** |
| Disable Joysticks | `c_DisableJoystick` -> `JoystickDisable` | **Must be 0** for controller support (launcher enforces it since 22 Dec) |
| Disable Light Maps | `c_EnableLightmap` -> `LightMap` | **Dead** (Ringmaster always draws lightmaps) |
| Disable Fog | `c_EnableFog` -> game's fog control -> `FogEnable` | **Works** (Ringmaster reads the fog variables; also `[Display] Fog`) |
| Disable Beams | `c_EnableLines` -> `DrawLineSystems` | **Dead** (Ringmaster always draws line systems: debris, sword trail) |
| Disable Skin Fullbrights | `c_EnableModelFB` -> `ModelFullBright` | **Dead** |
| Disable Optimized Surfaces | `c_EnableOptSurf` -> `OptimizeSurfaces` | **Dead** |
| Disable Poly Gap Fixing | `c_EnableTJuncs` -> `UseDX6Commands`* | **Dead** |
| Disable Triple Buffering | `c_EnableTripBuf` -> `TripleBuffer` | **Dead** (Ringmaster: `[Display] VSync`) |
| Disable Multi Texturing | `c_EnableMultiTex` -> `Force1Pass` | **Dead** |
| Disable Environment Mapping | `c_EnableEnvMap` -> `EnvMapEnable` | **Works** (chrome; also `[Display] Chrome`) |
| Disable Direct X 7 Commands | `c_EnableDx7Cmds` -> `UseDX7Commands` | **Dead** |
| (cshell only) DisableMirrors | `c_DrawPortals` -> `DrawPortals` | **Ringmaster** (`[Display] Mirrors`) |
| (cshell only) EnablePixDub | `c_EnablePixDub` -> `PixelDouble` | **Dead** |
| Command Line Options box | appended as typed | anything; **hazard**, hidden from view |
| Registry `RezInstalled`, `MusicInstalled`, `MoviesInstalled`, `InstallPath` | | all three `...Installed` set = no CD check |

\* cshell's command-line table maps `EnableDx6Cmds` to the option named `c_EnableTJuncs` and
`EnableTJuncs` to `c_EnableDx6Cmds`, and the apply function swaps them back, so each launcher
switch does what it says; only the names saved in `autoexec.cfg` are the wrong way round.
cshell also always sends `LightSaturate 1.0` (**Dead**).

## 3. Game options (cshell's option table, saved in autoexec.cfg)

116 options in 11 groups (cshell 0x2011f428..., 0x58 bytes each: name, default, saved flag). All
are saved to `autoexec.cfg` except `c_ShowMapErrors`.

**Input** (Options: Controls)

| Option | Default | Status |
|---|---|---|
| `c_MouseLook`, `c_MouseInvert`, `c_MouseSensitivity`, `c_LookSpring`, `c_AlwaysWalk`, `c_NormalTurnRate`, `c_FastTurnRate` | 1, 0, 2.5, 0, 0, 1.5, 2.3 | **Game-side** |
| `InputRate` | 0 | The engine's mouse smoothing floor (client.exe 0x1cd44c1). **Works at 0** with the proxy: PaulloDEC's setup runs 0 and the frame monitor confirmed smooth turning (18 Dec); 1 was also smooth in earlier tests. Leave at the default |
| `c_JoyLook`, `c_JoyInvert`, `c_DisableJoystick`, `c_JoyDeadZone`, `c_JoySensitivity` | | Since 22 Dec: `c_DisableJoystick` must be 0 and `c_JoyDeadZone` 0.01; the proxy allows for `c_JoySensitivity`; the other two do nothing. The controller's settings are in dinput_proxy.ini |

**Sound and music**

| Option | Default | Status |
|---|---|---|
| `c_DisableSound`, `c_SoundVolume`, `c_Sound16Bit`, `c_DisableMusic`, `c_MusicVol` | 0, 80, 1, 0, 50 | **Game-side** |
| `3DSoundProvider`, `3DSoundProviderName` | 0, None | **Test**: Miles 3D providers (A3D, EAX, DirectSound 3D) date from 1999; hardware ones won't exist now |
| `Max3DVoices`, `MaxSWVoices`, `MinStreamTime`, `ReverbLevel` | 16, 32, 1.0, 1.0 | **Game-side** |
| `c_MusicType` | DirectMusic | Works for PaulloDEC; DirectMusic is a legacy Windows component (findings.md, "Sound and music") |

**Gameplay and interface**

| Option | Default | Status |
|---|---|---|
| `c_DisableMovies`, `c_Crosshair`, `c_HintBoxTime`, `c_SpeechEnabled`, `c_Subtitles`, `c_AutoSwitch`, `c_AutoAim`, `c_Skill`, weapon priorities | | **Game-side** |
| `c_ProfileName`, `c_LastSaveName` | | **Game-side** (state, not options) |
| `c_InventoryMode`, `c_HudWeapons`, `c_HudArmor`, `c_HudPlayerState`, `c_HudClues`, `c_HudScore`, `c_HudTime`, `c_HudHealth`, `c_HudAmmo`, `c_HudStats`, `DamageBars` | | **Game-side** (HUD element toggles; relevant to the HUD work) |
| `c_FOV` | 90 | **Works**; with Ringmaster's `HorPlus=1` this is the 4:3 field of view, widened for wider screens |
| `Developer`, `CheatScripts` | 0 | developer only; keep 0 |

**Detail and gore** (Options: Detail)

| Option | Default | Status |
|---|---|---|
| `c_GlobalDetail` (sets the others) | 2 | **Game-side** |
| `c_DetailPolyGrids` (water ripples) | 1 | **Game-side**, but Ringmaster doesn't draw polygrids yet, so no visible effect |
| `c_DetailSpecialFX`, `c_DetailParticles`, `c_DetailFirstPersonWeaponFX`, `c_DetailHeadBob`, `c_DetailFlashblend` (screen flashes) | 1 | **Game-side** |
| `MaxTextureSize` ("Texture Quality") | 16384 | **Dead** (Ringmaster always uses full-size textures) |
| `c_AllowBlood` | 1 | **Game-side**; **Required = 1** for blood splats |
| `GibDetail` | 5 | **Game-side** |

**Display** (Options: Display; also set by the launcher)

| Option | Default | Status |
|---|---|---|
| `RenderDLL` | d3d.ren | **Required** = d3d.ren |
| `ScreenWidth`, `ScreenHeight` | 640, 480 | **Works** (section 4) |
| `Windowed` | 0 | **Works** |
| `ScreenDepth`, `CardDesc` | 16, display | **Dead** |
| `Gamma` ("Gamma Correction") | 1.0 | **Missing**: the original renderer set the screen's gamma ramp from it (d3d.ren 0x1001f0e0, fullscreen only); Ringmaster ignores it |
| `c_Enable...` options | 1 | see section 2 |

**Multiplayer**: `c_PlayerName/Title/Color/Brightness/Team/Class`, `c_Prediction`, `c_AutoRespawn`,
`c_TimeLimit`, `c_FragLimit`, `c_Teamplay`, `c_H2H`, `c_GameType`, `c_Respawn...`, penalties,
`c_AllowFOVChange`, `c_Character...`, `c_ServerName`, `c_MaxPlayers`, `c_NetServiceName`,
`c_NetPort`, `c_KeepItems`, `c_StartMap`, `c_MapListFile`, `c_StartWith...`, `UpdateRate`,
`c_UserMapDir` and `c_ShowMapErrors`: **MP** (or map-making).

## 4. Resolution and windowed mode with Ringmaster

- Fullscreen: Ringmaster always uses a borderless window covering the whole monitor and draws
  the 3D view at the monitor's own resolution. The game's resolution sets the size (and shape)
  of the 2D layer (menus, HUD, text), which is scaled to the screen. Since renderer test 89 that
  layer is sized automatically (`HudSize`), so the resolution setting only matters when windowed.
- Windowed: the window is the game's resolution.
- The resolution list (Ringmaster's `GetSupportedModes`) is the common sizes plus every mode the
  primary monitor reports.

## 5. default.cfg

| Line | Status |
|---|---|
| `"Developer" "0"` | keep |
| `"OptimizeSurfaces" "1"` | **Dead** |
| `"numruns" "0"` | game-side (run counter) |
| `"numconsolelines" "0"` | engine console |
| `"prediction" "1"`, `"updaterate" "30"` | engine networking. Single player also runs through the local server, so objects get position updates about 30 times a second: relevant to the "animation smoothing" item |
| `"c_ShowMapErrors" "0"` | map-making |
| `"CanvasParticles" "1"` | **Required = 1** (blood splats and spray need it) |
| `"Gamma" "1.0"` | see Gamma above |
| `"DrawPortals" "1"`, `"c_DrawPortals" "1"` | **Ringmaster** (`[Display] Mirrors`) |
| key and mouse bindings | **Works**; the in-game Controls menu saves changes to autoexec.cfg |

## 6. Ringmaster's own settings

`ringmaster_ren.ini`

| Setting | For |
|---|---|
| `[Display]` HorPlus, VSync, Fog, Mirrors, LensFlares, Chrome, BlobShadows, DynamicLights, SpriteLighting, Sky, SkyParallax, SkySharp, Canvases, SpriteBlend | player options (all default to the original's look) |
| `[Display]` FrameMonitor, FrameMonitorKey, FrameTraceKey | testing tools |
| `[Debug]` Snapshot, DoorTransform, Models (InvertRotation, ModelFlip, ViewModelFlip and SkyOpaque: removed in renderer test 111) | development only; leave at defaults |

`dinput_proxy.ini`

| Setting | Status |
|---|---|
| `Mode=2` | **Required** (fixes the startup crash) |
| `MouseRaw=1`, `MouseCoalesce=2`, `PreciseTimer=1` | **Required** for smooth mouse turning |
| `Log`, `DrainLogLines` | testing |
| `[Screen]` Fix32BitScreen, Force16BitLayout | **Dead** with Ringmaster's renderer: the screen fix only installs into the original d3d.ren (it checks the file's timestamp and size) |

## 7. Findings to act on

1. **Sticky settings**: old-launcher and in-game changes persist in `autoexec.cfg` even after
   being changed back in the launcher (section 1). For testing, compare `autoexec.cfg` against
   the defaults above, or start from a clean one.
2. **Required values** that nothing currently enforces: `CanvasParticles 1`,
   `c_AllowBlood 1` (for blood), `RenderDLL d3d.ren`, and the proxy's Mode / mouse settings.
3. **Gamma (brightness) does nothing** under Ringmaster: add it to the renderer (a gamma ramp, or a
   brightness pass that also works windowed).
4. **Most of the Advanced/Detail renderer switches are dead** (lightmaps, multitexture, triple
   buffering, T-junctions, DX6/DX7, optimized surfaces, pixel doubling, fullbrights, beams,
   texture quality). The launcher should not show them, and should reset them to their defaults
   so a stale value can't matter if a future change revives one.
5. Joystick options in the game's menu: superseded by the launcher's Controller settings (22 Dec).
6. **To test on Windows 10/11**: 3D sound providers and DirectMusic music.

## 8. What the new launcher should own

- Launch: build the command line itself (no CD check, no registry), resolution and windowed.
- Write `autoexec.cfg` values directly (backup first); enforce the required values; reset the dead
  ones; show a "differs from default" list; "Reset to Ringmaster defaults".
- Show: resolution, windowed, field of view, gamma (once it works), HUD scale (once it exists),
  sound and music volume / on-off, movies, subtitles, mouse sensitivity / invert, blood / gibs,
  detail options, the `[Display]` Ringmaster options. Keep debug settings out of sight.

## 9. PaulloDEC's autoexec.cfg (18 Dec)

No stale values: every `c_Enable...` option and `c_DrawPortals` are at their defaults (1), so the
old launcher's Advanced options haven't been changed. Deliberate changes: `c_MouseSensitivity`
0.97, `c_Skill` 0, resolution 1920 x 1080 fullscreen, WASD bindings (with an empty
`rangebind "##keyboard" "F8"` line, harmless). `InputRate` is 0 (see section 3). Extra variables
not in cshell's option table: `BitDepth 16` (**Dead**), `ModelWarble 0`, `WarbleScale .95`,
`WarbleSpeed 15` (original renderer variables: **Dead**; mirror warble isn't drawn yet),
`ModelAdd` / `ModelDirAdd 0 0 0` (engine model light adjustments, at zero).

### Mouse sensitivity on a new install (22 Dec)

Turning per mouse count = 0.04625 (`scale` in default.cfg) x `c_MouseSensitivity` x 0.05 radians (cshell 0x200e4840). At the original 2.5 that is
0.33 degrees a count: a full turn in 3.5 cm at 800 dpi, 1.7 cm at 1600, and visible jumps. Ringmaster's default for a game without an autoexec.cfg
is therefore 1.0 (0.13 degrees; 8.6 cm at 800 dpi), close to PaulloDEC's 0.97. An existing value is never changed.

### PaulloDEC's default.cfg (18 Dec)

Not the shipped file: lines were added during the earlier crash testing.

| Added line | Status |
|---|---|
| `ErrorLog 1`, `AlwaysFlushLog 1` | engine (client.exe): writes error.log, flushed every line. Useful for testing; not for shipping |
| `RenderDebug 5` | **Dead** (original renderer) |
| `MaxFPS 0` | engine frame cap (client.exe variable table; 0 = no cap). Felizpe's Win10 patch notes it fixes high-frame-rate gate and drowning bugs: **the engine cap is the one to use for the frame-rate option** (to examine) |
| `LodOffset -800` | **Dead** (original renderer; Ringmaster always draws full-detail models) |
| `c_DisableJoystick 1`, `c_DisableMovies 1`, `c_DisableSound 1`, `c_DisableMusic 1` | **Hazard**: overridden today by autoexec.cfg (all 0), but if autoexec.cfg is deleted or reset, the game starts with no sound, music or movies |
| joystick bindings commented out | matters only once controller support exists |

Recommendation: put the shipped default.cfg back (keeping `ErrorLog` / `AlwaysFlushLog` if error.log
is wanted). The patcher should check default.cfg against the shipped file.

## 10. Graphics options the launcher should offer (PaulloDEC, 18 Dec)

| Option | Today | Work needed |
|---|---|---|
| Display mode: fullscreen (borderless) / windowed | both work (`Windowed`) | launcher control; choice of monitor (primary only today); resizable window |
| Resolution / aspect | 3D always at the monitor's resolution; the game resolution sets the 2D layer | 3D render scale (below / above native); aspect choices (fill with Hor+, or 4:3 with side bars) |
| Anti-aliasing | none | multisampling through the pixel format (keeping the stencil buffer mirrors need) |
| Texture filtering | bilinear + mipmaps | trilinear, anisotropic levels, and an "original" choice |
| Frame rate cap | VSync on / off only | a cap (also helps the cutscene-timing bug above 60 fps) |
| VSync | `[Display] VSync` | launcher control |
| Brightness | `Gamma` ignored | add to the renderer |
| Field of view | `c_FOV` + `HorPlus` | launcher control |
| HUD scale | `[Display] HudSize` | launcher control |

Still to look at before building: the user's actual `autoexec.cfg` (to see which stale values are
present), and whether the in-game Options menus need hiding or redirecting for the dead options.
