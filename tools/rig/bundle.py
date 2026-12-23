#!/usr/bin/env python3
"""Carry the workspace files that may not go in the repository (game files, decompiled code) from one session to the next.
    bundle.py pack <folder>            write ringmaster_workspace_{1_code,2_game,3_levels,4_movies}.zip there
    bundle.py unpack <zip> [<zip>...]  put everything back where the rig expects it
Files that are the same are stored once; the list is in files.json inside each zip."""
import hashlib, json, os, sys, zipfile
H, K = "/home/claude", "/tmp/wp/drive_c/KPC"
PARTS = {"1_code": [f"{H}/bins", f"{H}/decomp"], "2_game": [K, f"{H}/rel/g10", f"{H}/rel/u113"], "3_levels": [f"{H}/levels"], "4_movies": [K, f"{H}/rel/g10"]}
SKIP = ("__pycache__", "/music_compare", ".log", "Aphex", "guard", "/profiles_old")
def files(roots):
    for r in roots:
        for d, ds, fs in os.walk(r):
            for x in ds + fs:
                p = os.path.join(d, x)
                if any(s in p for s in SKIP): continue
                if os.path.islink(p) or os.path.isfile(p): yield p
def pack(out):
    for name, roots in PARTS.items():
        idx, seen = {}, set(); z = zipfile.ZipFile(f"{out}/ringmaster_workspace_{name}.zip", "w", zipfile.ZIP_DEFLATED, compresslevel=9)
        for p in files(roots):
            if name in ("2_game", "4_movies") and p.lower().endswith(".smk") != (name == "4_movies"): continue
            if os.path.islink(p): idx[p] = "->" + os.readlink(p); continue
            b = open(p, "rb").read(); h = hashlib.sha256(b).hexdigest(); idx[p] = h
            if h not in seen: seen.add(h); z.writestr("data/" + h, b)
        z.writestr("files.json", json.dumps(idx, indent=0)); z.close(); print(name, len(idx), "files,", os.path.getsize(z.filename) >> 20, "MB")
def unpack(zips):
    for f in zips:
        z = zipfile.ZipFile(f); n = 0
        for p, h in json.loads(z.read("files.json")).items():
            p = os.path.normpath(p)
            if not p.startswith((H + "/", K + "/")): raise SystemExit("unexpected path " + p)
            os.makedirs(os.path.dirname(p), exist_ok=True); n += 1
            if h.startswith("->"):
                if not os.path.lexists(p): os.symlink(h[2:], p)
                continue
            b = z.read("data/" + h)
            if hashlib.sha256(b).hexdigest() != h: raise SystemExit("damaged: " + p)
            if os.path.lexists(p): os.remove(p)
            open(p, "wb").write(b)
        print(f, n, "files in place")
if len(sys.argv) < 3: sys.exit(__doc__)
pack(sys.argv[2]) if sys.argv[1] == "pack" else unpack(sys.argv[2:])
