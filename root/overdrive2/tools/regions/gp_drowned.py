"""DROWNED ROAD, the first track of the MIDNIGHT CUP: a causeway over the flats by moonlight, and the tide comes in.

From the promenade down a slipway onto the sand: a paved way between poles, through the ribs of an old ship, round the
church of a village that the sea took, along its street without roofs. Back up on a motorway on pillars that breaks off in
the middle, home past the big wheel. A wreck lies on the inside, and one can drive through its hull: deep sand, for whoever has a push.

    first lap      low water: sand, pools, people with lanterns among the walls
    second lap     the first water comes over the way
    third lap      the sea has closed over both. Only the pale stones along its edges say where the way is; the car floats,
                   waves come towards one, and boats lie in the street where people stood

Sand and way are the same faces all the time; only their pictures change (gp_drowned.c, texture.h: textures_turn).
"""
import numpy as np
from kit import *
from kit.street import _panel

bright(False)
w = World("gp_drowned", horizon="sea", dusk=(24, 38), dawn=(210, 45), rich=80, visibility=520)
bumps = noise(61, 120.0, 3)
Z = np.array([0, 0, 1.0])

main = circuit(w, "Way", [(420, 0), (-80, 0, 72), (-80, 300, 100), (70, 430, 80), (70, 690, 58), (330, 690, 60), (390, 500, 64), (640, 500, 70), (640, 0, 66)],
               [(420, 0, 6), (-30, 0, 6), (-80, 46, 5.6), (-80, 140, 0), (0, 370, 0), (70, 560, 0), (200, 690, 0), (390, 500, 0), (560, 500, 0), (640, 372, 0), (640, 262, 7), (640, 150, 7), (560, 0, 6)],
               width=15, lanes=3, ground="wet", sides=("soft", "soft"), lean=.2)
near_ = near
near = lambda x, y, r=main: near_(r, x, y)
LINE = near(250, 0)
F0, F1 = near(-80, 132), near(640, 378)                          # what lies as low as the sand
BREAK = near(640, 214)
leap(w, main, BREAK, gap=32, high=1.4, ramp=28)
BUMP = near(214, 690)
hump(w, main, BUMP, high=1.3, down=15, ramp=26)
C0, C1 = near(70, 472), near(476, 500)                           # through the wreck
keel = way(w, "Keel", [main.at(C0).out(12), (82, 576, 0, 80), (150, 624, 0, 76), (262, 568, 0, 130), (352, 488, 0, 110), main.at(C1).into(12)], width=9, lanes=1, ground="salt", sides=("soft", "soft"), bank=0)
D0, D1 = near(192, 601, keel) + 6, near(192, 601, keel) + 56     # deep sand, inside the wreck
keel.ground("sand", D0, D1)
H0, H1 = near(192, 601, keel), near(246, 574, keel)              # its hull
UP0, UP1 = near(640, 330), near(600, 0)                          # the motorway on its pillars
main.side(0, "rail", UP0, main.length).side(0, "rail", 0, F0 - 20)

main.ground("cobbles", F0, F1)

# --- land ---
def ground(x, y):
    """The town on its low cliff in the south; everything else lies under the sand."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    h = np.interp(y, [-260, -130, -30, 8, 14], [44, 24, 6, 5.2, -4])
    return h + bumps(x, y) * np.clip((-y - 14) / 40, 0, 1) * 9


land = Land(w, ground, near=2.0, far=22.0)
main.free += [(UP0, UP1, "bridge"), (F0 - 60, F1, "way")]
keel.free.append((0, keel.length, "way"))

# --- the way over the sand ---
TILE = 8.0                                                       # points of a picture to the metre


def tideway(r, a, b, half=8.0, near_=.3, far=2.0):
    """1 / 1 per piece of road: the whole width in one picture."""
    for s0, s1 in pieces(r, a, b):
        radius = turning(r, s0, s1)
        tag = ("road", r.name, round(s0, 1))
        e_ = next(e for e in r.edges() if e[0] - 1e-6 <= (s0 + s1) / 2 <= e[1] + 1e-6)
        for layer, k in ((NEAR, near_), (FAR, far)):
            s = steps(s0, s1, min(16 if layer == NEAR else 48, np.sqrt(8 * radius * k)))
            left, right = r.halves(s, e_)
            n = len(s)
            e = lambda x: np.c_[x, np.zeros(n)]
            strip(w, r, s, e(np.full(n, -half)), e(np.full(n, half)), "tide_way_0", ROAD | WET, layer, tag, size=(16.0, 16.0))
            for x0, x1 in ((-left, -np.full(n, half)), (np.full(n, half), right)):
                if (x1 - x0 > .1).any():
                    strip(w, r, s, e(x0), e(np.maximum(x1, x0)), "tide_flat_0", ROAD | WET, layer, tag, size=(16.0, 16.0))


tideway(main, F0, F1)
for s0, s1 in pieces(keel, 0, None):                             # only sand, a little higher than the rest of it
    s = steps(s0, s1, min(16, np.sqrt(8 * turning(keel, s0, s1) * .5)))
    n = len(s)
    strip(w, keel, s, np.c_[np.full(n, -4.5), np.full(n, -.02)], np.c_[np.full(n, 4.5), np.full(n, -.02)], "tide_flat_0", ROAD | WET, ALWAYS, ("road", keel.name, round(s0, 1)), size=(9.0, 16.0))
paved(w, main, 0, F0, kind="noon")
paved(w, main, F1, BREAK, kind="concrete")
paved(w, main, BREAK + 32, UP1, kind="concrete")
paved(w, main, UP1, None, kind="noon")

LINES = [r.line.p[::6, :2] for r in w.roads]
POINTS = np.vstack(LINES)


def aside(x, y):
    """A corner of the sand; none lies under a road, where it would be in the dark."""
    d = POINTS - [x, y]
    far = np.hypot(*d.T)
    k = far.argmin()
    if far[k] < 11 and y > 20:
        x, y = np.array([x, y]) - d[k] / max(far[k], .1) * (11.5 - far[k])
    return np.array([x, y, -.28])


w.style = 16
CELL = 48.0
for i in range(-14, 26):                                         # the sand, or the sea, as far as the haze
    for j in range(0, 26):
        x, y = i * CELL, 9 + j * CELL
        gap = np.hypot(*(POINTS - [x + 24, y + 24]).T).min()
        if gap > 420 or (gap > 170 and (i % 4 or j % 4)):
            continue
        k = 4 if gap > 170 else 1                                # far out in tiles four times as large
        if k == 1 or min(np.hypot(*(POINTS - [x + a, y + b]).T).min() for a in (24, 72, 120, 168) for b in (24, 72, 120, 168)) > 170:
            c = [aside(x, y), aside(x, y + CELL * k), aside(x + CELL * k, y + CELL * k), aside(x + CELL * k, y)]
            w.face(c, [(p[0] * TILE, -p[1] * TILE) for p in c], "tide_flat_0", WET, ALWAYS, ("flat", i // 4, j // 4))
w.style = 0


class state(zone):
    """Faces that are there only at one state of the tide: named `ebb_...` or `flood_...` (gp_drowned.c)."""

    def __init__(self, name):
        super().__init__(w, name, show=[(0, 1)])
        self.name = name


# --- poles and lamps along the way ---
for k, s in enumerate(np.arange(F0 + 6, F1, 16.0)):
    for side in (-1, 1):
        if side > 0 and (C0 - 66 < s < C0 + 14 or C1 - 14 < s < C1 + 70):
            continue
        p, f, u, d = main.frame(s, side * 9.4)
        tag = ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1))
        _panel(w, p + Z * 1.5, d, Z, .6, 3.6, "snow_pole", tag, BOTH | CLEAR | GLOW, NEAR)
        w.lamp(p + Z * 3.5, (255, 176, 80) if side < 0 else (90, 240, 220), .62, LAMP_ROW, 13, 30, tag)
for k, s in enumerate(np.arange(8, keel.length - 6, 14.0)):
    if H0 - 4 < s < H1 + 4:
        continue
    for side in (-1, 1):
        p, f, u, d = keel.frame(s, side * 6.8)
        if min(np.hypot(*(main.line.p[:, :2] - p[:2]).T)) < 11:
            continue
        _panel(w, p + Z * 1.0, d, Z, .6, 2.6, "snow_pole", ("keel", int(s // 60)), BOTH | CLEAR | GLOW, NEAR)
        w.lamp(p + Z * 2.4, (255, 90, 60), .5, LAMP_ROW, 10, 18, ("keel", int(s // 60)))
spots(w, main, F0, F1, ((120, 170, 255), (255, 190, 120)), every=52, high=9, reach=26, power=80)

# --- refuges ---
for x, y in ((-104, 210), (-46, 420), (40, 560), (250, 724), (420, 610), (520, 526), (664, 430)):
    s = near(x, y)
    side = 1 if (np.array([x, y, 0]) - main.line.at(s)[0]) @ main.line.at(s)[3] > 0 else -1
    p, f, u, d = main.frame(s, side * 15)
    cross(w, p - Z * .5, 5.6, 13, "refuge", ("refuge", int(s)), ALWAYS, 30)
    w.lamp(p + Z * 12, (255, 60, 40), 1.2, LAMP_BLINKS, 20, 60, ("refuge", int(s)))
    w.lamp(p + Z * 9, (255, 210, 120), .5, 0, 16, 60, ("refuge", int(s)))

# --- the ribs of a ship ---
R0, R1 = near(-46, 330), near(28, 394)
for k, s in enumerate(np.linspace(R0, R1, 9)):
    p, f, u, d = main.frame(s)
    f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
    big = np.sin(np.pi * (k + 1.2) / 10.4) * .35 + .65
    for side in (-1, 1):
        rib = [(9.2, -.4), (11.6 * big + .8, 5.0 * big), (10.6 * big, 9.6 * big), (7.4 * big, 13.0 * big + (k * 7 % 3) * .5)]
        for (x0, z0), (x1, z1) in zip(rib, rib[1:]):
            a, b = p + d * side * x0 + Z * z0, p + d * side * x1 + Z * z1
            w.face([a - f * .55, b - f * .45, b + f * .45, a + f * .55], [(0, 60), (0, 0), (20, 0), (20, 60)], "wood_deck", BOTH, ALWAYS, ("ribs", k // 3))
            w.face([a - d * .4, b - d * .3, b + d * .3, a + d * .4], [(0, 60), (0, 0), (20, 0), (20, 60)], "wood_deck", BOTH, NEAR, ("ribs", k // 3))
    if k % 2 == 0:
        lanterns(w, main, s, colours=((255, 170, 80), (255, 210, 130)), many=5, high=8.6 * big, wide=8.6 * big, size=.5)
        w.lamp(p + Z * 6, (255, 180, 100), .1, 0, 22, 150, ("ribs", k // 3), glow=False)

# --- the wreck ---
at = np.linspace(H0, H1, 5)
for a, b in zip(at, at[1:]):
    for side in (-1, 1):
        lo, hi = [keel.place(s, side * 5.0, -.6) for s in (a, b)], [keel.place(s, side * 7.6, 8.4) for s in (a, b)]
        c = [lo[0], hi[0], hi[1], lo[1]]
        u = 128 * a / 30, 128 * b / 30
        w.face(c, [(u[0], 128), (u[0], 0), (u[1], 0), (u[1], 128)], "hull", BOTH, ALWAYS, ("wreck", 0))
    m = keel.place((a + b) / 2, 0, 5.0)
    w.lamp(m, (255, 150, 70), .8, LAMP_ROW, 20, 90, ("wreck", 0))
    p, q = keel.place(a, -7.6, 8.2), keel.place(a, 7.6, 8.2)      # what is left of its deck beams
    f = keel.line.at(a)[1]
    w.face([p - f * .5, p + f * .5, q + f * .5, q - f * .5], [(0, 0), (0, 16), (128, 16), (128, 0)], "rust_plate", BOTH, ALWAYS, ("wreck", 1))
p, f, u, d = keel.frame(H0 + 8)
f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
box(w, p + d * 9.4 + Z * 10, (12, 5, 6), f, "liner_ports", ("wreck", 1), metre=10)
box(w, p + d * 9.0 + Z * 16, (4, 4, 7), f, "rust_plate", ("wreck", 1))
p, f, u, d = keel.frame(H1)
for side in (-1, 1):                                             # its bow has broken off and stands beside the way
    a = p + f * 6 + d * (side * 5 + 13)
    tip = p + f * 26 + d * 15
    w.face([a - Z * .6, a + Z * 8.4 + d * side * 1.5, tip + Z * 13, tip - Z * .6][::1], [(0, 128), (0, 0), (110, 0), (110, 128)], "hull", BOTH, ALWAYS, ("wreck", 2))

# --- the drowned village ---
CH = np.array([124.0, 648.0, 0])                                 # its church, inside the bend
for k, (f, d) in enumerate((((1, 0, 0), (0, 1, 0)), ((0, 1, 0), (1, 0, 0)))):
    f, d = np.array(f, float), np.array(d, float)
    for side in (-1, 1):
        a = CH + d * side * 4 - Z * .5
        c = [a - f * 4, a - f * 4 + Z * 24.5, a + f * 4 + Z * 24.5, a + f * 4]
        w.face(c, [(0, 128), (0, 0), (128, 0), (128, 128)], "steeple", BOTH, ALWAYS, ("church", 0))
for a, b in (((-1, -1), (1, -1)), ((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1))):
    w.face([CH + [a[0] * 4.4, a[1] * 4.4, 24], CH + Z * 37, CH + [b[0] * 4.4, b[1] * 4.4, 24]], [(0, 128), (32, 0), (64, 128)], "roof_black", BOTH, ALWAYS, ("church", 0))
w.lamp(CH + Z * 37.6, (150, 255, 240), 1.6, 0, 26, 40, ("church", 0))
w.lamp(CH + [-9, 9, 12], (255, 220, 150), .1, 0, 34, 420, ("church", 0), glow=False)


def walls(x, y, long, yaw, high=5.6, tag=None):
    """1 / 1. A wall of a house that has no others any more."""
    a = np.radians(yaw)
    _panel(w, (x, y, high / 2 - .5), (np.cos(a), np.sin(a), 0), Z, long, high, "ruin", tag or ("ruin", int(x // 70), int(y // 70)), BOTH | CLEAR)


for side in (-1, 1):
    walls(154, 648 + side * 8, 30, 0, 7.5, ("church", 1))        # the nave
for k, s in enumerate(np.arange(near(118, 690), near(322, 672), 17.0)):
    for side in (-1, 1):
        if abs(s - BUMP) < 4 and side > 0:
            continue
        p, f, u, d = main.frame(s, side * (12.6 + (k * 5 % 3)))
        yaw = np.degrees(np.arctan2(f[1], f[0]))
        walls(p[0], p[1], 14.5, yaw, 5.4 + (k * 3 + side) % 3 * 1.1)
        if (k + side) % 2:
            q = main.frame(s + 7, side * 19)[0]
            walls(q[0], q[1], 12, yaw + 90, 5.0)
for x, y, yaw in ((190, 640, 20), (226, 640, 80), (280, 640, 10), (330, 590, 60), (420, 540, 100), (92, 740, 0), (140, 752, 70), (440, 460, 10), (60, 610, 90)):
    if free_of(w, x, y, 9):
        walls(x, y, 15, yaw, 5.8)
spots(w, main, near(110, 690), near(326, 680), ((255, 170, 90), (255, 200, 120), (90, 230, 220)), every=30, high=7, reach=24, power=110)
for s in (near(104, 684), near(300, 690)):                       # what is left of the gates of the village
    arch(w, main, s, "cyan", high=6.8, off=1.0)
for a, b, side in ((near(70, 640), near(128, 690), -1), (near(290, 690), near(344, 640), -1), (near(380, 540), near(404, 506), 1), (near(590, 500), near(640, 440), -1), (near(-80, 270), near(-40, 336), -1), (near(40, 404), near(70, 460), 1)):
    bend_boards(w, main, a, b, side, off=3.6, every=12.0, size=3.0, bottom=1.4)

with state("ebb_people"):                                        # they have come out to see it, and look at the clock now and then
    for a, b, side in ((near(140, 690), near(290, 690), 1), (near(70, 470), near(70, 600), -1), (near(-80, 180), near(-80, 260), -1)):
        for s in np.arange(a, b, 24.0):
            p, f, u, d = main.frame(s, side * 11.4)
            _panel(w, p + Z * 1.6, f, Z, 10, 3.8, "crowd_night_a", None, BOTH | CLEAR | GLOW)
with state("ebb_boats"):
    for x, y, turn in ((-112, 170, 100), (-40, 290, 30), (20, 470, 80), (170, 716, 0), (300, 740, 20), (360, 560, 80), (470, 530, 10), (560, 470, 0), (670, 460, 90), (130, 470, 40)):
        a = np.radians(turn)
        _panel(w, (x, y, 3.0), (np.cos(a), np.sin(a), 0), Z, 11, 8.6, "boat_aground", None, BOTH | CLEAR)
with state("flood_boats"):
    for x, y, turn in ((-112, 170, 100), (-40, 290, 30), (20, 470, 80), (170, 716, 0), (300, 740, 20), (360, 560, 80), (470, 530, 10), (560, 470, 0), (670, 460, 90), (130, 470, 40), (250, 712, 0), (60, 570, 90), (-110, 260, 95), (600, 540, 0)):
        a = np.radians(turn)
        _panel(w, (x, y, 3.9), (np.cos(a), np.sin(a), 0), Z, 11, 8.6, "boat_afloat", None, BOTH | CLEAR | GLOW)

# --- the motorway ---
at = UP0
for a, b in ((UP0, BREAK), (BREAK + 32, UP1)):
    bridge(w, main, a, b, ground=lambda x, y: -1.0 if y > 14 else 5.0, piers=36.0, rails=False, span=14)
for side in (-1, 1):
    for a, b in ((UP0 - 30, BREAK - 2), (BREAK + 34, UP1)):
        border(w, main, side, a, b, tex="barrier_concrete", off=.05, glow=False)
spots(w, main, UP0, UP1, ((255, 170, 80), (255, 190, 110)), every=36, high=8, reach=24, power=80)
for s in (UP0 + 20, near(640, 270), BREAK - 4, near(640, 130)):
    arch(w, main, s, "amber", high=6.6, off=.6)
s = BREAK
q = np.array([s - 1.6, s])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .04)], np.c_[np.full(2, 7.5), np.full(2, .04)], "leap_lip", GLOW, ALWAYS, ("lip", 0), size=(2.0, 2.0))

end_face(w, main, BREAK - .3, 1.5)
lip_marks(w, main, BREAK + 34.6)                                  # bright, so that one sees from the air where one has to get to
end_face(w, main, BREAK + 32.3, 8.0)                             # it stands on a solid foot where one lands

# --- the promenade ---
W0, W1 = 0.0, F0 - 6
for a, b in ((UP1, main.length), (W0, W1)):
    arched(w, main, a, b, foot=-.6, bay=26.0, sides=(1,))
arched(w, main, near(-60, 20), W1, foot=-.6, bay=26.0, sides=(-1,))
for a, b in ((UP1, main.length), (0, F0 - 12)):
    border(w, main, 1, a, b, tex="fence_white", off=.2, high=1.2, glow=False)
border(w, main, -1, near(-60, 20), F0 - 12, tex="fence_white", off=.2, high=1.2, glow=False)
edge(w, main, -1, UP1, main.length)
edge(w, main, -1, 0, near(-60, 20))
w.style = 15
land.lay(lambda x, y, z, steep: None if y > 12 else "rock_black" if steep > .6 else "grass" if y < -46 else "concrete_plain", reach=26.0, cell=30, mid_reach=80.0, far_cell=80.0, far_reach=240.0, closed=True)
w.style = 0
taken = []
village(w, land, main, -1, 0, near(-20, 0), off=9.0, wide=(12, 18), floors=(3, 5), rows=1, seed=3, taken=taken, fronts=.8, back=False)
village(w, land, main, -1, near(560, 0), main.length, off=9.0, wide=(12, 18), floors=(3, 5), rows=1, seed=5, taken=taken, fronts=.8, back=False)
crowd(w, main, -1, near(400, 0), near(150, 0), off=1.8, high=3.6)
crowd(w, main, 1, near(330, 0), near(190, 0), off=1.6, high=3.4)
crowd(w, main, -1, near(100, 0), near(-20, 0), off=1.8, high=3.4)
spots(w, main, UP1, main.length, ((255, 200, 130), (255, 170, 110)), every=30, high=8, reach=24, power=62)
spots(w, main, 0, F0 - 10, ((255, 200, 130), (255, 150, 120)), every=30, high=8, reach=24, power=62)
for s in np.r_[np.arange(12, near(-30, 0), 32.0), np.arange(near(540, 0), main.length - 10, 32.0)]:
    if abs(s - LINE) > 12:
        pennants(w, main, s, high=6.8, tall=2.0, over=1.6, tex="light_string")
for k, s in enumerate(np.arange(near(-78, 60), near(-80, 200), 17.0)):      # bathing huts at the foot of the wall
    for side in (-1, 1):
        p, f, u, d = main.frame(s, side * 21)
        _panel(w, (p[0], p[1], 1.7), f * side, Z, 16, 4.2, "beach_huts", ("huts", side, k // 3), BOTH | CLEAR | GLOW)

# --- the pier with the big wheel ---
PIER = 210.0
box(w, (PIER, 74, 5.4), (128, 13, .9), (0, 1, 0), "wood_deck", ("pier", 0), metre=16)
for y in np.arange(24, 138, 22.0):
    for x in (-5.6, 5.6):
        box(w, (PIER + x, y, 2.4), (.7, .7, 6), (0, 1, 0), "wood_deck", ("pier", 1), bottom=False, top=False)
for y in np.arange(22, 100, 26.0):
    for side in (-1, 1):
        _panel(w, (PIER + side * 6.3, y, 7.6), (0, 1, 0), Z, 13, 3.6, "stall_a" if (y // 26) % 2 else "stall_b", ("pier", 2), BOTH | GLOW)
for y in np.arange(16, 136, 24.0):
    for side in (-1, 1):
        w.lamp((PIER + side * 6.4, y, 11), (255, 220, 140), .8, LAMP_ROW, 16, 60, ("pier", 2))
WH = np.array([PIER, 124.0, 34.0])
RIM = [WH + 24 * np.array([np.cos(t), 0, np.sin(t)]) for t in np.linspace(0, 2 * np.pi, 13)]
for k, (a, b) in enumerate(zip(RIM, RIM[1:])):
    d, e = unit(a - WH), unit(b - WH)
    w.face([a, a + d * 1.9, b + e * 1.9, b], [(0, (k % 2) * 48 + 2), (0, (k % 2) * 48 + 13), (96, (k % 2) * 48 + 13), (96, (k % 2) * 48 + 2)], "tubes", BOTH | GLOW, ALWAYS, ("wheel", 0))
    if k % 2 == 0:
        n = np.cross(d, [0, 1.0, 0])
        w.face([WH - n * .12, a - n * .12, a + n * .12, WH + n * .12], [(0, 64), (0, 0), (8, 0), (8, 64)], "crane_steel", BOTH | GLOW, ALWAYS, ("wheel", 0))
for side in (-1, 1):
    foot = np.array([PIER + side * 9, 124.0, 5.6])
    w.face([foot - [.5, 0, 0], WH - [.4, 0, 0], WH + [.4, 0, 0], foot + [.5, 0, 0]], [(0, 128), (0, 0), (12, 0), (12, 128)], "crane_steel", BOTH | GLOW, ALWAYS, ("wheel", 0))
w.thing("area", place=tuple(WH), name="wheel_hub")

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .03)], np.c_[np.full(2, 7.5), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=7, high=3, bottom=6.2)

way_sign(w, main, C0, keel)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
w.thing("area", main, F0, name="sand_begins")
w.thing("area", main, F1, name="sand_ends")
w.thing("area", main, BREAK + 60, name="tide_turns")
cut(w, main, C0, keel, often=34)
pad(w, main, near(-80, 120), 0, wide=5)
pad(w, main, near(-20, 352), 4)
pad(w, main, near(70, 480), -4)
pad(w, main, BUMP - 34, 0, wide=5)
pad(w, main, near(356, 606), 4.5)
pad(w, main, near(520, 500), -4)
pad(w, main, BREAK - 34, 0, wide=5)
pad(w, main, near(500, 0), 4)
pad(w, keel, D0 - 12, 0, wide=3)
tapes(w, main, near(20, 0), 0)
tapes(w, main, near(70, 590), 0)
tapes(w, main, near(480, 500) + 30, 0)
tapes(w, main, BREAK + 74, 0)
bulbs(w, main, near(-70, 20), 4, 5.5)
bulbs(w, main, near(-80, 220), -5, 0)
bulbs(w, main, near(0, 370), 0, 0)
bulbs(w, main, near(84, 668), 5.5, 4)
bulbs(w, main, BUMP + 6, -4, 4)
bulbs(w, main, near(326, 676), 5.5, 4)
bulbs(w, main, near(384, 520), -5, -5.5)
bulbs(w, main, near(622, 484), 5.5, 4)
bulbs(w, main, BREAK + 40, 3, -3)
bulbs(w, main, near(610, 8), 5, 5.5)
bulbs(w, keel, (H0 + H1) / 2 - 10, 0, 0)
if __name__ == "__main__":
    w.write("build/gp_drowned.raw")
    print("lap", round(main.length), "keel", round(keel.length), "for", round(C1 - C0), "marks", [round(x) for x in (LINE, F0, C0, BUMP, C1, F1, UP0, BREAK, UP1)])
