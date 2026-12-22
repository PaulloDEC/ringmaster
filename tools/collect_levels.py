#!/usr/bin/env python3
"""Collects what Ringmaster's level survey needs from KISS Psycho Circus, without changing the game.

Reads psycho.rez and KPCPatch.rez (read-only) and writes kpc_levels_1.zip, _2.zip ... next to this script:
  the level files, the first 164 bytes of every texture (size, flags, command text; no pictures), and a list
  of all file names.

Use: put this file in the game folder (next to CLIENT.EXE) and double-click it, or run
     python collect_levels.py "D:\\Games\\KISS Psycho Circus"
Needs Python 3.6 or later, nothing else.

Archive layout from client.exe 1.13 (header 0x1d1d3d0, directories 0x1d1cd00).
"""
import json, mmap, os, struct, sys, traceback, zipfile

HEAD = 164                      # the part of a .dtx before its pixels
LIMIT = 90 * 1024 * 1024        # start another zip after about this much


def text(d, pos, end):
    e = d.find(b"\0", pos, end)
    if e < 0:
        raise ValueError("name without an end at %#x" % pos)
    return d[pos:e].decode("latin-1"), e + 1


def walk(d, pos, size, path, out, depth=0):
    end = pos + size
    if depth > 32 or pos < 0 or end > len(d):
        raise ValueError("folder %r outside the archive (%#x, %d bytes)" % (path, pos, size))
    while pos < end:
        kind, at, length, _time = struct.unpack_from("<4I", d, pos)
        pos += 16
        if kind == 1:                                       # a folder
            name, pos = text(d, pos, end)
            walk(d, at, length, path + name + "/", out, depth + 1)
        elif kind == 0:                                     # a file; its type is stored backwards
            _id, ext, keys = struct.unpack_from("<I4sI", d, pos)
            name, pos = text(d, pos + 12, end)
            _comment, pos = text(d, pos, end)
            pos += 4 * keys
            ext = ext.rstrip(b"\0")[::-1].decode("latin-1")
            if at + length > len(d):
                raise ValueError("file %r outside the archive" % (path + name))
            out.append((path + name + ("." + ext if ext else ""), at, length))
        else:
            raise ValueError("unknown entry %#x at %#x in %r" % (kind, pos - 16, path))


def files(d):
    if len(d) < 0xA8 or d[0] != 0x0D or d[0x7E] != 0x1A:
        raise ValueError("not a LithTech archive")
    version, at, size = struct.unpack_from("<3I", d, 0x7F)
    if version != 1:
        raise ValueError("archive version %d" % version)
    out = []
    walk(d, at, size, "", out)
    return out


class Zips:
    def __init__(self, folder):
        self.folder, self.names, self.z = folder, [], None

    def add(self, name, data):
        if self.z is None or (self.used and self.used + len(data) // 3 > LIMIT):
            self.close()
            p = os.path.join(self.folder, "kpc_levels_%d.zip" % (len(self.names) + 1))
            self.z, self.used = zipfile.ZipFile(p, "w", zipfile.ZIP_DEFLATED), 0
            self.names.append(p)
        self.z.writestr(name, data)
        self.used += self.z.getinfo(name).compress_size

    def close(self):
        if self.z:
            self.z.close()
        self.z = None


def find(folder, name):
    for n in os.listdir(folder):
        if n.lower() == name.lower():
            return os.path.join(folder, n)
    return None


def run(folder, outdir):
    report, zips, ok = [], Zips(outdir), 0

    def say(s):
        print(s)
        report.append(s)

    say("game folder: %s" % folder)
    for rez in ("psycho.rez", "KPCPatch.rez"):
        p = find(folder, rez)
        if not p:
            say("%s: not here" % rez)
            continue
        with open(p, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as d:
            try:
                got = files(d)
            except Exception as e:                          # keep enough to see what is different
                say("%s: could not be read (%s)" % (rez, e))
                zips.add(rez + ".head.bin", d[:4096])
                continue
            levels = [g for g in got if g[0].lower().endswith(".dat")]
            textures = [g for g in got if g[0].lower().endswith(".dtx")]
            say("%s: %d files, %d levels (%.0f MB), %d textures" % (rez, len(got), len(levels), sum(g[2] for g in levels) / 1048576.0, len(textures)))
            for name, at, size in levels:
                print("  " + name)
                zips.add(rez + "/" + name, d[at:at + size])
            zips.add(rez + ".files.json", json.dumps([[n, s] for n, _, s in got]))
            zips.add(rez + ".textures.json", json.dumps({n: d[at:at + min(s, HEAD)].hex() for n, at, s in textures}))
            ok += len(levels)
    loose = []
    for base, dirs, names in os.walk(folder):
        dirs[:] = [x for x in dirs if x.lower() != "save"]
        for n in names:
            if n.lower().endswith((".dat", ".dtx", ".rez")):
                loose.append(os.path.relpath(os.path.join(base, n), folder))
                if n.lower().endswith(".dat") and "world" in base.lower():
                    with open(os.path.join(base, n), "rb") as f:
                        zips.add("loose/" + loose[-1].replace("\\", "/"), f.read())
                    ok += 1
    say("loose level, texture and archive files: %d" % len(loose))
    zips.add("report.txt", "\n".join(report + loose))
    zips.close()
    print()
    if ok:
        print("Done: %d levels. Send these files:" % ok)
    else:
        print("No levels found. Please send this file anyway, it says why:")
    for n in zips.names:
        print("  %s (%.0f MB)" % (n, os.path.getsize(n) / 1048576.0))
    return 0 if ok else 1


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    folder = sys.argv[1] if len(sys.argv) > 1 else here
    if not os.path.isdir(folder) or not find(folder, "psycho.rez"):
        print("psycho.rez isn't in %s" % folder)
        folder = input("Path of the game folder: ").strip().strip('"')
        if not os.path.isdir(folder):
            print("That folder doesn't exist.")
            return 1
    return run(folder, here)


if __name__ == "__main__":
    code = 1
    try:
        code = main()
    except Exception:
        traceback.print_exc()
    if sys.stdin and sys.stdin.isatty():
        input("\nPress Enter to close.")
    sys.exit(code)
