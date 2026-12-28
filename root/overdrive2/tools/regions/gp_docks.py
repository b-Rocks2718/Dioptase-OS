"""UPSIDE DOWN DOCKS: a lap that stands on its edge.

Along the quay between stacks of containers, up the inside of half a loop, and back the same way on the ceiling, under the
rails of the great gantry, sixty metres over the road one has just been on: whoever looks up sees the others drive on
the ground over his head. Then half a loop down, and one is on the quay again. Cranes carry containers across both
roads (gp_docks.c). Sunset; below there is water, wherever that is.
"""
import numpy as np
from kit import *
from kit.path import joined, level_line, loop_line, tilted
from kit.town import apart, UP

w = World("gp_docks", horizon=2, dusk=(172, 14), dawn=(350, 30), rich=70, visibility=720)
bumps = noise(3, 150.0, 3)

# --- the road, a single piece ---
R = 38.0                                                         # of the half loops at their feet; tighter at their tops
quay_ = level_line([(70, 0, 3), (400, 0, 3, 62), (400, 196, 3, 58), (610, 196, 3, 60), (696, 110, 4, 60), (900, 110, 4)])
p, f, u, _ = quay_.at(quay_.length)
up_ = loop_line(p, unit(f * [1, 1, 0]), UP, R, 0, .5)
TOP = float(up_.p[-1][2] - p[2])
HIGH = 3 + TOP
c = up_.p[-1]
roof_ = level_line([tuple(c), (700, c[1], HIGH + 6, 62), (700, -62, HIGH + 6, 60), (530, -62, HIGH + 2, 60), (440, 28, HIGH - 3, 60), (290, 28, HIGH - 4, 60), (200, -62, HIGH, 60), (100, -62, HIGH, 70), (30, 0, HIGH, 80), (-200, 0, HIGH)], bank=0)
roof_ = tilted(roof_, np.full(len(roof_.d), 180.0))
q = roof_.p[-1]
down_ = loop_line(q, np.array([-1.0, 0, 0]), -UP, R, 0, .5)
e = down_.p[-1]
last_ = level_line([tuple(e), (70, 0, 3)], bank=0)
main = w.road("Quay", joined([quay_, up_, roof_, down_, last_]), width=15, lanes=3, ground="concrete", sides=("wall", "wall"))
w.tie(main.at(0).into(0), main, 1)
print("height", TOP, "lap", main.length, "pieces", [round(l.length) for l in (quay_, up_, roof_, down_, last_)], e)
S1 = quay_.length
S2 = S1 + up_.length
S3 = S2 + roof_.length
S4 = S3 + down_.length
at = lambda x, y, a=0.0, b=1e9: float(main.line.d[(np.hypot(main.line.p[:, 0] - x, main.line.p[:, 1] - y) + np.where((main.line.d < a) | (main.line.d > b), 1e6, 0)).argmin()])
low = lambda x, y: at(x, y, 0, S1)                               # places on the quay, in the first half of the lap,
roof = lambda x, y: at(x, y, S2, S3)                             # and on the ceiling
LINE = main.length - 72
C0, C1 = low(214, 0), low(556, 196)
crate = w.road("Crate", [main.at(C0).out(-11.5), (300, 11.5, 5, 64), (384, 104, 9.4, 200), (466, 184.5, 5, 58), main.at(C1).into(11.5)], width=8, lanes=1, ground="steel", sides=("wall", "wall"))
JUMP = near(crate, 376, 96)
leap(w, crate, JUMP, gap=40, high=1.6, ramp=24)
main.ground("steel", S1 - 24, S4 + 24)
main.free.append((0, main.length, "docks"))
crate.free.append((0, crate.length, "docks"))
print("jump", JUMP, "crate", crate.length, "for", C1 - C0, "ends", S1, S2, S3, S4)

# --- the road itself ---
paved(w, main, 0, S1 - 24, kind="concrete")
paved(w, main, S4 + 24, None, kind="concrete")
paved(w, main, S1 - 24, S2 + 10, kind="steel_deck", lanes=1)
surface(w, main, S2 + 10, S3 - 10, kind="steel_deck", step=12, far=30, lanes=1)
paved(w, main, S3 - 10, S4 + 24, kind="steel_deck", lanes=1)
paved(w, crate, 0, JUMP, kind="steel_deck", lanes=1)
paved(w, crate, JUMP + 40, None, kind="steel_deck", lanes=1)
bridge(w, crate, 40, JUMP, thick=.8, side="concrete", under="rust_plate", piers=0, rails=False, wide=.3, span=16)
bridge(w, crate, JUMP + 40, crate.length - 40, thick=.8, side="concrete", under="rust_plate", piers=0, rails=False, wide=.3, span=16)


def between(a, b, *holes):
    """What is left of a stretch without some others."""
    for lo, hi in sorted(holes):
        if a < lo < b:
            yield a, lo
        if lo < b:
            a = max(a, hi)
    if b > a + 2:
        yield a, b


for side in (-1, 1):
    out = [(C0 - 84, C0 + 40)] if side < 0 else [(C1 - 40, C1 + 84)]
    for a, b in between(0, main.length, *out):
        border(w, main, side, a, b, "hazard", cover=2, high=.8)
    for a, b in ((36, JUMP), (JUMP + 40, crate.length - 36)):
        border(w, crate, side, a, b, "leap_lip", cover=2, high=.8)
    tube(w, main, side, S1 - 20, S4 + 20, "orange" if side < 0 else "cyan", h=.85, thick=.22)

for side in (-1, 1):
    for a, b in ((0, S1), (S4, main.length)):
        beside(w, main, side, [("concrete", .9, -2.1, 4)], a, b, step=16, far=48)
    for a, b in ((20, 60), (crate.length - 60, crate.length - 20)):
        beside(w, crate, side, [("concrete", .9, -3.2, 4)], a, b, step=16, far=48)

# --- the quay and the water ---
Z = 1.2                                                          # the roads lie on banks of their own, a little higher
w.style = 15                                                     # ground and water keep apart from the road, which is painted first
slabs = [(-270, -46, 330, 50), (330, -46, 474, 50), (330, 50, 474, 250), (474, 56, 1012, 262)]
for x0, y0, x1, y1 in slabs:
    n, m = max(1, round((x1 - x0) / 100)), max(1, round((y1 - y0) / 100))
    X, Y = np.linspace(x0, x1, n + 1), np.linspace(y0, y1, m + 1)
    for i in range(n):
        for j in range(m):
            pave(w, [(X[i], Y[j], Z), (X[i], Y[j + 1], Z), (X[i + 1], Y[j + 1], Z), (X[i + 1], Y[j], Z)], "quay", 12, 0, ("slab", int(X[i] // 100), int(Y[j] // 100)))
rim = [(-270, -46), (474, -46), (474, 56), (1012, 56), (1012, 262), (330, 262), (330, 250), (330, 50), (-270, 50)]
for p, q in zip(rim, rim[1:] + rim[:1]):
    p, q = np.array([*p, 0.0]), np.array([*q, 0.0])
    n = max(1, round(np.linalg.norm(q - p) / 60))
    for i in range(n):
        a, b = p + (q - p) * i / n, p + (q - p) * (i + 1) / n
        w.face([a - UP, a + UP * Z, b + UP * Z, b - UP], [(0, 64), (0, 0), (np.linalg.norm(b - a) * 16, 0), (np.linalg.norm(b - a) * 16, 64)], "quay", BOTH, ALWAYS, ("rim", int(a[0] // 120), int(a[1] // 120)))
w.style = 16
land_ = lambda x, y: any(x0 - 2 < x < x1 + 2 and y0 - 2 < y < y1 + 2 for x0, y0, x1, y1 in slabs)
sea(w, 0.0, -420, -240, 1140, 360, cell=120, tex="sea", cover=24, skip=lambda x, y: all(land_(x + i, y + j) for i in (-55, 55) for j in (-55, 55)))
apart(w)


# --- stacks of containers ---
def stacks(r, side, a, b, high, seed, off=4.5, gap=.18, deep=2):
    """Blocks of containers beside the quay's road, two long and up to so many high; from afar a block is a single colour."""
    rng = np.random.default_rng(seed)
    for s in np.arange(a, b - 24, 26.5):
        if rng.random() < gap:
            continue
        h = int(rng.integers(max(1, high - 2), high + 1))
        p, f, _, d = r.frame(s + 12.6, side * (7.5 + off))
        f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0]) * side
        p = np.array([p[0], p[1], Z])
        tag = ("stack", r.name, side, round(s))
        wide = 2.55 * deep
        read = -f * side
        one = "abcdef"[int(rng.integers(6))]
        panel(w, p + UP * 1.3 * h, read, UP, 24.6, 2.6 * h, "container_" + one, tag, 0, FAR, (256, 128 * h))
        for j in range(h):
            panel(w, p + UP * (1.3 + 2.6 * j), read, UP, 24.6, 2.6, "container_" + "abcdef"[int(rng.integers(6))], tag, 0, NEAR, (256, 128))
        for end in (-1, 1):
            panel(w, p + f * 12.3 * end + d * wide / 2 + UP * 1.3 * h, -np.cross(f, UP) * end, UP, wide, 2.6 * h, "rust_plate", tag, 0, ALWAYS, (32 * wide, 83 * h))
        panel(w, p + d * wide / 2 + UP * 2.6 * h, f, np.cross(UP, f), 24.6, wide, "container_" + one, tag, 0, ALWAYS, (256, 128 * deep))


stacks(main, 1, 4, low(330, 0), 4, 1)
stacks(main, -1, 4, C0 - 92, 4, 2)
stacks(main, 1, low(408, 70), low(402, 134), 3, 3)
stacks(main, -1, low(400, 200), low(560, 196), 4, 4)
stacks(main, -1, low(716, 110), low(870, 110), 4, 5)
stacks(main, 1, low(700, 112), low(870, 110), 3, 6)
stacks(main, 1, S4 + 40, main.length - 8, 4, 7)
stacks(main, -1, S4 + 40, main.length - 130, 3, 8)


# --- cranes: they stand astride the quay, and the ceiling hangs from their heads ---
def girder(p, right, up, wide, high, tag, layer=ALWAYS):
    panel(w, p, right, up, wide, high, "crane_steel", tag, CLEAR | BOTH, layer, (128 * max(1, round(wide / 6)), 128 * max(1, round(high / 6))))


def crane(s, high=22.0, reach=17.0):
    """A portal over the road of the quay: two pairs of legs, a beam, a cabin with a lamp."""
    p, f, _, d = main.frame(s)
    f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
    tag = ("crane", round(s))
    for x in (-13, 13):
        girder(p + d * x + UP * high / 2, d, UP, 3.2, high, tag)
        girder(p + d * x + UP * high / 2, f, UP, 5, high, tag, NEAR)
        w.lamp(p + d * x + UP * (high + 4.5), (255, 60, 40), .7, LAMP_BLINKS, 10, 0, tag)
    girder(p + UP * (high + 1.6), d, UP, 26 + reach * 2, 4.2, tag)
    q = p + d * 9 + UP * (high - 1)
    panel(w, q, d, UP, 5, 3.4, "station_window", tag, BOTH | GLOW, ALWAYS, (128, 100))


CRANES = [low(130, 0), low(300, 0), low(402, 58), low(760, 110), S4 + 120]
for s in CRANES:
    crane(s)


def pylon(x, y, top):
    """A tower from the water to the ceiling."""
    p = np.array([x, y, 0.0])
    tag = ("pylon", round(x), round(y))
    for a in ((1, 0, 0), (0, 1, 0)):
        panel(w, p + UP * top / 2, a, UP, 7, top + 4, "crane_steel", tag, CLEAR | BOTH, ALWAYS, (128, 128 * round(top / 7)))
    for h in (.35, .7, 1.03):
        w.lamp(p + UP * top * h, (255, 70, 40), 1.1, LAMP_BLINKS, 12, 0, tag)


for s, x in ((roof(800, 110), 15), (roof(700, 20), 15), (roof(610, -62), -15), (roof(480, -14), 15), (roof(250, -12), 15), (roof(150, -62), 15), (roof(-60, 0), -15)):
    q = main.place(s, x, 0)
    pylon(q[0], q[1], q[2] + 5)

# --- the ceiling: gates of steel and light, lamps, and the beam that carries it all ---
EVERY = 33.0
for k, s in enumerate(np.arange(S2 + 12, S3 - 6, EVERY)):
    p, f, u, d = main.frame(s)
    tag = ("frame", k // 2)
    if k % 2:
        arch(w, main, s, "orange" if k % 4 == 1 else "cyan", high=7.4, thick=.42)
    else:
        for x in (-8.9, 8.9):
            girder(p + d * x + u * 3.3, d, u, 1.5, 7.6, tag)
        girder(p + u * 7.6, d, u, 19.3, 1.5, tag)
    w.lamp(p + u * 5.6, ((255, 170, 90), (120, 210, 255))[k % 2], 0, 0, 27, 95, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), glow=False)
    for x in (-8.3, 8.3):
        w.lamp(p + d * x + u * 6.6, ((255, 190, 110), (120, 220, 255))[k % 2], .5, LAMP_ROW, 10, 0, tag)
for k, s in enumerate(np.r_[np.arange(S1 - 8, S2 + 8, 26), np.arange(S3 - 4, S4 + 16, 26)]):
    w.lamp(main.place(s, 0, 7), ((255, 150, 70), (255, 90, 150))[k % 2], 0, 0, 24, 80, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), glow=False)
    arch(w, main, s, ("orange", "pink")[k % 2], high=6.6, thick=.5)

spots(w, main, 10, S1 - 30, ((255, 190, 120), (255, 150, 90)), every=64, high=12, reach=24, power=190)
spots(w, main, S4 + 40, main.length, ((255, 190, 120),), every=64, high=12, reach=24, power=190)

# --- a ship alongside, tanks, sheds ---
def ship(x0, x1, y, wide, tex, deck=7.0):
    n = round((x1 - x0) / 40)
    X = np.linspace(x0, x1, n + 1)
    for i in range(n):
        tag = ("ship", round(X[i]))
        m = (X[i] + X[i + 1]) / 2
        l = X[i + 1] - X[i]
        for side in (-1, 1):
            panel(w, (m, y + side * wide / 2, deck / 2 - .5), (-side, 0, 0), UP, l, deck + 1, tex, tag, 0, ALWAYS, (l * 16, 128))
        panel(w, (m, y, deck), (1, 0, 0), (0, 1, 0), l, wide, "steel_deck", tag, 0, ALWAYS, (l * 16, wide * 16))
        for j in range(2):
            c = "container_" + "abcdef"[(i * 2 + j * 3) % 6]
            h = 5.2 + 2.6 * ((i + j) % 2)
            q = np.array([m - l / 4 + j * l / 2, y, deck + h / 2])
            for side in (-1, 1):
                panel(w, q + [0, side * wide * .42, 0], (-side, 0, 0), UP, l * .42, h, c, tag, 0, ALWAYS, (256, 128 * round(h / 2.6)))
                panel(w, q + [side * l * .21, 0, 0], (0, side, 0), UP, wide * .84, h, "rust_plate", tag, 0, ALWAYS)
            panel(w, q + UP * h / 2, (1, 0, 0), (0, 1, 0), l * .42, wide * .84, c, tag, 0, ALWAYS, (256, 512))
    q = np.array([x0 + 9, y, deck + 9])
    for r_, e in (((0, 1, 0), (1, 0, 0)), ((0, -1, 0), (-1, 0, 0)), ((1, 0, 0), (0, -1, 0)), ((-1, 0, 0), (0, 1, 0))):
        half = 7 if e[0] else wide * .42
        panel(w, q + np.array(e) * half, r_, UP, wide * .84 if e[0] else 14, 18, "liner_ports", ("bridge", round(x0)), BOTH, ALWAYS, (192, 256))
    panel(w, q + UP * 9, (1, 0, 0), (0, 1, 0), 14, wide * .84, "steel_deck", ("bridge", round(x0)), 0, ALWAYS)
    w.lamp(q + UP * 13, (255, 220, 160), 1.0, 0, 20, 0, ("bridge", round(x0)))


ship(20, 220, -72, 24, "rust_plate")
ship(500, 660, 26, 26, "container_d", 8)
for k, (x, y, r_, h) in enumerate(((560, -140, 22, 26), (610, -150, 22, 34), (200, 130, 24, 30), (930, 20, 20, 26))):
    for i in range(10):
        a, b = 2 * np.pi * i / 10, 2 * np.pi * (i + 1) / 10
        x0, x1 = (np.array([x + r_ * np.cos(t), y + r_ * np.sin(t), 0]) for t in (a, b))
        panel(w, (x0 + x1) / 2 + UP * h / 2, unit(x1 - x0), UP, np.linalg.norm(x1 - x0) + .1, h, "tank", ("tank", k), 0, ALWAYS, (128, 32 * h / 4))
    c = np.array([[x + r_ * np.cos(t), y + r_ * np.sin(t), h] for t in np.arange(8) * -np.pi / 4])
    for i in (1, 3, 5):
        w.face([c[0], c[i], c[i + 1], c[(i + 2) % 8]], [(64, 64), (0, 0), (128, 0), (128, 128)], "steel_deck", 0, ALWAYS, ("tank", k))
    w.lamp((x, y, h + 2), (255, 70, 40), 1.0, LAMP_BLINKS, 14, 0, ("tank", k))

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .03)], np.c_[np.full(2, 7.5), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_c"], wide=7, high=3, bottom=6.2)
for side in (-1, 1):
    crowd(w, main, side, LINE - 90, LINE + 20, pictures=("crowd_day",))
    crowd(w, main, side, low(730, 110), low(800, 110), pictures=("crowd_day",))
    banners(w, main, side, S1 - 120, S1 - 10, every=15)
for s, side in ((low(384, 14), 1), (low(406, 176), -1), (low(640, 184), -1), (low(676, 122), 1), (roof(712, 100), -1), (roof(690, -50), 1), (roof(510, -52), 1), (roof(450, 18), -1), (roof(270, 18), -1), (roof(210, -52), 1)):
    arrows(w, main, s, side, many=3, gap=11)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, C0, crate, often=55)
way_sign(w, main, C0, crate)
lip_marks(w, crate, JUMP, half=4.0)
for s in (JUMP + .3, JUMP + 39.7):                               # the two ends of the way that breaks off
    end_face(w, crate, s, 1.7, "rust_plate")
for k, (s, x) in enumerate(((low(150, 0), 0), (low(790, 110), 0), (roof(610, -62), 0), (roof(-40, 0), 0))):
    w.thing("area", main, s, name=f"hook_{k}")
for s, x in ((S1 - 60, -3.5), (S1 - 30, 3.5), (S2 + 40, 0), (S3 - 30, 0), (S4 + 60, 0)):
    pad(w, main, s, x)
tapes(w, main, low(60, 0) if 0 else 60, 0)
tapes(w, main, low(560, 196) + 60, 0)
tapes(w, main, roof(700, 40), 0)
tapes(w, main, roof(330, 28), 0)
bulbs(w, main, low(280, 0), 0, 4)
bulbs(w, main, low(392, 24), -5, -5.5)
bulbs(w, main, low(408, 170), 5, 5.5)
bulbs(w, main, low(820, 110), -4, 4)
# On the ceiling the lamps lie as one should drive: from the outside of a bend to its inside. There, close to the wall, is
# an arrow that pushes. From the outside one gets to it only in a drift: who just steers stays where he is. Whoever keeps to
# the inside from the beginning has the arrow, too, but not the lamps.
INNER = [(roof(712, 85), 1), (roof(678, -48), -1), (roof(529, -55), -1), (roof(438, 23), 1), (roof(288, 21), 1), (roof(196, -57), -1), (roof(98, -56), -1), (roof(28, -7), 1)]
for k, (s, side) in enumerate(INNER):
    pad(w, main, s + 6, side * 5.4, long=8, wide=2.6)
    if k in (0, 1, 3, 5, 7):
        bulbs(w, main, s - 44, side * -4.5, side * 1.0)
        bulbs(w, main, s - 18, side * 2.4, side * 5.2)
bulbs(w, main, S2 + 64, -4, 4)
tapes(w, main, S3 - 118, 0)
bulbs(w, main, S4 + 90, -3, 3)
bulbs(w, crate, 60, 0, 0)
w.write("build/gp_docks.raw")
