"""GRAND HOTEL, the third track of the SNOW CUP: a winter evening, and nobody has told the guests.

Up the avenue between firs with lamps in them towards a front with a hundred lit windows; in at the door, through the
lobby round a fountain, down the marble stairs, a drift through the ballroom while they dance on, along a red carpet,
and out of the window at its end: down onto the ice rink. Then through the glass house with the pool and the palms, round
the park and up the avenue again.

Short cuts: a path through the deep snow of the park, for whoever has a push left. In the last lap the lights go out all
over the house, candles burn, over the roofs they let off fireworks, and somebody has left the kitchen doors open: straight
from the lobby into the corridor (gp_hotel.c).
"""
import numpy as np
from kit import *
from kit.street import _panel

w = World("gp_hotel", horizon=4, dusk=(200, 24), dawn=(80, 30), rich=80, visibility=420)
bumps = noise(41, 120.0, 3)
Z = np.array([0, 0, 1.0])

main = circuit(w, "House", [(0, -330), (0, 262, 58), (520, 262, 60), (520, 40, 54), (340, 40, 54), (340, -500, 62), (0, -500, 62)],
               [(0, -330, .5), (0, 0, 1), (0, 120, 1), (0, 172, -5), (60, 262, -5), (210, 262, 4.6), (262, 262, 5.4), (322, 262, -5.6), (420, 262, -5.6), (430, 40, -5), (340, -60, -4.6), (340, -240, -4.6), (340, -400, 0), (120, -500, .5)],
               width=15, lanes=3, ground="wet", sides=("wall", "wall"), lean=.03)
DOOR, HALL1 = near(main, 0, 0), near(main, 0, 120)
STAIR0, STAIR1 = near(main, 0, 122), near(main, 0, 172)
BALL1 = near(main, 74, 262)
SILL = near(main, 262, 262)                                      # the window
GAP = 34.0
leap(w, main, SILL, gap=GAP, high=.8, ramp=20)
RINK0, RINK1 = near(main, 322, 262), near(main, 520, 130)
POOL0, POOL1 = near(main, 340, -70), near(main, 340, -220)
LINE = near(main, 0, -170)
main.widen(-1, DOOR + 6, HALL1 - 6, 4.5, 16).widen(1, DOOR + 6, HALL1 - 6, 4.5, 16)
main.widen(-1, RINK0 + 4, RINK1, 11, 30).widen(1, RINK0 + 4, RINK1, 11, 30)
main.ground("ice", RINK0 - 6, RINK1)
main.ground("concrete", DOOR, BALL1)
K0, K1 = near(main, 0, 116), near(main, 176, 262)                 # the kitchen
kitchen = way(w, "Kitchen", [main.at(K0).out(11.5), (11.5, 176, -4.5, 50), (76, 250.5, -4.8, 60), main.at(K1).into(11.5)], width=8, lanes=1, ground="steel", sides=("wall", "wall"), bank=0)
P0, P1 = near(main, 340, -330), near(main, 0, -330)               # through the park
park = way(w, "Park", [main.at(P0).out(12), (328, -416, -.6, 50), (170, -430, .4, 90), (12, -416, .4, 50), main.at(P1).into(12)], width=9, lanes=1, ground="snow", sides=("soft", "soft"), bank=0)
D0, D1 = near(park, 236, -424), near(park, 236, -424) + 46
park.ground("sand", D0, D1)

# --- ground ---
HOUSE = [(-60, 0, 74, 310), (70, 246, 266, 278), (4, 120, 200, 262), (324, -222, 356, -68)]


_down = np.arange(SILL + GAP, SILL + GAP + 60, 4.0)
LANDING = main.place(_down, 0 * _down, 0 * _down)[:, 0], main.place(_down, 0 * _down, 0 * _down)[:, 2] - .4


def ground(x, y):
    x, y = np.asarray(x, float), np.asarray(y, float)
    low = np.interp(y, [-420, -260, -200, 400], [0, -4.2, -5.2, -5.4])
    east = np.clip((x - 210) / 70, 0, 1)
    h = low * east + (1 - east) * np.interp(y, [-10, 160], [0, -4])
    # Under the window the snow lies as high as the road that begins there and goes down with it; else a step would run
    # across the landing, a black bank left and right of it.
    k = np.clip(1.7 - np.hypot(np.maximum(np.abs(x - 296) - 30, 0) / 40, (y - 262) / 40), 0, 1)
    slope = np.interp(x, *LANDING)
    out = np.clip((np.hypot(x - 230, (y + 120) * .72) - 370) / 160, 0, 1.5)
    return (h + (bumps(x, y) + .6) * 3 + out ** 1.4 * 40) * (1 - k) + slope * k


land = Land(w, ground, near=3.0, far=26.0)
main.free += [(DOOR - 2, SILL + GAP + 4, "house"), (POOL0, POOL1, "pool")]
kitchen.free.append((0, kitchen.length, "house"))

# --- floors ---
def floor(r, a, b, tex, tile, half=None, flags=ROAD, step=16.0, far=40.0, h=0.0, layer=None):
    """A strip of floor along the way, `tile` metres to the picture, as wide as the road or `half` to each side."""
    for s0, s1 in pieces(r, a, b):
        k = turning(r, s0, s1)
        e = next(q for q in r.edges() if q[0] - 1e-6 <= (s0 + s1) / 2 <= q[1] + 1e-6)
        for lay, long in ((NEAR, min(step, np.sqrt(8 * k * .16))), (FAR, min(far, np.sqrt(8 * k * 1.3)))):
            s = steps(s0, s1, long)
            left, right = r.halves(s, e)
            n = len(s)
            left, right = (left, right) if half is None else (np.full(n, half), np.full(n, half))
            strip(w, r, s, np.c_[-left, np.full(n, h)], np.c_[right, np.full(n, h)], tex, flags, lay, ("road", r.name, round(s0, 1)), size=(None, tile) if tex == "carpet" else (tile, tile))


paved(w, main, 0, DOOR, kind="winter")
floor(main, STAIR0 - 2, STAIR0, "marble", 6.0, 12.0)
for s0 in np.arange(STAIR0, STAIR1 - .5, (STAIR1 - STAIR0) / 5):
    s = np.array([s0, s0 + (STAIR1 - STAIR0) / 5])
    strip(w, main, s, np.c_[np.full(2, -12.0), np.zeros(2)], np.c_[np.full(2, 12.0), np.zeros(2)], "marble_steps", ROAD, ALWAYS, ("stairs", 0), size=(8.0, 5.0))
    strip(w, main, s, np.c_[np.full(2, -3.2), np.full(2, .03)], np.c_[np.full(2, 3.2), np.full(2, .03)], "carpet", ROAD, ALWAYS, ("stairs", 0), size=(None, 8.0))
floor(main, BALL1, SILL, "carpet", 15.0)
surface(w, main, RINK0 - 28, RINK0 + 4, kind="ice", step=16, far=32, lanes=1)
floor(main, RINK0 + 4, RINK1, "ice", 6.0, flags=ROAD | WET)
paved(w, main, RINK1, POOL0, kind="winter")
floor(main, POOL0, POOL1, "lagoon", 11.0, flags=ROAD | GLOW)
paved(w, main, POOL1, None, kind="winter")
floor(kitchen, 0, None, "steel_deck", 4.0)
paved(w, park, 0, D0, kind="winter")
paved(w, park, D1, None, kind="winter")
floor(park, D0, D1, "snow_field", 9.0)


def slab(x0, y0, x1, y1, z, tex, tile, flags=WET, cell=24.0, tag="slab", skip=()):
    """A level floor in tiles; the picture goes on from one to the next."""
    xs, ys = (np.linspace(a, b, max(1, round((b - a) / cell)) + 1) for a, b in ((x0, x1), (y0, y1)))
    k = 128 / tile
    for a, b in zip(xs, xs[1:]):
        for c, d in zip(ys, ys[1:]):
            q = [(a, c, z), (a, d, z), (b, d, z), (b, c, z)]
            w.face(q, [(p[0] * k, -p[1] * k) for p in q], tex, flags, ALWAYS, (tag, int(a // 48), int(c // 48)))


def upright(p, q, z0, z1, tex, wide, high, flags=BOTH, tag=("wall", 0), layer=ALWAYS, cell=24.0):
    """A wall from p to q (x, y), a repeat of the picture `wide` by `high` metres."""
    p, q = np.array(p, float), np.array(q, float)
    long = np.hypot(*(q - p))
    at = np.linspace(0, 1, max(1, round(long / cell)) + 1)
    for a, b in zip(at, at[1:]):
        u, v = p + (q - p) * a, p + (q - p) * b
        k = 128 * round((b - a) * long / wide) if (b - a) * long > wide * .7 else 128 * (b - a) * long / wide
        t = 128 * (z1 - z0) / high
        w.face([(*u, z0), (*u, z1), (*v, z1), (*v, z0)], [(0, 128), (0, 128 - t), (k, 128 - t), (k, 128)], tex, flags, layer, tag)


def opening(p, q, a, b, z0, z1, top, tex, wide, high, flags=BOTH, tag=("wall", 0)):
    """The same with a way through it from a to b metres along, up to the height `top`."""
    p, q = np.array(p, float), np.array(q, float)
    f = (q - p) / np.hypot(*(q - p))
    upright(p, p + f * a, z0, z1, tex, wide, high, flags, tag)
    upright(p + f * b, q, z0, z1, tex, wide, high, flags, tag)
    upright(p + f * a, p + f * b, top, z1, tex, wide, high, flags, tag)


LAMPS, CANDLES = 20, 21                                          # what burns until the last lap, and what in it
TUBE, TUBE_END = K0 + 46, near(main, 136, 262)                    # where the kitchen has walls of its own, along the lap
NICHE, WIDE = TUBE_END, 15.9                                     # the corridor is wider where it comes in again
IN = [(int(DOOR - 150), int(SILL + 6))]                          # from where one sees into the house
GOLD = (255, 206, 130)


def shine(place, power, reach, colour=GOLD, size=.0):
    """A lamp of the house. Its light belongs to no switch, as the rooms are groups and those have none (gp_hotel.c turns all
    of it down); its bulb does, and so does the candle that takes its place."""
    held, w.group = w.group, None
    tag = int(place[0] // 40), int(place[1] // 40)
    w.lamp(place, colour, .1, 0, reach, power, ("shine", *tag), glow=False)
    if size:
        w.style = LAMPS
        w.lamp(place, colour, size, LAMP_ROW, 6, 0, ("bulb", *tag))
    w.style = CANDLES
    w.lamp(np.asarray(place) - Z * 2.0, (255, 150, 60), .55, 0, 6, 0, ("candle", *tag))
    w.group, w.style = held, 0


def light(place, tag, power=330):
    """A chandelier: two crossed pictures and its light."""
    p = np.array(place, float)
    cross(w, p - Z * 3.2, 7.4, 6.4, "chandelier", tag, ALWAYS, 45, GLOW)
    shine(p - Z * 2.6, power, 44)


# --- the lobby ---
with zone(w, "lobby", show=IN, most=48):
    slab(-18, 0, 18, 122, .98, "marble", 9.0)
    for x in (-18, 18):
        upright((x, 0), (x, 122), 1, 14, "hall_wall", 12, 8.6)
        for y in np.arange(12, 122, 18.0):                       # the gallery with those who look on
            _panel(w, (x * .93, y, 9.2), (0, 1, 0), Z, 16, 5.6, "guests", None, BOTH | CLEAR)
        upright((x * .9, 0), (x * .9, 122), 5.6, 6.9, "station_edge", 8, 1.3)
        w.face([(x * .9, 0, 5.7), (x * .9, 122, 5.7), (x, 122, 5.7), (x, 0, 5.7)], [(0, 0), (900, 0), (900, 40), (0, 40)], "wood_deck", BOTH, ALWAYS)
    w.face([(18, 0, 14), (18, 122, 14), (-18, 122, 14), (-18, 0, 14)], [(0, 0), (1300, 0), (1300, 384), (0, 384)], "marble", BOTH, ALWAYS)
    opening((-18, 122), (18, 122), 6, 30, -5, 14, 11, "hall_wall", 12, 8.6)
with zone(w, "lobby_things", show=IN):
    for x in (-13.6, 13.6):                                      # columns along the way
        for y in np.arange(18, 118, 20.0):
            box(w, (x, y, 7.5), (1.3, 1.3, 13), (0, 1, 0), "wall_white", None, ALWAYS, bottom=False, top=False)
    for y in (30, 92):
        light((0, y, 14), None, 200)
F = near(main, 0, 62)                                            # the fountain in the middle: left or right
with zone(w, "fountain", show=IN):
    ring = [(3.4 * np.cos(t), 62 + 3.4 * np.sin(t)) for t in np.linspace(0, 2 * np.pi, 9)]
    for a, b in zip(ring, ring[1:]):
        w.face([(*b, 1), (*b, 2.1), (*a, 2.1), (*a, 1)], [(0, 40), (0, 0), (80, 0), (80, 40)], "wall_white", BOTH, ALWAYS)
    w.face([(*q, 1.9) for q in ring[:-1][::-1][:4]], [(0, 0), (60, 0), (60, 60), (0, 60)], "lagoon", BOTH | GLOW, ALWAYS)
    w.face([(*q, 1.9) for q in (ring[0], ring[7], ring[6], ring[5], ring[4])[:4]], [(0, 0), (60, 0), (60, 60), (0, 60)], "lagoon", BOTH | GLOW, ALWAYS)
    box(w, (0, 62, 3.4), (.9, .9, 4.6), (0, 1, 0), "wall_white", None, ALWAYS, bottom=False)
shine((0, 62, 6.5), 170, 26, (190, 225, 255))
w.block(main, F, 3.0, 0, 3.0, high=5)
w.thing("area", main, F, name="fountain")

# --- the stairs and the ballroom ---
with zone(w, "stairs", show=IN, most=48, cut=(TUBE, TUBE_END)):
    upright((-12, 122), (-12, 172), -5, 14, "hall_wall", 12, 8.6)
    upright((16, 122), (16, 152), -5, 14, "hall_wall", 12, 8.6)
    upright((12, 152), (12, 172), -5, 14, "hall_wall", 12, 8.6)
    w.face([(16, 122, 14), (16, 172, 14), (-12, 172, 14), (-12, 122, 14)], [(0, 0), (540, 0), (540, 256), (0, 256)], "marble", BOTH, ALWAYS)
BIN = [(int(HALL1 - 70), int(SILL + 4))]
with zone(w, "ball", show=BIN, most=48, cut=(TUBE, TUBE_END)):
    slab(-50, 172, 74, 306, -5.02, "marble", 9.0, cell=42)
    opening((-50, 172), (74, 172), 38, 62, -5, 13, 9, "hall_wall", 12, 9)
    upright((-50, 306), (-50, 172), -5, 13, "hall_wall", 12, 9)
    upright((74, 306), (-50, 306), -5, 13, "hall_wall", 12, 9)
    opening((74, 306), (74, 172), 35.5, 52.5, -5, 13, 3.4, "hall_wall", 12, 9)
    w.face([(74, 172, 13), (74, 306, 13), (-50, 306, 13), (-50, 172, 13)], [(0, 0), (1024, 0), (1024, 960), (0, 960)], "marble", BOTH, ALWAYS)
with zone(w, "ball_things", show=BIN, cut=(TUBE, TUBE_END)):
    for x, y in ((-18, 205), (20, 215), (-20, 262), (30, 288), (50, 230)):
        light((x, y, 13), None)
    for k, t in enumerate(np.linspace(np.pi * .52, np.pi * 1.32, 9)):   # they stand round the floor
        c = np.array([52.0, 214.0]) + 82 * np.array([np.cos(t), np.sin(t)])
        if -48 < c[0] < 72 and 174 < c[1] < 304:
            _panel(w, (*c, -3.2), (np.sin(t), -np.cos(t), 0), Z, 13, 4.4, "guests", None, BOTH | CLEAR)
    for x, y in ((40, 200), (52, 214), (34, 218), (56, 192)):    # tables that are laid, inside the bend
        box(w, (x, y, -4.4), (3, 3, 1.2), (1, 1, 0), "screen_white", None, ALWAYS, bottom=False)
    _panel(w, (-44, 292, -1), unit(np.array([1.0, 1.0, 0])), Z, 18, 8, "crowd_night_a", None, BOTH | CLEAR)
w.style = 0

# --- the corridor ---
CIN = [(int(STAIR1 - 20), int(SILL + 6))]
with zone(w, "corridor", show=CIN, most=48, cut=(TUBE, TUBE_END - 45)):
    for s0, s1 in [*pieces(main, BALL1, NICHE), *pieces(main, NICHE, K1 + 2), *pieces(main, K1 + 2, SILL)]:
        s = steps(s0, s1, 16.0)
        n = len(s)
        wide = np.full(n, WIDE) if NICHE - 1 < s0 < K1 + 1 else np.maximum(np.array(main.halves(s)[1]) + .4, 7.9) if s0 > K1 else np.full(n, 7.9)
        e = lambda x, h: np.c_[np.full(n, x), np.full(n, h)]
        strip(w, main, s, e(-7.9, 7.4), e(-7.9, 0), "hall_wall", BOTH, ALWAYS, None, size=(7.4, 9.0))
        strip(w, main, s, e(wide, 0), e(wide, 7.4), "hall_wall", BOTH, ALWAYS, None, size=(7.4, 9.0))
        strip(w, main, s, e(wide, 7.4), e(-7.9, 7.4), "marble", BOTH, ALWAYS, None, size=(8.0, 8.0))
for s in np.arange(BALL1 + 12, SILL, 24.0):
    shine(main.place(s, 0, 5.4), 125, 26, size=.6)
for s, k in ((BALL1 + 40, -1), (BALL1 + 90, 1), (BALL1 + 130, -1)):
    _panel(w, main.place(s, k * 7.2, 1.7), main.line.at(s)[1], Z, 7, 3.4, "guests", ("corridor", int(s)), BOTH | CLEAR)

# --- the kitchen ---
with zone(w, "kitchen", show=[(0, 1)], most=48):
    for s0, s1 in pieces(kitchen, 34, kitchen.length - 40):
        s = steps(s0, s1, 12.0)
        n = len(s)
        e = lambda x, h: np.c_[np.full(n, x), np.full(n, h)]
        strip(w, kitchen, s, e(-4.3, 4.6), e(-4.3, 0), "kitchen", BOTH, ALWAYS, None, size=(4.6, 8.0))
        strip(w, kitchen, s, e(4.3, 0), e(4.3, 4.6), "kitchen", BOTH, ALWAYS, None, size=(4.6, 8.0))
        strip(w, kitchen, s, e(4.3, 4.6), e(-4.3, 4.6), "station_roof", BOTH | GLOW, ALWAYS, None, size=(4.0, 4.0))
for s in np.arange(44, kitchen.length - 40, 18.0):
    w.lamp(kitchen.place(s, 0, 3.6), (230, 244, 255), .1, 0, 14, 26, ("kitchen", int(s // 60)), glow=False)
for k, (s, a, b, high) in enumerate(((K0 + 36, 7.9, 16, 9), (NICHE, 7.9, WIDE, 7.4))):   # swing doors where the kitchen begins and ends, for all who are not in it
    p, q = main.place(s, a, -.2), main.place(s, b, -.2)
    with zone(w, f"swing{k}", hide=[(0, 1)], cut=(TUBE - 30, TUBE_END + 90)):
        w.face([p, p + Z * high, q + Z * high, q], [(0, 128), (0, 0), (128, 0), (128, 128)], "gate_wood", BOTH, ALWAYS)
shut_mouth(w, main, K0, 1, "kitchen_shut", tex="gate_wood", high=3.0, before=30.0)
w.block(kitchen, 22, 1.2, 0, 5.0, high=5, thing="kitchen_shut")
w.thing("gate", kitchen, 22, name="kitchen_shut", p=(0, 0))
way_sign(w, main, K0, kitchen, gate="kitchen_shut", size=4.6)
way_sign(w, main, P0, park)

# --- the house from outside ---
OUT = [(int(DOOR + 8), int(SILL - 6))]
FRONT = 31.5
with zone(w, "front", hide=OUT, cut=(DOOR, SILL)):
    opening((-120, -.4), (120, -.4), 110, 130, 0, FRONT, 8.2, "hotel_front", 16, 7.0, flags=0)
    w.face([(-120, 0, FRONT), (-120, 26, FRONT + 12), (120, 26, FRONT + 12), (120, 0, FRONT)], [(0, 128), (0, 0), (1600, 0), (1600, 128)], "roof_tile", 0, ALWAYS)
    for x in (-120, 120):                                        # a tower at each corner, with a pointed roof
        c = np.array([x, 4.0, 0])
        for j in range(8):
            a, b = (c + 11 * np.array([np.cos(t), np.sin(t), 0]) for t in (np.pi / 4 * j + .39, np.pi / 4 * (j + 1) + .39))
            w.face([a, a + Z * 40, b + Z * 40, b], [(0, 731), (0, 0), (68, 0), (68, 731)], "hotel_front", 0, ALWAYS)
            w.face([a + Z * 40, c + Z * 58, b + Z * 40], [(0, 128), (32, 0), (64, 128)], "roof_tile", 0, ALWAYS)
    box(w, (0, -5, 9.2), (26, 11, 1.2), (1, 0, 0), "station_edge", None, ALWAYS, metre=32)
    _panel(w, (0, -10.8, 13.4), (1, 0, 0), Z, 22, 6, "sign_c", None, BOTH | CLEAR | GLOW)
    for x in (-11, 11):
        box(w, (x, -9, 4.4), (1.4, 1.4, 8.8), (1, 0, 0), "wall_white", None, ALWAYS, bottom=False, top=False)
with zone(w, "back", hide=[(0, int(SILL - 10)), (int(POOL1 + 80), 9999)], most=48, cut=(DOOR, SILL)):
    opening((266, 340), (266, 180), 69.5, 86.5, -6, 24, 13.4, "hotel_front", 16, 7.0, flags=0)
    w.face([(266, 262 - 8.5, -6), (266, 262 - 8.5, 4.4), (266, 262 + 8.5, 4.4), (266, 262 + 8.5, -6)], [(0, 128), (0, 0), (128, 0), (128, 128)], "hotel_front", 0, ALWAYS)
    w.face([(266, 180, 24), (246, 180, 34), (246, 340, 34), (266, 340, 24)], [(0, 128), (0, 0), (1000, 0), (1000, 128)], "roof_tile", BOTH, ALWAYS)
    upright((180, 180), (266, 180), -6, 24, "hotel_front", 16, 7.0, flags=0)
for y in (262 - 8.4, 262 + 8.4):                                 # curtains that blow out of the window
    _panel(w, (267.5, y, 9.2), (.6, .8 if y > 262 else -.8, 0), Z, 3.4, 8.4, "awning", ("window", 0), BOTH)
w.lamp((268, 262, 13), GOLD, 1.0, 0, 34, 260, ("window", 0))

# --- the rink ---
for side in (-1, 1):
    for s0, s1 in pieces(main, RINK0 + 10, RINK1):
        s = steps(s0, s1, 16.0)
        x = side * (np.array(main.halves(s)[int(side > 0)]) + .1)
        lo, hi = main.place(s, x, np.full(len(s), -.1)), main.place(s, x, np.full(len(s), 1.3))
        for i in range(len(s) - 1):
            c, t = [lo[i], hi[i], hi[i + 1], lo[i + 1]], [(0, 128), (0, 0), (256, 0), (256, 128)]
            w.face(c[::-side], t[::-side], ("board_ads_a", "board_ads_b", "board_ads_c", "board_ads_d")[int(s[i] // 16) % 4], BOTH, ALWAYS, ("road", main.name, round(s0, 1)))
    crowd(w, main, side, RINK0 + 16, RINK1 - 6, off=1.2, high=4.0)
for s in np.arange(RINK0 + 4, RINK1, 30.0):
    pennants(w, main, s, high=8.6, tall=2.8, over=1.0, tex="light_string")
spots(w, main, RINK0 - 20, RINK1, ((255, 200, 140), (150, 210, 255), (255, 170, 200)), every=26, high=10, reach=30, power=260)

# --- the glass house with the pool ---
PIN = [(int(RINK1 + 20), int(POOL1 + 10))]
for x in (324, 356):
    upright((x, -70), (x, -220), -4.6, 5.4, "summit_glass", 10, 10, tag=("pool", x))
for y, side in ((-70, 1), (-220, -1)):
    opening((324, y), (356, y), 7.5, 24.5, -4.6, 8, 2.6, "summit_glass", 10, 10, BOTH | GLOW, ("pool", y))
for a, b, z0, z1 in ((324, 340, 5.4, 11), (340, 356, 11, 5.4)):
    w.face([(a, -220, z0), (a, -70, z0), (b, -70, z1), (b, -220, z1)], [(0, 0), (1900, 0), (1900, 220), (0, 220)], "summit_glass", BOTH, ALWAYS, ("pool", 1))
with zone(w, "pool", show=PIN, most=48):
    for x in (324, 348):
        slab(x, -220, x + 8, -70, -4.4, "wall_white", 6.0, cell=50, flags=0)
    for y in np.arange(-206, -76, 22.0):
        for x in (328.5, 351.5):
            cross(w, (x, y, -4.6), 6.5, 9.0, "palm", None, ALWAYS, 30, GLOW)
        _panel(w, (329, y + 10, -2.7), (0, 1, 0), Z, 11, 3.6, "crowd_day", None, BOTH | CLEAR | GLOW)
        cross(w, (352.5, y + 11, -4.5), 3.2, 3.1, "parasol_red", None, ALWAYS, 20, GLOW)
for y in np.arange(-204, -76, 32.0):
    shine((340, y, 5.0), 200, 26, (190, 240, 255), size=.7)
main.room("hall", POOL0, POOL1).room("hall", DOOR, SILL)

# --- land, park, avenue ---
w.style = 15
house = lambda x, y: any(a - 6 < x < c + 6 and b - 2 < y < d + 6 for a, b, c, d in HOUSE)
land.lay(lambda x, y, z, steep: None if house(x, y) else "rock_black" if steep > .6 and not (270 < x < 330 and 170 < y < 350) else "snow_field", reach=26.0, cell=lambda r, a, b: 16 if turning(r, a, b) < 70 else 40, mid_reach=60.0, far_cell=80.0, far_reach=230.0, closed=True)
seam(w, land, main, SILL + GAP, "snow_field", floor=-2.6)          # under the window, where the road begins again
x0, z0 = (float(v) for v in main.place(SILL + GAP, 0, 0)[[0, 2]])
q = [(267, 214, -2.3), (267, 310, -2.3), (x0 - 11, 310, -2.55), (x0 - 11, 214, -2.55)]      # and right at the foot of the house
w.face(q, [(v[0] * 10.67, -v[1] * 10.67) for v in q], "snow_field", BOTH, ALWAYS, ("seam", "foot"))
w.style = 0


def spans(a, b, *holes):
    for lo, hi in sorted(holes):
        if lo > a:
            yield a, min(lo, b)
        a = max(a, hi)
    if b > a:
        yield a, b


def hedge(side, a, b, high=1.6):
    """1 / 1. A clipped hedge under snow."""
    for s0, s1 in pieces(main, a, b):
        k = turning(main, s0, s1)
        s = steps(s0, s1, min(24, np.sqrt(8 * k * 1.2)))
        e = next(q for q in main.edges() if q[0] - 1e-6 <= (s0 + s1) / 2 <= q[1] + 1e-6)
        x = side * (np.array(main.halves(s, e)[int(side > 0)]) + .15)
        lo, hi = main.place(s, x, np.full(len(s), -.15)), main.place(s, x + side * .3, np.full(len(s), high))
        for i in range(len(s) - 1):
            k = (s[i + 1] - s[i]) * 16
            c, t = [lo[i], hi[i], hi[i + 1], lo[i + 1]], [(0, 128), (0, 0), (k, 0), (k, 128)]
            w.face(c[::-side], t[::-side], "snow_bank", BOTH, ALWAYS, ("road", main.name, round(s0, 1)))


for a, b in spans(0, main.length, (DOOR, RINK1 + 2), (POOL0, POOL1)):
    hedge(-1, a, b)
    for q in spans(a, b, (P0 - 40, P0 + 34), (P1 - 30, P1 + 40)):
        hedge(1, *q)
for y in np.arange(-418, -16, 26.0):                             # the avenue: firs with lamps in them
    for x in (-13.5, 13.5):
        if x > 0 and -440 < y < -276:
            continue
        cross(w, (x, y, -.4), 7.5, 13, "fir_snow", ("avenue", int(y // 60)), ALWAYS, 30, GLOW)
        for j in range(4):
            w.lamp((x + np.cos(j * 2.4 + y) * (2.8 - j * .5), y - np.sin(j * 2.4 + y) * (2.8 - j * .5), 3 + j * 2.2), ((255, 90, 70), (255, 210, 100), (110, 230, 150), (120, 190, 255))[(j + int(y // 26)) % 4], .55, LAMP_ROW, 7, 8, ("avenue", int(y // 60)))
spots(w, main, near(main, 0, -460), DOOR - 4, ((255, 200, 140), (255, 170, 110)), every=34, high=8, reach=24, power=130)
spots(w, main, RINK1 + 10, POOL0 - 10, ((150, 200, 255), (255, 200, 140)), every=36, high=8, reach=24, power=120)
spots(w, main, POOL1 + 20, near(main, 60, -500), ((150, 200, 255), (255, 200, 140)), every=44, high=8, reach=24, power=110)
crowd(w, main, -1, LINE - 80, LINE + 90, off=2.0, high=3.6)
crowd(w, main, 1, LINE - 60, LINE + 90, off=2.0, high=3.6)
crowd(w, main, 1, near(main, 520, 60), near(main, 470, 40), off=2.0)
crowd(w, main, -1, near(main, 340, -460), near(main, 280, -500), off=2.0)
crowd(w, main, -1, near(main, 40, -500), near(main, 0, -450), off=2.0)
for s in np.arange(RINK1 + 16, near(main, 340, -20), 34.0):       # arches of light over the way through the park
    arch(w, main, s, ("amber", "white")[int(s / 34) % 2], high=6.4, off=.5)
for s in np.arange(near(main, 260, -500), near(main, 60, -500), 34.0):
    arch(w, main, s, ("amber", "white", "cyan")[int(s / 34) % 3], high=6.4, off=.5)
for side in (-1, 1):                                             # tall hedges from the glass house to the last bend
    a, b = POOL1 + 14, near(main, 340, -262) if side > 0 else near(main, 340, -436)
    at = np.arange(a, b, 20.0)
    for u, v in zip(at, at[1:]):
        p, q = main.place(u, side * 10.4, -.3), main.place(v - 2.5, side * 10.4, -.3)
        c = [p, p + Z * 4.2, q + Z * 4.2, q]
        w.face(c if side < 0 else c[::-1], [(0, 126), (0, 2), (512, 2), (512, 126)] if side < 0 else [(512, 126), (512, 2), (0, 2), (0, 126)], "hedge", BOTH | CLEAR, ALWAYS, ("maze", int(u // 80), side))
        w.lamp(main.place(v - 1.2, side * 9.6, 2.6), (255, 200, 120), .7, 0, 14, 60, ("maze", int(u // 80), side))
for a, b, side in ((near(main, 512, 48) - 30, near(main, 512, 48) + 30, -1), (near(main, 348, 32) - 30, near(main, 348, 32) + 30, 1), (near(main, 330, -490) - 32, near(main, 330, -490) + 32, -1), (near(main, 10, -490) - 32, near(main, 10, -490) + 32, -1)):
    bend_boards(w, main, a, b, side, off=1.4, every=11.0, size=2.6, bottom=1.5)
for s in (LINE - 50, LINE + 40, LINE + 90, near(main, 430, 40), near(main, 340, -10), near(main, 340, -280), near(main, 200, -500), near(main, 100, -500)):
    pennants(w, main, s, high=6.8, tall=2.2, over=1.4, tex="light_string")
for k, (x, y) in enumerate(((400, -30), (412, -110), (404, -190), (270, -40), (262, -130), (274, -210), (250, -300), (90, -300), (170, -360), (120, -250), (430, -300), (60, -560), (180, -560), (290, -560), (560, 160), (580, 60), (450, 120), (400, 130))):
    z = float(land.height(x, y))                                 # clipped trees in the park, balls and cones, with a lamp under each
    if not free_of(w, x, y, 6):
        continue
    cross(w, (x, y, z - .3), 9, 15, "fir_snow", ("park", k), ALWAYS, k * 17, GLOW)
    w.lamp((x + 2, y - 3, z + 1.6), (255, 190, 110), .7, 0, 16, 40, ("park", k))
plants(w, land, "fir_snow", (7, 12), lambda x, y, z: not house(x, y) and (y < -520 or x > 540 or x < -20 and y < -30), 7, 60, 4, far=3)

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .03)], np.c_[np.full(2, 7.5), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=7, high=3, bottom=6.2)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, K0, kitchen, often=1)
cut(w, main, P0, park, often=30, push=True)
w.thing("lights", main, DOOR + 20, name="house_lamps", p=(LAMPS, 2))
w.thing("lights", main, DOOR + 24, name="house_candles", p=(CANDLES, 2))
pad(w, main, DOOR - 40, 0, wide=5)
pad(w, main, BALL1 + 24, -4)
pad(w, main, SILL - 30, 0, wide=5)
pad(w, main, near(main, 450, 40), 4)
pad(w, main, POOL0 + 60, -4.5)
pad(w, main, POOL0 + 100, 4.5)
pad(w, main, near(main, 200, -500), 0)
pad(w, park, D0 - 14, 0, wide=3)
pad(w, park, D1 + 30, 0, wide=3)
pad(w, park, D1 + 110, 0, wide=3)
pad(w, kitchen, kitchen.length * .5, 0, wide=3)
tapes(w, main, near(main, 0, -90), 0)
tapes(w, main, BALL1 + 70, 0)
tapes(w, main, near(main, 420, 40), 0)
tapes(w, main, near(main, 340, -300), 0)
bulbs(w, main, DOOR + 40, -7, -7)
bulbs(w, main, DOOR + 40, 7, 7)
bulbs(w, main, near(main, 10, 240), 4, 5.5)
bulbs(w, main, BALL1 + 100, 5, -5, many=6, step=7)
bulbs(w, main, near(main, 480, 254), 10, 12)
bulbs(w, main, near(main, 510, 160), -10, -12)
bulbs(w, main, POOL0 + 20, 0, 0, many=6, step=8)
bulbs(w, main, near(main, 330, -478), 4, 5.5)
bulbs(w, main, near(main, 0, -420), -5, 0)
bulbs(w, park, D0 + 40, 0, 0)
bulbs(w, kitchen, 60, 0, 0)
if __name__ == "__main__":
    w.write("build/gp_hotel.raw")
    print("lap", round(main.length), "kitchen", round(kitchen.length), "for", round(K1 - K0), "park", round(park.length), "for", round(main.length + P1 - P0) if P1 < P0 else round(P1 - P0), "marks", [round(x) for x in (LINE, DOOR, STAIR0, BALL1, SILL, RINK0, RINK1, POOL0, POOL1)])
