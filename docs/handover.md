# Handover (23 Dec 2026, build 75)

Read this first in a new session. Then only what the task needs: `findings.md` (how the game works, with addresses; newest at the end), `todo.md` (history and open items),
`music-plan.md`, `installer.md`, `settings-audit.md`, `render-state-map.md`, `world-data.md`, `resolution-plan.md`.

## What it is
Ringmaster, Paul's (PaulloDEC) modernisation of KISS Psycho Circus (LithTech 1.5, US). One file, `Ringmaster.exe`: installer (US 1.0 to a fixed 1.13) and launcher. In it:
- `modules/renderer`: `d3d.ren`, our OpenGL renderer in place of the original (test 109)
- `modules/dinput`: `dinput.dll` (proxy v27): mouse, controllers, fixes to the game's code in memory, HUD scaling, the music player (`modules/music`), the freeze logger (`watchdog.c`)
- `modules/launcher`: `Ringmaster.exe` (test 28), all settings and bindings, installer, removal

## Standing rules
- Research the original's code before changing behaviour; no guessing. The original is the reference; deliberate differences are options or noted.
- Once Paul has asked for a feature, build it and send it without asking again.
- No third-party code except what the README lists (fonts, FluidR3 brass). No game files in the repo, hashes only. Decompiled reference code in `docs/decomp` stays. MIT.
- US release, Windows 10/11, and the Steam Deck through Proton. `psycho.exe` is left alone. Don't damage the original install where avoidable. GameSpy left out, multiplayer files kept.
- README opens with a bolded AI disclosure line. Commit as Claude <noreply@anthropic.com>, push to main. Paul uses GitHub Desktop and wants walkthroughs for GitHub features.
- Don't build or run GothicKit/dmusic or the Kron4ek Wine builds: not approved.
- Music needn't be more exact than it is now (Paul, 23 Dec).

## Where things stand
- Music: our player on Wine/Proton, DirectMusic on Windows by default (`[Sound] MusicPlayer` 0 automatic, 1 ours, 2 DirectMusic; also in the launcher's Sound tab). Matches in all 46 pieces.
- Deck, confirmed by Paul: music plays, HUD crisp, controller works without the launch option. Launcher font, outlines and scroll bars there fixed in build 74, not yet confirmed.

## Waiting for Paul
1. How build 75's music sounds on his PC, then **whether our player becomes the default on Windows** (asked 23 Dec, no answer yet; DirectMusic would stay as an option).
2. Launcher on the Deck (font, outlines, scroll bar on Graphics).
3. Not reported back yet: lightning bolt fix; decals after loading into the same level; music after the end of Boss 1; Remove Ringmaster, after which the original should still start; installing in Program Files;
   updating a game already at 1.13; PS4/PS5 controllers; level effects (R1M3A water, R3M4A steps, R1M4A/B confetti, R4M3A lava, R2M2C rotating mirror); HUD on 4K; intermission portrait; auto-aim marker;
   whether Crisp pixels stays.

## Next: the first public release, 0.9
Paul held it back until the music was sorted and is in no hurry; ask before starting. Real version numbers in place of test numbers, hide the Testing tab, README wording and screenshot, tidy the launcher README,
a GitHub release with a step-by-step walkthrough. A freeze report from anyone: look for `[watch]` lines in `dinput_proxy.log`.

## Setting up a workspace
Nothing outside the repository carries over. Paul has four files to attach: `ringmaster_workspace_1_code.zip` (game binaries and the full decompilation), `_2_game.zip` (test copy of the game, US 1.0 and
1.13 files), `_3_levels.zip` (levels, unpacked), `_4_movies.zip`. **1 and 2 are enough for nearly everything.** Clone the repo to `/home/claude/ringmaster`, then:

    bash tools/rig/setup.sh <the zips>        # tools, Wine, files back in place, screen and sound: a few minutes

- Decompiled code: `/home/claude/decomp/{client,cshell,all,server}` (`all` = the original d3d.ren), one file per function. Disassembly: `python3 /tmp/dz.py cshell.dll 200d9960:80`.
  Bases: client.exe 0x1CA0000, cshell.dll 0x20000000, object.lto and d3d.ren 0x10000000.
- Run Wine with a clean environment (`/tmp/w.sh wine ...`): inheriting the session's own makes it crash. "The input test all fails" or no window: Xvfb has died, `bash /tmp/xv.sh`. No sound: `bash /tmp/snd.sh`.
- Checks before sending a build:
  - `make -C modules/dinput test`, `make -C modules/launcher test`
  - input, in Wine: `cd modules/dinput; WINEPREFIX=/tmp/wp DISPLAY=:98 ARCH=i686 bash test/wine/run.sh /tmp/eh` (53 PASS)
  - installer: `bash /tmp/instt.sh` ("all passed")
  - in the game: `sh modules/music/test/run_game.sh /tmp/dtest.dll`, copy it to `/tmp/wp/drive_c/KPC/dinput.dll`, `bash /tmp/fulltest.sh`: goes through menu, song 2 and boss 1's music. The normal dll stays at the menu.
  - all music: `modules/music/test/render.c`; launcher picture: `/tmp/shot.sh <exe> <png>`; launcher as in the Deck's Game Mode: build with `-DTEST_NO_EDGE=1`
- Release: `python3 tools/make_release.py --official /home/claude/rel/u113 --out /home/claude/rel/out/Ringmaster.exe --version 0.2`. Build number = commit count. Raise the test number of whatever changed first
  (launcher.c `RM_LAUNCHER_VERSION`, "proxy vNN" in dinput_proxy.c, the renderer's own).
- If game files changed for the rig: `python3 tools/rig/bundle.py pack <folder>` and give Paul the new zips.
- The full game's `psycho.rez` (about 450 MB) was never here; only its levels.
