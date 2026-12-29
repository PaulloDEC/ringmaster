# Ringmaster launcher and patcher: plan (18 Dec 2026)

## Decisions (PaulloDEC, 18 Dec)

- **One program** for patching and launching (`Ringmaster.exe`): the first run installs or updates
  the game to 1.13 plus Ringmaster; after that it opens as the launcher.
- **Plain Windows style**: standard controls, sharp at any Windows scaling (per-monitor DPI aware).
- **psycho.exe stays** untouched; Ringmaster.exe sits beside it.
- **Steam Deck: skippable**: settings are set once; a "start the game directly" mode lets Steam
  launch straight into the game with them.
- Written in C against the Windows API, built like the other modules; no third-party code.

## What it owns (from docs/settings-audit.md)

- Starting the game: builds CLIENT.EXE's command line itself (no CD check, no registry needed).
- Settings: reads and writes `autoexec.cfg`, `ringmaster_ren.ini` and `dinput_proxy.ini` directly,
  backing each up before the first change. Only settings marked Works / Game-side are shown.
- Safety: enforces the required values (`CanvasParticles 1`, `RenderDLL d3d.ren`, the proxy's
  Mode and mouse settings); resets the dead renderer switches to their defaults; shows every
  setting that differs from Ringmaster's defaults; "Reset to Ringmaster defaults"; checks
  `default.cfg` against the shipped file.
- Debug settings stay out of the normal view.

## Order of work

1. **Start the game without psycho.exe**: capture the exact command line the original launcher
   uses on PaulloDEC's PC, then confirm CLIENT.EXE starts the same way when launched directly.
2. **Spec**: the launcher's pages and every control, mapped to the file and value it writes
   (draft for PaulloDEC's review).
3. **Launcher skeleton**: find the game folder, read and show the settings, write them with
   backups, the differs-from-defaults view, reset, and Play.
4. **Renderer options it exposes**, each a contained renderer change: brightness (Gamma),
   texture filtering, anti-aliasing, frame-rate cap (via the engine's MaxFPS: examine first),
   3D render scale, monitor choice. HUD scale follows the HUD work.
5. **Steam Deck direct-start mode.**
6. **Patcher**: 1.0 to 1.13 with checks, backups and undo (manifest:
   `patcher/manifests/us_1.0_to_1.13.json`), folded into the same program.

## Step 1 result (18 Dec): the original launcher's command line

From PaulloDEC's ringmaster_ren.log (test 55), with default Advanced options and no display overrides:

```
"<game>\CLIENT.EXE" -windowtitle "The Nightmare Child" -exedir "<game>"
    -rez "<game>\psycho.rez" -rez "<game>" -rez "<game>\KPCPatch.rez"
```

Resource order: the main archive, the loose files in the game folder, then the 1.13 patch archive
(each later one overrides). No `++screenwidth` etc.: display settings come from autoexec.cfg.
Paths must not end in a backslash inside quotes (Windows command-line parsing would swallow the
quote). Test: `start_ringmaster.bat` (same command line, no psycho.exe).

Result: start_ringmaster.bat starts the game and it plays normally (PaulloDEC, 18 Dec). Windows showed
its "downloaded file" security warning first: unblocking clears it; Ringmaster.exe will need code
signing to avoid SmartScreen warnings for other players. Step 2 draft: docs/launcher-spec.md.

## Step 3 (18 Dec): launcher test 1

`modules/launcher`: Ringmaster.exe with all the spec's tabs, the Check tab, backups, Play and
direct start. File handling passes its unit tests (37 checks) on made-up files and on copies of
PaulloDEC's real autoexec.cfg, default.cfg and ini files. The window itself couldn't be run here (Wine
fails to start in the build workspace), so its first run is PaulloDEC's. Not yet: desktop shortcut,
Steam entry, the "later" renderer options.
