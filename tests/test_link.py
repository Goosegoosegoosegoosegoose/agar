"""Runs grid/agar.lua under the grid's own iii library, wired to the real C core. No hardware needed."""
import ctypes as C, glob, os, subprocess, sys, tempfile
from lupa import LuaRuntime
here = os.path.dirname(os.path.abspath(__file__)); root = os.path.dirname(here)
so = os.path.join(tempfile.mkdtemp(), "agar.so")
subprocess.check_call(["cc", "-std=gnu11", "-O1", "-fPIC", "-shared", "-w", *sorted(glob.glob(f"{root}/core/*.c")), f"{here}/shim.c", "-lm", "-o", so])
L = C.CDLL(so); SEND = C.CFUNCTYPE(None, C.c_void_p, C.POINTER(C.c_uint8))

class Grid:
    def __init__(s, rgb=True):
        s.lua = LuaRuntime(unpack_returned_tuples=True, encoding="latin-1"); g = s.lua.globals()
        s.sent, s.led, s.live, s.refreshes = [], {}, {}, 0
        g.midi_tx = lambda a, b, c: s.sent.append((a, b, c))
        def setled(x, y, *v):
            assert 1 <= x <= 16 and 1 <= y <= 8 and all(0 <= q <= 255 and q == int(q) for q in v), (x, y, v)
            s.led[(x, y)] = tuple(int(q) for q in v)
        g.grid_led = lambda x, y, z, rel=None: setled(x, y, z)
        g.grid_led_all = lambda z, rel=None: [setled(x, y, *( (0, 0, 0) if rgb and z == 0 else (z,))) for x in range(1, 17) for y in range(1, 9)] and None
        def refresh(): s.refreshes += 1; s.live = dict(s.led)
        g.grid_refresh = refresh; g.metro_set = lambda *a: None; g.metro_stop = lambda *a: None
        if rgb: g.grid_led_rgb = setled
        s.lua.execute(open(os.environ.get("III_LIB", f"{here}/iii_stub.lua"), encoding="latin-1").read())
        s.lua.execute(open(f"{root}/grid/agar.lua", encoding="latin-1").read()); s.g = g
    def midi(s, *b): s.g.event_midi(*b)
    def key(s, x, y, z): s.g.event_grid(x, y, z)
    def second(s): s.g.agar_metro.event(1)
    def take(s): v, s.sent = s.sent, []; return v

def rgb_c(c):
    b = (C.c_uint8 * 3)(); L.agar_color_rgb(C.c_uint8(c), b); return tuple(b)

g = Grid()
assert g.take() == [(0xAE, 3, 66)], "says hello at start: version 2, with color"
g.second(); g.second(); assert g.live[(16, 8)] != (0, 0, 0), "blinks while alone"
g.midi(0xAE, 5, 0); g.take(); assert all(v == (0, 0, 0) for v in g.live.values()), "clears when the iPad is back"
# the two color tables agree
for c in range(128): g.midi(0xAF, c, c)
assert all(v == (0, 0, 0) for v in g.live.values()), "holds colors back until SHOW"
g.midi(0xAE, 1, 127)
for c in range(128): assert g.live[(c % 16 + 1, c // 16 + 1)] == rgb_c(c), (c, g.live[(c % 16 + 1, c // 16 + 1)], rgb_c(c))
assert len({rgb_c(c) for c in range(128)}) >= 126, "colors are distinct"
g.midi(0xAE, 4, 77); assert g.take() == [(0xAE, 4, 77)], "ping"
for x in range(1, 17):
    for y in range(1, 9): g.key(x, y, 1); g.key(x, y, 0)
t = g.take(); keys = sorted(range(128), key=lambda k: (k % 16, k // 16))
assert t[0::2] == [(0xAD, k, 127) for k in keys] and t[1::2] == [(0xAD, k, 0) for k in keys]

# whole loop: the core paints, the grid shows it, a key press comes back and changes the picture
r0 = g.refreshes
cb = SEND(lambda _, b: g.midi(b[0], b[1], b[2]))
L.shim_new.restype = C.c_void_p
core, beat = C.c_void_p(L.shim_new()), C.c_double(0)
def frame(): L.shim_render(core, C.c_double(1 / 30), C.byref(beat), 1); L.shim_lights(core, cb)
def picture(): b = (C.c_uint8 * 128)(); L.shim_view(core, b, C.create_string_buffer(128 * 11)); return list(b)
def same(): p = picture(); return all(g.live[(k % 16 + 1, k // 16 + 1)] == rgb_c(p[k]) for k in range(128))
seen = set()
for i in range(90):
    frame(); assert same(), i
    seen.add(tuple(g.live[(x, 1)] for x in range(1, 17)))
assert len(seen) >= 16, "the playhead moves"
assert g.refreshes - r0 <= 90, "one refresh per picture"
def press(x, y):
    for z in (1, 0):
        g.take(); g.key(x, y, z)
        for m in g.take(): assert L.shim_message(core, bytes(m)) == 1
        frame()
was = picture(); press(9, 6); frame(); assert same() and picture()[:64] != was[:64], "Velocity on all tracks"
press(9, 6); press(2, 1); frame(); assert same() and picture()[1] != was[1], "a step placed by hand"
# old firmware: brightness only, no crash
o = Grid(rgb=False); assert o.take() == [(0xAE, 3, 2)]
for c in range(128): o.midi(0xAF, c, c)
o.midi(0xAE, 1, 127); o.second()
# nothing the grid or the plugin sends can make a synth sound: no notes, controllers, programs or bends
everything = []
g.midi(0xAE, 3, 0); g.midi(0xAE, 4, 9)
for x in range(1, 17): g.key(x, 8, 1); g.key(x, 8, 0)
everything += g.take()
loud = SEND(lambda _, b: everything.append((b[0], b[1], b[2])))
L.shim_forget(core); L.shim_lights(core, loud)
assert len(everything) > 160 and all(m[0] >> 4 == 0xA for m in everything)
print("link: all checks pass")
