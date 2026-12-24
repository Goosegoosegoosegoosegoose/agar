"""Draws the pages of the grid as pictures for the manual, straight from the core. Usage: pictures.py FOLDER"""
import ctypes as C, glob, os, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
library = os.path.join(tempfile.mkdtemp(), "agar.so")
subprocess.check_call(["cc", "-std=gnu11", "-O1", "-w", "-fPIC", "-shared", *glob.glob(f"{root}/core/*.c"), f"{root}/tests/shim.c", "-lm", "-o", library])
L = C.CDLL(library)
L.shim_new.restype = C.c_void_p
L.shim_title.restype = L.shim_detail.restype = C.c_char_p
class Cell(C.Structure): _fields_ = [("color", C.c_uint8), ("calm", C.c_uint8), ("label", C.c_char * 16), ("under", C.c_char * 5)]
VAL, PAR, TRK, CTL, SOUND = 64, 80, 96, 112, 103
STEPS, PULSES, DIVISION, CYCLES, REPEATS, TIME, VOICING, RANGE, VELOCITY, SUSTAIN, RANDOM, TIMING, PITCH, SCALE, CHANNEL = range(15)
S, LEFT, TOP, GAP = 64, 172, 70, 12  # a key, the space for row names, the space for the two lines of text
BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
def font(size, path=BOLD): return ImageFont.truetype(path, size)

class Agar:
    def __init__(self, song=f"{root}/tests/song.txt", play=1.1):
        self.core, self.beat, self.playing = C.c_void_p(L.shim_new()), C.c_double(0), play > 0
        text = open(song, "rb").read()
        assert L.shim_load(self.core, text, len(text))
        self.run(play or .1)
    def run(self, seconds): L.shim_render(self.core, C.c_double(seconds), C.byref(self.beat), int(self.playing)); return self
    def key(self, key, down): L.shim_key(self.core, key, down); return self.run(.02)
    def tap(self, *keys):
        for k in keys: self.key(k, 1).key(k, 0)
        return self
    def hold(self, key): return self.key(key, 1).run(.4).key(key, 0)
    def do(self, command, value): L.shim_do(self.core, command, value); return self.run(.02)
    def host(self, plays, pads): L.shim_host(self.core, plays, pads); return self.run(.1)
    def say(self, title, detail): self.words = title, detail; return self
    def picture(self, rows=(), words=True):
        cells = (Cell * 128)()
        upper = L.shim_cells(self.core, cells)
        rows = ["" if name == "Values" and not any(k.color for k in cells[64:80]) else name for name in rows]
        left, top = LEFT if any(rows) else 14, TOP if words else 14
        image = Image.new("RGB", (left + 16 * S + 14, top + 8 * S + GAP + 14), (28, 33, 33))
        d = ImageDraw.Draw(image)
        if words:
            title, detail = getattr(self, "words", (L.shim_title().decode(), L.shim_detail().decode()))
            d.text((left + 4, 10), title, font=font(24), fill="white")
            d.text((left + 4, 42), detail, font=font(16, BOLD.replace("-Bold", "")), fill=(200, 200, 200))
        def middle(text, x, y, width, size, ink):
            f = font(size)
            while d.textlength(text, font=f) > width and size > 8: size -= 1; f = font(size)
            d.text((x, y), text, font=f, fill=ink, anchor="mm")
        for k, cell in enumerate(cells):
            rgb = (C.c_uint8 * 3)()
            L.agar_color_rgb(C.c_uint8(cell.color), rgb)
            c = [.12 + (v / 210) ** .6 * .88 for v in rgb]
            ink = (0, 0, 0) if c[0] * .3 + c[1] * .59 + c[2] * .11 > .47 else (242, 242, 242) if cell.color else (140, 146, 146)
            x, y = left + k % 16 * S, top + k // 16 * S + (GAP if k // 16 >= upper else 0)
            d.rounded_rectangle((x + 2, y + 2, x + S - 3, y + S - 3), 8, fill=tuple(int(255 * min(v, 1)) for v in c))
            label, under = cell.label.decode(), cell.under.decode()
            if label: middle(label, x + S / 2, y + S / 2 - (10 if under else 0), S - 10, 18, ink)
            if under: middle(under, x + S / 2, y + S / 2 + 13, S - 10, 17, ink)
        for r, name in enumerate(rows):
            if not name: continue
            y = top + r * S + S / 2 + (GAP if r >= upper else 0)
            for i, line in enumerate(name.split("\n")): d.text((left - 12, y + (i - (name.count("\n")) / 2) * 20), line, font=font(16), fill=(235, 235, 235), anchor="rm")
        return image

BELOW = ["Values", "Parameters", "Tracks, mutes", "Controls"]
def page(par, *rows, before=()):
    a = Agar()
    for k in before: a.tap(k)
    return a.tap(PAR + par).picture([*rows, *[""] * (4 - len(rows)), *BELOW])

def scale_page(layout, *extra):
    a = Agar(play=0).tap(TRK, CTL + 12)
    a.do(3, 1).do(2, 2).do(0, layout)  # D major
    for k in extra: a.tap(k)
    return a

def biblion():
    a = Agar(play=0).tap(TRK + 1).tap(CTL + 11)
    for k in (80, 67, 54, 41): a.tap(k)
    a.key(41, 1).tap(45).key(41, 0)
    return a.say("Biblion, track 2", "Tap to draw a note. Hold a note to change it").picture(["", "", "Notes", "", "", "", "Tracks, mutes", "Controls"])

def trained():  # some days are done
    a = scale_page(0)
    for day in (0, 1, 2, 16, 17, 32):
        a.do(32, 32 << 8 | day)
        for i in range(200):
            if "is done" in L.shim_title().decode() and "Part" not in L.shim_title().decode(): break
            a.tap(CTL + 2)
    return a.do(32, 1 << 8).do(32, 1 << 8 | 12).run(.5)

PICTURES = {
    "overview": lambda: Agar().picture(["Steps 1 to 16", "17 to 32", "33 to 48", "49 to 64", *BELOW]),
    "steps": lambda: page(STEPS, "Steps 1 to 16", "17 to 32", "33 to 48", "49 to 64"),
    "pulses": lambda: page(PULSES, "Pulses 1 to 16", "17 to 32", "Rotate", "The rhythm"),
    "division": lambda: page(DIVISION, "Straight", "Triplets", "Direction", "Pace"),
    "repeats": lambda: page(REPEATS, "Repeats", "Ramp", "Time,\nChoke or Tail", "Pace"),
    "voicing": lambda: page(VOICING, "Voicing", "Chords", "Single notes"),
    "range": lambda: page(RANGE, "Range", "Phrase, length", "Above", "Below"),
    "velocity": lambda: page(VELOCITY, "Loud", "Medium", "Soft", "Probability"),
    "sustain": lambda: Agar().tap(PAR + SUSTAIN).tap(49, 50, 56).picture(["Long", "Medium", "Short", "Ties", *BELOW]),
    "random": lambda: page(RANDOM, "Notes", "Velocity", "Length", "Drift, New"),
    "cycles": lambda: Agar().tap(PAR + CYCLES, 3, 17, PAR + PULSES, 3, PAR + CYCLES, 17).picture(["How many", "The rounds", "", "All", *BELOW]),
    "patterns": lambda: Agar().tap(CTL + 2, 1, 48).tap(TRK, PAR + PULSES, 5).tap(CTL + 2, 0, 50, 6).picture(["Patterns", "Banks", "", "It comes in", *BELOW]),
    "tempo": lambda: Agar().tap(CTL + 8).picture(["The beat", "Count-in", "Click", "", *BELOW]),
    "timing": lambda: page(TIMING, "Timing", "Delay", "", "Which steps"),
    "pitch": lambda: page(PITCH, "Higher octave,\nblack keys", "white keys", "Lower octave,\nblack keys", "white keys"),
    "scale": lambda: page(SCALE, "Scale", "Root", "More scales", "Your own"),
    "channel": lambda: Agar().host(0, 1).tap(PAR + CHANNEL).picture(["MIDI channel", "Extra channels", "Records from", "Any, MPE,\nPads", *BELOW]),
    "sound": lambda: Agar(play=0).host(1, 0).tap(SOUND, 1, 33).say("Track 5: Filter", "A wave with a sub under it, through a filter.").picture(["Sounds", "", "Settings", "", "Value", *BELOW[1:]]),
    "when": lambda: Agar().tap(PAR + 15).tap(51, 58, 3).picture(["Rounds", "Which one", "Fill", "Steps", *BELOW]),
    "length": lambda: Agar().tap(CTL + 7).picture(["Length", "", "", "", *BELOW]),
    "compare": lambda: Agar().hold(PAR + VELOCITY).picture(["", "One column\nper track", "", "", *BELOW]),
    "tracks": lambda: Agar().tap(CTL + 10).picture([*[f"Track {i}" for i in range(1, 8)], "Controls"]),
    "picked": lambda: Agar().tap(CTL + 6, 3, 9, 13, CTL + 6, PAR + SUSTAIN).picture(["Steps", "", "", "", *BELOW]),
    "note": lambda: Agar(play=0).hold(4).tap(PAR + VELOCITY, TRK + 2, VAL + 9).picture(["Steps 1 to 16", "17 to 32", "33 to 48", "49 to 64", "Values", "What", "How far, mutes", "Controls"]),
    "note_pitch": lambda: Agar(play=0).hold(4).tap(PAR + PITCH, VAL + 3).picture(["Steps 1 to 16", "17 to 32", "33 to 48", "49 to 64", "Values", "What", "How far, mutes", "Controls"]),
    "note_same": lambda: Agar(play=0).tap(PAR, PAR, VAL + 15, PAR + PULSES, PAR + PULSES, VAL + 3).hold(4).tap(PAR + VELOCITY, TRK + 5, VAL + 11).picture(["Steps 1 to 16", "17 to 32", "33 to 48", "49 to 64", "Values", "What", "How far, mutes", "Controls"]),
    "biblion": biblion,
    "learn": lambda: scale_page(0, CTL + 12).picture(["Theōria", "Praxis", "Onomazein", "Synthesis", "Akroāsthai", "Paizein", "Tracks, mutes", "Controls"]),
    "train": lambda: trained().picture(["First steps", "Ear", "Reading", "Harmony", "Solos", "Today, races", "Tracks, mutes", "Controls"]),
    "name": lambda: scale_page(0).do(32, 8 << 8 | 4).picture(["The question", "", "", "Your answer", "", "Level", "Tracks, mutes", "Controls"]),
    "hear": lambda: scale_page(0).do(32, 7 << 8 | 1).run(3).picture(["Your answer", "", "", "", "", "Level", "Tracks, mutes", "Controls"]),
    "part": lambda: scale_page(0).do(32, 32 << 8 | 16).run(3).do(32, 34 << 8 | 2).run(3).picture(["Your answer", "", "", "", "", "The parts", "Tracks, mutes", "Controls"]),
    "keys_position": lambda: scale_page(0).picture(["", "", "Notes", "", "", "", "Tracks, mutes", "Controls"]),
    "keys_scale": lambda: scale_page(1).picture(["", "", "Notes", "", "", "", "Tracks, mutes", "Controls"]),
    "keys_chord": lambda: scale_page(2).picture(["", "", "Notes", "", "", "", "Tracks, mutes", "Controls"]),
    "keys_roots": lambda: scale_page(3).picture(["", "", "Notes", "", "", "", "Tracks, mutes", "Controls"]),
    "keys_plain": lambda: scale_page(1, CTL + 6).picture(["", "", "Notes", "", "", "", "Tracks, mutes", "Controls"]),
}
if __name__ == "__main__":
    os.makedirs(sys.argv[1], exist_ok=True)
    for name, draw in PICTURES.items(): draw().save(f"{sys.argv[1]}/{name}.png")
    print(len(PICTURES), "pictures")
