# Patcher

`patch_bundler.py` snapshots a game folder, builds a patch zip from the differences, and applies it with SHA-256 checks (Python 3 standard library only).

```
python patch_bundler.py snapshot <clean game folder> before.json
python patch_bundler.py build <patched game folder> before.json patch.zip
python patch_bundler.py apply patch.zip <game folder> [--dry-run]
```

## Player release

The installer is part of `Ringmaster.exe`: see `docs/installer.md`. `tools/make_release.py` builds it.

## Manifests

| File | Contents |
| --- | --- |
| `manifests/us_1.0_full_install.json` | SHA-256 of all 127 files in a clean US 1.0 full install |
| `manifests/us_1.0_to_1.13.json` | What the official updates add and change, with 1.13 hashes |
| `manifests/us_1.0_sizes.json` | Sizes of the 1.0 files (music and movies are compared by size); 0 = not recorded |

Hashes and sizes only: no game data is stored in this repository.
