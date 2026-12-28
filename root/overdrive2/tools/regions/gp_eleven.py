"""ELEVEN BENDS, the first track of the SNOW CUP: the blue hour, light snow, torches.

From the summit down a white slope: nine hairpins one under the other, each with its number on a red board, each with
something of its own beside it, so that one always knows how many are still to come; one sees the lamps of whoever is a
bend or two ahead, right below. At the foot a frozen lake, and then in one go up again, straight through the mountain,
from one arch of light to the next. With the two at the summit and the lake that makes eleven.

A snow plough works its way down in the first two laps and throws snow over whoever tries to pass on the wrong side. In
the last lap the slope lets go: the avalanche takes the fence away at the fifth bend, and where it went, over the roof of
the gallery, one can now drive straight down (gp_eleven.c).
"""
import numpy as np
from kit import *
from kit.street import _panel

w = World("gp_eleven", horizon=4, dusk=(300, 38), dawn=(120, 30), rich=66, visibility=420)
bumps = noise(11, 150.0, 3)
fine = noise(23, 38.0, 2)
Z = np.array([0, 0, 1.0])

TURNS = [-96, 40, -56, 40, -112, 22, -70, 116, -96]                # how far out each hairpin lies: west, east, west ...
STEP, FALL = 54.0, 6.2
TOP, FOOT = 60.0, 4.0
points, heights = [(120, TOP)], [(100, TOP, FOOT + 9 * FALL)]
for k, x in enumerate(TURNS):
    y0, y1 = TOP - STEP * k, TOP - STEP * (k + 1)
    points += [(x, y0, 26.5), (x, y1, 26.5)]
    heights.append((x - 26 if k % 2 == 0 else x + 26, (y0 + y1) / 2, FOOT + 9 * FALL - FALL * (k + .5)))
EAST = 206.0
points += [(EAST, TOP - STEP * 9, 50), (EAST, TOP, 50)]
heights += [(60, TOP - STEP * 9, FOOT), (EAST, -350, FOOT + 4), (EAST, 0, FOOT + 9 * FALL - 3)]
main = circuit(w, "Bends", points, heights, width=14, lanes=2, ground="wet", sides=("wall", "wall"))
LINE = near(main, 40, TOP)
HAIR = []                                                        # the middles of the hairpins
last = 0.0
for k, x in enumerate(TURNS):
    last = near(main, x - 26 if k % 2 == 0 else x + 26, TOP - STEP * (k + .5), after=last)
    HAIR.append(last)
FOOT0 = near(main, 0, TOP - STEP * 9, after=last)
T0, T1 = near(main, EAST, -372, after=last), near(main, EAST, -44, after=last)          # up through the mountain
hump(w, main, near(main, EAST, -20, after=last), high=1.2, down=14, ramp=24)           # out of it and into the air

# Where the avalanche goes in the last lap: from the leg after the fifth bend over the roof of the gallery to the one after the seventh.
C0, C1 = near(main, -66, TOP - STEP * 5, after=HAIR[4]), near(main, 90, TOP - STEP * 7, after=HAIR[6])
z5, z6, z7 = (float(main.line.at(s)[0][2]) for s in (C0, near(main, 0, TOP - STEP * 6, after=HAIR[5]), C1))
chute = way(w, "Avalanche", [main.at(C0).out(12), (-24, TOP - STEP * 5 - 12, z5 - .2, 50), (4, TOP - STEP * 6, z6 + 7.0, 60), (32, TOP - STEP * 7 + 12, z7 + .4, 50), main.at(C1).into(-12)],
            width=10, lanes=1, ground="snow", sides=("soft", "soft"), bank=0)
G = near(main, 4, TOP - STEP * 6, after=HAIR[5])                 # the gallery under it
G0, G1 = G - 21, G + 21
print("heights", round(z5, 1), round(z6, 1), round(z7, 1), "gallery at", round(G))

# --- the mountain ---
def ground(x, y):
    """The slope of the legs, a ridge on each side of it, the lake at the foot, the peak behind the start."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    h = np.interp(TOP - y, [-260, -60, 0, STEP * 9, STEP * 9 + 60, STEP * 9 + 200], [110, 78, FOOT + 9 * FALL + 1, FOOT + 1, FOOT - 3, FOOT - 3])
    side = np.clip((np.abs(x + 26) - 120) / 90, 0, 1.6)
    h = h + side ** 1.5 * 34 * np.clip((y + STEP * 8) / 120, 0, 1)
    ridge = np.clip(1.25 - np.abs(x - EAST) / 62, 0, 1) * np.clip((y + 372) / 30, 0, 1) * np.clip((-24 - y) / 30, 0, 1)
    h = h + ridge * 30
    return h + bumps(x, y) * 3.5 * np.clip((y + STEP * 9 - 20) / 60, 0, 1) + fine(x, y) * .8


land = Land(w, ground, near=1.5, far=22.0)

# --- the road ---
main.free.append((T0, T1, "tunnel"))
ICE0, ICE1 = near(main, -16, TOP - STEP * 9, after=HAIR[8]), near(main, 126, TOP - STEP * 9, after=HAIR[8])      # over the frozen lake
paved(w, main, 0, ICE0, kind="winter")
surface(w, main, ICE0, ICE1, kind="ice", wet=True, step=16, far=40, lanes=1)
main.ground("ice", ICE0, ICE1)
paved(w, main, ICE1, T0, kind="winter")
paved(w, main, T0, T1, kind="noon")
paved(w, main, T1, None, kind="winter")
for s0, s1 in pieces(chute, 0, None):
    for layer, long in ((NEAR, 9.0), (FAR, 24.0)):
        s = steps(s0, s1, long)
        n = len(s)
        strip(w, chute, s, np.c_[np.full(n, -5.0), np.zeros(n)], np.c_[np.full(n, 5.0), np.zeros(n)], "snow_field", ROAD, layer, ("road", chute.name, round(s0, 1)), size=(12, 12))


def bank(side, a, b, high=1.7):
    """1 / 1. What the plough has left beside the road, cut upright."""
    for s0, s1 in pieces(main, a, b):
        tag = ("road", main.name, round(s0, 1))
        k = turning(main, s0, s1)
        for layer, long in ((NEAR, min(16, np.sqrt(8 * k * .5))), (FAR, min(32, np.sqrt(8 * k * 2.2)))):
            s = steps(s0, s1, long)
            n = len(s)
            e = next(q for q in main.edges() if q[0] - 1e-6 <= (s0 + s1) / 2 <= q[1] + 1e-6)
            x = side * (np.array(main.halves(s, e)[int(side > 0)]) + .1)
            p, q = np.c_[x, np.full(n, -.1)], np.c_[x + side * .5, np.full(n, high)]
            strip(w, main, s, *((p, q) if side < 0 else (q, p))[::-1], "snow_bank", BOTH, layer, tag, size=(None, 8.0)) if 0 else None
            lo, hi = main.place(s, x, np.full(n, -.15)), main.place(s, x + side * .5, np.full(n, high))
            for i in range(n - 1):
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


MOUTH = [(C0 - 40, C0 + 34)]                                     # behind the fence, until it is swept away
for a, b in spans(0, main.length, (T0, T1), (G0, G1)):
    bank(-1, *(a, b)) if not a < C1 < b else [bank(-1, *q) for q in spans(a, b, (C1 - 26, C1 + 34))]
    for q in spans(a, b, *MOUTH):
        bank(1, *q)

# --- the gallery whose roof the avalanche runs over ---
HIGH = 5.6
for s0, s1 in pieces(main, G0, G1):
    tag = ("road", main.name, round(s0, 1))
    s = steps(s0, s1, 7.0)
    n = len(s)
    e = lambda x, h: np.c_[np.full(n, x), np.full(n, h)]
    strip(w, main, s, e(-7.1, HIGH), e(-7.1, 0), "concrete", BOTH, ALWAYS, tag, size=(4, 4))
    strip(w, main, s, e(7.1, 0), e(7.1, HIGH), "gallery", CLEAR | BOTH, ALWAYS, tag, size=(HIGH, 5.0))
    strip(w, main, s, e(7.1, HIGH), e(-7.1, HIGH), "tunnel_roof", BOTH, ALWAYS, tag, size=(4, 4))
    strip(w, main, s, e(7.6, HIGH - .2), e(7.6, HIGH + 1.0), "concrete", BOTH, ALWAYS, tag, size=(4, 4))
main.room("tunnel", G0, G1)
main.free.append((G0 - 1, G1 + 1, "gallery"))
for s in (G0 + 8, G1 - 8):
    w.lamp(main.place(s, 0, HIGH - 1.4), (255, 200, 130), .4, LAMP_ROW, 24, 120, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))
chute.free.append((chute.length * .34, chute.length * .60, "roof"))
with zone(w, "roof", hide=[(HAIR[5] - 24, G1 + 6)]):               # from below one sees only the gallery
    for s0, s1 in ((chute.length * .33, chute.length * .61),):       # the roof itself, under the snow
        s = steps(s0, s1, 8.0)
        n = len(s)
        for side in (-1, 1):
            a, b = chute.place(s, side * 9.0, np.full(n, -.1)), chute.place(s, side * 9.0, np.full(n, -4.5))
            c = chute.place(s, side * 5.0, np.full(n, -.02))
            for i in range(n - 1):
                q = [c[i], c[i + 1], a[i + 1], a[i]]
                w.face(q if side > 0 else q[::-1], [(p[0] * 10.7, -p[1] * 10.7) for p in (q if side > 0 else q[::-1])], "snow_field", BOTH, ALWAYS, ("roof", 0))
                w.face([a[i], a[i + 1], b[i + 1], b[i]], [(0, 0), (80, 0), (80, 64), (0, 64)], "snow_bank", BOTH, ALWAYS, ("roof", 0))

# --- through the mountain ---
COLOURS = ((120, 220, 255), (255, 120, 200), (255, 210, 110), (130, 255, 170))
tunnel(w, main, T0, T1, wall="ice_wall", roof="rock_black", high=7.6, every=0, face="rock_black", mouth=(16, 9), lit=False)
for k, s in enumerate(np.arange(T0 + 10, T1 - 4, 22.0)):          # an arch of light every third of a second
    arch(w, main, s, ("cyan", "pink", "amber", "green")[k % 4], high=7.0, thick=.5, off=.1)
    w.lamp(main.place(s, 0, 3.6), COLOURS[k % 4], .1, 0, 22, 150, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), glow=False)

w.style = 15
land.lay(lambda x, y, z, steep: "rock_black" if steep > .52 else "snow_field", reach=28.0, cell=lambda r, a, b: 13 if turning(r, a, b) < 60 else 27, mid_reach=60.0, far_cell=72.0, far_reach=230.0, closed=True)
w.style = 0

# --- the lake at the foot: the road runs over its ice ---
L0, L1 = near(main, -40, TOP - STEP * 9, after=HAIR[8]), near(main, 150, TOP - STEP * 9, after=HAIR[8])

# --- each bend its own ---
def number(k, s, side):
    """The board with its number, outside the bend, where one looks when one comes."""
    p, f, u, d = main.frame(s, side * 9.6)
    n = unit(np.array([*f[:2], 0]))
    r = np.cross(n, Z)
    a, b = (k % 4) * 32, (k // 4) * 32
    q = p + Z * 4.4
    w.face([q - r * 1.9 - Z * 1.9, q - r * 1.9 + Z * 1.9, q + r * 1.9 + Z * 1.9, q + r * 1.9 - Z * 1.9], [(a, b + 32), (a, b), (a + 32, b), (a + 32, b + 32)], "bend_numbers", GLOW, ALWAYS, ("number", k))
    _panel(w, p + Z * 1.1, r, Z, .3, 2.9, "post", ("number", k), BOTH, NEAR, (8, 90))


FIRE = (255, 150, 60)
taken = []
for k, s in enumerate(HAIR):
    out = 1 if k % 2 == 0 else -1                                # these turn left, those right: out is the other side
    number(k, s - 43, out)
    bend_boards(w, main, s - 22, s + 24, out, off=1.6, every=11.5, size=2.6, bottom=1.7)
    for ds in np.arange(-34, 40, 12.0):                          # torches along the outside
        w.lamp(main.place(s + ds, out * 8.3, 2.5), FIRE, .75, 0, 17, 90, ("torch", k))
    if k in (0, 2, 4, 6, 8):
        crowd(w, main, out, s - 30, s + 34, off=2.6, high=3.4)


def cabin(x, y, yaw, size=(11, 8), floors=2, k=0):
    z = float(land.height(x, y))
    cottage(w, (x, y, z), size, yaw, "chalet", floors, -5.0, .42, ("cabin", k), soil=land.height)
    w.lamp((x, y, z + 1.6 + floors * 3), (255, 190, 110), .6, 0, 20, 60, ("cabin", k))


for k, x, y, yaw in ((1, 88, TOP - 81, 80), (1, 92, TOP - 100, 100), (3, 88, TOP - 189, 95), (5, 72, TOP - 297, 70), (5, 74, TOP - 316, 110), (7, 146, TOP - 405, 90), (0, -10, TOP + 20, 0), (0, -34, TOP + 22, 8), (0, 70, TOP + 21, 0), (9, -150, TOP - STEP * 9 - 24, 20), (9, -20, TOP - STEP * 9 - 24, 0), (9, 40, TOP - STEP * 9 - 27, 0), (9, 100, TOP - STEP * 9 - 24, 0)):
    cabin(x, y, yaw, k=k)
SNOWMAN = np.array([-146.0, TOP - STEP * 2.5, 0])                # a snowman as high as a house, at the third bend
SNOWMAN[2] = float(land.height(*SNOWMAN[:2]))
for rad, h in ((6.0, 4.4), (4.4, 11.6), (3.0, 17.2)):
    for j in range(8):
        a, b = (np.array([np.cos(t), np.sin(t), 0]) for t in (np.pi / 4 * j, np.pi / 4 * (j + 1)))
        c = SNOWMAN + Z * h
        for (r0, h0), (r1, h1) in zip(((.5, -.8), (1, 0), (.5, .86)), ((1, 0), (.5, .86), (0, 1.0))):
            q = [c + a * rad * r0 + Z * rad * h0, c + a * rad * r1 + Z * rad * h1, c + b * rad * r1 + Z * rad * h1, c + b * rad * r0 + Z * rad * h0]
            w.face(q if r1 else q[:2] + q[3:], [(0, 60), (0, 0), (60, 0), (60, 60)][:4 if r1 else 3], "snow_field", 0, ALWAYS, ("snowman", 0))
for dx, dy, dz, size in ((2.75, 1.1, 18.0, .8), (2.75, -1.1, 18.0, .8)):
    w.lamp(SNOWMAN + [dx, dy, dz], (90, 230, 255), 1.2, 0, 10, 20, ("snowman", 0))
_panel(w, SNOWMAN + Z * 13.9 + [3.2, 0, 0], (0, 1, 0), Z, 9, 1.8, "awning", ("snowman", 0), BOTH)
box(w, SNOWMAN + Z * 21.6, (3.6, 3.6, 3.4), (1, 0, 0), "tunnel_roof", ("snowman", 0))
SPRUCE = np.array([74.0, TOP - STEP * 3.5, 0])                   # the tall tree with lights at the fourth
SPRUCE[2] = float(land.height(*SPRUCE[:2]))
cross(w, SPRUCE - Z, 17, 27, "fir_snow", ("spruce", 0), ALWAYS, 20, GLOW)
for j in range(16):
    h = 3 + j * 1.45
    w.lamp(SPRUCE + [np.cos(j * 2.4) * (7.4 - j * .42), np.sin(j * 2.4) * (7.4 - j * .42), h], COLOURS[j % 4], .7, LAMP_ROW, 9, 14, ("spruce", 0))
for x, y in ((-180, TOP - STEP * 4.5), (-176, TOP - STEP * 4.5 + 13), (-172, TOP - STEP * 4.5 - 13)):   # tents with light in them, at the fifth
    z = float(land.height(x, y)) - .3
    for j in range(4):
        a, b = (np.array([x + 5.6 * np.cos(t), y + 5.6 * np.sin(t), z]) for t in (np.pi / 2 * j + .5, np.pi / 2 * (j + 1) + .5))
        w.face([a, np.array([x, y, z + 7.4]), b], [(0, 128), (32, 0), (64, 128)], "awning", GLOW, ALWAYS, ("tents", 0))
# Torches carried down the slope: a string of lamps between the legs that one sees from above and from below.
for k in range(8):
    y = TOP - STEP * (k + .5)
    for j, x in enumerate(np.arange(-60, 30, 15.0)):
        q = (x + 5 * np.sin(j + k), y + 3 * np.cos(j * 2 + k))
        if free_of(w, *q, 4):
            w.lamp((*q, float(land.height(*q)) + 1.6), FIRE, .38, LAMP_ROW, 7, 0, ("walkers", k // 2))
plants(w, land, "fir_snow", (6.6, 10.5), lambda x, y, z: y > TOP - STEP * 9 + 6 and fine(x, y) > -.35, 11, 34, 4, far=3)

# --- the fence at the fifth bend, and what is there when the slope has let go ---
shut_mouth(w, main, C0, 1, "ava_fence")
way_sign(w, main, C0, chute, gate="ava_fence")
w.block(chute, 26, 1.0, 0, 7.0, high=4, thing="ava_fence")
w.thing("gate", chute, 26, name="ava_fence", p=(0, 0))
w.group = "ava_after"
rng = np.random.default_rng(8)
for s in np.arange(18, chute.length - 30, 13.0):                  # lumps of snow and broken trees on both sides of its track
    for side in (-1, 1):
        q = chute.place(s, side * (7.2 + rng.uniform(0, 3)), -.6)
        r_ = rng.uniform(1.6, 3.2)
        for j in range(3):
            a, b = (q + r_ * np.array([np.cos(t), np.sin(t), 0]) for t in (2.1 * j, 2.1 * (j + 1)))
            w.face([a, q + Z * r_ * 1.1, b], [(0, 40), (20, 0), (40, 40)], "snow_bank", BOTH, ALWAYS)
for s in (C0 - 40, C0 - 24, C0 - 8):                              # and arrows into it, in light
    p, f, u, d = main.frame(s, 2.0)
    n, r = unit(np.array([*f[:2], 0])), unit(np.array([*d[:2], 0]))
    c = p + Z * .06 + d * 2
    w.face([c - f * 2 - d * 2, c + f * 2 - d * 2, c + f * 2 + d * 2, c - f * 2 + d * 2], [(0, 128), (0, 0), (128, 0), (128, 128)], "leap_lip", BOTH | GLOW, ALWAYS)
w.group = None
w.thing("gate", place=tuple(chute.place(60, 0, 2)), name="ava_after", p=(0, 0))

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7), np.full(2, .03)], np.c_[np.full(2, 7), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=6.4, high=3, bottom=6.2)
crowd(w, main, 1, LINE - 70, LINE + 60, off=2.4)
crowd(w, main, -1, LINE - 50, LINE + 40, off=2.4)
for s in (LINE - 60, LINE - 28, LINE + 30, LINE + 62, L0 + 20, L0 + 60, L0 + 100, L0 + 140):
    pennants(w, main, s, high=6.8, tall=2.2, over=1.4, tex="light_string")
crowd(w, main, 1, L0 + 10, L1 - 20, off=2.4)
spots(w, main, LINE - 90, LINE + 90, ((255, 190, 120), (255, 150, 90)), every=30, high=8, reach=24, power=150)
spots(w, main, L0, L1, ((255, 190, 120), (130, 210, 255)), every=34, high=8, reach=24, power=150)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, C0, chute, often=1)
w.thing("area", chute, 40, name="ava_way")
for k, s in enumerate(HAIR):
    out = 1 if k % 2 == 0 else -1
    if k in (1, 3, 6, 8):
        bulbs(w, main, s - 8, -out * 5.2, -out * 5.6)
    if k in (2, 5, 7):
        pad(w, main, s + 46, -out * 3.5)
pad(w, main, FOOT0 + 70, 0, wide=4)
for s in np.arange(T0 + 40, T1 - 20, 88.0):
    pad(w, main, s, (3.6, -3.6)[int(s / 88) % 2])
tapes(w, main, near(main, -40, TOP), 0, step=2.8)
tapes(w, main, HAIR[2] + 48, 0, step=2.8)
tapes(w, main, HAIR[5] + 52, 0, step=2.8)
tapes(w, main, L0 + 60, 0, step=2.8)
tapes(w, main, T0 + 170, 0, step=2.8)
bulbs(w, main, T0 + 80, -5, 5, many=6, step=7)
bulbs(w, main, T0 + 230, 5, -5, many=6, step=7)
bulbs(w, main, L0 + 110, 5, 5)
bulbs(w, main, near(main, 180, 30, after=T0), -4, -5)
bulbs(w, chute, 50, 0, 0)
pad(w, chute, chute.length - 40, 0, wide=3)
if __name__ == "__main__":
    w.write("build/gp_eleven.raw")
    print("lap", round(main.length), "avalanche", round(chute.length), "for", round(C1 - C0), "hairpins", [round(s) for s in HAIR], "tunnel", round(T0), round(T1))
