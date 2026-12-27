"""THE OLD RING: the race course of long ago in the first grey of the morning. Weeds in the asphalt, stands
with their seats folded up, a scoreboard. One round of it asks for everything the night has given: a wall
of steel, a gap, water, a bridge that is there only in the light of the old lamps.

The Straight runs north. The round goes on to the right from its end and comes back to its beginning from
the south; at its end two more ways leave, closed at first: one to the left, one to the right.
"""
import numpy as np
from kit import *
from kit.street import _panel

w = World("ring", horizon=6, dusk=(200, 4), dawn=(62, 5), rich=180)
bumps = noise(21, 190.0, 3)
fine = noise(4, 40.0, 2)

# --- roads ---
main = w.road("Straight", [(0, -440, 20), (0, 100, 20), (0, 470, 20, 400), (10, 620, 21)], width=15, lanes=3, sides=("wall", "wall"))
# 1. A long bend that leans; 2. a tunnel, and a wall of steel; 3. a quarry whose bridge is gone.
north = w.road("Garden", [main.end.out(0), (70, 820, 24, 150, 9), (330, 900, 28, 190), (640, 850, 26, 300), (1010, 840, 24, 260), (1250, 760, 24, 170),
                          (1330, 520, 26, 170), (1300, 200, 26, 420), (1290, -60, 24)], width=14, lanes=3, sides=("rail", "rail"))
WALL0, WALL1 = 1010.0, 1225.0                                     # the wall of steel
GAP0, GAP1 = 1770.0, 1848.0                                       # the quarry
north.lip(GAP0, GAP1 - GAP0, 3.4, 46.0)
# 4. Bends one after the other through a wood; 5. a hollow that the water has filled.
south = w.road("Wood", [north.end.out(0), (1260, -190, 22, 60), (1120, -210, 18, 48), (1040, -100, 15, 42), (920, -120, 13, 42), (880, -270, 11, 46),
                        (740, -300, 9, 50), (700, -480, 7, 70), (600, -760, 5, 120), (330, -800, 5, 260), (0, -800, 8, 108), (0, -650, 16)], width=12, lanes=3, sides=("rail", "rail"))
# 6. The bridge back to the Straight is only what the old lamps remember. Beside it the long way round.
sky = w.road("Bridge", [south.end.out(0), main.at(0).into(0)], width=11, lanes=3, sides=("rail", "rail"), flags=OLD_ROAD)
detour = w.road("Detour", [south.at(-34).out(9.5), (22, -628, 15, 40), (74, -560, 12, 50), (78, -420, 14, 60), (28, -330, 19, 60), main.at(210).into(11.0)], width=7, lanes=1, sides=("soft", "soft"), ground="gravel")
# The two ways that leave: to the left the coast, to the right a lane that nobody lights.
left = w.road("Coast way", [main.at(890).out(-12.0), (-60, 640, 21, 70), (-240, 760, 20, 160), (-520, 800, 18, 200), (-800, 900, 16)], width=9, lanes=2)
right = w.road("Lane", [main.at(860).out(10.0), (52, 560, 21, 50), (120, 640, 20, 60), (200, 640, 19, 60), (330, 700, 18)], width=5, lanes=1, ground="gravel", sides=("soft", "soft"))
# How one comes in: a road through the fields, past the paddock, on to the Straight.
field = w.road("Pit road", [(-900, -420, 16), (-620, -360, 17, 160), (-330, -160, 19, 160), (-120, -130, 20, 90), (-40, -20, 20, 90), main.at(560).into(-11.5)],
               width=8, lanes=1, sides=("soft", "soft"))
# --- faces ---
WET0, WET1 = 1455.0, 1700.0                                       # the hollow that has filled


north.bank(WALL0 - 30, WALL1 + 30, 82, 58)
north.ground("steel", WALL0 - 40, WALL1 + 40)
south.ground("water", WET0, WET1)

quarry = north.line.at((GAP0 + GAP1) / 2)[0]
ravine = np.array([10.0, -545.0])
pond = south.line.at((WET0 + WET1) / 2)[0]


def ground(x, y):
    x, y = np.asarray(x, float), np.asarray(y, float)
    h = 17 + bumps(x, y) * 5 + fine(x, y) * 0.8 + 16 * np.clip((np.hypot(x - 560, y - 60) - 900) / 700, 0, 1)
    h = h - 26 * np.clip(1.6 - np.hypot((x - quarry[0]) / 1.5, y - quarry[1]) / 42, 0, 1)
    h = h - 17 * np.clip(1.5 - np.hypot((x - ravine[0]) / 1.4, y - ravine[1]) / 74, 0, 1)
    return h - 19 * np.clip(1.5 - np.hypot((x - pond[0]) / 1.9, y - pond[1]) / 120, 0, 1)


land = Land(w, ground, near=3.0, far=40.0)
north.free.append((GAP0 - 14, GAP1 + 14, "gap"))
north.free.append((WALL0 - 60, WALL1 + 60, "wall"))
south.free.append((WET0 - 6, WET1 + 6, "water"))
sky.free.append((0, sky.length, "old"))


def open_stretches(road, *closed):
    out, at = [], 0.0
    for a, b in sorted(closed):
        out.append((at, a))
        at = b
    out.append((at, road.length))
    return [(a, b) for a, b in out if b - a > 1]


surface(w, main, kind="ring", step=8.0)
for a, b in open_stretches(north, (WALL0 - 40, WALL1 + 40), (GAP0, GAP1)):
    surface(w, north, a, b, kind="ring", step=8.0)
surface(w, north, WALL0 - 40, WALL1 + 40, kind="steel_deck", step=8.0)
for a, b in open_stretches(south, (WET0, WET1)):
    surface(w, south, a, b, kind="ring", step=5.0)
surface(w, detour, kind="gravel", step=8.0)
surface(w, right, kind="gravel", step=8.0)
surface(w, left, kind="ring", step=8.0)
surface(w, field, kind="ring", step=8.0)

# 1. the leaning bend
kerb(w, north, 1, 60, 420)
kerb(w, north, -1, 420, 690)
for a, b in open_stretches(north, (690, 1000), (WALL0 - 60, WALL1 + 60), (GAP0, GAP1)):
    rail(w, north, -1, a, b)
    rail(w, north, 1, a, b)
# 2. the tunnel and the wall
tunnel(w, north, 700, 980, face="wall_low", lit=False)
for s in np.arange(710, 976, 15.0):                               # arches of neon that nobody has lit for years
    p, f, u, d = north.frame(s)
    for k in (-1, 1):
        # Turn the luminous faces toward the approaching cars. At grazing
        # angles a band lying flat against the wall is less than a pixel.
        knee = p + 6.40 * k * d + 4.26 * u
        for end in (p + d * k * 6.7 + .28 * u, p + u * 5.7):
            delta = knee - end
            length = np.linalg.norm(delta)
            _panel(w, (end+knee)/2, delta/length, np.cross(f, delta/length),
                   length, .38, "old_arch", ("road", north.name, float(max(700, s // 48 * 48))),
                   BOTH | OLD | CLEAR, NEAR, (128*length/4, 128))
for s in np.arange(WALL0 - 20, WALL1 + 21, 30.0):
    for k in (-1, 1):
        w.lamp(north.place(s, 7.3 * k, 0.8), (110, 200, 255), 0.5, LAMP_ROW, 18.0, 30.0)
for s in (WALL0 - 42, WALL1 + 34):                                # where the steel begins and ends: a striped sill
    q = np.array([s, s + 4, s + 8])
    n = len(q)
    strip(w, north, q, np.c_[np.full(n, -7.0), np.full(n, .03)], np.c_[np.full(n, 7.0), np.full(n, .03)], "hazard", ROAD, ALWAYS, ("sill", int(s)), size=(3.5, 4.0))
# 3. the quarry: what is left of its bridge
for s, k in ((GAP0, -1), (GAP1, 1)):
    for x in (-5, 5):
        p = north.place(s + 4 * k, x, -9)
        box(w, p, (2.0, 2.4, 17.6), north.line.at(s)[1] * [1, 1, 0], "concrete", ("quarry", int(k)))
    for x in (-7.2, 7.2):
        w.lamp(north.place(s - 1 * k, x, 1.1), (255, 90, 50) if k < 0 else (120, 255, 160), 0.7, LAMP_BLINKS, 14.0, 20.0)
# 4. the wood
rail(w, south, -1, 0, WET0 - 10)
rail(w, south, 1, 0, WET0 - 10)
rail(w, south, -1, WET1 + 10, None)
rail(w, south, 1, WET1 + 10, south.length - 100)
for s in np.arange(60, 780, 40.0):
    bend = np.cross(south.line.at(s)[1], south.line.at(min(s + 24, south.length))[1])[2]
    if abs(bend) > 0.25:
        k = -1 if bend < 0 else 1
        p, f, u, d = south.frame(s, k * (south.half + 1.6))
        z = np.array([0, 0, 1.6])
        c = [p - d * .8, p - d * .8 + z, p + d * .8 + z, p + d * .8]
        t = [(0, 128), (0, 0), (128, 0), (128, 128)] if k < 0 else [(128, 128), (128, 0), (0, 0), (0, 128)]
        w.face(c, t, "chevron", BOTH, ALWAYS, ("chevron", int(s // 48)))
# 5. the hollow: water, and posts that say where the road is
wet = south.line.at(np.arange(WET0, WET1 + 1, 8.0))[0]
level = float(wet[:, 2].min())
sea(w, level - 0.05, pond[0] - 270, pond[1] - 150, pond[0] + 210, pond[1] + 150, cell=60.0, tex="river", skip=lambda x, y: float(ground(x, y)) > level + 6)
poles(w, south, -1, WET0 + 6, WET1 - 6, every=15, off=0.4, tex="snow_pole", size=(1, 2.5))
poles(w, south, 1, WET0 + 6, WET1 - 6, every=15, off=0.4, tex="snow_pole", size=(1, 2.5))
# 6. the bridge that is only there in the light of the old lamps
at = np.arange(0, sky.length + 1, 6.0)
at[-1] = sky.length
third = sky.width / 3
for k in range(3):
    n = len(at)
    L, R = np.c_[np.full(n, -sky.half + third * k), np.zeros(n)], np.c_[np.full(n, -sky.half + third * (k + 1)), np.zeros(n)]
    strip(w, sky, at, L, R, "old_edge" if k == 2 else "old_lane", OLD | ROAD, NEAR, ("sky", k), size=(None, 4.0))
strip(w, sky, at, np.c_[np.full(n, -sky.half), np.zeros(n)], np.c_[np.full(n, sky.half), np.zeros(n)], "old_far", OLD, FAR, ("sky", 0), size=(None, 16.0))
for k in (-1, 1):
    lo, hi = np.c_[np.full(n, k * (sky.half + .2)), np.full(n, .4)], np.c_[np.full(n, k * (sky.half + .2)), np.full(n, .95)]
    strip(w, sky, at[1:-1], lo[1:-1], hi[1:-1], "old_rail", OLD | BOTH, ALWAYS, ("sky", 3 + (k > 0)), size=(0.55, 4.0))
    for s in np.arange(9, sky.length, 15.0):                      # what one can see by daylight: reflectors in the air
        w.lamp(sky.place(s, k * (sky.half + .2), .9), (150, 255, 210), 0.22, LAMP_ROW, 6.0, 2.0)

# --- the Straight: start and finish, pits, stands ---
START = 520.0
q = np.array([START, START + 4.0])
strip(w, main, q, np.c_[[-7.5, -7.5], [.02, .02]], np.c_[[7.5, 7.5], [.02, .02]], "start_line", ROAD, ALWAYS, ("start", 0))


def standing(s0, s1, side, rows=11.0, deep=17.0, off=1.6):
    """A stand: a slope of seats with a roof over it, in two-bay sections of 48 m."""
    for s in np.arange(s0, s1 - 1, 48.0):
        e = min(s + 47.2, s1)
        a0, a1 = main.place(s, side * (main.half + off), 1.2), main.place(e, side * (main.half + off), 1.2)
        b0, b1 = main.place(s, side * (main.half + off + deep), 1.2 + rows), main.place(e, side * (main.half + off + deep), 1.2 + rows)
        n = 128 * (e - s) / 6
        c = [a1, b1, b0, a0] if side > 0 else [a0, b0, b1, a1]
        w.face(c, [(0, 640), (0, 0), (n, 0), (n, 640)], "stand_seats", BOTH, NEAR, ("stand", side, int(s // 48)))
        # At long range this slope replaces the riser and the crowd.
        w.face(c, [(0, 640), (0, 0), (n, 0), (n, 640)], "stand_seats", BOTH, FAR, ("stand", side, int(s // 48)))
        # Lift the audience clear of the folded seats. Stagger each
        # section by a few spectators to break up the row of flags.
        terrace = [v + [0, 0, .76] for v in c]
        height = round(np.hypot(rows, deep)/4)*128
        start = int(s // 24)*39 % 128
        end = start + 128*(e-s)/8
        w.face(terrace, [(start, height), (start, 0), (end, 0), (end, height)],
               "old_crowd", BOTH | OLD | CLEAR, NEAR, ("stand", side, int(s // 48)))
        base0, base1 = a0 - [0, 0, 2.2], a1 - [0, 0, 2.2]
        c = [base1, a1, a0, base0] if side > 0 else [base0, a0, a1, base1]
        w.face(c, [(0, 128), (0, 0), (n / 1.5, 0), (n / 1.5, 128)], f"board_ads_{'abcd'[int(s // 48) % 4]}", BOTH, NEAR, ("stand", side, int(s // 48)))
        r0, r1 = main.place(s, side * (main.half + off + 3), 14.2), main.place(e, side * (main.half + off + 3), 14.2)
        t0, t1 = b0 + [0, 0, 5.4], b1 + [0, 0, 5.4]
        c = [r0, t0, t1, r1] if side > 0 else [r1, t1, t0, r0]
        w.face(c, [(0, 512), (0, 0), (n, 0), (n, 512)], "block_roof", BOTH, ALWAYS, ("stand", side, int(s // 48)))
        # The narrow front columns connect each bay to the canopy.
        column = main.place(s, side * (main.half + off + 3), 7.8)
        _panel(w, column, main.frame(s)[3], np.array([0, 0, 1]), .32, 13,
               "pillar", ("mast", int(s), side), BOTH, NEAR)


standing(300, 516, 1)
standing(540, 756, 1)
standing(462, 540, -1, rows=6, deep=9, off=30)
wall(w, main, 1, 222, 850, height=1.3, tex="pit_wall")
wall(w, main, -1, 200, 540, height=1.1, tex="pit_wall")
wall(w, main, -1, 640, 880, height=1.3, tex="pit_wall")
for s in np.arange(300, 416, 12.0):                               # the pits
    p, f, u, d = main.frame(s, -(main.half + 17))
    box(w, p + [0, 0, 2.2], (12, 9, 4.6), f, ("garage_wall", "block_roof"), ("pit", int(s // 48)))
    q0, q1 = main.place(s - 4, -(main.half + 12.4), .2), main.place(s + 4, -(main.half + 12.4), .2)
    z = np.array([0, 0, 3.4])
    w.face([q1, q1 + z, q0 + z, q0], [(0, 128), (0, 0), (256, 0), (256, 128)], "garage_door", BOTH, ALWAYS, ("pit", int(s // 48)))
gantry(w, main, START + 2, "scoreboard", wide=12, high=6, bottom=7.0)
# The clock stays visible over the five lights. The two flags and
# their poles belong to the present and hang outside the race line.
p, f, u, d = main.frame(START + 2)
_panel(w, p + 5.65*u - .43*f, d, u, 12, 3, "old_start", ("start", 0), BOTH | OLD, NEAR)
for k in (-1, 1):
    post = p + k*(main.half+.8)*d
    _panel(w, post + u*9.1, d, u, .15, 4.6, "post", ("start", 0), BOTH, NEAR)
    _panel(w, post + u*10.1 + k*d*1.5, k*d, u, 3, 2, "ring_flag", ("start", 0), BOTH | CLEAR)
for s in (330, 450, 610, 740):                                    # masts of lamps that have been out for years
    for k in (-1, 1):
        # Leave the pit lane between the end of the stand and the straight.
        offset = 14 if k < 0 and s == 450 else 28
        p = main.place(s, k * (main.half + offset), 0)
        box(w, p + [0, 0, 14], (.7, .7, 29), (0, 1, 0), "lamp_post", ("mast", int(s), k), bottom=False)
        box(w, p + [0, 0, 28], (6, .5, 2.6), (0, 1, 0), "old_sign", ("mast", int(s), k), flags=OLD)

# --- the two ways that leave, closed at first ---
def shut(road, s, name, **more):
    """Boards that nothing breaks: they are taken away when it is time."""
    barrier(w, road, s, name, "boards", **more)
    b = list(w.blocks[-1])
    b[7] = BLOCK["hard"]
    w.blocks[-1] = tuple(b)


def shut_along(road, s0, s1, x, name, tex):
    """The same beside the road: a fence of boards along the part that leads away."""
    w.group = name
    for a in np.arange(s0, s1 - 1, 6.0):
        p0, p1 = road.place(a, x, 0), road.place(min(a + 6, s1), x, 0)
        z = np.array([0, 0, 1.7])
        c = [p1, p1 + z, p0 + z, p0] if x > 0 else [p0, p0 + z, p1 + z, p1]
        w.face(c, [(0, 128), (0, 0), (256, 0), (256, 128)], tex, BOTH)
    w.group = None
    w.block(road, (s0 + s1) / 2, (s1 - s0) / 2, x, .15, high=1.7, kind="hard", thing=name)
    w.thing("gate", road, (s0 + s1) / 2, x, name=name, p=(4, 0, 170, 3))


shut_along(main, 790, 858, 7.75, "fork_right", "board_ads_c")
shut_along(main, 812, 858, -7.75, "fork_left", "board_ads_a")
shut_along(main, 862, 888, -7.75, "fork_left_2", "board_ads_b")
shut(north, 40, "ring_end")
# The only one here: the gravel before the bridge has none, so that nobody is led away from the other one.
seven(w, main, 796, 1, size=2.0)
gantry(w, main, 778, "board_coast_left", wide=16, high=5)
for s in np.arange(30, 300, 4.0):
    for k in (-1, 1):
        p0, p1 = right.place(s, k * 4.2, -0.4), right.place(s + 4, k * 4.2, -0.4)
        z = np.array([0, 0, 2.0])
        w.face([p0, p0 + z, p1 + z, p1], [(0, 64), (0, 0), (128, 0), (128, 64)], "hedge", CLEAR | BOTH, ALWAYS, ("hedge", int(s // 48)))


def paint(x, y, z, steep):
    if steep > 0.42:
        return "rock"
    return "grass_dry" if bumps(x + 500, y) > 0.2 else "grass"


# A flat apron at the entry hides the end of the first bank on the bend.
beside(w, field, 1, [(None, -.1, -.35, 1), ("grass", 7.5, -.55, 12)], 0, 26, step=6.5)
land.lay(paint, cell=16.0, far_cell=72.0, mid_reach=104.0, skip=lambda x, y, z: z < level - 5 and np.hypot((x - pond[0]) / 1.9, y - pond[1]) < 170)
green = lambda x, y, z: z > level + 2
scatter(w, land, "fir", (6, 10), lambda x, y, z: 640 < x < 1340 and y < 0 and green(x, y, z), 34, 40, 3)
scatter(w, land, "pine", (6, 7), green, 4, 70, 5)
scatter(w, land, "bush", (3, 2), green, 8, 20, 6)
station(w, field, 520, 1, side=1)

w.group = "film_7"
place = main.place(470, -(main.half + 52), 11)
film_wall(w, place, -np.cross(main.line.at(470)[1], [0, 0, 1]), 25.6, 14.4)
w.group = None
w.thing("film", place=tuple(place), name="film_7", p=(7, 240))

w.thing("start", field, 40, name="from_tide", p=(1,))
w.thing("start", field, 200, name="from_pass", p=(2,))
w.thing("exit", field, 14, name="to_tide", p=(5, 3))
w.thing("exit", left, left.length - 30, name="to_coast", p=(0, 0))
w.thing("exit", right, right.length - 30, name="to_home", p=(7, 9))
w.thing("title", field, 120, p=(6,))
w.thing("traffic", field, 100, p=(0, 0, 0, 0, 0, 0))
# Below the wall, on the grass: the car on the steel, the morning behind it.
middle = (WALL0 + WALL1) / 2 + 24
p0, f0, u0, d0 = north.frame(middle)
q = p0 + u0 * 4.2
q = np.array([q[0], q[1], float(land.height(q[0], q[1]))])
q = q - f0 * float((q - p0) @ f0)
w.thing("photo", north, middle, float((q - p0) @ d0), float((q - p0) @ u0), name="photo_ring", p=(6, 2, 0, 2500, -25))
w.thing("figure", field, 760, x=-6.2, h=-.2, name="moped.ring", yaw=40, p=(0, 0, 2))
w.thing("rival", main, START + 14, x=3.6, name="seven", p=(7, 0))
order = 0
for r in (main, north, south, sky):                               # every edge of the round, in order
    for a, b in r.edges():
        order += 1
        w.thing("follow", r, (a + b) / 2, p=(order,))
w.thing("pick", detour, 230, name="tape", p=(0, 13))
w.thing("pick", north, GAP1 + 40, x=-5, name="paint", p=(3, 8))
w.thing("pick", north, WALL1 - 50, x=-5.2, name="card", p=(4, 7))     # along the upper edge of the wall

from kit.stretch import stretch
stretch(w, 12, (main, 420, None), (north, 0, None), (south, 0, None),
        (sky, 0, None), (main, 0, 406))
w.write("build/ring.raw")
