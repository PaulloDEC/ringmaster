#!/usr/bin/env python3
"""Copies the crosshair pictures out of KISS Psycho Circus, without changing the game.

Reads psycho.rez and KPCPatch.rez (read-only) and writes kpc_crosshairs.zip next to this script: every file whose
name has "crosshair" in it, and a list of them.

Use: put this file in the game folder (next to CLIENT.EXE) and double-click it, or run
     python collect_crosshairs.py "D:\\Games\\KISS Psycho Circus"
Needs Python 3.6 or later, nothing else.
"""
import mmap, os, struct, sys, traceback, zipfile

WANT = "crosshair"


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


def find(folder, name):
    for n in os.listdir(folder):
        if n.lower() == name.lower():
            return os.path.join(folder, n)
    return None


def run(folder, outdir):
    n, target = 0, os.path.join(outdir, "kpc_crosshairs.zip")
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as z:
        lines = []
        for rez in ("psycho.rez", "KPCPatch.rez"):
            p = find(folder, rez)
            if not p:
                lines.append("%s: not found" % rez); print(lines[-1]); continue
            with open(p, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as d:
                hits = [x for x in files(d) if WANT in x[0].lower()]
                lines.append("%s: %d" % (rez, len(hits))); print(lines[-1])
                for name, at, length in hits:
                    z.writestr(rez + "/" + name, d[at:at + length]); lines.append("  %s  %d bytes" % (name, length)); print(lines[-1]); n += 1
        z.writestr("list.txt", "\n".join(lines))
    print("\n%d files copied to %s" % (n, target))


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    try:
        run(sys.argv[1] if len(sys.argv) > 1 else here, here)
    except Exception:
        traceback.print_exc()
    if len(sys.argv) < 2:
        input("\nPress Enter to close.")
