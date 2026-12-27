"""The shaft: 16 m wide, 112 m deep, brick above, rock below, smooth pale stone nobody cut
further down. Round its wall goes the old stair, from below up, and off it lie the landings of
the five places, each with its own stone and its own light.

The middle of the well is at x = y = 0, the floor of the winding house at z = 0. A landing is a
room behind an arch in the wall, and a bridge of planks leads from it to where the cage stops.

Names for r_shaft.c: the pieces Cage, CageGate, Rope and Lid (what covers the sky at the top),
the gates Gate_mine, Gate_halls, Gate_sea, Gate_wood, Gate_house with their bolts Bolt_mine ...
(shown when they are on this side), the lights Lamp_mine ... and Day.
"""

import math

import numpy as np

from kit import BOTH, CLEAR, FLOW, GLOW, SKY, WATER, ring

NOTHING = {"wall": None, "floor": None, "ceiling": None}
R = 8.0
SIDES = 16
TOP = 7.0
FOOT = -112.0
ROPE_END = -95.0

# name: height, which way it lies, region and entry behind it, its materials, its light.
LANDINGS = {
    "mine": (-26, 270, 2, 2, dict(wall="brick_old", floor="gravel", ceiling="timber"), "timber", (1.5, 0.86, 0.32)),
    "halls": (-50, 90, 3, 3, dict(wall="lime_big", floor="floor_flags", ceiling="ceiling_star"), "lime_trim", (1.45, 1.12, 0.62)),
    "sea": (-74, 180, 4, 0, dict(wall="wave_stone", floor="sand_marble", ceiling="wave_stone"), "shell", (0.42, 1.5, 1.35)),
    "wood": (-74, 0, 5, 0, dict(wall="bark_sleeve", floor="ground_silver", ceiling="ceiling_painted"), "root", (1.05, 0.62, 1.75)),
    "house": (-98, 270, 6, 0, dict(wall="paper_rose", floor="boards", ceiling="ceiling_plaster"), "wainscot", (1.6, 0.72, 0.5)),
}
WALKS = [
    # from height, at angle, to height, how many degrees round (counter-clockwise), steps left out
    (-6.0, 150, -26, 120, (0, 1, 3)),
    (-26, 270, -50, 540, (5, 11)),
    # Whole from the Halls down: one may have to walk between any two of these without RISE.
    (-50, 90, -74, 450, ()),
    (-74, 180, -74, 180, ()),
    (-74, 0, -98, 630, ()),
]


def well(r):
    """Four lengths of the same round hole, and the sky at the top."""
    parts = [(-20, TOP, "brick_old", 32), (-46, -20, "rock_brown", 32), (-78, -46, "rock_rough", 32), (FOOT, -78, "lime_big", 24)]
    with r.zone("Shaft", (0, 0, -30)):
        for lo, hi, mat, density in parts:
            r.prism(ring((0, 0), R, SIDES), lo, hi, {"wall": mat, "floor": "rock_rough", "ceiling": "black"}, lux=2, density=density)
    r.prism(ring((0, 0), 3.4, 8), TOP - 0.01, TOP + 3, {"wall": "brick_old", "ceiling": "sky_dawn", "floor": "black"}, lux=2, density=32)
    r.box((-3.2, -3.2, TOP + 2.99), (3.2, 3.2, TOP + 3.4), "sky_dawn", flags=SKY)
    with r.piece("Lid", origin=(0, 0, TOP + 1), moves=True):
        r.prism(ring((0, 0), 3.38, 8), TOP + 0.6, TOP + 0.9, "planks")
    for z in (3.5,):
        for a in (0, 90):
            with r.at((0, 0, z), a):
                r.beam((-R, -1.9, 0), (R, -1.9, 0), 0.4)
                r.beam((-R, 1.9, 0), (R, 1.9, 0), 0.4)
    # Timber across, here and there, as far as the miners came.
    for i, z in enumerate((-9, -16.5, -33)):
        with r.at((0, 0, z), 25 + 70 * i):
            r.beam((-R, 3.6, 0), (R, 3.6, 0), 0.34, lux=2)
            if i != 1:
                r.beam((-R, 3.6, -2.2), (-2.5, 3.6, 0), 0.2, lux=2)


def spot(angle, radius, z=0.0):
    """A place by the angle it lies at."""
    a = math.radians(angle)
    return (radius * math.cos(a), radius * math.sin(a), z)


def landing(r, name):
    """A room behind an arch, its gate, and the bridge to the cage."""
    z, angle, region, entry, mats, trim, light = LANDINGS[name]
    # Local +y leads away from the well.
    with r.at((0, 0, z), angle - 90):
        with r.zone("L_" + name):
            r.box((-2.6, 8.9, 0), (2.6, 14.2, 4.2), mats)
        r.doorway((0, 8.2, 0), 3.4, 3.7, 1.45, "Arch_" + name, shape="flat" if name in ("mine", "house") else "pointed" if name == "halls" else "round", mat=mats, frame=False)
        r.arch((0, 7.42, 0), 3.4, 3.7, "flat" if name in ("mine", "house") else "pointed" if name == "halls" else "round", mat=trim, stones=8, thickness=0.3)
        # The gate at the far end, with the bolt on the other side.
        r.box((-1.1, 14.19, 0), (1.1, 15.0, 2.7), mats)
        with r.piece("Gate_" + name, origin=(-1.05, 14.35, 1.3), moves=True):
            leaf = {"mine": "door_mine", "halls": "door_order", "sea": "hull_planks", "wood": "door_plank", "house": "door_red"}[name]
            r.block((-1.06, 14.28, 0.0), (1.06, 14.42, 2.66), leaf, density=(128 / 2.12, 128 / 2.66), offset=(64, 128))
        # What lies across it when it can be opened from here; it slides into the jamb.
        with r.piece("Bolt_" + name, origin=(0, 14.24, 1.36), moves=True, hidden=True):
            r.block((-1.0, 14.2, 1.29), (1.09, 14.27, 1.43), "iron_rust")
            r.block((-0.62, 14.13, 1.26), (-0.5, 14.27, 1.46), "iron_plate")
        with r.piece(origin=(0, 14.2, 2)):
            for x in (-1.4, 1.12):
                r.block((x, 14.02, 0), (x + 0.28, 14.2, 2.7), trim)
            r.block((-1.5, 14.0, 2.7), (1.5, 14.2, 3.05), trim)
        r.thing("door", (0, 14.35, 1.3), 90, -1, 3, 1, 2 if name == "halls" else 1, 100, name="Gate_" + name, target="Way_" + name)
        r.thing("exit", (0, 14.7, 0), 90, region, entry, 95, 1, name="Way_" + name)
        r.thing("start", (0, 12.2, 0), 270, {"mine": 2, "halls": 3, "sea": 4, "wood": 5, "house": 6}[name], name="From_" + name)
        r.lamp((-1.9, 10.4, 2.9), tuple(c * 0.63 for c in light), 8, style="own", name="Lamp_" + name)
        # Light returning off the passage beyond the door. A sliver gets as far as
        # the end of the bridge, where the rail stops and the cage should be.
        reflected = {
            "mine": (0.15, 0.62, 0.58),
            "halls": (0.26, 0.51, 1.38),
            "sea": (0.93, 0.56, 0.18),
            "wood": (0.19, 0.84, 0.47),
            "house": (0.45, 0.43, 1.06),
        }[name]
        r.lamp((0.91, 12.97, 1.76), reflected, 5.4)
        r.lamp((-0.6, 2.2, 1.45), tuple(c * 0.67 for c in reflected), 5)
        r.thing("figure", (-2.1, 10.4, 0), 0, 0, 0, name="standing_lamp" if name == "house" else "candlestick" if name == "halls" else "lantern")
        # Planks out to the middle, on two long timbers.
        with r.piece(origin=(0, 5, -0.2)):
            r.block((-1.05, 1.32, -0.1), (1.05, 7.97, 0.0), "planks", lux=1, along=(1, 0, 0))
            for x in (-0.95, 0.75):
                r.block((x, 1.4, -0.34), (x + 0.2, 7.8, -0.1), "timber", lux=1)
        for x in (-1.0, 1.0):
            r.railing((x, 1.5, 0), (x, 5.4, 0), spacing=1.95, height=1.0)
        r.beam((0, 7.8, -3.2), (0, 3.4, -0.3), 0.26, lux=2)
        furnish(r, name)


def furnish(r, name):
    """One thing in each landing that says whose it is."""
    if name == "mine":
        r.thing("figure", (1.7, 10, 0), 200, 0, 0, name="crate")
        r.thing("figure", (1.9, 11.2, 0), 30, 0, 0, name="bucket")
        r.thing("figure", (-1.9, 13.2, 0), 70, 0, 0, name="pick")
        with r.at((2.55, 11.6, 1.2), 90), r.piece(origin=(0, 0, 0.5)):
            r.poly([(-0.6, -0.03, 0), (-0.6, -0.03, 1.2), (0.6, -0.03, 1.2), (0.6, -0.03, 0)], "board_1", density=(128 / 1.2, 128 / 1.2), offset=(64, 0))
    elif name == "halls":
        for x in (-2.0, 2.0):
            r.column((x, 9.5, 0), 4.2, 0.22, 6)
        r.thing("figure", (1.9, 12.6, 0), 180, 0, 0, name="font")
        for i in range(4):
            r.thing("figure", (1.75 + 0.12 * (i % 2), 10.4 + 0.42 * i, 0), i * 40, 0, 0, name="cup")
    elif name == "sea":
        r.thing("figure", (1.9, 12.4, 0), 120, 0, 0, 45, name="giant_shell")
        r.thing("figure", (1.5, 10.2, 0), 250, 0, 0, 22, name="boat")
    elif name == "wood":
        for x, y in ((1.9, 10.2), (2.1, 11.4), (-2.1, 13.0), (1.7, 13.4)):
            r.thing("figure", (x, y, 0), x * 90, 0, 0, name="mushroom" if y > 11 else "fern")
        r.roots([(2.6, 12.4, 0.1), (1.6, 12.0, 0.25), (0.9, 12.6, 0.05)], 0.22)
    else:
        r.thing("figure", (1.95, 12.4, 0), 180, 0, 0, name="chair")
        r.thing("figure", (0, 11.3, 0), 0, 0, 0, name="rag_rug")
        r.thing("figure", (-2.1, 12.8, 0), 40, 0, 0, name="toy_block")


def old_stair(r):
    """Slabs that lean on the wall, each a twelfth of a turn. What has fallen out one jumps."""
    for z0, a0, z1, turn, out in WALKS:
        count = round(turn / 30)
        mat = "lime_worn" if z0 > -60 else "lime_big_2"
        # It begins and ends beside a bridge, level with its planks.
        a0, turn = a0 + 9, turn - 18
        for i in range(count):
            if i in out:
                continue
            a, b = a0 + turn * i / count, a0 + turn * (i + 1) / count
            h = [z0 + (z1 - z0) * t for t in (i / count, (i + 1) / count)]
            inner, outer = 5.7, 8.3
            corner = [spot(a, inner), spot(b, inner), spot(b, outer / math.cos(math.radians(15))), spot(a, outer / math.cos(math.radians(15)))]
            hs = [h[0], h[1], h[1], h[0]]
            points = [(x, y, z) for (x, y, _), z in zip(corner, hs)] + [(x, y, z - 0.42) for (x, y, _), z in zip(corner, hs)]
            m = np.mean(points, axis=0)
            along = (-math.sin(math.radians((a + b) / 2)), math.cos(math.radians((a + b) / 2)), 0)
            r.hull(points, mat, detail=True, lux=1, density=48, along=along)


def veins(r):
    """Green crystal has grown out of the cracks along the stair: light for whoever climbs."""
    for z, angle, size in ((-31, 330, 0.8), (-36.5, 72, 1.1), (-41, 190, 0.7), (-47, 300, 0.9), (-55, 160, 0.9), (-60.5, 262, 1.2), (-64.9, 12, 0.8), (-69.8, 100, 0.8), (-79, 72, 1.0), (-84, 178, 0.8), (-88.5, 292, 1.2), (-94, 50, 0.9)):
        x, y, _ = spot(angle, 7.55)
        with r.at((x, y, z), angle + 90):
            r.crystals((0, 0, -0.3), 4, size)
        r.lamp(spot(angle, 6.7, z + 0.6), (0.14, 0.95, 0.52), 8.5)
        # Each seam lights the next length of stair from the side.
        r.lamp(spot(angle + 24, 4.7, z + 1.6), (0.13, 0.92, 0.94), 12)


def cups(r):
    """The same sign over and over on the wall, more of them the deeper one gets."""
    rng = np.random.default_rng(5)
    for lo, hi, count in ((-8, -4, 2), (-13, -8, 6), (-19, -13, 14), (-30, -19, 26)):
        for _ in range(count):
            side = int(rng.integers(SIDES))
            angle = (side + 0.5) * 360 / SIDES
            z, size = rng.uniform(lo, hi), rng.uniform(0.53, 1.2)
            shift = rng.uniform(-0.9, 0.9)
            d = R * math.cos(math.pi / SIDES) - 0.02
            with r.at(spot(angle, d, z), angle - 90), r.piece(origin=(shift, 0, size / 2)):
                s = size / 2
                r.poly([(shift - s, 0, 0), (shift - s, 0, size), (shift + s, 0, size), (shift + s, 0, 0)], "sign_wake", CLEAR, density=64 / size, offset=(32 - shift * 64 / size, 64), lux=1)


def cage(r, z):
    """The iron basket of home.py, here built at the height where the ride begins."""
    w = 1.25
    with r.piece("Cage", origin=(0, 0, z + 1.2), moves=True):
        r.block((-w, -w, z - 0.08), (w, w, z + 0.05), "iron_plate")
        r.block((-w, -w, z + 2.42), (w, w, z + 2.5), "iron_plate")
        for sx in (-1, 1):
            for sy in (-1, 1):
                px, py = sx * (w - 0.05), sy * (w - 0.05)
                r.block((px - 0.05, py - 0.05, z), (px + 0.05, py + 0.05, z + 2.45), "iron_rust")
        r.block((-0.03, -0.03, z + 2.5), (0.03, 0.03, z + 3.0), "iron_rust")
    # The bars are pieces of their own: they come and go with the landings. Local +x, +y, -x, -y.
    for k, name in enumerate(("East", "North", "West", "South")):
        with r.at((0, 0, 0), 90 * k):
            with r.piece("Bars" + name, origin=(w, 0, z + 1.2), moves=True):
                # As high as a rail; what one does not see goes up to the roof.
                q = [(w, -w, z), (w, -w, z + 1.2), (w, w, z + 1.2), (w, w, z)]
                r.poly(q, "gate_iron", BOTH | CLEAR, density=(102.4, 53.3), offset=(0, 53.3 * (z + 1.2)))
                r.block((w - 0.04, -w, z + 1.18), (w + 0.04, w, z + 1.26), "iron_rust")
                r.box((w - 0.05, -w, z), (w + 0.05, w, z + 2.4), NOTHING, collision="glass")
    # The rope is built hanging down the whole well; it is pushed up through the roof as far as
    # the cage hangs higher. (What lies in the rock is cut away when a region is built.)
    with r.piece("Rope", origin=(0, 0, -40), moves=True):
        r.block((-0.025, -0.025, ROPE_END), (0.025, 0.025, TOP - 0.1), "iron_rust", lux=2)


def water(r):
    """It comes out of a crack under the Workings and never arrives as water."""
    with r.at((0, 0, 0), 38):
        with r.piece(origin=(7.75, 0, -40)):
            r.poly([(7.72, 0.8, -58), (7.72, 0.8, -30), (7.72, -0.8, -30), (7.72, -0.8, -58)], "water", FLOW | GLOW | WATER | BOTH, density=(40, 32), lux=2)
        r.thing("sound", (7, 0, -44), 0, 0, 160, 26, name="Fall")


def foot(r):
    """Where the cage of the first night lies, and what else came down in a hundred years."""
    r.rubble((2.5, 1.5, FOOT), 9, 1.6, "rock_rough")
    r.rubble((-3, -2, FOOT), 8, 1.4, "lime_big")
    for x, y, yaw, what in ((1.2, -2.6, 30, "ore_cart"), (-2.4, 1.9, 120, "wheel"), (3.4, -0.6, 60, "barrel"), (-1.2, -3.8, 10, "crate")):
        r.thing("figure", (x, y, FOOT), yaw, 0, 0, name=what)
    for x, y in ((-4.8, 0.8), (4.4, 3.2), (0.4, 5.1)):
        r.thing("crystal", (x, y, FOOT + 0.5), 0, 2)
    r.lamp((-4.6, 0.8, FOOT + 1.4), (0.2, 1.2, 0.6), 8)
    r.lamp((3.8, 2.6, FOOT + 1.6), (0.2, 1.1, 0.7), 8)
    r.crystals((-5.6, 1.2, FOOT), 5, 1.5)
    r.crystals((5.2, 3.6, FOOT), 5, 1.2)
    # The way back: hands and feet, up to the end of the stair.
    x, y, _ = spot(255, 7.85)
    with r.at((x, y, 0), 255 + 90), r.piece(origin=(0, 0, -105)):
        for s in (-0.3, 0.3):
            r.block((s - 0.04, -0.05, FOOT), (s + 0.04, 0.05, -97.4), "timber", lux=2)
        for z in np.arange(FOOT + 0.4, -97.6, 0.55):
            r.block((-0.3, -0.03, z), (0.3, 0.03, z + 0.07), "timber", lux=2)
    r.thing("climb", (*spot(255, 7.9)[:2], FOOT + 0.2), 75, 45, 1470, name="Ladder")


def build(r):
    """The well first, then what was built into it."""
    r.storeys = {name: at[0] + 1.2 for name, at in LANDINGS.items()}
    r.sections = {"well": ("x", 0.05)}
    r.emit("ambient", (0.036, 0.04, 0.062))
    with r.palette("mine"):
        well(r)
        for name in LANDINGS:
            landing(r, name)
        old_stair(r)
        veins(r)
        cups(r)
        cage(r, 0)
        water(r)
        foot(r)
    r.sky((0, 0, 0))
    r.glow("crystal_green", (0.1, 0.8, 0.4))
    # What falls in from above on the last morning.
    r.lamp((0, 0, TOP + 1.8), (30, 24, 17), 60, style="own", name="Day", size=2)
    # Bands of light make the cross-timbers pass the rider in silhouette.
    for angle, z, tint in (
        (83, -6.1, (0.62, 1.27, 2.52)),
        (302, -12.8, (1.64, 0.63, 0.15)),
        (198, -19.5, (0.85, 0.41, 0.19)),
        (26, -18.5, (0.14, 1.64, 1.82)),
        (134, -29.8, (1.92, 0.73, 0.22)),
        (158, -38.3, (0.21, 1.28, 1.51)),
        (235, -53, (0.49, 0.81, 2.66)),
        (307, -62.3, (0.19, 1.54, 1.33)),
        (120, -91, (0.51, 0.68, 1.79)),
        (80, -106, (0.13, 1.01, 1.32)),
    ):
        r.lamp(spot(angle, 5.6, z), tint, 12)
    # A little of each place's light on the stone about it.
    for name, (z, angle, *_rest, light) in LANDINGS.items():
        r.lamp(spot(angle + 24, 5.6, z + 2.2), tuple(c * 0.75 for c in light), 13)
        r.lamp(spot(angle + 150, 5.4, z - 9), tuple(c * 0.28 for c in light), 14)
    r.lamp((0, 0, 2.6), (0.9, 0.6, 0.3), 9, style=1)
    r.thing("start", (0, 0, 0.05), 90, 0, name="First")
    r.thing("start", (0, 0, FOOT), 90, 9, name="Last")
    for angle, z in ((60, -36.4), (330, -62.0), (140, -90.6), (25, -83.2), (200, -31.6)):
        r.thing("crystal", spot(angle, 6.4, z + 1), 0, 1)
