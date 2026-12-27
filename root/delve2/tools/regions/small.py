"""The last place: a passage a child can walk upright in, and a cave seven metres across.

The passage winds north from behind the small door of the House to the cave round (0, 0). Along it
are hollows in the wall; who sits in them is decided by r_small.c, which looks for the marks
Seat_0 .. Seat_10 (their first number is the kind of creature) and for the lights of the same names.
In the cave a small bed stands at the north wall. The lantern beside it (the light Heart) is dark
until its crystal is back in it.
"""

import math

import numpy as np

from kit import BOTH, CLEAR, GLOW, ring

PATH = [(0, -45), (0, -36.5), (-3.2, -29), (-3.2, -20.5), (2.4, -13.6), (1.6, -8.2), (0, -3.2)]
HIGH = 1.24

# Who may sit where: how far along the passage, on which side, the number of its kind (BEAST_*), and
# the colour of its hollow.
SEATS = [
    (3.6, 1, 1, (0.95, 0.72, 0.46)),     # a dog
    (6.6, -1, 2, (1.0, 0.7, 0.4)),       # porridge, cold at last
    (10.6, 1, 5, (0.36, 0.95, 0.95)),    # fish in a little water
    (13.6, -1, 3, (0.62, 0.72, 1.0)),    # birds, folded
    (17.4, 1, 6, (0.8, 0.8, 0.86)),      # a soldier, relieved
    (20.6, -1, 4, (0.7, 0.62, 1.1)),     # a moon, asleep
    (23.8, 1, 8, (0.62, 0.95, 0.5)),     # a hand that waves
    (27.4, -1, 7, (1.0, 0.6, 0.42)),     # the horse
    (30.6, 1, 11, (0.95, 0.86, 0.5)),    # one of the Order
    (33.8, -1, 9, (0.92, 0.9, 0.86)),    # a guest
    (36.8, 1, 10, (0.86, 0.72, 0.8)),    # a gown that rocks itself
]


def along(length):
    """A place on the path so many metres from its beginning, and the way it goes there."""
    for a, b in zip(PATH, PATH[1:]):
        d = math.dist(a, b)
        if length <= d:
            t = length / d
            return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t), ((b[0] - a[0]) / d, (b[1] - a[1]) / d)
        length -= d
    return PATH[-1], (0, 1)


def passage(r):
    """Low, rounded, worn smooth at the height of small hands."""
    rng = np.random.default_rng(3)
    with r.zone("Passage", (0, -40, 0.6)):
        for (xa, ya), (xb, yb) in zip(PATH, PATH[1:]):
            n = max(2, round(math.dist((xa, ya), (xb, yb)) / 4.5))
            for i in range(n):
                p, q = [np.array((xa + (xb - xa) * t, ya + (yb - ya) * t)) for t in (i / n, (i + 1) / n)]
                d = (q - p) / np.linalg.norm(q - p)
                s = np.array((d[1], -d[0]))
                points = []
                for c, w in ((p - d * 0.4, rng.uniform(0.86, 1.02)), (q + d * 0.4, rng.uniform(0.86, 1.02))):
                    points += [(*(c + s * w), 0), (*(c - s * w), 0), (*(c + s * w * 1.12), 0.55), (*(c - s * w * 1.12), 0.55), (*(c + s * w * 0.62), HIGH), (*(c - s * w * 0.62), HIGH)]
                r.hull(points, {"wall": "rock_rough", "ceiling": "rock_rough", "floor": "rock_brown"}, lux=0.5)


def seats(r):
    """A hollow at each place, high enough for whoever sits there."""
    for k, (far, side, kind, colour) in enumerate(SEATS):
        (x, y), (dx, dy) = along(far)
        out = np.array((dy, -dx)) * side
        yaw = math.degrees(math.atan2(out[1], out[0])) - 90
        with r.at((x, y, 0), yaw):
            # Local +y goes into the wall.
            deep = 2.7 if kind in (7, 8, 10) else 2.35
            tall = 1.95 if kind in (7, 8, 10, 11, 6) else 1.6
            base = [(-0.75, 0.55, 0), (0.75, 0.55, 0), (1.0, 1.4, 0), (0.6, deep, 0), (-0.6, deep, 0), (-1.0, 1.4, 0)]
            top = [(-0.55, 0.6, 1.05), (0.55, 0.6, 1.05), (0.7, 1.5, tall), (0.3, deep - 0.25, tall - 0.1), (-0.3, deep - 0.25, tall - 0.1), (-0.7, 1.5, tall)]
            r.hull(base + top, {"wall": "rock_rough", "ceiling": "rock_rough", "floor": "rock_brown"}, lux=0.5)
            seat = (0, 1.55, 0)
            p = r.world(seat)
        a = math.degrees(math.atan2(-out[1], -out[0]))
        r.thing("light", tuple(p), a, kind, name="Seat_%d" % k)
        r.lamp((p[0] - out[0] * 0.55, p[1] - out[1] * 0.55, 1.12), tuple(c * 0.55 for c in colour), 4.2, style="own", name="SeatLight_%d" % k)


def cave(r):
    """Seven metres across, and no higher than a room at home. Everything on its walls is at the
    height of a knee or as far up as a small hand can reach."""
    sides = 9
    a = [math.tau * (i + 0.5) / sides + 0.05 * math.sin(i * 4) for i in range(sides)]
    base = [(3.5 * math.cos(t), 3.5 * math.sin(t), 0) for t in a]
    waist = [(3.72 * math.cos(t), 3.72 * math.sin(t), 0.9) for t in a]
    top = [(2.2 * math.cos(t + 0.2), 2.2 * math.sin(t + 0.2), 2.75 + 0.2 * math.sin(t * 2)) for t in a]
    with r.zone("Cave", (0, 0, 1)):
        r.hull(base + waist + top, {"wall": "rock_chalk", "ceiling": "rock_rough", "floor": "rock_brown"}, lux=0.33)
    # The bed's alcove.
    r.hull([(x, y, z) for x in (-1.0, 1.0) for y, z in ((2.6, 0), (4.1, 0), (4.0, 1.2), (2.6, 1.7))], {"wall": "rock_chalk", "ceiling": "rock_chalk", "floor": "rock_brown"}, lux=0.33)
    r.thing("figure", (0, 3.1, 0), 270, 0, 0, 100, 0, name="bed_coat")
    # A stone for a table. The frame of the lantern stands on it; it has been empty for forty years.
    with r.piece(origin=(-1.15, 2.75, 0.15)):
        r.hull([(-1.5, 2.45, 0), (-0.85, 2.5, 0), (-0.8, 3.0, 0), (-1.45, 3.05, 0), (-1.42, 2.52, 0.34), (-0.9, 2.56, 0.36), (-0.88, 2.94, 0.34), (-1.4, 2.98, 0.33)], "rock_rough")
    r.lamp((-1.14, 2.6, 0.75), (0.2, 0.42, 0.22), 8, style="own", name="Heart", size=0.12)
    r.lamp((-1.1, 2.5, 0.8), (0.5, 0.25, 0.09), 7, style="own", name="Warm")
    # The drawings, one beside the other, from the door round to the bed.
    for i, (deg, mat, wide) in enumerate(((250, "chalk_01", 0.95), (222, "chalk_12", 0.9), (190, "chalk_05", 0.95), (158, "chalk_08", 0.95), (322, "chalk_04", 0.95), (352, "chalk_07", 0.95), (20, "chalk_11", 0.95))):
        t = math.radians(deg)
        with r.at((3.36 * math.cos(t), 3.36 * math.sin(t), 0.12), deg - 90):
            w = wide / 2
            r.poly([(-w, 0, 0), (-w, 0.05, wide), (w, 0.05, wide), (w, 0, 0)], mat, density=128 / 1.02, offset=(64, 128), lux=0.25)
    # Chalk, a wooden dog with four legs, a bowl.
    for x, y, yaw, what, size in ((1.35, 2.2, 40, "bowl", 60), (-2.3, 1.2, 200, "toy_block", 11), (1.9, -0.8, 80, "ball", 40), (1.75, 1.5, 30, "spinning_top", 12)):
        r.thing("figure", (x, y, 0), yaw, 0, 0, size, name=what)


def build(r):
    """The passage first, then the hollows and the cave at its end."""
    r.storeys = {"passage": 0.6}
    r.sections = {"cave": ("x", 0.05)}
    r.emit("ambient", (0.014, 0.014, 0.02))
    with r.palette("small"):
        passage(r)
        seats(r)
        cave(r)
        r.doorway((0, -45.3, 0), 1.2, 1.2, 0.9, None, portal=False, mat="wainscot", frame=False)
        r.box((-0.6, -45.9, 0), (0.6, -45.7, 1.2), "wainscot")
        with r.piece(origin=(0, -45.78, 0.6)):
            r.block((-0.6, -45.82, 0), (0.6, -45.74, 1.2), "door_red", density=(106, 106), offset=(64, 128))
    r.lamp((0, -44.4, 0.95), (0.6, 0.38, 0.24), 4.5)
    r.thing("start", (0, -43.6, 0), 90, 0, name="Door")
    r.thing("exit", (0, -45.1, 0), 270, 6, 1, 90, name="Back")
    r.thing("start", (0, -1.2, 0), 90, 1, name="Bedside")
    r.thing("scene", (0, 0.4, 0), 90, 11, 3, name="Game")
    r.thing("light", (0, 3.0, 0.5), 0, 0, name="Bed")
    r.thing("light", (-1.14, 2.75, 0.36), 0, 0, name="Frame")
    r.thing("goal", (0, 1.4, 0), 0, 1, name="There")
    r.thing("room", (0, 0, 1), 0, 9)
