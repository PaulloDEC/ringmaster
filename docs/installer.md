# The installer (in Ringmaster.exe)

One program installs, updates, launches and removes. Players download a single `Ringmaster.exe` (about 10 MB). Built 22 Dec 2026, launcher test 23.

## How a game is judged
Only by its files, never by the registry or a disc, so an install from the CD and an unpacked zip are the same thing.

- `psycho.rez` must be the US file (SHA-256). It is the one thing that proves the data; everything else can be replaced by whole 1.13 files.
  Another one = another region or a damaged file: refused, nothing changed.
- The eight-or-so program files (`is_program`) give the version: all 1.0, all 1.13, or a mixture. A mixture is version 1.1, a fan patch, or
  an update stopped halfway; since whole files are installed, all three are handled alike (we have no 1.1 files to compare with).
- Files of 1.0 that 1.13 doesn't replace (Miles, Smacker...) must be there. Music and movies are compared by size and may be missing.
- On a 1.13 game, changed texts, `default.cfg` and `psycho.exe` are left as they are.

States: `GS_*` in `install.h`. `GS_READY` opens the launcher without asking anything. Later starts skip the check when `ringmaster.ini`
`[Setup] Build` is the pack's build and the main files are there.

## What it does
1. Checks that nothing is in use and there is space; clears read-only marks (files copied from a disc have them).
2. Unpacks every new file into `Ringmaster temp` and checks its SHA-256.
3. Copies the originals to `Ringmaster backups\Before Ringmaster`, checked, and the first time also `autoexec.cfg`, `profiles` and `save`.
   Writes `undo.txt` before the first change. The first entry for a file stays, so later updates never lose the original.
4. Moves each old file aside and the new one in. Any failure puts all of it back. After a power cut the next start finds a mixture and
   finishes the job; the undo list is already complete.

Other wrappers that load themselves into the game (`ddraw.dll`, dxwrapper, `*.asi`...) are moved to the backup. Not `opengl32.dll`: the
original game never used it, so one there (ReShade) was put there for Ringmaster.

A game that never ran has no `autoexec.cfg`: `settings_new_autoexec` writes one with every default and the monitor's size.

The downloaded file is never deleted by us (programs that delete themselves look suspicious to antivirus software). The "Done" message says it can be
deleted and where it is, unless it is the game folder's own copy, compared by the file's identity on disk rather than its path.

A download put in the game folder and started there as `Ringmaster.exe` is itself the installed launcher: nothing is copied. Under any other name
(`Ringmaster (1).exe`), a `Ringmaster.exe` is made beside it and the download can be deleted. Both are in the installer test.

## Protected folders (Program Files)
A second copy of the program, elevated (`-apply "<folder>" "<report file>"`), does the work and then gives the PC's users the right to change the
folder, because the game writes its settings and saves there. The window, the launcher and the game are never elevated. Windows used to keep
such a game's writes in the user's `VirtualStore`; newer settings, profiles and saves are brought back from there and that folder is renamed,
or the game would go on seeing it.

## Removing
Check tab, "Remove Ringmaster...": puts back everything in `undo.txt`, removes what was added, keeps saved games. The backup is renamed, not deleted.

## Building a release
`python tools/make_release.py --official <1.13 files, folder or zip> --out Ringmaster.exe` after `make` in the three modules. The pack is behind the
program (format in that file). The official files are checked against the manifests and are never in the repository, so GitHub Actions can't build
releases. Left out: the GameSpy Arcade installer. `CLIENT.EXE` goes in with `binpatches/client_frame_time.md` applied. A Ringmaster.exe without a
pack (test builds) is only the launcher. The program is not signed: SmartScreen will warn.

## Tests
- `make test` in modules/launcher: unpacking and hashing against Python's zlib and hashlib, with damaged data under the address sanitizer.
- `test/wine/inst_test.py` on real files: each kind of folder, a failure at each of the 31 steps, a stopped update, undo, a damaged download, a file
  in use, VirtualStore. Every file compared before and after.
- By hand under Wine: the window, the handover to the installed copy, removal, the elevated copy (`-DRM_TEST_ELEVATE`).
- On a real Steam Deck (PaulloDEC, 26 Dec 2026): the new exe put over the old one inside the game folder and started through Steam updated itself and the game's files. A first install on a
  game without Ringmaster hasn't been tried there; it runs the same code as an update, and passes under Wine. Getting the original game onto Linux without Windows (its own CD installer) is untested too.
- Not testable here: real UAC and folder rights, SmartScreen, antivirus programs, the real psycho.rez (a stand-in took its place).
