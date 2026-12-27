"""The house, the lane, the hill and the gate, on a night of rain; and the same hill in the
morning (dawn.py builds it with another sky).

North is uphill. The hill is a row of strips across the lane, each a plane that rises to the
north, and everything else stands on height(y). The town lies in the valley to the south.

Lights with styles of their own, for r_home.c: Staff (the corner of the bedroom, until one has
it), Storm (high over the hill, for lightning) and Flash (the same, through the bedroom window).
"""

import math

import numpy as np

from kit import ADD, BOTH, CLEAR, GLOW, SKY, WATER, ring, scatter

CANDLE = (0.62, 0.3, 0.09)
WINDOW = (1.5, 0.86, 0.3)
GREEN = (0.34, 1.75, 0.82)
EMBER = (0.95, 0.27, 0.06)

# The height of the hill at some places from south to north, and between them straight.
SLOPE = [(-104, -21), (-62, -19), (-32, -9.5), (-13, 0), (14, 0), (30, 1.75), (48, 4.75), (61, 8), (112, 8)]
# The middle of the lane.
LANE = [(0.75, 10.6), (0.75, 14), (2.5, 30), (-2, 48), (-2, 61)]
WEST, EAST = -60, 60


def height(y):
    """The ground at a distance to the north."""
    return float(np.interp(y, [a for a, _ in SLOPE], [b for _, b in SLOPE]))


def lane(y):
    """How far east the middle of the lane lies there."""
    return float(np.interp(y, [b for _, b in LANE], [a for a, _ in LANE]))


def on(x, y, up=0.0):
    """A place on the hill."""
    return (x, y, height(y) + up)


def outside(r, dawn):
    """The air over the hill, and the hill put back into it."""
    sky = "sky_dawn" if dawn else "sky_rain"
    with r.zone("Hill", (-10, 40, 14)):
        r.box((WEST, -104, -22), (EAST, 112, 46), sky, flags=SKY, lux=1)
    for (a, za), (b, zb) in zip(SLOPE, SLOPE[1:]):
        r.hull(
            [(x, y, z) for x in (WEST, EAST) for y, z in ((a, -22), (a, za), (b, -22), (b, zb))],
            {"floor": "grass_night", "wall": "rock_brown"},
            op="add",
            lux=1,
            density=32,
        )
    # Cobbles lie a hand higher than the grass. Each length keeps to one plane of the hill.
    w = 2.25
    for (xa, ya), (xb, yb) in zip(LANE, LANE[1:]):
        top = [(xa - w, ya, height(ya)), (xa + w, ya, height(ya)), (xb - w, yb, height(yb)), (xb + w, yb, height(yb))]
        r.hull(
            [(x, y, z + 0.06) for x, y, z in top] + [(x, y, z - 0.5) for x, y, z in top],
            {"floor": "cobble", "wall": "wall_town"},
            op="add",
            lux=0.5,
        )
    r.box((-14, 60.9, 7), (9, 82, 8.06), {"floor": "cobble", "wall": "wall_town"}, op="add", lux=0.5)


NOTHING = {"wall": None, "floor": None, "ceiling": None}


def unseen(r, points, tall=8.0, low=-0.5):
    """A wall that only bodies run into, along a path in plan, from the ground up."""
    for (xa, ya), (xb, yb) in zip(points, points[1:]):
        d = np.array((yb - ya, xa - xb)) / math.hypot(xb - xa, yb - ya) * 0.15
        lo, hi = min(height(ya), height(yb)) + low, max(height(ya), height(yb)) + tall
        with r.piece(origin=((xa + xb) / 2, (ya + yb) / 2, (lo + hi) / 2)):
            r.prism([(xa + d[0], ya + d[1]), (xb + d[0], yb + d[1]), (xb - d[0], yb - d[1]), (xa - d[0], ya - d[1])], lo, hi, NOTHING, collision="glass bodies")


def fence(r, a, b, tall=2.1):
    """Boards between two houses, as high as a head and more."""
    z = min(height(a[1]), height(b[1]))
    with r.run((*a, z), (*b, z)) as (length, _):
        r.box((-0.05, 0, -0.4), (0.05, length, tall + 0.3), "planks", detail=True, lux=1)


def edges(r):
    """What keeps one on the way: houses, boards, walls, and here and there nothing one sees."""
    fence(r, (-5.1, 10.4), (-5.1, 15.1))
    fence(r, (6.0, 10.4), (6.0, 15.6))
    fence(r, (-3.5, 23.9), (-3.5, 28.1))
    fence(r, (5.9, 22.9), (5.9, 24.7))
    unseen(r, [(-5.1, 10.4), (-5.1, 15), (-3.28, 15), (-3.28, 24), (-3.5, 24), (-3.5, 28), (-3.58, 28), (-3.58, 37), (-5.5, 38.4), (-5.5, 40)])
    unseen(r, [(-5.5, 40), (-24, 40), (-24, 60), (-15, 60.5), (-15, 97), (10, 97), (10, 61.5), (5.8, 61), (5.8, 34.2), (6.08, 34)])
    unseen(r, [(6.08, 34), (6.08, 24.6), (5.9, 24.6), (5.9, 23), (5.68, 23), (5.68, 15.5), (6, 15.5), (6, 10.4)])
    unseen(r, [(-5.1, 10.6), (6, 10.6)], low=2.5)


def pane(r, at, yaw, w, h, mat="window_warm", flags=GLOW, name=None, hidden=False, fine=1):
    """A window seen from outside: a lit picture in a frame of wood, facing yaw. With fine=2 it
    has the whole of the picture in it and not a quarter."""
    with r.at(at, yaw + 90):
        with r.piece(name, origin=(0, 0, h / 2), hidden=hidden):
            r.poly([(w / 2, -0.03, 0), (-w / 2, -0.03, 0), (-w / 2, -0.03, h), (w / 2, -0.03, h)], mat, flags, density=(64 * fine / w, 64 * fine / h), offset=(64 * (fine - 1), 64 * fine))
            for x in (-w / 2 - 0.06, w / 2 - 0.06):
                r.block((x, -0.09, -0.06), (x + 0.12, 0, h + 0.06), "timber")
            r.block((-w / 2 - 0.16, -0.16, -0.16), (w / 2 + 0.16, 0, -0.06), "timber")
            r.block((-w / 2 - 0.06, -0.09, h - 0.02), (w / 2 + 0.06, 0, h + 0.1), "timber")


def window(r, n, at, yaw, w, h, light, dawn, watched=False):
    """A window with somebody behind it who is awake. r_home.c shows one state of it at a time: the
    light, the light with the curtain drawn, no light."""
    if dawn:
        pane(r, at, yaw, w, h, "glass", 0)
        return
    fine = 2 if watched else 1
    pane(r, at, yaw, w, h, "window_watched" if watched else "window_warm", name=f"Lit{n}", fine=fine)
    pane(r, at, yaw, w, h, "window_dark", 0, name=f"Dark{n}", hidden=True, fine=fine)
    if watched:
        pane(r, at, yaw, w, h, "window_drawn", name=f"Drawn{n}", hidden=True, fine=fine)
    r.lamp(light, WINDOW, 6.5, name=f"Window{n}", style="own")


def leaf_picture(r, at, yaw, w=1.1, h=2.1, mat="door_plank", n=None):
    """A front door that never opens, with its step."""
    with r.at(at, yaw + 90):
        with r.piece(origin=(0, 0, h / 2)):
            r.block((-w / 2, -0.05, 0), (w / 2, 0.02, h), mat, density=(128 / w, 128 / h), offset=(64, 128))
            for x in (-w / 2 - 0.14, w / 2):
                r.block((x, -0.12, 0), (x + 0.14, 0, h + 0.12), "timber")
            r.block((-w / 2 - 0.14, -0.12, h), (w / 2 + 0.14, 0, h + 0.14), "timber")
            r.block((-w / 2 - 0.2, -0.5, -0.4), (w / 2 + 0.2, 0, 0), "lime_worn")
    if n is not None:
        mark(r, (at[0], at[1], at[2] + h / 2), f"Door{n}")


def house(r, x0, x1, y0, y1, z, eaves, ridge, along="y", wall="wall_town", chimney=True, world=True):
    """Walls and a slate roof with its ridge along x or y. Near ones are cut into the world, far
    ones are pieces."""
    how = {"op": "add"} if world else {"detail": True}
    deep = 3.0 if world else 4.0
    lux = 1 if world else 1
    r.box((x0, y0, z - deep), (x1, y1, z + eaves), wall, lux=lux, **how)
    over = 0.45
    if along == "y":
        m = (x0 + x1) / 2
        drop = (ridge - eaves) * over / (x1 - m)
        gable = [(x0 - over, z + eaves - drop), (x1 + over, z + eaves - drop), (m, z + ridge)]
        points = [(x, y, h) for y in (y0 - 0.3, y1 + 0.3) for x, h in gable]
    else:
        m = (y0 + y1) / 2
        drop = (ridge - eaves) * over / (y1 - m)
        gable = [(y0 - over, z + eaves - drop), (y1 + over, z + eaves - drop), (m, z + ridge)]
        points = [(x, y, h) for x in (x0 - 0.3, x1 + 0.3) for y, h in gable]
    r.hull(points, {"wall": wall, "floor": "roof_slate", "ceiling": "timber"}, lux=lux, **how)
    if chimney:
        cx, cy = (x0 + x1) / 2 + (0.9 if along == "y" else (x1 - x0) * 0.3), (y0 + y1) / 2 + ((y1 - y0) * 0.3 if along == "y" else 0.9)
        r.block((cx - 0.35, cy - 0.35, z + eaves), (cx + 0.35, cy + 0.35, z + ridge + 0.7), "brick_old", lux=1)


def mark(r, at, name):
    """A place for r_home.c. Every thing is a seed for the net of ways, so those nobody can
    walk to stand 30 m under the ground, and their first number says so."""
    r.thing("light", (at[0], at[1], at[2] - 30), 0, 3000, name=name)


def street_lamp(r, at, dawn, tall=3.3):
    """An iron post with a green light in a cage of glass."""
    x, y, z = at
    with r.piece(origin=(x, y, z + 2)):
        r.beam((x, y, z), (x, y, z + tall), 0.11, mat="iron_plate")
        r.prism(ring((x, y), 0.24, 6), z + tall, z + tall + 0.06, "iron_plate")
        r.prism(ring((x, y), 0.15, 6), z + tall + 0.06, z + tall + 0.46, "glass" if dawn else "crystal_green", flags=0 if dawn else GLOW)
        r.hull([(*p, z + tall + 0.46) for p in ring((x, y), 0.27, 6)] + [(x, y, z + tall + 0.72)], "iron_plate")
    if not dawn:
        r.lamp((x + (0.35 if x < 0 else -0.35), y, z + tall + 0.1), GREEN, 10.5)
        mark(r, (x, y, z + tall + 0.26), "Green")


def garden_wall(r, x, y0, y1, tall=1.15, mat="lime_worn"):
    """A low wall that follows the hill, cut where the hill bends."""
    stops = [y0, *[y for y, _ in SLOPE if y0 < y < y1], y1]
    for a, b in zip(stops, stops[1:]):
        r.hull(
            [(x + d, y, height(y) + up) for d in (-0.22, 0.22) for y in (a, b) for up in (-0.5, tall)],
            mat,
            op="add",
            lux=1,
        )


def fathers_house(r, dawn):
    """Two low rooms. In the first a bed that nobody will lie in any more."""
    house(r, -5.1, 6.1, -5.1, 10.5, 0, 3.5, 7.0, along="y")
    rooms = {"wall": "plaster_old", "floor": "boards", "ceiling": "boards"}
    with r.zone("Bedroom"):
        r.box((-4.5, -4.5, 0.02), (0.7, 1.5, 2.62), rooms)
    with r.zone("Parlour"):
        r.box((-4.5, 2.1, 0.02), (5.5, 9.9, 2.85), rooms)
    r.doorway((-2.25, 1.8, 0.02), 1.25, 2.08, 0.6, "Inner", mat={"floor": "boards", "wall": "timber", "ceiling": "timber"}, frame=False)
    for y in (1.44, 2.16):
        frame(r, (-2.25, y, 0.02), 1.25, 2.08)
    r.doorway((0.75, 10.2, 0.02), 1.3, 2.16, 0.62, "House_door", door=1, mat={"floor": "lime_worn", "wall": "timber", "ceiling": "timber"}, frame=False)
    frame(r, (0.75, 9.84, 0.02), 1.3, 2.16)
    frame(r, (0.75, 10.56, 0.02), 1.3, 2.16)
    # The window looks south, over the town.
    with r.at((-1.35, -4.8, 0.98), 0):
        r.section([(-0.78, 0), (-0.78, 1.22), (0.78, 1.22), (0.78, 0)], -0.32, 0.32, {"floor": "timber", "wall": "plaster_old", "ceiling": "timber"})
        r.portal([(-0.78, 0, 0), (-0.78, 0, 1.22), (0.78, 0, 1.22), (0.78, 0, 0)], "Window")
        with r.piece(origin=(0, 0, 0.6)):
            for x in (-0.78, -0.035, 0.71):
                r.block((x, -0.03, 0), (x + 0.07, 0.05, 1.22), "timber")
            for z in (0, 0.6, 1.15):
                r.block((-0.78, -0.03, z), (0.78, 0.05, z + 0.07), "timber")
            r.box((-0.78, -0.08, 0), (0.78, 0.08, 1.22), NOTHING, collision="glass bodies")
    beams(r)
    bedroom(r, dawn)
    parlour(r, dawn)


def frame(r, at, w, h):
    """Posts and a lintel of dark wood round an opening."""
    with r.at(at), r.piece(origin=(0, 0, h / 2)):
        for x in (-w / 2 - 0.14, w / 2):
            r.block((x, -0.07, 0), (x + 0.14, 0.07, h), "timber")
        r.block((-w / 2 - 0.2, -0.08, h), (w / 2 + 0.2, 0.08, h + 0.18), "timber")


def beams(r):
    """Under the boards of the loft."""
    for x in (-3.4, -1.9, -0.4):
        r.beam((x, -4.5, 2.52), (x, 1.5, 2.52), 0.17, 0.2)
    for x in (-3.2, -1.2, 0.8, 2.8, 4.6):
        r.beam((x, 2.1, 2.74), (x, 9.9, 2.74), 0.18, 0.22)


def bed(r):
    """Made, flat, the pillow square. The blanket hangs over one side by a hand."""
    with r.piece(origin=(0.1, -3, 0.4)):
        r.block((-0.72, -4.42, 0.26), (0.62, -2.2, 0.36), "timber")
        for x in (-0.72, 0.52):
            for y, h in ((-4.42, 1.05), (-2.3, 0.68)):
                r.block((x, y, 0.02), (x + 0.1, y + 0.1, h), "timber")
        r.block((-0.62, -4.4, 0.55), (0.52, -4.34, 1.0), "timber")
        r.block((-0.62, -2.28, 0.36), (0.52, -2.22, 0.62), "timber")
        r.block((-0.69, -4.32, 0.36), (0.59, -2.32, 0.58), "blanket")
        r.block((-0.735, -3.6, 0.2), (-0.68, -2.34, 0.6), "blanket")
        r.hull([(x, y, z) for x in (-0.42, 0.34) for y, z in ((-4.3, 0.58), (-4.3, 0.74), (-3.9, 0.58), (-3.95, 0.68))], "ceiling_plaster")


def staff(r):
    """It leans in the corner with its head to the wall. r_home.c takes the piece away."""
    with r.piece("Staff", origin=(-4.1, -4.1, 0.9), moves=True):
        r.beam((-3.86, -3.8, 0.02), (-4.16, -4.16, 1.62), 0.055, mat="wood_dark")
        for a in range(4):
            c, s = math.cos(a * math.pi / 2 + 0.4), math.sin(a * math.pi / 2 + 0.4)
            p = np.array((-4.16, -4.16, 1.6))
            q = p + (c * 0.09, s * 0.09, 0.09)
            r.beam(p, q, 0.022, mat="iron_plate")
            r.beam(q, q + (-c * 0.05, -s * 0.05, 0.13), 0.02, mat="iron_plate")
        base = [(*p, 1.63) for p in ring((-4.16, -4.16), 0.035, 5)]
        belt = [(*p, 1.72) for p in ring((-4.16, -4.16), 0.055, 5)]
        r.hull(base + belt + [(-4.17, -4.17, 1.86)], "crystal_green", flags=GLOW)


def bedroom(r, dawn):
    """A table with a candle, a hook, and beside it the clean shape of a coat."""
    bed(r)
    with r.piece(origin=(-1.5, -4.1, 0.5)):
        r.block((-1.95, -4.45, 0.74), (-1.07, -3.86, 0.8), "timber")
        for x in (-1.91, -1.17):
            for y in (-4.41, -3.96):
                r.block((x, y, 0.02), (x + 0.06, y + 0.06, 0.74), "timber")
    r.thing("figure", (-1.7, -4.18, 0.8), 0, 0, 0, name="candlestick")
    r.thing("figure", (-1.27, -4.1, 0.8), 40, 0, 0, name="cup")
    r.thing("figure", (-2.55, -3.6, 0.02), 340, 0, 0, name="chair")
    r.thing("figure", (-1.5, -1.4, 0.02), 12, 0, 0, 90, name="rag_rug")
    # Where the coat hung for forty years the wall has stayed clean.
    with r.piece(origin=(-4.48, -1.4, 1.3)):
        x = -4.485
        r.poly([(x, -1.62, 1.9), (x, -1.18, 1.9), (x, -1.02, 1.66), (x, -0.98, 0.72), (x, -1.82, 0.72), (x, -1.78, 1.66)], "ceiling_plaster")
        r.block((-4.5, -1.7, 1.98), (-4.44, -1.1, 2.08), "timber")
        r.beam((-4.45, -1.4, 2.02), (-4.33, -1.4, 2.05), 0.03, mat="iron_plate")
    if not dawn:
        r.lamp((-1.7, -4.05, 1.32), CANDLE, 6, style=1)
        r.lamp((-3.9, -3.85, 1.75), (0.07, 0.8, 0.34), 5.5, style="own", name="Staff")
        r.lamp((-3.5, -24, 9), (2.6, 3.4, 5.4), 40, style="own", name="Flash", size=0.4)
        staff(r)
    r.lamp((-1.4, -1.2, 2.2), (0.05, 0.055, 0.09), 6)


def parlour(r, dawn):
    """People were here today. The cups have been washed and stand upside down."""
    with r.piece(origin=(1.2, 5.6, 0.5)):
        r.block((0.2, 4.9, 0.78), (2.3, 6.4, 0.86), "timber")
        for x in (0.28, 2.1):
            for y in (4.98, 6.2):
                r.block((x, y, 0.02), (x + 0.12, y + 0.12, 0.78), "timber")
    for i, (x, y) in enumerate(((0.62, 5.2), (0.98, 6.05), (1.5, 5.25), (1.9, 5.95))):
        r.thing("figure", (x, y, 0.86), i * 70, 0, 0, name="cup")
    r.thing("figure", (1.25, 5.6, 0.86), 0, 0, 0, name="teapot")
    for x, y, yaw in ((0.9, 4.5, 84), (1.9, 4.45, 100), (2.75, 5.7, 170), (0.6, 6.95, 275)):
        r.thing("figure", (x, y, 0.02), yaw, 0, 0, name="chair")
    # The stove, nearly out.
    with r.piece(origin=(5, 6, 0.7)):
        r.block((4.55, 5.3, 0.02), (5.5, 6.7, 0.2), "brick_old")
        r.block((4.72, 5.45, 0.2), (5.42, 6.55, 1.05), "iron_plate")
        r.block((4.66, 5.4, 1.05), (5.46, 6.6, 1.12), "iron_plate")
        r.prism(ring((5.12, 6), 0.11, 6), 1.12, 2.85, "iron_plate")
        if not dawn:
            r.poly([(4.71, 5.78, 0.36), (4.71, 5.78, 0.66), (4.71, 6.22, 0.66), (4.71, 6.22, 0.36)][::-1], "lava_crust", GLOW)
    # Beside the door: how tall somebody was, year by year.
    with r.piece(origin=(-0.45, 9.8, 1.0)):
        for i, up in enumerate((0.86, 0.98, 1.09, 1.18, 1.28, 1.36, 1.49, 1.62, 1.7)):
            wide = 0.1 + 0.03 * (i % 3)
            r.poly([(-0.4 - wide, 9.885, up), (-0.4 - wide, 9.885, up + 0.02), (-0.4, 9.885, up + 0.02), (-0.4, 9.885, up)], "black")
    # A shelf with what a miner's keeper keeps.
    with r.piece(origin=(-4.2, 6, 1.5)):
        for z in (1.1, 1.6):
            r.block((-4.5, 4.9, z), (-4.18, 7.1, z + 0.05), "timber")
    for x, y, z, what, yaw in ((-4.32, 5.3, 1.15, "bowl", 0), (-4.32, 5.8, 1.15, "cup", 20), (-4.32, 6.5, 1.15, "lantern", 30), (-4.32, 6.8, 1.65, "book", 80)):
        r.thing("figure", (x, y, z), yaw, 0, 0, name=what)
    r.thing("figure", (-3.6, 3.1, 0.02), 60, 0, 0, name="crate")
    r.thing("figure", (-2.9, 9.4, 0.02), 0, 0, 0, name="pick")
    r.thing("figure", (4.9, 8.9, 0.02), 0, 0, 0, name="bucket")
    if not dawn:
        r.lamp((4.3, 6, 0.8), EMBER, 6, style=2)
        r.lamp((1.2, 5.6, 2.2), (0.16, 0.15, 0.2), 8)
        # The leaf, hung on its east side.
        with r.piece("HouseDoor", origin=(1.38, 10.2, 1.1), moves=True):
            # Centre the painting and put the inside handle opposite the hinge.
            with r.at((0.75, 10.2, 0.03)):
                r.block((-0.64, -0.05, 0), (0.64, 0.05, 2.14), "door_plank", density=(-128 / 1.28, 128 / 2.14), offset=(64, 128))
        r.thing("door", (0.75, 10.2, 1.1), 270, 1, 3, 0, 0, 100, name="HouseDoor", target="DoorOpen")


def street(r, dawn):
    """Four or five fronts. Most people sleep. One does not."""
    lit = {} if not dawn else {"mat": "glass", "flags": 0}
    house(r, 5.7, 13, 15.5, 23, 0.4, 4.6, 8.2, along="x")
    window(r, 0, (5.7, 17.4, 1.5), 180, 1.1, 1.3, (4.6, 17.4, 2.2), dawn)
    leaf_picture(r, (5.7, 20.2, 0.62), 180, mat="door_green", n=0)
    pane(r, (5.7, 18.4, 3.2), 180, 0.9, 0.9, "glass", 0)
    house(r, 6.1, 14.5, 24.6, 34, 1.7, 3.9, 7.8, along="y", wall="plaster_old")
    pane(r, (6.1, 27.2, 2.6), 180, 1.1, 1.2, "glass", 0)
    leaf_picture(r, (6.1, 30, 2.0), 180, n=1)
    house(r, -12, -3.3, 15, 24, 0.5, 4.2, 8.4, along="y", wall="brick_old")
    pane(r, (-3.3, 17.6, 1.7), 0, 1.1, 1.3, "glass", 0)
    leaf_picture(r, (-3.3, 20, 0.8), 0, mat="door_red", n=2)
    window(r, 2, (-3.3, 22.2, 3.0), 0, 0.9, 0.9, (-2.4, 22.2, 3.5), dawn)
    house(r, -13, -3.6, 28, 37, 2.2, 4.4, 8.0, along="x")
    window(r, 3, (-3.6, 30.4, 3.6), 0, 1.2, 1.35, (-2.5, 30.4, 4.2), dawn, watched=True)
    leaf_picture(r, (-3.6, 33.6, 2.7), 0, n=3)
    # Beside and behind the house where one lives.
    house(r, 10, 18, -6, 5, 0, 3.8, 7.4, along="y", wall="plaster_old")
    house(r, -17, -9.5, -3, 7, 0, 4, 7.6, along="y")
    pane(r, (-9.5, 3, 1.2), 0, 1.0, 1.2, **lit)
    if not dawn:
        for at in ((-3.0, 12.6), (5.2, 24.1), (-4.6, 39.2), (1.3, 57.4)):
            street_lamp(r, on(*at), dawn)
    else:
        for at in ((-3.0, 12.6), (5.2, 24.1), (-4.6, 39.2), (1.3, 57.4)):
            street_lamp(r, on(*at), dawn)
    garden_wall(r, 5.6, 35, 61)
    garden_wall(r, -5.4, 38.5, 44)
    garden_wall(r, -5.4, 47.4, 61)
    r.thing("figure", on(4.6, 14.6, 0.05), 0, 0, 0, name="barrel")
    r.thing("figure", on(-2.5, 25.6, 0.05), 30, 0, 0, name="crate")
    r.thing("figure", on(-2.6, 26.6, 0.05), 110, 0, 0, name="crate")


def graves(r, dawn):
    """The town's dead in rows, and one who has no stone yet."""
    garden_wall(r, -24, 40, 60, 0.9)
    for y in (40.2, 59.8):
        for x in (-23.8, -14.6):
            r.box((x, y - 0.22, height(y) - 0.6), (x + 9.2, y + 0.22, height(y) + 0.9), "lime_worn", op="add", lux=1)
    places = [(-21.5, 43), (-18.6, 43.4), (-15.4, 42.9), (-12.4, 43.2), (-21.8, 47), (-18.4, 47.3), (-15.1, 46.9), (-21.3, 51.2), (-18.1, 51), (-14.9, 51.4), (-21.6, 55.4), (-18.3, 55.1), (-11.8, 56.2), (-15, 55.5)]
    for i, (x, y) in enumerate(places):
        with r.at(on(x, y), [4, -7, 2, 11, -3, 6][i % 6]), r.piece(origin=(0, 0, 0.5)):
            tall = 0.75 + 0.13 * (i * 7 % 4)
            w = 0.32 + 0.04 * (i % 3)
            lean = 0.06 * ((i * 5 % 3) - 1)
            front = [(-w, -0.3), (w, -0.3), (w + lean, tall * 0.78), (w * 0.55 + lean, tall), (-w * 0.55 + lean, tall), (-w + lean, tall * 0.78)]
            r.section(front, -0.08, 0.08, "lime_worn", detail=True)
    x, y = -10.2, 49.6
    with r.at(on(x, y)), r.piece(origin=(0, 0, 0.2)):
        rim = [(-0.55, -1.15, -0.12), (0.5, -1.2, -0.12), (0.62, 1.1, 0.12), (-0.5, 1.15, 0.12)]
        r.hull(rim + [(-0.18, -0.75, 0.3), (0.16, -0.7, 0.34), (0.2, 0.7, 0.5), (-0.2, 0.75, 0.46)], "gravel", density=96)
    r.thing("figure", on(x + 0.1, y + 1.5), 200, 0, 0, name="lantern")
    with r.at(on(x + 1.3, y - 0.6)), r.piece(origin=(0, 0, 0.6)):
        r.beam((0, 0, -0.1), (0.1, 0.06, 1.15), 0.045, mat="timber")
        r.beam((0.02, 0.06, 1.15), (0.18, 0.06, 1.15), 0.045, mat="timber")
        r.block((-0.12, -0.02, -0.2), (0.12, 0.01, 0.16), "iron_plate")
    mark(r, on(x, y, 0.4), "Grave")
    if not dawn:
        r.lamp(on(x + 0.1, y + 1.5, 0.55), GREEN, 7, name="GraveLight", style="own")
        mark(r, on(x + 0.1, y + 1.5, 0.32), "Green")
    # A tree that has lost its leaves long before autumn.
    for path, w in (
        ([(0, 0, -0.4), (0.15, 0.1, 1.7), (-0.2, 0.3, 3.3), (0.3, 0.2, 4.9)], 0.42),
        ([(0.1, 0.1, 1.9), (1.3, 0.5, 3.1), (2.2, 0.3, 4.6)], 0.2),
        ([(-0.1, 0.25, 2.8), (-1.3, 0.1, 3.9), (-1.7, -0.4, 5.3)], 0.18),
        ([(0.1, 0.25, 4.1), (0.9, 1, 5.2), (1.0, 1.4, 6.3)], 0.14),
    ):
        with r.at(on(-7.6, 57.2)):
            r.roots(path, w, "bark_sleeve")


def gate(r, dawn):
    """The wall of the mine. Nobody guards it, nobody has to."""
    z = 8
    r.box((-44, 61.2, z - 1), (-4.4, 61.8, z + 3.1), "brick_old", op="add", lux=1)
    r.box((0.4, 61.2, z - 1), (44, 61.8, z + 3.1), "brick_old", op="add", lux=1)
    for x in (-4.4, 0.4):
        with r.piece(origin=(x, 61.5, z + 2)):
            r.block((x - 0.45, 61.02, z - 0.5), (x + 0.45, 61.98, z + 3.9), "lime_worn", lux=1)
            r.block((x - 0.6, 60.87, z + 3.9), (x + 0.6, 62.13, z + 4.15), "lime_worn", lux=1)
    r.beam((-4.0, 61.5, z + 4.6), (0, 61.5, z + 4.6), 0.12, mat="iron_plate")
    for x in (-3.95, -0.05):
        r.beam((x, 61.5, z + 3.8), (x, 61.5, z + 4.6), 0.1, mat="iron_plate")
    with r.piece(origin=(-2, 61.5, z + 5)):
        r.poly([(-2.75, 61.44, z + 4.5), (-2.75, 61.44, z + 6), (-1.25, 61.44, z + 6), (-1.25, 61.44, z + 4.5)], "board_1", density=128 / 1.5, offset=(2.75 * 128 / 1.5, (z + 6) * 128 / 1.5))
        r.block((-2.8, 61.45, z + 4.45), (-1.2, 61.53, z + 6.05), "planks")
    if not dawn:
        r.lamp((-2, 60.4, z + 4.1), (0.5, 0.62, 0.44), 5)
    for name, hinge, side in (("GateWest", -3.95, 1), ("GateEast", -0.05, -1)):
        lo, hi = sorted((hinge, hinge + side * 1.93))
        with r.piece(name, origin=(hinge, 61.5, z + 1.5), moves=True):
            r.poly([(lo, 61.5, z + 0.08), (lo, 61.5, z + 2.95), (hi, 61.5, z + 2.95), (hi, 61.5, z + 0.08)], "gate_iron", BOTH | CLEAR, density=(64, 128 / 2.87), offset=(0, 0))
            for x in (lo, hi - 0.07):
                r.block((x, 61.46, z + 0.06), (x + 0.07, 61.54, z + 3.0), "iron_plate")
            r.block((lo, 61.46, z + 1.45), (hi, 61.54, z + 1.55), "iron_plate")
            # A little wider than the leaf: a sign must not slip through between the two.
            r.box((lo - 0.03, 61.44, z), (hi + 0.03, 61.56, z + 3.1), NOTHING, collision="glass")
        if not dawn:
            r.thing("door", ((lo + hi) / 2, 61.5, z + 1.5), 270, -1, 3, 0, 1, 100 * side, name=name, target="GateOpen")
    if not dawn:
        street_lamp(r, (-6.4, 60.2, height(60.2)), dawn)


def tower(r, dawn):
    """The winding house, and over it the tower with its wheel, black against the sky."""
    z = 8.06
    cx, cy = -2, 88
    walls = "brick_old"
    # Walls round three sides, the front open under a beam.
    r.box((-9, 81, z - 1), (-8.4, 95, z + 5), walls, op="add", lux=1)
    r.box((4.4, 81, z - 1), (5, 95, z + 5), walls, op="add", lux=1)
    r.box((-9, 94.4, z - 1), (5, 95, z + 5), walls, op="add", lux=1)
    r.box((-9, 81, z - 1), (-5.6, 81.6, z + 5), walls, op="add", lux=1)
    r.box((1.6, 81, z - 1), (5, 81.6, z + 5), walls, op="add", lux=1)
    r.box((-14, 81, z - 1.2), (9, 96, z), {"floor": "lime_worn", "wall": "lime_worn"}, op="add", lux=0.7)
    r.beam((-5.8, 81.3, z + 3.9), (1.8, 81.3, z + 3.9), 0.4, 0.5)
    # Half of the roof has gone: rain falls to the cage.
    for x0, x1 in ((-9.3, -5.2), (1.2, 5.3)):
        r.box((x0, 80.6, z + 5), (x1, 95.4, z + 5.25), {"floor": "roof_slate", "ceiling": "planks", "wall": "timber"}, op="add", lux=1)
    for y in (81.3, 85.4, 90.6, 94.7):
        r.beam((-8.8, y, z + 4.85), (4.8, y, z + 4.85), 0.24, 0.3)
    # Four legs that lean, so that the rim of the wheel hangs over the shaft and not its middle.
    top, ox = z + 19, cx - 1.4
    legs = [((cx + sx * 3.1, cy + sy * 3.1), (ox + sx * 1.1, cy + sy * 1.2)) for sx in (-1, 1) for sy in (-1, 1)]

    def leg(k, up):
        """Interpolate a point `up` metres along battered headframe tower leg `k`."""
        (x0, y0), (x1, y1) = legs[k]
        t = up / 19
        return (x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, z + up)

    for k in range(4):
        r.beam(leg(k, 0), leg(k, 19), 0.34)
    for up in (6.5, 12.0, 17.6):
        for a, b in ((0, 1), (1, 3), (3, 2), (2, 0)):
            r.beam(leg(a, up), leg(b, up), 0.2)
    for a, b in ((0, 2), (3, 1)):
        r.beam(leg(a, 6.5), leg(b, 12), 0.14)
        r.beam(leg(b, 12), leg(a, 17.6), 0.12)
    r.beam((cx - 6.8, cy + 2.6, z), leg(0, 17.6), 0.26)
    r.beam((cx - 6.8, cy - 2.6, z), leg(1, 17.6), 0.26)
    hub = np.array((cx - 2.3, cy, top + 0.5))
    for s in (-1, 1):
        r.beam((ox - 1.8, cy + s * 0.55, top + 0.4), (ox + 1.3, cy + s * 0.55, top + 0.1), 0.22)
    with r.piece("HeadWheel", origin=tuple(hub), moves=True):
        n = 14
        rim = [hub + 2.3 * np.array((math.cos(t), 0, math.sin(t))) for t in np.linspace(0, math.tau, n + 1)]
        for a, b in zip(rim, rim[1:]):
            r.beam(a, b, 0.17, 0.2, mat="iron_rust")
        for i in range(5):
            d = 2.22 * np.array((math.cos(math.pi * i / 5), 0, math.sin(math.pi * i / 5)))
            r.beam(hub - d, hub + d, 0.09, mat="iron_rust")
    r.beam((hub[0] - 2.0, cy, top + 1.7), (cx - 5.6, 92.2, z + 2), 0.05, mat="iron_rust")
    # The other gear, at the back: a drum with a rope.
    with r.piece(origin=(cx - 3.6, 92.6, z + 1.2)):
        r.block((-7.2, 91.6, z), (-6.9, 93.6, z + 1.2), "timber")
        r.block((-4.4, 91.6, z), (-4.1, 93.6, z + 1.2), "timber")
        with r.at((-6.9, 92.6, z + 1.25), 90):
            r.section([(math.cos(t) * 0.8, math.sin(t) * 0.8) for t in np.linspace(0, -math.tau, 9)[:-1]], -2.5, 0, "timber", detail=True)
    # The hole, and the cage in it.
    r.box((cx - 1.5, cy - 1.5, z - 9), (cx + 1.5, cy + 1.5, z + 0.01), {"wall": "brick_moss", "floor": "black"}, lux=1)
    for x in (cx - 1.62, cx + 1.5):
        r.block((x, cy - 1.62, z), (x + 0.12, cy + 1.62, z + 0.12), "timber")
    if not dawn:
        cage(r, "Cage", (cx, cy, z))
        r.lamp((cx, cy, z + 1.9), (1.7, 1.05, 0.42), 7.5, name="CageLight", style="own")
        mark(r, (cx, cy, z), "CageMiddle")
    with r.piece("Rope", moves=True, origin=(cx, cy, z + 10)):
        r.beam((cx, cy, z + 2.55), (cx, cy, top + 0.5), 0.05, mat="iron_rust")
    r.rails([(-2, 64, 8.06), (-2, 80.8, 8.06)])
    r.thing("figure", (-2, 70.5, 8.19), 90, 0, 0, 100, 70, name="ore_cart")
    r.thing("figure", (3.8, 77, 8.06), 20, 0, 0, name="ore_cart")
    for x, y, what in ((-7.6, 82.6, "barrel"), (-7.2, 83.9, "crate"), (3.6, 83, "crate"), (3.4, 92.8, "barrel"), (-11.5, 76, "wheel")):
        r.thing("figure", (x, y, z), x * 40, 0, 0, name=what)
    # Heaps that were never carried away.
    for x, y, s in ((-24, 74, 5.5), (18, 82, 7), (22, 70, 4.4), (-20, 90, 6)):
        r.hull([(x + s * math.cos(a), y + s * math.sin(a), 7.5) for a in np.linspace(0, math.tau, 8)[:-1]] + [(x - 0.6, y, 8 + s * 0.62), (x + 1, y + 0.5, 8 + s * 0.55)], "rock_brown_2", op="add", lux=1)
    # A board that has stood here longer than the gate has been shut.
    with r.at((-6.5, 79.2, z), -12), r.piece(origin=(0, 0, 1.2)):
        for x in (-0.62, 0.52):
            r.block((x, 0.02, -0.3), (x + 0.1, 0.12, 2.0), "timber")
        r.block((-0.8, -0.04, 1.0), (0.8, 0.02, 2.2), "planks")
        r.poly([(-0.7, -0.05, 1.0), (-0.7, -0.05, 2.2), (0.7, -0.05, 2.2), (0.7, -0.05, 1.0)], "board_1", density=(128 / 1.4, 128 / 1.2), offset=(64, 2.2 * 128 / 1.2))


def cage(r, name, at):
    """An iron basket on a rope: a floor, a roof, bars on three sides, a lantern."""
    x, y, z = at
    w = 1.25
    with r.piece(name, origin=(x, y, z + 1.2), moves=True):
        r.block((x - w, y - w, z - 0.08), (x + w, y + w, z + 0.05), "iron_plate")
        r.block((x - w, y - w, z + 2.42), (x + w, y + w, z + 2.5), "iron_plate")
        for sx in (-1, 1):
            for sy in (-1, 1):
                px, py = x + sx * (w - 0.05), y + sy * (w - 0.05)
                r.block((px - 0.05, py - 0.05, z), (px + 0.05, py + 0.05, z + 2.45), "iron_rust")
        for sx in (-1, 1):
            q = [(x + sx * w, y - w, z), (x + sx * w, y - w, z + 1.2), (x + sx * w, y + w, z + 1.2), (x + sx * w, y + w, z)]
            r.poly(q, "gate_iron", BOTH | CLEAR, density=(102.4, 53.3), offset=(0, 53.3 * (z + 1.2)))
            r.block((x + sx * w - 0.04, y - w, z + 1.18), (x + sx * w + 0.04, y + w, z + 1.26), "iron_rust")
        q = [(x - w, y + w, z), (x - w, y + w, z + 1.2), (x + w, y + w, z + 1.2), (x + w, y + w, z)]
        r.poly(q, "gate_iron", BOTH | CLEAR, density=(102.4, 53.3), offset=(0, 53.3 * (z + 1.2)))
        r.block((x - w, y + w - 0.04, z + 1.18), (x + w, y + w + 0.04, z + 1.26), "iron_rust")
        r.block((x - 0.03, y - 0.03, z + 2.5), (x + 0.03, y + 0.03, z + 3.0), "iron_rust")
        # What nobody sees keeps one from falling out through the bars.
        for lo, hi in (((-w, -w), (-w + 0.08, w)), ((w - 0.08, -w), (w, w)), ((-w, w - 0.08), (w, w))):
            r.box((x + lo[0], y + lo[1], z), (x + hi[0], y + hi[1], z + 2.4), NOTHING, collision="glass shots bodies")
        # Nor on to the roof.
        r.box((x - w, y - w, z + 2.5), (x + w, y + w, z + 6), NOTHING, collision="glass shots bodies")
    # The fourth side hangs over the opening until somebody is in.
    up = 2.4
    with r.piece(name + "Gate", origin=(x, y - w, z + up + 1.2), moves=True):
        q = [(x - w, y - w, z + up), (x - w, y - w, z + up + 1.2), (x + w, y - w, z + up + 1.2), (x + w, y - w, z + up)]
        r.poly(q, "gate_iron", BOTH | CLEAR, density=(102.4, 53.3), offset=(0, 53.3 * (z + up + 1.2)))
        r.block((x - w, y - w - 0.04, z + up + 1.18), (x + w, y - w + 0.04, z + up + 1.26), "iron_rust")
        r.block((x - w, y - w - 0.04, z + up), (x + w, y - w + 0.04, z + up + 0.1), "iron_rust")
        r.box((x - w, y - w - 0.05, z + up), (x + w, y - w + 0.05, z + up + 2.4), NOTHING, collision="glass shots bodies")


def town(r, dawn):
    """Roofs in the valley, seen from the hill and from the bedroom window."""
    rng = np.random.default_rng(12)
    places = [
        (-30, -34), (-14, -38), (3, -33), (17, -40), (33, -33), (46, -44), (-46, -46), (-26, -52), (-8, -54), (10, -56), (27, -58),
        (42, -64), (-40, -66), (-18, -70), (2, -73), (21, -76), (-30, -82), (-6, -88), (13, -92), (36, -86), (52, -76), (-54, -78),
    ]
    for i, (x, y) in enumerate(places):
        w, d = rng.uniform(5.5, 8.5), rng.uniform(6, 9)
        e = rng.uniform(3.2, 5.6)
        z = height(y - d / 2)
        way = "x" if i % 3 else "y"
        house(r, x - w / 2, x + w / 2, y - d / 2, y + d / 2, z, e, e + rng.uniform(2.6, 4), along=way, chimney=False, world=False, wall=["wall_town", "plaster_old", "brick_old"][i % 3])
        if not dawn and i % 5 != 3:
            # A window or two towards the hill.
            for k in range(1 + i % 2):
                px = x + (k * 2 - 1) * w * 0.22
                with r.piece(origin=(px, y + d / 2 + 0.1, z + 2)):
                    r.poly([(px + 0.55, y + d / 2 + 0.05, z + 1.4), (px + 0.55, y + d / 2 + 0.05, z + 2.8), (px - 0.55, y + d / 2 + 0.05, z + 2.8), (px - 0.55, y + d / 2 + 0.05, z + 1.4)], "window_warm", GLOW, density=(58, 46))
        if not dawn:
            mark(r, (x + w / 2 + 1.5, y + d / 2 + 1, height(y + d / 2) + 3.4), "Green")
            if i % 2 == 0:
                r.lamp((x + w / 2 + 1.5, y + d / 2 + 1, height(y + d / 2) + 3.4), GREEN, 13)
    # The church, with a light in its spire.
    x, y = -4, -64
    z = height(y - 3)
    r.box((x - 2.4, y - 2.4, z - 3), (x + 2.4, y + 2.4, z + 13), "wall_town", detail=True, lux=1)
    r.hull([(x + a * 2.8, y + b * 2.8, z + 13) for a in (-1, 1) for b in (-1, 1)] + [(x, y, z + 23)], "roof_slate", detail=True, lux=1)
    if not dawn:
        mark(r, (x, y + 2.6, z + 11), "Green")


def build(r, dawn=False):
    """The hill at night, or at dawn."""
    r.storeys = {"house": 1.2, "yard": 9.2}
    r.emit("ambient", (0.075, 0.083, 0.13) if dawn else (0.022, 0.026, 0.045))
    r.sections = {"lane": ("x", -1.9)}
    with r.palette("town"):
        outside(r, dawn)
        fathers_house(r, dawn)
        street(r, dawn)
        graves(r, dawn)
        gate(r, dawn)
        edges(r)
        tower(r, dawn)
        town(r, dawn)
    if dawn:
        r.sky((0.4, 0.46, 0.71), ((0.62, -0.72, 0.30), (2.17, 1.35, 0.69)))
        # The same window, without the candle. Cast a long pool across the bed
        # and let the cool reflection reach the doorway at the back of the room.
        r.lamp((-1.37, -4.18, 1.72), (1.83, .96, .41), 7, spot=((.55, 1, -.56), 22, 54))
        r.lamp((-1.52, -3.76, 1.75), (.33, .23, .15), 5)
        r.lamp((-3.56, -1.98, 1.37), (.39, .22, .11), 4)
        r.lamp((-1.41, .75, 1.75), (.15, .27, .51), 4)
        # Open door onto a sunlit lane. The hearth itself has gone cold.
        r.lamp((.6, 9.51, 1.79), (.36, .47, .81), 7, size=.48)
        r.lamp((.19, 8.34, 2.13), (1.93, 1.03, .41), 9, spot=((.43, -1, -.47), 13, 38))
        r.lamp((1.8, 6.08, 2.38), (.35, .25, .16), 5)
        r.lamp((4.36, 6.89, 1.66), (.13, .24, .49), 5)
        r.lamp((-3, 4.8, 1.82), (.15, .21, .34), 5)
        r.lamp((1.63, 12.41, 2.95), (1.16, .58, .25), 7, size=.7)
    else:
        # A break in the clouds to the east. The ironwork still reads in silhouette.
        r.sky((0.13, 0.17, 0.31), ((.86, -.33, .47), (.14, .24, .45)))
        r.lamp((-2.78, .48, 1.91), (.11, .24, .53), 4)
        r.lamp((-2.2, 3.1, 1.7), (.21, .11, .06), 4)
        r.lamp((.15, 5.22, 2.22), (.39, .22, .09), 4)
        r.lamp((1.42, 9.13, 1.68), (.105, .36, .32), 4.5)
        # Reflections on wet stone lead from the last window to the gate.
        for x, y, up, colour, reach in (
            (2.8, 26.8, 4.7, (1.3, 2.1, 4.6), 10),
            (-.4, 35.5, 4.6, (1.5, 3.4, 5.1), 11),
            (1.6, 46, 5.6, (1.8, 3.6, 6.7), 15),
            (-16, 45.2, 3, (.64, 1.49, 2.81), 10),
            (-17.3, 53, 4, (1.11, 1.97, 4.12), 10),
            (-7, 55, 4.5, (1.64, 2.46, 4.83), 11),
            (-1.2, 74, 6, (1.68, 3.21, 5.65), 16),
            (-5.6, 82.3, 3.4, (.63, 1.41, 2.37), 8),
            (.8, 85.6, 3.6, (.49, 1.29, 2.17), 8),
        ):
            r.lamp(on(x, y, up), colour, reach, size=.65)
        # As far from the lane as from the tower, so that a stroke lights both alike.
        r.lamp((-45, 45, 44), (1100, 1400, 1900), 125, style="own", name="Storm", size=2)
    r.glow("window_warm", (0.9, 0.5, 0.16))
    r.glow("crystal_green", (0.1, 0.8, 0.4))
    r.thing("start", (0.05, 0.7, 0.02), 236, 0, name="Bedroom")
    r.thing("start", (-2, 79.4, 8.06), 270, 1, name="Hilltop")
    r.thing("start", (0.5, 12.6, 0.06), 90, 2, name="Lane")
    if not dawn:
        r.thing("goal", (-3.4, -3.4, 0.02), 0, 1, name="ToStaff", target="Taken")
        r.thing("goal", (0.5, 8.6, 0.02), 0, 2, name="ToDoor", target="DoorOpen")
        r.thing("goal", (-2, 59.5, 8), 0, 3, name="ToGate", target="GateOpen")
        r.thing("goal", (-2, 86, 8.06), 0, 4, name="ToCage", target="Ride")
        mark(r, (-3.9, -3.9, 1.72), "StaffHead")
