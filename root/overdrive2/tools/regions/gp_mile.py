"""NEON MILE: eight hundred metres straight on between towers of glass, at the blue hour, twenty metres wide.

Light runs down the mile faster than one drives: in both walls, and as a bar over the road. Whoever lets it catch him and
stays in it is carried along (gp_mile.c). At its end the road winds up round a tower once and a quarter, over itself,
onto the roofs, and leaps down between two houses back into the street. Whoever dares stays up there, on a narrow way
over the roofs. An airship hangs over it all; in the last lap there are fireworks.
"""
import numpy as np
from kit import *
from kit.town import apart, UP

w = World("gp_mile", horizon=1, dusk=(262, 5), dawn=(80, 20), seed=3, rich=80, visibility=640)
RUN, RUNS = 30, 16                                               # the lamp styles of the light that runs, one after the other

# --- roads: with the clock ---
main = circuit(w, "Mile", [(0, -330), (0, 405, 73), (150, 405, 73), (150, 255, 73), (0, 255, 73), (0, 405.4, 73), (404, 405, 72), (404, 120, 62), (270, 120, 62), (270, -130, 100), (330, -240, 100), (330, -480, 96), (0, -480, 96)],
               [(0, -330, 6), (0, 250, 6), (75, 405, 10), (150, 330, 14), (75, 255, 18), (2, 330, 22), (75, 405, 26), (330, 405, 27), (404, 320, 27), (404, 140, 12), (340, 120, 11), (270, 0, 9), (310, -205, 12), (330, -340, 8), (160, -480, 5), (0, -400, 6)],
               width=20, lanes=4, sides=("wall", "wall"))
at = lambda x, y, a=0.0: near(main, x, y, a)
UP0, UP1 = at(0, 255), at(75, 405, at(0, 255) + 300)              # the winding
LEAP = at(404, 262)
leap(w, main, LEAP, gap=44, high=1.8, ramp=32)
C0, C1 = at(404, 318), at(270, -70)
roofs = w.road("Roofs", [main.at(C0).out(14), (390, 250, 27.6, 90), (330, 90, 27.6, 90), (256, -4, 23, 60), main.at(C1).into(14)], width=8, lanes=1, ground="concrete", sides=("wall", "wall"))
R0 = near(roofs, 294, 44)
leap(w, roofs, R0, gap=40, high=1.4, ramp=20)
MILE0, MILE1 = at(0, -330), at(0, 316)
LINE = at(0, -214)
print("winding", UP0, UP1, "leap", LEAP, "roofs", C0, C1, roofs.length, "of", C1 - C0, "gap", R0, "lap", main.length, "mile", MILE0, MILE1)

# --- faces: the road, on a deck over the streets ---
w.style = 0
paved(w, main, 0, LEAP, kind="wet", lanes=4)
paved(w, main, LEAP + 44, None, kind="wet", lanes=4)
paved(w, roofs, 0, R0, kind="concrete", lanes=1)
paved(w, roofs, R0 + 40, None, kind="concrete", lanes=1)
main.free.append((0, main.length, "deck"))
roofs.free.append((0, roofs.length, "deck"))


def between(a, b, *holes):
    """What is left of a stretch without some others."""
    for lo, hi in sorted(holes):
        if a < lo < b:
            yield a, lo
        if lo < b:
            a = max(a, hi)
    if b > a + 2:
        yield a, b


def skirt(r, a, b, deep=2.2, tex="under_deck"):
    """What one sees of a deck from beside and from below."""
    for lo, hi in pieces(r, a, b):
        tag = ("deck", r.name, round(lo))
        for layer, long in ((NEAR, 16.0), (FAR, 48.0)):
            s = steps(lo, hi, long)
            n = np.full(len(s), -deep)
            left, right = r.halves(s)
            strip(w, r, s, np.c_[right, n], np.c_[-left, n], tex, 0, layer, tag, size=(8.0, 8.0))
            for side, x in ((-1, left), (1, right)):
                p, q = np.c_[side * (x + .2), np.zeros(len(s))], np.c_[side * (x + .2), n]
                strip(w, r, s, *((p, q) if side > 0 else (q, p)), "concrete", 0, layer, tag, size=(8.0, 2.2))


skirt(main, UP0 + 40, LEAP)                                      # elsewhere nobody comes under it
skirt(roofs, 30, R0)
skirt(main, LEAP + 44, LEAP + 120)                               # one lands on these and sees them from the air
skirt(roofs, R0 + 40, roofs.length - 40)
for side in (-1, 1):
    out = [(C0 - 84, C0 + 36), (C1 - 36, C1 + 84)] if side > 0 else []
    for a, b in between(0, main.length, (LEAP, LEAP + 44), *out):
        border(w, main, side, a, b, "wall_mile")
    for a, b in ((34, R0), (R0 + 40, roofs.length - 34)):
        border(w, roofs, side, a, b, "leap_lip", cover=2)

# The light that runs: over both walls of the mile a tube for every twenty metres.
STEP = 20.0
for k, s in enumerate(np.arange(MILE0, MILE1 - 1, STEP)):
    for side in (-1, 1):
        a, b = (main.place(q, side * 10.35, h) for q, h in ((s + 1, 1.15), (s + STEP - 1, 1.15)))
        c = [a, a + UP * .55, b + UP * .55, b]
        v = TUBES["cyan" if side < 0 else "pink"] * 16
        w.face(c[::-side], [(8, v + 14), (8, v + 2), (120, v + 2), (120, v + 14)][::-side], "tubes", BOTH | GLOW, ALWAYS, ("run", k), RUN + k % RUNS)

# --- the city below: nothing but its lights ---
w.style = 15
for x in np.arange(-280, 600, 110):
    for y in np.arange(-640, 640, 110):
        pave(w, [(x, y, 0), (x, y + 110, 0), (x + 110, y + 110, 0), (x + 110, y, 0)], "city_below", 110, GLOW, ("below", int(x // 220), int(y // 220)))
apart(w)

# --- towers ---
P = main.line.p[::6, :2]
Q = roofs.line.p[::6, :2]
free = lambda x, y, r: min(np.hypot(P[:, 0] - x, P[:, 1] - y).min(), np.hypot(Q[:, 0] - x, Q[:, 1] - y).min() + 5) > r


def block(x, y, a, b, h, tex, yaw=0.0, crown=None):
    tower(w, x, y, 0, a, b, h, tex, yaw=yaw, crown=crown)


def avenue(side, a, b, seed, off=7.0, high=(34, 74), pitch=46.0, gap=16.0, screens=.4, tubes=.3):
    """Towers beside the road, fronts and flanks; between them one sees the skyline. Every second or third has a screen."""
    rng = np.random.default_rng(seed)
    for k, s in enumerate(np.arange(a + pitch / 2, b, pitch)):
        wide = pitch - gap * rng.uniform(.6, 1.3)
        deep = 24.0
        p, f, _, d = main.frame(s, side * (10 + off))
        f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0]) * side
        q = p + d * deep / 2
        if not free(q[0], q[1], 22):
            continue
        h = p[2] + rng.uniform(*high)
        tex = str(rng.choice(["glass_teal", "glass_violet", "glass_teal", "block_a", "block_c"]))
        tag = ("tower", side, round(a), k)
        base = p * [1, 1, 0]
        n = max(1, round(wide / 16))
        uv = (128 * n, 128 * h / 12)
        panel(w, base + UP * h / 2, -f * side, UP, wide, h, tex, tag, WINDOWS, ALWAYS, uv)
        panel(w, base - f * wide / 2 + d * deep / 2 + UP * h / 2, d * side, UP, deep, h, tex, tag, WINDOWS, ALWAYS, (192, uv[1]))
        if rng.random() < tubes:
            colour = str(rng.choice(["cyan", "pink", "violet", "amber", "green"]))
            v = TUBES[colour] * 16
            e = base - f * wide / 2 - d * .2
            w.face([e + UP * (p[2] - 2), e + UP * h, e + UP * h + f * .9, e + UP * (p[2] - 2) + f * .9][::side], [(8, v + 14), (120, v + 14), (120, v + 2), (8, v + 2)][::side], "tubes", GLOW | BOTH, ALWAYS, tag)
        if rng.random() < screens:                               # a screen that turns its face to whoever comes
            name, colour = (("screen_tape", (255, 80, 160)), ("screen_koi", (80, 150, 255)), ("screen_moon", (255, 214, 110)), ("screen_mile", (200, 110, 255)))[int(rng.integers(4))]
            size = float(rng.uniform(13, 17))
            m = p - f * (wide / 2 + 1.5) + d * (size / 2 - 3) + UP * (size / 2 + 4)
            look = unit(f * .95 + d * .25)
            r_ = np.cross(look, UP)
            panel(w, m, r_, UP, size, size, name, tag, GLOW, ALWAYS)
            w.lamp(main.place(s - wide / 2 - 8, side * 4, 11), colour, 0, 0, 20, 170, tag_of_(s - wide / 2 - 8), glow=False)


def tag_of_(s):
    return "road", main.name, round(np.floor(s / PIECE) * PIECE, 1)


avenue(-1, 4, at(-1, 330), 1, screens=.5)
avenue(1, 4, UP0 - 64, 2, screens=.5)
avenue(-1, at(120, 405, UP1 - 60), at(330, 405), 3, high=(8, 40))
avenue(1, at(170, 405, UP1 - 60), at(300, 405), 4, high=(8, 40))
avenue(-1, at(404, 330), at(380, 120), 5)
avenue(1, at(270, 60), at(270, -40), 6) if 0 else None
avenue(-1, at(330, 120), at(290, -170), 7)
avenue(-1, at(330, -220), at(20, -480), 8)
avenue(1, at(328, -240), at(310, -430), 9, high=(24, 60))
avenue(1, at(250, -480), at(90, -480), 10, high=(24, 60))
avenue(-1, at(0, -440, 1500), main.length - 4, 11)

# The tower one winds up round: a round thing of light, higher than everything else.
for k in range(12):
    a, b = 2 * np.pi * k / 12, 2 * np.pi * (k + 1) / 12
    c = np.array([75.0, 330.0, 0])
    p, q = c + 46 * np.array([np.cos(a), np.sin(a), 0]), c + 46 * np.array([np.cos(b), np.sin(b), 0])
    panel(w, (p + q) / 2 + UP * 60, unit(q - p), UP, np.linalg.norm(q - p) + .1, 120, "glass_violet" if k % 2 else "glass_teal", ("needle", k // 3), WINDOWS, ALWAYS, (192, 1280))
    for h, colour in ((34, "cyan"), (48, "pink"), (62, "violet"), (76, "amber"), (90, "cyan"), (104, "pink")):
        v = TUBES[colour] * 16
        o = unit((p + q) / 2 - c) * .4
        w.face([p + o + UP * h, p + o + UP * (h + 1.6), q + o + UP * (h + 1.6), q + o + UP * h][::-1], [(8, v + 14), (8, v + 2), (120, v + 2), (120, v + 14)], "tubes", GLOW | BOTH, ALWAYS, ("needle ring", k // 4, int(h > 60)))
for yaw, name in ((-90, "screen_mile"), (0, "screen_tape"), (90, "screen_moon"), (180, "screen_koi")):
    a = np.radians(yaw)
    out = np.array([np.cos(a), np.sin(a), 0])
    panel(w, np.array([75.0, 330, 0]) + out * 47.5 + UP * (31 if yaw != -90 else 40), np.cross(UP, out), UP, 26, 26, name, ("needle screen", yaw), GLOW, ALWAYS)

# The house beside which one leaps down; on the other side are the roofs.
p, f, u, d = main.frame(LEAP + 22)
q = p - d * 25
block(q[0], q[1], 26, 44, p[2] + 24, "glass_teal", crown="amber")
# Under the way over the roofs there have to be roofs.
for s, x, a, b in ((72, 4, 13, 44), (122, 3, 22, 26), (176, 0, 26, 26)):
    q = roofs.place(s, x, -3)
    f = roofs.line.at(s)[1]
    yaw = np.degrees(np.arctan2(f[1], f[0])) - 90
    r_ = np.radians(yaw)
    e, n = np.array([np.cos(r_), np.sin(r_), 0]), np.array([-np.sin(r_), np.cos(r_), 0])
    block(q[0], q[1], a, b, q[2] - .4, "block_" + "ace"[int(s) % 3], yaw=yaw)
    panel(w, q - UP * .35, e, n, a, b, "block_roof", ("roof", s), 0, ALWAYS, (16 * a, 16 * b))

# --- light ---
HOT, COLD, WARM = (255, 70, 160), (60, 180, 255), (255, 170, 90)
spots(w, main, 0, MILE1, (HOT, COLD, (170, 100, 255)), every=60, high=11, reach=22, power=170, side=4)
spots(w, main, UP0, LEAP, (WARM, COLD, HOT), every=52, high=10, reach=21, power=150, side=4)
spots(w, main, LEAP + 44, main.length, (COLD, HOT, WARM), every=60, high=11, reach=22, power=170, side=4)
spots(w, roofs, 10, R0, (WARM,), every=46, high=9, reach=18, power=110, side=1)
for k, s in enumerate(np.arange(UP0 + 10, UP1 + 30, 44)):
    arch(w, main, s, ("cyan", "pink", "violet", "amber")[k % 4], high=7.6, thick=.55)
for s in (C0 - 62, C0 - 36, C0 - 10):
    arch(w, main, s, "amber", high=8, thick=.5)
for k, s in enumerate(np.arange(24, main.length, 30)):
    if MILE1 < s < UP1 + 20 or LEAP < s < LEAP + 44:
        continue
    for side in (-1, 1):
        w.lamp(main.place(s, side * 10.6, 7), ((90, 200, 255), (255, 90, 170))[side > 0], .5, LAMP_ROW, 10, 0, tag_of_(s))
for x, y, side, a in ((0, 340, -1, 0), (404, 380, -1, 0), (395, 138, -1, 0), (286, 112, 1, 0), (320, -460, -1, 0), (22, -470, -1, 1500)):
    arrows(w, main, at(x, y, a), side, many=4, gap=13)

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -10), np.full(2, .03)], np.c_[np.full(2, 10), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["screen_mile", "screen_tape", "screen_koi"], wide=5, high=5, bottom=7)
for a, b in ((LINE - 100, LINE + 40), (at(404, 180), at(400, 130)), (at(330, -280), at(330, -370)),):
    crowd(w, main, -1, a, b)
    crowd(w, main, 1, a, b)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, C0, roofs, often=35)
way_sign(w, main, C0, roofs)
lip_marks(w, main, LEAP, half=10.0)
lip_marks(w, roofs, R0, half=4.0)
for r_, s, tex in ((main, LEAP + .3, "concrete"), (main, LEAP + 43.7, "leap_lip"), (roofs, R0 + .3, "concrete"), (roofs, R0 + 39.7, "leap_lip")):
    end_face(w, r_, s, 2.3, tex, flags=GLOW if tex == "leap_lip" else 0)       # the far edge shines: there one has to get to
w.thing("area", main, MILE0 + 4, name="mile_begins")
w.thing("area", main, MILE1, name="mile_ends")
pad(w, main, UP0 + 90, 5)
pad(w, main, UP0 + 250, -5)
pad(w, main, LEAP - 40, 0, wide=6)
pad(w, main, at(330, -290), 5)
pad(w, main, at(160, -480), -5)
pad(w, roofs, 60, 0)
tapes(w, main, at(0, -60), 0, step=4)
tapes(w, main, at(260, 405), 0, step=4)
tapes(w, main, at(336, 120), 0, step=4)
tapes(w, main, at(330, -370), 0, step=4)
bulbs(w, main, at(0, -150), -6, 6)
bulbs(w, main, at(0, 150), 6, -6)
bulbs(w, main, UP0 + 60, 7, 7)
bulbs(w, main, UP0 + 330, 7.5, 7.5)
bulbs(w, main, at(396, 392), 7, 7.5)
bulbs(w, main, at(398, 134), 7, 7.5)
bulbs(w, main, at(278, 108), -7, -7.5)
bulbs(w, main, at(300, -200), -5, -7)
bulbs(w, main, at(312, -456), 7, 7.5)
bulbs(w, main, at(24, -464, 1500), 7, 7.5)
bulbs(w, roofs, 110, 0, 0)
w.write("build/gp_mile.raw")
