"""Music symbols as shapes for core/window.c. Makes core/glyphs.h from the outlines of an open music font.
Usage: glyphs.py bravura_glyphs.ts > core/glyphs.h     The file is in the npm package vexflow 4, src/fonts/."""
import re, sys
SPACE = 360.0      # of the outlines: from one line of the staff to the next
UNIT = 100         # ours
NAMES = ["gClef", "fClef", "cClef", "noteheadBlack", "noteheadHalf", "noteheadWhole", "accidentalSharp", "accidentalFlat", "accidentalNatural",
         "flag8thUp", "flag16thUp", "restQuarter", "rest8th", "rest16th", "restHalf", "timeSig3", "timeSig4", "timeSig5", "timeSig7", "timeSig8"]

def contours(o):
    t = o.split(); i = 0; out = []; at = (0, 0)
    while i < len(t):
        c = t[i]; i += 1
        if c == "z": continue
        n = {"m": 2, "l": 2, "q": 4, "b": 6}[c]; v = [float(x) for x in t[i:i + n]]; i += n
        to = (v[0], v[1])
        if c == "m": out.append([to])
        elif c == "l": out[-1].append(to)
        else:
            p = [at, (v[2], v[3]), (v[4], v[5]), to] if c == "b" else [at, (at[0] + 2 / 3 * (v[2] - at[0]), at[1] + 2 / 3 * (v[3] - at[1])), (to[0] + 2 / 3 * (v[2] - to[0]), to[1] + 2 / 3 * (v[3] - to[1])), to]
            for k in range(1, 9):
                s = k / 8; w = ((1 - s) ** 3, 3 * s * (1 - s) ** 2, 3 * s * s * (1 - s), s ** 3)
                out[-1].append(tuple(sum(w[j] * p[j][d] for j in range(4)) for d in (0, 1)))
        at = to
    return out

def simple(p, far):  # leaves out the points that hardly matter
    if len(p) < 3: return p
    (ax, ay), (bx, by) = p[0], p[-1]; long = ((bx - ax) ** 2 + (by - ay) ** 2) ** .5 or 1e-9; worst = 0; at = 0
    for i in range(1, len(p) - 1):
        d = abs((bx - ax) * (ay - p[i][1]) - (ax - p[i][0]) * (by - ay)) / long if long > 1e-6 else ((p[i][0] - ax) ** 2 + (p[i][1] - ay) ** 2) ** .5
        if d > worst: worst, at = d, i
    return simple(p[:at + 1], far)[:-1] + simple(p[at:], far) if worst > far else [p[0], p[-1]]

def shape(o):
    all = []
    for c in contours(o):
        half = max(range(len(c)), key=lambda i: (c[i][0] - c[0][0]) ** 2 + (c[i][1] - c[0][1]) ** 2)
        c = simple(c[:half + 1], 5)[:-1] + simple(c[half:], 5)
        if c[0] != c[-1]: c.append(c[0])
        all.append(c)
    one = all[0]
    for hole in all[1:]:  # one line goes there and back, so that a single outline has them all
        i, j = min(((i, j) for i in range(len(one)) for j in range(len(hole) - 1)), key=lambda q: (one[q[0]][0] - hole[q[1]][0]) ** 2 + (one[q[0]][1] - hole[q[1]][1]) ** 2)
        ring = hole[j:-1] + hole[:j + 1]
        one = one[:i + 1] + ring + one[i:]
    return [(round(x / SPACE * UNIT), round(-y / SPACE * UNIT)) for x, y in one[:-1]]

text = open(sys.argv[1]).read()
print("""// Music symbols, made by tools/glyphs.py. 100 is the distance between two lines of a staff, y goes down, and 0 is the line
// a symbol belongs to.
// The outlines come from the font Bravura, Copyright (c) 2019, Steinberg Media Technologies GmbH (http://www.steinberg.net/),
// with Reserved Font Name "Bravura". This file is under the SIL Open Font License, Version 1.1: core/glyphs-OFL.txt""")
print("enum { %s, GLYPHS };" % ", ".join("G_" + re.sub(r"(?<!^)(?=[A-Z])", "_", n).upper() for n in NAMES))
rows, first, points, index = [], 0, [], []
for n in NAMES:
    p = shape(re.search(r"\b%s: \{.*?o: '(.*?)'" % n, text, re.S).group(1))
    index.append((first, len(p), max(x for x, _ in p))); points += p; first += len(p)
print("static const struct { short first, count, wide; } GLYPH[GLYPHS] = {%s};" % ", ".join("{%d, %d, %d}" % q for q in index))
print("static const short GLYPH_POINT[%d][2] = {" % len(points))
for i in range(0, len(points), 20): print("    " + ", ".join("{%d, %d}" % q for q in points[i:i + 20]) + ",")
print("};")
print(len(points), index, file=sys.stderr)
