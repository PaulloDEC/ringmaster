#!/usr/bin/env python3
"""
make_release.py - build the Ringmaster.exe players download: launcher, installer and every file it installs.

    python tools/make_release.py --official <folder or patch_bundler zip with the 1.13 files> \
        --out <Ringmaster.exe> [--version 0.9]

Run after `make` in modules/renderer, modules/dinput and modules/launcher. The official files are checked
against patcher/manifests/us_1.0_to_1.13.json; anything else stops the build. They are never stored in the
repository, so releases are built where those files are (not by GitHub Actions).

The files go in a pack behind the program (read by modules/launcher/install.c):
  "RMPACK01" u32 count u32 build char version[32]
  count x { char path[64]; u32 kind, size, packed, off; u8 sha[32], sha10[32], alt[32] }
  the data, each file raw deflate
  "RMPKEND1" u64 start of the pack u32 its length u32 build
Python 3 standard library only.
"""
import argparse, hashlib, json, struct, subprocess, sys, zipfile, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAN = ROOT / "patcher" / "manifests"
OFFICIAL, RINGMASTER, INI, BASE = 1, 2, 3, 4
EXCLUDE = {"aphexinstallfull10b5.exe"}          # the GameSpy Arcade installer: that service is gone
NONE = bytes(32)
# binpatches/client_frame_time.md
CLIENT_FIXED = "fefa58486ed15311bcf67fcd387a5e1dfdaa54a25cac6e7c94995f0e6248f287"
CLIENT_PATCH = [(0x664ba, bytes.fromhex("c078d301"), bytes.fromhex("f474d301")),
                (0x664cf, bytes.fromhex("c078d301"), bytes.fromhex("f474d301"))]
OURS = [("d3d.ren", RINGMASTER, "modules/renderer/build/d3d.ren"), ("dinput.dll", RINGMASTER, "modules/dinput/build/dinput.dll"),
        ("ringmaster_ren.ini", INI, "modules/renderer/ringmaster_ren.ini"), ("dinput_proxy.ini", INI, "modules/dinput/build/dinput_proxy.ini")]
# Ringmaster's crosshairs: like the ini files only put there when missing, so a changed picture is kept
OURS += [("interface/crosshairs/" + p.relative_to(ROOT / "modules/crosshairs").as_posix(), INI, p.relative_to(ROOT).as_posix())
         for p in sorted((ROOT / "modules/crosshairs").rglob("*")) if p.suffix in (".pcx", ".txt")]


def licences():
    """the licence texts that have to travel with the program, in one file in the game folder"""
    out = ["RINGMASTER: LICENCES", "",
           "KISS Psycho Circus itself, and the files of its official 1.13 update, belong to their owners and are not covered by these.", ""]
    for title, p in (("Ringmaster", "LICENSE"), ("Selawik, the launcher's font on Linux", "modules/launcher/font/LICENSE.txt"),
                     ("FluidR3 GM, four brass and lead instruments of the music player", "modules/music/gm/LICENSE.txt")):
        out += ["=" * 78, title, "=" * 78, "", (ROOT / p).read_text(encoding="utf-8").strip(), ""]
    return b"\xef\xbb\xbf" + "\r\n".join("\n".join(out).splitlines()).encode() + b"\r\n"


def sha(d): return hashlib.sha256(d).digest()


def official_files(src: Path):
    """{sha256 hex: data} of everything in a folder or zip"""
    if src.is_dir():
        return {hashlib.sha256(d).hexdigest(): d for d in (p.read_bytes() for p in src.rglob("*") if p.is_file() and p.stat().st_size < 64 << 20)}
    with zipfile.ZipFile(src) as z:
        return {hashlib.sha256(d).hexdigest(): d for d in (z.read(n) for n in z.namelist() if not n.endswith("/"))}


def build_pack(official: Path, build: int, version: str, rez_sha=None):
    ten = json.load(open(MAN / "us_1.0_full_install.json")); sizes = {k.lower(): v for k, v in json.load(open(MAN / "us_1.0_sizes.json")).items()}
    upd = json.load(open(MAN / "us_1.0_to_1.13.json")); have = official_files(official)
    old = {k: bytes.fromhex(v["sha256"]) for k, v in ten.items()}
    files, missing = [], []
    alt_ren = NONE
    for e in upd["added"] + upd["modified"]:
        low = e["path"].lower(); new = bytes.fromhex(e["sha256"])
        if low in EXCLUDE: continue
        if low == "d3d.ren": alt_ren = new; continue          # Ringmaster's own goes in its place
        d = have.get(e["sha256"])
        if d is None: missing.append(e["path"]); continue
        alt = NONE
        if low == "client.exe":
            b = bytearray(d)
            for off, a, z in CLIENT_PATCH:
                assert b[off:off + 4] == a
                b[off:off + 4] = z
            alt, d = new, bytes(b)
            assert hashlib.sha256(d).hexdigest() == CLIENT_FIXED
        files.append((e["path"], OFFICIAL, d, sha(d), old.get(low, NONE), alt))
    if missing: sys.exit("official 1.13 files not found: " + ", ".join(missing))
    for path, kind, src in OURS:
        d = (ROOT / src).read_bytes()
        files.append((path, kind, d, sha(d), old.get(path, NONE), alt_ren if path == "d3d.ren" else NONE))
    d = licences(); files.append(("ringmaster_licences.txt", RINGMASTER, d, sha(d), NONE, NONE))
    changed = {e["path"].lower() for e in upd["modified"]}
    for low, v in ten.items():
        if low in changed: continue
        h = bytes.fromhex(v["sha256"])
        if low == "psycho.rez" and rez_sha: h = rez_sha
        files.append((v["path"], BASE, None, h, h, NONE))
    table, data = b"", b""; start = 48 + 176 * len(files)
    for path, kind, d, h, h10, alt in files:
        p = path.replace("/", "\\").encode(); assert len(p) < 64
        z = b""
        if d is not None:
            c = zlib.compressobj(9, zlib.DEFLATED, -15, 9); z = c.compress(d) + c.flush()
        table += struct.pack("<64sIIII32s32s32s", p, kind, len(d) if d is not None else sizes[path.lower()], len(z), start + len(data), h, h10, alt)
        data += z
    return struct.pack("<8sII32s", b"RMPACK01", len(files), build, version.encode()) + table + data


def attach(exe: bytes, pack: bytes, build: int) -> bytes:
    assert exe[-24:-16] != b"RMPKEND1"
    return exe + pack + struct.pack("<8sQII", b"RMPKEND1", len(exe), len(pack), build)


def main():
    a = argparse.ArgumentParser(); a.add_argument("--official", type=Path, required=True); a.add_argument("--out", type=Path, required=True)
    a.add_argument("--version", default="0.9"); a.add_argument("--build", type=int); a = a.parse_args()
    build = a.build or int(subprocess.check_output(["git", "-C", str(ROOT), "rev-list", "--count", "HEAD"]))
    pack = build_pack(a.official, build, a.version)
    exe = attach((ROOT / "modules/launcher/build/Ringmaster.exe").read_bytes(), pack, build)
    a.out.parent.mkdir(parents=True, exist_ok=True); a.out.write_bytes(exe)
    print(f"built {a.out}: {len(exe) / 1e6:.1f} MB, build {build}, SHA-256 {hashlib.sha256(exe).hexdigest()}")


if __name__ == "__main__":
    main()
