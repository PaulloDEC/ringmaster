![Ringmaster: a compatibility project for KISS: Psycho Circus: The Nightmare Child](docs/banner.jpg)

**AI Disclosure: Pretty much the entire project was created by Claude AI.**

Ringmaster gets **KISS: Psycho Circus: The Nightmare Child** (Third Law Interactive, 2000) running properly on a modern Windows PC. It updates the game to its final official version, fixes the things that stop it starting or playing well today, and adds the options you'd expect from a current game: widescreen, high frame rates, controller support and more.

| | | |
| :---: | :---: | :---: |
| <img width="3840" height="2161" alt="1" src="https://github.com/user-attachments/assets/0cdf8043-2a6e-4f02-9203-81ced442b89a" /> | <img width="3840" height="2161" alt="2" src="https://github.com/user-attachments/assets/efe8f24b-477f-47b5-b321-746e1ce5e05d" /> | <img width="3840" height="2161" alt="3" src="https://github.com/user-attachments/assets/94c8b595-9dd1-4569-b809-7e78daddd323" /> |
| *Unlock arcane magic powers* | *Fight for survival in chaotic combat* | *Explore twisted, gothic worlds* |

It's still the original game underneath. The levels, monsters, weapons and music are untouched.

## Getting started

**You'll need:**

- Windows 10 or 11
- The **US version** of the game, as a **full custom install**. It doesn't matter whether it came from the original disc or an already-installed copy, or whether it's version 1.0 or already patched to 1.13. The game itself isn't included.

**Then:**

1. Download `Ringmaster.exe` from the [Releases](../../releases) page.
2. Run it. It looks for your game, and if it can't find it, you can point it to the folder.
3. Click the update button. Your original files, settings and saved games are backed up first.
4. Press **Play**.

That's it. From then on, Ringmaster is the game's launcher, and you can delete the file you downloaded. There's no need for the disc.

> **Windows might warn you** about an unknown publisher, because the program isn't signed. Choose **More info**, then **Run anyway**.

**Changed your mind?** Open the **Check** tab and choose **Remove Ringmaster...** to put your original files back. Your saved games stay.

| | | |
| :---: | :---: | :---: |
| <img width="3840" height="2161" alt="4" src="https://github.com/user-attachments/assets/b7c5b4b7-73b1-49c7-beff-4502484ddece" /> | <img width="3840" height="2161" alt="5" src="https://github.com/user-attachments/assets/25a03af4-4937-499e-a62b-7217a9c5bfeb" /> | <img width="3840" height="2161" alt="6" src="https://github.com/user-attachments/assets/f7e91397-54d0-474e-aafb-e5f0210476e6" /> |
| *Venture into abandoned ruins* | *Follow a comic-inspired storyline* | *Soak up the twisted fantasy atmosphere* |

## Features

- Any resolution and aspect ratio, with a proper widescreen view
- Menus and HUD drawn in the right proportions, with adjustable HUD size
- High frame rates with smoothly interpolated animation, tested up to 120 fps
- Separate field of view controls for the view and the weapon
- Better image quality, with anti-aliasing and anisotropic filtering
- Fullscreen or windowed, on the monitor of your choice
- Modern input handling, for far better mouse control
- Full controller support
- A modern launcher with deep customisation
- A choice of crosshairs, and you can add your own
- Works with installs from the original CD and with copied game folders
- Many tweaks specifically for the Steam Deck
- Fixes for many decades-old bugs

## Other Notes

- Only the US release is supported. Ringmaster checks before it changes anything, and leaves other versions alone.
- Multiplayer hasn't been worked on or tested. Its files are all still there if you'd like to experiment.
- The game runs on the Steam Deck, music included, but it's still being tested there.
- The music comes from Ringmaster's own player, which reads the game's own music files. The original's way, an old part of Windows, is still there as an option on the Sound tab, but it doesn't work on the Steam Deck.

Found a bug? Please [open an issue](../../issues). A screenshot and `ringmaster_ren.log` from the game folder help a lot.

---

# Under the hood

Everything below is for the curious. You don't need any of it to play.

## The approach

Psycho Circus runs on an early version of the LithTech engine, which is split into separate modules. That makes it possible to keep the original engine and game code, and replace only the parts that deal with Windows and the graphics card, which is where most of the trouble is.

| Part | What it does |
| --- | --- |
| `d3d.ren` | A new renderer, written from scratch in OpenGL. The original used DirectX features that modern PCs handle badly. |
| `dinput.dll` | Sits between the game and Windows' input system. It handles mice and controllers, and also fixes bugs in the game's own code. |
| `Ringmaster.exe` | The installer, launcher and settings editor in one. |

Bugs in the game's code are fixed in memory while it runs, so those files stay as they were. Each fix first checks that it's looking at exactly the code it expects, and does nothing if it isn't. The one exception is a small timing fix in `client.exe`, which is made in the file itself.

## How it was made

1. **Working out the game's data.** The first renderer was built by studying the game's memory while it ran, to learn how levels, models, textures and lights are stored.
2. **Decompiling the original.** Guesswork only went so far, so the original renderer was decompiled with [Ghidra](https://ghidra-sre.org/), followed by the engine and game code. Since then, the rule has been to find out how the original does something before changing it.
3. **Rebuilding.** The new renderer follows the original's drawing order, blending and lighting closely. It departs from them only on purpose, such as for widescreen, or where the original had a fault.
4. **Testing on the real thing.** Builds were played on real PCs and a Steam Deck to find anything that looked wrong. The renderer can save a snapshot of the game's memory, so a bug can be examined, and sometimes redrawn, exactly as it was on screen.

The full findings, including addresses and data structures, are in [`docs/`](docs/).

## How the installer works

Ringmaster identifies a game purely by its files' SHA-256 fingerprints, never by the registry or the disc. It carries the files from the official 1.13 update, so a 1.0 game needs no separate patches.

Everything is unpacked and verified before the first change is made. If anything goes wrong along the way, all of it is put back. If the power goes out halfway, the next run finishes the job.

If the game is in a protected folder such as Program Files, Windows asks for permission once. Ringmaster then lets the PC's users change that folder, because the game keeps its settings and saves there. More in [`docs/installer.md`](docs/installer.md).

## What's in this repository

| Folder | Contents |
| --- | --- |
| `modules/renderer/` | The OpenGL renderer |
| `modules/dinput/` | Mouse and controller support, and fixes to the game's code |
| `modules/launcher/` | The installer and launcher |
| `binpatches/` | Notes on the changes to the game's program files |
| `patcher/` | Fingerprints of the official files, and the tool that found the differences between versions |
| `tools/` | The release builder and research scripts |
| `docs/` | Technical notes |

The game's own files aren't stored here, only their fingerprints.

## Building it yourself

You'll need 32-bit MinGW (`i686-w64-mingw32-gcc`), `make` and Python 3. Run `make` in `modules/renderer`, `modules/dinput` and `modules/launcher`, in that order. To put together a complete `Ringmaster.exe`, you'll also need the files from the official 1.13 update:

```
python tools/make_release.py --official <folder or zip of the 1.13 files> --out Ringmaster.exe --version 0.9
```

Without them, you still get a working launcher, but not the installer.

## Thanks

To **Third Law Interactive** for the game, and to **zoli** (Widescreen Fix) and **Felizpe** (Windows 10 Patch), whose work showed what the game needs on modern PCs. Ringmaster learned from how their fixes behave, but uses none of their code.

This is an unofficial fan project. It isn't affiliated with or endorsed by KISS, Third Law Interactive or the game's publishers.

## Licence

Ringmaster's own code is under the [MIT licence](LICENSE). The font in the launcher on Linux is [Selawik](modules/launcher/font/LICENSE.txt), by Microsoft, under the SIL Open Font License. Four brass and lead instruments in the music player (`modules/music/gm`) are cut from [FluidR3 GM](modules/music/gm/LICENSE.txt) by Frank Wen, MIT licence. The MIT licence doesn't cover the game or its official update, or the decompiled excerpts in `docs/decomp/`, which are there for reference.
