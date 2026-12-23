#!/usr/bin/env python3
"""Draws Ringmaster's own crosshairs into modules/crosshairs/<name>/*.pcx, or a sheet to look at: make_crosshairs.py [sheet.png]
The original's conventions (docs/findings.md, "Crosshairs"): 16 x 16, magenta = see-through, light grey, red for enemies, green for
clues; near = partly coloured, locked = all of it. Ours have a dark edge, to be seen on light walls. Needs Pillow."""
import math, sys
from pathlib import Path
from PIL import Image

OUT = Path(__file__).resolve().parent.parent / "modules" / "crosshairs"
N, KEY, EDGE, GREY, RED, GREEN = 16, (255, 0, 255), (16, 16, 16), (223, 223, 223), (223, 0, 41), (0, 190, 110)


def ring(x, y, r): return abs(math.hypot(x, y) - r) < 0.5
# each shape: (x, y from the centre, in half pixels' grid -7.5 .. 7.5) -> 0 nothing, 1 always there, 2 the part that is coloured first
def dot(x, y): return 2 if max(abs(x), abs(y)) < 1 else 0
def cross(x, y): m = max(abs(x), abs(y)); return (2 if m < 5 else 1) if min(abs(x), abs(y)) < 1 and 3 < m < 7 else 0
def thin(x, y): return (2 if max(abs(x), abs(y)) < 5 else 1) if (abs(x) < 1 and 3 < y < 7) or (abs(y) < 1 and 3 < abs(x) < 7) else 0      # no arm above: a "T"
def circle(x, y): return (2 if min(abs(x), abs(y)) > 2.5 else 1) if ring(x, y, 5.5) else 0
def corners(x, y): a, b = abs(x), abs(y); return (2 if a > 5 and b > 5 else 1) if max(a, b) < 6 and max(a, b) > 5 and min(a, b) > 2 else 0
def chevron(x, y): d = y - abs(x); return (2 if abs(x) < 2 else 1) if y > 0 and 0 <= d < 2 and abs(x) < 6 and y < 7 else 0
SHAPES = {"Dot": dot, "Cross": cross, "T-shape": thin, "Circle": circle, "Corners": corners, "Chevron": chevron}


def triangle():
    """The picture that the game's triangle set lacks (its neutral.pcx is the default's cross): the same outline and
    circle as its other four, in the originals' grey and without our dark edge."""
    im = Image.new("RGB", (N, N), KEY); p = im.load(); g = (191, 191, 191)
    for y in range(13):                                    # two sides, one step out every second line, and the base
        d = (y + 1) // 2
        p[7 - d, y] = p[7 + d, y] = g
    for x in range(15): p[x, 13] = g
    p[7, 1] = g
    for y, xs in {6: (6, 7, 8), 7: (5, 9), 8: (4, 10), 9: (4, 10), 10: (4, 10), 11: (5, 9), 12: (6, 7, 8)}.items():
        for x in xs: p[x, y] = g
    return im


def picture(shape, first, rest):
    im = Image.new("RGB", (N, N), KEY); p = im.load(); on = {}
    for j in range(N):
        for i in range(N):
            k = shape(i - 7.5, j - 7.5)
            if k: on[i, j] = first if k == 2 else rest
    for (i, j) in on:
        for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if (i + a, j + b) not in on and 0 <= i + a < N and 0 <= j + b < N: p[i + a, j + b] = EDGE
    for q, c in on.items(): p[q] = c
    return im


def centre(colour):          # the second piece: a small dot, which auto-aim moves onto the target
    return picture(dot, colour, colour)


def pcx(im, path):           # 8 bits, one plane, palette at the end, as the game's own
    im.convert("P", palette=Image.Palette.ADAPTIVE, colors=8).save(path)
    assert set(Image.open(path).convert("RGB").getcolors()) == set(im.getcolors()), path


def make():
    sets = {}
    for name, f in SHAPES.items():
        sets[name] = {"neutral": picture(f, GREY, GREY), "target_near": picture(f, RED, GREY), "target_locked": picture(f, RED, RED),
                      "clue_near": picture(f, GREEN, GREY), "clue_locked": picture(f, GREEN, GREEN),
                      "target_near_center": centre(RED), "target_locked_center": centre(RED)}
    return sets


if __name__ == "__main__":
    sets = make()
    if len(sys.argv) > 1:
        S = 6; o = Image.new("RGB", (5 * (N * S + 8), len(sets) * (N * S + 8)))
        for r, (n, s) in enumerate(sets.items()):
            for c, k in enumerate(("neutral", "target_near", "target_locked", "clue_near", "clue_locked")):
                im = s[k].copy(); px = im.load(); two = s.get(k + "_center")
                for j in range(N):
                    for i in range(N):
                        if two and two.getpixel((i, j)) != KEY: px[i, j] = two.getpixel((i, j))
                        if px[i, j] == KEY: px[i, j] = (60 + 9 * i, 70 + 9 * i, 80 + 9 * i)
                o.paste(im.resize((N * S, N * S), 0), (c * (N * S + 8), r * (N * S + 8)))
        o.save(sys.argv[1])
    else:
        for n, s in sets.items():
            (OUT / n).mkdir(parents=True, exist_ok=True)
            for k, im in s.items(): pcx(im, OUT / n / (k + ".pcx"))
        pcx(Image.new("RGB", (N, N), KEY), OUT / "blank.pcx")
        pcx(triangle(), OUT / "triangle_neutral.pcx")
        print(len(sets), "sets written to", OUT)
