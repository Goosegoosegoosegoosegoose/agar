"""Draws the plugin's window without an iPad, straight from core/window.c, to look at it before a build.
Usage: window.py OUT.png SCENE [WIDTH HEIGHT] [night] [SONG]. The scenes are listed in tools/window.c. Needs: pip install cairocffi"""
import glob, math, os, subprocess, sys, tempfile
import cairocffi as cairo
from PIL import ImageFont

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DAY = "F1E4C8 F8EEDB 2B2118 554030 7A2C14 8C3A1F 667330 17565B FDF7EA B0421C 23757A 8E170B".split()
NIGHT = "17110D 30231A F5EAD4 D2BE9C F4A67C C4623A 9DA85C 86CDCB 17110D E07A4C 5FB4B8 FFB04F".split()
SANS = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
FILES = [SANS, f"{root}/plugin/fonts/PatrickHand.ttf", f"{root}/plugin/fonts/PatrickHand.ttf", f"{root}/plugin/fonts/Cinzel.ttf"]
SHRINK = [.86, 1, 1, 1]  # DejaVu is wider than the iPad's letters

def picture(out, scene, wide=900, high=620, night=False, song=f"{root}/tests/song.txt", tool=None):
    if not tool:
        tool = os.path.join(tempfile.mkdtemp(), "window")
        subprocess.check_call(["cc", "-std=gnu11", "-O1", "-w", *glob.glob(f"{root}/core/*.c"), f"{root}/tools/window.c", "-lm", "-o", tool])
    small = wide < 700 and high < 700
    left, top, bottom = (9, 5 + 32 + 8, 20) if small else (14, 18 + 43.5 + 4, 9 + 26)
    lines = subprocess.run([tool, str(wide - 2 * left), str(high - top - bottom), scene], stdin=open(song, "rb"), capture_output=True, text=True, check=True).stdout.splitlines()
    theme = NIGHT if night else DAY
    def color(v):
        if not v: return None
        if not v & 255: h = theme[(v >> 8) - 1]; return [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)] + [1]
        return [(v >> 24 & 255) / 255, (v >> 16 & 255) / 255, (v >> 8 & 255) / 255, (v & 255) / 255]
    S = 2
    surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, wide * S, high * S)
    g = cairo.Context(surface); g.scale(S, S); g.set_source_rgba(*color((0 + 1) << 8)); g.paint()
    texts = []
    def paint(fill, edge, line):
        if color(fill): g.set_source_rgba(*color(fill)); g.fill_preserve()
        if line and color(edge): g.set_source_rgba(*color(edge)); g.set_line_width(line); g.stroke_preserve()
        g.new_path()
    def rounded(x, y, w, h, r):
        r = max(0, min(r, w / 2, h / 2)); g.new_path()
        for cx, cy, a in ((x + w - r, y + r, -90), (x + w - r, y + h - r, 0), (x + r, y + h - r, 90), (x + r, y + r, 180)): g.arc(cx, cy, r, math.radians(a), math.radians(a + 90))
        g.close_path()
    def words(x, y, w, h, t, font, size, ink, align=1, lines=1):
        size *= SHRINK[font]; f = ImageFont.truetype(FILES[font], 100)
        if font == 3: f.set_variation_by_axes([700])
        length = lambda s: f.getlength(s) * size / 100
        rows = [t]
        if lines == 1 and length(t) > w: size *= w / length(t)
        if lines == 0:
            rows, row = [], ""
            for word in t.split(" "):
                if row and length(row + " " + word) > w: rows.append(row); row = word
                else: row = (row + " " + word).strip()
            rows.append(row)
            if len(rows) * size * 1.12 > h + 2: print(scene, "too many lines:", t[:50])
        if size < 11.5 * (SHRINK[font]): print(scene, f"small text {size:.1f}: {t}")
        for i, s in enumerate(rows): texts.append((x + (w - length(s)) * align / 2, y + h / 2 + size * (.35 if font != 1 and font != 2 else .33) + (i - (len(rows) - 1) / 2) * size * 1.12, s, font, size, color(ink)))
    bounds = (0, 0, 0, 0)
    g.translate(left, top)
    data = [l.split("\t") for l in lines]
    ox = oy = 0
    for q in data:
        if q[0] == "title": title = q[1]
        if q[0] == "detail": detail = q[1]
        if q[0] == "answer": kind_, *card = map(int, q[1:])
        if q[0] == "room": ox, oy, rw, rh = map(float, q[2:6])
    for q in data:
        if q[0] == "ink":
            kind, font, align, lin = map(int, q[1:5]); x, y, w, h, r, line, a, b = map(float, q[5:13]); fill, edge, ink = map(int, q[13:16]); size = float(q[16])
            if kind in (0, 4): rounded(x + line / 2, y + line / 2, w - line, h - line, r if kind == 0 else 10); paint(fill, edge, line)
            if kind == 1: g.set_line_cap(cairo.LINE_CAP_ROUND); g.move_to(x, y); g.line_to(w, h); paint(0, edge, line)
            if kind == 2: g.new_path(); g.set_line_cap(cairo.LINE_CAP_ROUND); g.arc(x, y, w, a - math.pi / 2, b - math.pi / 2); paint(0, edge, line)
            if kind == 3:
                for i, p in enumerate(q[17].split(";")[:-1]): (g.line_to if i else g.move_to)(*map(float, p.split(",")))
                g.close_path(); paint(fill, edge, line)
            if len(q) > 18 and q[18]: words(x, y, w, h, q[18], font, size, ink, align, lin)
            for t in texts: draw(g, t)
            texts.clear()
        if q[0] == "mark":
            x, y, w, h, r, line = map(float, q[1:7]); fill, edge, ink = map(int, q[7:10])
            g.save(); g.rectangle(ox, oy, rw, rh); g.clip(); g.translate(ox, oy)
            rounded(x + line / 2, y + line / 2, w - line, h - line, r); paint(fill, edge, line)
            if q[11]: words(x, y, w, h, q[11], 0, float(q[10]), ink)
            for t in texts: draw(g, t)
            texts.clear(); g.restore()
    g.translate(-left, -top)
    tabs = [q for q in data if q[0] == "tab"]; each = 76 if small else 104; x = wide - left - 48 - len(tabs) * (each + 4)
    ox, far = left + (0 if small else 58), x - 8
    if kind_:  # an answer: AgarWords in plugin/AgarControls.m
        lit, high, ty = kind_ in (1, 4), 32 if small else 43.5, top - (40 if small else 47.5)
        rounded(ox + 1, ty + 1, far - ox - 2, high - 2, 9); paint(card[0] if lit else 2 << 8, card[1] if lit else (12 if kind_ == 3 else 6) << 8, 3 if kind_ == 3 else 2)
        v = [card[0] >> k & 255 for k in (24, 16, 8)]; ink = (0x000000FF if v[0] * .3 + v[1] * .59 + v[2] * .11 > 120 else 0xFFFFFFFF) if lit else 3 << 8
        cx, cy, r = ox + (16 if small else 22), ty + high / 2, 9 if small else 11
        g.set_source_rgba(*color(12 << 8 if kind_ == 3 else ink)); g.set_line_width(r * (.24 if kind_ == 4 else .32)); g.set_line_cap(cairo.LINE_CAP_ROUND)
        for a in {1: ((-1, 0, 1, 0), (.35, -.65, 1, 0), (.35, .65, 1, 0)), 2: ((-.8, -.4, .8, -.4), (-.8, .4, .8, .4)), 3: ((-.7, -.7, .7, .7), (-.7, .7, .7, -.7)), 4: ((0, -.55, 0, 0), (0, 0, .4, .25))}[kind_]:
            g.move_to(cx + a[0] * r, cy + a[1] * r); g.line_to(cx + a[2] * r, cy + a[3] * r); g.stroke()
        if kind_ == 4: g.new_path(); g.arc(cx, cy, r, 0, 7); g.stroke()
        two = not small and detail
        words(ox + (32 if small else 42), ty + (3 if two else 0), far - ox - (40 if small else 50), high * (.46 if two else 1), title.replace("\u2192", "->"), 2, 21 if small else 22, ink, 0)
        if two: words(ox + 42, ty + high * .5, far - ox - 50, high * .42, detail, 1, 16, ink, 0)
    else:
        words(ox, top - 40, x - left - 66, 20, title, 2, 22, (4 + 1) << 8, 0)
        if not small: words(left + 58, top - 19, x - left - 66, 16, detail, 1, 16, 3 << 8, 0)
    for q in tabs:
        rounded(x, top - 41, each, 34, 9); paint((8 if q[1] == "1" else 2) << 8, 3 << 8, 2); words(x + 6, top - 41, each - 12, 34, q[2], 3, 14, (9 if q[1] == "1" else 3) << 8); x += each + 4
    for t in texts: draw(g, t)
    surface.write_to_png(out)

FACES = {}
def draw(g, t):
    x, y, s, font, size, ink = t
    from PIL import Image, ImageDraw
    f = FACES.setdefault((font, round(size * 2)), ImageFont.truetype(FILES[font], max(1, round(size * 2))))
    if font == 3: f.set_variation_by_axes([700])
    bold = 1 if font == 2 else 0
    w, h = int(f.getlength(s)) + 12, int(size * 4)
    im = Image.new("L", (w, h)); ImageDraw.Draw(im).text((4, size * 2.6), s, font=f, fill=255, anchor="ls", stroke_width=0)
    if bold: ImageDraw.Draw(im).text((4.7, size * 2.6), s, font=f, fill=255, anchor="ls")
    raw = bytearray(im.tobytes()); stride = cairo.ImageSurface.format_stride_for_width(cairo.FORMAT_A8, w); data = bytearray(stride * h)
    for r in range(h): data[r * stride:r * stride + w] = raw[r * w:(r + 1) * w]
    mask = cairo.ImageSurface(cairo.FORMAT_A8, w, h, data, stride)
    g.save(); g.translate(x - 2, y - size * 1.3); g.scale(.5, .5); g.set_source_rgba(*ink); g.mask_surface(mask, 0, 0); g.restore()

if __name__ == "__main__":
    a = sys.argv[1:]; night = "night" in a; a = [v for v in a if v != "night"]
    picture(a[0], a[1], *(map(int, a[2:4]) if len(a) > 3 else (900, 620)), night, *a[4:5])
