"""ICE TUNNEL: a run for sledges through a glacier, driven with cars.

From the starting house on the snow, under northern lights, into the mouth of the glacier. The run is a trough: its sides
rise so high that one drives on the walls, and wherever the ice is thin the day shines through it. A hall with a loop
in it, a wall over an abyss outside, then the great hall: another loop, a frozen lake, crystals, and icicles as long as
a bus that come down (gp_ice.c). In the last lap the whole roof seems to come down.
"""
import numpy as np
from kit import *
from kit.path import joined, level_line
from kit.town import apart, UP

w = World("gp_ice", horizon=4, dusk=(200, 16), dawn=(20, 30), seed=5, rich=80, visibility=620)
bumps = noise(3, 120.0, 3)

# --- the road: with the clock, one piece, its end joined to its beginning ---
line = w.build([(20, 0, 44), (450, 0, 42, 84), (450, -184, 31, 70), (640, -184, 24), (668, -184, 24), ("loop", 33, 22),
                (846, -206, 23, 72), (846, -372, 18, 72), (400, -372, 16), (352, -372, 16), ("loop", 31, 22),
                (150, -350, 16, 58), (150, -206, 22, 58), (-130, -206, 32, 80), (-130, 0, 43, 72), (-20, 0, 44)], None, 9.0, None, None)
end = line.at(line.length)
line = joined([line, level_line([tuple(end[0]), (20, 0, 44)])]) if np.linalg.norm(end[0] - [20, 0, 44]) > 1 else line
main = w.road("Run", line, width=18, lanes=1, ground="steel", sides=("wall", "wall"))
w.tie(main.at(0).into(0), main, 1)
at = lambda x, y, a=0.0: near(main, x, y, a)
leap(w, main, at(112, -206), gap=26, high=1.5, ramp=28)          # over the frozen lake,
hump(w, main, at(-130, -72), high=1.8, down=30, ramp=30)         # and out of the glacier into the night
LAKE = at(112, -206)
L1 = at(668, -184)                                               # the loops: from where to where
L1e = L1 + 2 * np.pi * 33 * .875
L2 = at(352, -372)
L2e = L2 + 2 * np.pi * 31 * .875
IN = at(450, -96)                                                # the mouth of the glacier,
A0, A1 = at(606, -184), at(784, -206)                            # the first hall,
OUT = at(838, -338)                                              # out onto the wall over the abyss,
B0, B1 = at(398, -372), at(-40, -206)                            # the great hall,
UPP = at(-130, -96)                                              # and out for good
main.bank(at(790, -372), at(420, -372), -52, 60)
C0, C1 = at(386, -372), at(200, -350, L2e)
drift = w.road("Drift", [main.at(C0).out(-13), (340, -404, 16, 30), (262, -404, 17, 34), main.at(C1).into(-13)], width=8, lanes=1, ground="snow", sides=("wall", "wall"))
drift.ground("sand", 24, drift.length - 24)                      # deep snow, round the loop
RAD = 11.0                                                       # of the trough
for a, b in ((IN - 10, A0 - 6), (A1 + 8, OUT + 6), (B1 + 6, UPP + 10)):
    main.curl(a, b, RAD, 26)
main.free.append((0, main.length, "glacier"))
drift.free.append((0, drift.length, "glacier"))
LINE = at(150, 0)
print("loops", L1, L1e, L2, L2e, "in", IN, A0, A1, "out", OUT, "hall", B0, B1, "out", UPP, "lap", main.length, "line", LINE)

# --- the run ---
w.style = 0


def paveds(a, b, straight=16.0):
    """The run in pieces as long as its bends and its trough allow."""
    for lo, hi in pieces(main, a, b):
        r_ = turning(main, lo, hi)
        n = max(1, int(np.ceil(max(main.curvature(np.linspace(lo, hi, 9)).max() * 18, .001) / np.radians(26))))
        x = np.linspace(-9, 9, n + 1)
        for layer, long in ((NEAR, min(straight, np.sqrt(8 * r_ * .16))), (FAR, min(48, np.sqrt(8 * r_ * 1.2)))):
            s = steps(lo, hi, long)
            for i in range(n):
                m = len(s)
                strip(w, main, s, np.c_[np.full(m, x[i]), np.zeros(m)], np.c_[np.full(m, x[i + 1]), np.zeros(m)], "ice_run", ROAD, layer, ("road", main.name, round(lo, 1)), size=(18.0 / n if n < 3 else 6.0, 6.0))


paveds(0, LAKE)
paveds(LAKE + 26, main.length)
for lo, hi in pieces(drift, 0, drift.length):
    q = steps(lo, hi, 12)
    strip(w, drift, q, np.c_[-drift.halves(q)[0], np.zeros(len(q))], np.c_[drift.halves(q)[1], np.zeros(len(q))], "snow_field", ROAD | GLOW, ALWAYS, ("road", drift.name, round(lo, 1)), size=(12, 12))
for side in (-1, 1):
    for a, b in ((0, C0 - 60 if side < 0 else LAKE), (C0 + 4, C1 - 34) if side < 0 else (0, 0), (C1 + 84, LAKE) if side < 0 else (0, 0), (LAKE + 26, main.length)):
        if b > a:
            border(w, main, side, a, b, "wall_storm", step=10)
    border(w, drift, side, 28, drift.length - 28, "leap_lip", cover=2)


# --- ice all round ---
RING = [(8.6, 4.4), (10.4, 8.0), (6.6, 11.6), (0.0, 12.8), (-6.6, 11.6), (-10.4, 8.0), (-8.6, 4.4)]


def place(s, x, h):
    """A place beside the straight cross-section, however much the trough is bent there."""
    p, f, u, d = main.line.at(s)
    return p + d * x + u * h


def vault(a, b, thin=()):
    """The roof of the tunnel. `thin`: stretches where the day comes through the ice."""
    for lo, hi in pieces(main, a, b):
        r_ = turning(main, lo, hi)
        for layer, long in ((NEAR, min(16.0, np.sqrt(8 * r_ * .6))), (FAR, min(48.0, np.sqrt(8 * r_ * 2.4)))):
            s = steps(lo, hi, long)
            for i in range(len(s) - 1):
                day = any(p <= (s[i] + s[i + 1]) / 2 <= q for p, q in thin)
                for k, ((x0, h0), (x1, h1)) in enumerate(zip(RING, RING[1:])):
                    q = [place(s[i], x0, h0), place(s[i], x1, h1), place(s[i + 1], x1, h1), place(s[i + 1], x0, h0)]
                    u0, u1 = s[i] * 128 / 12, s[i + 1] * 128 / 12
                    v = k * 40
                    w.face(q, [(u0, v), (u0, v + 40), (u1, v + 40), (u1, v)], "ice_day" if day and k in (0, 1, 4, 5) or day and k in (2, 3) else "ice_deep", BOTH, layer, ("vault", round(lo)))
    main.room("tunnel", a, b)


def mouth(s, ahead, wide, high, low=-6.0, tex="ice_deep", lean=0.0, left=9.0):
    """The wall round an end of the tunnel, seen by whoever looks along the road (1) or against it (-1)."""
    inner = [(9.0, -.5), *RING[:-1], (-max(left, 8.6), 4.4), (-left, -.5)]
    outer = [(wide, low), (wide, high * .45), (wide * .8, high * .8), (wide * .4, high), (0, high), (-wide * .4, high), (-wide * .8, high * .8), (-wide, high * .45), (-wide, low)]
    for i in range(len(inner) - 1):
        q = [place(s, *inner[i]), place(s, *outer[i]), place(s, *outer[i + 1]), place(s, *inner[i + 1])]
        t = [(x * 10.7, -h * 10.7) for x, h in (inner[i], outer[i], outer[i + 1], inner[i + 1])]
        if ahead < 0:
            q, t = q[::-1], t[::-1]
        w.face(q, t, tex, 0, ALWAYS, ("mouth", round(s)))
    p, f, u, d = main.line.at(s)
    ring = [place(s - ahead * .1, x * 1.01, h * 1.01) for x, h in RING]
    for a, b in zip(ring, ring[1:]):                             # an edge of light round the hole
        m = unit(np.cross(b - a, f)) * .35
        v = TUBES["cyan"] * 16
        w.face([a - m, a + m, b + m, b - m], [(8, v + 14), (8, v + 2), (120, v + 2), (120, v + 14)], "tubes", BOTH | GLOW, ALWAYS, ("mouth", round(s)))


w.style = 0
vault(IN, A0, thin=[(IN, IN + 30), (at(468, -160), at(528, -184))])
vault(A1, OUT, thin=[(at(822, -214), at(846, -290)), (OUT - 24, OUT)])
vault(B1, UPP, thin=[(at(-110, -196), UPP)])
mouth(IN, 1, 90, 60, -40, "ice_day")
mouth(OUT, -1, 60, 44, -40, "ice_day")
mouth(UPP, -1, 80, 50, -40, "ice_day")


def hall(name, x0, y0, x1, y1, z0, z1, windows, floor="ice_deep"):
    """A room in the ice: walls that lean inwards, a roof, a floor. `windows`: which parts of the walls the day comes through."""
    c = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    m = np.array([(x0 + x1) / 2, (y0 + y1) / 2])
    top = [tuple(m + (np.array(p) - m) * .9) for p in c]
    n_side = 0
    for k in range(4):
        p, q, p1, q1 = np.array(c[k]), np.array(c[(k + 1) % 4]), np.array(top[k]), np.array(top[(k + 1) % 4])
        n = max(1, round(np.linalg.norm(q - p) / 34))
        for i in range(n):
            a, b = i / n, (i + 1) / n
            for j, (z, zz) in enumerate(((0, .55), (.55, 1))):
                P = lambda t, h: np.array([*((p + (q - p) * t) * (1 - h) + (p1 + (q1 - p1) * t) * h), z0 + (z1 - z0) * h])
                corners = [P(a, z), P(b, z), P(b, zz), P(a, zz)]
                mid = sum(corners) / 4
                if any(np.linalg.norm(mid[:2] - np.array(o)) < 24 and j == 0 for o in holes):
                    continue
                L = np.linalg.norm(q - p)
                uv = [(a * L * 10.7, 0), (b * L * 10.7, 0), (b * L * 10.7, -(z1 - z0) * .5 * 10.7), (a * L * 10.7, -(z1 - z0) * .5 * 10.7)]
                w.face(corners[::-1], uv[::-1], "ice_day" if j == 1 or (name, k, i) in windows else "ice_deep", BOTH, ALWAYS, (name, k, i // 2))
    t = [np.array([*p, z1]) for p in top]
    w.face(t[::-1], [(0, 0), (900, 0), (900, 700), (0, 700)], "ice_day", BOTH, ALWAYS, (name, "roof"))
    nx, ny = max(1, round((x1 - x0) / 60)), max(1, round((y1 - y0) / 60))
    for i in range(nx):
        for j in range(ny):
            a, b, e, g = x0 + (x1 - x0) * i / nx, x0 + (x1 - x0) * (i + 1) / nx, y0 + (y1 - y0) * j / ny, y0 + (y1 - y0) * (j + 1) / ny
            pave(w, [(a, e, z0), (a, g, z0), (b, g, z0), (b, e, z0)], floor, 14, 0, (name, "floor", i, j))


w.style = 15
holes = [tuple(main.line.at(s)[0][:2]) for s in (A0, A1)]
hall("one", *(main.line.at(A0)[0][0], -262), *(main.line.at(A1)[0][0], -122), 12, 96, {("one", 0, 1), ("one", 0, 3), ("one", 2, 2), ("one", 2, 4), ("one", 2, 0)})
holes = [tuple(main.line.at(s)[0][:2]) for s in (B0, B1)]
hall("two", main.line.at(B1)[0][0], -440, main.line.at(B0)[0][0], -130, 8, 88, {("two", 0, i) for i in (1, 4, 6, 9, 11)} | {("two", 2, i) for i in (0, 3, 5, 8, 10, 12)} | {("two", 1, 2), ("two", 3, 4)})
apart(w)
for s, way, wide, high in ((A0, -1, 40, 30), (A1, 1, 40, 30), (B0, -1, 40, 30), (B1, 1, 40, 30)):
    mouth(s, way, wide, high, -12, left=17.5 if s == B0 else 9.0)       # wider where the lane leaves for the snow

# --- light in the ice ---
DAY, DEEP, LILA = (190, 240, 255), (60, 150, 255), (170, 130, 255)
for k, s in enumerate(np.arange(IN + 12, UPP, 34)):
    if any(a - 6 < s < b + 6 for a, b in ((A0, A1), (OUT, B1))):
        continue
    w.lamp(place(s, 0, 9), (DAY, DEEP, LILA)[k % 3], 0, 0, 26, 52, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), glow=False)
for s0, s1 in ((A0, L1), (L1e, A1), (B0, L2), (L2e, B1)):
    for k, s in enumerate(np.arange(s0 + 10, s1, 40)):
        w.lamp(main.place(s, 0, 11), (DAY, LILA, DEEP)[k % 3], 0, 0, 25, 62, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), glow=False)
for a, b in ((L1, L1e), (L2, L2e)):                              # the loops, held by rings of light
    for k, s in enumerate(np.linspace(a + 6, b - 6, 9)):
        arch(w, main, s, ("cyan", "violet", "white")[k % 3], high=6.6, thick=.5)
        w.lamp(main.place(s, 0, 6), (DAY, LILA, DEEP)[k % 3], 0, 0, 21, 44, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), glow=False)
for s in np.arange(8, main.length, 32):
    for side in (-1, 1):
        w.lamp(main.place(s, side * 9.2, 1.2), (150, 225, 255), .28, LAMP_ROW, 8, 0, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))


# --- crystals, and pillars of ice between floor and roof ---
def crystal(x, y, z, wide, high, turn=0.0):
    cross(w, (x, y, z), wide, high, "crystal", ("crystal", int(x // 40), int(y // 40)), ALWAYS, turn, GLOW)


rng = np.random.default_rng(11)
P_ = np.concatenate([main.line.p[::8], drift.line.p[::8]])
for x0, y0, x1, y1, z, n in ((620, -254, 764, -134, 12, 18), (-20, -428, 384, -142, 8, 60)):
    for _ in range(n):
        x, y = rng.uniform(x0, x1), rng.uniform(y0, y1)
        d = np.hypot(P_[:, 0] - x, P_[:, 1] - y) + np.where(P_[:, 2] > z + 30, 60, 0)
        if d.min() > 16:
            k = rng.uniform(.7, 1.7)
            crystal(x, y, z - .5, 9 * k, 11 * k, rng.uniform(0, 90))
for x, y in ((60, -300), (210, -260), (250, -420), (90, -400), (0, -300)):
    for a in (0, 90):
        e = np.array([np.cos(np.radians(a)), np.sin(np.radians(a)), 0])
        panel(w, (x, y, 48), e, UP, 12, 84, "ice_day", ("pillar", x), BOTH, ALWAYS, (128, 896))

# --- outside: snow, a starting house, people, northern lights ---
w.style = 15


def snow(x, y):
    x, y = np.asarray(x, float), np.asarray(y, float)
    h = 40 + bumps(x, y) * 5 - .5 * np.clip(-60 - y, 0, 60)
    return h


for (a, b) in ((0, IN), (UPP, main.length)):
    for side in (-1, 1):
        beside(w, main, side, [("snow_field", 26, 1.5, 12), ("snow_field", 60, 9, 12)], a, b, step=24, far=48)
apart(w)
for side in (-1, 1):
    crowd(w, main, side, at(70, 0), at(230, 0), pictures=("crowd_night_a", "crowd_rain"))
    banners(w, main, side, at(236, 0), IN - 60, every=17)
    banners(w, main, side, UPP + 20, main.length - 10, every=17)
for s in (at(60, 0), at(100, 0), at(200, 0), at(260, 0), main.length - 60):
    pennants(w, main, s)
for k in range(7):                                               # a curtain of light over the snow
    a0, a1 = np.radians(20 + k * 23), np.radians(20 + (k + 1) * 23)
    p, q = (np.array([120 + 520 * np.cos(a), -40 + 520 * np.sin(a), 0]) for a in (a0, a1))
    w.face([p + UP * 95, p + UP * 290, q + UP * 290, q + UP * 95], [(0, 128), (0, 0), (128, 0), (128, 128)], "aurora", CLEAR | BOTH | GLOW, ALWAYS, ("aurora", k))

# --- the wall over the abyss: ice above it, nothing below ---
E0, E1 = OUT + 4, B0 - 30
for lo, hi in pieces(main, E0, E1):
    s = steps(lo, hi, 24)
    for i in range(len(s) - 1):
        for h0, h1, x0, x1 in ((-1, 14, 18, 21), (14, 34, 19, 27)):
            p0, p1 = (main.line.at(q)[0] for q in (s[i], s[i + 1]))
            n = np.array([0, 1.0, 0])
            q = [p0 + n * x0 + UP * h0, p0 + n * x1 + UP * h1, p1 + n * x1 + UP * h1, p1 + n * x0 + UP * h0]
            w.face(q, [(s[i] * 10.7, -h0 * 10.7), (s[i] * 10.7, -h1 * 10.7), (s[i + 1] * 10.7, -h1 * 10.7), (s[i + 1] * 10.7, -h0 * 10.7)], "ice_day", BOTH, ALWAYS, ("cliff", round(lo)))
for s in np.arange(E0 + 20, E1, 40):
    arch(w, main, s, "white", high=7, thick=.4)

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -9), np.full(2, .03)], np.c_[np.full(2, 9), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_c", "board_ads_a"], wide=7, high=3, bottom=6.2)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
cut(w, main, C0, drift, often=40)
way_sign(w, main, C0, drift, warn=0)                             # the road leans too much before it for the small one
lip_marks(w, main, LAKE, half=9.0)
# Through the great hall the run lies on a dam of ice, which breaks off at the lake.
for s in (LAKE + .3, LAKE + 25.7):
    end_face(w, main, s, 14, "ice_deep")
for side in (-1, 1):
    for a, b in ((L2e + 14, LAKE), (LAKE + 26, B1 - 2)):
        beside(w, main, side, [("ice_deep", 2.2, -14, 12)], a, b, step=16, far=48, flags=BOTH)
for s in (40, drift.length - 60):
    pad(w, drift, s, 0, wide=4)
w.thing("start", main, LINE - 60, p=(0,))
for k, (x, y, a, side) in enumerate(((250, -350, L2e, -4), (196, -350, L2e, 4), (150, -270, 0, 0), (66, -206, 0, -4.5), (34, -206, 0, 4), (2, -206, 0, 0))):
    w.thing("area", main, at(x, y, a), side, name=f"icicle_{k}")
for s, x in ((L1 - 26, 0), (L2 - 10, 0), (at(548, -184), -5), (at(846, -270), 5), (at(640, -372), 0), (at(-126, -150), 4)):
    pad(w, main, s, x, wide=5)
tapes(w, main, at(330, 0), 0)
tapes(w, main, at(808, -206), 0)
tapes(w, main, at(230, -350, L2e), 0)
tapes(w, main, at(-90, -206), 0)
bulbs(w, main, at(434, -28), -6, -6.5)
bulbs(w, main, at(462, -164), 6, 6.5)
bulbs(w, main, at(570, -184), 0, 6)
bulbs(w, main, at(838, -230), -6, -6.5)
bulbs(w, main, at(828, -360), -6, -6.5)
bulbs(w, main, at(560, -372), -4, 4)
bulbs(w, main, at(158, -326), -6, -6.5)
bulbs(w, main, at(140, -216), 6, 6.5)
bulbs(w, main, at(-118, -186), -6, -6.5)
bulbs(w, main, at(-120, -16), -6, -6.5)
w.write("build/gp_ice.raw")
