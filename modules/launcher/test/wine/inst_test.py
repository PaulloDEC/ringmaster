#!/usr/bin/env python3
"""The installer (install.c) on real game files, under Wine: every kind of folder, a failure at every step, undo.
    inst_test.py <US 1.0 folder, psycho.rez may be absent> <1.13 files, folder or zip> <work folder>
Needs mingw-w64, wine and the environment for it (WINEPREFIX, DISPLAY). A stand-in takes psycho.rez's place."""
import hashlib, os, shutil, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[3]
sys.path.insert(0, str(ROOT / "tools")); import make_release as mr
G10, UPD, W = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]); W.mkdir(parents=True, exist_ok=True)
REZ = b"stand-in for psycho.rez" * 1000; fails = 0; RM = HERE.parents[2]
have = mr.official_files(UPD); import json
upd = json.load(open(ROOT / "patcher/manifests/us_1.0_to_1.13.json")); ALL = [e for e in upd["added"] + upd["modified"] if e["path"].lower() not in mr.EXCLUDE]
subprocess.check_call(["i686-w64-mingw32-gcc", "-O2", "-static-libgcc", "-o", str(W / "t0.exe"), str(HERE / "inst_test.c"), str(HERE.parents[1] / "install.c"), str(HERE.parents[1] / "unpack.c"), "-ladvapi32"])
pack = mr.build_pack(UPD, 77, "test", hashlib.sha256(REZ).digest()); (W / "Ringmaster.exe").write_bytes(mr.attach((W / "t0.exe").read_bytes(), pack, 77)); EXE = (W / "Ringmaster.exe").read_bytes()

CROSS = [p.replace("/", "\\").lower() for p, k, _ in mr.OURS if p.startswith("interface/")]
def check(ok, what):
    global fails; print(("PASS  " if ok else "FAIL  ") + what); fails += not ok
def win(p): return "Z:" + str(p).replace("/", "\\")
def run(cmd, d, *a):
    r = subprocess.run(["wine", str(W / "Ringmaster.exe"), cmd, win(d), *map(str, a)], capture_output=True, text=True, timeout=120).stdout.strip(); return r
def tree(d, skip=("Ringmaster backups",)):
    return {str(p.relative_to(d)).lower(): hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(d).rglob("*") if p.is_file() and not str(p.relative_to(d)).startswith(skip)}
def put(d, rel, data):
    """write under the name that is there already, whatever its case (Windows would)"""
    cur = Path(d)
    for part in rel.split("/"):
        cur.mkdir(exist_ok=True); m = [p for p in cur.iterdir() if p.name.lower() == part.lower()]; cur = m[0] if m else cur / part
    if cur.exists(): os.chmod(cur, 0o644)
    cur.write_bytes(data)
def game10(name, saves=True):
    d = W / name; shutil.rmtree(d, ignore_errors=True); shutil.copytree(G10, d, ignore=lambda a, n: [x for x in n if x.lower() in ("music", "movies")] if Path(a) == G10 else [])
    for sub in ("Music", "Movies"): os.symlink(G10 / sub, d / sub)
    (d / "PSYCHO.REZ").write_bytes(REZ)
    if saves: (d / "autoexec.cfg").write_text('"ScreenWidth" "640"\r\n'); (d / "save/Player/1").mkdir(parents=True); (d / "save/Player/1/a.sav").write_text("old save"); (d / "profiles").mkdir(); (d / "profiles/Player.cfg").write_text("p")
    return d
def upgrade(d, only=None):
    for e in ALL:
        if only is None or only(e["path"]): put(d, e["path"], have[e["sha256"]])
def good(d, own_ini=False):
    t = tree(d); bad = []
    for e in ALL:
        want = {"client.exe": mr.CLIENT_FIXED, "d3d.ren": hashlib.sha256((RM / "renderer/build/d3d.ren").read_bytes()).hexdigest()}.get(e["path"].lower(), e["sha256"])
        if t.get(e["path"].lower()) != want: bad.append(e["path"])
    for f, p in (("dinput.dll", "dinput/build/dinput.dll"), ("ringmaster_ren.ini", "renderer/ringmaster_ren.ini"), ("dinput_proxy.ini", "dinput/build/dinput_proxy.ini")):
        if own_ini and f.endswith("ini"): continue
        if t.get(f) != hashlib.sha256((RM / p).read_bytes()).hexdigest(): bad.append(f)
    if t.get("ringmaster.exe") != hashlib.sha256(EXE).hexdigest(): bad.append("Ringmaster.exe")
    return bad

# ---- US 1.0
d = game10("g10"); before = tree(d); r = run("scan", d); print("   " + r.split("\n")[0]); check("state 10 " in r and "media 0" in r and "undo 0" in r, "a US 1.0 install is recognised")
os.chmod(d / "client.exe", 0o444)
r = run("apply", d); check(r.startswith("apply 1") and not good(d), "updated to 1.13 with Ringmaster, one file read-only " + str(good(d)) + r[7:]); check(not (d / "Ringmaster temp").exists(), "nothing temporary left")
r = run("scan", d); check("state READY steps 0" in r and "build 77" in r and "undo 1" in r, "then there is nothing more to do: " + r.split("\n")[0])
check(tree(d)["autoexec.cfg"] == before["autoexec.cfg"] and tree(d)["save/player/1/a.sav"] == before["save/player/1/a.sav"], "settings and saved games untouched")
check((d / "interface/crosshairs/Dot/neutral.pcx").exists(), "the crosshairs are there")
shutil.rmtree(d / "interface/crosshairs/Dot"); (d / "ringmaster.ini").write_text("[Setup]\nBuild=77\n"); check("state READY steps 0" in run("scan", d), "a crosshair thrown out isn't asked for again")
(d / "ringmaster.ini").write_text("[Setup]\nBuild=76\n"); check("steps 7 " in run("scan", d), "but a newer build brings it"); (d / "ringmaster.ini").unlink(); run("apply", d)
bk = d / "Ringmaster backups/Before Ringmaster/Settings and saves"; check((bk / "save/Player/1/a.sav").exists() and (bk / "profiles/Player.cfg").exists() and (bk / "autoexec.cfg").exists(), "and backed up")
(d / "save/Player/1/b.sav").write_text("new save"); (d / "autoexec.cfg").write_text("changed"); (d / "ringmaster_ren.log").write_text("x")
r = run("undo", d); t = tree(d); t.pop("ringmaster.exe", None); b2 = dict(before); b2["save/player/1/b.sav"] = hashlib.sha256(b"new save").hexdigest(); check(r.startswith("undo 1") and t == b2, "undone: every file as before, new saved game kept " + str([k for k in set(t) | set(b2) if t.get(k) != b2.get(k)]))
n = game10("neverrun", False); run("apply", n); (n / "autoexec.cfg").write_text("made by setup"); run("undo", n); check(not (n / "autoexec.cfg").exists(), "a game that had never run: no autoexec.cfg afterwards either")
check("undo 0 There" in run("undo", d), "nothing to undo twice"); r = run("apply", d); check(r.startswith("apply 1") and not good(d), "and it can be installed again")

# ---- a failure at every step
d = game10("fail"); before = tree(d); n = int(run("scan", d).split("steps ")[1].split()[0]); wrong = []
for i in range(1, n + 1):
    r = run("apply", d, i)
    if not r.startswith("apply 0") or "put back" not in r or tree(d) != before: wrong.append(i)
check(not wrong and n > 20, f"a failure at any of the {n} steps leaves every file as it was {wrong}"); r = run("apply", d); check(r.startswith("apply 1") and not good(d), "then it works")
r = run("undo", d); t = tree(d); t.pop("ringmaster.exe"); check(t == before, "and undo still knows the true originals")

# ---- stopped in the middle (power cut): a few files new, one gone, the temporary folder left
d = game10("cut"); before = tree(d); run("apply", d); shutil.copy(G10 / "cshell.dll", d / "cshell.dll"); (d / "client.exe").unlink(); (d / "Ringmaster temp/old").mkdir(parents=True); (d / "Ringmaster temp/old/client.exe").write_text("x")
r = run("scan", d); print("   " + r.split("\n")[0]); r = run("apply", d); check(r.startswith("apply 1") and not good(d) and not (d / "Ringmaster temp").exists(), "a stopped update is finished the next time"); run("undo", d); t = tree(d); t.pop("ringmaster.exe"); check(t == before, "and can be undone")

# ---- 1.13, plain; then with a changed default.cfg and another launcher
d = game10("g113"); upgrade(d); before = tree(d); r = run("scan", d); check("state 113 " in r and "rm 0" in r, "a 1.13 install: " + r.split("\n")[0]); check(sorted(x.split(" ")[1].lower() for x in r.split("\n")[1:]) == sorted(["client.exe", "d3d.ren", "dinput.dll", "dinput_proxy.ini", "ringmaster.exe", "ringmaster_licences.txt", "ringmaster_ren.ini"] + CROSS), "only Ringmaster's files and the timing fix"); 
put(d, "default.cfg", b"mine"); put(d, "psycho.exe", b"fan patch"); r = run("apply", d); check((d / "default.cfg").read_bytes() == b"mine" and [x for x in good(d)] == ["default.cfg", "psycho.exe"], "own default.cfg and launcher kept on 1.13")

# ---- 1.1 or changed programs: unknown files, right data; fan patches beside them
d = game10("mixed"); put(d, "client.exe", b"1.1 perhaps"); put(d, "cshell.dll", have[[e for e in ALL if e["path"] == "cshell.dll"][0]["sha256"]]); (d / "ddraw.dll").write_text("dxwrapper"); (d / "PsychoFixer.asi").write_text("x"); (d / "dinput.dll").write_text("someone's"); before = tree(d)
r = run("scan", d); check("state MIXED" in r and "unknown 1" in r and "list client.exe" in r and "move ddraw.dll" in r and "move PsychoFixer.asi" in r, "in between, with fan patches: " + r.split("\n")[0]); r = run("apply", d); check(r.startswith("apply 1") and not good(d) and not (d / "ddraw.dll").exists() and not (d / "PsychoFixer.asi").exists(), "updated, fan patches set aside")
run("undo", d); t = tree(d); t.pop("ringmaster.exe"); check(t == before, "undone: they are back too")

# ---- an older Ringmaster, with the player's settings
d = game10("old"); upgrade(d); (d / "d3d.ren").write_bytes(b"MZ Ringmaster renderer test 50"); (d / "dinput.dll").write_text("old proxy"); (d / "ringmaster_ren.ini").write_text("[Display]\nHudSize=120\n"); (d / "Ringmaster.exe").write_text("old launcher")
r = run("scan", d); check("state 113 " in r and "rm 1" in r, "an older Ringmaster: " + r.split("\n")[0]); r = run("apply", d); check(r.startswith("apply 1") and "HudSize=120" in (d / "ringmaster_ren.ini").read_text() and not good(d, True), "updated, settings kept " + str(good(d, True)))

# ---- what must be refused
d = game10("foreign"); (d / "PSYCHO.REZ").write_bytes(b"German"); before = tree(d); check("state FOREIGN steps 0" in run("scan", d), "another region's data refused")
(d / "PSYCHO.REZ").unlink(); check("state NODATA steps 0" in run("scan", d), "no main data (minimal install)"); d = game10("broken"); (d / "smackw32.dll").unlink(); r = run("scan", d); check("state BROKEN steps 0" in r and "list smackw32.dll" in r, "a missing file the update lacks")
d = game10("nomovies"); (d / "Movies").unlink(); r = run("scan", d); check("state 10 " in r and "media 6" in r, "no movies: can go on, and says so"); (W / "empty").mkdir(exist_ok=True); check("state NONE" in run("scan", W / "empty"), "an empty folder")
d = game10("held"); before = tree(d); r = run("hold", d); check(r.startswith("hold 0") and "object.lto is in use" in r and tree(d) == before, "game running: nothing changed")

# ---- the download put in the game's own folder and started there
def run_in(name, cmd, d): return subprocess.run(["wine", str(d / name), cmd, win(d)], capture_output=True, text=True, timeout=120).stdout.strip()
d = game10("inplace"); (d / "Ringmaster.exe").write_bytes(EXE); n0 = os.stat(d / "Ringmaster.exe").st_ino
r = run_in("Ringmaster.exe", "apply", d); check(r.startswith("apply 1") and not good(d) and os.stat(d / "Ringmaster.exe").st_ino == n0, "started from the game folder: installed, and it is itself the launcher (same file, not a copy)")
check([p.name for p in d.glob("*.exe") if "ringmaster" in p.name.lower()] == ["Ringmaster.exe"] and not list((d / "Ringmaster backups").rglob("Ringmaster*.exe")) and "READY steps 0" in run_in("Ringmaster.exe", "scan", d), "one Ringmaster.exe, none in the backup, nothing left to do")
d = game10("inplace1"); (d / "Ringmaster (1).exe").write_bytes(EXE)
r = run_in("Ringmaster (1).exe", "apply", d); check(r.startswith("apply 1") and not good(d) and (d / "Ringmaster (1).exe").exists(), "under another name: a Ringmaster.exe is made beside it, the download stays")

# ---- a damaged download
bad = bytearray(EXE); bad[len(EXE) - 3_000_000] ^= 1; (W / "Ringmaster.exe").write_bytes(bad); d = game10("damaged"); before = tree(d); r = run("apply", d); check(r.startswith("apply 0") and "damaged" in r and tree(d) == before, "a damaged download changes nothing"); (W / "Ringmaster.exe").write_bytes(EXE)

# ---- Windows' hidden copies
d = Path(os.environ["WINEPREFIX"]) / "drive_c/Old Games/Psycho"; shutil.rmtree(d.parent, ignore_errors=True); d.mkdir(parents=True); (d / "autoexec.cfg").write_text("old"); os.utime(d / "autoexec.cfg", (1e9, 1e9))
la = subprocess.run(["wine", "cmd", "/c", "echo %LOCALAPPDATA%"], capture_output=True, text=True).stdout.strip(); v = Path(os.environ["WINEPREFIX"]) / "drive_c" / la[3:].replace("\\", "/") / "VirtualStore/Old Games/Psycho"; shutil.rmtree(v.parents[1], ignore_errors=True); (v / "save/x").mkdir(parents=True); (v / "save/x/1.sav").write_text("s"); (v / "autoexec.cfg").write_text("newer"); (v / "client.exe").write_text("no")
r = subprocess.run(["wine", str(W / "Ringmaster.exe"), "vs", r"C:\Old Games\Psycho"], capture_output=True, text=True).stdout.strip(); check(r.startswith("vs 2") and (d / "autoexec.cfg").read_text() == "newer" and (d / "save/x/1.sav").exists() and not (d / "client.exe").exists() and not v.exists(), "settings and saves Windows hid elsewhere come back, programs don't")
print("all passed" if not fails else f"{fails} FAILED"); sys.exit(fails != 0)
