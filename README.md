# Ringmaster

**AI Disclosure: Pretty much the entire project was created by Claude AI.**

Ringmaster is a modernisation patch for **KISS Psycho Circus: The Nightmare Child** (Third Law Interactive, 2000). It takes an original US 1.0 install to a fully patched, fixed game that starts, plays and looks right on current PCs.

> Status: early development. Nothing here is ready for players yet.

## Goals

1. **Launch reliably** on Windows 10 and 11, with no CD needed.
2. **Modern input:** fixed mouse handling and proper controller support, including the Steam Deck.
3. **Modern presentation:** any resolution, any frame rate, aspect ratios up to ultrawide, with the HUD and 2D elements drawn correctly.
4. **Stability:** as few crashes and bugs as possible.

Multiplayer and non-US releases are out of scope.

## How it works

The original engine (`client.exe`) and game code (`cshell.dll`, `object.lto`, `server.dll`) stay. Ringmaster replaces the modules where the game meets modern Windows (input, renderer, sound, music) with its own drop-in DLLs, and fixes specific bugs in game code with small, verified binary patches. No third-party mods are bundled.

## Repository layout

| Folder | Holds |
| --- | --- |
| `modules/dinput/` | The input module: replacement `dinput.dll` (Raw Input mouse, startup crash fix) |
| `modules/renderer/` | The OpenGL 3.3 replacement for `d3d.ren` (not started) |
| `modules/audio/` | Sound and music work (not started) |
| `patcher/` | The patch builder and the hash manifests of the official releases |
| `binpatches/` | Small verified patches to game files |
| `config/` | Changes the patch makes to `default.cfg` and `autoexec.cfg` |
| `docs/` | Technical findings and notes |
| `tools/` | Analysis scripts |

The game's own files are never stored here: only Ringmaster's code and the recipes that change the game.

## Building

Every push is built by GitHub Actions (see the **Actions** tab). To build the input module yourself you need 32-bit MinGW (`i686-w64-mingw32-gcc`):

```
cd modules/dinput
make test    # unit tests
make         # builds build/dinput.dll
```

## Thanks

zoli (Widescreen Fix) and Felizpe (Windows 10 Patch) showed what the game needs on modern PCs. Ringmaster learns from how their fixes work but uses none of their code.

## Licence

To be decided.
