# Handover (updated 19 Dec 2026)

Read this first in a new session, then `docs/decompile-plan.md`. Details live in
`docs/findings.md` (newest sections at the end), `docs/world-data.md`, `docs/todo.md`.

## Project and standing rules
- Ringmaster: Paul's (PaulloDEC) modernisation patch for KISS Psycho Circus (LithTech 1.5, US).
  Repo `PaulloDEC/ringmaster`. Claude commits and pushes to main; Paul uses GitHub Desktop.
- No third-party code (clean, ground-up). Reference projects and decompiled code may be studied,
  never copied in. No game files in the repo. US release only, Windows 10/11, multiplayer out
  of scope. psycho.exe kept; Ringmaster.exe sits beside it.
- README opens with a bolded AI disclosure line.
- Test packages: always `tools/make_package.sh out.zip` (all runtime files plus VERSIONS.txt).
- Wine does not work in the workspace; Windows testing is Paul's. The launcher's file logic has
  native unit tests (`make test` in modules/launcher).
- Working style Paul asked for: research the original's code before changing behaviour; no
  guessing. Today's water work took five test builds because fixes came before understanding.

## Current versions (all committed)
- Renderer `d3d.ren`: test 85 (19 Dec; untested: WeaponFOV, ChromeFallback. Confirmed: polygrids incl. the rising poison, camera-facing ribbons (whip, trails), precise frame cap, model offset, vertex-animated nodes, object-list lighting). Binary patch: client.exe 1 ms server frame-time floor (binpatches/client_frame_time.md), confirmed. Input proxy `dinput.dll`: v13. Launcher `Ringmaster.exe`: test 8 (19 Dec; untested: new settings, MaxFPS check, client.exe patch from the Check tab).

## Status
Done and confirmed by Paul:
- Launcher: profiles, Check tab, backups, tab repaint (group boxes no longer let the
  previous tab show through).
- Alt-tab: the renderer pins itself in memory; a focus watcher posts WM_ACTIVATEAPP when Windows'
  OPENGL32.DLL layer swallows it; the window minimises while away; one-pixel Overscan (default on)
  keeps the NVIDIA driver out of exclusive fullscreen.
- Chrome, blob shadows, dynamic lights, close (weapon) pass, model lighting as the original (test
  59: "much less overtly wrong", vanilla comparison pending from Paul).
- Water: containers (object type 9) are drawn; see-through world models (object alpha < 255 and
  first polygon surface flag 0x8) are drawn after the solid scene, without lightmaps; the
  underwater blue light add (full-screen additive quad) and the game's FOV wave work.

Open:
- Water surface still looks fully opaque to Paul from above and below (test 68). Parked until the
  decompilation shows exactly how the original blends it (it inherits render state from the
  line-system passes). Asked Paul: can you see anything through vanilla's surface?
- Polygrids (type 7, only for the game's water-surface effects), animated textures, blood decal
  deletion, attachment bugs, cutscene timing over 60 fps, fortune teller pops, HUD work
  (ultrawide, scaling, user HUD scale, popup text), Gamma, weapon FOV option, launcher extras
  (desktop shortcut, Steam entry, more renderer options). See docs/todo.md.
- Missing chrome on four levels (incl. R1M1b) is an original data bug (`Textures\Chrome.dtx`
  doesn't exist): leave as-is for now (Paul).
- `tools/start_original_renderer.bat` (swap in the original d3d.ren to compare) did not work for
  Paul; cause unknown, parked.

## 19 Dec session: decompilation
- Ghidra 12.2 (needs JDK 25; prebuilt zip from GitHub releases) headless; scripts, names and the
  console-variable table in `tools/ghidra/`. Frame-path excerpts in `docs/decomp/d3d/`.
- `docs/render-state-map.md`: device defaults, every pass of 0x1002bdc0 with the states it sets and
  leaves, the translucent world-model walk, and the water conclusion.
- Water: the original's blending is texture alpha, SRCALPHA / INVSRCALPHA, z writes off, no lightmap
  (what test 68 intended). Cause of the opacity, confirmed with Paul's pier snapshot: +0x13c marks
  server copies (node lists hold client objects first; the original's walk stops at +0x13c != 0),
  and test 65's alpha < 255 rule blended the server's copy while drawing the client's solid.
- Renderer test 69 (committed, built, not yet packaged): walks node lists as the original and makes
  world models translucent by surface flag 0x8 alone.

- Test 70: skybox (render table +0xf4 / +0xf8, character select nebula), Hor+ only for views
  spanning the screen width (intermission portrait), 2D drawn behind object-list scenes.

- Test 71: object-list scenes draw see-through models after solid ones (character select heads
  vs the cube); line-system line segments (projectile tracers) drawn, widened by [Display] LineScale.
- Intermission: still very slightly cropped at head and feet; projection now identical to the
  original's, so it's the game's framing at 16:9 (compare with vanilla before changing anything).

- Test 72: model lighting for flag-0x200 models as the original (gold frame), model back-face
  culling (crystal ball), flag-0x8 dynamic lights corrected, [Display] PortraitZoomOut (intermission).
- Tracers: the 19 Dec snapshot's are ribbons drawn as the original; waiting on a screenshot.
- Test 73: Hor+ from fov x alone (the game's fov y is always fov x x 9/16; the old ratio carry
  made cutscene zooms pop), see-through models before see-through world models (ball vs pillars).

- Test 74: removed the automatic snapshot at the first splat (the first-blood hitch with
  Snapshot=1); F10 monitor MOVE line for cutscene camera smoothness.

- Test 75: decals as the original (splats clipped to their polygon, kept in a pool of 1024,
  drawn every frame before see-through models); [Display] Decals.
- Test 76: splats whose texture has no alpha mask are black-keyed ([Display] KeyFlatSprites; a
  Ringmaster fix, the original would show the card).

- Test 77: F10 monitor camera measurement reworked (CAMERA updates/s and STILL %, UNEVEN turn and
  move; any motion counts). client.exe findings: Prediction (off by default) smooths objects between
  server updates (UpdateRate 10/s); MaxFPS waits with Sleep(1), the ~115 fps ceiling. See todo.md.

## Next session
1. Paul's verdicts on renderer test 85 (WeaponFOV, ChromeFallback) and launcher test 8.
2. Remaining items in todo.md: gates/drowning check at 120 fps, polygrid environment-map pass,
   animated/panning world textures, model shadows, darkening dynamic lights, HUD, gamma,
   launcher graphics options (anti-aliasing, filtering, render scale).

## Files the new session needs (the workspace does not carry over)
The previous workspace held disassemblies and game files that a new session won't have. Paul
should attach:
- the US 1.13 `d3d.ren` (original renderer), `CLIENT.EXE` and `cshell.dll` from the 1.13 game
  folder (zipped together); with these, `tools/ghidra/README.md` rebuilds the Ghidra project in
  a few minutes;
- `PSYCHO.REZ` only if game data (textures, level properties) needs checking: it is ~450 MB.
Snapshots (`ringmaster_snapshotN.bin`) are taken with F11 when `[Debug] Snapshot=1`; read them
with `tools/snapshot.py` (Snapshot(path): .u32/.f32/.vec/.read/.ok/.cstr by game address).
