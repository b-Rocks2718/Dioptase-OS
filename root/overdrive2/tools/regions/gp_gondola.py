"""GONDOLA, the second track of the SNOW CUP: a white morning above a sea of clouds.

From the terrace of the summit through its glass hall, and then there is no ground any more: one leaps from roof to roof
of five cabins as large as houses, which hang over the clouds one behind the other. On the other side down through a
wood, one drift after the other, through a hollow tree that fell there; along the edge of the clouds over a wooden
trestle, and up again.

Short cut: the run of the bobsleds straight through the wood, ice, with walls that carry. In the last lap the great cabin
that hung before the upper cable has gone, and one can drive on the cable itself, from tower to tower, as wide as a table
and with nothing on either side (gp_gondola.c).
"""
import numpy as np
from kit import *
from kit.street import _panel

w = World("gp_gondola", horizon=4, dusk=(214, 40), dawn=(60, 20), rich=72, visibility=560)
bumps = noise(31, 130.0, 3)
fine = noise(33, 36.0, 2)
Z = np.array([0, 0, 1.0])
CLOUD = 6.0                                                      # where the clouds lie

main = circuit(w, "Terrace", [(0, -130), (0, 236, 56), (636, 236, 58), (636, 70, 52), (526, 70, 52), (526, -70, 52), (660, -70, 52), (660, -220, 52), (550, -220, 52), (550, -392, 58), (400, -392, 130), (270, -350, 120), (140, -392, 130),
                              (0, -392, 60)],
               [(0, -130, 70), (0, 180, 73), (120, 236, 73), (500, 236, 60), (636, 150, 54), (580, 70, 49), (526, 0, 44), (594, -70, 38), (660, -145, 33), (604, -220, 28), (550, -310, 21),
                (420, -392, 17), (270, -350, 21), (140, -392, 25), (0, -330, 36)], width=15, lanes=3, ground="wet", sides=("wall", "wall"))
LINE = near(main, 0, 20)
A0, A1 = near(main, 70, 236), near(main, 128, 236)                # the summit station
B0, B1 = near(main, 476, 236), near(main, 548, 236)               # and the one on the other side
PITCH, GAP = (B0 - A1) / 6.0, 15.0
ROOFS = []                                                       # the roofs: from, to
at = A1
for k in range(6):                                               # six gaps, five cabins
    lip = near(main, 128 + (476 - 128) / 6 * (k + 1) - GAP, 236) if k < 5 else B0 - GAP
    lip = A1 + PITCH * k + (0 if k == 0 else PITCH - GAP) if 0 else (A1 if k == 0 else A1 + GAP + (PITCH) * k - GAP)
    leap(w, main, lip, gap=GAP, high=.75, ramp=15)
    if k:
        ROOFS.append((at + GAP, lip))
    at = lip
B0 = at + GAP
main.ground("steel", A1 + 1, B0 - 1)
for a, b in ROOFS:
    main.ground("steel", a, b).side(0, "drop", a - 2, b + 2)
for a in [A1] + [b for a, b in ROOFS]:
    main.ground("nothing", a, a + GAP)
main.side(0, "drop", A1, B0)

# The run of the bobsleds: straight on where the road begins to wind.
S0, S1 = near(main, 636, 150), near(main, 660, -196)
sled = way(w, "Bob", [main.at(S0).out(-12), (650, 60, 47, 60), (676, 0, 43, 60), (672, -120, 33.5, 80), main.at(S1).into(-12)], width=9, lanes=1, ground="ice", sides=("wall", "wall"), bank=0)
sled.curl(34, sled.length - 34, 9.0, 24)
# On the cable: from the roof of the one station to the other.
K0, K1 = near(main, 22, 236), near(main, 600, 226)
z0, z1 = float(main.line.at(K0)[0][2]), float(main.line.at(K1)[0][2])
cable = way(w, "Cable", [main.at(near(main, 0, 168)).out(-10.75), (-10.75, 208, 74, 30), (30, 262, 78, 40), (110, 262, 86, 80), (300, 262, 76, 200), (520, 262, 66, 80), (604, 250, 56, 50), main.at(near(main, 636, 176)).into(-10.75)],
            width=6.5, lanes=1, ground="steel", sides=("drop", "drop"), bank=0)
C0, C1 = near(cable, 96, 262) if 0 else near(cable, 96, 262), near(cable, 540, 262)
E0, E1 = near(main, 420, -392), near(main, 130, -392)             # the trestle, and a piece that is missing in its middle
TGAP = near(main, 284, -356)
leap(w, main, TGAP, gap=18, high=1.5, ramp=30)
H0, H1 = near(main, 526, 40), near(main, 526, -36)                # the hollow tree

# --- mountains out of the clouds ---
MAIN = main.line.p[::8]


def ground(x, y):
    """Under the clouds nearly everywhere; ridges that carry the road, a peak behind each station."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    fx, fy = np.atleast_1d(x).ravel(), np.atleast_1d(y).ravel()
    gap = np.full(fx.shape, 1e9)
    z = np.zeros(fx.shape)
    for k in range(0, len(fx), 4096):
        d = np.hypot(fx[k:k + 4096, None] - MAIN[:, 0], fy[k:k + 4096, None] - MAIN[:, 1])
        j = d.argmin(1)
        gap[k:k + 4096], z[k:k + 4096] = d.min(1), MAIN[j, 2]
    h = z + 1 - np.clip(gap - 24, 0, 400) * .62 + bumps(fx, fy) * 5 + fine(fx, fy) * 1.2
    west = 150 * np.clip(1.15 - np.hypot(fx + 150, (fy - 60) * .7) / 175, 0, 1)
    east = 170 * np.clip(1.15 - np.hypot(fx - 840, (fy - 60) * .62) / 200, 0, 1)
    wood = 26 * np.clip(1.2 - np.hypot(fx - 610, (fy + 60) * .6) / 90, 0, 1)
    h = np.maximum(h, np.maximum(west, east) - 10 + CLOUD + bumps(fx, fy) * 9)
    over = np.clip(1.4 - np.abs(fx - 305) / 150, 0, 1) * np.clip((fy - 90) / 60, 0, 1)       # the valley under the cabins
    south = np.clip(1.6 - np.abs(fx - 285) / 110, 0, 1) * np.clip((-fy - 330) / 30, 0, 1)
    h = h + wood - 150 * np.maximum(over, south * .6)
    return h.reshape(np.shape(x)) if np.shape(x) else float(h[0])


land = Land(w, ground, near=2.0, far=24.0)
main.free += [(A1 - 6, B0 + 4, "cabins"), (E1 if E1 < E0 else E0, max(E0, E1), "trestle"), (H0, H1, "tree")]
cable.free.append((near(cable, 60, 262), near(cable, 580, 256), "cable"))

# --- the road ---
DECK = [(0, A0, "noon"), (A0, A1, "noon")] + [(a, b, "steel_deck") for a, b in ROOFS] + [(B0, B1, "noon"), (B1, min(E0, E1), "winter"), (min(E0, E1), TGAP, "wood_deck"), (TGAP + 18, max(E0, E1), "wood_deck"),
                                                                                       (max(E0, E1), near(main, 0, -300), "winter"), (near(main, 0, -300), main.length, "noon")]
for a, b, kind in DECK:
    paved(w, main, a, b, kind=kind)
for a, b in [(A1 - 1.6, 1)] + [(q - 1.6, 1) for p_, q in ROOFS] + [(p_, 0) for p_, q in ROOFS] + [(B0, 0)]:      # where a roof ends one sees from afar
    s = np.array([a, a + 1.6])
    strip(w, main, s, np.c_[np.full(2, -7.5), np.full(2, .04)], np.c_[np.full(2, 7.5), np.full(2, .04)], "leap_lip", GLOW if b else 0, ALWAYS, ("lip", int(a)), size=(2.0, 2.0))
paved(w, sled, 0, None, kind="ice", most=9.0)
paved(w, cable, 0, 62, kind="winter")
paved(w, cable, 62, None, kind="steel_deck", most=14.0)


def snowbank(r, side, a, b, high=1.5):
    """1 / 1. The cut edge of the snow."""
    for s0, s1 in pieces(r, a, b):
        tag = ("road", r.name, round(s0, 1))
        k = turning(r, s0, s1)
        e = next(q for q in r.edges() if q[0] - 1e-6 <= (s0 + s1) / 2 <= q[1] + 1e-6)
        for layer, long in ((NEAR, min(16, np.sqrt(8 * k * .5))), (FAR, min(40, np.sqrt(8 * k * 2.2)))):
            s = steps(s0, s1, long)
            x = side * (np.array(r.halves(s, e)[int(side > 0)]) + .1)
            lo, hi = r.place(s, x, np.full(len(s), -.15)), r.place(s, x + side * .5, np.full(len(s), high))
            for i in range(len(s) - 1):
                u0, u1 = s[i] * 16 % 128, s[i] * 16 % 128 + (s[i + 1] - s[i]) * 16
                c, t = [lo[i], hi[i], hi[i + 1], lo[i + 1]], [(u0, 128), (u0, 0), (u1, 0), (u1, 128)]
                w.face(c[::-side], t[::-side], "snow_bank", BOTH, layer, tag)


def spans(a, b, *holes):
    for lo, hi in sorted(holes):
        if lo > a:
            yield a, min(lo, b)
        a = max(a, hi)
    if b > a:
        yield a, b


K_OUT, K_IN = near(main, 0, 168), near(main, 636, 176)
CLOSED = [(A0, B1), (min(E0, E1), max(E0, E1)), (H0, H1)]
for a, b in spans(0, main.length, *CLOSED):
    snowbank(main, 1, a, b)
for a, b in spans(0, main.length, *CLOSED, (K_OUT - 70, K_OUT + 34), (K_IN - 30, K_IN + 40), (S0 - 40, S0 + 34), (S1 - 30, S1 + 36)):
    snowbank(main, -1, a, b)
for side in (-1, 1):
    snowbank(sled, side, 30, sled.length - 30, high=.6)

# --- the two stations ---
def station_hall(a, b, name):
    """A hall of glass over the road, a roof that stands out, the name in light."""
    for s0, s1 in pieces(main, a, b):
        s = steps(s0, s1, 14.0)
        n = len(s)
        tag = ("hall", name)
        for side in (-1, 1):
            strip(w, main, s, *((np.c_[np.full(n, 9.0), np.full(n, 0)], np.c_[np.full(n, 9.0), np.full(n, 9.0)]) if side > 0 else (np.c_[np.full(n, -9.0), np.full(n, 9.0)], np.c_[np.full(n, -9.0), np.full(n, 0)])), "summit_glass", BOTH, ALWAYS, tag, size=(9.0, 9.0))
        strip(w, main, s, np.c_[np.full(n, 12.0), np.full(n, 9.0)], np.c_[np.full(n, -12.0), np.full(n, 9.0)], "station_roof", BOTH | GLOW, ALWAYS, tag, size=(8, 8))
        strip(w, main, s, np.c_[np.full(n, -12.0), np.full(n, 10.4)], np.c_[np.full(n, 12.0), np.full(n, 10.4)], "snow_field", 0, ALWAYS, tag, size=(12, 12))
    for s, way_ in ((a, 1), (b, -1)):
        c = [main.place(s, x, h) for x, h in ((-12, 9.0), (-12, 11.6), (12, 11.6), (12, 9.0))]
        w.face(c, [(0, 24), (0, 0), (224, 0), (224, 24)], "station_edge", BOTH, ALWAYS, ("hall", name))
    for s in np.arange(a + 8, b, 16.0):
        w.lamp(main.place(s, 0, 7.0), (255, 236, 200), .5, LAMP_ROW, 24, 60, ("hall", name))
    main.room("hall", a, b).side(0, "wall", a, b)


station_hall(A0, A1 - 2, "a")
station_hall(B0 + 4, B1, "b")
for a, b in ((A1 - 2, A1), (B0, B0 + 4)):
    main.side(0, "wall", a, b)
for s, up_ in ((A1, 0), (B0, 0)):                                # the lips of both halls: a sheer wall down into the clouds
    c = [main.place(s, x, h) for x, h in ((-9, -60), (-9, -.1), (9, -.1), (9, -60))]
    w.face(c if s == B0 else c[::-1], [(0, 480), (0, 0), (144, 0), (144, 480)], "rock_black", BOTH, ALWAYS, ("cliff", int(s)))

# --- the cabins ---
PAINT = ("cabin_red", "cabin_yellow", "cabin_blue")
HANG = 17.0                                                      # how high over the roofs the cables run
for k, (a, b) in enumerate(ROOFS):
    tag = ("cabin", k)
    p0, p1 = main.place(a), main.place(b)
    f = unit((p1 - p0) * [1, 1, 0])
    d = np.cross(f, Z)
    p1 = np.array([*p1[:2], p1[2] - .7])
    long = np.hypot(*(p1 - p0)[:2])
    W = 8.0
    tops = [p0 - d * W - Z * .12, p1 - d * W - Z * .12, p1 + d * W - Z * .12, p0 + d * W - Z * .12]
    low = [q - Z * 9.6 + (f * 1.5 if i in (0, 3) else -f * 1.5) for i, q in enumerate(tops)]
    n = 128 * max(1, round(long / 12))
    w.face([low[3], tops[3], tops[2], low[2]], [(0, 128), (0, 0), (n, 0), (n, 128)], PAINT[k % 3], 0, ALWAYS, tag)
    w.face([low[1], tops[1], tops[0], low[0]], [(0, 128), (0, 0), (n, 0), (n, 128)], PAINT[k % 3], 0, ALWAYS, tag)
    w.face([low[0], tops[0], tops[3], low[3]], [(0, 128), (0, 0), (170, 0), (170, 128)], PAINT[k % 3], 0, ALWAYS, tag)
    w.face([low[2], tops[2], tops[1], low[1]], [(0, 128), (0, 0), (170, 0), (170, 128)], PAINT[k % 3], 0, ALWAYS, tag)
    w.face(low[::-1], [(0, 0), (128, 0), (128, 256), (0, 256)], "tunnel_roof", 0, ALWAYS, tag)
    for side in (-1, 1):                                         # hazard stripes at the lips' sides, the arms, a lamp on each
        q = [p0 + d * side * 7.5, p1 + d * side * 7.5, p1 + d * side * 8.0 + Z * .02, p0 + d * side * 8.0 + Z * .02]
        w.face(q if side > 0 else q[::-1], [(0, 0), (n, 0), (n, 16), (0, 16)], "kerb", BOTH, ALWAYS, tag)
        mid = (p0 + p1) / 2 + d * side * 8.3
        for lean in (-1, 1):
            u, v = mid + f * lean * long * .3 - Z * 1.0, mid + f * lean * 2.0 + Z * HANG
            w.face([u - f * .5, v - f * .5, v + f * .5, u + f * .5], [(0, 128), (0, 0), (14, 0), (14, 128)], "crane_steel" if 0 else "pillar", BOTH, ALWAYS, tag)
        box(w, mid + Z * HANG, (7, 1.0, 1.4), f, "pillar", tag)
        for e, c in ((p0 + f * .5, (120, 255, 160)), (p1 - f * .5, (255, 90, 60))):
            w.lamp(e + d * side * 7.9 + Z * .5, c, .7, LAMP_BLINKS if c[0] > 200 else 0, 8, 0, tag)
TA, TB = main.place(A0 + 20), main.place(B1 - 20)
dy = np.array([0, 1.0, 0])


def rope(a, b, sag=0.0, parts=6, thick=.34, tag=("rope", 0)):
    """2 / 2 a part. A cable from one place to the other."""
    q = [a + (b - a) * t - Z * 4 * sag * t * (1 - t) for t in np.linspace(0, 1, parts + 1)]
    for u, v in zip(q, q[1:]):
        w.face([u - Z * thick / 2, u + Z * thick / 2, v + Z * thick / 2, v - Z * thick / 2], [(0, 8), (0, 0), (128, 0), (128, 8)], "tunnel_roof", BOTH, ALWAYS, tag)


for side in (-1, 1):
    rope(TA + dy * 8.3 * side + Z * (HANG + 2), TB + dy * 8.3 * side + Z * (HANG + 2), 3.0)
for s, x in ((A1 - 6, 9.6), (B0 + 6, 9.6)):                      # the towers that carry them
    for side in (-1, 1):
        q = main.place(s, side * x)
        for axis in ((1, 0, 0), (0, 1, 0)):
            _panel(w, q + Z * 12, axis, Z, 2.6, 26, "crane_steel", ("tower", int(s)), BOTH | CLEAR, ALWAYS if axis[1] else NEAR, (128, 1280))

# --- the cable that one can drive on: a broad steel band on two ropes, and the towers it leads over ---
for s0, s1 in pieces(cable, C0 - 30, C1 + 30):
    s = steps(s0, s1, 14.0)
    n = len(s)
    for side in (-1, 1):
        a, b = cable.place(s, side * 3.25, np.full(n, -.02)), cable.place(s, side * 3.25, np.full(n, -.8))
        for i in range(n - 1):
            w.face([a[i], a[i + 1], b[i + 1], b[i]], [(0, 0), (112, 0), (112, 24), (0, 24)], "kerb", BOTH, ALWAYS, ("band", int(s0)))
        strip(w, cable, s, *((np.c_[np.full(n, 2.8), np.full(n, .03)], np.c_[np.full(n, 3.25), np.full(n, .03)]) if side > 0 else (np.c_[np.full(n, -3.25), np.full(n, .03)], np.c_[np.full(n, -2.8), np.full(n, .03)])), "leap_lip", GLOW, ALWAYS, ("band", int(s0)), size=(2.0, 2.0))
for x in (100.0, 210.0, 320.0, 430.0, 536.0):
    s = near(cable, x, 262)
    q = cable.place(s)
    for side in (-1, 1):
        w.lamp(q + dy * side * 3.3 + Z * .5, (255, 200, 90), .7, 0, 9, 0, ("band", int(x)))
    foot = CLOUD - 12
    for side in (-1, 1):
        _panel(w, np.array([q[0], q[1] + side * 3.4, (q[2] + foot) / 2]), (0, 1, 0), Z, 3.0, q[2] - foot, "crane_steel", ("mast", int(x)), BOTH | CLEAR, ALWAYS, (128, 128 * round((q[2] - foot) / 4)))
        _panel(w, np.array([q[0], q[1] + side * 3.4, (q[2] + foot) / 2]), (1, 0, 0), Z, 3.0, q[2] - foot, "crane_steel", ("mast", int(x)), BOTH | CLEAR, NEAR, (128, 128 * round((q[2] - foot) / 4)))

# --- the clouds, the ground ---
w.style = 16
for x in np.arange(-560, 1360, 80.0):
    for y in np.arange(-840, 760, 80.0):
        q = [(x, y, CLOUD), (x, y + 80, CLOUD), (x + 80, y + 80, CLOUD), (x + 80, y, CLOUD)]
        if min(land.height(np.array([p[0] for p in q]), np.array([p[1] for p in q]))) > CLOUD + 5:
            continue
        w.face(q, [(p[0] * 1.6, -p[1] * 1.6) for p in q], "cloud_sea", GLOW, ALWAYS, ("clouds", int(x // 320), int(y // 320)))
w.style = 15
land.lay(lambda x, y, z, steep: "rock_black" if steep > .56 else "snow_field", reach=26.0, cell=lambda r, a, b: 14 if turning(r, a, b) < 60 else 24 if turning(r, a, b) < 120 else 36, mid_reach=60.0, far_cell=80.0, far_reach=260.0,
         skip=lambda x, y, z: z < CLOUD - 5, closed=True)
w.style = 0

# --- the wood ---
plants(w, land, "fir_snow", (7, 12), lambda x, y, z: x > 400 and -330 < y < 130 and fine(x, y) > -.45, 20, 36, 4, far=3)
plants(w, land, "fir_snow", (7, 12), lambda x, y, z: (x < 60 or y < -330) and fine(x, y) > .1, 5, 40, 5, far=3)
for k, s in enumerate(np.arange(near(main, 636, 60), near(main, 550, -330), 19.0)):     # trunks close by the road
    if H0 - 16 < s < H1 + 16:
        continue
    for side in (-1, 1):
        if (k + side) % 3 == 0 or side < 0 and (S1 - 40 < s < S1 + 44):
            continue
        q = main.place(s + side * 4, side * 10.2, -.6)
        if free_of(w, *q[:2], 1.4):
            cross(w, q + Z * 8, 2.0, 17, "bark", ("trunk", int(s // 60)), NEAR, 20)
            cross(w, q + Z * 6.0, 8.5, 15, "fir_snow", ("trunk", int(s // 60)), NEAR, 40, GLOW)
            _panel(w, q + Z * 11, unit(main.line.at(s)[3] * [1, 1, 0]), Z, 8.5, 15, "fir_snow", ("trunk", int(s // 60)), BOTH | CLEAR | GLOW, FAR)
# The hollow tree: it fell across the hill, and the road goes in at its root and out at its crown.
R = 9.2
main.side(0, "wall", H0, H1).room("hall", H0, H1)
n, BARK = 9, []
for s0, s1 in pieces(main, H0, H1):
    s = steps(s0, s1, 13.0)
    for i in range(len(s) - 1):
        for k in range(n - 1):
            t0, t1 = (np.pi * (-.12 + 1.24 * q / (n - 1)) for q in (k, k + 1))
            P = lambda q, t, r_: main.place(q, -np.cos(t) * r_, np.sin(t) * r_ * .96)
            w.face([P(s[i], t0, R), P(s[i], t1, R), P(s[i + 1], t1, R), P(s[i + 1], t0, R)], [(0, k * 40), (0, k * 40 + 40), (208, k * 40 + 40), (208, k * 40)], "hollow_tree", BOTH, ALWAYS, ("tree", 0))
            BARK.append(([P(s[i + 1], t0, R + 1.4), P(s[i + 1], t1, R + 1.4), P(s[i], t1, R + 1.4), P(s[i], t0, R + 1.4)], [(0, k * 60), (0, k * 60 + 60), (270, k * 60 + 60), (270, k * 60)]))
with zone(w, "bark", hide=[(H0 - 3, H1 + 4)]):                    # its outside, unless one is in it
    for c, t in BARK:
        w.face(c, t, "bark", BOTH, ALWAYS)
for s, way_ in ((H0, 1), (H1, -1)):
    for k in range(n - 1):
        t0, t1 = (np.pi * (-.12 + 1.24 * q / (n - 1)) for q in (k, k + 1))
        P = lambda t, r_, h=0: main.place(s, -np.cos(t) * r_, np.sin(t) * r_ * .96)
        w.face([P(t0, R), P(t0, R + 1.4), P(t1, R + 1.4), P(t1, R)], [(0, 0), (0, 30), (50, 30), (50, 0)], "hollow_tree", BOTH | GLOW, ALWAYS, ("tree", 1))
for s in np.arange(H0 + 10, H1, 20.0):
    w.lamp(main.place(s, 0, 7.0), (255, 200, 120), .6, LAMP_ROW, 22, 130, ("tree", 0))

# --- the trestle along the clouds ---
e0, e1 = min(E0, E1), max(E0, E1)
for side in (-1, 1):
    for a, b in ((e0, TGAP), (TGAP + 18, e1)):
        edge(w, main, side, a, b, verge=0)
main.side(0, "drop", TGAP - 1, TGAP + 19)
for s in np.arange(e0 + 8, e1, 16.0):
    if TGAP - 8 < s < TGAP + 26:
        continue
    q = main.place(s, 0, -.2)
    for side in (-1, 1):
        a, b = main.place(s - 8, side * 7.9, -.1), main.place(s + 8, side * 7.9, -.1)
        k = 128 * (q[2] - CLOUD + 6) / 16
        lo = lambda c: np.array([c[0], c[1], CLOUD - 6])
        c = [lo(a), a, b, lo(b)]
        w.face(c if side > 0 else c[::-1], [(0, k), (0, 0), (128, 0), (128, k)] if side > 0 else [(128, k), (128, 0), (0, 0), (0, k)], "trestle", BOTH | CLEAR, ALWAYS, ("trestle", int(s // 80)))

# --- people, boards, lights ---
people(w, main, 1, LINE - 90, LINE + 90, off=2.2, seed=3, gaps=.05)
people(w, main, -1, LINE - 60, LINE + 60, off=2.2, seed=4, gaps=.05)
people(w, main, 1, near(main, 636, 60), near(main, 600, 66), off=2.2, seed=5, gaps=0)
people(w, main, -1, near(main, 526, -56), near(main, 560, -72), off=2.2, seed=6, gaps=0)
people(w, main, -1, near(main, 550, -366), near(main, 490, -394), off=2.2, seed=7, gaps=0)
people(w, main, 1, near(main, 0, -300), near(main, 0, -180), off=2.2, seed=9, gaps=.3)
people(w, main, -1, near(main, 30, -392), near(main, -4, -340), off=2.2, seed=8, gaps=0)
for a, b, side in ((near(main, 0, 196), near(main, 44, 236), -1), (near(main, 600, 236), near(main, 636, 196), -1), (near(main, 534, 66) - 26, near(main, 534, 66) + 30, 1), (0, 1, -1) if 0 else (near(main, 532, -66) - 26, near(main, 532, -66) + 26, 1),
                   (near(main, 656, -74) - 24, near(main, 656, -74) + 26, -1), (near(main, 556, -214) - 26, near(main, 556, -214) + 28, 1), (near(main, 542, -384) - 30, near(main, 542, -384) + 30, -1), (near(main, 8, -384) - 30, near(main, 8, -384) + 30, -1)):
    bend_boards(w, main, a, b, side, off=1.7, every=11.0, size=2.6, bottom=1.6)
for s in (LINE - 60, LINE + 40, near(main, 636, 110), near(main, 660, -150), near(main, 550, -300), near(main, 0, -260)):
    pennants(w, main, s, high=6.8, tall=2.4)
banners(w, main, 1, near(main, 0, 110), near(main, 0, 180), every=12)
banners(w, main, 1, near(main, 130, -392), near(main, 50, -392), every=12)
for s in np.arange(near(main, 0, -310), near(main, 0, -170), 34.0):
    pennants(w, main, s, high=6.8, tall=2.4)
for k, (x, y, yaw) in enumerate(((-34, 60, 90), (-34, 20, 90), (-36, -30, 85), (32, -60, 90), (-22, -300, 90), (-23, -276, 90), (-22, -240, 92), (23, -286, 90), (22, -262, 88), (24, -222, 90), (-22, -204, 90))):
    z = float(land.height(x, y))
    cottage(w, (x, y, z), (13, 9), yaw, "chalet", 2, -6.0, .42, ("chalet", k), soil=land.height)

# --- the great cabin before the cable: gone in the last lap ---
w.group = "cable_shut"
q, f, u, d = cable.frame(40)
f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
for off, tex_, wide in ((0, "cabin_yellow", 9.0),):
    c = [q + f * 2 - d * 4.8 - Z * .2, q + f * 2 - d * 4.8 + Z * 7, q + f * 2 + d * 4.8 + Z * 7, q + f * 2 + d * 4.8 - Z * .2]
    w.face(c, [(0, 128), (0, 0), (110, 0), (110, 128)], tex_, BOTH, ALWAYS)
    for side in (-1, 1):
        c = [q + f * 2 + d * side * 4.8 - Z * .2, q + f * 2 + d * side * 4.8 + Z * 7, q + f * 18 + d * side * 4.8 + Z * 7, q + f * 18 + d * side * 4.8 - Z * .2]
        w.face(c, [(0, 128), (0, 0), (170, 0), (170, 128)], tex_, BOTH, ALWAYS)
    w.face([q + f * 2 - d * 4.8 + Z * 7, q + f * 18 - d * 4.8 + Z * 7, q + f * 18 + d * 4.8 + Z * 7, q + f * 2 + d * 4.8 + Z * 7], [(0, 0), (128, 0), (128, 80), (0, 80)], "snow_field", BOTH, ALWAYS)
w.group = None
shut_mouth(w, main, K_OUT, -1, "cable_shut", high=1.2)
way_sign(w, main, K_OUT, cable, gate="cable_shut")
way_sign(w, main, S0, sled)
w.block(cable, 42, 1.4, 0, 5.0, high=8, thing="cable_shut")
w.thing("gate", cable, 42, name="cable_shut", p=(0, 0))

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .03)], np.c_[np.full(2, 7.5), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=7, high=3, bottom=6.2)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, S0, sled, often=30)
cut(w, main, K_OUT, cable, often=1)
for name, x0, y0, z_, x1, y1, z1_ in (("cars_0", 20, 330, 118, 620, 330, 96), ("cars_1", 20, 344, 118, 620, 344, 96), ("cars_2", -20, -40, 130, 640, -120, 120)):
    w.thing("sound", place=(x0, y0, z_), name=name + "_a", p=(9, 1))
    w.thing("sound", place=(x1, y1, z1_), name=name + "_b", p=(9, 1))
pad(w, main, A1 - 24, 0, wide=5)
pad(w, main, near(main, 590, 70), 3.5)
pad(w, main, near(main, 660, -140), -3.5)
pad(w, main, TGAP - 30, 0, wide=5)
pad(w, main, near(main, 150, -390), -4)
pad(w, main, near(main, 0, -300), 0)
pad(w, sled, sled.length * .5, 0, wide=3)
for x in np.arange(56.0, 540.0, 44.0):
    pad(w, cable, near(cable, x, 262), 0, wide=3)
tapes(w, main, near(main, 0, 90), 0)
tapes(w, main, near(main, 636, 130), 0)
tapes(w, main, H1 + 22, 0)
tapes(w, main, near(main, 380, -392), 0)
for k, (a, b) in enumerate(ROOFS):                               # on each roof on another side
    bulbs(w, main, a + 9, (-4.5, 4.5, 0)[k % 3], many=4, step=5)
bulbs(w, main, near(main, 632, 90), -4, -5.4)
bulbs(w, main, H0 + 12, 0, 0, many=6, step=8)
bulbs(w, main, near(main, 652, -92), 4, 5.4)
bulbs(w, main, near(main, 552, -240), -4, -5.4)
bulbs(w, main, TGAP + 40, 5, -5, many=6, step=8)
bulbs(w, main, near(main, 6, -350), 4, 5.4)
bulbs(w, sled, 60, 0, 0)
for x in (118, 280, 442):                                        # as long as the way over the roofs, but full of lamps and cassettes
    bulbs(w, cable, near(cable, x, 262), 0, 0)
for x in (190, 380):
    tapes(w, cable, near(cable, x, 262), 0, many=2, step=2.2)
if __name__ == "__main__":
    w.write("build/gp_gondola.raw")
    print("lap", round(main.length), "bob", round(sled.length), "for", round(S1 - S0), "cable", round(cable.length), "for", round(K_IN - K_OUT), "roofs", [(round(a), round(b)) for a, b in ROOFS])
