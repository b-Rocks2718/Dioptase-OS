"""LIGHTHOUSE, the third track of the MIDNIGHT CUP: a storm, and a lighthouse as large as a hill.

The road goes up round it, twice and a quarter: once round the rock in one single drift, once round the square tower with
a drift at each corner, through a gallery with columns; at the top it runs past the lamp and falls down towards the sea, straight, with a jump in the middle of the fall. Over the mouth of the harbour onto the mole,
where the waves come over the wall, and home along the quay. The two beams go round all the time, and the road is
only really to be seen when one of them comes by.

Short cut: where the road winds round the basin, straight on along the outer wall, which has no rail and a gap in it, and
over which the waves come. In the last lap the
lamp stops turning and stands on whoever leads, and the waves reach over the whole mole (gp_spiral.c).
"""
import numpy as np
from kit import *
from kit.street import _panel

bright(False)
w = World("gp_spiral", horizon="sea", dusk=(250, 34), dawn=(70, 40), rich=80, visibility=520)
bumps = noise(71, 110.0, 3)
Z = np.array([0, 0, 1.0])
CX, CY = -90.0, 0.0                                              # the middle of the tower
R_LOW, R_TOP, EIGHTHS = 78.0, 62.0, 10                           # round the rock, and then half the side of the square tower

corners, heights = [], []
for k in range(EIGHTHS):
    r = R_LOW + (R_TOP - R_LOW) * k / (EIGHTHS - 1)
    a = np.pi - np.pi / 4 * (k + .5)
    q = CX + r / np.cos(np.pi / 8) * np.cos(a), CY + r / np.cos(np.pi / 8) * np.sin(a)
    corners.append((*q, r * .92))
    heights.append((CX + r * np.cos(a), CY + r * np.sin(a), 9 + 31 * (k + .5) / EIGHTHS))
for k, (x, y) in enumerate(((1, 1), (1, -1), (-1, -1), (-1, 1))):   # four corners, each a drift, with room between them to let go
    corners.append((CX + x * R_TOP, CY + y * R_TOP, 43))
    heights.append((CX + ((1, 0), (0, -1), (-1, 0), (0, 1))[k][0] * R_TOP, CY + ((1, 0), (0, -1), (-1, 0), (0, 1))[k][1] * R_TOP, 42 + 25 * (k + 1) / 4))
main = circuit(w, "Light", [(110, -210), (CX - R_LOW, -210, 66), *corners, (500, R_TOP, 62), (500, -210, 58), (376, -210, 48), (344, -108, 48), (270, -108, 48), (238, -210, 48)],
               [(110, -210, 6), (-100, -210, 6), (CX - R_LOW, -90, 7), *heights, (-40, R_TOP, 66), (14, R_TOP, 62), (120, R_TOP, 33), (218, R_TOP, 7.5), (262, R_TOP, 6), (400, R_TOP, 6), (500, -60, 6), (300, -108, 6), (180, -210, 6)],
               width=15, lanes=3, ground="wet", sides=("rail", "rail"))
near_ = near
near = lambda x, y, r=main, after=0.0: near_(r, x, y, after)
LINE = near(50, -210)
S0, S1 = near(CX - R_LOW, -20), near(CX + 6, R_TOP, after=near(CX - R_LOW, -20) + 800)      # the spiral
EDGE = near(76, R_TOP, after=S1)                                 # where the fall has a lip
hump(w, main, EDGE, high=.7, down=26, ramp=26)
MOUTH = near(276, R_TOP, after=S1)                               # the mouth of the harbour
leap(w, main, MOUTH, gap=36, high=1.5, ramp=30)
B0, B1 = near(430, -210), near(176, -210)                       # straight on, along the outer wall
slip = way(w, "Wall", [main.at(B0).out(-11.5), main.at(B1).into(-11.5)], width=8, lanes=1, ground="concrete", sides=("drop", "drop"), bank=0)
G0 = near(330, -221.5, slip)
leap(w, slip, G0, gap=18, high=.9, ramp=22)

# --- land: a rock in the sea with the tower on it, a quay with a small town ---
def ground(x, y):
    x, y = np.asarray(x, float), np.asarray(y, float)
    d = np.hypot(x - CX, y - CY)
    rock = 5.5 - np.clip(d - 96, 0, 200) * .3 + bumps(x, y) * 4 * np.clip((d - 84) / 20, 0, 1)
    south = np.interp(y, [-420, -300, -236, -222, -200, -190], [40, 18, 6.2, 5.6, 5.6, -6]) - np.clip(x - 190, 0, 200) * .4 - np.clip(-x - 260, 0, 200) * .3
    neck = 5.4 - np.abs(x - CX + R_LOW) * .3
    neck = np.where((y > -215) & (y < 0), neck, -9)
    return np.maximum(np.maximum(np.maximum(rock, south), neck), -9)


land = Land(w, ground, near=3.0, far=20.0)
main.free += [(S0 + 40, S1, "tower"), (S1, near(490, 40), "bridge")]
MO0, MO1 = near(320, R_TOP, after=S1), near(196, -210)          # the mole
main.free.append((MO0, MO1, "mole"))
slip.free.append((0, slip.length, "wall"))

# --- the road ---
paved(w, main, 0, S0, kind="noon")
paved(w, main, S0, S1, kind="noon", lanes=2, near=.34, far=2.0)
paved(w, main, S1, MOUTH, kind="concrete")
paved(w, main, MOUTH + 36, MO1, kind="concrete", lanes=2, near=.25)
paved(w, main, MO1, None, kind="noon")
paved(w, slip, 0, G0, kind="concrete")
paved(w, slip, G0 + 18, None, kind="concrete")

# --- the tower: its wall stands along the inside of the road, a spiral stripe of red and white ---
def beside_road(x0, h0, x1, h1, tex, size, a, b, flags=0, long=16.0):
    """1 / 1 per `long` / 36 m. A band along the road from one place of its cross section to another."""
    for s0, s1 in pieces(main, a, b):
        for layer, step in ((NEAR, long), (FAR, 36.0)):
            s = steps(s0, s1, step)
            n = len(s)
            strip(w, main, s, np.c_[np.full(n, x0), np.full(n, h0)], np.c_[np.full(n, x1), np.full(n, h1)], tex, flags, layer, ("road", main.name, round(s0, 1)), size=size)


TURN = np.pi * 2 * 66
ROCK = S0 + 250
beside_road(8.6, -1.0, 9.6, 12.0, "rock_wet", (12.0, 12.0), S0 + 20, ROCK)
beside_road(9.6, 12.0, 9.8, 22.6, "rock_wet", (12.0, 12.0), S0 + 20, ROCK)
SIDES = np.linspace(ROCK, S1 - 24, 13)                           # sixty metres red, sixty white, and the other way round above
for k, (a, b) in enumerate(zip(SIDES, SIDES[1:])):
    lower, upper = ("light_red", "light_white") if k % 2 else ("light_white", "light_red")
    beside_road(8.6, -.2, 8.8, 11.0, lower, (11.2, 16.0), a, b)
    if b < S1 - 380:
        beside_road(8.8, 11.0, 9.0, 22.4, upper, (11.4, 16.0), a, b)
GAL0, GAL1 = near(CX + R_TOP, 26, after=S0 + 500), near(CX + R_TOP, -30, after=S0 + 500)      # the gallery
GAL2, GAL3 = near(CX - R_TOP, -30, after=S0 + 700), near(CX - R_TOP, 30, after=S0 + 700)
for a, b in ((GAL0, GAL1), (GAL2, GAL3)):
    beside_road(8.7, 7.4, -8.3, 6.6, "under_deck", (8.0, 8.0), a, b, BOTH)
    beside_road(-8.3, 6.6, -8.3, 8.0, "station_edge", (1.4, 8.0), a, b, BOTH)
    for s in np.arange(a + 1, b, 9.0):
        p, f, u, d = main.frame(s, -8.4)
        box(w, p + Z * 3.2, (1.1, 1.1, 7.2), f * [1, 1, 0], "light_red" if int(s / 9) % 2 else "light_white", ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), top=False, bottom=False)
    for s in np.arange(a + 5, b, 18.0):
        w.lamp(main.place(s, 0, 6.2), (255, 190, 110), .7, LAMP_ROW, 20, 100, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))
for a, b in ((S0 + 40, GAL0 - 60), (GAL1 + 40, GAL2 - 40)):      # flags in the wind on the parapet
    banners(w, main, -1, a, b, every=19.0, off=.6, size=(1.9, 5.6), tex=("feather_red", "feather_gold"))
beside_road(-7.6, -2.0, -7.6, .0, "concrete", (4.0, 4.0), S0 + 30, S1)           # the outer face of what carries it
beside_road(9.0, -2.0, -7.6, -2.0, "under_deck", (8.0, 8.0), S0 + 300, S1, long=20.0)
arched(w, main, S0 + 24, S0 + 390, foot=2.0, bay=26.0, sides=(-1,), wide=.4, thick=1.8)
border(w, main, -1, S0 - 30, S1 + 6, tex="barrier_concrete", off=.05, glow=False, step=16.0, far=40.0)
top = 66.0
RING = [np.array([np.cos(t), np.sin(t), 0]) for t in np.linspace(0, 2 * np.pi, 13)]
for k in range(12):                                              # the shaft with the lamp, on the terrace at the top
    a, b = RING[k], RING[k + 1]
    c = np.array([CX, CY, 0])
    for r0, z0, r1, z1, tex, v, fl in ((17, top - 14, 15, top + 8, "light_white", 256, 0), (15, top + 8, 13.4, top + 19, "light_red", 128, 0), (13.4, top + 19, 12, top + 30, "light_white", 128, 0)):
        w.face([c + a * r0 + Z * z0, c + a * r1 + Z * z1, c + b * r1 + Z * z1, c + b * r0 + Z * z0][::-1], [((k + 1) * 64, v), ((k + 1) * 64, 0), (k * 64, 0), (k * 64, v)], tex, fl, ALWAYS, ("shaft", 0))
    w.face([c + a * 16 + Z * (top + 30), c + a * 16 + Z * (top + 31.6), c + b * 16 + Z * (top + 31.6), c + b * 16 + Z * (top + 30)][::-1], [(32, 32), (32, 0), (0, 0), (0, 32)], "station_edge", BOTH, ALWAYS, ("shaft", 1))
    w.face([c + a * 9 + Z * (top + 31), c + a * 9 + Z * (top + 41), c + b * 9 + Z * (top + 41), c + b * 9 + Z * (top + 31)][::-1], [((k + 1) * 32, 128), ((k + 1) * 32, 0), (k * 32, 0), (k * 32, 128)], "lantern", GLOW, ALWAYS, ("shaft", 1))
    w.face([c + a * 11 + Z * (top + 41), c + Z * (top + 50), c + b * 11 + Z * (top + 41)][::-1], [(64, 64), (32, 0), (0, 64)], "light_red", BOTH, ALWAYS, ("shaft", 1))
    w.face([c + a * (R_TOP - 8.6) + Z * (top - 3.0), c + a * 15 + Z * (top - 1.0), c + b * 15 + Z * (top - 1.0), c + b * (R_TOP - 8.6) + Z * (top - 3.0)][::-1], [((k + 1) * 40, 128), ((k + 1) * 40, 0), (k * 40, 0), (k * 40, 128)], "concrete_plain", BOTH, ALWAYS, ("shaft", 2))
w.thing("area", place=(CX, CY, top + 36), name="great_lamp")
for k, s in enumerate(np.arange(S0 - 20, S1 + 40, 13.0)):        # red lamps on the parapet: from afar the spiral is a string of them
    w.lamp(main.place(s, -7.9, 1.5), (255, 70, 50), .8, LAMP_ROW, 12, 0, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))
for k, s in enumerate(np.arange(S0 + 30, S1 - 10, 26.0)):        # and warm ones on the wall
    w.lamp(main.place(s, 7.6, 5.0), (255, 196, 110), .8, 0, 20, 0, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))
    w.lamp(main.place(s, -.4, 6.0), (255, 180, 110), .1, 0, 20, 46, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), glow=False)   # their light comes from over the road: near a wall it would cut that into small tiles
for k, s in enumerate(np.arange(S0 + 60, S1 - 60, 96.0)):        # they stand on ledges and cheer
    p, f, u, d = main.frame(s, 7.9)
    _panel(w, p + Z * 1.9, -f, Z, 9, 3.4, "crowd_rain", ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), BOTH | CLEAR | GLOW)
bend_boards(w, main, S0 - 4, S0 + 60, -1, off=1.0, every=12.0, size=3.0, bottom=1.4)
for s in np.arange(S0 + 120, GAL0 - 60, 60.0):
    bend_boards(w, main, s, s + 14, -1, off=.7, every=14.0, size=2.6, bottom=1.4)

for a in (GAL0 - 34, GAL1 + 14, GAL2 - 34, GAL3 + 14):           # round each corner of the square
    bend_boards(w, main, a, a + 34, -1, off=.7, every=11.0, size=2.6, bottom=1.4)

# --- the fall ---
CLEAR_OF = near(14, R_TOP, after=S1)                             # before that a pillar would stand on the road below
bridge(w, main, S1, CLEAR_OF, piers=0, rails=False, span=14)
bridge(w, main, CLEAR_OF, MOUTH, ground=lambda x, y: -4.0, piers=34.0, rails=False, span=14)
for side in (-1, 1):
    border(w, main, side, S1 + 6, MOUTH - 2, tex="barrier_concrete", off=.05, glow=False, step=16.0, far=48.0)
for k, s in enumerate(np.arange(S1 + 24, MOUTH - 8, 24.0)):
    arch(w, main, s, ("amber", "red")[k % 2], high=6.4, off=.6)
for a, b in ((MOUTH - 1.6, 1), (EDGE - 1.6, 1)):
    q = np.array([a, a + 1.6])
    strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .04)], np.c_[np.full(2, 7.5), np.full(2, .04)], "leap_lip", GLOW, ALWAYS, ("lip", int(a)), size=(2.0, 2.0))

# --- the mole ---
def wall(r, side, a, b, out, high, foot, tex="quay", cap=1.6):
    """2 / 2 per 16 / 48 m. A wall of the mole with its top."""
    for s0, s1 in pieces(r, a, b):
        k = turning(r, s0, s1)
        e_ = next(e for e in r.edges() if e[0] - 1e-6 <= (s0 + s1) / 2 <= e[1] + 1e-6)
        for layer, long in ((NEAR, min(16, np.sqrt(8 * k * .5))), (FAR, min(48, np.sqrt(8 * k * 2.4)))):
            s = steps(s0, s1, long)
            n = len(s)
            x = np.array(r.halves(s, e_)[int(side > 0)]) + out
            q = lambda dx, h: np.c_[side * (x + dx), np.full(n, h)]
            tag = ("road", r.name, round(s0, 1))
            for p0, p1, size, t in ((q(0, -.1), q(.3, high), (4.0, 4.0), tex), (q(.3, high), q(cap, high), (4.0, 4.0), "concrete"), (q(cap, high), q(cap + (1.5 if side < 0 else .2), foot), (8.0, 8.0), "quay")):
                strip(w, r, s, *((p0, p1) if side > 0 else (p1, p0)), t, BOTH, layer, tag, size=size)


for side, high in ((-1, 1.5), (1, .5)):
    holes = [(B0 - 60, B0 + 58), (B1 - 62, MO1)] if side < 0 else []
    a = MOUTH + 36.3
    for lo, hi in holes + [(MO1, MO1)]:
        if min(lo, MO1) > a:
            wall(main, side, a, min(lo, MO1), .1, high, -7.0)
        a = max(a, hi)
spots(w, main, MOUTH + 40, MO1, ((255, 190, 110), (190, 230, 255)), every=44, high=9, reach=24, power=80)
for k, s in enumerate(np.arange(MOUTH + 50, MO1, 30.0)):
    p, f, u, d = main.frame(s, -8.4)
    w.lamp(p + Z * 2.4, (255, 80, 60) if k % 2 else (120, 255, 190), .7, LAMP_ROW, 12, 0, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))
for x, y, x1, y1, side in ((470, R_TOP, 500, 10, -1), (500, -170, 460, -210, -1), (390, -206, 364, -170, -1), (354, -140, 320, -108, 1), (290, -108, 260, -140, 1), (248, -176, 214, -210, -1)):
    bend_boards(w, main, near(x, y, after=S1), near(x1, y1, after=S1), side, off=2.4, every=12.0, size=3.0, bottom=1.4)
bend_boards(w, main, near(-120, -210), near(CX - R_LOW, -160), -1, off=2.4, every=12.0, size=3.0, bottom=1.4)

# Where the sea comes over the wall: three pictures at each place, of which gp_spiral.c shows one or none.
WAVES = [(main, near(396, R_TOP, after=S1)), (main, near(500, -30)), (main, near(500, -120)), (slip, 60.0), (slip, G0 + 60)]
for i, (road, s) in enumerate(WAVES):
    p, f, u, d = road.frame(s, -8.6 if road is main else -5.4)
    f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
    for j, (tex, across, wide, high) in enumerate((("crash_a", -1.5, 17, 8), ("crash_a", 1.5, 21, 14), ("crash_b", 5.0, 23, 12))):
        w.group = f"crash_{i}_{j}"
        m = p + d * across + Z * (high / 2 - 1.2)
        _panel(w, m, f, Z, wide, high, tex, None, BOTH | CLEAR | GLOW)
        w.group = None
        w.thing("gate", place=tuple(m), name=f"crash_{i}_{j}", p=(0, 0))
    w.thing("area", road, s, name=f"wave_{i}")

# --- the outer wall ---
for a, b in ((0, G0), (G0 + 18, slip.length)):
    bridge(w, slip, a, b, thick=6.0, side="quay", under="concrete", piers=0, rails=False, span=16, wide=.5)
for k, s in enumerate(np.arange(16, slip.length - 10, 14.0)):
    if G0 - 1 < s < G0 + 19:
        continue
    for side in (-1, 1):
        q = slip.place(s, side * 4.3, .5)
        if min(np.hypot(*(main.line.p[:, :2] - q[:2]).T)) > 9:
            w.lamp(q, (255, 90, 60), .55, LAMP_ROW, 9, 14, ("outer", int(s // 60)))
for a in (G0 - 1.4, G0 + 18):
    q = np.array([a, a + 1.4])
    strip(w, slip, q, np.c_[np.full(2, -4.0), np.full(2, .04)], np.c_[np.full(2, 4.0), np.full(2, .04)], "leap_lip", GLOW, ALWAYS, ("outer", int(a // 60)), size=(2.0, 2.0))

for r_, s, deep in ((main, MOUTH - .3, 1.5), (main, MOUTH + 36.3, 13.0), (slip, G0 - .3, 6.0), (slip, G0 + 18.3, 6.0)):
    end_face(w, r_, s, deep, "quay")
lip_marks(w, main, MOUTH + 38.6)                                 # bright, so that one sees from the air where one has to get to

# --- sea and rock ---
w.style = 16
sea(w, 0.0, -760, -620, 1140, 760, cell=190, skip=lambda x, y: y < -330 and -300 < x < 200)
w.style = 15
land.lay(lambda x, y, z, steep: None if z < -5.5 else "rock_black" if steep > .5 or np.hypot(x - CX, y - CY) < 230 and y > -190 else "quay" if y > -236 else "rock_wet",
         reach=30.0, cell=24, mid_reach=90.0, far_cell=70.0, far_reach=260.0, closed=True)
w.style = 0

# --- the quay ---
taken = []
village(w, land, main, -1, 0, near(-90, -210), off=8.0, wide=(11, 16), floors=(2, 4), rows=1, seed=9, taken=taken, fronts=.7, back=False)
village(w, land, main, -1, near(150, -210), main.length, off=8.0, wide=(11, 16), floors=(2, 4), rows=1, seed=12, taken=taken, fronts=.7, back=False)
crowd(w, main, -1, 1, near(-60, -210), off=1.6, high=3.6, pictures=("crowd_rain", "crowd_rain"))
crowd(w, main, 1, 1, near(-30, -210), off=1.6, high=3.4, pictures=("crowd_rain", "crowd_rain"))
edge(w, main, -1, 0, S0 - 34)
edge(w, main, 1, 0, S0 + 18)
edge(w, main, 1, MO1, None)
spots(w, main, MO1, main.length, ((255, 190, 110), (255, 150, 90)), every=32, high=8, reach=24, power=56)
spots(w, main, 0, S0, ((255, 190, 110), (255, 150, 90)), every=32, high=8, reach=24, power=56)
for s in (near(130, -210), near(20, -210), near(-20, -210), near(-60, -210), near(CX - R_LOW, -120), near(CX - R_LOW, -70)):
    pennants(w, main, s, high=6.8, tall=2.0, over=1.6, tex="light_string")
for k, (x, y) in enumerate(((150, -150), (190, -120), (306, -150), (300, -40), (180, -40), (120, -120), (400, -90), (420, -160), (240, 0))):      # boats that ride it out in the basin
    a = .4 + k * 1.3
    _panel(w, (x, y, 3.5), (np.cos(a), np.sin(a), 0), Z, 11, 8.6, "boat_afloat", ("boats", k // 3), BOTH | CLEAR | GLOW)

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .03)], np.c_[np.full(2, 7.5), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=7, high=3, bottom=6.2)

way_sign(w, main, B0, slip)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 50, p=(0,))
cut(w, main, B0, slip, often=30, push=True)
pad(w, main, near(CX - R_LOW, -70), 0, wide=5)
pad(w, main, S0 + 230, 4.5)
pad(w, main, S0 + 440, -4.5)
pad(w, main, GAL0 + 14, 0, wide=5)
pad(w, main, GAL2 + 14, 0, wide=5)
pad(w, main, S1 + 30, 0, wide=5)
pad(w, main, MOUTH - 34, 0, wide=5)
pad(w, main, WAVES[2][1], -4.5)
pad(w, main, near(306, -108, after=S1), 0, wide=5)
pad(w, slip, 34, 0, wide=3)
pad(w, slip, G0 - 30, 0, wide=3)
pad(w, slip, G0 + 100, 0, wide=3)
tapes(w, main, S0 + 60, 0)
tapes(w, main, GAL1 - 8, 0)
tapes(w, main, MOUTH + 76, 0)
tapes(w, main, near(250, -170, after=S1), 0)
bulbs(w, main, near(-150, -200), 5.5, 4)
bulbs(w, main, S0 + 120, 5.5, 5.5)
bulbs(w, main, S0 + 330, 5.5, 5.5)
bulbs(w, main, near(CX + 46, R_TOP - 8, after=S0 + 450), 5, 5.5)
bulbs(w, main, near(CX - 20, -R_TOP, after=S0 + 600), -5, 4)
bulbs(w, main, EDGE + 30, -3, 3)
bulbs(w, main, MOUTH + 44, 3, -3)
bulbs(w, main, near(490, 36, after=S1), 5.5, 4)
bulbs(w, main, near(356, -146, after=S1), 0, 0)
bulbs(w, main, near(214, -210, after=S1), 5, 5.5)
bulbs(w, slip, G0 + 40, 0, 0)
if __name__ == "__main__":
    w.write("build/gp_spiral.raw")
    print("lap", round(main.length), "slip", round(slip.length), "for", round(B1 - B0), "marks", [round(x) for x in (LINE, S0, S1, EDGE, MOUTH, B0, B1)])
