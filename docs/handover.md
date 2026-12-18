# Handover (written 18 Dec 2026, end of session)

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
- Renderer `d3d.ren`: test 68. Input proxy `dinput.dll`: v13. Launcher `Ringmaster.exe`: test 7.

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

## Next session
Follow `docs/decompile-plan.md`: Ghidra headless in the workspace, load the US 1.13 d3d.ren,
apply the known structures and function names, decompile the frame path (0x1002bdc0 onward),
write `docs/render-state-map.md` (every render state each pass sets or inherits), then settle
the water and the other visual gaps from it.

## Files the new session needs (the workspace does not carry over)
The previous workspace held disassemblies and game files that a new session won't have. Paul
should attach:
- the US 1.13 `d3d.ren` (original renderer), `CLIENT.EXE` and `cshell.dll` from the 1.13 game
  folder (zipped together);
- `PSYCHO.REZ` only if game data (textures, level properties) needs checking: it is ~450 MB.
Snapshots (`ringmaster_snapshotN.bin`) are taken with F11 when `[Debug] Snapshot=1`; the Python
reader used before is not in the repo (it's simple: a region list then raw memory; rewrite if
needed, or check `modules/renderer/ren_main.c` for the format).
