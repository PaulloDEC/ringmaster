#!/usr/bin/env python3
"""
make_release.py - build the player package: the official US 1.13 update files plus Ringmaster,
as one zip to extract over a US 1.0 (or 1.13) install, with install / backup / revert notes.

    python tools/make_release.py --game <folder with the 1.13 files> \
        --ringmaster <ringmaster_testNN.zip from tools/make_package.sh> --out <release.zip> \
        [--version "0.1 (fan test 1)"]

--game can be a patched game folder: only the files the 1.13 update adds or changes are taken
from it, and each must match the 1.13 hash in patcher/manifests/us_1.0_to_1.13.json exactly
(CLIENT.EXE may also already carry the frame-time fix). Anything else stops the build, so a
locally edited default.cfg or a test build never ends up in a release.

Python 3 standard library only.
"""
import argparse
import datetime
import hashlib
import io
import json
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = ROOT / "patcher" / "manifests" / "us_1.0_to_1.13.json"

# Left out of the release: the GameSpy Arcade installer the 1.13 update bundled.
EXCLUDE = {"aphexinstallfull10b5.exe"}

# binpatches/client_frame_time.md
CLIENT_113 = "16131ccf2f80a7569a347f8311158b38bab816e6d08a0c1d9a6e861df472f156"
CLIENT_FIXED = "fefa58486ed15311bcf67fcd387a5e1dfdaa54a25cac6e7c94995f0e6248f287"
CLIENT_PATCH = [(0x664ba, bytes.fromhex("c078d301"), bytes.fromhex("f474d301")),
                (0x664cf, bytes.fromhex("c078d301"), bytes.fromhex("f474d301"))]

RINGMASTER_FILES = ["d3d.ren", "ringmaster_ren.ini", "dinput.dll", "dinput_proxy.ini", "Ringmaster.exe"]
# must sit next to CLIENT.EXE (it checks)
EXTRA_FILES = [("tools/start_original_renderer.bat", "start_original_renderer.bat")]


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def find_case_insensitive(folder: Path, rel: str) -> Path | None:
    cur = folder
    for part in rel.split("/"):
        if not cur.is_dir():
            return None
        match = [p for p in cur.iterdir() if p.name.lower() == part.lower()]
        if not match:
            return None
        cur = match[0]
    return cur if cur.is_file() else None


def patch_client(data: bytes) -> bytes:
    b = bytearray(data)
    for off, old, new in CLIENT_PATCH:
        if b[off:off + 4] != old:
            raise SystemExit(f"CLIENT.EXE: unexpected bytes at {off:#x}; not patching")
        b[off:off + 4] = new
    out = bytes(b)
    if sha256(out) != CLIENT_FIXED:
        raise SystemExit("CLIENT.EXE: patched result has the wrong hash")
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", required=True, type=Path, help="folder holding the official 1.13 files")
    ap.add_argument("--ringmaster", required=True, type=Path, help="Ringmaster package zip (tools/make_package.sh)")
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("--version", default="0.1", help="release name shown in the notes")
    ap.add_argument("--manifest", type=Path, default=MANIFEST, help=argparse.SUPPRESS)   # tests only
    args = ap.parse_args()

    man = json.loads(args.manifest.read_text())
    added = [e for e in man["added"] if e["path"].lower() not in EXCLUDE]
    modified = [e for e in man["modified"]]

    files: list[tuple[str, bytes]] = []       # (name in zip, data)
    problems = []

    # --- official 1.13 files
    for entry in added + modified:
        rel = entry["path"]
        if rel.lower() == "d3d.ren":
            continue                          # replaced by Ringmaster's; the original goes in as d3d_original.ren
        p = find_case_insensitive(args.game, rel)
        if not p:
            problems.append(f"missing: {rel}")
            continue
        data = p.read_bytes()
        h = sha256(data)
        name = p.relative_to(args.game).as_posix()
        if rel.lower() == "client.exe":
            if h == CLIENT_113:
                data = patch_client(data)
            elif h != CLIENT_FIXED:
                problems.append(f"{name}: neither the 1.13 file nor 1.13 with the frame-time fix")
                continue
        elif h != entry["sha256"]:
            problems.append(f"{name}: not the official 1.13 file (hash {h[:12]}..., want {entry['sha256'][:12]}...)")
            continue
        files.append((name, data))

    d3d = next(e for e in modified if e["path"].lower() == "d3d.ren")
    p = find_case_insensitive(args.game, "d3d_original.ren") or find_case_insensitive(args.game, "d3d.ren")
    if p and sha256(p.read_bytes()) == d3d["sha256"]:
        files.append(("d3d_original.ren", p.read_bytes()))
    else:
        problems.append("the original 1.13 d3d.ren (as d3d_original.ren or d3d.ren) not found")

    # --- Ringmaster
    with zipfile.ZipFile(args.ringmaster) as z:
        names = {n.lower(): n for n in z.namelist()}
        for f in RINGMASTER_FILES:
            if f.lower() not in names:
                problems.append(f"Ringmaster package lacks {f}")
                continue
            files.append((f, z.read(names[f.lower()])))
        versions = z.read(names["versions.txt"]).decode("utf-8", "replace") if "versions.txt" in names else ""
    for src, dst in EXTRA_FILES:
        files.append((dst, (ROOT / src).read_bytes()))

    if problems:
        print("Release not built:")
        for p in problems:
            print("  -", p)
        return 1

    # --- notes
    replaced = sorted([e["path"] for e in modified], key=str.lower)
    new = sorted([e["path"] for e in added], key=str.lower) + ["d3d_original.ren", "dinput.dll", "dinput_proxy.ini",
                                                              "ringmaster_ren.ini", "Ringmaster.exe",
                                                              "start_original_renderer.bat", "Ringmaster README.txt",
                                                              "Ringmaster files.txt"]
    today = datetime.date.today().isoformat()
    readme = README.format(version=args.version, date=today,
                           backup="\n".join("    " + r.replace("/", "\\") for r in replaced),
                           new="\n".join("    " + n.replace("/", "\\") for n in new))
    files.append(("Ringmaster README.txt", readme.replace("\n", "\r\n").encode()))
    listing = [f"Ringmaster {args.version} - files in this package ({today})", "",
               "SHA-256                                                           file"]
    for name, data in sorted(files, key=lambda f: f[0].lower()):
        listing.append(f"{sha256(data)}  {name}")
    listing += ["", "Components:", versions.strip()]
    files.append(("Ringmaster files.txt", "\r\n".join(listing).encode()))

    args.out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in files:
            z.writestr(name, data)
    print(f"built {args.out} ({len(files)} files)")
    return 0


README = """RINGMASTER {version} for KISS Psycho Circus: The Nightmare Child
======================================================================
Package built {date}. Test release for experienced players: please report anything that looks or
behaves differently from the original game.

Ringmaster brings the game up to the official 1.13 update and adds a new renderer (OpenGL, any
resolution, widescreen, high frame rates), an input fix (no startup crash, smooth mouse), a
launcher (Ringmaster.exe) and fixes for bugs that appear on modern PCs, such as cutscenes running
fast above 100 fps.

WHAT YOU NEED
- KISS Psycho Circus, US version 1.0 (from the CD) or 1.13, fully installed.
  Other language versions are not supported yet.
- Windows 10 or 11.

1. BACK UP FIRST
----------------
Close the game. In your game folder (the one with CLIENT.EXE), make a folder called
"Backup before Ringmaster" and COPY these files into it - this package replaces them:

{backup}

Also copy these, if you have them (your settings and saved games):

    autoexec.cfg
    profiles\\ (folder)
    save\\ (folder: your saved games)

Simplest of all, if you have the space: copy the whole game folder somewhere safe.

2. INSTALL
----------
Extract everything in this zip into the game folder, next to CLIENT.EXE, and allow it to
replace the existing files.

3. PLAY
-------
Start Ringmaster.exe (from now on, use it instead of the game's own launcher or psycho.exe).
- Play starts the game. Settings are on the tabs; hover over any setting to see what it does.
- Open the Check tab once: it lists anything in your setup that works against Ringmaster
  (left-over settings from the old launcher, an engine frame cap, and so on), each fixable with
  one click. Nothing is written until you press Save or Play.
- The game may show the original's resolution setting; Ringmaster always draws the 3D view at
  your monitor's full resolution. Menus and HUD follow the "Menu and HUD resolution" setting.
- Ringmaster.exe backs up the files it changes into "Ringmaster backups\\" before every change.

REPORTING PROBLEMS
------------------
Please include:
- what you saw and where (level, what you were doing), with a screenshot if you can;
- ringmaster_ren.log and dinput_proxy.log from the game folder (written every run);
- "Ringmaster files.txt" from this package, or the Renderer and Input proxy lines from the
  launcher's Check tab, so we know which version you have.
To compare with the original renderer, run start_original_renderer.bat in the game folder (it
swaps the original 1.13 d3d.ren in for that run and puts Ringmaster's back afterwards; the
original renderer still crashes on alt-tab).

4. UNINSTALL (BACK TO YOUR OLD VERSION)
---------------------------------------
Close the game, then in the game folder:
a) Delete these files, which the package added:

{new}

   Also delete these if present (written by Ringmaster): ringmaster_ren.log, dinput_proxy.log,
   ringmaster.ini, ringmaster_snapshot*.bin and the "Ringmaster backups" folder (or keep it: it
   holds copies of your settings files).
b) Copy everything from "Backup before Ringmaster" back into the game folder, replacing files.

If you were on 1.13 before installing, keep step (a) to the Ringmaster files only
(d3d_original.ren onward in the list) and restore your backed-up files as in step (b).

Games saved after installing may not load in version 1.0; your backed-up save\\ folder keeps the
ones from before.
"""

if __name__ == "__main__":
    sys.exit(main())
