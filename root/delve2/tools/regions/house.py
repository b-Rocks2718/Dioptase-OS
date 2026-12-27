"""The House. A front as flat and as crooked as a drawing, forty metres high, at the
end of a valley; behind it a hall that is a mirror about its own middle, with stairs
that stop in the air and their other half hanging from the ceiling.

Everything in it has three times the size it should have. Metres, x east, y north, the
front stands at y = 0. The ground of the valley and the gallery of the hall are z = 0.
What is upstairs is upside down: `flip` builds a thing at the ceiling that has been
drawn for the floor.
"""

import math

from kit import ADD, BOTH, CLEAR, GLOW, ring
from kit.core import PICTURES

LAMP = (1.55, 1.05, 0.6)      # small lamps with shades
WINDOW = (1.6, 1.12, 0.62)
NIGHT = (0.5, 0.68, 1.4)       # everything that is upstairs or outside
DEEP = (0.32, 0.5, 1.6)        # the upper half of the hall
WATER_LIGHT = (0.34, 1.3, 1.22)
PALE = (0.62, 0.85, 1.35)      # what falls through windows behind which there is nothing
EMBER = (1.9, 0.55, 0.14)
GREEN = (0.2, 1.4, 0.75)

BIG = 128 / 6                  # texels a metre of wallpaper: patterns three times too large
FLOOR, CEILING = -8.0, 22.0    # of the hall
MIDDLE = FLOOR + CEILING       # a height z and MIDDLE - z are each other's reflection


# ---- Small things everything is made of ----

def panel(r, at, facing, width, height, mat, flags=0, lux=2, flip=False, proud=0.02):
    """One whole picture on a wall, its foot in the middle at `at`. Facing is the way it
    looks: 0 east, 90 north. A flipped one stands on its head and hangs from `at`."""
    n = PICTURES[mat]["size"]
    d = (min(127, n / width), min(127, n / height))
    w = width / 2
    with r.at(at, facing + 90):
        if flip:
            r.poly([(-w, -proud, -height), (-w, -proud, 0), (w, -proud, 0), (w, -proud, -height)],
                   mat, flags, lux, density=d, offset=(n / 2, n), along=(-1, 0, 0))
        else:
            r.poly([(-w, -proud, 0), (-w, -proud, height), (w, -proud, height), (w, -proud, 0)],
                   mat, flags, lux, density=d, offset=(n / 2, n))


def blind_door(r, at, facing, width=2.6, height=5.6, flip=False):
    """A door with nothing behind it: only the picture of one, as flat as it was told."""
    kind = ("door_leaf", "door_plank", "door_green", "door_leaf", "door_cream", "door_plank")[int(6 * r.rng.random())]
    panel(r, at, facing, width, height, kind, flip=flip, proud=0.05)


def flipped(z0, z1, flip):
    """The heights of a body, or those of its reflection in the ceiling."""
    return (MIDDLE - z1, MIDDLE - z0) if flip else (z0, z1)


def big_steps(r, a, b, width, count, mat="carpet", flip=False, cheek=0.35, rail=2.3, thick=0.9):
    """A flight with carpet between two cheeks of wood, a banister as high as a man on both.
    a and b are the middles of its foot and its head."""
    (ax, ay, az), (bx, by, bz) = a, b
    with r.run((ax, ay, 0), (bx, by, 0)) as (length, _), r.piece(origin=(0, length / 2, 0)):
        d, h, w = length / count, (bz - az) / count, width / 2
        for i in range(count):
            z = az + (i + 1) * h
            lo, hi = flipped(z - h - 0.3, z, flip)
            # The cheeks and the sheet below close the flight. Keep every
            # collision box, but only paint the tread and the exposed rise
            # between steps. Both ends still have all their faces.
            y = i * d
            carpet = mat
            if 0 < i < count - 1:
                carpet = {"wall": None, "ceiling": mat if flip else None, "floor": None if flip else mat}
                bottom, top = flipped(z - h, z, flip)
                r.poly([(-w, y, top), (w, y, top), (w, y, bottom), (-w, y, bottom)],
                       mat, along=(1, 0, 0), density=32, lux=2)
            r.block((-w, y, lo), (w, (i + 1) * d + 0.02, hi), carpet, along=(1, 0, 0), density=32, lux=2)
        # One smooth sheet under the steps hides their undersides.
        under = [(-w, 0, az - 0.55), (-w, length, bz - 0.85), (w, length, bz - 0.85), (w, 0, az - 0.55)]
        if flip:
            r.poly([(x, y, MIDDLE - z) for x, y, z in under], "wainscot", 0, 2, density=32)
        else:
            r.poly(under[::-1], "wainscot", 0, 2, density=32)
        for s in (-1, 1):
            x0, x1 = sorted((s * w, s * (w + cheek)))
            pts = []
            for x in (x0, x1):
                for y, z in ((0, az), (length, bz)):
                    for e in (-thick, 0.45):
                        v = max(z + e, az) if e < 0 and y == 0 else z + e
                        pts.append((x, y, MIDDLE - v if flip else v))
            r.hull(pts, "wainscot", density=32, lux=2, along=(0, 1, 0))
            slope(r, s * (w + cheek / 2), length, az + 0.4, bz + 0.4, rail, flip)


def slope(r, x, length, z0, z1, height, flip):
    """The railing of a flight: the same cut-out sheet as on the level, pushed askew so that
    the bars stay upright. Its picture has axes the kit does not know, so it is written out."""
    d, k = 128 / height, (z1 - z0) / length
    s = -1 if flip else 1
    if flip:
        z0, z1 = MIDDLE - z0, MIDDLE - z1
    u = r.frame @ (0, d, 0)
    v = r.frame @ (0, s * k * s * d, -s * d) if not flip else r.frame @ (0, k * d, d)
    base = r.world((x, 0, z0 + s * height))
    p = [(x, 0, z0), (x, 0, z0 + s * height), (x, length, z1 + s * height), (x, length, z1)]
    r.emit("poly", r.picture("balusters"), BOTH | CLEAR, 2, u, -u @ base, v, -v @ base, 4, [r.world(q) for q in p])
    none = {"wall": None, "floor": None, "ceiling": None}
    q = [(x + e, y, z) for e in (-0.06, 0.06) for _, y, z in p]
    r.hull(q, none, collision="glass bodies")


def balusters(r, a, b, z, height=2.3, flip=False):
    """A railing cut out of one sheet along a level edge, for somebody who is three times as
    tall. What one runs into is a thin wall that lets sight and signs through."""
    lo, hi = flipped(z, z + height, flip)
    top = flipped(z + height, z + height + 0.2, flip)
    none = {"wall": None, "floor": None, "ceiling": None}
    with r.run((*a, 0), (*b, 0)) as (length, _), r.piece(origin=(0, length / 2, lo)):
        d, q = 128 / height, 1 if flip else -1
        r.poly([(0, 0, lo), (0, 0, hi), (0, length, hi), (0, length, lo)], "balusters", BOTH | CLEAR, 2,
               density=d, along=(0, -q, 0) if flip else None, offset=(0, 0))
        r.block((-0.2, 0, top[0]), (0.2, length, top[1]), "wainscot", along=(0, 1, 0), density=32, lux=2)
        r.box((-0.06, 0, lo), (0.06, length, hi), none, collision="glass bodies")


def chalk(r, points, width=0.5, mat="lighthouse_white", name=None):
    """A thick line of chalk along points (x, z) of an upright sheet that looks south."""
    with r.piece(name, origin=(points[0][0], 0, points[0][1])):
        for (x0, z0), (x1, z1) in zip(points, points[1:]):
            n = math.hypot(x1 - x0, z1 - z0)
            u, v = (x1 - x0) / n * width / 2, (z1 - z0) / n * width / 2
            a, b, c, d = (x0 - u + v, z0 - v - u), (x0 - u - v, z0 - v + u), (x1 + u - v, z1 + v + u), (x1 + u + v, z1 + v - u)
            r.poly([(x, 0, z) for x, z in (a, b, c, d)], mat, GLOW, 2, density=32)


def round_window(r, x, y, z, radius, light, depth=4.6, cone=40, glass="window_nothing", name=None, style=0):
    """A cross in front of four south-facing panes casts a shadow in the cold light. A named one
    has a style, too: whatever comes before the window takes its light away."""
    p = [(radius * math.cos(t * math.tau / 12), radius * math.sin(t * math.tau / 12)) for t in range(12)]
    with r.at((x, y, z)):
        r.section(p, -0.1, depth, "wainscot", density=32, lux=1)
        r.poly([(1.02 * a, depth - 0.05, 1.02 * b) for a, b in p][::-1], glass, GLOW, 2, density=64 / radius, offset=(64, 60))
        with r.piece(origin=(0, 0.2, 0)):
            r.beam((-radius, 0.15, 0), (radius, 0.15, 0), 0.24, mat="wainscot")
            r.beam((0, 0.15, -radius), (0, 0.15, radius), 0.24, mat="wainscot")
        r.lamp((0, depth - 0.5, 0.3), [light * c for c in (0.42, 0.72, 1.5)], 65, spot=((-0.12, -1, -0.5), 0.7 * cone, cone), size=0.12,
               name=name, style=style)


def sheet(r, at, facing, width, height, mat, density=32, flags=0, lux=2, proud=0.02):
    """A piece of wall covering on a wall, its foot in the middle at `at`."""
    w = width / 2
    with r.at(at, facing + 90):
        r.poly([(-w, -proud, 0), (-w, -proud, height), (w, -proud, height), (w, -proud, 0)], mat, flags, lux, density=density)


PAPER = {"rose": ("paper_rose", BIG), "tile": ("tile_kitchen", 40), "stripe": ("paper_stripe", 32), "blue": ("boards_painted", 32)}


def turning(r, room, number, at, yaw, own, after, before):
    """One of the four doors that turn, and the lobby behind it. y goes out of the room. The
    band round the frame wears the paper of the room that lies behind: `after` is the next
    room of the evening, `before` the last one. All lobbies are the same body: whoever
    stands in one with both leaves shut can be moved into another, turned half round."""
    with r.at(at, yaw):
        with r.zone("Lobby_" + room, (0, 4, 3)):
            r.box((-2, 1, 0), (2, 7, 6), {"wall": "wainscot", "floor": "carpet", "ceiling": "ceiling_plaster"}, density=32, lux=2)
            r.box((-1.3, 6.9, 0), (1.3, 7.3, 5), "wainscot", density=32, lux=1)
        r.doorway((0, 0.5, 0), 2.6, 5, 1, "Gate_" + room, door=number, frame=False, mat="wainscot")
        for y, name in ((0.76, "Leaf_" + room), (7.04, "Far_" + room)):
            with r.piece(name, (-1.3, y + 0.1, 0), moves=True):
                r.block((-1.3, y, 0), (1.3, y + 0.2, 5), "wainscot", density=32)
                panel(r, (0, y, 0), -90, 2.6, 5, "door_leaf", lux=1, proud=0.07)
                panel(r, (0, y + 0.2, 0), 90, 2.6, 5, "door_leaf", lux=1, proud=0.07)
        for paper in (own, after, before):
            mat, density = PAPER[paper]
            with r.piece(f"Lobby_{room}_{paper}", (0, 4, 3), hidden=paper != after):
                sheet(r, (-2, 4, 0), 0, 6, 6, mat, density)
                sheet(r, (2, 4, 0), 180, 6, 6, mat, density)
        for paper in (after, before):
            mat, density = PAPER[paper]
            with r.piece(f"Band_{room}_{paper}", (0, 0, 3), hidden=paper != after):
                for x in (-2.35, 2.35):
                    sheet(r, (x, 0, 0), -90, 1.5, 7, mat, density, proud=0.03)
                sheet(r, (0, 0, 5.3), -90, 3.2, 1.7, mat, density, proud=0.03)
        with r.piece(origin=(0, 0, 3)):
            for a, b in (((-1.3, 0), (-1.3, 5.3)), ((1.3, 0), (1.3, 5.3)), ((-1.6, 5.15), (1.6, 5.15))):
                r.beam((a[0], -0.05, a[1]), (b[0], -0.05, b[1]), 0.22, 0.32, "wainscot", density=32, lux=1)
            for a, b in (((-3.15, 0), (-3.15, 7.1)), ((3.15, 0), (3.15, 7.1)), ((-3.25, 7.05), (3.25, 7.05))):
                r.beam((a[0], -0.03, a[1]), (b[0], -0.03, b[1]), 0.12, 0.2, "gold_leaf", density=32, lux=1)
        shade(r, (0, 4, 6), 1.1, LAMP, 8)
        shade(r, (0, -1.6, 8.0), 0.6, [2 * c for c in LAMP], 9)
        r.thing("way", (0, 0, 0), 0, name="Turn_" + room)
        r.nav((0, 4, 0))


def shade(r, at, length, colour, radius, name=None, wide=0.55):
    """A lamp that hangs on a cord, under a shade like a skirt."""
    x, y, z = at
    z1, z0 = z - length, z - length - wide * 1.1
    top, foot = ring((x, y), wide * 0.45, 6), ring((x, y), wide, 6)
    if name:
        # The game puts it out: a second shade that does not shine.
        for state, flags in (("lit", GLOW), ("out", 0)):
            with r.piece(f"{name}_{state}", (x, y, z0), hidden=state == "out"):
                for i in range(6):
                    j = (i + 1) % 6
                    r.poly([(*foot[j], z0), (*top[j], z1), (*top[i], z1), (*foot[i], z0)][::-1], "ceiling_plaster", flags | BOTH, 1)
                r.prism(ring((x, y), 0.16, 5), z0 + 0.05, z1, "window_warm" if flags else "wood_dark", flags=flags, collision="glass")
        r.block((x - 0.03, y - 0.03, z - length), (x + 0.03, y + 0.03, z), "wood_dark")
        r.lamp((x, y, z0 - 0.12), colour, radius, name=name, style="own")
        return
    with r.piece(origin=(x, y, z - length)):
        r.block((x - 0.03, y - 0.03, z - length), (x + 0.03, y + 0.03, z), "wood_dark")
        for i in range(6):
            j = (i + 1) % 6
            r.poly([(*foot[j], z0), (*top[j], z1), (*top[i], z1), (*foot[i], z0)][::-1], "ceiling_plaster", GLOW | BOTH, 1)
        r.prism(ring((x, y), 0.16, 5), z0 + 0.05, z1, "window_warm", flags=GLOW, collision="glass")
    r.lamp((x, y, z0 - 0.12), colour, radius, name=name, style="own" if name else 0)


STROKES = {"light": "UR", "push": "RU", "open": "URD", "fire": "URU", "wake": "DRU", "rise": "RUL", "after": "RDLU", "hello": "U"}


def big_sign(r, sign, at, facing, size, width=None, mat="lighthouse_white"):
    """A sign in chalk as large as a wall, its middle at `at`: read from across a room."""
    step = {"U": (0, 1), "D": (0, -1), "L": (-1, 0), "R": (1, 0)}
    p = [(0.0, 0.0)]
    for i, s in enumerate(STROKES[sign]):
        k = 0.62 if sign == "after" and i == 3 else 1
        p.append((p[-1][0] + k * step[s][0], p[-1][1] + k * step[s][1]))
    xs, zs = [q[0] for q in p], [q[1] for q in p]
    k = size / max(max(xs) - min(xs), max(zs) - min(zs), 1)
    p = [((x - (max(xs) + min(xs)) / 2) * k, (z - (max(zs) + min(zs)) / 2) * k) for x, z in p]
    width = width or size * 0.17
    with r.at(at, facing + 90):
        chalk(r, p, width, mat)
        with r.at((p[0][0], -0.01, p[0][1])):
            r.poly([(1.15 * width * math.cos(-t * math.tau / 6), 0, 1.15 * width * math.sin(-t * math.tau / 6)) for t in range(6)][::-1], mat, GLOW, 1)


def giant_table(r, at, lx, ly, height, leg=0.55, thick=0.35, mat="wood_dark", yaw=0, legs=((-1, -1), (-1, 1), (1, -1), (1, 1))):
    """A table one walks under."""
    with r.at(at, yaw), r.piece(origin=(0, 0, height)):
        r.block((-lx / 2, -ly / 2, height - thick), (lx / 2, ly / 2, height), mat, density=32, lux=2, along=(0, 1, 0))
        for sx, sy in legs:
            x, y = sx * (lx / 2 - leg), sy * (ly / 2 - leg)
            r.block((x - leg / 2, y - leg / 2, 0), (x + leg / 2, y + leg / 2, height - thick), mat, density=32, lux=2)


def giant_chair(r, at, yaw, seat=1.45, width=2.0, back=5.2, mat="wood_dark"):
    """A chair, its seat as high as one can just climb. It looks along yaw."""
    w = width / 2
    with r.at(at, yaw), r.piece(origin=(0, 0, seat)):
        r.block((-w, -w, seat - 0.25), (w, w, seat), mat, density=32, lux=2)
        for x in (-w, w - 0.28):
            for y in (-w, w - 0.28):
                top = back if x < 0 else seat - 0.25
                r.block((x, y, 0), (x + 0.28, y + 0.28, top), mat, density=32, lux=2)
        for z in (2.7, 4.3):
            r.block((-w + 0.05, -w + 0.28, z), (-w + 0.2, w - 0.28, z + 0.75), mat, density=32, lux=2)


def chalk_picture(r, number, at, facing, width=2):
    """A drawing on the rock where the wall covering has come off, at the height of a knee."""
    x, y, z = at
    panel(r, (x, y, z + 0.15), facing, width, width, f"chalk_{number:02d}", lux=0.5, proud=0.03)
    r.thing("picture", (x, y, z + 0.15 + width / 2), facing, number - 1, name=f"Drawing{number}")


# ---- Outside ----

WALL = [(-17, -1), (-16, 24), (18.5, 23), (16.5, -1)]
ROOF = [(-21, 22.6), (-2.5, 40), (0.5, 39.6), (23, 24.2)]
CHIMNEY = [(9.5, 30), (9, 43), (13, 43.4), (13.6, 30)]


def valley(r):
    """The ground of a valley under the mountain, and the drawing that stands at its end."""
    rock = {"wall": "rock_rough", "ceiling": "rock_rough", "floor": "grass_night"}
    kw = dict(mat=rock, density=32, lux=2)
    with r.zone("Valley", (0, -20, 8)):
        # At the foot the rock stands level with the wall of the house: no corner beside it.
        r.hull([(-38, 0.3, 0), (40, 0.3, 0), (-42, 0.3, 18), (43, 0.3, 18), (33, -30, 0), (-31, -34, 0), (-44, 2.5, 26), (45, 2.5, 30),
                (-28, 2.5, 60), (30, 2.5, 62), (-34, -30, 26), (32, -34, 30), (-14, -36, 46), (12, -32, 48)], **kw)
        r.hull([(-28, -20, 0), (30, -20, 0), (18, -60, 0), (-17, -62, 0), (-34, -20, 24), (34, -20, 26),
                (-20, -60, 14), (20, -58, 12), (-9, -60, 30), (10, -20, 44), (-10, -20, 44), (8, -62, 27)], **kw)
        # The slope up to the ledge begins at the end of the level ground, without an edge.
        r.hull([(-13, -52, 0), (15, -52, 0), (-14, -60.6, 0), (15, -60.6, 0), (9, -78, 3), (-9, -78, 3), (-17, -52, 14), (17, -52, 14),
                (-6, -78, 11), (6, -78, 12), (0, -52, 26)], **kw)
    front(r)
    garden(r)
    # A cold light from high on the left, where the sun of the drawing stands.
    r.lamp((-25, -17, 34), [125 * c for c in NIGHT], 85, size=2)
    r.lamp((22, -24, 30), [45 * c for c in NIGHT], 65, size=2)
    r.lamp((2, -50, 13), [7 * c for c in NIGHT], 30, size=1)
    r.lamp((-1.5, -76.5, 5.8), [1.6 * c for c in LAMP], 9)
    r.lamp((-4, -66, 9), [2 * c for c in NIGHT], 16)


def garden(r):
    """What she drew round it: a way in bends, a fence, flowers, the sun in the corner."""
    way = [(1.6 * math.cos(t * 0.9) - 1.6 + 7.5 * math.sin(t * 0.72) * min(1, t / 3), -0.3 - 5.2 * t) for t in range(13)]
    with r.piece(origin=(0, -30, 0)):
        for i, ((x0, y0), (x1, y1)) in enumerate(zip(way, way[1:])):
            a, b = 1.9 + 0.1 * i, 2.0 + 0.1 * i
            a, b = 2.4 - 0.07 * i, 2.4 - 0.07 * (i + 1)
            r.poly([(x1 - b, y1, 0.03), (x0 - a, y0, 0.03), (x0 + a, y0, 0.03), (x1 + b, y1, 0.03)],
                   "sand_marble", density=32, lux=2)
    for side in (-1, 1):
        with r.piece(origin=(side * 14, -22, 1)):
            for i in range(9):
                x, y = side * (6.5 + 2.3 * i), -22.5 + 1.1 * i
                h = 2.5 + 0.7 * r.rng.random()
                t = 0.5 * (r.rng.random() - 0.5)
                r.poly([(x - 0.4, y, 0), (x - 0.4 + t, y, h - 0.6), (x + t, y, h), (x + 0.4 + t, y, h - 0.6), (x + 0.4, y, 0)],
                       "lighthouse_white", BOTH, 2, density=32)
            a, b = (side * 5.8, -22.9), (side * 25.5, -13.4)
            for z in (0.9, 1.9):
                r.poly([(*a, z - 0.16), (*a, z + 0.16), (*b, z + 0.3), (*b, z - 0.1)], "lighthouse_white", BOTH, 2, density=32)
        # Drawn, but a fence: one goes round it, or over it.
        with r.run((*a, 0), (*b, 0)) as (length, _), r.piece(origin=(0, length / 2, 1)):
            r.block((-0.07, 0, 0), (0.07, length, 2.3), {"wall": None, "floor": None, "ceiling": None}, collision="glass bodies")
    for x, y, h, mat in ((-7, -14, 2.6, "curtain"), (-10.5, -11, 3.3, "gold_leaf"), (-13.5, -15, 2.2, "curtain"),
                         (8, -12, 3, "gold_leaf"), (11.5, -9, 2.4, "curtain"), (15, -13, 3.4, "curtain")):
        with r.piece(origin=(x, y, h / 2)):
            r.poly([(x - 0.09, y, 0), (x - 0.02, y, h), (x + 0.12, y, h), (x + 0.09, y, 0)], "moss_violet", BOTH, 2)
            for i in range(5):
                a = i * math.tau / 5 + 0.3
                r.poly([(x + q * math.cos(a + e), y - 0.05, h + q * math.sin(a + e)) for q, e in ((0.2, 0), (0.75, 0.5), (0.95, 0), (0.75, -0.5))][::1],
                       mat, BOTH, 1)
    # The sun, in the corner, on the rock behind the house.
    with r.at((-30, 2.4, 34)):
        circle = [(4.2 * math.cos(a), 4.0 * math.sin(a)) for a in [i * math.tau / 13 + 0.1 for i in range(14)]]
        chalk(r, circle, 0.7, "gold_leaf")
        for i in range(9):
            a = i * math.tau / 9 + 0.2
            q = 5.4 + 0.4 * (i % 3)
            chalk(r, [(q * math.cos(a), q * math.sin(a)), ((q + 3) * math.cos(a), (q + 2.8) * math.sin(a))], 0.7, "gold_leaf")
        chalk(r, [(-0.9, 0.6), (0, 1.5), (1.1, 0.7), (0.2, -0.3), (-0.9, 0.6)], 0.5)
    for x, z in ((-17, 47), (-9, 51), (24, 45)):
        with r.at((x, 2.4, z)):
            chalk(r, [(-2.4, 1.5), (0, 0), (2.7, 1.8)], 0.5)


def front(r):
    """The house as it was drawn: a wall, a roof, a chimney, a door, two windows, smoke."""
    wall = dict(op="add", density=24, lux=2)
    r.section(WALL, 0, 2.6, "ceiling_plaster", **wall)
    r.section(CHIMNEY, 0.4, 2.6, "brick_old_2", **wall)
    r.section(ROOF, -1.6, 2.6, "curtain", **wall)
    with r.at((0, -0.12, 0)):
        chalk(r, [(-17, 0), (-16, 23)])
        chalk(r, [(18.2, 23), (16.5, 0)])
    with r.at((0, -1.75, 0)):
        chalk(r, [ROOF[0], ROOF[1], ROOF[2], ROOF[3], ROOF[0]], 0.6)
    with r.at((0, 0.25, 0)):
        chalk(r, [(9.4, 34), CHIMNEY[1], CHIMNEY[2], (13.5, 32)])
    # Smoke that stands still: a line that winds up into itself.
    curl = []
    for i in range(30):
        t = i / 29
        a = -1.2 + t * 4.4 * math.pi
        q = 0.9 + 3.6 * t
        curl.append((12.5 + 5 * t + q * math.cos(a), 45.5 + 6 * t + 0.8 * q * math.sin(a)))
    with r.at((0, 0.35, 0)):
        chalk(r, [(11, 43.8), *curl], 0.38, name="Smoke")
    r.lamp((2.2, -3.4, 9), (5.5, 2.2, 1.1), 15)
    with r.piece("Red", (-2.2, 0.4, 0), moves=True):
        r.block((-2.2, 0.35, 0), (2.2, 0.7, 8), {"wall": "wainscot"}, density=32, lux=2)
        r.poly([(-2.2, 0.27, 0), (-2.2, 0.27, 8), (2.2, 0.27, 8), (2.2, 0.27, 0)], "door_red", 0, 1,
               density=(128 / 4.4, 16), offset=(64, 128))
    # One window for the place in the west and one for that in the east. r_house.c lights them.
    for place, x, z, w, h, colour, style in (("sea", -9.6, 12.6, 6.6, 7.4, WATER_LIGHT, 43), ("wood", 9.8, 13.6, 6.2, 6.8, WINDOW, 44)):
        for lit in (False, True):
            with r.piece(f"FrontWin_{place}_{'on' if lit else 'off'}", (x, 0, z + h / 2), hidden=lit):
                with r.at((x, 0, z)):
                    r.poly([(-w / 2, -0.06, 0), (-w / 2, -0.06, h), (w / 2, -0.06, h), (w / 2, -0.06, 0)],
                           {"sea": "window_sea", "wood": "window_warm"}[place] if lit else "window_dark", GLOW if lit else 0, 1,
                           density=(128 / w, 128 / h), offset=(64, 128))
        # The sash stands out a little, so that there is room for something between it and the glass.
        with r.piece(origin=(x, -0.6, z + h / 2)):
            r.block((x - 0.16, -0.72, z), (x + 0.16, -0.5, z + h), "wood_dark", density=32, lux=2)
            r.block((x - w / 2, -0.72, z + h / 2 - 0.16), (x + w / 2, -0.5, z + h / 2 + 0.16), "wood_dark", density=32, lux=2)
        with r.at((0, -0.1, 0)):
            a, b = x - w / 2, x + w / 2
            chalk(r, [(a - 0.2, z - 0.1), (a + 0.1, z + h + 0.3), (b + 0.2, z + h), (b, z - 0.3), (a - 0.2, z - 0.1)], 0.45)
        r.lamp((x, -1.5, z + 3), [60 * c for c in colour], 50, spot=((0, -1, -1.1), 18, 40), size=0.6, name="Front_" + place, style=style)
        r.lamp((x, -3.4, z + h / 2), [2 * c for c in colour], 12, name="Front_" + place, style=style)


# ---- The hall ----

def hall_shell(r):
    """The room itself, its galleries and stairs, everything twice: once for each half."""
    with r.zone("Hall", (0, 32, 8)):
        r.box((-15, 14, FLOOR), (15, 58, CEILING), {"floor": "boards", "ceiling": "boards", "wall": "paper_rose"},
              density=BIG, lux=3)
    for flip in (False, True):
        g0, g1 = flipped(-0.5, 0, flip)
        s = dict(density=32, lux=2)
        deck = {"wall": "wainscot"}
        r.block((-15, 19, g0), (-11.5, 58, g1), {**deck, "floor": "boards", "ceiling": "boards"}, along=(0, 1, 0), **s)
        r.block((11.5, 19, g0), (15, 58, g1), {**deck, "floor": "boards", "ceiling": "boards"}, along=(0, 1, 0), **s)
        r.block((-11.5, 54.5, g0), (11.5, 58, g1), {**deck, "floor": "boards", "ceiling": "boards"}, **s)
        w = 4.5 if flip else 15
        r.block((-w, 14, g0), (w, 19, g1), {**deck, "floor": "boards", "ceiling": "boards"}, **s)
        balusters(r, (-11.5, 19), (-11.5, 54.5), 0, flip=flip)
        balusters(r, (11.5, 19), (11.5, 54.5), 0, flip=flip)
        balusters(r, (-11.5, 54.5), (11.5, 54.5), 0, flip=flip)
        if not flip:
            for s in (-1, 1):
                balusters(r, (s * 3.4, 19), (s * 11.5, 19), 0)
        big_steps(r, (0, 28.6, FLOOR), (0, 19, 0), 6, 16, flip=flip)
        # The stairs that lead to nothing.
        sign = -1 if flip else 1
        big_steps(r, (-13 * sign, 43, FLOOR), (-2 * sign, 43, 3), 5, 22, flip=flip)
        lo, hi = flipped(2.1, 3, flip)
        r.block((-2.02, 40.15, lo), (2.02, 45.85, hi), {"floor": "carpet", "ceiling": "carpet", "wall": "wainscot"}, density=32, lux=2)
    # A board across the end, as high as a knee, for the sign that has been drawn on it.
    r.block((1.86, 41.2, 3), (2.02, 44.8, 3.95), "wainscot", density=40, lux=1)
    r.thing("sign", (1.86, 43, 3.52), 180, 10, 62, 3, name="Bracket")


def runner(r):
    """A strip of carpet on the floor of the hall: from the flight to the four doors that matter
    and to the foot of the stairs, and the same strip on the ceiling."""
    for flip in (False, True):
        for x0, y0, x1, y1 in ((-2, 29, 2, 36), (-13.6, 30.2, -2, 33.8), (-13.6, 33.8, -10.4, 41)):
            z = FLOOR + 0.03
            if flip:
                x0, x1 = -x1, -x0
                p = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
                z = MIDDLE - z
            else:
                p = [(x0, y0), (x0, y1), (x1, y1), (x1, y0)]
            r.poly([(x, y, z) for x, y in p], "carpet", 0, 2, density=32)


def hall_doors(r):
    """A hundred of them, in four rows, the upper two on their heads. Those that are more
    than a picture are left out here and built where they lead."""
    real = {("w", 0, 42.3), ("w", 0, 52), ("e", 0, 26), ("e", 0, 44.5), ("e", 0, 56), ("w", FLOOR, 32),
            ("n", 0, -6), ("n", FLOOR, 9), ("n", CEILING, 0)}
    n = 0
    for flip in (False, True):
        for z in (FLOOR, 0):
            at = MIDDLE - z if flip else z
            for x, face, wall in ((-15, 0, "w"), (15, 180, "e")):
                with r.piece(origin=(x, 36, at)):
                    for i in range(11):
                        y = 21.2 + i * 3.45
                        w, h = 2.1 + 0.5 * r.rng.random(), 4.4 + 1.6 * r.rng.random()
                        if any(s == wall and q == at and abs(y - v) < (4.6 if (s, q) == ("w", FLOOR) else 2.8) for s, q, v in real):
                            continue
                        blind_door(r, (x, y, at), face, w, h, flip)
                        n += 1
            with r.piece(origin=(0, 58, at)):
                for x in (-12.6, -9.3, -6, 6, 9.3, 12.6):
                    if any(s == "n" and q == at and abs(x - v) < 2.6 for s, q, v in real):
                        continue
                    blind_door(r, (x, 58, at), -90, 2.4, 5.4, flip)
                    n += 1
    print("doors in the hall", n, "+", len(real) + 1)


def clock(r):
    """A clock with one mark, at eight: the hour at which one goes to bed. The hand goes a
    third nearer with each room of the evening."""
    with r.at((0, 57.7, 7)):
        with r.piece(origin=(0, 0, 0)):
            r.section([tuple(p) for p in ring((0, 0), 4.4, 14)], -0.1, 0.3, "gold_leaf", lux=2, density=32, detail=True)
            r.section([tuple(p) for p in ring((0, 0), 3.9, 14)], -0.7, 0.3, "ceiling_plaster", lux=2, density=32, detail=True)
            a = math.radians(210)
            c, s = math.cos(a), math.sin(a)
            r.beam((2.5 * c, -0.85, 2.5 * s), (3.7 * c, -0.85, 3.7 * s), 0.12, 0.8, "curtain")
        with r.piece("ClockHand", (0, 0, 0), moves=True):
            a = math.radians(-60)
            c, s = math.cos(a), math.sin(a)
            r.beam((-0.7 * c, -1.15, -0.7 * s), (3.0 * c, -1.15, 3.0 * s), 0.1, 0.42, "wood_dark")
            r.section([tuple(p) for p in ring((0, 0), 0.45, 8)], -1.4, -0.6, "gold_leaf", detail=True)
    r.lamp((0, 53, 8), [3 * c for c in LAMP], 17)


def hall_light(r):
    """The two windows of the front from inside, each in its colour: their light falls aslant through the whole hall,
    on the stairs, the clock and the far wall. Below small lamps where a door is meant, above,
    where all is upside down, the blue of a night that nobody has told an end of."""
    for x, z in ((-9.6, 12.6), (9.8, 13.6)):
        r.box((x - 3.2, 10.6, z), (x + 3.2, 14.1, z + 7), "wainscot", density=32, lux=2)
        for lit in (True, False):
            with r.piece(f"HallWin{int(x > 0)}_{'on' if lit else 'off'}", (x, 10.7, z + 3), hidden=not lit):
                with r.at((x, 10.6, z), 180):
                    r.poly([(-3.2, -0.03, 0), (-3.2, -0.03, 7), (3.2, -0.03, 7), (3.2, -0.03, 0)], ("window_warm" if x > 0 else "window_sea") if lit else "cloth_indigo",
                           GLOW if lit else 0, 2, density=(20, 128 / 7) if lit else 24, offset=(64, 128))
        with r.piece(origin=(x, 13.9, z + 4)):
            r.block((x - 0.17, 13.7, z), (x + 0.17, 14, z + 7), "wainscot", density=32, lux=2)
            r.block((x - 3.2, 13.7, z + 3.3), (x + 3.2, 14, z + 3.65), "wainscot", density=32, lux=2)
        r.lamp((x, 11.2, z + 4.4), [150 * c for c in (WINDOW if x > 0 else (0.62, 1.3, 1.22))], 95, spot=((-0.1 if x > 0 else 0.1, 1, -0.4), 18, 34), size=0.2,
               name="HallWindows", style=40)
    r.lamp((-9, 26, 18), [10 * c for c in DEEP], 17)
    r.lamp((9, 36, 17.5), [10 * c for c in DEEP], 19)
    r.lamp((-8, 50, 18), [10 * c for c in DEEP], 19)
    r.lamp((9, 24, -4.5), [1.4 * c for c in LAMP], 11)
    r.lamp((9.6, 50, -4.8), [1.8 * c for c in LAMP], 12)
    r.lamp((-9, 46, 5), [1.5 * c for c in LAMP], 13)
    r.lamp((0, 17, 3.5), LAMP, 9)


def porch(r):
    """Low and dark, between the largest door and the largest room."""
    with r.zone("Porch", (0, 8, 1)):
        r.box((-4, 4, 0), (4, 12, 5), {"wall": "wainscot", "floor": "boards", "ceiling": "ceiling_plaster"}, density=32, lux=2)
    r.doorway((0, 2, 0), 4.4, 8, 4, "Red", door=1, frame=False, mat="wainscot")
    r.doorway((0, 13, 0), 3.4, 4.4, 2, "Inner", door=2, frame=False, mat="wainscot")
    r.lamp((-2.6, 8, 3.4), LAMP, 6)
    r.lamp((1.6, 10, 2.5), (.36, .68, 1.73), 6)
    for y in (6.5, 8, 9.5):
        r.thing("figure", (3.9, y, 3.7), 180, 0, 0, 260, name="coat_hook")
    r.thing("figure", (0, 5.6, 0), 0, 0, 0, 170, name="rag_rug")
    r.thing("bell", (-3.6, 10.6, 2.2), 0, 4, name="HouseBell", target="MotherStops")


def kitchen(r):
    """Supper. A stove like a boiler with a pot like a cistern on it, a table laid for one."""
    z = -14
    with r.zone("Kitchen"):
        r.box((-54, 14, z), (-24, 40, -3), {"wall": "tile_kitchen", "floor": "slate_floor", "ceiling": "ceiling_plaster"}, density=40, lux=1.6)
    turning(r, "kitchen", 11, (-24, 20, z), -90, "tile", "stripe", "rose")
    with r.at((-49.5, 28, z)):
        with r.piece("Stove", (0, 0, 3)):
            r.block((-4.5, -5.5, 1.1), (3, 5.5, 5.4), "iron_plate", density=32, lux=2)
            r.block((-4.5, -6, 5.4), (3.6, 6, 5.9), "iron_rust", density=32, lux=2)
            for x in (-3.9, 2.4):
                for y in (-4.9, 4.9):
                    r.block((x - 0.35, y - 0.35, 0), (x + 0.35, y + 0.35, 1.1), "iron_rust")
            r.prism(ring((-3, -4.2), 0.75, 8), 5.9, 11, "iron_rust", density=32, lux=2)
            r.block((3, -4.6, 1.5), (3.2, -1.8, 2.9), "iron_rust")
            for y in (-1.3, 3.9):
                r.block((3, y - 0.15, 1.7), (3.35, y + 0.15, 4.6), "iron_rust")
            for i in range(4):
                r.block((3.12, -1 + i * 1.25, 2), (3.24, -0.86 + i * 1.25, 4.4), "iron_rust")
        panel(r, (3, 1.3, 1.9), 0, 4.8, 2.6, "soot", 0, proud=0.02)
        with r.piece("StoveGlow", (3.1, 1.3, 3)):
            with r.at((3, 1.3, 1.9), 90):
                r.poly([(-2.4, -0.05, 0), (-2.4, -0.05, 2.6), (2.4, -0.05, 2.6), (2.4, -0.05, 0)], "lava_crust", GLOW, 1)
        with r.piece("Pot", (-0.6, 1.2, 6)):
            r.prism(ring((-0.6, 1.2), 3.0, 12), 5.9, 9.0, "iron_plate", density=32, lux=2)
            r.prism(ring((-0.6, 1.2), 3.25, 12), 8.6, 9.05, "iron_rust", density=32, lux=2)
            r.poly([(-0.6 + 2.7 * math.cos(-t * math.tau / 10), 1.2 + 2.7 * math.sin(-t * math.tau / 10), 9.08) for t in range(10)],
                   "ceiling_plaster", 0, 2, density=32)
        r.lamp((6.3, 1.3, 2.6), [4 * c for c in EMBER], 17, name="StoveFire", style="own", size=0.9)
        r.thing("sound", (3.5, 1.3, 1), 0, 3, 160, 16)
        r.thing("sound", (3.5, 4, 1), 0, 7, 120, 14)
        r.thing("crystal", (-1, 0, 0), 0, 1)
    giant_table(r, (-37, 30, z), 9, 5.4, 2.75)
    giant_chair(r, (-37, 25.6, z), 90)
    r.thing("figure", (-37, 28.6, z + 2.75), 0, 0, 0, 350, name="bowl")
    r.thing("figure", (-39.6, 29.4, z + 2.75), 40, 0, 0, 350, name="cup")
    r.thing("crystal", (-34.5, 31.6, z + 2.75))
    r.lamp((-37, 29.6, z + 5.6), [1.6 * c for c in LAMP], 10)
    shade(r, (-37, 30, -3), 4.6, [0.6 * c for c in LAMP], 7)
    # The sink, and a window behind which there is nothing: nobody had told what one sees.
    r.block((-44, 14, z), (-29, 16.6, z + 2.8), "wood_dark", density=32, lux=2)
    r.block((-40, 14.6, z + 2.8), (-33, 16.4, z + 3.5), "lighthouse_white", density=32, lux=2)
    panel(r, (-36.5, 14, z + 4.4), 90, 6, 4.6, "window_nothing", GLOW)
    for a, b in (((-39.6, 4.3), (-33.4, 4.3)), ((-39.6, 9.1), (-33.4, 9.1)), ((-39.6, 4.3), (-39.6, 9.1)), ((-33.4, 4.3), (-33.4, 9.1)), ((-36.5, 4.3), (-36.5, 9.1))):
        r.beam((a[0], 14.1, z + a[1]), (b[0], 14.1, z + b[1]), 0.2, 0.3, "boards_painted", density=32)
    r.lamp((-36.5, 14.8, z + 7), [36 * c for c in PALE], 34, spot=((0.1, 1, -0.45), 22, 46), size=0.5)
    # Shelves for plates and, over the counter, the hatch of the dumb waiter.
    with r.piece(origin=(-46, 39, z + 4)):
        for h, front in ((0.1, 37), (1.4, 37), (2.8, 37.8), (4.2, 38.6), (5.8, 38.6)):
            r.block((-51, front, z + h), (-39, 40, z + h + 0.2), "wood_dark", density=32, lux=2)
        for x in (-51, -45.1, -39.2):
            r.block((x, 38.6, z), (x + 0.2, 40, z + 6.4), "wood_dark", density=32, lux=2)
        for x, h in ((-49.5, 1.6), (-47, 1.6), (-43, 1.6), (-49, 3.0), (-46.8, 3.0), (-42.5, 3.0), (-41, 4.4), (-48, 4.4)):
            r.section([tuple(p + [x, z + h + 0.75]) for p in ring((0, 0), 0.75, 8)], 39.5, 39.62, "lighthouse_white", lux=1, detail=True)
    r.thing("crystal", (-44, 39.2, z + 4.4))
    r.block((-35, 37.2, z), (-25.5, 40, z + 2.8), "wood_dark", density=32, lux=2)
    r.block((-37.2, 37.6, z), (-35, 40, z + 1.4), "boards_painted", density=32)
    with r.zone("DumbWaiter", (-28, 42.3, -6)):
        r.box((-29.2, 41, z + 2.4), (-26.8, 43.6, 3.2), "wood_dark", density=32, lux=2)
    r.doorway((-28, 40.5, z + 2.8), 2.4, 2.8, 1, "Hatch", frame=False, mat="wood_dark")
    with r.piece("Waiter", (-28, 42.3, z + 2.8), moves=True):
        r.block((-29.1, 41.1, z + 2.55), (-26.9, 43.5, z + 2.8), "boards_painted")
    r.thing("lift", (-28, 42.3, z + 2.8), 0, 0, 1120, 0, 0, 0, 220, name="Waiter")
    r.lamp((-28, 41.5, z + 5), [0.6 * c for c in LAMP], 5)
    with r.zone("Pantry"):
        r.box((-25.8, 41, 0), (-16, 43.6, 3.2), {"wall": "wainscot"}, density=32, lux=2)
    with r.at((-26.3, 42.3, 0), 90):
        r.doorway((0, 0, 0), 2.2, 2.9, 1.02, "WaiterTop", frame=False)
    with r.at((-15.5, 42.3, 0), 90):
        r.doorway((0, 0, 0), 2.2, 2.9, 1.02, "PantryDoor", door=12, frame=False)
    bolt(r, "PantryBolt", (-15.5, 42.3, 0), 90, 2.2, 2.9, 12, 90)
    r.lamp((-20, 42.3, 2.5), LAMP, 6)
    r.thing("crystal", (-24.5, 43, 0))
    for x, y in ((-44, 20), (-32, 21), (-31, 33), (-43, 35), (-38, 18), (-28, 27)):
        r.thing("beast", (x, y, z), 180, 2, 1, 0, 100, 1, name="Porridge")
    r.thing("room", (-40, 22, z), 0, 8)
    r.thing("goal", (-44, 29, z), 0, 2, name="Supper", target="KitchenDone")


def bolt(r, name, at, yaw, width, height, number, inside):
    """A door of boards with a bolt on one side: it can only be opened from there."""
    with r.at(at, yaw):
        with r.piece(name, (-width / 2, 0.15, 0), moves=True):
            r.block((-width / 2, 0.06, 0), (width / 2, 0.24, height), "wainscot", density=32)
            panel(r, (0, 0.06, 0), -90, width, height, "door_leaf", lux=1, proud=0.01)
            y0, y1 = (0.24, 0.36) if inside == 90 else (-0.06, 0.06)
            r.block((-width / 2 + 0.1, y0, 1.2), (width / 2 - 0.3, y1, 1.42), "iron_rust")
        r.thing("door", (0, 0.5, 0), inside, number, 3, 2, 0, 0, 0, name=name)


def dining(r):
    """The guests. A table like a roof, its cloth down to the height of a knee, and under it,
    where children play, a table of the right size with twelve who are very polite."""
    z = -14
    with r.zone("Dining"):
        r.box((24, 16, z), (58, 42, -3), {"wall": "paper_stripe", "floor": "boards", "ceiling": "ceiling_plaster"}, density=32, lux=2)
    turning(r, "dining", 13, (24, 22, z), 90, "stripe", "blue", "tile")
    x0, x1, y0, y1, h = 30, 54, 26, 35, z + 3.4
    giant_table(r, (42, 30.5, z), 24, 9, 3.4, leg=0.8, legs=((-1, -1), (-1, 1), (1, -1), (1, 1), (0, -1), (0, 1)))
    with r.piece(origin=(42, 30.5, h)):
        r.poly([(x0 - 0.05, y0 - 0.05, h + 0.02), (x0 - 0.05, y1 + 0.05, h + 0.02), (x1 + 0.05, y1 + 0.05, h + 0.02), (x1 + 0.05, y0 - 0.05, h + 0.02)], "ceiling_plaster", 0, 2, density=32)
        # Each breadth of the cloth hangs in a curve that ends higher in the middle.
        for y, s in ((y0 - 0.06, -1), (y1 + 0.06, 1)):
            for i in range(6):
                a, m, b = x0 + 4 * i, x0 + 4 * i + 2, x0 + 4 * i + 4
                for p, q, low, high in ((a, m, 0.7, 1.4), (m, b, 1.4, 0.7)):
                    r.poly([(p, y, h), (q, y, h), (q, y, z + high), (p, y, z + low)][::s], "ceiling_plaster", BOTH, 2, density=32)
        for x, s in ((x0 - 0.06, 1), (x1 + 0.06, -1)):
            for a, b, low in ((y0, y0 + 3, 0.8), (y0 + 3, y1 - 3, 2.3), (y1 - 3, y1, 0.8)):
                r.poly([(x, a, h), (x, b, h), (x, b, z + low), (x, a, z + low)][::s], "ceiling_plaster", BOTH, 2, density=32)
    # The small table, and who sits at it.
    with r.piece(origin=(42, 30.5, z + 0.8)):
        r.block((35, 29.7, z + 0.72), (49, 31.3, z + 0.82), "boards_painted", density=32, lux=1)
        for x in (35.4, 42, 48.6):
            r.block((x - 0.1, 30.1, z), (x + 0.1, 30.9, z + 0.72), "wood_dark")
    for i in range(5):
        for s in (-1, 1):
            r.thing("figure", (36.6 + 2.7 * i, 30.5 + s * 1.5, z), -90 * s, 0, 0, 100, name="chair")
            r.thing("beast", (36.6 + 2.7 * i, 30.5 + s * 1.5, z), -90 * s, 9, 0, 0, 100, 1, name=f"Guest{2 * i + (s > 0)}")
    r.thing("figure", (50, 30.5, z), 180, 0, 0, 120, name="chair")
    r.thing("beast", (50, 30.5, z), 180, 9, 0, 0, 100, 1, name="Guest10")
    # The twelfth has got up and stands in the corner behind the curtain.
    r.thing("beast", (55.6, 40, z), -120, 9, 0, 0, 100, 1, name="Guest11")
    r.thing("figure", (34, 30.5, z), 0, 0, 0, 100, name="chair")
    r.thing("area", (34, 30.5, z), 0, 60, 60, 80, 1, name="EmptyChair", target="Seated")
    for x, n in ((36.6, "bowl"), (39.3, "cup"), (42.0, "teapot"), (44.7, "cup"), (47.4, "bowl")):
        r.thing("figure", (x, 30.3, z + 0.82), 0, 0, 0, 100, name=n)
    r.thing("scene", (39, 27.4, z), 0, 8, 4, name="Scene8")
    for x in (38, 46):
        r.lamp((x, 30.5, z + 2.5), [1.9 * c for c in LAMP], 9, name="TeaLamps", style=42)
    for x, y, a in ((36, 24.2, 90), (48, 24.5, 90), (50, 36.4, -90)):
        giant_chair(r, (x, y, z), a)
    with r.piece(origin=(48, 24.6, z + 2)):
        for i, (dx, dy) in enumerate(((0, 0.1), (0.1, 0))):
            r.block((47.75 + dx, 24.1 + dy, z + 1.45 + 0.5 * i), (48.9 + dx, 25.35 + dy, z + 1.95 + 0.5 * i), ("curtain", "cloth_indigo")[i], lux=1)
    # Above: what is left of a dinner, three candles, and a way over the dresser to the gallery.
    for i, x in enumerate((37, 42.4, 47.5)):
        with r.piece(origin=(x, 30.5, h + 1)):
            r.prism(ring((x, 30.5), 0.75, 8), h, h + 0.3, "gold_leaf")
            r.prism(ring((x, 30.5), 0.28, 6), h + 0.3, h + 2.6 - 0.4 * i, "ceiling_plaster")
        r.lamp((x, 30.5, h + 3.1 - 0.4 * i), [1.7 * c for c in LAMP], 11, name=f"Candle{i + 1}", style="own")
        r.thing("lamp", (x, 30.5, h + 2.6 - 0.4 * i), 0, 0, int(i == 1), name=f"Candle{i + 1}")
    r.thing("figure", (50.5, 29, h), 60, 0, 0, 350, name="teapot")
    r.thing("figure", (33.5, 32, h), 10, 0, 0, 350, name="cup")
    r.thing("crystal", (52, 33.5, h), 0, 1)
    with r.piece(origin=(36, 40, z + 3)):
        r.block((28, 38.4, z), (45, 42, z + 3.6), "wood_dark", density=32, lux=2)
        r.block((38.6, 39.4, z + 3.6), (45, 42, z + 4.8), "wood_dark", density=32, lux=2)
        r.block((33.4, 39.4, z + 3.6), (38.6, 42, z + 6.0), "wood_dark", density=32, lux=2)
        r.block((28, 39.4, z + 3.6), (33.4, 42, z + 7.2), "wood_dark", density=32, lux=2)
        for i in range(4):
            r.beam((29.5 + 4.2 * i, 38.36, z + 2.6), (30.4 + 4.2 * i, 38.36, z + 2.6), 0.2, 0.25, "gold_leaf")
    r.thing("crystal", (44, 40.6, z + 4.8))
    with r.zone("BackStairs1", (24, 44.5, -2)):
        r.box((17, 43.2, -7.4), (31.8, 45.8, 3.6), {"wall": "wainscot"}, density=32, lux=2)
    r.doorway((30.4, 42.5, z + 7.2), 2.2, 3, 1.4, "DresserDoor", frame=False)
    r.stairs((29, 44.5, -6.8), (17.2, 44.5, 0), 2.6, 14, "boards")
    with r.at((16, 44.5, 0), -90):
        r.doorway((0, 0, 0), 2.2, 3, 2.02, "DresserBolt", door=14, frame=False)
    bolt(r, "DresserBoltLeaf", (15.6, 44.5, 0), -90, 2.2, 3, 14, 90)
    r.lamp((27, 44.5, -4), LAMP, 7)
    r.lamp((19, 44.5, 2.6), LAMP, 6)
    # A window with curtains, and cold light on the floor between table and wall.
    panel(r, (58, 29, z + 2.2), 180, 7, 6.6, "window_nothing", GLOW)
    with r.piece(origin=(57.6, 29, z + 5)):
        for y in (24.9, 33.1):
            r.block((57.3, y - 1.3, z), (57.8, y + 1.3, z + 9.6), "curtain", density=32, lux=2)
        r.block((57.4, 23, z + 9.4), (57.9, 35, z + 9.8), "gold_leaf", density=32, lux=2)
        for y in (25.5, 29, 32.5):
            r.beam((57.95, y, z + 2.2), (57.95, y, z + 8.8), 0.25, 0.16, "boards_painted", density=32)
        r.beam((57.95, 25.5, z + 5.5), (57.95, 32.5, z + 5.5), 0.16, 0.25, "boards_painted", density=32)
    r.lamp((56.8, 29, z + 7), [70 * c for c in PALE], 50, spot=((-1, 0, -0.34), 20, 42), size=0.4)
    r.lamp((27, 38, z + 6), [0.8 * c for c in PALE], 12)
    r.thing("room", (28, 24, z), 0, 8)
    r.thing("goal", (32, 30.5, z), 0, 3, name="Guests", target="DiningDone")


def playroom(r):
    """Then I may play. Blocks like huts, a sky with stars, a round rug: the horse's riding school."""
    z = FLOOR
    with r.zone("Playroom"):
        r.box((-17, 64, z), (17, 98, 6), {"wall": "boards_painted", "floor": "boards", "ceiling": "ceiling_star"}, density=32, lux=2)
    turning(r, "playroom", 15, (-17, 84, z), 90, "blue", "rose", "stripe")
    r.poly([(9.5 * math.cos(-t * math.tau / 16), 82 + 9.5 * math.sin(-t * math.tau / 16), z + 0.02) for t in range(16)], "carpet", 0, 0.5, density=32)
    def block(at, size, mat, signs=(), yaw=0, height=None):
        """A toy block; signs are pairs of a direction and a name."""
        s = size / 2
        marks = []
        with r.at(at, yaw), r.piece(origin=(0, 0, s)):
            r.block((-s, -s, 0), (s, s, height or size), mat, density=32, lux=2)
            for face, sign in signs:
                a = math.radians(face)
                marks.append((sign, (s * math.cos(a), s * math.sin(a), (height or size) - size / 2), face))
        with r.at(at, yaw):
            for sign, p, face in marks:
                q = math.radians(face)
                big_sign(r, sign, (p[0] + 0.03 * math.cos(q), p[1] + 0.03 * math.sin(q), p[2]), face, 0.56 * size, mat="lighthouse_white")
    block((-9.5, 73.5, z), 3, "curtain", ((90, "push"), (0, "fire"), (180, "wake")), 12)
    block((-9.2, 73.8, z + 3), 2.4, "cloth_indigo", ((0, "open"), (90, "light")), -14)
    block((10.5, 90, z), 3.2, "cloth_indigo", ((180, "rise"), (-90, "light")), -20)
    block((-11, 93.5, z), 2.6, "iron_plate", ((-90, "after"), (0, "open")), 30)
    block((3, 94.5, z), 2.8, "curtain", ((-90, "wake"), (180, "push")), 8)
    block((12.6, 79, z), 2.2, "wave_stone", ((180, "hello"),), 25)
    for i, (h, mat, sign) in enumerate(((1.4, "cloth_indigo", "fire"), (2.8, "wave_stone", "push"), (4.2, "curtain", "rise"), (5.6, "iron_plate", "after"), (6.9, "cloth_indigo", "wake"))):
        block((14.6 - 3 * i, 68.8, z), 3, mat, ((90, sign),) if h > 2 else (), 0, h)
    # The shelf, with the words of the evening in their order, and a door to the gallery.
    r.block((-17, 64, -0.5), (17, 67.3, 0), "wainscot", density=32, lux=2)
    for x in (-16, -8, 0, 16):
        r.block((x - 0.2, 64, z), (x + 0.2, 66.8, -0.5), "wainscot", density=32, lux=2)
    for i, (mat, sign) in enumerate((("cloth_indigo", "light"), ("curtain", "open"), ("wave_stone", "wake"), ("cloth_indigo", "hello"))):
        block((5.5 + 3 * i, 65.4, 0), 1.7, mat, ((90, sign),), 4 * (-1) ** i)
    r.doorway((-6, 61, 0), 2.2, 3, 6.02, "ShelfDoor", door=16, frame=False)
    bolt(r, "ShelfBolt", (-6, 58.4, 0), 0, 2.2, 3, 16, 90)
    r.lamp((-6, 66, 2.4), LAMP, 7)
    r.thing("crystal", (-13, 65.3, 0), 0, 1)
    # The house in the house.
    with r.at((-3.5, 95.6, z)):
        with r.piece(origin=(0, 0, 1.5)):
            r.block((-2.6, -1, 0), (2.6, 1.4, 3), "plaster_old", density=32, lux=2)
            r.section([(-3.1, 2.9), (3.1, 3.1), (0.2, 5.4)], -1.2, 1.4, "curtain", detail=True, density=32, lux=2)
            for x in (-1.5, 1.5):
                panel(r, (x, -1, 1.5), -90, 1.0, 1.0, "window_warm", GLOW, 1)
            panel(r, (0, -1, 0), -90, 0.7, 1.25, "door_leaf", 0, 1)
        with r.at((0, -1.05, 0)):
            chalk(r, [(-2.6, 0), (-2.6, 3), (2.6, 3), (2.6, 0)], 0.1)
        r.lamp((0, -2.2, 1.9), [0.8 * c for c in WINDOW], 6)
    # A tin box, its lid off, three soldiers in it that have never been let out.
    with r.at((8.5, 72.8, z), 0), r.piece(origin=(0, 0, 1)):
        for lo, hi in (((0, 0, 0), (6, 0.15, 1.1)), ((0, 3.2, 0), (6, 3.35, 1.1)), ((0, 0, 0), (0.15, 3.3, 1.1)), ((5.85, 0, 0), (6, 3.3, 1.1)), ((0, 0, 0), (6, 3.3, 0.1))):
            r.block(lo, hi, "iron_plate", density=32)
    for i in range(3):
        r.thing("figure", (9.8 + 1.7 * i, 74.4, z + 0.1), 90 + 6 * i, 0, 0, 100, 45, 230, name="soldier")
    r.thing("beast", (0, 89, z), -90, 7, 0, 0, 135, 1, 1, name="Horse", target="PlayDone")
    r.thing("figure", (-4, 76, z), 0, 1, -1, 350, 130, name="spinning_top")
    r.thing("crystal", (15.5, 96.5, z), 0, 1)
    r.thing("crystal", (10.8, 90.2, z + 3.2), 0, 1)
    shade(r, (0, 82, 6), 4.2, [13 * c for c in LAMP], 24, name="PlayLamp", wide=1.5)
    # Night behind a round window in the north, and whoever looks in there (toy.c): lids with a
    # hole between them, the ball that turns behind it, and the lids shut.
    round_window(r, 9, 98, 1, 3, 260, name="PlayMoon", style=45)
    with r.at((9, 98.62, 1)):
        for name, y, k in (("EyeLids", 0, 1), ("EyeBall", 0.12, 1.32), ("EyeShut", 0, 1)):
            with r.piece(name, (0, 0, 0), moves=True, hidden=True):
                r.poly([(3.12 * k * a, y, 3.12 * k * b) for a, b in ring((0, 0), 1, 12)][::-1], {"EyeLids": "eye_lids", "EyeBall": "eye_ball", "EyeShut": "eye_shut"}[name],
                       CLEAR if name == "EyeLids" else 0, 1, density=64 / 3.12, offset=(64, 64))
    r.lamp((-13, 72, 2), [3.5 * c for c in PALE], 17, style=45)
    r.lamp((13, 92, 2), [3 * c for c in PALE], 16, style=45)
    r.thing("room", (0, 76, z), 0, 8)
    r.thing("goal", (0, 78, z), 0, 4, name="Play", target="PlayDone")


def nook(r):
    """Behind one door of the hall, as low as a cupboard: a child's bed."""
    r.doorway((9, 58.5, FLOOR), 1.8, 2.6, 1.02, "NookDoor", frame=False, mat="wainscot")
    with r.zone("Nook"):
        r.box((6.5, 59, FLOOR), (12.5, 62.6, FLOOR + 3), {"wall": "blanket", "floor": "carpet", "ceiling": "wainscot"}, lux=1)
    r.thing("bed", (11.4, 61, FLOOR), 180, 2, 3)
    r.lamp((8, 61.4, FLOOR + 2.1), [0.8 * c for c in LAMP], 7)
    r.thing("figure", (7.2, 62, FLOOR), 0, 0, 0, 100, name="lantern")


def back_rooms(r):
    """West of the gallery a corridor of corners that all look alike, and the room one must
    not go into. East of it two bedrooms that are the same one."""
    path = [(-15.98, 52, 0), (-25, 52, 0), (-25, 60, 0), (-33, 60, 0), (-33, 68, 0), (-41, 68, 0), (-41, 78, 0)]
    with r.palette(wall="paper_rose_2", floor="carpet", ceiling="ceiling_plaster"):
        for i, name in ((0, "Bend1"), (2, "Bend2"), (4, "Bend3")):
            with r.zone(name, (np_mid(path[i], path[i + 1], 0.8))):
                r.tunnel(path[i:i + 3], 2.6, 4.2)
        with r.at((-15.5, 52, 0), 90):
            r.doorway((0, 0, 0), 2.2, 3.6, 1.02, "ZigDoor", frame=False)
        for i in (2, 4):
            x, y, _ = path[i]
            r.portal([(x - 1.3, y - 2.6, 0), (x - 1.3, y - 2.6, 4.2), (x + 1.3, y - 2.6, 4.2), (x + 1.3, y - 2.6, 0)], f"Zig{i}")
    for i, (x, y) in enumerate(((-25, 52), (-33, 60), (-41, 68))):
        blind_door(r, (x - 1.3, y, 0), 0, 1.9, 3.7)
        if i < 2:
            blind_door(r, (x - 1.3, y + 5.6, 0), 0, 1.9, 3.7)
            blind_door(r, (x - 4, y + 9.3, 0), -90, 1.9, 3.7)
        shade(r, (x, y, 4.2), 0.7, LAMP, 8, wide=0.4)
        r.thing("way", (x, y + 5.2, 0), 180, name=f"Hand{i + 1}")
    study(r)
    for k, (x, name) in enumerate(((18, "Bedroom"), (36, "BedroomAgain"))):
        bedroom(r, x, 20, name, k)
    with r.at((16.5, 26, 0), -90):
        r.doorway((0, 0, 0), 2.4, 4.6, 3.02, "BedroomDoor", frame=False, mat="wainscot")
    with r.at((33, 26, 0), -90):
        r.doorway((0, 0, 0), 2.4, 4.6, 6.02, "AgainDoor", frame=False, mat="wainscot")


def np_mid(a, b, t):
    """The point between two of a path, at the height of a chest."""
    return tuple(p + (q - p) * t for p, q in zip(a, b))[:2] + (1.4,)


def bedroom(r, x, y, name, again):
    """A bed like a ship, a chest of drawers, a rug. The second one is the same, but for one thing."""
    with r.at((x, y, 0)):
        with r.zone(name):
            r.box((0, 0, 0), (12, 13, 7.5), {"wall": "paper_rose_2", "floor": "boards", "ceiling": "ceiling_plaster"}, density=32, lux=2)
        with r.piece(origin=(8, 10, 1)):
            r.block((4.2, 7.6, 1.2), (12, 12.8, 1.9), "wood_dark", density=32, lux=2)
            r.block((4.4, 7.7, 1.9), (11.6, 12.7, 2.6), "blanket", density=32, lux=2)
            r.block((9.6, 8.1, 2.6), (11.5, 12.3, 3.1), "lighthouse_white", density=32, lux=2)
            r.block((11.6, 7.5, 0), (12, 13, 5), "wood_dark", density=32, lux=2)
            r.block((4, 7.5, 0), (4.4, 13, 3.2), "wood_dark", density=32, lux=2)
        r.block((2.7, 8, 0), (4, 10, 1.3), "wood_dark", density=32, lux=1)
        with r.piece(origin=(11, 3, 1)):
            r.block((9.8, 2, 0), (12, 4.2, 2.2), "wainscot", density=40, lux=1)
            r.beam((9.72, 2.9, 1.5), (9.72, 3.3, 1.5), 0.14, mat="gold_leaf")
        with r.piece(origin=(1, 11, 2)):
            r.block((0, 9.2, 0), (2, 13, 3.4), "wainscot", density=40, lux=1)
            for h in (0.7, 1.8, 2.9):
                for y in (10.1, 12):
                    r.beam((2.06, y, h), (2.06, y + 0.3, h), 0.14, mat="gold_leaf")
            for h in (1.2, 2.35):
                r.beam((2, 9.2, h), (2, 13, h), 0.07, mat="wood_dark")
        r.poly([(1.5, 2.5, 0.02), (1.5, 7, 0.02), (8.5, 7, 0.02), (8.5, 2.5, 0.02)], "carpet", 0, 2, density=48)
        r.thing("figure", (10.9, 3.1, 2.2), 200, 0 if again else 1, 0, 130, name="standing_lamp")
        r.lamp((10.5, 3.1, 4.7), [1.6 * c for c in LAMP], 10, name=name + "Lamp", style="own")
        panel(r, (4, 0, 2.4), 90, 3.4, 3.6, "window_nothing", GLOW)
        r.lamp((4, 1, 4.6), [30 * c for c in PALE], 24, spot=((0.2, 1, -0.7), 20, 40), size=0.4)
        with r.piece(origin=(4, 0, 4)):
            for a, b in (((2.2, 2.3), (5.8, 2.3)), ((2.2, 6.1), (5.8, 6.1)), ((2.2, 2.3), (2.2, 6.1)), ((5.8, 2.3), (5.8, 6.1)), ((4, 2.3), (4, 6.1))):
                r.beam((a[0], 0.1, a[1]), (b[0], 0.1, b[1]), 0.15, 0.22, "boards_painted")
        if again:
            r.thing("bed", (2.5, 5, 0), 0, 3, 3)
            r.thing("beast", (8, 10.2, 2.6), -90, 10, 1, 0, 100, 1, name="GownInBed")
            r.thing("crystal", (11, 10.2, 3.1), 0, 1)
        else:
            r.thing("crystal", (8, 10.4, 0), 0, 1)
            chalk_picture(r, 12, (3, 13, 0), -90, 1.4)


def study(r):
    """The room one must not go into. She had never seen what was in it: the books are blocks."""
    with r.zone("Study"):
        r.box((-52, 79, 0), (-32, 97, 10), {"wall": "cloth_indigo", "floor": "carpet", "ceiling": "wainscot"}, density=32, lux=2)
    r.doorway((-41, 78.5, 0), 2.4, 4, 1.02, "StudyDoor", door=17, frame=False, mat="wainscot")
    bolt(r, "StudyLeaf", (-41, 78.3, 0), 0, 2.4, 4, 17, -90)
    for i, (x, y, sx, sy, h) in enumerate(((-50, 84, 4, 6, 1.4), (-50, 89.5, 4, 5, 2.8), (-49.6, 94.6, 4.8, 4.8, 4.2), (-44.4, 95, 5.2, 4, 5.6),
                                          (-39, 95.2, 5.6, 3.6, 7), (-34.1, 93.5, 4.2, 7, 2.2), (-34.4, 82, 3.6, 4, 3.4))):
        r.block((x - sx / 2, y - sy / 2, 0), (x + sx / 2, y + sy / 2, h), {"wall": "book_spines", "floor": "wood_dark"}, density=36 + 6 * (i % 3), lux=1.6)
    giant_table(r, (-41, 87.5, 0), 6, 3.4, 2.7)
    giant_chair(r, (-41, 90.4, 0), -90)
    r.thing("figure", (-43, 87.6, 2.7), 0, 0, 0, 160, name="standing_lamp")
    r.lamp((-42.4, 87.2, 5.2), [3.6 * c for c in GREEN], 16)
    # Outline the giant chair against the spines and keep the green under the desk.
    r.lamp((-37.8, 92.1, 5.7), (3.1, 1.32, .36), 10)
    r.lamp((-46.4, 86, 4), (.9, 1.92, 4.1), 11)
    r.lamp((-40.4, 84.4, 1.75), (.12, .82, .43), 6)
    r.thing("crystal", (-38, 95.4, 7), 0, 2)
    r.thing("crystal", (-41, 87.2, 0), 0, 1)
    chalk_picture(r, 11, (-46.6, 79, 0), 90, 1.4)


# ---- Upstairs: on one's head ----

def upstairs(r):
    """The door of the hall's ceiling, and the wardrobes: rows that stand and rows that hang."""
    top = CEILING
    with r.zone("UpPassage"):
        r.box((-1.8, 59, 16.5), (1.8, 63, top), {"wall": "paper_rose_2", "ceiling": "carpet"}, density=32, lux=2)
    r.doorway((0, 58.5, 16.9), 2.6, 5.1, 1.02, "UpDoor", door=18, frame=False, mat="wainscot")
    r.doorway((0, 63.5, 16.9), 2.6, 5.1, 1.02, "UpDoor2", frame=False, mat="wainscot")
    with r.piece("UpLeaf", (-1.3, 58.3, 19), moves=True):
        r.block((-1.3, 58.2, 16.9), (1.3, 58.4, top), "wainscot", density=32)
        panel(r, (0, 58.2, top), -90, 2.6, 5.1, "door_leaf", lux=1, flip=True, proud=0.01)
    r.thing("door", (0, 58.3, 17), 90, 18, 3, 1, 0, name="UpLeaf")
    for x, y in ((3.4, 56.6), (-3.4, 56.6)):
        r.lamp((x, y, 17.4), [2.4 * c for c in NIGHT], 11, name="UpLamps", style=41)
    r.lamp((0, 61, 18.2), [1.2 * c for c in NIGHT], 7)
    # Cool light at the hanging ends, warmer reflected light under the standing ones.
    r.lamp((-1.1, 66.5, 20.3), (.67, 1.27, 3.27), 7)
    r.lamp((6.7, 66.4, 20.4), (.53, .86, 2.32), 6)
    r.lamp((8, 72.2, 15.3), (.6, .36, .17), 5)
    r.lamp((14.8, 71.6, 14.8), (.13, 1.56, 1.05), 8)
    r.lamp((-.6, 78, 20.4), (.38, .77, 1.77), 6)
    r.lamp((1, 83, 15.5), (1.63, .6, .17), 7)
    low = 13.5
    with r.zone("Wardrobes", (0, 66, 18)):
        r.box((-17, 64, low), (17, 90, top), {"wall": "paper_rose_2", "floor": "boards", "ceiling": "boards"}, density=32, lux=2)
    for y, flip in ((68.6, True), (74, False), (79.4, True), (84.8, False)):
        wardrobes(r, y, low, top, flip)
    for flip in (False, True):
        z = top - 0.02 if flip else low + 0.02
        strip = [(-1.6, 64, z), (-1.6, 90, z), (1.6, 90, z), (1.6, 64, z)]
        r.poly(strip[::-1] if flip else strip, "carpet", 0, 2, density=32)
    for i, (x, y, z, c) in enumerate(((9, 66.3, top - 4.2, NIGHT), (-10, 71.4, low + 4, LAMP), (10, 76.6, top - 4, NIGHT), (-9, 82, low + 4, LAMP), (8, 88, low + 4.2, LAMP))):
        r.lamp((x, y, z), [2.1 * v for v in c], 11)
    r.thing("figure", (-10, 71.4, low), 0, 0, 0, 220, name="standing_lamp")
    r.thing("figure", (-9, 82, low), 0, 0, 0, 220, name="standing_lamp")
    r.thing("crystal", (15.4, 71.4, low), 0, 1)
    r.thing("crystal", (-15.4, 76.8, top - 0.5), 0, 1)
    for i, (x, y) in enumerate(((6.6, 71.6), (-6.4, 77), (6.6, 82.2), (-12, 87.4))):
        r.thing("beast", (x, y, low), 90, 10, 1, 0, 100, 1, name=f"Gown{i + 1}")
    r.thing("goal", (0, 87, low), 0, 6, name="Gowns")


def wardrobes(r, y, low, top, flip):
    """Five of them side by side from wall to wall, standing, or hanging from the ceiling, with
    just enough room over (under) them for somebody who stands on the other side."""
    height, deep = top - low - 2.6, 1.7
    z0, z1 = (top - height, top) if flip else (low, low + height)
    with r.piece(origin=(0, y, (z0 + z1) / 2)):
        r.block((-17, y, z0), (17, y + deep, z1), "wood_dark", density=32, lux=2)
        for i in range(5):
            x = -13.6 + 6.8 * i
            for s, yy, face in ((-1, y, -90), (1, y + deep, 90)):
                for dx in (-1.5, 1.5):
                    panel(r, (x + dx, yy, top if flip else z0), face, 2.8, height - 0.5, "door_leaf" if (i + (s > 0)) % 3 else "curtain", 0, 2, flip=flip, proud=0.04)


def making(r):
    """Where she was made, and made again: seven stands in a row, each nearer than the last.
    Raw stone: nobody had told of this room, it was never meant to be seen."""
    z = 10
    with r.zone("Making", (30, 76, 16)):
        r.box((23, 68, z), (59, 90, 23), {"wall": "rock_rough", "floor": "lime_small", "ceiling": "rock_rough"}, density=32, lux=2)
    with r.zone("LinenPassage"):
        r.box((17.9, 85.4, 13.5), (22.1, 88.6, 17), {"wall": "paper_rose_2", "floor": "carpet"}, density=32, lux=2)
        r.box((18.4, 80.8, 13.5), (22, 85.5, 16.4), {"wall": "blanket", "floor": "carpet"}, lux=1)
    r.thing("bed", (21, 82.6, 13.5), 90, 4, 3)
    r.lamp((19.2, 81.8, 15.4), [0.4 * c for c in LAMP], 6)
    with r.at((17.45, 87, 13.5), -90):
        r.doorway((0, 0, 0), 2.4, 3, 0.95, "LinenDoor", frame=False, mat="wainscot")
    with r.at((22.55, 87, 13.5), -90):
        r.doorway((0, 0, 0), 2.4, 3, 0.95, "MakingDoor", frame=False, mat="wainscot")
    r.lamp((20, 87, 16), [0.6 * c for c in LAMP], 5)
    r.block((23, 83, z), (27, 90, 13.5), "lime_worn", density=32, lux=2)
    r.stairs((25, 75.5, z), (25, 83, 13.5), 3.2, 7, "lime_worn")
    stands = [28.5, 32.5, 36.7, 41, 45.4, 50, 55]
    for i, x in enumerate(stands):
        y, wide = 74, 1.35 + 0.12 * i
        r.prism(ring((x, y), wide, 8, 22.5), z, z + 0.7, "lime_big", op="add", density=32, lux=1)
        c = [2.6 * v for v in (LAMP if i == 6 else PALE)]
        r.lamp((x, y - 0.4, 20.5), [12 * v for v in c], 26, spot=((0, 0.04, -1), 9, 17), size=0.3)
        if i > 1:
            continue
        with r.piece(origin=(x, y, z + 1)):
            if i == 0:                        # a post with two beams
                r.prism(ring((x, y), 0.5, 5), z + 0.7, z + 3.6, "rock_rough")
                r.beam((x - 0.2, y - 0.2, z + 3), (x - 1.6, y - 1.7, z + 0.9), 0.35, mat="rock_rough")
                r.beam((x + 0.2, y - 0.2, z + 3), (x + 1.5, y - 1.9, z + 0.8), 0.35, mat="rock_rough")
            elif i == 1:                      # a cone, arms too long, a stone for a head
                r.hull([(*p, z + 0.7) for p in ring((x, y), 0.95, 7)] + [(*p, z + 3.4) for p in ring((x, y), 0.35, 5)], "lime_worn")
                r.hull([(*p, z + 3.5) for p in ring((x, y), 0.34, 6)] + [(*p, z + 4.2) for p in ring((x, y), 0.3, 6)], "lime_worn")
                r.beam((x - 0.4, y, z + 3), (x - 1.7, y - 1.1, z + 0.2), 0.26, mat="lime_worn")
                r.beam((x + 0.4, y, z + 3), (x + 1.7, y - 1.2, z + 0.1), 0.26, mat="lime_worn")
    # These three are drawn by r_house.c, until they come down from their stands.
    for i, size in enumerate((85, 115, 145)):
        r.thing("beast", (stands[2 + i], 74, z + 0.7), -90, 10, 3, 0, size, 1, name=f"Maker{i + 1}")
    r.thing("figure", (stands[5], 74, z + 0.7), -90, 3, 0, 70, 80, 350, name="mother")
    r.lamp((41, 70, 19), [5 * c for c in PALE], 20)
    r.lamp((48, 82, 20), [2.5 * c for c in PALE], 18)
    # Models of hands on the wall, larger and larger, and the last one good.
    for i in range(5):
        x, h = 31 + 5 * i, 0.5 + 0.2 * i
        with r.piece(origin=(x, 68.2, z + 5)):
            r.block((x - h * 0.5, 68, z + 4.4), (x + h * 0.5, 68.4, z + 4.4 + h * 1.2), "lime_worn")
            for k in range(4 + (i > 0)):
                q = x - h * 0.42 + k * h * 0.21
                r.block((q, 68, z + 4.4 + h * 1.2), (q + h * 0.17, 68.35, z + 4.4 + h * (1.7 + 0.5 * ((k * 7 + i) % 3) / 2)), "lime_worn")
    r.thing("scene", (55, 78, z), 0, 9, 5, name="Scene9")
    r.lamp((26, 80, 17), [1.2 * c for c in PALE], 11)
    r.lamp((54, 87, z + 2.6), LAMP, 9)
    # Carry the colour of the last stand up the raw stone.
    r.lamp((55.6, 71.4, 14.5), (5.84, 2.18, .34), 13)
    r.lamp((35.5, 70.1, 13.5), (.74, 1.84, 5.29), 11)
    r.rubble_along((33, 89.6, z), (48, 89.6, z), 4, "lime_worn")
    r.thing("crystal", (58, 69, z), 0, 1)
    r.thing("goal", (54, 87, z), 0, 7, name="Making")


# ---- The landing ----

def night_light(r):
    """A child sees the side of the bed as three great steps. The quilt
    hangs over the real ledges. Above them a painted pillow and two turned
    posts rise against the paper, out of reach of the floor.
    """
    panel(r, (27.5, 96, 16.28), 90, 15, 10.4, "high_bed", CLEAR, 3, proud=.08)
    # Quiet blue light from the window remains after all three lamps go
    # out. Keep a dark interval at the height of a face above the carpet.
    for x in (19, 27, 36, 43):
        r.lamp((x, 116.5, 20.6), (1.02, 2.15, 6.7), 18, spot=((0, 1, 0), 30, 75))
    for x in (20, 29, 39):
        r.lamp((x, 103, 21), (1.2, 1.1, 3.1), 18, spot=((0, -1, .1), 31, 75))
    for y in (100, 110, 118):
        r.lamp((21, y, 20.5), (1.45, .85, 2.3), 19, spot=((-1, 0, 0), 28, 78))
        r.lamp((39, y, 20.5), (1.2, 1.2, 4), 20, spot=((1, 0, .14), 33, 76))
    # The warm lower light catches the folds and picks out the long
    # spindle shadows painted on the paper beyond the stair.
    r.lamp((31, 101, 19), (4.1, 1.8, .5), 13, spot=((-1, -1, .3), 38, 75))
    r.lamp((35, 99, 17.5), (21, 8.5, 1.9), 25, spot=((11, 4, 4), 18, 42))
    r.lamp((36, 108, 17), (2.5, 1.3, .6), 16)
    r.lamp((25, 114, 21.4), (1.2, .63, 1.4), 17, spot=((0, 0, 1), 25, 79))


def landing(r):
    """The last stage. One comes up a flight in the east, eyes first. Across a carpet, twenty-four
    metres of it, a door as high as a child, a line of light under it, a lamp, a chair, and
    she who sits there. Three lamps go out one after the other; the light under the door stays."""
    well, floor, top = 10, 15, 27
    # Hang a full drop of paper from ceiling to floor. Align the cornice
    # at the very top and continue the same pattern down the stairwell.
    paper = dict(wall="rose_shadow", floor="boards", ceiling="ceiling_plaster")
    density = 128 / (top - floor)
    with r.zone("Landing", (26, 109, 20)):
        r.box((14, 96, floor), (38, 122, top), paper, density=density, offset=(0, 32), lux=3)
        r.box((37.9, 96, well), (46, 111, top), paper, density=density, offset=(0, 32), lux=3)
        r.box((37.9, 110.9, floor), (46, 122, top), paper, density=density, offset=(0, 32), lux=3)
    big_steps(r, (42.2, 101, well), (42.2, 111, floor), 5, 10, "carpet")
    balusters(r, (38, 96.2), (38, 110.4), floor)
    for x, y in ((38, 111), (38, 101.5)):
        with r.piece(origin=(x, y, 20)):
            r.block((x - 0.28, y - 0.28, floor - 0.6), (x + 0.28, y + 0.28, floor + 3.2), "wainscot", density=32, lux=2)
            r.hull([(*p, floor + 3.2) for p in ring((x, y), 0.28, 6)] + [(*p, floor + 3.8) for p in ring((x, y), 0.5, 6)] + [(*p, floor + 4.4) for p in ring((x, y), 0.3, 6)], "gold_leaf")
    r.poly([(17, 103, floor + 0.02), (17, 115, floor + 0.02), (36, 115, floor + 0.02), (36, 103, floor + 0.02)], "carpet", 0, 1.1, density=32)
    # Raking light across the stair rods. It falls off before the chair lamps.
    r.lamp((39.1, 105.7, 16.6), (.79, 1.21, 2.7), 8, spot=((-1, .5, -.25), 26, 61))
    # The small door in the west, light under it.
    with r.at((14, 109, floor), 90):
        r.doorway((0, 0.5, 0), 1.3, 1.25, 1.02, "SmallDoor", door=20, frame=False, mat="wainscot")
        with r.piece("SmallLeaf", (-0.65, 0.2, 0), moves=True):
            r.block((-0.65, 0.1, 0.07), (0.65, 0.22, 1.25), "wainscot")
            panel(r, (0, 0.1, 0.07), -90, 1.3, 1.18, "door_leaf", lux=0.5, proud=0.01)
        with r.piece(origin=(0, 0, 1)):
            r.poly([(-0.65, 0.09, 0), (-0.65, 0.09, 0.07), (0.65, 0.09, 0.07), (0.65, 0.09, 0)], "crystal_green", GLOW, 0.5)
            r.poly([(-0.9, -0.9, 0.03), (-0.65, 0, 0.03), (0.65, 0, 0.03), (0.9, -0.9, 0.03)], "crystal_green", GLOW | ADD, 0.5)
            for a, b in (((-0.72, 0), (-0.72, 1.4)), ((0.72, 0), (0.72, 1.4)), ((-0.8, 1.35), (0.8, 1.35))):
                r.beam((a[0], -0.04, a[1]), (b[0], -0.04, b[1]), 0.12, 0.15, "wainscot")
        r.thing("door", (0, 0.2, 0), 90, 20, 3, 1, 0, name="SmallLeaf")
        with r.zone("Low"):
            r.box((-0.7, 1, 0), (0.7, 10.5, 1.25), {"wall": "rock_rough", "floor": "rock_rough", "ceiling": "rock_rough"}, lux=0.5)
            r.box((0.6, 4.2, 0), (1.7, 6.2, 1.6), {"wall": "rock_rough", "floor": "rock_rough", "ceiling": "rock_rough"}, lux=0.5)
        r.lamp((-0.2, 3.4, 0.9), [0.8 * c for c in GREEN], 5)
        r.lamp((1.0, 5.2, 1.4), [0.5 * c for c in LAMP], 4)
        r.lamp((0, 8.6, 0.8), GREEN, 5)
        chalk_picture(r, 10, (1.7, 5.2, 0), 180, 1.25)
        r.thing("exit", (0, 9.6, 0), 90, 7, 0, 110, 0, name="ToSmall")
        r.thing("start", (0, 6.9, 0), 270, 1, name="FromSmall")
        r.thing("hint", (0, -2, 0), 0, 4, 2)
        r.lamp((0, -0.7, 0.35), GREEN, 5, name="UnderDoor", style="own")
    r.thing("beast", (17.6, 111.6, floor), 0, 16, 0, 0, 100, 1, 1, name="Mother", target="MotherAsleep")
    r.lamp((17.6, 114.2, floor + 5.1), [3.4 * c for c in LAMP], 13, name="LampChair", style="own", size=0.4)
    shade(r, (29, 109, top), 4.5, [2.4 * c for c in LAMP], 15, name="LampMiddle", wide=1.4)
    shade(r, (42, 117, top), 5.5, [1.8 * c for c in LAMP], 13, name="LampStairs", wide=1.1)
    # The night, through a round window over the head of the stage.
    round_window(r, 27, 122, 21.6, 2.8, 95, 2.8, 26, "sleepy_moon")
    # Things to be behind, under and on.
    quilt = dict(floor="star_quilt", wall="star_quilt", ceiling=None)
    r.block((20, 96, floor), (25, 98.4, floor + 1.4), quilt, density=22, lux=2.3)
    r.block((25, 96, floor), (31, 98.8, floor + 2.8), quilt, density=22, lux=2.3)
    r.block((31, 96, floor), (35, 98.4, floor + 4.1), quilt, density=22, lux=2.3)
    giant_chair(r, (33.5, 118.6, floor), -120, seat=1.45, width=2.6, back=4.6)
    giant_table(r, (21.5, 119.4, floor), 4.4, 3, 2.4)
    r.thing("crystal", (33, 97, floor + 4.1), 0, 1)
    r.thing("crystal", (21.5, 119.4, floor), 0, 1)
    for x, w in ((17.5, 2.4), (36, 2.2)):
        blind_door(r, (x, 96, floor), 90, w, 5.6)
    for x in (18, 34):
        blind_door(r, (x, 122, floor), -90, 2.5, 5.7)
    blind_door(r, (14, 101.5, floor), 0, 2.4, 5.5)
    blind_door(r, (46, 116.5, floor), 180, 2.4, 5.5)
    r.thing("scene", (23, 106, floor), 0, 10, 5, name="Scene10")
    r.thing("sound", (18, 111, floor), 0, 9, 200, 40, name="Humming")
    r.thing("goal", (24, 109, floor), 0, 8, name="Mother", target="MotherAsleep")
    r.thing("logic", (26, 109, floor), 0, 1, 1, name="MotherAsleep", target="SmallLeaf")


def before_landing(r):
    """The smallest bed, and the back stairs that lead down to where one began."""
    with r.zone("LastBed"):
        r.box((47.5, 94.5, 10), (55.5, 101.5, 13.6), {"wall": "paper_rose_2", "floor": "carpet", "ceiling": "ceiling_plaster"}, density=32, lux=2)
    r.doorway((52, 92.25, 10), 2, 3, 4.52, "NightDoor", frame=False, mat="wainscot")
    with r.at((46.75, 98.6, 10), -90):
        r.doorway((0, 0, 0), 2, 3, 1.54, "WellDoor", frame=False, mat="wainscot")
    r.thing("bed", (54, 99.8, 10), 180, 5, 3)
    r.lamp((49.4, 100.4, 12.4), [0.9 * c for c in LAMP], 8)
    r.lamp((54.2, 97.1, 11.9), (.36, .81, 1.87), 6)
    r.lamp((34.2, 92.4, 8.34), (.19, .68, 1.61), 5)
    chalk_picture(r, 9, (55.5, 96.6, 10), 180, 1.3)
    with r.zone("BackStairs2", (30, 92.8, 7)):
        r.box((21, 91.7, -0.3), (44, 94.3, 13.4), "wainscot", density=32, lux=2)
    r.doorway((42.6, 95.15, 10), 2, 3, 1.74, "BackBolt", door=19, frame=False, mat="wainscot")
    bolt(r, "BackBoltLeaf", (42.6, 95.4, 10), 0, 2, 3, 19, 90)
    r.block((40.9, 91.7, 9.6), (44, 94.3, 10), "boards")
    r.stairs((40.9, 93, 10), (24, 93, 0), 2.6, 20, "boards")
    r.block((21, 91.7, -0.3), (24, 94.3, 0), "boards")
    with r.zone("BackPassage", (22.3, 70, 1.5)):
        r.box((21, 57, 0), (23.6, 90.7, 3.4), {"wall": "wainscot"}, density=32, lux=2)
        r.box((16, 54.8, 0), (23.6, 57.2, 3.4), {"wall": "wainscot"}, density=32, lux=2)
    r.doorway((22.3, 91.2, 0), 2.2, 3, 1.02, "BackArch", frame=False, mat="wainscot")
    with r.at((15.5, 56, 0), -90):
        r.doorway((0, 0, 0), 2.2, 3, 1.02, "BackDoor", frame=False, mat="wainscot")
    for x, y, h in ((41, 93, 12.6), (31, 93, 7), (22.3, 88, 2.6), (22.3, 74, 2.6), (22, 60, 2.6)):
        r.lamp((x, y, h), [0.8 * c for c in LAMP], 7)


# ---- Above and below ----

def attic(r):
    """Through a trap in the hall's ceiling: a loft, and a window from which one sees the way
    one has come."""
    with r.zone("Attic", (0, 12, 27)):
        r.section([(-9.5, 25), (0, 34.5), (9.5, 25)], 5, 27, {"floor": "boards", "wall": "wood_dark", "ceiling": "wood_dark"}, density=32, lux=2)
    r.box((5, 21, 21.9), (7.6, 23.6, 25.1), "wood_dark", lux=1)
    r.portal([(5, 21, 23.4), (5, 23.6, 23.4), (7.6, 23.6, 23.4), (7.6, 21, 23.4)], "Trap")
    r.section([(1.55 * math.cos(t * math.tau / 10) - 1, 1.55 * math.sin(t * math.tau / 10) + 26.94) for t in range(10)], -1.7, 5.1, "wainscot", density=32, lux=1)
    r.portal([(1.55 * math.cos(t * math.tau / 10) - 1, 3, 1.55 * math.sin(t * math.tau / 10) + 26.94) for t in range(10)], "RoundWindow")
    r.block((-2.2, -2.6, 25.1), (0.2, -1.5, 25.35), "wainscot")
    for y in (9, 15, 21):
        r.beam((-7.4, y, 27.1), (7.4, y, 27.1), 0.35, mat="wood_dark")
    r.lamp((-1, 6.2, 27.4), [60 * c for c in PALE], 24, spot=((0, 1, -0.25), 14, 34), size=0.3)
    r.lamp((-5, 23, 26.8), GREEN, 7)
    r.thing("crystal", (-5.5, 24.5, 25), 0, 2)
    r.thing("figure", (4.5, 12, 25), 220, 0, 0, 100, name="table")
    r.thing("figure", (-5.5, 13, 25), 20, 0, 0, 100, name="chair")
    r.thing("chest", (5, 25.5, 25), 180, 2)
    chalk_picture(r, 3, (0.4, 27, 25), -90, 1.5)
    r.lamp((-1.4, 24.6, 27.2), [0.8 * c for c in LAMP], 6)


def cellar(r):
    """What is under a floor nobody had told either: rock, and room to crawl."""
    with r.palette("small"):
        r.box((9.4, 48.4, -8.6), (11.4, 50.4, -7.9), "wood_dark", lux=1)
        with r.zone("Crawl", (10.4, 49.4, -11.5)):
            r.box((9.2, 48.2, -13), (11.6, 50.6, -8.55), lux=1)
            r.tunnel([(10.4, 49, -13), (10.4, 40, -13), (-0.6, 33.6, -13)], 1.8, 1.25)
            r.cave([(-1.5, 33, -13)], 3.4, 2.8, sides=6, lux=1)
        r.portal([(9.4, 48.4, -8.5), (9.4, 50.4, -8.5), (11.4, 50.4, -8.5), (11.4, 48.4, -8.5)], "FloorDoor")
    with r.piece("FloorLeaf", (9.4, 49.4, -8), moves=True):
        r.block((9.4, 48.4, -8.12), (11.4, 50.4, -8), "door_leaf", density=64, offset=(0, 0))
    r.thing("door", (10.4, 49.4, -8), 0, 21, 3, 0, 0, 100, name="FloorLeaf")
    for i in range(3):
        r.block((9.2, 49.4, -13), (11.6 - 0.8 * i, 50.6, -13 + (1.3, 2.6, 3.7)[i]), "rock_rough")
    r.lamp((-1.5, 33, -11.4), [1.3 * c for c in GREEN], 7)
    r.crystals((-3.4, 34.4, -13), 4, 1)
    r.thing("crystal", (-2.4, 31.6, -13), 0, 2)


def gatehouse(r):
    """The foot of the old stair: where one comes from the shaft, or from the sea."""
    with r.palette("small"):
        with r.zone("Arrival"):
            r.cave([(0, -92.6, 2.6), (1, -92, 2.6)], 4.6, 5.5, sides=6, lux=1)
            r.tunnel([(0.6, -91.5, 2.6), (2, -86.9, 2.75)], 2.6, 3.8, "pointed")
        with r.zone("Cleft", (2, -83.5, 4)):
            r.tunnel([(2, -85.9, 3), (2, -83.4, 3), (-1.5, -80.9, 3)], 2.2, 3.8, "pointed")
        r.doorway((2, -86.4, 2.9), 2, 3.4, 1, "CleftMouth", shape="pointed", frame=False)
        r.doorway((-1.5, -79.2, 3), 2.4, 4, 3.4, "LookOut", shape="pointed", frame=False)
    # The old stair goes on from here, up into the dark: an arch in the rock, a lantern beside it.
    with r.palette("small"), r.at((-4.1, -93.2, 2.6), 90):
        with r.zone("OldStair", (0, 7, 3.2)):
            r.tunnel([(0, 3.8, 0), (0, 10.2, 2.9)], 2.3, 3.7, "pointed")
        r.doorway((0, 2.2, 0), 2.3, 3.5, 3.4, "OldStairMouth", shape="pointed", frame=False)
        r.doorway((0, 0, 0), 2.3, 3.5, 1.4, portal=False, shape="pointed", frame=False)
        r.stairs((0, 3.7, 0), (0, 10, 2.88), 2.3, 12, "slate_floor")
        r.arch((0, 0.12, 0), 2.3, 3.5, "pointed", stones=9)
        r.lamp((0, 4.6, 3.1), [1.1 * c for c in LAMP], 7)
        r.thing("figure", (-1.02, 4.4, 0.45), 0, 0, 0, 100, name="lantern")
        r.thing("exit", (0, 7.2, 1.7), 0, 1, 6, 130, 0, name="ToShaft")
    r.thing("start", (0, -93, 2.7), 80, 0, name="FromShaft")
    r.thing("bed", (3, -91, 2.6), 180, 1, 1)
    r.thing("title", (0, -74, 3), 0, name="house")
    r.lamp((-1, -91, 5.4), [2 * c for c in PALE], 9)
    r.lamp((2.6, -90, 4), LAMP, 6)


def marks(r):
    """Goals along the way, and what does not belong to one room."""
    r.thing("goal", (0, -4, 0), 0, 0, name="FrontDoor")
    r.thing("goal", (0, 17, 0), 0, 1, name="Balcony")
    r.thing("goal", (0, 43, 3), 0, 5, name="StairToNothing")
    r.thing("door", (0, 0.5, 0), 90, 1, 3, 1, 3, 0, name="Red")
    r.thing("logic", (0, 40, FLOOR), 0, 3, 1, name="Bedtime", target="UpLeaf")
    for i, name in enumerate(("KitchenDone", "DiningDone", "PlayDone")):
        r.thing("logic", (2 + i, 40, FLOOR), 0, 1, 1, name=name, target="Bedtime")
    for x, y, m in ((17, -20, 0), (19.2, -19.2, 0), (21.4, -18.4, 6)):
        r.thing("figure", (x, y, 1.0), -110, m, 0, 100, name="gown")
    with r.piece(origin=(19, -19, 3)):
        r.beam((14.6, -20.6, 3.7), (24, -17, 3.7), 0.05, mat="wood_dark")
        for x, y in ((14.6, -20.6), (24, -17)):
            r.beam((x, y, 0), (x, y, 4), 0.22, mat="lighthouse_white")
    r.thing("sound", (0, 32, 0), 0, 5, 150, 40)
    r.thing("sound", (0, 60, 18), 0, 9, 90, 50, name="HummingAbove")
    r.thing("room", (0, 40, FLOOR), 0, 8)
    r.thing("room", (0, -30, 0), 0, 6)
    r.thing("crystal", (-24, -8, 0), 0, 1)
    r.thing("crystal", (30, -4, 0), 0, 1)


def build(r):
    """Outside, the hall, the four rooms of the evening, what is upstairs, the landing."""
    r.emit("ambient", (0.068, 0.065, 0.11))
    r.storeys = {"cellar": -12.4, "hall": -7, "ground": 1, "upside": 20, "making": 11.5, "landing": 16, "attic": 26}
    r.sections = {"length": ("x", 0), "across": ("y", 40), "back": ("y", 30), "end": ("y", 109)}
    with r.palette("house"):
        valley(r)
        gatehouse(r)
        porch(r)
        hall_shell(r)
        turning(r, "hall", 10, (-15, 32, FLOOR), 90, "rose", "tile", "blue")
        attic(r)
        cellar(r)
        nook(r)
        kitchen(r)
        dining(r)
        playroom(r)
        back_rooms(r)
        upstairs(r)
        making(r)
        landing(r)
        before_landing(r)
        runner(r)
        hall_doors(r)
        clock(r)
        hall_light(r)
        marks(r)
        # Append the cut-out so existing pieces retain their numbers.
        night_light(r)


