"""FERRY HOP: islands in a northern summer, and a car ferry that is part of the road.

In the first lap it lies between its two piers with its flaps down, and one drives through it. Then it casts off: in the
second lap it lies out in the sound, a hop away from either pier, in the third it has gone, and there is nothing but
water and whatever one brings along (gp_ferry.c). Behind the sound a red fishing village, a dome of bare granite with
a bend round its top, a leap down onto a road of planks that floats from skerry to skerry, a boathouse one drives
through. Whoever is fast enough stays on the water and saves himself the end of the planks.
"""
import numpy as np
from kit import *
from kit.street import _panel
from kit.town import apart, UP

w = World("gp_ferry", horizon="sea", dusk=(150, 44), dawn=(330, 30), rich=80, visibility=480)
bumps = noise(3, 150.0, 3)
fine = noise(8, 30.0, 2)

# --- roads: against the clock ---
main = circuit(w, "Harbour", [(40, 0), (590, 0, 82), (590, 176, 56), (724, 176, 56), (724, 500, 92), (470, 500, 90), (400, 452, 90), (310, 452, 120), (200, 500, 120), (-60, 500, 78), (-60, 214, 54), (-196, 214, 54), (-196, 0, 66)],
               [(40, 0, 3), (150, 0, 3), (470, 0, 3), (585, 90, 6), (660, 176, 11), (724, 300, 24), (700, 470, 35), (640, 500, 36), (585, 500, 33), (520, 500, 14), (440, 480, 2.2), (300, 455, 1.8), (100, 500, 1.8), (-55, 440, 3.6), (-60, 350, 7.6),
                (-60, 270, 5), (-120, 214, 9), (-196, 120, 6), (-150, 0, 3)],
               width=15, lanes=3, sides=("wall", "wall"))
at = lambda x, y, after=0.0: near(main, x, y, after)
FLAP, DECK = 34.0, 72.0                                          # metres of a flap between pier and ferry, and of the ferry
P0 = at(262, 0)
main.lip(P0, 2 * FLAP + DECK, 2.0, 34)
P1 = P0 + 2 * FLAP + DECK
LEAP = at(566, 500, P1)                                          # down from the dome
hump(w, main, LEAP, high=1.8, down=46, ramp=30)
C0, C1 = at(150, 498, P1), at(-196, 84, P1)
bay = w.road("Bay", [main.at(C0).out(-11.5), (40, 474, .5, 60), (-90, 338, .4, 90), (-207.5, 214, .8, 70), main.at(C1).into(11.5)], width=9, lanes=1, ground="water", sides=("water", "water"))
print("sound", P0, P1, "leap", LEAP, "bay", C0, C1, bay.length, "for", C1 - C0, "lap", main.length)

# --- places ---
PL0, PL1 = at(452, 488, P1), at(-60, 462, P1)                    # the road of planks
TR0, TR1 = at(-60, 432, P1), at(-60, 292, P1)                    # the trestle bridge, under which the water leads through
BO0, BO1 = at(-60, 268, P1), at(-60, 236, P1)                    # the boathouse
LINE = P0 - 78
W0, W1 = 34.0, near(bay, -200, 262)                              # where the short cut is water
main.free += [(P0 - 34, P1 + 12, "sound"), (PL0, PL1, "planks"), (TR0, TR1, "trestle")]
bay.free.append((14, W1 + 4, "water"))
SAND0, SAND1 = 300.0, 370.0                                      # a sandbank half-way
bay.ground("gravel", SAND0, SAND1).ground("wood", 0, W0).ground("wood", W1, bay.length)

# --- the islands: hills on lines ---
#        from         to           round  high
ISLES = [(-196, -30, -196, 180, 74, 5), (-196, -34, 214, -34, 66, 3.2), (-186, 206, -60, 214, 50, 7), (-150, 60, 60, 60, 60, 9), (-60, 214, -60, 262, 40, 4),
         (430, -20, 600, -20, 64, 4), (596, 20, 596, 176, 74, 7), (724, 176, 724, 300, 72, 18), (650, 420, 690, 440, 118, 37), (560, 300, 640, 260, 60, 12), (520, 500, 470, 500, 40, 5),
         (322, 520, 336, 526, 24, 4.5), (246, 418, 262, 414, 20, 3.4), (120, 552, 150, 548, 24, 5), (56, 440, 60, 436, 15, 3), (-20, 566, 10, 570, 34, 6), (-120, 470, -112, 468, 17, 4), (-20, 400, -10, 396, 13, 2.6),
         (180, 300, 210, 310, 42, 9), (330, 250, 340, 240, 26, 5), (-330, 380, -300, 400, 60, 12), (860, 80, 860, 160, 40, 9), (330, -190, 400, -200, 50, 8), (60, 700, 160, 720, 60, 12)]


def ground(x, y):
    x, y = np.asarray(x, float), np.asarray(y, float)
    h = np.full(np.shape(x), -7.0)
    for x0, y0, x1, y1, r, high in ISLES:
        dx, dy = x1 - x0, y1 - y0
        t = np.clip(((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy), 0, 1)
        d = np.hypot(x - x0 - t * dx, y - y0 - t * dy) + bumps(x, y) * 5
        h = np.maximum(h, np.interp(d, [0, r * .45, r * .85, r, r + 16], [high, high * .86, max(1.6, high * .3), .1, -7]))
    return h + fine(x, y) * .5


land = Land(w, ground, near=3.0, far=24.0)

# --- the road itself ---
for a, b, kind in ((0, P0, "concrete"), (P1, PL0, "noon"), (TR1, main.length, "noon")):
    paved(w, main, a, b, kind=kind)
for a, b in ((PL0, TR1),):
    paved(w, main, a, b, kind="wood_deck", lanes=1)
paved(w, bay, 0, W0, kind="wood_deck", lanes=1)
paved(w, bay, SAND0, SAND1, kind="gravel", lanes=1)
paved(w, bay, W1, None, kind="wood_deck", lanes=1)
bridge(w, main, P0 - 34, P0, thick=2.4, side="quay", under="concrete", piers=0, rails=False, wide=2.5, span=17)
bridge(w, main, P1, P1 + 12, thick=2.4, side="quay", under="concrete", piers=0, rails=False, wide=2.5, span=12)
bridge(w, main, PL0, PL1, thick=1.4, side="wood_deck", under="wood_deck", piers=0, rails=False, wide=.8, span=16)
bridge(w, main, TR0, TR1, thick=.7, side="wood_deck", under="wood_deck", piers=0, rails=False, wide=.4, span=16)
WATER = at(*bay.line.at(near(bay, -60, 350))[0][:2], TR0 - 20)     # where the short cut goes through under it
for s in np.arange(TR0 + 6, TR1, 12):
    if abs(s - WATER) > 11:
        p, f, u, d = main.frame(s)
        for x in (-6, 6):
            panel(w, p + d * x - UP * 5.5, d, UP, .7, 10, "wood_deck", ("legs", round(s // 40)), BOTH, ALWAYS, (22, 320))
bridge(w, bay, 10, W0, thick=.8, side="wood_deck", under="wood_deck", piers=0, rails=False, wide=.3, span=16)


def between(a, b, *holes):
    """What is left of a stretch without some others."""
    for lo, hi in sorted(holes):
        if a < lo < b:
            yield a, lo
        if lo < b:
            a = max(a, hi)
    if b > a + 2:
        yield a, b


def cutout(r, side, a, b, tex, high, off=.3, step=16.0, cover=4.0, low=0.0, layer=ALWAYS):
    """A fence, a rope: a picture with holes that runs along the road."""
    for lo, hi in pieces(r, a, b):
        s = steps(lo, hi, step)
        x = side * (r.halves(s)[int(side > 0)] + off)
        p, q = r.place(s, x, np.full(len(s), low)), r.place(s, x, np.full(len(s), low + high))
        for i in range(len(s) - 1):
            u = s[i] * 128 / cover % 128
            v = u + (s[i + 1] - s[i]) * 128 / cover
            w.face([p[i], q[i], q[i + 1], p[i + 1]], [(u, 128), (u, 0), (v, 0), (v, 128)], tex, BOTH | CLEAR | GLOW, layer, ("road", r.name, round(lo, 1)))
    r.side(side, "wall", a, b)


for side in (-1, 1):
    out = [(C0 - 80, C0 + 26)] if side < 0 else [(C1 - 76, C1 + 90)]
    for a, b in between(0, main.length, (P0 - 34, P1 + 12), (PL0, PL1), (TR0, TR1), (BO0 - 4, BO1 + 4), *out):
        edge(w, main, side, a, b)
    for a, b in between(PL0, PL1, *out):
        cutout(main, side, a, b, "buoys", 1.6, cover=8, low=-.55)
    cutout(main, side, TR0, TR1, "fence_white", 1.2)
    cutout(bay, side, W0 + 2, SAND0, "buoys", 1.6, cover=8, low=-.55)      # where the way is on the water; they hold whoever is too fast
    cutout(bay, side, SAND1, W1 - 2, "buoys", 1.6, cover=8, low=-.55)
    cutout(bay, side, 15, W0 + 2, "fence_white", 1.2)
    cutout(bay, side, W1 - 2, bay.length - 26, "fence_white", 1.2)
    cutout(main, side, P0 - 34, P0 - 1, "fence_white", 1.2)
    cutout(main, side, P1 + 1, P1 + 12, "fence_white", 1.2)
    main.side(side, "water", P0, P1)
for x, y, side, half in ((566, 40, -1, 52), (610, 160, 1, 40), (708, 198, -1, 40), (700, 470, -1, 60), (440, 486, -1, 40), (405, 460, 1, 34), (-40, 480, -1, 52), (-78, 230, 1, 40), (-180, 200, -1, 40), (-178, 20, -1, 44)):
    s = at(x, y, P1)
    curb(w, main, side, s - half, s + half)

# --- the ground ---
# Ground and water have lamp styles of their own (they always burn), so that the compiler does not put them into one piece
# with the road: the road is painted first, and what lies under it is not painted at all.
GROUND_, WATER_ = 15, 16
UNDER = 17                                                       # the water where the ship lies at first: not there as long as it does (gp_ferry.c)
w.style = GROUND_
land.lay(lambda x, y, z, steep: "granite" if steep > .3 or z > 20 or z < 2.6 or bumps(x * 2.1 + 90, y * 2.1) > .42 else "meadow", reach=22.0, cell=lambda r, a, b: 16 if turning(r, a, b) < 60 else 26 if turning(r, a, b) < 100 else 42,
         mid_reach=70.0, far_cell=80.0, far_reach=330.0, skip=lambda x, y, z: z < -2.2, closed=True)
w.style = WATER_
high = lambda x, y: float(ground(x, y)) > 2.2
# In small tiles where one is near, in large ones farther out: a small one more often lies wholly under land, or under the ship.
NEAR_ = np.r_[[main.line.at(s)[0][:2] for s in np.arange(0, main.length, 20.0)], [bay.line.at(s)[0][:2] for s in np.arange(0, bay.length, 20.0)]]
q = main.line.at(P0 + FLAP + 2)[0]
SHIP = (q[0], q[0] + DECK - 4, q[1] - 8.4, q[1] + 8.4)             # the pier's straight runs due east
for x in np.arange(-520, 1000, 95.0):
    for y in np.arange(-420, 860, 95.0):
        if x < SHIP[1] and x + 95 > SHIP[0] and y < SHIP[3] and y + 95 > SHIP[2]:
            X_ = sorted({x, x + 95, *(v for v in SHIP[:2] if x < v < x + 95)})
            Y_ = sorted({y, y + 95, *(v for v in SHIP[2:] if y < v < y + 95)})
            for a, b in zip(X_, X_[1:]):
                for c, d in zip(Y_, Y_[1:]):
                    inside = SHIP[0] - 1 < a and b < SHIP[1] + 1 and SHIP[2] - 1 < c and d < SHIP[3] + 1
                    if not inside and all(high(u, v) for u in (a, (a + b) / 2, b) for v in (c, (c + d) / 2, d)):
                        continue
                    w.style = UNDER if inside else WATER_
                    w.face([(a, c, 0), (a, d, 0), (b, d, 0), (b, c, 0)], [((u - x) * 6.4, -(v - y) * 6.4) for u, v in ((a, c), (a, d), (b, d), (b, c))], "sea_north", 0, ALWAYS, ("under" if inside else "sea", int(a), int(c)))
            w.style = WATER_
            continue
        close = np.hypot(NEAR_[:, 0] - x - 47.5, NEAR_[:, 1] - y - 47.5).min() < 95
        half = 11.9 if close else 47.5
        sea(w, 0.0, x, y, x + 95, y + 95, cell=half * 2 if not close else 23.75, tex="sea_north", cover=20, skip=lambda u, v: all(high(u + i, v + j) for i in (-half, 0, half) for j in (-half, 0, half)))
apart(w)


# --- houses ---
def hamlet(r, side, a, b, seed, off=4.0, colours=("house_red", "house_red", "house_ochre", "house_white"), floors=(1, 2, 2), every=17.0, gaps=.15):
    """Wooden houses along a road, their gables to it or their long sides."""
    rng = np.random.default_rng(seed)
    s = a
    while s < b:
        long, deep = float(rng.uniform(8, 13)), float(rng.uniform(6.5, 8))
        gable = rng.random() < .45
        l, dp = (deep, long) if gable else (long, deep)
        q = r.place(s + l / 2, side * (float(r.halves(np.array([s + l / 2]))[int(side > 0)][0]) + off + dp / 2))
        f = r.line.at(s + l / 2)[1]
        yaw = np.degrees(np.arctan2(f[1], f[0])) + (90 if gable else 0)
        if rng.random() > gaps and free_of(w, q[0], q[1], max(l, dp) / 2 + .5, but=(r,)):
            tex = str(rng.choice(colours))
            with seen_from(w, -side * r.line.at(s + l / 2)[3]):
              house(w, (q[0], q[1], q[2] - .2), (long, deep), yaw, wall=tex, roof="roof_black", windows=tex, floors=int(rng.choice(floors)), base=-4.0, pitch=.42, tag=("hamlet", r.name, side, int(s // 34)))
        s += l + float(rng.uniform(1.5, every - 9))


hamlet(main, 1, P1 + 24, at(600, 170, P1), 5)
hamlet(main, -1, P1 + 30, at(560, 30, P1), 6)
hamlet(main, -1, at(590, 90, P1), at(650, 184, P1), 7)
hamlet(main, 1, at(640, 168, P1), at(724, 240, P1), 8)
hamlet(main, -1, at(724, 210, P1), at(724, 300, P1), 9, gaps=.4)
hamlet(main, -1, 8, LINE - 40, 10, floors=(2, 2, 3))
hamlet(main, 1, at(-110, 0, P1), main.length - 4, 11)
hamlet(main, -1, at(-196, 90, P1), at(-196, 20, P1), 12)
hamlet(main, 1, at(-100, 214, P1), at(-196, 150, P1), 13)

# On the skerries beside the planks somebody has a summer house, and guests.
for x, y, yaw, tex in ((330, 524, 20, "house_red"), (134, 552, -10, "house_white"), (-8, 570, 30, "house_ochre"), (252, 414, 70, "house_red"), (196, 306, 0, "house_red"), (336, 246, 40, "house_ochre"),
                       (-314, 390, 80, "house_white"), (862, 120, 90, "house_red"), (364, -196, 0, "house_ochre"), (-116, 470, 10, "house_red")):
    house(w, (x, y, float(land.height(x, y)) - .3), (8, 6), yaw, wall=tex, roof="roof_black", windows=tex, floors=1, base=-2.5, pitch=.5, tag=("hut", round(x)))
    cross(w, (x + 7, y - 5, float(land.height(x + 7, y - 5)) - .4), 7, 9, "birch", ("hut", round(x)), ALWAYS, 30)
# Red and white edges on the planks, and a white line down their middle.
for side in (-1, 1):
    for a, b in between(PL0, TR1, *([(C0 - 80, C0 + 26)] if side < 0 else [])):
        curb(w, main, side, a, b, wide=.6, step=16)

# --- the boathouse over the road ---
p0, f, u, d = main.frame((BO0 + BO1) / 2)
f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
L, B, H = BO1 - BO0, 11.0, 7.2
inside = zone(w, "shed", hide=[(BO0 - 1, BO1 + 110)])            # its outside is nothing to whoever is in it or past it
for side in (-1, 1):
    border(w, main, side, BO0, BO1, "boathouse", high=H, off=.6, cover=8, step=16)
with inside:
    for side in (-1, 1):
        q = p0 + d * side * 9.6                                      # what one sees of it from outside
        panel(w, q + UP * (H / 2 - 1), -f * side, UP, L, H + 2, "house_red", ("shed",), 0, uv=(128 * 8, 128 * 3))
    for s, way in ((BO0, 1), (BO1, -1)):                             # its gables, with a gate as wide as the road
        q = main.line.at(s)[0]
        e = d * way
        for x in (-8.8, 8.8):
            panel(w, q + e * x + UP * (H / 2 - 1), e, UP, 1.8, H + 2, "house_white", ("shed",), 0, uv=(20, 200))
        w.face([q - e * 9.7 + UP * H, q + UP * (H + 5.4), q + e * 9.7 + UP * H], [(0, 128), (150, 0), (300, 128)], "house_red", 0, ALWAYS, ("shed",))
    for side in (-1, 1):
        a, b = p0 + d * side * 10.4 + UP * (H - .4) - f * (L / 2 + .8), p0 + UP * (H + 5.5) - f * (L / 2 + .8)
        c = [a, b, b + f * (L + 1.6), a + f * (L + 1.6)]
        w.face(c if side < 0 else c[::-1], [(0, 380), (0, 0), (1090, 0), (1090, 380)], "roof_black", BOTH, ALWAYS, ("shed",))
main.room("hall", BO0, BO1).side(0, "wall", BO0, BO1)

# --- the ferry as it lies in the first lap: its flaps; the ship itself is a figure ---
for name, a, b in (("flap_a", P0 - 1.5, P0 + FLAP + 1), ("flap_b", P0 + FLAP + DECK - 1, P1 + 1.5)):
    w.group = name
    s = np.linspace(a, b, 4)
    n = len(s)
    strip(w, main, s, np.c_[np.full(n, -6.8), np.full(n, .04)], np.c_[np.full(n, 6.8), np.full(n, .04)], "steel_deck", ROAD, ALWAYS, None)
    for x in (-6.8, 6.8):
        q0, q1 = main.place(s, np.full(n, x), np.full(n, .0)), main.place(s, np.full(n, x), np.full(n, 1.1))
        for i in range(n - 1):
            w.face([q0[i], q1[i], q1[i + 1], q0[i + 1]], [(0, 128), (0, 0), (640, 0), (640, 128)], "leap_lip", BOTH, ALWAYS, None)
    w.group = None
    w.thing("gate", main, (a + b) / 2, name=name, p=(0, 0, 0, 1))
w.thing("area", main, P0, name="sound_begins")
w.thing("area", main, P1, name="sound_ends")

# --- trees, people ---
nice = lambda x, y, z: z > 2.4 and bumps(x * 2.1 + 90, y * 2.1) < .4
scatter(w, land, "birch", (7.5, 9.5), lambda x, y, z: nice(x, y, z) and z < 16, 7, 46, 3)
scatter(w, land, "fir", (5, 9), lambda x, y, z: z > 2.6 and bumps(x + 400, y) > -.1, 6, 60, 4)
scatter(w, land, "bush", (3, 2), lambda x, y, z: z > 2 and z < 30, 9, 26, 5)
for side in (-1, 1):
    people(w, main, side, LINE - 40, P0 - 34, seed=20 + side, gaps=.1)
    people(w, main, side, P1 + 14, P1 + 60, seed=22 + side, gaps=.2)
    banners(w, main, side, P0 - 32, P0 - 2, every=10)
    banners(w, main, side, P1 + 2, P1 + 24, every=10)
    banners(w, main, side, at(690, 480, P1), at(600, 500, P1), every=18)
    banners(w, main, side, TR0 + 4, TR1 - 4, every=20, off=.6)
people(w, main, 1, at(724, 420, P1), at(660, 500, P1), seed=31)
people(w, main, -1, BO1 + 8, at(-110, 214, P1), seed=32)
people(w, main, -1, at(-196, 60, P1), at(-150, 0, P1), seed=33)
for s in (LINE - 60, LINE - 30, P1 + 34, P1 + 70, at(590, 120, P1), at(724, 260, P1), at(-150, 214, P1), at(-100, 0, P1), at(-30, 0, P1)):
    pennants(w, main, s)

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .03)], np.c_[np.full(2, 7.5), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_c", "board_ads_d"], wide=7, high=3, bottom=6.2)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, C0, bay, often=35)
way_sign(w, main, C0, bay)
for s in (P0 + .3, P1 - .3):
    end_face(w, main, s, 4.5, "granite")
lip_marks(w, main, LEAP)
pad(w, main, P0 - 26, 0, wide=6)
pad(w, main, P0 + FLAP + 22, 0, wide=5)
pad(w, main, at(724, 262, P1), 3)
pad(w, main, LEAP - 26, 0, wide=5)
pad(w, main, at(300, 454, P1), -3)
pad(w, main, BO0 + 6, 0)
tapes(w, main, P1 + 40, 0)
tapes(w, main, at(676, 176, P1), 0)
tapes(w, main, at(352, 452, P1), 0)
tapes(w, main, at(-196, 60, P1), 0)
bulbs(w, main, 30, 4, 0)
bulbs(w, main, at(572, 36, P1), -5, -5.5)
bulbs(w, main, at(596, 150, P1), 5, 5.5)
bulbs(w, main, at(706, 190, P1), -5, -5.5)
bulbs(w, main, at(716, 440, P1), -5, -5.5)
bulbs(w, main, LEAP + 52, 0, 0)
bulbs(w, main, at(200, 494, P1), 4, 0)
bulbs(w, main, at(-46, 486, P1), -5, -5)
bulbs(w, main, TR0 + 40, 3, -3)
bulbs(w, main, at(-188, 18, P1), -5, -5)
for s in (60, SAND1 - 14, bay.length - 90):                      # the second one where one leaves the sandbank: water carries only who is fast
    pad(w, bay, s, 0, wide=4)
bulbs(w, bay, 120, 0, 0)
bulbs(w, bay, 260, 0, 0)
w.write("build/gp_ferry.raw")
