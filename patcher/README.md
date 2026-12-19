# Patcher

`patch_bundler.py` snapshots a game folder, builds a patch zip from the differences, and applies it with SHA-256 checks (Python 3 standard library only).

```
python patch_bundler.py snapshot <clean game folder> before.json
python patch_bundler.py build <patched game folder> before.json patch.zip
python patch_bundler.py apply patch.zip <game folder> [--dry-run]
```

## Player release (for now)

`tools/make_release.py` builds the zip players extract over a US 1.0 (or 1.13) install: the
official 1.13 files (each checked against `manifests/us_1.0_to_1.13.json`; the GameSpy Arcade
installer left out), CLIENT.EXE with the frame-time fix, Ringmaster's files from a
`tools/make_package.sh` zip, the original 1.13 renderer as `d3d_original.ren` with
`start_original_renderer.bat`, and `Ringmaster README.txt` (back up, install, report, uninstall;
the file lists come from the manifest) plus `Ringmaster files.txt` (SHA-256 of every file).

```
python tools/make_release.py --game <folder with the 1.13 files> --ringmaster ringmaster_testNN.zip --out "Ringmaster 0.1.zip" --version "0.1 (fan test 1)"
```

## Manifests

| File | Contents |
| --- | --- |
| `manifests/us_1.0_full_install.json` | SHA-256 of all 127 files in a clean US 1.0 full install |
| `manifests/us_1.0_to_1.13.json` | What the official updates add and change, with 1.13 hashes |

Hashes only: no game data is stored in this repository.

## Before the patcher ships

- [ ] Check every file it changes or deletes against the 1.0 (or 1.13) hash before writing anything.
- [ ] Back up replaced files and roll back on any failure; offer an undo.
- [ ] Exclude list (drop the GameSpy Arcade installer, `AphexInstallFull10b5.EXE`).
- [ ] Write the launcher's registry values (`RezInstalled`, `MusicInstalled`, `MoviesInstalled`, `InstallPath` under `HKCU\Software\Third Law Interactive\Psycho Circus Launcher\1.0`), which removes the CD check on a full install.
- [ ] Ship binary deltas against 1.0 instead of whole official files.
- [ ] Apply config changes from `config/`.
- [ ] Package as a single `.exe` for players.
