"""SALT FLAT SPRINT, the last track of the LAMP CUP: sunrise on a lake of salt, forty metres wide, no walls.

A film of water stands on the crust and the whole sky lies in it; balloons hang over the shore. The road is only what the
flags say it is. Dams of the salt works lie across it, and all twelve fly over them side by side; an airliner that came
down here long ago lies in the bend, and one can drive through it. Lorries with salt go their way and take no notice.

In the second lap a brown wall stands in the west. In the third it is here: one sees no farther than the next flags, the sand streams over
the road, and only the red lamps on the poles say where it goes. (gp_salt.c)
"""
import numpy as np
from kit import *
from kit.street import _panel

w = World("gp_salt", horizon=3, dusk=(200, 50), dawn=(62, 12), rich=80, visibility=700)
Z = np.array([0, 0, 1.0])
WIDE = 38.0

main = circuit(w, "Salt", [(-220, 0), (660, 0, 118), (660, 330, 96), (330, 330, 78), (330, 600, 84), (-130, 600, 120), (-300, 330, 84), (-640, 330, 96), (-640, 0, 110)],
               [(-220, 0, 0), (330, 480, 0), (-640, 160, 0)], width=WIDE, lanes=0, ground="salt", sides=("soft", "soft"), lean=.04)
DAMS = [near(main, 470, 0), near(main, 110, 600), near(main, -640, 176)]
for s, high in zip(DAMS, (1.9, 2.4, 1.7)):
    hump(w, main, s, high=high, down=high * 11.6, ramp=high * 19.5)
LINE = near(main, 60, 0)
# Through the airliner that lies inside the bend.
P0, P1 = near(main, 566, 330), near(main, 330, 496)
plane = way(w, "Airliner", [main.at(P0).out(23.5), (466, 353.5, 0, 70), (353.5, 446, 0, 70), main.at(P1).into(23.5)], width=9, lanes=0, ground="salt", sides=("wall", "wall"), bank=0)
A0, A1 = plane.length * .5 - 34, plane.length * .5 + 30
plane.ground("steel", A0, A1).side(0, "soft", 0, A0).side(0, "soft", A1, plane.length).room("hall", A0, A1)
hump(w, plane, A0 - 14, high=1.0, down=12, ramp=19)

TILE = 128 / 14.0


def salt(p, layer=ALWAYS, tag=None, tex="salt_dawn"):
    """A piece of the crust: its plates go on from one piece to the next."""
    w.face(p, [(q[0] * TILE, -q[1] * TILE) for q in p], tex, ROAD | WET, layer, tag)


def crust(r, a=0.0, b=None, near_=.5, far=2.6):
    """The road itself, no more than the floor between the flags."""
    for s0, s1 in pieces(r, a, b):
        radius = turning(r, s0, s1)
        edge_ = next(e for e in r.edges() if e[0] - 1e-6 <= (s0 + s1) / 2 <= e[1] + 1e-6)
        for layer, k in ((NEAR, near_), (FAR, far)):
            s = steps(s0, s1, min(48, np.sqrt(8 * radius * k)))
            left, right = r.halves(s, edge_)
            p, q = r.place(s, -left), r.place(s, right)
            for i in range(len(s) - 1):
                salt([p[i], p[i + 1], q[i + 1], q[i]], layer, ("road", r.name, round(s0, 1)))


FILM_ON = [(near(main, 150, 600), near(main, -110, 604)), (near(main, -640, 130), near(main, -520, 8))]     # here the film of water stands on the road, too


def swept(a, b, near_=.4, far=2.2):
    """The way of the race: dry, four bands of wheel tracks, a painted border."""
    for s0, s1 in pieces(main, a, b):
        radius = turning(main, s0, s1)
        tag = ("road", main.name, round(s0, 1))
        edge_ = next(e for e in main.edges() if e[0] - 1e-6 <= (s0 + s1) / 2 <= e[1] + 1e-6)
        for layer, k in ((NEAR, near_), (FAR, far)):
            s = steps(s0, s1, min(48, np.sqrt(8 * radius * k)))
            left, right = main.halves(s, edge_)
            n = len(s)
            e = lambda x, h=.0: np.c_[x, np.full(n, h)]
            H = WIDE / 2
            strip(w, main, s, e(np.full(n, -H)), e(np.full(n, H)), "salt_way", ROAD, layer, tag, size=(9.5, 9.5))
            if (right > H + .1).any():
                strip(w, main, s, e(np.full(n, H)), e(right), "salt_way", ROAD, layer, tag, size=(9.5, 9.5))
            for x0, x1 in ((-H - 1.6, -H), (H, H + 1.6)):
                if x0 < 0 or not (right > H + .1).any():
                    strip(w, main, s, e(np.full(n, x0), .0), e(np.full(n, x1), .0), "salt_border", 0, layer, tag, size=(None, 8.0))


at = 0.0
for a, b in FILM_ON + [(main.length, main.length)]:
    swept(at, a)
    if b > a:
        crust(main, a, b)
    at = b
crust(plane, 0, A0)
crust(plane, A1, None)
surface(w, plane, A0, A1, kind="steel_deck", step=12, far=30, lanes=1)
for x in np.arange(-1200, 1240, 160.0):                          # the lake, as far as the haze
    for y in np.arange(-560, 1160, 160.0):
        mid = np.array([x + 80, y + 80])
        gap = np.hypot(*(main.line.p[:, :2] - mid).T).min()
        if gap > 520:
            continue
        salt([(x, y, -.16), (x, y + 160, -.16), (x + 160, y + 160, -.16), (x + 160, y, -.16)], ALWAYS, ("lake", int(x // 320), int(y // 320)))

# --- the dams: a line of dark boards and salt heaped behind them ---
for s in DAMS:
    q, f, u, d = main.frame(s)
    for x in np.arange(-19, 19, 6.3):
        _panel(w, q + d * (x + 3.2) - Z * .75 + f * .1, -d, Z, 6.4, 1.6, "wood_deck", ("dam", int(s)), BOTH)
    for side in (-1, 1):
        for k in range(3):
            c = q + d * side * (24 + k * 9.0) - f * (3 - k * 2)
            rad, high = 6.0 - k * .6, 5.2 - k * .8
            for j in range(4):
                a, b = (c + rad * np.array([np.cos(t), np.sin(t), 0]) - Z * (q[2] + .3) for t in (np.pi / 2 * j + .3, np.pi / 2 * (j + 1) + .3))
                w.face([a, np.array([c[0], c[1], high]), b], [(0, 60), (30, 0), (60, 60)], "snow_field", 0, ALWAYS, ("dam", int(s)))

# --- flags: the edges of the road, and in the third lap its lamps ---
w.style = 40
for r_, s0 in ((main, 12.0),):
    for k, s in enumerate(np.arange(s0, main.length, 24.0)):
        for side in (-1, 1):
            if side > 0 and P0 - 70 < s < P0 + 44 or side > 0 and P1 - 16 < s < P1 + 66 or any(abs(s - q) < 12 for q in DAMS):
                continue
            p, f, u, d = main.frame(s, side * (WIDE / 2 + 2.2))
            w.lamp((p[0], p[1], 2.4), (255, 60, 40), 1.1, LAMP_BLINKS if k % 2 else 0, 12, 24, ("flag", int(s // 96), side))
w.style = 0
for k, s in enumerate(np.arange(12, main.length, 24.0)):
    for side in (-1, 1):
        if side > 0 and P0 - 70 < s < P0 + 44 or side > 0 and P1 - 16 < s < P1 + 66:
            continue
        banners(w, main, side, s, s, every=99, off=1.4, size=(3.0, 8.4), tex=(("feather_red", "feather_gold")[k % 2],))
        x, f, u, d = main.frame(s, side * (WIDE / 2 + 2.3))
        _panel(w, x + Z * 3.8, d, Z, 2.6, 8, ("feather_red", "feather_gold")[k % 2], ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), BOTH | CLEAR | GLOW, FAR)
# In the middle of the wide road rows of small ones cut it into lanes: at each there is something to choose.
ISLES = [near(main, 250, 0), near(main, 660, 170), near(main, -20, 600), near(main, -470, 330)]
for s in ISLES:
    for ds in (-8, 0, 8):
        for x in (-6.5, 6.5):
            p, f, u, d = main.frame(s + ds, x)
            _panel(w, p + Z * 1.3, unit(d - f * .4), Z, 1.3, 2.8, "feather_gold" if x < 0 else "feather_red", ("isle", int(s)), BOTH | CLEAR | GLOW, ALWAYS)

for x, y, x1, y1, side in ((690, 20, 780, 210, 1), (700, 270, 560, 332, 1), (340, 556, 270, 600, 1), (330, 440, 300, 345, -1), (-110, 610, -240, 480, 1), (-270, 400, -420, 340, -1), (-640, 330, -646, 200, 1), (-640, 60, -540, 0, 1)):
    a, b = near(main, x, y), near(main, x1, y1)
    a, b = min(a, b), max(a, b)
    if b - a < 400:
        bend_boards(w, main, a, b, side, off=5.0, every=13.0, size=5.0)

# --- the salt works: heaps along the back straight, a conveyor over the road, a mast, a ship that never got out ---
def heap(x, y, rad, high, k=0):
    """4 / 4. A cone of salt."""
    c = np.array([x, y, -.2])
    for j in range(4):
        a, b = (c + rad * np.array([np.cos(t), np.sin(t), 0]) for t in (np.pi / 2 * j + .3 + k, np.pi / 2 * (j + 1) + .3 + k))
        w.face([a, c + Z * high, b][::1], [(0, 100), (50, 0), (100, 100)], "snow_field", 0, ALWAYS, ("heap", int(x // 130), int(y // 130)))


for k, s in enumerate(np.arange(near(main, -330, 330), near(main, -600, 330), 26.0)):
    for side in (-1, 1):
        q = main.place(s, side * (WIDE / 2 + 15 + (k % 3) * 3))
        heap(q[0], q[1], 9 + k % 2 * 2, 8.5 + (k * 7 % 4), k * .7)
for k, s in enumerate(np.arange(near(main, 690, 90), near(main, 690, 250), 30.0)):
    q = main.place(s, -(WIDE / 2 + 16))
    heap(q[0], q[1], 9, 8 + k % 3, k * .5)
CONV = near(main, 20, 600)
q, f, u, d = main.frame(CONV)
f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
for side in (-1, 1):
    _panel(w, q + d * side * 26 + Z * 7, d, Z, 4, 15, "crane_steel", ("conveyor", 0), BOTH | CLEAR, ALWAYS, (128, 480))
    _panel(w, q + d * side * 26 + Z * 7, f, Z, 4, 15, "crane_steel", ("conveyor", 0), BOTH | CLEAR, NEAR, (128, 480))
box(w, q + Z * 14.5 + d * 6, (3.4, 86, 2.6), f, "rust_plate", ("conveyor", 0), metre=32, bottom=True)
heap(*(q + d * 52)[:2], 20, 15)
_panel(w, q + Z * 18.6 - f * 2, d, Z, 20, 6, "billboard_d", ("conveyor", 0), BOTH)
SHIP = np.array([838.0, 150.0, 0])                              # it lies outside the first bend, heeled over
f, d = np.array([.12, 1, 0]), np.array([1.0, -.12, 0])
for j, x in enumerate((-60, -20, 20)):
    a, b = SHIP + f * x, SHIP + f * (x + 40)
    w.face([a - Z, a + Z * 16 + d * 5, b + Z * 16 + d * 5, b - Z], [(0, 128), (0, 0), (128, 0), (128, 128)], "hull", BOTH, ALWAYS, ("wreck", 0))
a, b = SHIP - f * 60, SHIP - f * 86 + d * 9
w.face([b - Z + f * 9, b + Z * 20 + d * 4, a + Z * 16 + d * 5, a - Z], [(0, 128), (0, 0), (90, 0), (90, 128)], "hull", BOTH, ALWAYS, ("wreck", 0))
box(w, SHIP + f * 30 + d * 12 + Z * 21, (30, 12, 10), f, "liner_ports", ("wreck", 0), up=Z + d * .3, metre=10)
box(w, SHIP + f * 34 + d * 16 + Z * 30, (7, 6, 12), f, "rust_plate", ("wreck", 0), up=Z + d * .3)
for x, y in ((-60, 330), (470, 470)):                            # masts with red lamps
    _panel(w, (x, y, 40), (1, 0, 0), Z, 3.4, 82, "crane_steel", ("mast", x), BOTH | CLEAR | GLOW, ALWAYS, (128, 1280))
    _panel(w, (x, y, 40), (0, 1, 0), Z, 3.4, 82, "crane_steel", ("mast", x), BOTH | CLEAR | GLOW, NEAR, (128, 1280))
    for h in (30, 56, 82):
        w.lamp((x, y, h), (255, 50, 40), 1.6, LAMP_BLINKS, 12, 6, ("mast", x))

# --- the airliner: its fuselage is the way through, a wing over the road, the tail stands up ---
R = 5.2
at = np.linspace(A0, A1, 6)
ring = [(R * np.sin(t), 2.7 - (R - .6) * np.cos(t)) for t in np.linspace(np.pi * .16, np.pi * 1.84, 9)]
for a, b in zip(at, at[1:]):
    for (x0, h0), (x1, h1) in zip(ring, ring[1:]):
        c = [plane.place(a, x0, h0), plane.place(b, x0, h0), plane.place(b, x1, h1), plane.place(a, x1, h1)]
        w.face(c, [(0, 0), (384, 0), (384, 64), (0, 64)], "plane_skin", BOTH, ALWAYS, ("liner", int(a // 40)))
for s in np.arange(A0 + 6, A1, 12.0):
    w.lamp(plane.place(s, 0, 5.6), (255, 214, 150), .4, LAMP_ROW, 14, 50, ("liner", int(s // 40)))
mid, f, u, d = plane.frame((A0 + A1) / 2)
f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
for side in (-1, 1):                                             # the wings, one with its engine
    root, tip = mid + d * side * 5 + Z * 2.6, mid + d * side * 30 - f * 13 + Z * (4.4 if side < 0 else .3)
    w.face([root - f * 5, root + f * 5, tip + f * 1.6, tip - f * 1.6], [(0, 80), (0, 0), (300, 40), (300, 80)], "tank", BOTH, ALWAYS, ("wing", side))
    e = mid + d * side * 14 - f * 1 + Z * (2.2 if side < 0 else 1.2)
    box(w, e, (6.4, 2.6, 2.6), f, "plane_skin", ("wing", side), metre=24)
t = plane.place(A1 - 5, 0, 0) if 0 else plane.place(A0 + 7, 0, 0)
fin = [t + Z * 7.4 - f * 5, t + Z * 17 - f * 7, t + Z * 17 - f * 2.5, t + Z * 7.4 + f * 7]
w.face(fin, [(0, 128), (10, 0), (60, 0), (128, 128)], "billboard_a", BOTH, ALWAYS, ("wing", 2))
for side in (-1, 1):
    a = t + Z * 8 + d * side * 1.0
    w.face([a - f * 4, a + f * 3, a + d * side * 9 - f * 3, a + d * side * 9 - f * 6], [(0, 60), (0, 0), (90, 30), (90, 60)], "tank", BOTH, ALWAYS, ("wing", 2))
plane.free.append((A0, A1, "liner"))

# --- people: a camp that has come out for this ---
def camps(s0, s1, side, off=9.0, every=17.0, seed=1):
    """1 / 1 per 17 m. Vans, tents, people on the roofs."""
    rng = np.random.default_rng(seed)
    for s in np.arange(s0, s1, every):
        if rng.random() < .15:
            continue
        p, f, u, d = main.frame(s, side * (WIDE / 2 + off + rng.uniform(0, 5)))
        way_ = f * side
        k = rng.random() < .5
        _panel(w, (p[0], p[1], 3.9), way_ if k else -way_, Z, 16, 8.4, "camp", ("camp", int(s // 70), side), BOTH | CLEAR | GLOW)


camps(LINE - 120, LINE + 130, 1, seed=1)
camps(LINE - 90, LINE + 60, -1, seed=2)
camps(near(main, 690, 60), near(main, 690, 260), 1, seed=3)
camps(near(main, 200, 620), near(main, 0, 620), 1, seed=4)
camps(near(main, -400, 310), near(main, -560, 310), -1, seed=5)
people(w, main, 1, LINE - 90, LINE + 40, off=3.2, seed=6, gaps=.05)
people(w, main, -1, LINE - 60, LINE + 70, off=3.2, seed=7, gaps=.05)
people(w, main, 1, DAMS[1] + 10, DAMS[1] + 90, off=3.2, seed=8, gaps=.1)
people(w, main, -1, DAMS[1] + 10, DAMS[1] + 90, off=3.2, seed=9, gaps=.1)
people(w, main, 1, near(main, -640, 240), near(main, -640, 120), off=3.2, seed=10, gaps=.1)
for s in (LINE - 40, LINE + 60, near(main, 330, 500), DAMS[1] + 50, near(main, -640, 80)):
    pennants(w, main, s, high=9.0, tall=3.4, over=2.5)

# --- balloons over the shore ---
for x, y, z, k, size in ((860, 60, 40, 0, 26), (930, 190, 78, 1, 26), (800, 420, 30, 2, 24), (560, 560, 66, 0, 26), (180, 780, 34, 1, 26), (-60, 800, 74, 2, 26), (-420, 640, 40, 0, 24), (-820, 480, 60, 1, 26), (-860, 120, 32, 2, 26),
                         (-330, 150, 58, 0, 24), (60, 230, 26, 2, 24), (420, 160, 70, 1, 24), (1040, -60, 110, 2, 26)):
    c = np.array([x, y, z])
    look = unit(np.array([main.line.p[:, 0].mean() - x, main.line.p[:, 1].mean() - y, 0]))
    for a in (look, np.cross(look, Z)):
        _panel(w, c, np.cross(a, Z), Z, size, size * 1.33, "balloon_" + "abc"[k], ("balloon", int(x), int(y)), BOTH | CLEAR | GLOW, ALWAYS if a is look else NEAR)

# --- the wall of the storm: stands far out in the second lap, and nowhere in the others ---
for k in range(4):
    with zone(w, f"storm_{k}", show=[(0, 9999)]):
        for j in range(4):
            t0, t1 = (np.radians(150 + 26 * k + 6.5 * q) for q in (j, j + 1))
            c = np.array([-100.0, 250, 0])
            a, b = (c + 900 * np.array([np.cos(t), np.sin(t), 0]) for t in (t0, t1))
            w.face([b - Z * 4, b + Z * 150, a + Z * 150, a - Z * 4], [(0, 128), (0, 0), (128, 0), (128, 128)], "storm_front", BOTH | CLEAR, ALWAYS)

# --- at the line ---
for k in range(5):
    q = np.array([LINE, LINE + 4])
    x = -WIDE / 2 + k * WIDE / 5
    strip(w, main, q, np.c_[np.full(2, x), np.full(2, .04)], np.c_[np.full(2, x + WIDE / 5), np.full(2, .04)], "start_line", ROAD, ALWAYS, ("line", 0), size=(5.0, 5.0))
gantry(w, main, LINE + 3, ["board_ads_a", "board_ads_b", "board_ads_c", "board_ads_d"], wide=9, high=3.6, bottom=8.0)

way_sign(w, main, P0, plane, size=5.6, warn=130.0)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, P0, plane, often=35)
w.thing("lights", main, 10, name="storm_lamps", p=(40, 2))
for name, s in zip(("lorry_0", "lorry_1", "lorry_2"), (near(main, 500, 330), near(main, -60, 600), near(main, -640, 60))):
    w.thing("area", main, s, name=name)
for s in ISLES:                                                  # left, middle or right of the small flags
    pad(w, main, s, 0, wide=5)
    tapes(w, main, s + 60, 0, many=5, step=6.0)
    bulbs(w, main, s - 14, -13, -13)
    bulbs(w, main, s - 14, 13, 13)
for k, s in enumerate(np.arange(near(main, -470, 0), main.length + LINE - 130, 78.0) % main.length):    # the long way home: a line of pads from flag to flag
    pad(w, main, s, (-9, 9)[k % 2], wide=5)
for name, x in (("yacht_0", -430), ("yacht_1", -250), ("yacht_2", -90)):     # and sails that cross it (gp_salt.c)
    w.thing("area", main, near(main, x, 0), name=name)
for s in DAMS:
    pad(w, main, s - 34, -10, wide=5)
    pad(w, main, s - 34, 10, wide=5)
pad(w, plane, A0 + 14, 0, wide=3.4)
pad(w, plane, A1 - 10, 0, wide=3.4)
bulbs(w, plane, A0 + 26, 0, 0)
bulbs(w, main, near(main, 640, 60), -12, -15)
bulbs(w, main, near(main, 330, 540), -13, -15)
bulbs(w, main, near(main, -270, 380), 8, 14)
bulbs(w, main, near(main, -600, 20), -12, -15)
if __name__ == "__main__":
    w.write("build/gp_salt.raw")
    print("lap", round(main.length), "airliner", round(plane.length), "for", round(P1 - P0))
