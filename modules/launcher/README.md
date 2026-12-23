# Ringmaster launcher (Ringmaster.exe)

Starts KISS Psycho Circus with Ringmaster and edits its settings safely. It lives in the game
folder, next to CLIENT.EXE. Spec: `docs/launcher-spec.md`; what each setting does:
`docs/settings-audit.md`.

- **Play** saves, then starts the game the way the original launcher does (no CD check, no
  registry). psycho.exe is left alone.
- **Tabs**: Display, Graphics, Sound, Controls, Bindings, Game, Check. A bullet before a setting's name means it
  differs from Ringmaster's default. Hover over a setting for what it does and where it's stored.
- **Advanced options** (`F_ADVANCED` in `settings.c`) appear in their places with "Show advanced options", which is remembered.
  While something hidden differs from its default, a line at the bottom says so; clicking it opens the Check tab.
- **Testing tab**: only with `Ringmaster.exe -testing`: frame monitor, snapshots, logs, comparison and debugging switches.
- **Check tab**: everything that differs from Ringmaster's defaults, plus problems (missing files,
  stale old-launcher switches, wrong required values, test leftovers in default.cfg), each fixable.
  Nothing is written until Save or Play.
- **Files**: autoexec.cfg, ringmaster_ren.ini, dinput_proxy.ini and (for fixes) default.cfg. Only
  the lines that change are rewritten; unknown lines are kept. Before the first
  change each session the files are copied into `Ringmaster backups\<date time>\` (last 20 kept).
  Default.cfg lines are commented out (`// [Ringmaster: removed]`), never deleted.
- **Direct start**: tick "Start the game directly next time", or run `Ringmaster.exe -play`.
  Hold Shift while it starts, or run `Ringmaster.exe -settings`, to get the window anyway.
- **Profiles**: the game replays the active profile's `profiles\<name>.cfg` over autoexec.cfg
  when the profile is picked, so the launcher shows the profile's values, writes changes to both
  files, and the Check tab lists any setting where the two disagree.
- Its own settings (direct start, last tab, advanced options) are in `ringmaster.ini`.

## Building

`make` builds `build/Ringmaster.exe` (MinGW, Windows API only). `make test` runs the native unit
tests of the file handling (`test/test_settings.c`, with a small stand-in for the Windows file
functions in `test/winshim.h`) on the made-up files in `test/data`; `make test TESTDATA=<folder>`
runs them on copies of real files.
