"""CORNICHE, the first track of the LAMP CUP: noon, a round cove that opens to the sea in the west.

One sees the whole lap from the line: the quay of a village at the cove's inner end, its houses up the hill, the
gallery in the northern cliff whose windows look out on the water, a windmill at the point, and from there the great
viaduct over the mouth of the cove, with the railway beside it, on which a train races whoever crosses. Then down the
southern head in three bends, a leap over the harbour's mouth and home along the quay.

The light from the other side (dawn=) is what sea and ground throw back into the shade. Short cuts: straight on at the end of the quay, up a lane between the houses, narrow and with one sharp bend; and over
the beach at the other end, by a boardwalk and a stretch of loose sand that wants a push. The windmill turns and the
train runs in gp_corniche.c, which also lights the place: the sun of this noon is baked where the night has its dusk.
"""
import numpy as np
from kit import *
from kit.street import _panel

w = World("gp_corniche", horizon="sea", dusk=(222, 50), dawn=(8, 30), rich=66, visibility=620)
bumps = noise(5, 190.0, 3)
fine = noise(9, 36.0, 2)

K = 1.12                                                         # everything below is drawn on a map a little smaller than the place


def far_(points):
    """Points of the map in metres; joints stay what they are."""
    return [(p[0] * K, p[1] * K, *p[2:]) if isinstance(p, tuple) else p for p in points]


# --- roads: the lap runs against the sun, the water always on the left ---
main = w.road("Quay", far_([(170, -130, 3.6), (170, 150, 3.8, 66), (292, 222, 13, 54), (300, 345, 25, 58), (150, 372, 34, 170), (-20, 344, 39, 200),
                       (-190, 366, 42, 160), (-322, 322, 43, 60), (-352, 70, 41, 290), (-318, -190, 36, 56), (-176, -212, 25, 52), (-122, -330, 12, 56),
                       (170, -330, 4.6, 72), (170, -200, 3.6)]), width=15, lanes=3, sides=("rail", "rail"))


def near(x, y, r=None):
    """Metres along a road where it comes nearest to a place."""
    l = (r or main).line
    return float(l.d[np.argmin(np.hypot(*(l.p[:, :2] - [x * K, y * K]).T))])


HUMP = near(-118, 354)                                           # out of the gallery, over the crest towards the mill
hump(w, main, HUMP, high=1.6, down=22, ramp=30)
LEAP = near(-20, -330)                                           # over the harbour's mouth
GAP = 27.0
leap(w, main, LEAP, gap=GAP, high=2.1, ramp=36)
home = w.road("Home", [main.end.out(0), main.at(0).into(0)], width=15, lanes=3)

A0, A1 = near(170, 70), near(66, 356)                            # straight on instead of round: the lane up through the village
alley = w.road("Lane", far_([main.at(A0).out(-9.5), (160, 176, 6.5, 50), (204, 240, 15, 46), (200, 354, 29, 38), main.at(A1).into(-9.5)]),
               width=7, lanes=1, ground="cobbles", sides=("wall", "wall"))
STEP0, STEP1 = 215.0, 315.0                                      # where it is steepest it has flat steps, on which one is slow
alley.ground("gravel", STEP0, STEP1)
B0, B1 = near(-62, -330), 26.0                                   # over the beach: a boardwalk, a gap in it, sand
pier = w.road("Boardwalk", far_([main.at(B0).out(-9.5), (62, -296, 5.6, 60), (134, -212, 4.0, 60), main.at(B1).into(-9.5)]),
              width=7, lanes=1, ground="wood", sides=("soft", "soft"))
PLEAP = near(-20, -318, pier)
leap(w, pier, PLEAP, gap=22, high=1.2, ramp=18)
SAND0, SAND1 = near(112, -244, pier), near(112, -244, pier) + 42
pier.ground("sand", SAND0, SAND1)
# The railway on the seaward side: out of one head, over the water, into the other.
v0, v1 = near(-338, 232), near(-332, -128)
rails = w.road("Railway", far_([(-384, 440, 43), (-372, 250, 43, 300), (-380, 70, 42, 300), (-366, -130, 40, 300), (-376, -270, 39)]), width=5, lanes=0, ground="gravel", sides=("drop", "drop"), flags=SECRET, bank=0)
g0, g1 = near(44, 352), near(-88, 350)                           # the gallery

# --- the land ---
COAST = np.array([(-450, 1100), (-425, 560), (-440, 420), (-418, 300), (-392, 226), (-300, 200), (-228, 232), (-186, 306), (-90, 318), (40, 322), (112, 300),
                  (144, 226), (147, 100), (147, -140), (134, -196), (100, -246), (48, -278), (12, -290), (10, -430), (-28, -430), (-30, -290), (-70, -268),
                  (-108, -224), (-150, -168), (-235, -138), (-335, -122), (-396, -165), (-416, -260), (-380, -420), (-300, -620), (-250, -1100), (1200, -1100), (1200, 1100)], float) * K


def inland(x, y):
    """Metres from the water's edge, negative at sea."""
    x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
    fx, fy = x.ravel(), y.ravel()
    best = np.full(fx.shape, 1e9)
    inside = np.zeros(fx.shape, bool)
    for a, b in zip(COAST, np.roll(COAST, -1, 0)):
        d = b - a
        t = np.clip(((fx - a[0]) * d[0] + (fy - a[1]) * d[1]) / (d @ d), 0, 1)
        best = np.minimum(best, np.hypot(fx - a[0] - t * d[0], fy - a[1] - t * d[1]))
        cross_ = (a[1] > fy) != (b[1] > fy)
        with np.errstate(divide="ignore", invalid="ignore"):
            inside ^= cross_ & (fx < (b[0] - a[0]) * (fy - a[1]) / (b[1] - a[1]) + a[0])
    return np.where(inside, best, -best).reshape(x.shape)


def ground(x, y):
    """Cliffs at both heads, a beach and a quay between them, hills behind."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    d = inland(x, y).reshape(np.shape(x)) if np.shape(x) else inland(x, y)[0]
    low = np.clip(1.6 - np.hypot(x - 180, (y + 100) * .9) / 258, 0, 1)
    cliff = np.interp(d, [-70, -14, -2, 8, 20, 70, 220, 520], [-16, -9, -2, 20, 36, 44, 60, 84])
    beach = np.interp(d, [-70, -14, 0, 10, 60, 180, 520], [-9, -3, -.4, 1.4, 5, 24, 80])
    south = np.clip((-y - 157) / 134, 0, 1) * np.clip((45 - x) / 100, 0, 1)      # the southern head falls towards the harbour
    cliff = cliff * (1 - south * .5)
    h = cliff * (1 - low) + beach * low
    for hx, hy in ((-426, 349), (-419, -226)):                   # what the railway comes out of
        h = h + 24 * np.clip(1.5 - np.hypot(x - hx, y - hy) / 34, 0, 1)
    return h + (bumps(x, y) * 7 + 2) * np.clip(d / 120 - .2, 0, 1) + fine(x, y) * np.clip(d / 30, 0, 1) * .9


class Cove(Land):
    """The harbour's mouth stays open under the road that leaps over it."""

    def height(self, x, y):
        z = super().height(x, y)
        x, y = np.asarray(x, float), np.asarray(y, float)
        there = (abs(x + 10) < 40) & (y > -480) & (y < -300)
        if not np.any(there):
            return z
        d = np.reshape(inland(x, y), np.shape(z))
        out = np.where(there, np.minimum(z, np.interp(d, [-7, 0, 4, 5], [-7, -1.2, 3, 90])), z)
        return out if np.shape(z) else float(out)


land = Cove(w, ground, near=2.0, far=30.0)

# --- the road itself ---
main.free.append((v0, v1, "bridge"))
rails.free.append((0, rails.length, "rails"))
main.side(0, "wall", v0, v1)
at = 0.0
for a, b in ((LEAP, LEAP + GAP), (main.length, main.length)):
    paved(w, main, at, a)
    at = b
paved(w, home)
paved(w, alley, kind="cobbles")
for s in np.arange(STEP0, STEP1, 6.0):
    p, f, u, d = alley.frame(s)
    w.face([p - d * 3.5 + u * .03, p - d * 3.5 + f * .7 + u * .03, p + d * 3.5 + f * .7 + u * .03, p + d * 3.5 + u * .03], [(0, 24), (0, 0), (220, 0), (220, 24)], "fort_wall", ROAD, NEAR, ("road", alley.name, round(np.floor(s / PIECE) * PIECE, 1)))
DECK0, DECK1 = 26.0, SAND0 - 14                                  # it stands on posts
bridge(w, pier, DECK0, PLEAP, thick=.5, side="wood_deck", under="wood_deck", piers=9, pier=(.4, 6.4), ground=-3.0, rails=False, wide=.3, span=16)
bridge(w, pier, PLEAP + 22, DECK1, thick=.5, side="wood_deck", under="wood_deck", piers=12, pier=(.4, 6.4), ground=-3.0, rails=False, wide=.3, span=16)
pier.side(0, "drop", PLEAP - 14, PLEAP + 40)
bridge(w, main, LEAP - 13, LEAP, thick=1.4, side="fort_wall", under="fort_wall", piers=16, pier=(3, 15), ground=-5.0, rails=False, span=16)
bridge(w, main, LEAP + GAP, LEAP + GAP + 13, thick=1.4, side="fort_wall", under="fort_wall", piers=0, rails=False, span=16)
paved(w, pier, 0, PLEAP, kind="wood_deck")
paved(w, pier, PLEAP + 22, SAND0, kind="wood_deck")
paved(w, pier, SAND1, None, kind="wood_deck")


def clear(a, b, *holes):
    """What is left of a stretch without some others."""
    for lo, hi in sorted(holes):
        if lo > a:
            yield a, min(lo, b)
        a = max(a, hi)
    if b > a:
        yield a, b


# Where the ways part and meet there is no rail.
LEFT = [(0, B1 + 4), (A0 - 34, A0 + 70), (A1 - 18, A1 + 30), (g0, g1), (v0, v1), (B0 - 30, B0 + 22), (LEAP, LEAP + GAP)]
RIGHT = [(g0, g1), (v0, v1), (LEAP, LEAP + GAP)]
for side, holes in ((-1, LEFT), (1, RIGHT)):
    for a, b in clear(0, main.length, *holes):
        if b - a > 6:
            edge(w, main, side, a, b)
    if side > 0:
        edge(w, home, side)
for x, y, side, half in ((184, 128, 1, 46), (276, 218, -1, 40), (296, 330, -1, 46), (-300, 318, -1, 52), (-306, -178, -1, 42), (-184, -216, 1, 38), (-116, -318, -1, 44), (158, -318, -1, 50)):
    s = near(x, y)
    curb(w, main, side, s - half, s + half)

# --- the gallery: a wall of living rock on the right, windows on the left, and the sun through them on the road ---
HIGH = 6.6
main.side(0, "wall", g0, g1).room("tunnel", g0, g1)
for a, b in pieces(main, g0, g1):
    tag = ("road", main.name, round(a, 1))
    for layer, step in ((NEAR, 8.0), (FAR, 24.0)):
        s = steps(a, b, step)
        n = len(s)
        left, right = main.halves(s)
        e = lambda x, h: np.c_[x, np.full(n, h)]
        strip(w, main, s, e(right + .3, -.2), e(right + .3, HIGH), "rock", BOTH, layer, tag, size=(12, 12))
        strip(w, main, s, e(-left, 0), e(-left, HIGH), "cliff_window", CLEAR | BOTH, layer, tag, size=(None, 8.0))
        strip(w, main, s, e(right + .2, HIGH), e(-left + .1, HIGH), "tunnel_roof", BOTH, layer, tag, size=(12, 12))
        strip(w, main, s, e(-left + .1, HIGH), e(-left - 1.4, HIGH), "rock", BOTH, layer, tag, size=(12, 12))
        strip(w, main, s, e(-left - 1.4, HIGH + 1.8), e(right + 6, HIGH + 2.6), "meadow", 0, layer, tag, size=(12, 12))
        strip(w, main, s, e(-left - 1.4, HIGH), e(-left - 1.4, HIGH + 1.8), "rock", 0, layer, tag, size=(12, 12))
for s in np.arange(np.ceil(g0 / 8) * 8 + 4, g1 - 2, 8.0):       # the light of each window, three metres in
    for x0 in (-6.9, -2.9):
        p, f, u, d = main.frame(s + 1.2 + (x0 + 6.9) * .45, x0 + 2)
        w.face([p - d * 2 - f * 2 + u * .03, p - d * 2 + f * 2 + u * .03, p + d * 2 + f * 2 + u * .03, p + d * 2 - f * 2 + u * .03],
               [(0, 128), (0, 0), (128, 0), (128, 128)], "sun_patch", ROAD | CLEAR, NEAR, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))
for s, ahead in ((g0, 1), (g1, -1)):                              # its two faces
    left, right = (float(q) for q in main.halves(s))
    for x0, x1, h0, h1 in ((-left - 1.4, right + 7, HIGH - .02, HIGH + 2.8), (right + .3, right + 7, -.5, HIGH)):
        c = [main.place(s, x, h) for x, h in ((x0, h0), (x0, h1), (x1, h1), (x1, h0))]
        w.face(c if ahead > 0 else c[::-1], [(x * 10, -h * 10) for x, h in (((x0, h0), (x0, h1), (x1, h1), (x1, h0)) if ahead > 0 else ((x1, h0), (x1, h1), (x0, h1), (x0, h0)))], "rock", BOTH, ALWAYS, ("mouth", ahead))
for s in np.arange(g0 + 10, g1, 20.0):
    w.lamp(main.place(s, 0, HIGH - 1.9), (255, 226, 190), .3, LAMP_ROW, 26, 90, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))

# --- the viaduct, and the railway's ---
for a, b in pieces(main, v0, v1):
    tag = ("road", main.name, round(a, 1))
    for side in (-1, 1):
        beside(w, main, side, [("wall_low", .02, .9, 4), ("concrete", .5, 0, 4)], a, b, step=12, far=24, flags=BOTH)
with zone(w, "arches", hide=[(v0 - 10, v1 + 10)]):                # whoever drives on it does not see them
    arched(w, main, v0 - 4, v1 + 4, foot=-5.0, wide=.6, sides=(-1,))
r0, r1 = near(-374, 262, rails), near(-368, -152, rails)
for a, b in pieces(rails, 0, None):
    for layer, long in ((NEAR, 12.0), (FAR, 24.0)):
        s = steps(a, b, long)
        side = np.c_[np.full(len(s), 2.6), np.zeros(len(s))]
        strip(w, rails, s, side * [-1, 1], side, "tram_rail", 0, layer, ("road", "Railway", round(a, 1)), size=(None, 4.0))
arched(w, rails, r0 - 8, r1 + 8, foot=-5.0, wide=.2, sides=(-1,))
for s, way in ((r0, 1), (r1, -1)):                                # the mouths of its tunnels
    for x0, x1, h0, h1, tex in ((-5, 5, -1, 8, "concrete"), (-3, 3, 0, 5.8, "tunnel_roof")):
        c = [rails.place(s + (.3 if tex == "tunnel_roof" else 0) * way, x, h) for x, h in ((x0, h0), (x0, h1), (x1, h1), (x1, h0))]
        w.face(c if way < 0 else c[::-1], [(0, h1 * 32), (0, 0), (x1 * 64, 0), (x1 * 64, h1 * 32)], tex, 0, ALWAYS, ("portal", way))

# --- ground, water ---
sand_ = lambda x, y: np.hypot(x - 100, y + 263) < 146
w.style = 15                                                     # apart from the road: or the ground would be painted first and all else over it
land.lay(lambda x, y, z, steep: "sand" if z < 3.4 or (sand_(x, y) and z < 6) else "rock" if steep > .5 else "grass_dry" if bumps(x + 700, y) > .32 else "meadow",
         reach=34.0, cell=lambda r, a, b: 14 if turning(r, a, b) < 50 else 24 if turning(r, a, b) < 90 else 40, mid_reach=80.0, far_cell=72.0, far_reach=330.0, skip=lambda x, y, z: z < -3.5, closed=True)
strip(w, pier, steps(SAND0, SAND1, 8.0), np.c_[np.full(len(steps(SAND0, SAND1, 8.0)), -3.5), np.zeros(len(steps(SAND0, SAND1, 8.0)))],
      np.c_[np.full(len(steps(SAND0, SAND1, 8.0)), 3.5), np.zeros(len(steps(SAND0, SAND1, 8.0)))], "sand", ROAD, ALWAYS, ("sands", 0), size=(12, 12))
w.style = 16
under = lambda x, y: x < -345 and -140 * K < y < 232 * K          # the water below the viaduct
sea(w, 0.0, -435, -350, 246, 400, cell=45, tex="lagoon", cover=22, skip=lambda x, y: inland(x, y)[0] > 24 or under(x, y))
with zone(w, "below", hide=[(v0 + 20, v1 - 20)]):
    sea(w, 0.0, -435, -350, -300, 400, cell=45, tex="lagoon", cover=22, skip=lambda x, y: inland(x, y)[0] > 24 or not under(x, y))
sea(w, 0.0, -1635, -1310, -435, 1450, cell=240, tex="sea_noon", cover=26, skip=lambda x, y: inland(x, y)[0] > 130)
sea(w, 0.0, -435, -710, -30, -350, cell=135, tex="sea_noon", cover=26, skip=lambda x, y: inland(x, y)[0] > 120)
w.style = 0

for y in (-374, -434, -494):                                      # the harbour's mouth: small tiles in their own light, their corners lie under the banks
    w.face([(-52, y, .05), (-52, y + 60, .05), (34, y + 60, .05), (34, y, .05)], [(0, 0), (0, -350), (500, -350), (500, 0)], "lagoon", GLOW, ALWAYS, ("mouth", 5))
for s, x0, x1, r_ in ((LEAP + GAP + .4, -8.0, 8.0, main), (PLEAP + 22.4, -3.7, 3.7, pier)):
    c = [r_.place(s, x, h) for x, h in ((x0, -8), (x0, -.1), (x1, -.1), (x1, -8))]      # the wall one jumps towards
    w.face(c, [(0, 126), (0, 0), ((x1 - x0) * 16, 0), ((x1 - x0) * 16, 126)], "fort_wall", GLOW, ALWAYS, ("mouth", 6))

for r_, s, deep in ((main, LEAP - .3, 1.5), (pier, PLEAP - .3, .6)):   # and the end one leaves, for whoever looks back
    end_face(w, r_, s, deep, "fort_wall" if r_ is main else "wood_deck", GLOW)
between(w, alley, alley.length - 130, alley.length - 4, 1, main, "meadow")
between(w, pier, pier.length - 90, pier.length - 4, 1, main, "sand")

# --- the quay ---
Q0, Q1 = 34.0, A0 - 40
for a, b in pieces(main, Q0, Q1):
    tag = ("road", main.name, round(a, 1))
    s = steps(a, b, 24.0)
    n = len(s)
    e = lambda x, h: np.c_[np.full(n, x), np.full(n, h)]
    strip(w, main, s, e(-21.5, .1), e(-9.0, .1), "fort_wall", 0, ALWAYS, tag, size=(9, 9))
    strip(w, main, s, e(-21.6, -6), e(-21.5, .1), "quay", 0, ALWAYS, tag, size=(8, 8))
parasols(w, main, -1, Q0 + 6, Q1 - 4, every=8.5, off=5.2, down=-.1)
palms(w, main, -1, Q0 + 2, Q1, every=26, off=10.5)
for x, y, tex, size, yaw in ((128, 40, "fisher", 9, 80), (122, -20, "fisher", 8, 110), (130, -84, "fisher", 8, 70), (60, 60, "sailboat", 11, 40), (-40, -60, "sailboat", 13, 60),
                             (20, 200, "sailboat", 11, 20), (-150, 60, "sailboat", 14, 100), (-9, -302, "fisher", 9, 0), (-8, -372, "fisher", 9, 170), (-120, 200, "fisher", 10, 30),
                             (-520, 160, "sailboat", 18, 90), (-560, -120, "sailboat", 18, 75), (-490, 330, "sailboat", 16, 60)):
    x, y = x * K, y * K
    a = np.radians(yaw)
    d = np.array([np.cos(a), np.sin(a), 0])
    high = size * (1.45 if tex == "sailboat" else .8)
    _panel(w, np.array([x, y, high / 2 - (.9 if tex == "sailboat" else 1.0)]), d, [0, 0, 1], size, high, tex, ("boat", int(x // 150), int(y // 150)), BOTH | CLEAR, ALWAYS)

# --- the village ---
TOWER = (262 * K, 292 * K)
taken = [(*TOWER, 9)]
LINE = 156.0
stand(w, main, LINE - 60, 1, long=32, off=4.0)
stand(w, main, LINE - 22, 1, long=32, off=4.0)
for s in (LINE - 60, LINE - 22):
    p = main.place(s, 14)
    taken.append((p[0], p[1], 17))
for k, (a, b) in enumerate(((44, 130), (130, 235), (235, 345))):  # the lane's houses stand behind those of the street
    for side in (1, -1):
        with zone(w, f"lane_{k}{side}", hide=[(0 if k else A0 + 130, v0 - 60), (B0 + 60, 9999)]):
            village(w, land, alley, side, a, b, off=1.1, wide=(14, 22), floors=(2, 3), fronts=.0, seed=11 + 3 * k + side, taken=taken, base=-7, back=side < 0)
village(w, land, main, 1, 24, A0 + 60, off=6.0, wide=(16, 25), floors=(3, 4), fronts=.8, seed=13, taken=taken, back=False)
BEND = near(250, 208)                                            # before the second bend one does not see what stands behind it
for name, a, b, hide in (("low", A0 + 40, BEND + 10, [(near(300, 345) + 40, v0 - 60)]), ("high", BEND + 10, near(300, 345) + 60, [(0, near(222, 180)), (g0, v0 - 60)])):
    with zone(w, "left_" + name, hide=hide):
        village(w, land, main, -1, a, b, off=3.4, wide=(14, 22), floors=(2, 4), fronts=.4, seed=14 + (name == "high"), taken=taken, base=-6)
for name, a, b, hide in (("low", A0 + 60, BEND + 10, [(near(300, 345) + 40, v0 - 60)]), ("high", BEND + 10, near(300, 345) + 100, [(0, near(222, 180)), (g0, v0 - 60)])):
    with zone(w, "right_" + name, hide=hide):
        village(w, land, main, 1, a, b, off=3.4, wide=(14, 22), floors=(2, 4), fronts=.4, seed=17 + (name == "high"), taken=taken, base=-6, back=False)
z = float(land.height(*TOWER))                                 # the bell tower, seen from everywhere
box(w, (*TOWER, z + 14), (5.4, 5.4, 26), (1, .3, 0), ("house_chalk", "roof_tile"), ("tower", 0), bottom=False, top=False)
box(w, (*TOWER, z + 27.6), (6.4, 6.4, 1.2), (1, .3, 0), "roof_tile", ("tower", 0), bottom=True)
for a in range(4):
    t = np.radians(16.7 + 90 * a)
    p, q = (np.array([TOWER[0] + 4.2 * np.cos(t + k), TOWER[1] + 4.2 * np.sin(t + k), z + 28.2]) for k in (-np.pi / 4, np.pi / 4))
    w.face([p, np.array([*TOWER, z + 35.0]), q][::-1], [(0, 128), (64, 0), (128, 128)], "roof_tile", 0, ALWAYS, ("tower", 0))
box(w, (*TOWER, z + 24.6), (5.6, 2.2, 3.4), (1, .3, 0), "tunnel_roof", ("tower", 0), NEAR, bottom=False, top=False)

# --- people, flags ---
people(w, main, 1, near(250, 208), near(292, 262), off=2.0, seed=2, gaps=.1)
people(w, main, 1, near(306, 300), near(262, 366), off=2.0, seed=3, gaps=.1)
people(w, main, 1, near(-256, 356), near(-336, 290), off=2.0, seed=4, gaps=.0)
people(w, main, 1, LEAP + GAP + 6, near(130, -334), off=2.0, seed=6, gaps=.15)
people(w, main, -1, near(-172, -250), near(-150, -300), off=2.0, seed=7, gaps=.2)
banners(w, main, 1, near(-20, -330) - 92, LEAP - 6, every=11)
banners(w, main, -1, near(-306, 344) - 80, near(-306, 344) - 20, every=12)
banners(w, main, 1, near(190, 372), g0 - 8, every=13)
banners(w, main, 1, near(-240, -204) + 20, near(-170, -230) + 20, every=12)
for side in (-1, 1):                                             # on the parapet of the viaduct
    banners(w, main, side, v0 + (10 if side > 0 else 25), v1 - 10, every=30, off=.05, size=(1.6, 5.0))
for s in (18.0, 72.0, near(176, 134) - 66, near(296, 250), near(298, 300), near(210, 366), near(-172, 366), v0 + 40, near(-352, 60), v1 - 40, near(150, -330)):
    pennants(w, main, s)
for s in (90, 150, 210):
    pennants(w, alley, s, high=6.0, tall=2.0, over=1.0, poles=False)

# --- the fort on the southern head: in by one gate, round its yard, out by the other ---
def fortgate(s, back=False):
    """Two round towers and a wall with a round-headed way through it; the road runs under it."""
    left, right = (float(q) for q in main.halves(s))
    p, f, _, _ = main.frame(s)
    f = unit(f * [1, 1, 0])
    d = np.cross(f, [0, 0, 1.0])
    z = np.array([0, 0, 1.0])
    tag = ("fort", round(s))
    for x in (-left - 5.2, right + 5.2):
        c = p + d * x
        at = lambda rad, h, k: c + d * rad * np.cos(np.pi / 4 * k) + f * rad * np.sin(np.pi / 4 * k) + z * h
        foot = [max(.4, (land.ground.at(*at(5.6, 0, k)[:2]) or -9) - c[2] + .4) for k in range(9)]      # over the ground, or no light gets there
        for k in range(8):
            w.face([at(5.4, foot[k], k), at(4.8, 13, k), at(4.8, 13, k + 1), at(5.4, foot[k + 1], k + 1)], [(0, 200), (0, 0), (64, 0), (64, 200)], "fort_wall", 0, NEAR, tag)
            if k % 2:
                w.face([at(4.95, 13.05, k), at(4.95, 15.4, k), at(4.95, 15.4, k + 1), at(4.95, 13.05, k + 1)], [(0, 40), (0, 0), (64, 0), (64, 40)], "fort_wall", BOTH, NEAR, tag)
        for k in range(0, 8, 2):
            w.face([at(5.4, -9, k), at(5.4, foot[k], k), at(5.4, foot[k + 2], k + 2), at(5.4, -9, k + 2)], [(0, 150), (0, 0), (110, 0), (110, 150)], "fort_wall", 0, ALWAYS, tag)
            w.face([at(5.4, foot[k], k), at(5.0, 14, k), at(5.0, 14, k + 2), at(5.4, foot[k + 2], k + 2)], [(0, 216), (0, 0), (110, 0), (110, 216)], "fort_wall", 0, FAR, tag)
        w.face([at(4.6, 12.9, k) for k in range(0, 8, 2)], [(0, 0), (64, 0), (64, 64), (0, 64)], "fort_wall", BOTH, NEAR, tag)
        _panel(w, c + z * 19, d, z, .2, 9, "post", tag, BOTH, NEAR, (8, 250))
        _panel(w, c + z * 22 + d * 1.9, d, z, 3.6, 2.4, "ring_flag" if x < 0 else "feather_red", tag, BOTH | CLEAR, ALWAYS)
    for k in (-9, 9):                                            # what the sunny road throws back into the gate
        w.lamp(p + f * k + z * 2.0, (255, 232, 196), .1, 0, 26, 60, tag, glow=False)
    n = 7
    xs = np.linspace(-left - 1.0, right + 1.0, n)
    arch = lambda x: 5.2 + 3.4 * np.sqrt(max(0, 1 - ((x - (right - left) / 2) / ((left + right) / 2 + 1)) ** 2))
    for k in (-1, 1):
        for a, b in zip(xs, xs[1:]):
            q = [p + d * a + f * k * 1.4 + z * arch(a), p + d * a + f * k * 1.4 + z * 11.4, p + d * b + f * k * 1.4 + z * 11.4, p + d * b + f * k * 1.4 + z * arch(b)]
            t = [(a * 16, -arch(a) * 16), (a * 16, -182), (b * 16, -182), (b * 16, -arch(b) * 16)]
            w.face(q if k < 0 else q[::-1], t if k < 0 else t[::-1], "fort_wall", 0, ALWAYS, tag)
    for a, b in zip(xs, xs[1:]):
        w.face([p + d * a - f * 1.4 + z * arch(a), p + d * a + f * 1.4 + z * arch(a), p + d * b + f * 1.4 + z * arch(b), p + d * b - f * 1.4 + z * arch(b)], [(0, 0), (0, 45), (45, 45), (45, 0)], "fort_wall", BOTH, ALWAYS, tag)
    for a, b in list(zip(xs, xs[1:]))[::2]:
        w.face([p + d * a + z * 11.4, p + d * a + z * 13, p + d * b + z * 13, p + d * b + z * 11.4], [(0, 26), (0, 0), (40, 0), (40, 26)], "fort_wall", BOTH, ALWAYS, tag)


F0, F1 = v1 + 4, near(-222, -204)
fortgate(F0)
fortgate(F1)
beside(w, main, 1, [(None, .5, -.4, 4), ("fort_wall", 0, 4.6, 8), ("fort_wall", .8, 0, 8)], F0 + 6, F1 - 6, step=12, far=24, flags=BOTH)
people(w, main, 1, F0 + 14, F1 - 14, off=1.4, high=3.6, seed=8, gaps=.1, up=4.2)

# --- the lemon groves on the way down ---
for side in (-1, 1):
    for s in np.arange(near(-186, -214), LEAP - 26, 8.5):
        if side < 0 and s > B0 - 40:
            continue
        for j, x in enumerate((4.6, 11.5, 18.5)):
            q = main.place(s + j * 2.8, side * (7.5 + x))
            if not free_of(w, q[0], q[1], 4.0):
                continue
            g = land.ground.at(q[0], q[1])
            if g is None:
                continue
            cross(w, (q[0], q[1], g - .3), 4.4, 5.0, "lemon", ("grove", side, int(s // 40)), NEAR, float(20 * j + s % 40), bright())
            if j < 2 and int(s / 8.5) % 2 == j:
                cross(w, (q[0], q[1], g - .3), 4.4, 5.0, "lemon", ("grove", side, int(s // 40)), FAR, 20.0, bright())

vines(w, land, main, 1, LEAP + GAP + 16, near(168, -262), rows=6, off=9)
vines(w, land, main, 1, near(176, 371), g0 - 20, rows=5, off=9)
vines(w, land, main, -1, near(-150, 360), near(-240, 354), rows=4, off=8)

# --- the windmill at the point ---
MILL = np.array([-286.0, 284.0]) * K
mz = float(land.height(*MILL)) - .6
ring = lambda rad, z, k: np.array([MILL[0] + rad * np.cos(np.pi / 4 * k + .2), MILL[1] + rad * np.sin(np.pi / 4 * k + .2), mz + z])
for k in range(8):
    w.face([ring(7.4, 0, k), ring(7.4, 0, k + 1), ring(5.6, 19, k + 1), ring(5.6, 19, k)][::-1], [(0, 300), (72, 300), (64, 0), (0, 0)][::-1], "wall_white", 0, ALWAYS, ("mill", 0))
    w.face([ring(6.6, 18.7, k), ring(6.6, 18.7, k + 1), np.array([*MILL, mz + 26])][::-1], [(0, 128), (96, 128), (48, 0)][::-1], "roof_tile", 0, ALWAYS, ("mill", 0))
look = np.radians(-28.0)                                         # its sails look across the cove to the line
ax = np.array([np.cos(look), np.sin(look), 0])
rt = np.cross(ax, [0, 0, 1.0])
hub = np.array([*MILL, mz + 18.6]) + ax * 7.2
FRAMES = 6
for frame in range(FRAMES):
    w.group = f"vanes_{frame}"
    for k in range(4):
        t = np.pi / 2 * (k + frame / FRAMES)
        out = rt * np.sin(t) + np.array([0, 0, 1.0]) * np.cos(t)
        aside = rt * np.cos(t) - np.array([0, 0, 1.0]) * np.sin(t)
        c = [hub - aside * 1.0, hub + out * 17 - aside * 1.0, hub + out * 17 + aside * 3.3, hub + aside * 3.3]
        w.face(c, [(16, 128), (16, 0), (120, 0), (120, 128)], "vane", BOTH | CLEAR, ALWAYS)
    w.group = None
    w.thing("gate", place=tuple(hub), name=f"vanes_{frame}", p=(0, 0))

# --- trees, flowers ---
plants(w, land, "cypress", (3, 11), lambda x, y, z: z > 9 and fine(x, y) > -.2, 2.4, 42, 4)
plants(w, land, "pine", (8, 9), lambda x, y, z: z > 12 and bumps(x, y) > -.3, 4, 60, 3)
for a, b, side in ((near(280, 366), near(196, 370), 1), (near(-140, 360), near(-200, 366), 1), (near(-160, -260), near(-140, -300), 1), (g0 + 2, g1 - 2, -1)):
    x, h = (2.0, -.2) if side > 0 else (1.5, HIGH + .3)
    beside(w, main, side, [(None, x, h, 4), ("blossom", .3, 2.3, 4.0)], a, b, step=16, far=32, flags=BOTH | CLEAR | bright())
parasols(w, pier, 1, SAND0 - 30, SAND1 - 8, every=7, off=3.5, rows=2, down=.6)
parasols(w, pier, -1, SAND0 - 20, SAND1, every=8, off=3.0, rows=2, seed=9, down=.8)

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .03)], np.c_[np.full(2, 7.5), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=7, high=3, bottom=6.2)

way_sign(w, main, A0, alley)
way_sign(w, main, B0, pier)

# --- what the race needs ---
lap(w, (main, None, None), (home, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
w.thing("area", main, v0 - 150, name="train_comes")
cut(w, main, A0, alley, often=25)
cut(w, main, B0, pier, often=30, push=True)
pad(w, main, near(292, 262), 0)
pad(w, main, HUMP - 24, 4.5)
pad(w, main, near(-350, 90), -4.5)
pad(w, main, near(-350, 40), 4.5)
pad(w, main, LEAP - 22, 0, wide=5)
pad(w, main, near(168, -250), -4)
tapes(w, main, near(286, 240), 0)
tapes(w, main, g0 + 60, 0)
tapes(w, main, near(-352, -60), 0)
tapes(w, main, LEAP + GAP + 34, 0)
bulbs(w, main, near(176, 120), 4, 5.5)
bulbs(w, main, near(282, 215), -4.5, -5.5)
bulbs(w, main, near(300, 318), -5, -5.5)
bulbs(w, main, near(170, 369), 3, -3)
bulbs(w, main, g0 + 20, -5, -5)
bulbs(w, main, HUMP + 24, 0, 4)
bulbs(w, main, near(-312, 312) - 20, -5, -5.5)
bulbs(w, main, near(-345, 150), 0, 0)
bulbs(w, main, near(-352, -10), 5, -5, many=6, step=6)
bulbs(w, main, near(-200, -210), 4, 5)
bulbs(w, main, near(-140, -290), -3, -5.5)
bulbs(w, main, near(90, -330), -4, -5.5)
tapes(w, alley, 60, 0, many=3, step=2.2)
bulbs(w, alley, 110, 0, 0)
bulbs(w, pier, SAND0 + 12, 0, 0)
pad(w, pier, PLEAP - 40, 0, wide=3)
pad(w, pier, PLEAP + 60, 0, wide=3)
pad(w, pier, SAND1 + 24, 0, wide=3)
if __name__ == "__main__":
    w.write("build/gp_corniche.raw")
    A, B = main.line.at(A0)[0], main.line.at(B0)[0]
    print("lap", round(main.length + home.length), "m; lane", round(alley.length), "for", round(A1 - A0), "; boardwalk", round(pier.length), "for", round(main.length + home.length + B1 - B0), "sand", round(SAND1 - SAND0))
