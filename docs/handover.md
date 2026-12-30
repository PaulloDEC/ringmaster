# Handover (30 Dec 2026, build 88: 0.9 release candidate)

Read this first in a new session. Then only what the task needs: `findings.md` (how the game works, with addresses; newest at the end), `todo.md` (history and open items),
`music-plan.md`, `installer.md`, `settings-audit.md`, `render-state-map.md`, `world-data.md`, `resolution-plan.md`.

## What it is
Ringmaster, PaulloDEC's modernisation of KISS Psycho Circus (LithTech 1.5, US). One file, `Ringmaster.exe`: installer (US 1.0 to a fixed 1.13) and launcher. In it:
- `modules/renderer`: `d3d.ren`, our OpenGL renderer in place of the original (test 119)
- `modules/dinput`: `dinput.dll` (proxy v33): mouse, controllers, fixes to the game's code in memory, HUD scaling, the music player (`modules/music`), the freeze logger (`watchdog.c`)
- `modules/launcher`: `Ringmaster.exe` (test 34), all settings and bindings, installer, removal

## Standing rules
- **GitHub Actions minutes are short** (PaulloDEC, 26 Dec): every push costs about 2. Bundle fixes, push once per batch, and put `[skip ci]` in the commit message; the checks below cover more than the workflow does. Fewer builds for PaulloDEC too.
- Research the original's code before changing behaviour; no guessing. The original is the reference; deliberate differences are options or noted.
- Once PaulloDEC has asked for a feature, build it and send it without asking again.
- No third-party code except what the README lists (fonts, FluidR3 brass). No game files in the repo, hashes only. Decompiled reference code in `docs/decomp` stays. MIT.
- US release, Windows 10/11, and the Steam Deck through Proton. `psycho.exe` is left alone. Don't damage the original install where avoidable. GameSpy left out, multiplayer files kept.
- README opens with the banner (docs/banner.jpg, no heading), then a bolded AI disclosure line. It is written as from one unnamed maker: no "we", no names. Commit as Claude <noreply@anthropic.com>, push to main. PaulloDEC uses GitHub Desktop and wants walkthroughs for GitHub features.
- Don't build or run GothicKit/dmusic or the Kron4ek Wine builds: not approved.
- Music needn't be more exact than it is now (PaulloDEC, 23 Dec).

## Where things stand
- Music: our player everywhere by default (PaulloDEC, 23 Dec, after listening on his PC; may be walked back after more playtesting). DirectMusic is an option (`[Sound] MusicPlayer` 0 ours, 2 DirectMusic; also in the launcher's Sound tab). Matches in all 46 pieces.
- Deck, confirmed by PaulloDEC: updating there, by replacing the exe in the game folder (26 Dec; first install untested, see installer.md); music plays, HUD crisp, controller works without the launch option. Launcher there: font, outlines and scroll bars confirmed (23 Dec).
- Build 76, confirmed by PaulloDEC (23 Dec): sky fog in the Beastmaster intro, dithering (banding practically gone, no change in performance), lightning bolts, old blood splats gone after loading a save in the same level.

## Waiting for PaulloDEC
Build 77: the launcher's new layout (docs/todo.md, end). Build 78's crosshairs: confirmed (23 Dec). Build 79: the triangle's missing picture. For a snapshot or the frame monitor, start `Ringmaster.exe -testing`.

Not reported back yet: music after the end of Boss 1; Remove Ringmaster, after which the original should still start; installing in Program Files;
   updating a game already at 1.13; PS4/PS5 controllers; level effects (R1M3A water, R3M4A steps, R1M4A/B confetti, R4M3A lava, R2M2C rotating mirror); HUD on 4K; intermission portrait; auto-aim marker;
   whether Crisp pixels stays.

## Next: the first public release, 0.9
Under way since 29 Dec: build 88 is the release candidate (86 crashes at lightning), tag `v0.9`, uploaded by PaulloDEC himself (he asks for a step-by-step walkthrough). Left: his tests of that file, README screenshots, repository to public.
The repository is about to be public: no first names, no private paths, nothing from players' logs in the files or the commit messages. A freeze report from anyone: look for `[watch]` lines in `dinput_proxy.log`.

## Setting up a workspace
Nothing outside the repository carries over. PaulloDEC has four files to attach: `ringmaster_workspace_1_code.zip` (game binaries and the full decompilation), `_2_game.zip` (test copy of the game, US 1.0 and
1.13 files), `_3_levels.zip` (levels, unpacked), `_4_movies.zip`. **1 and 2 are enough for nearly everything.** Clone the repo to `/home/claude/ringmaster`, then:

    bash tools/rig/setup.sh <the zips>        # tools, Wine, files back in place, screen and sound: a few minutes

- Decompiled code: `/home/claude/decomp/{client,cshell,all,server}` (`all` = the original d3d.ren), one file per function. Disassembly: `python3 /tmp/dz.py cshell.dll 200d9960:80`.
  Bases: client.exe 0x1CA0000, cshell.dll 0x20000000, object.lto and d3d.ren 0x10000000.
- Run Wine with a clean environment (`/tmp/w.sh wine ...`): inheriting the session's own makes it crash. "The input test all fails" or no window: Xvfb has died, `bash /tmp/xv.sh`. No sound: `bash /tmp/snd.sh`.
- Build the modules first (`for m in renderer dinput launcher; do make -C modules/$m; done`): the launcher and installer tests use the results.
- Checks before sending a build:
  - `make -C modules/dinput test`, `make -C modules/launcher test`
  - input, in Wine: `cd modules/dinput; WINEPREFIX=/tmp/wp DISPLAY=:98 ARCH=i686 bash test/wine/run.sh /tmp/eh` (53 PASS)
  - installer: `bash /tmp/instt.sh` ("all passed"; without the movies of zip 4, "a US 1.0 install is recognised" alone fails)
  - renderer, in Wine: `modules/renderer/test/wine/world_test.c` (no argument, `x`, `fbo`, `aa`) and `offscreen_test.c`; how to build is at the top of each
  - in the game: `sh modules/music/test/run_game.sh /tmp/dtest.dll`, copy it to `/tmp/wp/drive_c/KPC/dinput.dll`, `bash /tmp/fulltest.sh`: goes through menu, song 2 and boss 1's music. The normal dll stays at the menu.
  - all music: `modules/music/test/render.c`; launcher picture: `/tmp/shot.sh <exe> <png>`; launcher as in the Deck's Game Mode: build with `-DTEST_NO_EDGE=1`
- Release: `python3 tools/make_release.py --official /home/claude/rel/u113 --out /home/claude/rel/out/Ringmaster.exe --version 0.9 --build N`. N = the last build given to PaulloDEC + 1 (without `--build` it is the commit count, which a partial clone gets wrong). Raise the test number of whatever changed first
  (launcher.c `RM_LAUNCHER_VERSION`, "proxy vNN" in dinput_proxy.c, the renderer's own).
- If game files changed for the rig: `python3 tools/rig/bundle.py pack <folder>` and give PaulloDEC the new zips.
- The full game's `psycho.rez` (about 450 MB) was never here; only its levels.
