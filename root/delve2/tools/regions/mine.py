"""The Workings. The stove, the counting window and the turntable are
landmarks on different scales. The same five roads visible from the high
walk can be traced backwards from the floor. Local z=7 is the shaft landing.
"""

import math

from kit import ADD, BOTH, CLEAR, GLOW, WATER, ring

AMBER = (1.68, 0.74, 0.22)
HONEY = (1.52, 1.05, 0.52)
JADE = (0.13, 1.65, 0.81)
GLACIER = (0.21, 0.87, 1.6)
COAL = (1.9, 0.35, 0.078)


def room(
    r, name, x, y, w, d, z, h, wall="brick_old", floor="slate_floor", roof="rock_brown_2", lux=0.85
):
    """A room measured from its south-west floor corner."""
    with r.zone(name):
        r.box(
            (x, y, z),
            (x + w, y + d, z + h),
            dict(wall=wall, floor=floor, ceiling=roof),
            density=32 if lux > 1 else 45 if lux == 1 else 58,
            lux=lux * 1.45,
        )


# Portal numbers are also the indices understood by the door controller.
DOORS = {
    name: i
    for i, name in enumerate(
        (
            "Hut_gate",
            "Wreck",
            "Landing",
            "Pump",
            "Valve",
            "Incline",
            "Return",
            "Mouth",
            "Armoury",
            "Spillway",
        )
    )
}


def cut(r, a, b, w=3, h=3.4, name=None, mat="brick_old_2", floor="gravel", door=-1):
    """Carve a haulage run with a portal across the full graded section."""
    with r.run(a, b) as (length, rise):
        half = w / 2
        r.section(
            [(-half, 0), (-half, h), (half, h), (half, 0)],
            0,
            length,
            dict(wall=mat, floor=floor, ceiling="rock_brown_3"),
            rise=rise,
            density=46,
            lux=1.45,
        )
        if name:
            r.portal(
                [
                    (x, length / 2, z + rise / 2)
                    for x, z in ((-half, 0), (-half, h), (half, h), (half, 0))
                ],
                name,
                DOORS.get(name, door),
            )


def octagon(distance):
    """An octagon with flat north and south faces at the given apothem."""
    return ring((0, 0), distance / math.cos(math.pi / 8), 8, 22.5)


def hall(r):
    """A wide octagonal drum, then two narrowing bands of cut rock."""
    with r.zone("Turning", (6, 1, 1)):
        r.prism(octagon(17), 0, 10, dict(wall="blue_slate", floor="slate_floor"), density=23, lux=2.4)
    for lo, hi, bottom, top in [(10, 14, 17, 12), (14, 16, 12, 5)]:
        r.hull(
            [(*p, z) for z, d in ((lo, bottom), (hi, top)) for p in octagon(d)],
            "blue_slate",
            density=16,
            lux=3.2,
        )
    for i in range(8):
        with r.at((0, 0, 0), i * 45):
            r.prism(
                [(-d * math.tan(math.pi / 8), d) for d in (14, 17)]
                + [(d * math.tan(math.pi / 8), d) for d in (17, 14)],
                6.64,
                7,
                "planks",
                detail=True,
                density=34,
                lux=1.9,
            )
    cut(r, (0, -22, 7), (0, -17, 7), 3.6, 3, "Window")
    cut(r, (17, 0, 7), (24, 0, 7), 3, 3, "High_walk")
    cut(r, (0, 17, 0), (0, 23, 0), 4, 4, "North")
    cut(r, (17, 0, 0), (24, 0, 0), 4, 4, "East")
    cut(r, (0, -17, 0), (0, -22, 0), 4, 4, "South")
    cut(r, (-17, 0, 0), (-23, 0, 0), 4, 4, "West")
    with r.at((0, 0, 0), -45):
        cut(r, (0, 17, 0), (0, 29, 0), 3.6, 4, "Cage_road")
    r.box((-2, -2, -5), (2, 2, 0), "brick_moss")
    r.portal([(-2, -2, -1), (-2, 2, -1), (2, 2, -1), (2, -2, -1)], "Pit")
    # A figure on the table takes its light from the floor under it, and that is down there.
    r.lamp((0, 0, -2.6), (1.3, 3.1, 3.45), 6)
    with r.piece("table", moves=True):
        r.prism(octagon(4.8), -0.23, 0.1, "iron_rust", density=45, lux=1.5)
        r.prism(octagon(4.45), 0.1, 0.16, dict(floor="iron_plate", wall=None, ceiling=None),
                density=34, lux=1.6)
        r.poly(
            [(-1, -4.4, 0.17), (-1, 4.4, 0.17), (1, 4.4, 0.17), (1, -4.4, 0.17)],
            "rail_floor",
            offset=(64, 0),
            density=(64, 35),
            lux=1,
        )


def upper(r):
    """Three routes out of the lamp keeper's hut, all on the landing level."""
    room(r, "Hut", -7, -51, 14, 12, 7, 4.6, "brick_old", "planks")
    r.thing("start", (-4, -48, 7), 53, name="arrival")
    cut(r, (0, -39, 7), (0, -37, 7), 2.4, 3, "Hut_gate")
    room(r, "Haulage", -13, -37, 15, 4, 7, 3.5, "rock_brown", "gravel")
    cut(r, (-11, -33, 7), (-11, -31, 7), 3, 3.5, "Set")
    room(r, "Crosscut", -13, -31, 15, 4, 7, 3.5, "lime_worn", "slate_floor")
    cut(r, (0, -27, 7), (0, -26, 7), 4, 3.5)
    room(r, "Counter", -7, -26, 14, 4, 7, 3.6, "brick_old_3")
    r.portal([(-2, -26, 7), (2, -26, 7), (2, -26, 10.5), (-2, -26, 10.5)], "Counting")
    cut(r, (7, -24, 7), (15, -24, 7), 3, 3, "Head")
    room(r, "Points", 15, -30, 19, 9, 7, 5, "rock_brown", "gravel")
    cut(r, (34, -24, 7), (36, -24, 7), 4, 3.6, "Yard")
    room(r, "Dispatch", 36, -42, 20, 22, 7, 8, "brick_old_2", "gravel", lux=1)
    cut(r, (45, -42, 7), (45, -43, 7), 4, 3.6, "Shunt")
    room(r, "Runaway", 11, -47, 38, 4, 7, 3.6, "brick_old", "gravel", lux=1)
    cut(r, (7, -45, 7), (11, -45, 7), 3, 3, "Wreck")
    cut(r, (22, -47, 7), (22, -50, 7), 2.4, 3, "Meal")
    room(r, "Canteen", 14, -60, 17, 10, 7, 4.5, "brick_moss", "planks")
    cut(r, (22, -60, 7), (22, -64, 7), 2.4, 3, "Landing")
    room(r, "Upper_gate", 17, -72, 10, 8, 7, 6, "rock_brown", "brick_old_2")
    cut(r, (56, -33, 7), (60, -33, 7), 3.4, 3.2, "Repair")
    room(r, "Sidings", 60, -40, 7, 15, 7, 4, "rock_brown_2", "rail_floor")
    cut(r, (61.5, -25, 7), (61.5, -22, 7), 2.4, 3, "Kennel_run")
    room(r, "Workshop", 59, -22, 10, 8, 7, 4.8, "brick_old_3", "planks")
    cut(r, (24, -21, 7), (24, -17, 7), 3.4, 3.2, "Weigh")
    room(r, "Weigh_house", 21, -17, 6, 21, 7, 3.8, "brick_old_3", "planks", lux=1)


def pumps(r):
    """The two wet roads lie to either side of the boilers."""
    cut(r, (-7, -45, 7), (-16, -45, 7), 3, 3, "Kindling")
    room(r, "Boilers", -38, -54, 22, 18, 7, 9, "brick_old_3", "slate_floor", "soot", 1)
    cut(r, (-21, -54, 7), (-21, -57, 7), 3, 3, "Grate")
    room(r, "Coal", -30, -65, 14, 8, 7, 5, "soot", "gravel")
    cut(r, (-28, -36, 7), (-28, -31, 7), 3, 3, "Pump")
    room(r, "Drain", -34, -31, 19, 11, 7, 5, "brick_moss", "brick_old_3")
    cut(r, (-15, -24, 7), (-7, -24, 7), 3.2, 3.4, "Low_bay")
    cut(r, (-34, -25, 7), (-53, -25, -3), 4, 4, "Spillway", "brick_moss")
    room(r, "Sump", -63, -31, 10, 14, -3, 5, "brick_moss", "slate_floor")
    cut(r, (-56, -17, -3), (-56, -12, -3), 3, 3, "Intake")
    room(r, "Still", -62, -12, 14, 10, -3, 5, "rock_brown_3", "floor_flags")
    cut(r, (-55, -2, -3), (-55, 28, -3), 5, 5, "Wind", "lime_worn", "floor_flags")
    r.emit("zone", "Breath", -55, 3, -2)
    r.portal([(-57.5, -1, -3), (-52.5, -1, -3), (-52.5, -1, 2), (-57.5, -1, 2)], "Threshold")
    r.portal(
        [(-57.5, 27.8, -3), (-52.5, 27.8, -3), (-52.5, 27.8, 2), (-57.5, 27.8, 2)],
        "Mouth",
        DOORS["Mouth"],
    )
    r.emit("zone", "Reply", -55, 17, -1)
    room(r, "Latch", -61, 28, 13, 8, -3, 5, "lime_big", "floor_flags")
    cut(r, (-48, 32, -3), (-40, 32, 0), 3, 3.4, "Up")
    room(r, "Switch", -40, 25, 16, 14, 0, 6, "brick_old_2", "gravel")
    cut(r, (-24, 32, 0), (-10, 32, 0), 3.4, 3.5, "Tail")
    room(r, "Trap", -10, 23, 20, 16, 0, 6, "brick_old", "planks", lux=1.5)
    cut(r, (-32, 25, 0), (-32, 9, 0), 3, 3, "Return")
    room(r, "Relief", -37, -8, 14, 17, 0, 6, "brick_moss", "gravel")
    cut(r, (-37, -4, 0), (-46.5, -4, 0), 3, 3, "Valve")
    cut(r, (-45, -5.5, 0), (-45, -19, 7), 3, 3.4, "Belt")
    cut(r, (-45, -19, 7), (-45, -41, 7), 3, 3.4, "Flue")
    cut(r, (-46.5, -42.5, 7), (-38, -42.5, 7), 3, 3.4)
    cut(r, (-60, 36, -3), (-60, 44, -3), 2.8, 3)
    room(r, "Span", -62, 44, 29, 6, -10, 12, "rock_brown_3", "gravel", lux=1)
    for x in (-62, -41):
        r.box((x, 44, -10), (x + 8, 50, -3), "rock_brown", op="add")
    cut(r, (-35, 44, -3), (-35, 39, 0), 3, 3, "Winch")
    r.portal([(-61.4, 41, -3), (-58.6, 41, -3), (-58.6, 41, 0), (-61.4, 41, 0)], "Ledge")


def lower(r):
    """Five radial landings and the buried brick invert below the rails."""
    room(r, "Cage", 18, 18, 12, 14, 0, 13, "rock_brown", "slate_floor", lux=1.5)
    room(r, "Oil", -7, -33, 14, 11, 0, 4, "brick_old_3", "gravel")
    room(r, "Tally", 24, -6, 12, 13, 0, 5, "brick_old_2", "slate_floor", lux=1.5)
    cut(r, (31, -6, 0), (31, -21, 7), 3, 3.5, "Incline")
    r.emit("zone", "Beltway", -45, -9, 3)
    r.emit("zone", "Flue", -45, -18, 8)
    r.emit("zone", "Axle", 0, -3, -4)
    cut(r, (0, -2, -5), (0, -18, -5), 4, 3.5, "Invert", "brick_moss")
    room(r, "Underpass", -6, -28, 12, 10, -5, 3.5, "lime_worn", "floor_flags")
    cut(r, (0, -28, -5), (0, -40, -9), 3.5, 3.5, "Steps", "lime_small", "floor_flags")
    room(r, "Stair", -5, -48, 10, 8, -9, 5, "lime_big", "floor_flags")


BLANK = dict(wall=None, floor=None, ceiling=None)


def incline(r):
    """A sight slot low enough to see the sliding pin from up the slope."""
    with r.piece("Incline", (31, -13.5, 5.25), moves=True):
        # The pin is on the north face. A shot still strikes the leaf in the slot.
        r.block((29.5, -13.6, 3.32), (32.5, -13.4, 7.16), BLANK)
        for lo, hi in [(3.32, 4.53), (5.59, 7.16)]:
            r.block((29.5, -13.6, lo), (32.5, -13.4, hi), "iron_plate", lux=0.6)
        for x in (29.5, 32.03):
            r.block((x, -13.6, 4.53), (x + 0.47, -13.4, 5.59), "iron_rust")
        for x in (30.34, 31.67):
            r.block((x - 0.09, -13.46, 4.45), (x + 0.09, -13.13, 5.58), "wood_dark")
        r.block((29.84, -13.15, 4.87), (32.55, -12.94, 5.09), "gold_leaf", lux=0.45)
        r.block((31.32, -13.12, 4.91), (31.46, -12.89, 5.64), "iron_rust")
        r.block((31.21, -13.18, 5.5), (31.56, -12.81, 5.7), "gold_leaf")
    r.thing("door", (31, -13.5, 3.5), 90, DOORS["Incline"], 0, 2, 1, name="Incline")


def cable(r, target, path):
    """Suspended copper rope with insulators. @NN marks the matching
    signal lamp for mine_draw. Split at jambs so both rooms see the run.
    Crossed ribbons keep the cable visible from underneath without adding
    a solid edge to catch a shoulder or divert a shot.
    """
    if len(path) > 100:
        raise ValueError(f"cable to {target} needs {len(path)} junctions, maximum is 100")
    for i, p in enumerate(path):
        with r.piece(f"@{i:02}{target}", p):
            with r.at(p):
                for yaw in (0, 90):
                    with r.at((0, 0, 0), yaw):
                        r.poly([(-0.19, 0, 0), (0, 0, 0.22), (0.19, 0, 0), (0, 0, -0.22)],
                               "iron_rust", BOTH, lux=1)
            if not i:
                continue
            a, b = path[i-1], p
            dx, dy, dz = (v - u for u, v in zip(a, b))
            yaw = math.degrees(math.atan2(-dx, dy))
            with r.at(a, yaw):
                length = math.hypot(dx, dy)
                # Edge-on to the wall and edge-on to the ceiling.
                r.poly([(-0.045, 0, 0), (0.045, 0, 0), (0.045, length, dz), (-0.045, length, dz)],
                       "gold_leaf", BOTH, density=45, lux=1)
                if length > 0.1:
                    r.poly([(0, 0, -0.05), (0, 0, 0.05), (0, length, dz+0.05), (0, length, dz-0.05)],
                           "gold_leaf", BOTH, density=45, lux=1)


def tackle(r):
    """The crash pulls one line through the hut and over both bends to
    the outer grate. The shorter line from the spindle ends at the inner leaf.
    """
    cable(r, "grille", [
        (43.35, -42.3, 9.68), (43.35, -46.26, 9.68), (39, -46.26, 8.35), (37, -46.26, 9.5), (27, -46.26, 9.5), (18, -46.26, 9.5),
        (10.7, -46.26, 9.5), (10.45, -46.26, 7.3), (9.6, -46.26, 8.8),
        (7.32, -46.26, 9.37), (6.63, -46.26, 9.65), (0.85, -46.26, 9.7),
        (0.85, -39.5, 9.7), (0.85, -37.56, 9.7), (0.85, -35.82, 9.7), (-6, -35.82, 9.7),
        (-11.87, -35.82, 9.7), (-11.87, -32, 9.7), (-11.87, -28.1, 9.7),
        (-6, -28.1, 9.7), (-1.14, -28.1, 9.7), (-1.14, -25.15, 9.7),
        (-6.5, -25.15, 9.7), (-10, -25.15, 9.7), (-15.5, -25.15, 9.7),
        (-21, -25.15, 9.7), (-28, -25.15, 10.4), (-28, -30.76, 10.18),
    ])
    cable(r, "Pump", [(-25, -29.18, 8.59), (-25, -29.18, 9.56),
                      (-27.2, -29.18, 9.56), (-27.2, -31.58, 9.56), (-27.2, -33.26, 9.56)])
    cable(r, "Spillway", [(-28.65, -44.28, 9.16), (-29, -43.65, 10.7), (-29, -36.43, 9.66),
                          (-29, -34, 9.66), (-29, -31.23, 9.66), (-30.2, -26.4, 10.52),
                          (-33.57, -26.4, 10.52), (-38, -26.4, 8.26), (-43.1, -26.4, 5.25)])
    cable(r, "service", [(-60.56, -24.9, -1.2), (-61.86, -24.9, 0.13), (-62.57, -24.9, -0.44)])
    cable(r, "Incline", [(31.79, -12.78, 5.28), (32.17, -11, 5.18), (32.17, -6.33, 2.89),
                         (32.17, 0.62, 2.89), (25, 0.62, 2.89), (20, 0.62, 2.89), (16.46, 0.62, 2.89)])
    cable(r, "tip", [(53, -32.06, 9.65), (57, -32.06, 9.65), (60.42, -32.06, 9.65),
                     (60.72, -26.35, 9.65), (60.72, -23.6, 9.65), (60.72, -19.16, 9.64),
                     (61.46, -19.16, 8.24)])
    # Light the roof and floor when the shutter falls. The three pools
    # share a circuit but each can flicker with the wave under it.
    for i, x in enumerate((-8.6, -15.65, -26.2)):
        r.lamp((x, -24.2, 9.43), (0.22, 6.2, 8.1), 9, name=f"wash{i}", style="own")
    for i, (x, y, z) in enumerate(((-8.1, -24, 10.33), (-28, -30.36, 11.91))):
        with r.at((x, y, z)), r.piece(f"shuttle{i}", (0, 0, 0), moves=True, hidden=True):
            for yaw in (0, 90):
                with r.at((0, 0, 0), yaw):
                    r.poly([(-0.09, 0, 0), (0.09, 0, 0), (0.09, 0, -1.03), (-0.09, 0, -1.03)],
                           "chain", BOTH | CLEAR)
                    r.poly([(-0.18, 0, -1.55), (0.18, 0, -1.55), (0.18, 0, -1), (-0.18, 0, -1)],
                           "crystal_green", BOTH | GLOW)
                    for h in (-1.61, -1.01):
                        r.poly([(-0.28, 0,h), (0.28, 0,h), (0.28, 0,h+0.12), (-0.28, 0,h+0.12)],
                               "iron_rust", BOTH)
    # The first low socket hangs just beside the cart.
    r.lamp((38.6, -45.4, 8.87), (0.34, 2.96, 2.45), 6)
    r.lamp((59, -32.3, 9.2), (1.83, 0.62, 0.11), 6)
    r.lamp((62.6, -22, 9), (0.15, 1.44, 1.67), 5)


def signals(r):
    """Footing, barriers and landmarks for the two ways down."""
    # Continue the grade under both lips. A shoe sliding against the
    # edge must still have support when it crosses the world cell seam.
    with r.piece(origin=(31, -18, 5.8)):
        r.ramp((31, -21, 6.99), (31, -6, -0.01), width=3.14, mat=BLANK, thickness=0.84)
    # Early arrivals can cross the floor to the pin, but cannot reach
    # the back of the pump or the countersign from the wrong direction.
    for name, x, y, yaw in (("northbar", 0, 18, 0), ("westbar", -18, 0, 90)):
        with r.at((x, y, 0), yaw), r.piece(name, (0, 0, 2), moves=True):
            panel(r, (0, 0, 0), -90, "gate_iron", 4, 4, BOTH | CLEAR)
            r.block((-2, -0.08, 0), (2, 0.08, 4), BLANK)
    r.lamp((30.65, -12.46, 5.25), (2.98, 1.34, 0.18), 4)
    r.lamp((30, -15.1, 5.46), (0.28, 0.74, 0.92), 5)
    r.lamp((30.9, -4.65, 2.1), (3.58, 1.59, 0.24), 7)
    r.lamp((21, 0, 2.9), (3.54, 1.5, 0.24), 8)
    # A warm spill behind, a low green crawl straight on, and a high
    # blue arch which repeats at both elbows of the main road.
    r.lamp((0.29, -36.45, 8.85), (2.88, 0.66, 0.08), 5.8)
    r.lamp((-11.1, -28.65, 9.16), (0.31, 2.4, 4.2), 8.5)
    r.lamp((0.35, -28.38, 8.98), (0.14, 2.18, 3.8), 8.6)
    for x, y, yaw in [(-11, -33.25, 0), (-9.56, -29, -90), (0, -26.85, 0)]:
        with r.at((x, y, 7), yaw), r.piece(origin=(0, 0, 2)):
            for side in (-1, 1):
                a = 1.37 * side
                r.beam((a, 0, 2.04), (side * 0.38, 0, 3.33), 0.22, mat="timber")
                r.beam((a, 0, 2.25), (side * 0.47, 0, 3.43), 0.096, mat="crystal_green", flags=GLOW)
    # The sleepers carry a pair of polished strips that visibly turn
    # at each elbow. The broken ties of the crawl never get a shine.
    bends = [(-3, -35), (-10, -35), (-10.7, -34.7), (-11, -34),
             (-11, -30), (-10.7, -29.3), (-10, -29), (-1, -29),
             (-0.3, -28.7), (0, -28), (0, -25.6)]
    for a, b in zip(bends, bends[1:]):
        with r.run((*a, 7.068), (*b, 7.068)) as (length, _):
            for x in (-0.36, 0.36):
                r.poly([(x-0.036, -0.15, 0), (x-0.036, length+0.15, 0),
                        (x+0.036, length+0.15, 0), (x+0.036, -0.15, 0)],
                       "crystal_green", BOTH | GLOW, density=40, lux=1)
    # Broken ties sunk crosswise into the gravel at the crawl.
    for i in range(3):
        with r.at((-12.4 + 0.34 * i, -35, 7), i * 9 - 12):
            r.block((-0.09, -0.95, 0), (0.09, 0.68 + i * 0.17, 0.12), "wood_dark")


def build(r):
    """Keep the excavation order separate from fixtures and game marks."""
    r.emit("ambient", 0.09, 0.095, 0.145)
    r.storeys = {"upper": 8, "table": 1, "sump": -2, "bottom": -8}
    r.sections = {"long": ("x", 0), "east": ("y", 0)}
    with r.palette("mine"):
        hall(r)
        upper(r)
        pumps(r)
        lower(r)
        turning(r)
        quarters(r)
        haulage(r)
        dispatch(r)
        canteen(r)
        boilers(r)
        drainage(r)
        breath(r)
        bypass(r)
        service(r)
        cage(r)
        old_stair(r)
        route(r)
        fittings(r)
        signals(r)
        tackle(r)
        # Append the scenery so every existing piece keeps its number.
        with r.piece(origin=(0, 0, 11)):
            vault(r)
        # Keep the keeper's short lines last so existing save slots stay put.
        for i, reach in enumerate((425, 340, 380), 1):
            r.thing("talk", (2.24, -42, 7.7), 0, i, reach, name=f"words{i}")


def rail(r, a, b, width=2):
    """Inlay a single length of paired tracks between two floor points."""
    with r.run(a, b) as (length, rise):
        w = width / 2
        r.poly(
            [(-w, 0, 0.05), (-w, length, rise + 0.05), (w, length, rise + 0.05), (w, 0, 0.05)],
            "rail_floor",
            offset=(64, 0),
            density=(64, 35),
            lux=1,
        )


def shard(r, p, height, lean=0.2):
    """A long irregular blade of crystal that tapers to an oblique tip."""
    with r.at(p):
        w = height * 0.13
        r.hull(
            [(*v, 0) for v in ring((0, 0), w, 4, 15)]
            + [(*v, height * 0.74) for v in ring((lean * 0.7, 0), w * 0.77, 4, 15)]
            + [(lean, 0, height)],
            "crystal_green",
            detail=True,
            flags=GLOW,
            lux=1,
        )


def vault(r):
    """Blue slate in the cold of the mountain. Ribs come together above
    the load and arch over the old headings in the vault. Each extra rib
    is a single soffit, seen from below, with no new solid overhead.
    """
    for i in range(8):
        with r.at((0, 0, 0), i * 45):
            # Light the drum under the gallery separately from its roof.
            r.lamp((-2, 12, 4.5), (1.15, 2.65, 6.2), 18, spot=((0, 1, 0), 39, 84))
            r.lamp((2, 10, 9), (1.35, 2.35, 5.6), 19, spot=((0, 1, .5), 33, 81))
            r.poly([(-.36, 16.8, 9.85), (-.36, 4.8, 15.55),
                    (.36, 4.8, 15.55), (.36, 16.8, 9.85)],
                   "timber", lux=3, density=28)
            # A horizontal tie catches the light below the broken rock.
            r.poly([(-5.1, 12, 13.25), (-5.1, 12, 13.8),
                    (5.1, 12, 13.8), (5.1, 12, 13.25)],
                   "timber", BOTH, lux=3, density=24)
            if i in (1, 3, 5, 7):
                # Two mouths sit on the gallery. The higher pair
                # peek over little platforms behind the roof ties.
                high = i in (1, 5)
                bottom = (-2.6, 13, 9.4) if high else (-2.6, 16.85, 7)
                rise = 3.6 if high else 3
                w = 2.65
                with r.at(bottom):
                    r.poly([(-w, 0, 0), (-w, 0, rise), (w, 0, rise), (w, 0, 0)],
                           "high_heading", CLEAR | GLOW, lux=3,
                           density=(64/w, 128/rise), offset=(64, 128))
                    if high:
                        r.poly([(-w, 0, .8), (-w, 3.1, .8), (w, 3.1, .8), (w, 0, .8)],
                               "planks", BOTH, lux=3, density=20)
                    r.lamp((0, -1.8, rise/2), (7.5, 2.7, .5), 8)
    # A cold shaft through the stays, and a knife of warm light across the
    # metal to separate the bands from the dark timber behind them.
    r.lamp((.2, .4, 15.5), (17, 24, 34), 23, spot=((0, 0, -1), 16, 25), size=.28)
    r.lamp((-2, -2, 11.9), (6, 3.3, 1.3), 7)
    # Four narrow pools leave the octagonal footprint under the load dark.
    for yaw in range(0, 360, 90):
        with r.at((0, 0, 0), yaw):
            r.lamp((0, 2.4, 9.6), (1.25, .66, .2), 5, spot=((0, -1, 0), 20, 65))
            r.lamp((0, 3.6, 5.3), (8.7, 10.1, 12.4), 10, spot=((0, 0, -1), 15, 30))
    with r.at((0, 0, 15.9), 13):
        r.poly([(-2.6, 0, -6), (-1.4, 0, 0), (1.4, 0, 0), (2.6, 0, -6)],
               "light_ray", BOTH | ADD | GLOW, lux=3, density=(24, 21), offset=(64, 0))
        r.poly([(-2.3, -.4, -5), (-2.3, -.4, 0), (2.3, -.4, 0), (2.3, -.4, -5)],
               "ore_dust", BOTH | CLEAR | GLOW, lux=3, density=(128/4.6, 128/5), offset=(64, 0))


# The collision planes still follow the full beams. The sides toward
# the roof and the stub ends read as less than a pixel from the floor.
HIDDEN = dict(wall=None, floor=None, ceiling=None)


def turning(r):
    """Four stays hold the brass cage above the illuminated ore roads."""
    r.glow("crystal_green", (0.05, 0.65, 0.27))
    for yaw in (0, 90, 180, 270, -45):
        with r.at((0, 0, 0), yaw):
            rail(r, (0, 4.85, 0), (0, 17.5, 0))
            # A polished head over the sleeper inlay. Keep the low body
            # for the wheels but omit the ten narrow web and end faces.
            with r.piece(origin=(0, 11, 0.12)):
                for x in (-0.5, 0.5):
                    r.block(
                        (x - 0.055, 4.86, 0.05),
                        (x + 0.055, 17, 0.145),
                        dict(floor="iron_plate", wall=None, ceiling=None),
                        density=26,
                        lux=2.5,
                    )
            r.lamp((0, 18.3, 2.25), (5.4, 2, 0.45) if yaw != -45 else (1.4, 3.6, 5), 10)
            with r.piece(origin=(0, 16.4, 2)):
                for x in (-2.26, 1.94):
                    r.block((x, 16.32, 0), (x + 0.32, 16.98, 4.25),
                            dict(wall="timber", floor=None, ceiling=None), density=41, lux=1.6)
                r.block((-2.48, 16.25, 4.25), (2.48, 16.95, 4.68), "timber", density=41, lux=1.6)
    for i in range(8):
        with r.at((0, 0, 0), i * 45):
            # The timber catches a walk but a jump clears it.
            with r.piece(origin=(0, 14.2, 7.5)):
                r.box(
                    (-5.85, 14, 7),
                    (5.85, 14.08, 7.86),
                    dict(wall=None, floor=None, ceiling=None),
                    collision="bodies",
                )
                # At this distance the rail and straps read as a single
                # silhouette. The body guard already covers both sides.
                r.poly(
                    [(-5.85, 14.04, 7.72), (-5.85, 14.04, 7.86),
                     (5.85, 14.04, 7.86), (5.85, 14.04, 7.72)],
                    "timber", BOTH, density=43, lux=1.55,
                )
                for x in (-5.6, 0):
                    r.poly(
                        [(x - 0.08, 14.06, 7), (x - 0.08, 14.06, 7.72),
                         (x + 0.08, 14.06, 7.72), (x + 0.08, 14.06, 7)],
                        "iron_rust", BOTH, lux=1,
                    )
            with r.piece(origin=(5, 14.55, 3)):
                r.block((4.6, 13.8, 0), (5.34, 14.7, 6.6),
                        dict(wall="brick_old_3", floor=None, ceiling=None), density=43, lux=1.5)
                r.beam((4.9, 14.3, 4.6), (2.8, 14.3, 6.65), .26, mat=HIDDEN)
                r.poly([(5.07, 14.3, 4.6), (4.73, 14.3, 4.6),
                        (2.63, 14.3, 6.65), (2.97, 14.3, 6.65)],
                       "timber", BOTH, density=32, lux=2, along=(-1, 0, 1))
                r.block((4.3, 13.55, 5.9), (5.64, 14.95, 6.64),
                        dict(wall="timber", floor=None, ceiling="timber"), lux=1)
            if i in (0, 1, 7, 2, 6):
                r.lamp((3.7, 13, 2.5), (0.48, 4.9, 2.85), 13)
                shard(r, (4.2, 13.35, 0), 3.45, -0.9)
                if i % 2:
                    shard(r, (3.7, 13.4, 0), 1.8, -1.2)
            if i % 2 == 0:
                r.lamp((3, 15, 8.65), (4.2, 1.9, 0.5), 9)
            if i in (1, 3, 5, 7):
                r.beam((0, 16.75, 10), (0, 4.9, 15.8), 0.46, 0.55, HIDDEN)
    with r.piece("crown", origin=(0, 0, 10)):
        for height, radius, mat in [
            (8.65, 0.72, "iron_plate"),
            (8.88, 1.15, "iron_rust"),
            (9.12, 1.43, "iron_plate"),
            (9.4, 1.14, "glass"),
            (10.65, 1.56, "iron_rust"),
            (10.87, 0.76, "iron_plate"),
        ]:
            # One brass panel per facet. Keep the dark glass responsive
            # to the lamp. Its rivets alone catch the light from above.
            if mat == "glass":
                r.prism(octagon(radius), height, height + 1.25, "load_band", lux=1,
                        density=(32/(radius*math.tan(math.pi/8)), 128/1.25),
                        offset=(32, (height + 1.25)*128/1.25))
                continue
            # Two wide rims and the underside are visible from the walk.
            skin = dict(wall=mat if height in (8.88, 9.12, 10.65) else None, floor=None,
                        ceiling=mat if height in (8.65, 9.12, 10.65) else None)
            r.prism(octagon(radius), height, height + 0.22,
                    skin, density=28, lux=2)
        for yaw in (0, 90, 180, 270):
            with r.at((0, 0, 0), yaw):
                # The painted brass frame already has an upright at each joint.
                r.beam((0, 1.18, 9.3), (0, 1.18, 10.73), .15, mat=HIDDEN)
                r.beam((0, 1, 10.8), (0, 6, 15.4), .14, mat=HIDDEN)
                r.poly([(-.08, 1, 10.8), (-.08, 6, 15.4),
                        (.08, 6, 15.4), (.08, 1, 10.8)],
                       "iron_rust", BOTH, density=24, lux=2.75)
                # A cross section keeps the stay visible end-on.
                r.poly([(0, 1, 10.69), (0, 1, 10.91), (0, 6, 15.51), (0, 6, 15.29)],
                       "iron_rust", BOTH, density=24, lux=2.75)
    r.lamp((0, 0, 8.5), HONEY, 18, name="crown", style="own", size=0.8)
    r.lamp((-1, 1, 13), (.55, 1.2, 2.25), 18)
    r.lamp((-3.8, 0.9, 2.2), (0.48, 4.9, 2.85), 13)
    r.lamp((3.4, -1, 1.8), (1.8, 4.7, 3.9), 14)
    r.lamp((0, 6, 3), (1.1, 2.8, 1.8), 13)
    r.lamp((0, -9, 1.8), (0.6, 2.7, 1.5), 13)
    r.lamp((0.86, -17.4, 8.55), (0.86, 0.36, 0.08), 4)

    # Carry the green light along the ore roads below the walk.
    for x in (-9, 9):
        r.lamp((x, 7, 4), (0.31, 2.4, 1.3), 14)
    r.lamp((0, 13, 4.5), (5.1, 1.73, 0.27), 12)
    r.lamp((0, 1, 4.4), (.55, 1.5, 1.45), 11)
    r.lamp((0, -14.4, 9.5), (1.4, 0.51, 0.18), 5)
    r.lamp((0, -2, 10), (0.05, 0.18, 0.25), 6)


def panel(r, p, yaw, mat, w, h, flags=0):
    """One full picture, measured from the middle of the bottom edge."""
    with r.at(p, yaw + 90):
        a = w / 2
        r.poly(
            [(-a, 0, 0), (-a, 0, h), (a, 0, h), (a, 0, 0)],
            mat,
            flags=flags,
            density=(128 / w, 128 / h),
            offset=(64, 128),
            lux=0.55,
        )


def door(r, name, p, yaw, w, h, lock=2, mat="door_mine", mode=0, target=None):
    """A full door leaf at its numbered cut, yaw toward the bolt."""
    with r.at(p, yaw + 90):
        with r.piece(name, origin=(0, 0, h / 2), moves=True):
            r.block(
                (-w / 2, -0.1, -0.03),
                (w / 2, 0.1, h + 0.03),
                mat,
                density=(128 / w, 128 / h),
                offset=(64, 128),
                lux=0.67,
            )
    r.thing(
        "door", p, yaw, DOORS[name], mode, lock, int(mat != "door_mine"), name=name, target=target
    )


def prop(r, name, p, yaw=0, radius=0, size=100):
    """A figure still at the first pose, with optional round collision."""
    r.thing("figure", p, yaw, 0, 0, size, radius, name=name)


def lamp(r, name, p, on=False, colour=AMBER, reach=9, model=1, trigger=0, target=None):
    """One independently addressable pool and the object that lights it."""
    r.lamp(p, colour, reach, style="own", name=name)
    r.thing("lamp", p, 0, model, int(on), trigger, name=name, target=target)


def lintel(r, p, yaw, w, h, mat="timber", t=0.27):
    """A pair of uprights under one long beam. The given width stays clear."""
    with r.at(p, yaw):
        with r.piece(origin=(0, 0, h / 2)):
            for x in (-w / 2 - t, w / 2):
                r.block((x, -t / 2, 0), (x + t, t / 2, h), mat, lux=1)
            r.beam((-w / 2 - t, 0, h + t / 2), (w / 2 + t, 0, h + t / 2), t, mat=mat, lux=1)


def quarters(r):
    """A stove built into the north wall, seats, hooks and a row of tally cups."""
    r.thing("bed", (-5.8, -48, 7), 0, 1, name="first")
    prop(r, "cot", (-5.8, -41.5, 7), 0, 44)
    prop(r, "coat_hook", (-3, -50.74, 7), 90)
    prop(r, "coat_hook", (-1.6, -50.74, 7), 90)
    prop(r, "pick", (4.3, -50.4, 7), 154)
    prop(r, "bucket", (1.7, -40.1, 7))
    prop(r, "bench", (5.77, -44, 7), 180, 33)
    prop(r, "rag_rug", (-2, -46, 7.02), -14, 0, 150)
    for y in (-49, -44, -40):
        with r.piece(origin=(0, y, 11)):
            r.beam((-7, y, 11.28), (7, y, 11.28), 0.48, mat="timber", lux=1)
            for s in (-1, 1):
                r.beam((6.95 * s, y, 9.64), (5.1 * s, y, 11.2), 0.27, lux=1)
    with r.piece(origin=(3.85, -40, 8.3)):
        r.block((2.3, -40.95, 7), (5.5, -39, 7.24), "slate_floor")
        r.block((2.56, -40.26, 7.24), (5.24, -39, 9.34), "brick_old_3")
        r.block((2.36, -40.49, 9.32), (5.48, -39, 9.6), "wood_dark")
        r.block((3.26, -39.98, 9.6), (4.55, -39, 11.6), "brick_old_2")
        r.block((2.97, -40.38, 7.24), (4.83, -40.26, 8.71), "soot")
        r.block((3.2, -40.44, 7.26), (4.6, -40.4, 8.23), "lava_crust", flags=GLOW)
        for x in (3.27, 3.66, 4.05, 4.44):
            r.block((x, -40.54, 7.24), (x + 0.07, -40.44, 7.94), "iron_plate")
    # Repeated incisions in the plaster above the two beds.
    with r.piece(origin=(-6.94, -48, 8.6)):
        for i in range(11):
            y = -49.8 + 0.37 * i
            z = 8.45 + 0.08 * math.sin(i * 4)
            for a, b in (((0, 0.2), (0, 0)), ((0, 0), (0.21, 0)), ((0.21, 0), (0.21, 0.23))):
                r.beam(
                    (-6.965, y + a[0], z + a[1]),
                    (-6.965, y + b[0], z + b[1]),
                    0.035,
                    mat="lime_trim",
                    lux=1,
                )
    r.thing("beast", (2.24, -42, 7), 222, 19, name="keeper")
    r.thing("room", (0, -46, 7), 0, 1)
    r.thing("sound", (3.9, -40.65, 7.8), 0, 3, 132, 9)
    r.thing("title", (-3.4, -47, 7), name="Workings")
    r.lamp((3.95, -41.17, 8.1), (2.8, 0.79, 0.14), 6.5, size=0.55)
    r.lamp((3.1, -42.7, 8.9), (0.6, 0.18, 0.05), 4)
    lamp(r, "bedside", (-5.9, -48.8, 8.23), True, (0.76, 0.45, 0.17), 5)
    r.lamp((-0.76, -40.24, 9.32), (2.9, 0.62, 0.09), 6)
    r.lamp((-6.2, -43.9, 8.3), (0.07, 0.33, 0.31), 4)
    lintel(r, (0, -39.3, 7), 0, 2.48, 3)
    door(r, "Hut_gate", (0, -38, 7), -90, 2.4, 3, 0, target="out")
    r.thing("hint", (0, -41, 7), 0, 0, 240)
    rail(r, (6.98, -45, 7), (8.96, -45, 7))


def haulage(r):
    """A hook seen through the jamb and successive pools with dark gaps."""
    r.block((-2.12, -33.29, 7), (1.82, -33.01, 10.45), "lime_worn")
    r.thing("sign", (0, -33.34, 8.55), -90, 0, 140, 0, name="hook")
    r.lamp((0, -34.25, 8.65), (0.3, 1.16, 1.98), 3.65)
    r.thing("hint", (-1, -35, 7), 0, 1, 140)
    r.thing("sound", (-10, -35, 7.1), 0, 7, 100, 8)
    for i, (x, y) in enumerate(
        [(-1.8, -34), (-8.6, -36.4), (-11.9, -29.3), (-4.8, -27.5), (1.3, -25.5)]
    ):
        lamp(r, f"set{i}", (x, y, 8.92), colour=(1.25, 0.59, 0.18), reach=6, target="lit" if i == 0 else None)
        # A physical backboard catches a sign aimed at the lantern, even at a grazing angle.
        dx, dy = [(0,.4),(-.38,0),(0,.42),(.38,0),(.38,0)][i]
        r.block((x+dx-.22,y+dy-.22,8.5),(x+dx+.22,y+dy+.22,10.46),"iron_rust")
    for y in (-35, -29):
        for x in (-3, -8):
            lintel(r, (x, y, 7), 90, 3.23, 3.12)
        rail(r, (-12, y, 7), (0.6, y, 7))
    rail(r, (-11, -34.5, 7), (-11, -29.5, 7))
    for i, (x, y) in enumerate([(-9.3, -34.7), (-10, -29.5), (-5, -28), (-2, -30)]):
        r.thing("beast", (x, y, 7), -12, 2, name=f"gruel{i}")
    # A short crawl in the dark, and an abandoned desk at the gallery.
    r.box((-18, -35.9, 7), (-13, -34.2, 8.32), "rock_vein", lux=0.7)
    r.thing("hint", (-12.7, -35.3, 7), 0, 4, 134)
    # Oblique reflections off the rails mark the elbows even with the sets out.
    r.lamp((-11.8, -34.1, 8.6), (0.12, 1.15, 1.48), 5.6)
    r.lamp((-7.7, -30, 7.78), (0.14, 0.62, 1.09), 5)
    r.lamp((-17.1, -35.6, 7.6), (0.27, 0.56, 0.18), 3.5)
    r.block((-6.95, -23.43, 7), (-2.3, -22.54, 8.08), "planks")
    prop(r, "cup", (-3.4, -22.89, 8.08))
    prop(r, "book", (-5.1, -23, 8.08), 33)
    prop(r, "chair", (-2, -22.92, 7), 170)
    r.lamp((-4.5, -23.44, 9.14), (1.29, 0.63, 0.18), 5)
    r.lamp((0.1, -20, 9.4), (0.06, 0.69, 0.76), 4.6)
    lintel(r, (0, -22.22, 7), 0, 3.64, 3)
    rail(r, (2, -24, 7), (14.9, -24, 7))
    r.lamp((11, -24, 9), AMBER, 6)
    for x in (8, 13):
        lintel(r, (x, -24, 7), 90, 2.4, 2.65)


def seam(r, p, height=2.1):
    """A small split outcrop with the light just in front of the facets."""
    with r.at(p):
        with r.piece(origin=(0, 0, height / 2)):
            shard(r, (0, 0, 0), height, -0.49)
            shard(r, (0.54, 0.03, 0), height * 0.77, 0.65)
        r.lamp((0.25, -0.49, height * 0.64), (0.26, 3.5, 2.48), height * 4)


def dispatch(r):
    """A short siding to the desk, a yard on two levels and a repair bay."""
    rail(r, (15, -24, 7), (40, -24, 7))
    rail(r, (22, -29, 7), (22, -18, 7))
    rail(r, (31, -26, 7), (31, -21, 7))
    rail(r, (31, -21, 7), (31, -6, 0))
    incline(r)
    lintel(r, (31, -21.3, 7), 0, 3, 3.55)
    r.thing("loose", (18, -28, 7), 33, 1, name="boxes")
    r.thing("loose", (19.6, -27.43, 7), -24, 2, name="cask")
    r.thing("bed", (25.6, -14.5, 7), 173, 2, 1, name="weigher")
    prop(r, "pick", (25.84, -12, 7), 174)
    r.thing("room", (24, -13, 7), 0, 1)
    for y in (-11, -3, 3):
        lintel(r, (24, y, 7), 0, 5.34, 3.4)
    for y in (-10, -5, 1):
        r.block((21.14, y, 7), (22, y + 1, 8.2), "iron_plate")
    r.lamp((23, 0, 9.21), (0.33, 2.83, 2.37), 8)
    lamp(r, "scales", (25.9, -12.54, 8.78), True)
    r.lamp((22.8, -18, 8.88), (0.12, 0.74, 1.13), 5)
    r.lamp((23.85, -25.36, 8.32), (0.11, 0.45, 0.62), 4)
    r.lamp((26, -26.6, 9.4), (2.61, 1.09, 0.28), 8)
    seam(r, (17, -21.72, 7))
    r.lamp((32.4, -23, 9.4), (0.12, 0.96, 0.88), 6)
    # Buffer and a single cart first. Beyond the points three parallel lines.
    with r.piece(origin=(40, -24, 7.85)):
        r.block((39.88, -25.39, 7), (40.36, -22.61, 9.39), "wood_dark")
        for y in (-25.35, -22.87):
            r.block((39.48, y, 7), (40.58, y + 0.22, 9.45), "iron_rust")
        r.beam((39.68, -25.69, 7.54), (39.68, -22.31, 7.54), 0.31, mat="timber")
    r.thing("sign", (39.8, -24, 8.56), 180, 2, 136, name="shove")
    r.thing("loose", (36.52, -24, 7), 0, 5, name="practice")
    r.lamp((38.3, -23.55, 9.26), (1.74, 0.79, 0.18), 7)
    for j, x in enumerate((41, 45, 49)):
        rail(r, (x, -44 if j == 1 else -41, 7), (x, -21, 7))
        for k in range(4 if j == 2 else 3):
            r.thing(
                "loose",
                (x, -29.4 - 3.28 * k if j != 1 else -22.8 - 3.55 * k, 7),
                -90,
                5,
                name=f"ore{j}{k}",
            )
        with r.piece(origin=(x, -31, 13)):
            r.beam((x, -42, 13), (x, -20, 13), 0.46, 0.65, "timber", lux=1.5)
            for y in (-39, -25):
                r.beam((x, y, 13), (x, y, 15), 0.22, mat="iron_rust", lux=1.2)
    r.thing("loose", (45, -37.45, 7), 90, 5, name="last")
    r.thing("hint", (47, -29, 7), 0, 2, 218)
    r.thing("loose", (42.37, -25.14, 7), 70, 3, name="toy")
    r.thing("sound", (46, -32, 7), 0, 1, 88, 19)
    for y in (-28, -38):
        lintel(r, (46, y, 7), 0, 16.54, 5.41, "timber", 0.61)
    r.block((51, -42, 7), (56, -36, 9), "rock_vein", lux=1.2)
    with r.piece(origin=(52, -34, 8)):
        r.stairs((52.5, -31, 7), (52.5, -36, 9), width=2.6, mat="planks")
    r.block((51.25, -28.72, 7), (56, -28.21, 8.08), "planks")
    r.block((51.25, -28.7, 7), (51.6, -24.05, 8.08), "planks")
    for i, (x, y) in enumerate(((53, -27), (54, -24.7), (53, -22.4))):
        r.thing("beast", (x, y, 7), 196, 1, 1, name=f"bin{i}")
    seam(r, (53.5, -20.8, 7), 3.5)
    seam(r, (39, -41, 7), 3.45)
    for x, y, z in ((42, -26, 10), (48, -35, 11), (54, -36, 10), (43, -41, 9.6)):
        r.lamp((x, y, z), (3.05, 1.26, 0.32), 8)
    r.lamp((46, -28, 13.5), (0.53, 2.8, 3.36), 14)
    rail(r, (52.77, -33, 7), (65, -33, 7))
    r.lamp((58, -33, 8.75), AMBER, 6)
    # The dog's cart belongs to the parallel repair siding.
    rail(r, (61.5, -38, 7), (61.5, -16, 7))
    # Leave a hand's breadth beside the west rail. The first stand
    # after a rescue lies on x=60.75 even when the cart rolls south.
    for y in (-30, -35, -38):
        lintel(r, (63.5, y, 7), 0, 6.42, 3.4)
    seam(r, (63, -36.8, 7))
    r.lamp((61.54, -26, 9.6), (2.6, 1.11, 0.42), 8)
    r.thing("beast", (62.27, -19.48, 7), 235, 17, name="found")
    r.thing("loose", (61.5, -19.23, 7), 90, 5, name="tip", target="found")
    r.block((66, -22, 7), (67.8, -18, 8.04), "planks")
    prop(r, "pick", (66.6, -20, 8.04), 99)
    prop(r, "wheel", (66.9, -18.67, 8.04), 14)
    prop(r, "bucket", (64.8, -20, 7))
    panel(r, (64.4, -14.04, 7.2), -90, "chalk_01", 2.3, 2.3)
    r.thing("picture", (64.4, -14.11, 8.35), -90, 0, name="scratch")
    lamp(r, "mending", (65.1, -16.2, 9), True)
    r.lamp((60.76, -19.3, 8.73), (0.66, 2.63, 2.25), 7)


def canteen(r):
    """A runaway line ends at a breakable shutter, beside a refectory."""
    rail(r, (9, -45, 7), (48, -45, 7))
    for x in (15, 26, 37):
        lintel(r, (x, -45, 7), 90, 3.25, 3.15)
        r.lamp((x, -43.67, 9.35), (1.09, 0.51, 0.16), 6)
    # A return of the wet green light across the cart stop and the meal doorway.
    r.lamp((12, -45.82, 8.1), (0.15, 1.18, 1.12), 5)
    r.lamp((22.4, -46.71, 8.87), (0.12, 0.83, 1.11), 5)
    r.thing("loose", (38, -45, 7), 180, 5, name="ram")
    # Shunt the cart onto the heavy switch right against the wreck.
    with r.piece("hit", origin=(10.45, -45, 7), moves=True):
        r.block((9.4, -46, 7), (11.5, -44, 7.08), "iron_plate")
    r.thing("plate", (10.45, -45, 7), 180, 4, name="hit", target="unbar")
    r.thing("logic", (10.45, -45, 7), 0, 1, 1, name="unbar", target="Wreck")
    with r.piece("Wreck", origin=(9, -45, 8.43), moves=True):
        # The axles and crossed struts make pockets below the low roof.
        # Use one flush body outline round them, leaving the switch clear.
        r.block((7.45, -46.54, 6.97), (9.48, -43.46, 10.03), BLANK, collision="bodies")
        r.block((8.89, -46.5, 7), (9.11, -43.5, 10), "planks")
        # From the keeper's side the cart lies on its flank, axles exposed.
        r.beam((8.23, -45.94, 7.59), (8.23, -44.03, 8.42), 0.84, 0.94, "planks")
        for y, z in ((-45.77, 7.61), (-44.22, 8.29)):
            with r.at((7.65, y, z)):
                rim(r, 0.51, 0.094, "iron_rust")
                r.beam((-0.18, 0, 0), (0.67, 0, 0), 0.15, mat="iron_plate")
        for x in (8.71, 9.29):
            r.beam((x, -46.45, 7.2), (x, -43.55, 9.52), 0.29, mat="timber")
            r.beam((x, -43.5, 7.3), (x, -46.3, 9.85), 0.28, mat="iron_rust")
    r.thing("door", (9, -45, 7), 180, DOORS["Wreck"], 1, 1, 0, 350, name="Wreck", target="grille")
    r.lamp((7.66, -45.74, 8.4), (0.19, 0.72, 0.55), 4)
    r.lamp((42, -45.92, 9.01), (0.11, 0.81, 0.99), 5.9)
    r.lamp((21, -48, 8.23), (0.71, 1.71, 2), 6)
    for x in (17.5, 26.56):
        with r.piece(origin=(x, -55, 7.6)):
            r.block((x - 1, -58, 7.83), (x + 1, -52, 8.04), "planks")
            for y in (-57.47, -52.4):
                r.block((x - 0.75, y, 7), (x + 0.75, y + 0.2, 7.84), "timber")
        for y in (-57, -55, -53):
            prop(r, "bowl", (x - 0.45, y, 8.04))
            prop(r, "cup", (x + 0.54, y + 0.2, 8.04))
            prop(r, "bench", (x + 1.54, y, 7), 180, 26)
        r.lamp((x, -55, 9.62), (3.8, 1.44, 0.38), 7)
        lintel(r, (x, -55, 7), 90, 9.1, 4)
    prop(r, "teapot", (18, -54.2, 8.04))
    r.thing("room", (23, -56, 7), 0, 1)
    r.thing("scene", (21, -54.5, 7), 90, 1, 340, name="meal")
    for y, k in ((-53, 3), (-56, 4)):
        panel(r, (14.047, y, 7.62), 0, f"board_{k}", 2.2, 2.2)
    r.lamp((15.27, -54.51, 9.56), HONEY, 5)
    door(r, "Landing", (22, -62, 7), 90, 2.4, 3, mat="iron_plate")
    lintel(r, (22, -59.8, 7), 0, 2.4, 3.23)
    r.lamp((21.35, -60.54, 9.64), (0.42, 2.19, 2.7), 6)
    lintel(r, (22, -70.87, 7), 0, 3.14, 4.32, "timber", 0.55)
    panel(r, (22, -71.87, 7), 90, "gate_iron", 3.25, 4.4, CLEAR)
    panel(r, (18.63, -71.88, 7.41), 90, "board_1", 2.36, 2.36)
    r.thing("room", (22, -67, 7), 0, 3)
    r.thing("scene", (21, -67, 7), 90, 2, 218, name="waiting")
    r.thing("exit", (22, -70.7, 7), -90, 1, 2, 130, name="to_shaft")
    r.thing("start", (22, -68.7, 7), 90, 2, name="shaft")
    r.thing("sound", (22, -71, 9), 0, 1, 186, 10)
    r.lamp((22, -71.54, 11.42), (0.53, 2.27, 4.75), 10)
    r.lamp((18.7, -70.24, 8.72), (2.57, 1.12, 0.36), 7)


def web(r, name, p, yaw, w, h, timber=False):
    """A web stops bodies but lets the player aim through its gaps."""
    with r.at(p, yaw + 90):
        with r.piece(name, origin=(0, 0, h / 2), moves=True):
            panel(r, (0, 0, 0), -90, "web", w, h, CLEAR | BOTH)
            r.block(
                (-w / 2, -0.035, 0),
                (w / 2, 0.035, h),
                dict(wall=None, floor=None, ceiling=None),
                collision="bodies",
            )
            if timber:
                # Do not let a shoulder enter between the two layers of bracing.
                r.block((-w / 2, -0.4, 0), (w / 2, 0.4, h), BLANK, collision="bodies")
                for side in (-1, 1):
                    r.beam(
                        (-0.47 * w, 0.15 * side, 0.2),
                        (0.46 * w, 0.15 * side, h - 0.27),
                        0.36,
                        mat="timber",
                    )
                    r.beam(
                        (0.44 * w, 0.15 * side, 0.15),
                        (-0.46 * w, 0.15 * side, h * 0.51),
                        0.18,
                        mat="root",
                    )
        r.thing("burn", (0, 0, h / 2), -90, 2 if timber else 0, name=name)


def rim(r, radius, thickness, mat):
    """Eight rim segments and four spokes, in the vertical y-z plane."""
    points = [(0, *p) for p in ring((0, 0), radius, 8, 22.5)]
    for i, a in enumerate(points):
        r.beam(a, points[(i + 1) % 8], thickness, mat=mat, lux=1)
        if i % 2 == 0:
            r.beam((0, 0, 0), a, thickness * 0.78, mat="iron_plate", lux=1)


def wheel(r, name, p, target, yaw=0):
    """The spindle stays on its post while wheel_tick tips the rim about yaw."""
    with r.at(p, yaw):
        with r.piece(name, moves=True):
            rim(r, 0.89, 0.155, "iron_rust")
        with r.piece(origin=(-0.43, 0, -0.53)):
            r.block((-0.54, -0.16, -1.16), (-0.32, 0.16, 0.19), "iron_plate")
            r.beam((-0.43, 0, 0), (0.24, 0, 0), 0.2, mat="iron_plate")
        r.thing("wheel", (0.32, 0, 0), 0, 0, 0, name=name, target=target)


def boilers(r):
    """From the pump hatch one sees the iron door between two soot-blued drums."""
    web(r, "tangle", (-11.5, -45, 7), 0, 3, 3, True)
    # A cold outer web and ash on the hot side of the bracing.
    # The same scorched stone leads back to the firebox.
    r.lamp((-9.1, -44, 8.94), (.23, 1.24, 1.58), 6)
    r.lamp((-13.6, -45.72, 8.35), (3.52, .72, .12), 6)
    for x in (-11.5, -12.9, -14.3):
        r.poly([(x-.7,-46.42,7.02), (x-.7,-43.55,7.02),
                (x+.7,-43.55,7.02), (x+.7,-46.42,7.02)], "soot", BOTH)
    r.thing("bed", (-18.1, -39.2, 7), 201, 3, 1, name="stoker")
    lamp(r, "stokerlamp", (-18, -38, 8.4), True, HONEY)
    door(r, "Pump", (-28, -33.5, 7), 90, 3, 3, 1, "iron_rust")
    r.lamp((-27.4, -35.3, 8.9), (0.32, 1.67, 1.96), 6)
    # The two stacks have contrasting silhouettes. The high deck sits behind.
    for x, y, rad in [(-33, -45, 2.38), (-21, -46, 2.12)]:
        with r.piece(origin=(x, y, 10)):
            for radius, z, h, mat in (
                (rad, 7, 5.88, "iron_rust"),
                (rad + 0.14, 7.28, 0.46, "iron_plate"),
                (rad + 0.1, 11.51, 0.31, "iron_plate"),
                (0.83, 12.88, 3.12, "soot"),
            ):
                r.prism(ring((x, y), radius, 8, 22.5), z, z + h, mat, lux=1.3)
            r.beam((x, y, 12.25), (-27.6, -46, 12.25), 0.68, mat="iron_plate", lux=1.4)
    with r.piece(origin=(-27.5, -46.4, 9.5)):
        r.block((-30, -48, 7), (-25, -45, 12.9), "brick_old_3", lux=1)
        r.block((-30.2, -48.3, 11.68), (-24.8, -44.79, 12.06), "iron_plate")
        r.block((-29, -45, 7.27), (-26, -44.68, 10.24), "iron_rust")
        r.block((-28.74, -44.67, 7.44), (-26.26, -44.46, 10.06), "iron_plate")
        for x in (-29.36, -25.84):
            r.block((x, -45.07, 7), (x + 0.3, -44.28, 11.66), "soot")
        for z in (7.19, 10.42, 10.94):
            r.block((-29, -45.13, z), (-26, -44.58, z + 0.24), "soot")
    r.thing("sign", (-27.5, -44.39, 8.81), 90, 6, 175, name="stoke")
    lamp(r, "firebox", (-27.5, -43.75, 8.15), False, COAL, 14, 0, 1, "drain")
    r.lamp((-27.7, -42.9, 10), (0.46, 2.39, 3.9), 9)
    r.lamp((-34.5, -40.7, 11.31), (0.36, 2.57, 1.94), 11)
    r.lamp((-20.2, -42, 11.7), (0.24, 2.15, 2.9), 10)
    for i, p in enumerate(
        [(-32, -47.62, 9), (-23, -46, 10.54), (-27.5, -44, 11.22), (-28, -37.7, 8.6)]
    ):
        name = f"pressure{i}"
        r.lamp(p, COAL, 12, style="own", name=name)
        r.thing("light", p, name=name)
    r.block((-38, -54, 7), (-24, -50, 9), "planks", lux=1)
    with r.piece(origin=(-21, -52, 8)):
        r.stairs((-18.4, -52, 7), (-24, -52, 9), width=2.5, mat="timber")
    web(r, "grate", (-21, -55.46, 7), 90, 3, 3)
    web(r, "veil", (-21, -40, 7), 90, 5, 4.75)
    r.beam((-37.98, -40, 11.86), (-16.04, -40, 11.86), 0.44, mat="timber", lux=1.6)
    for i, (x, y) in enumerate(((-35, -52), (-22, -59), (-28, -61), (-37, -52.9), (-24, -40))):
        with r.piece(f"root{i}", origin=(x, y, 9), moves=True):
            for s in (-1, 1):
                r.beam(
                    (x + 0.2 * s, y, 11.78), (x + s * 0.96, y - 0.27, 9.22), 0.36, mat="root", lux=1
                )
                r.beam(
                    (x + s * 0.96, y - 0.27, 9.22),
                    (x + s * 0.42, y + 0.3, 7.04),
                    0.21,
                    mat="root",
                    lux=1,
                )
        r.thing("burn", (x, y, 9), 0, 1, name=f"root{i}", target=f"nest{i}")
        r.thing(
            "beast",
            (x + 1.13, y + 1.2, 9 if i in (0, 3) else 7),
            65,
            1 if i in (0, 3) else 2,
            3,
            name=f"nest{i}",
        )
    r.lamp((-25, -51, 11.7), (3.23, 1.24, 0.34), 9)
    seam(r, (-31, -50.8, 9), 1.68)
    r.lamp((-21, -55, 8.47), AMBER, 6)
    seam(r, (-18.81, -58, 7), 2.7)
    r.lamp((-26, -62, 9.11), (3.1, 0.8, 0.16), 7)
    panel(r, (-26, -64.96, 7.21), 90, "chalk_02", 2.52, 2.52)
    r.thing("picture", (-26, -64.9, 8.5), 90, 1, name="flock")
    prop(r, "bucket", (-23, -60, 7))
    r.thing("loose", (-20, -63, 7), 40, 2, name="charcoal")


def drainage(r):
    """A raised dry strip leads to the spindle on the pump house side.
    The wet floor runs down to a sluice controlled by the firebox.
    """
    rail(r, (-16, -24, 7), (-26.5, -24, 7))
    # Stone banks retain the pool, with a raised crossing above the waterline.
    r.block((-29.76, -30.6, 7), (-29.17, -20, 8.78), "brick_moss")
    r.block((-34, -31, 7), (-29.4, -30.6, 8.78), "brick_moss")
    with r.piece(origin=(-28.7, -25, 8)):
        r.stairs((-26.5, -25, 7), (-29.17, -25, 8.78), width=3.8, steps=5, mat="brick_old_3")
        r.stairs((-32.43, -25, 7), (-29.76, -25, 8.78), width=3.8, steps=5, mat="brick_moss")
    for y in (-22.9, -27.1):
        r.beam((-29.55, y, 8.77), (-29.55, y, 9.91), 0.18, mat="iron_rust")
    r.lamp((-28.66, -26.8, 10.1), (0.32, 2.44, 2.97), 6)
    # The raised grate leaves forty centimetres of iron in view above the passage.
    # The return shunt raises the outer grate. WAKE on the spindle opens
    # only the inner door, keeping the first cart lesson on the main way.
    with r.piece("grille", origin=(-28, -31.25, 8.5), moves=True):
        panel(r, (-28, -31.25, 7), 90, "gate_iron", 3, 3, BOTH | CLEAR)
        r.block(
            (-29.5, -31.36, 7),
            (-26.5, -31.15, 10),
            dict(wall=None, floor=None, ceiling=None),
            collision="bodies",
        )
    r.thing("door", (-28, -31.25, 7), 90, -1, 0, 1, 1, 260, name="grille")
    wheel(r, "prime", (-25, -29, 8.16), "Pump", 90)
    r.lamp((-25, -30.45, 9.16), (3.6, 1.22, 0.24), 7)
    r.lamp((-12.71, -24, 8.5), (0.16, 1.31, 1.61), 7)
    r.lamp((-21, -22, 10), (0.21, 2.37, 3.15), 9)
    for x in (-19, -24, -30):
        lintel(r, (x, -25.5, 7), 90, 9.8, 4.55, "brick_old_3", 0.38)
    # Water shares the invert with the spillway and stops at the sluice.
    r.box((-34, -30.6, 7), (-29.71, -20, 8.64), dict(floor=None, wall="brick_moss", ceiling="slate_floor"), op="water", lux=0.8)
    with r.run((-34, -25, 7), (-43.5, -25, 2)) as (length, rise):
        r.section(
            [(-2, 0), (-2, 1.64), (2, 1.64), (2, 0)],
            0,
            length,
            dict(floor=None, wall="brick_moss", ceiling="gravel"),
            rise=rise,
            op="water",
            lux=0.8,
        )
    door(r, "Spillway", (-43.5, -25, 2), 0, 4, 4, 1, "iron_rust")
    # Leave the static water tops unpainted. The two moving sheets
    # replace them and slide down together when drained.
    with r.piece("pool", origin=(-32, -25, 8.64), moves=True):
        r.poly([(-34,-30.6,8.64),(-34,-20,8.64),(-29.71,-20,8.64),(-29.71,-30.6,8.64)],
               "water", WATER|BOTH, lux=1)
        r.poly([(-43.5,-27,3.64),(-43.5,-23,3.64),(-34,-23,8.64),(-34,-27,8.64)],
               "water", WATER|BOTH, lux=1)
    r.lamp((-32, -24.5, 9.5), (0.29, 3.38, 2.86), 8)
    for i, p in enumerate(((-36, -25, 8.77), (-42, -25, 5), (-48, -25, 2.46), (-53, -25, -0.7))):
        name = f"dry{i}"
        r.lamp(p, (1.16, 0.57, 0.16), 6, style="own", name=name)
        r.thing("light", p, name=name)
    r.lamp((-48, -25, 1.73), (0.17, 1.08, 1.58), 8)
    seam(r, (-57.7, -21, -3), 3.34)
    r.thing("room", (-57, -23, -3), 0, 6)
    r.thing("bed", (-55, -29.32, -3), 135, 4, 1, name="watch")
    lamp(r, "watchlamp", (-56, -30, -1.27), True)
    wheel(r, "steam", (-60.62, -25, -1.84), "thaw")
    r.thing("logic", (-60, -25, -1.25), 0, 2, 1, name="thaw", target="service")
    with r.piece("frost", origin=(-60.62, -25, -1.73), moves=True):
        r.prism(ring((-60.62, -25), 1.22, 6), -3, -1.96, "ice")
        for dx, dy, h in [(0.61, 0.5, -1.48), (-0.72, 0.2, -1.03), (0.5, -0.54, -1.4)]:
            r.prism(ring((-60.62 + dx, -25 + dy), 0.38, 5), -2, h, "ice")
    r.thing("ice", (-60.62, -25, -1.69), 0, name="frost", target="thaw")
    r.lamp((-60.56, -25, 0.14), (0.69, 2.06, 2.78), 6)
    r.box((-68, -27, -3), (-63, -23, 0.6), "brick_old_2")
    with r.piece("service", origin=(-63, -25, -1.25), moves=True):
        r.block((-63.25, -27, -3), (-62.87, -23, 0.6), "iron_plate")
    r.thing("door", (-63, -25, -3), 0, -1, 0, 1, 1, name="service")
    r.thing("chest", (-66.45, -25, -3), 5, 2, name="emergency")
    r.lamp((-66, -26, -1.2), HONEY, 5)
    for x in (-60, -56):
        r.beam((x, -30.8, 1.4), (x, -17.1, 1.4), 0.62, mat="iron_rust", lux=1.2)
    r.lamp((-56, -14.71, -0.84), (0.72, 1.87, 1.34), 6)


def relief(r):
    """Two worn figures reach for the same stroke. Local north is the wall."""
    with r.piece(origin=(0, 0, 1.8)):
        r.block((-3.34, 0, 0), (3.34, 0.24, 3.9), "lime_big_3", lux=0.75)
        for z in (0.14, 3.46):
            r.block((-3.46, -0.15, z), (3.46, 0.1, z + 0.29), "lime_trim")
        for s in (-1, 1):
            r.block((s * 2 - 0.29, -0.19, 2.37), (s * 2 + 0.29, 0, 2.99), "lime_worn")
            r.block((s * 2 - 0.38, -0.15, 1.06), (s * 2 + 0.38, 0.03, 2.26), "lime_worn")
            for side in (-0.23, 0.23):
                r.beam(
                    (s * 2 + side, -0.07, 1.19),
                    (s * 2 + side * 1.75, -0.07, 0.43),
                    0.25,
                    mat="lime_worn",
                )
            r.beam((s * 2, -0.12, 2.05), (s * 1.1, -0.16, 1.82), 0.22, mat="lime_worn")
            r.beam((s * 1.1, -0.16, 1.82), (s * 0.28, -0.16, 2.52), 0.22, mat="lime_worn")
            r.block((s * 0.19 - 0.16, -0.31, 2.45), (s * 0.19 + 0.16, -0.04, 2.73), "lime_small")
            r.beam((s * 2.3, -0.12, 2.14), (s * 2.63, -0.08, 1.35), 0.24, mat="lime_worn")
        r.beam((-0.68, -0.14, 2.88), (0.65, -0.14, 2.88), 0.105, mat="gold_leaf")
        r.beam((0.65, -0.14, 2.87), (0.65, -0.14, 3.33), 0.105, mat="gold_leaf")
    r.lamp((-0.76, -1.47, 2.93), (2.49, 1.24, 0.36), 6)


def breath(r):
    """No opposition except the face. The paired relief is out of its reach."""
    with r.at((-61.73, -7, -3), 90):
        relief(r)
    r.lamp((-52, -6, -0.47), (0.74, 1.55, 1.74), 7)
    r.thing("room", (-55, -8, -3), 0, 4)
    r.thing("hint", (-55, 1, -3), 0, 3, 185)
    for y in (-2.38, 10, 21):
        with r.piece(origin=(-55, y, -1)):
            r.arch(
                (-55, y, -3),
                3.94,
                4.35,
                thickness=0.43,
                depth=0.64,
                stones=7,
                mat="lime_big_2",
                key="lime_trim",
            )
    for y in (1.8, 8, 14.2, 20.4, 26.6):
        with r.piece(origin=(-55, y, -1)):
            for x in (-57.49, -52.78):
                r.block((x, y - 2.98, -2.8), (x + 0.27, y + 2.98, -2.32), "lime_trim_2", lux=1.3)
                r.block((x, y - 2.98, 1.35), (x + 0.27, y + 2.98, 1.83), "lime_trim_3", lux=1.3)
    for i, (x, y) in enumerate(((-57, 2), (-53, 8), (-57, 14), (-53, 20))):
        r.lamp((x, y, -0.42), (0.13, 0.86, 1.32) if i % 2 else (1.56, 0.71, 0.21), 6)
    r.thing("room", (-55, 4, -3), 0, 4)
    r.thing("room", (-55, 19, -3), 0, 4)
    r.thing("area", (-55, 13, -0.5), 0, 250, 1480, 250, 1, name="wind", target="gust")
    r.thing("sound", (-55, 24, 0), 0, 1, 177, 26)
    for i, (x, y, kind) in enumerate(
        ((-56.6, 3, 1), (-54, 4.33, 2), (-53.4, 11, 4), (-55.9, 22, 6), (-54, 24, 4))
    ):
        r.thing("loose", (x, y, -3), i * 73, kind, name=f"wind{i}")
    # A jutting mask on the gate casts a changing shadow on the lip below.
    with r.at((-55, 27.8, -3)):
        with r.piece("Mouth", moves=True):
            r.block((-2.5, -0.13, 0), (2.5, 0.13, 5), "lime_big_3", lux=0.75)
            for z in (0.33, 4.06):
                r.block((-2.5, -0.34, z), (2.5, -0.13, z + 0.46), "lime_trim_3")
            r.block((-1.25, -0.48, 0.83), (1.25, -0.13, 3.85), "lime_worn")
            r.block((-0.56, -0.54, 1.12), (0.56, -0.48, 1.94), "black")
            r.block((-0.7, -0.81, 0.94), (0.7, -0.42, 1.14), "lime_small")
            for s in (-1, 1):
                r.block((s * 0.65 - 0.46, -0.56, 2.43), (s * 0.65 + 0.46, -0.48, 2.89), "soot")
                r.block((s * 0.65 - 0.12, -0.6, 2.49), (s * 0.65 + 0.12, -0.55, 2.79), "gold_leaf")
                r.beam((s * 0.11, -0.73, 2.94), (s * 1.31, -0.71, 3.25), 0.33, 0.51, "lime_big_2")
                r.beam((s * 1.12, -0.66, 2.31), (s * 0.85, -0.71, 1.22), 0.37, mat="lime_small")
                r.block((s * 1.6 - 0.17, -0.58, 1.12), (s * 1.6 + 0.17, -0.11, 3.68), "lime_trim")
            r.beam((0, -0.68, 3.11), (0, -1.04, 2.09), 0.41, 0.53, "lime_big")
            r.block((-1.43, -0.83, 3.53), (1.43, -0.32, 3.99), "lime_trim")
        r.thing("face", (0, -1.17, 1.55), -90, 2, 24, 50, 100, name="breath", target="Mouth")
        r.thing("door", (0, 0, 0), -90, DOORS["Mouth"], 4, 1, 2, name="Mouth", target="play")
        lamp(r, "eyes", (0.72, -1.59, 2.77), False, (1.05, 0.38, 0.09), 6, 0, 3)
        r.lamp((-1.76, -1.45, 3.55), (1.49, 0.64, 0.13), 7)
        r.lamp((1.03, -1.32, 1.25), (0.18, 0.95, 1.6), 6)
    r.lamp((-54, 32, 0.15), (0.36, 2.65, 2.02), 9)
    r.lamp((-59.86, 37.5, -1.33), AMBER, 7)
    r.lamp((-45, 32, 0.12), HONEY, 7)
    r.thing("room", (-54, 32, -3), 0, 4)


def bypass(r):
    """A bridge over a blind chasm, with a store niche halfway across."""
    r.box((-49.25, 50, -3), (-45.75, 54.2, 0.6), "brick_old_2")
    r.thing("chest", (-47.5, 52.8, -3), -90, 3, name="reserve")
    r.thing("area", (-47.5, 47, -7.9), 0, 650, 300, 215, 2, name="drop")
    r.thing("room", (-57, 46, -3), 0, 3)
    r.thing("sound", (-47.5, 47, -6.1), 0, 1, 173, 20)
    with r.piece("span", origin=(-47.5, 48.5, -3), moves=True):
        for x, s in ((-54, 1), (-41, -1)):
            for i in range(5):
                r.beam(
                    (x, 47.1 + i * 0.61, -3.18),
                    (x + s * (0.72 + 0.37 * (i % 3)), 47.1 + i * 0.61, -3.32 - i * 0.12),
                    0.55,
                    0.29,
                    "planks",
                )
    with r.piece("span_whole", origin=(-47.5, 48.5, -3), moves=True, hidden=True):
        r.block((-54, 46.9, -3.3), (-41, 50, -3), "planks", lux=1)
        for y in (47.15, 49.67):
            r.beam((-54, y, -3.54), (-41, y, -3.54), 0.38, mat="timber", lux=1)
    r.thing("ruin", (-47.5, 48.5, -3), name="span")
    r.lamp((-47.5, 51, -0.76), (4.6, 2.15, 0.51), 11)
    r.lamp((-48, 47, -5.6), (0.43, 2.52, 3.11), 12)
    seam(r, (-57, 49.2, -3), 2.3)
    for x in (-55, -40):
        lintel(r, (x, 47, -3), 90, 4.8, 3.68, "timber", 0.39)
        r.lamp((x, 45.6, -0.5), AMBER, 7)
    for x in (-36, -29):
        r.block((x, 29, 0), (x + 1.04, 30.04, 6), "brick_old_3", lux=1)
        r.block((x, 28.7, 3.88), (x + 1.04, 30.34, 4.45), "timber", lux=1)
    rail(r, (-39.5, 32, 0), (-6, 32, 0))
    rail(r, (-32, 37, 0), (-32, 9, 0))
    r.lamp((-32, 33, 4), (4.98, 1.94, 0.39), 11)
    r.lamp((-36.44, 39, 1.6), (0.91, 2.3, 2.62), 8)
    door(r, "Return", (-32, 17, 0), 90, 3, 3, mat="iron_plate")
    r.lamp((-32, 23, 1.66), AMBER, 7)
    r.lamp((-32, 14, 1.87), GLACIER, 7)
    for x in (-22, -12):
        lintel(r, (x, 32, 0), 90, 2.85, 2.97)
        r.lamp((x, 31, 2.06), HONEY, 7)
    r.thing("beast", (-27, 35, 0), 174, 1, 1, name="stray")
    r.thing("loose", (-30, 27, 0), 0, 1, name="switchbox")
    r.thing("loose", (-29, 27, 0), 0, 2, name="pitch")
    seam(r, (-27.5, 37.87, 0), 2.75)
    lamp(r, "restlamp", (-7.83, 35.72, 1.65), True)
    r.thing("bed", (-8.56, 37, 0), -31, 5, 1, name="foreman")
    panel(r, (-2.94, 38.94, 0.54), -90, "board_2", 3.18, 3.18)
    r.lamp((-3.16, 37, 2.88), (3.53, 1.55, 0.43), 8)
    r.lamp((-0.77, 27, 4.56), (0.54, 3.33, 2.13), 10)
    rail(r, (0, 17.6, 0), (0, 37.9, 0))
    # The kennel door hangs above the track on two chains.
    for x in (-2.7, 2.7):
        r.chain((x, 29, 5.99), 2)
        r.block((x - 0.22, 28.54, 0), (x + 0.22, 29.42, 5.86), "timber", lux=1)
    with r.piece("snare", origin=(0, 29, 4.1), moves=True):
        r.block((-2.42, 28.87, 3.23), (2.42, 29.13, 4.96), "iron_rust")
    r.thing("hanging", (0, 29, 4.1), 0, 323, name="snare")
    for x in (-5, 4.6):
        r.block((x, 29, 0), (x + 0.44, 37, 1.21), "planks", lux=1)
    seam(r, (7.38, 37.15, 0), 3.67)
    prop(r, "wheel", (1.7, 34, 0), 43)
    prop(r, "bucket", (-7.69, 26.6, 0))
    r.thing("loose", (6, 34, 0), 110, 3, name="lost")
    r.lamp((0.74, 21.96, 2.4), AMBER, 7)


def service(r):
    """Two roads back up and a dry lamp-oil magazine off the arena floor."""
    door(r, "Valve", (-41.75, -4, 0), 0, 3, 3, mat="iron_plate")
    rail(r, (-17.5, 0, 0), (-34, 0, 0))
    rail(r, (-32, 9, 0), (-32, 0, 0))
    for y in (-5, 4):
        r.block((-30, y, 0), (-28.36, y + 1.54, 6), "brick_old_2", lux=1)
    r.lamp((-26, 1, 3.6), (3.44, 1.44, 0.36), 9)
    r.lamp((-36, -3, 2.21), AMBER, 8)
    seam(r, (-33.45, 6.6, 0), 2.65)
    for x in (-35, -33):
        prop(r, "barrel", (x, -6, 0), 33, 45)
    r.thing("loose", (-27, 4, 0), 102, 1, name="stores")
    r.thing("beast", (-35, 1.6, 0), 0, 2, name="leak")
    r.lamp((-44.8, -4, 1.9), GLACIER, 7)
    for y, z in ((-10, 4.2), (-18, 8.6), (-26, 8.67), (-36, 8.71), (-43, 8.8)):
        r.lamp((-45.48, y, z), GLACIER if y in (-18, -36) else AMBER, 8)
    for y in (-21, -28, -35, -40):
        lintel(r, (-45, y, 7), 0, 2.46, 3)
    rail(r, (-45, -41, 7), (-45, -19, 7))
    rail(r, (-45, -19, 7), (-45, -5.5, 0))
    r.box((-46.5, -34, 7), (-41.2, -30.61, 10.4), "soot")
    r.thing("beast", (-42, -32, 7), 136, 2, name="soot")
    r.lamp((-42.2, -31.9, 8.21), JADE, 4)
    # The tally house hides a narrow annex behind a fractured joint.
    r.lamp((31, -11, 4.24), AMBER, 8)
    r.lamp((26, 1, 2.8), (0.38, 2.33, 2.19), 9)
    r.lamp((33.72, 2, 2.51), (3.86, 1.62, 0.33), 8)
    rail(r, (17.3, 0, 0), (34, 0, 0))
    r.thing("bed", (26.32, 5.75, 0), -60, 6, 0, name="tally")
    lamp(r, "tallylamp", (27.93, 5.83, 1.64), True)
    r.box((36, -1, 0), (42, 3, 3.6), "rock_vein")
    with r.piece("fault", origin=(36, 1, 1.8), moves=True):
        r.block((35.77, -1, 0), (36.14, 3, 3.6), "brick_old_2")
        path = [(1.66, 3.6), (0.54, 2.31), (1.37, 2.08), (0.72, 1.54), (1.31, 1.42), (0.39, 0)]
        for a, b in zip(path, path[1:]):
            r.beam((35.765, *a), (35.765, *b), 0.083, mat="soot")
    r.thing("crack", (35.7, 1, 1.62), 180, 0, name="fault")
    r.lamp((39, 1, 2.5), JADE, 6)
    r.thing("chest", (40.2, 1, 0), 180, 2, name="hoard")
    panel(r, (30.5, 6.97, 0.16), -90, "board_4", 2.5, 2.5)
    # The sleeping guard blocks the portal to a much older store.
    cut(r, (0, -33, 0), (0, -35, 0), 2.44, 3.2, "Armoury", "lime_worn", "floor_flags")
    room(r, "Store", -5, -41, 10, 6, 0, 3.51, "lime_worn", "floor_flags")
    door(r, "Armoury", (0, -34, 0), 90, 2.44, 3.2, 1, "iron_plate")
    r.thing("beast", (0, -32.12, 0), 90, 6, 1, 9, 100, 1, 1, name="sentry", target="Armoury")
    r.thing("chest", (2.65, -38, 0), 138, 2, name="locker")
    r.lamp((-1, -38, 2.54), HONEY, 8)
    for x in (-4.36, 4.36):
        r.block((x - 0.83, -30, 0), (x + 0.83, -24, 0.37), "planks")
        for y in (-29, -27.5, -26, -24.52):
            prop(r, "barrel", (x, y, 0.37), 0, 52)
    rail(r, (0, -17.6, 0), (0, -29, 0))
    r.lamp((0.6, -25, 2.75), (3.21, 1.26, 0.26), 8)
    r.lamp((-0.75, -31, 2.31), (0.42, 2.5, 2.43), 6)
    lintel(r, (0, -32.69, 0), 0, 2.5, 3.18, "lime_big")


def cage(r):
    """The fifth road ends at a cage with a landing high in its own shaft."""
    rail(r, (12.5, 12.5, 0), (25, 25, 0))
    r.block((18, 28, 0), (30, 32, 7.6), "rock_vein", density=38, lux=1.75)
    for x in (20.4, 26.4):
        r.block((x, 22, 0), (x + 0.42, 22.42, 13), "timber", lux=1.4)
        r.block((x, 27, 0), (x + 0.42, 27.42, 13), "timber", lux=1.4)
        r.beam((x, 22, 12.5), (x, 27.54, 12.5), 0.5, mat="timber", lux=1.2)
    r.beam((20.4, 25, 12.3), (26.5, 25, 12.3), 0.72, mat="iron_rust", lux=1)
    with r.piece("cage", origin=(23.64, 25, 0), moves=True):
        r.block((20.82, 22.04, 0), (26.35, 27.98, 0.22), "iron_plate", lux=1)
        for x in (21, 26.1):
            for y in (22.43, 27.41):
                r.block((x, y, 0.22), (x + 0.16, y + 0.16, 3.81), "iron_rust")
            r.beam((x, 22.44, 1.19), (x, 27.43, 1.19), 0.17, mat="timber")
        r.block((20.82, 22.04, 3.8), (26.35, 27.98, 4.11), "planks", lux=1)
        for x in (21.72, 25.47):
            r.poly(
                [
                    (x - 0.12, 24.82, 4.1),
                    (x - 0.12, 24.82, 12.2),
                    (x + 0.12, 24.82, 12.2),
                    (x + 0.12, 24.82, 4.1),
                ],
                "chain",
                CLEAR | BOTH,
                offset=(64 - x * 64, 0),
                lux=1,
            )
    r.thing("lift", (23.64, 25, 0.22), 0, 0, 738, 0, 0, 0, 140, name="cage")
    r.thing("room", (23, 21, 0), 0, 3)
    r.thing("sound", (23, 26, 3), 0, 1, 130, 14)
    seam(r, (27.8, 31.2, 7.6), 2.7)
    r.lamp((24, 29, 10.8), (3.88, 1.98, 0.57), 10)
    r.lamp((24, 23, 2.72), (3.66, 1.56, 0.33), 9)
    r.lamp((19, 20, 4.8), (0.44, 3.13, 2.81), 10)
    r.lamp((21.45, 24, 7.6), (0.37, 1.36, 2.3), 8)
    r.thing("chest", (22, 30.33, 7.6), -80, 3, name="cagebox")
    r.thing("beast", (28, 20, 6), 188, 3, name="finch")
    r.thing("beast", (27, 22, 9), 224, 3, name="wren")
    r.thing("beast", (25, 24, 8), 155, 3, name="jay")
    r.thing("beast", (19, 26, 5), 277, 3, name="swift")
    r.thing("beast", (22, 20, 7), 250, 3, name="rook")


def old_stair(r):
    """A ladder on the blind side gives a way back after the table moves."""
    r.thing("lamp", (0, 0, 8.5), 0, 0, 0, 0, name="crown")
    r.thing("sound", (-4, 10, 2), 0, 6, 168, 22)
    r.thing("room", (0, -9, 0), 0, 3)
    r.thing("beast", (0, 0, 0.18), 195, 12, 1, 0, 100, 1, 1, name="great", target="below")
    r.thing("loose", (1.2, 6, 0), 80, 4, name="toywheel")
    r.thing("mover", (0, 0, 0.15), 0, 750, 0, 0, 41, name="table")
    r.thing("ring", (-5.2, 13.76, 8.6), -90, 17, name="returning")
    # The ladder runs across a horizontal portal. Its halves belong to
    # different zones so either side remains visible from close up.
    for base, top, count in ((-5, -1, 12), (-1, 0.18, 4)):
        with r.piece(origin=(0, 1.79, (base + top) / 2)):
            for x in (-0.59, 0.59):
                r.beam((x, 1.78, base), (x, 1.78, top), 0.106, mat="timber", lux=1)
            for j in range(count):
                z = base + (j + 0.51) * (top - base) / count
                r.beam((-0.59, 1.75, z), (0.59, 1.75, z), 0.1, mat="timber", lux=1)
    r.thing("climb", (0, 1.61, -5), -90, 72, 525, name="pitladder")
    r.lamp((0.72, 0.4, -2.36), (2.65, 1.27, 0.24), 7)
    r.lamp((-0.59, -7, -2.87), GLACIER, 8)
    for y in (-5, -12, -17):
        lintel(r, (0, y, -5), 0, 3.46, 3.05, "brick_old_3", 0.25)
    r.lamp((0.42, -16, -2.49), AMBER, 7)
    r.thing("room", (0, -24, -5), 0, 4)
    with r.at((5.76, -22.9, -5), -90):
        relief(r)
    panel(r, (-5.98, -24, -4.83), 0, "chalk_06", 2.51, 2.51)
    r.thing("picture", (-5.9, -24, -3.55), 0, 5, name="rank")
    r.lamp((-4.3, -24, -2.86), (0.48, 1.95, 2.29), 7)
    r.lamp((0, -28, -2.68), AMBER, 6)
    with r.piece(origin=(0, -27.5, -3)):
        r.arch((0, -27.5, -5), 3.58, 3.17, thickness=0.27, stones=7, mat="lime_small")
    for i in range(3):
        with r.piece(origin=(0, -30 - i * 4, -5.5 - i * 4 / 3)):
            r.stairs(
                (0, -32 - i * 4, -5 - 4 * (i + 1) / 3),
                (0, -28 - i * 4, -5 - 4 * i / 3),
                3.48,
                8,
                "floor_flags",
            )
    r.lamp((-0.75, -35, -5.45), (0.45, 1.64, 2.01), 6)
    with r.piece(origin=(0, -46, -7)):
        r.arch((0, -46.94, -9), 3.6, 4.44, thickness=0.44, mat="lime_big_3", key="lime_trim")
    panel(r, (0, -47.88, -9), 90, "door_order", 3.6, 4.35)
    r.thing("room", (0, -44, -9), 0, 4)
    r.thing("exit", (0, -46.81, -9), -90, 3, 0, 145, name="to_halls")
    r.thing("start", (0, -44, -9), 90, 1, name="halls")
    r.lamp((0, -46.36, -6.16), (3.31, 1.75, 0.59), 9)
    r.lamp((4.12, -41.9, -7.4), (0.29, 1.22, 1.63), 7)


def route(r):
    """Track progress from safe ground, leaving the high road and stores optional."""
    path = [
        ((0, -40, 7), "out"),
        ((0, -35.3, 7), "lit"),
        ((-11, -35, 7), None),
        ((-11, -29, 7), None),
        ((0, -24, 7), None),
        ((0, -15, 7), None),
        ((24, -24, 7), None),
        ((38, -24, 7), None),
        ((45, -39, 7), None),
        ((35, -45, 7), "unbar"),
        ((2, -45, 7), None),
        ((-3, -24, 7), None),
        ((-25, -28, 7), "Pump"),
        ((-28, -38, 7), "drain"),
        ((-29.49, -25, 8.78), None),
        ((-56, -25, -3), None),
        ((-56, -6, -3), None),
        ((-55, 17, -3), "Mouth"),
        ((-32, 32, 0), None),
        ((0, 31, 0), None),
        ((0, 14, 0), None),
        ((0, 7, 0), "below"),
        ((0, -5, -5), None),
        ((0, -44, -9), None),
    ]
    for i, (p, target) in enumerate(path, 1):
        r.thing("goal", p, 0, i, name=f"road{i}", target=target)
    for i, p in enumerate(
        [
            (-16.86, -35.35, 7),
            (-5.87, -24.2, 7),
            (25.58, 3, 7),
            (17, -28, 7),
            (54.21, -39, 9),
            (64, -38, 7),
            (29, -58, 7),
            (25, -69, 7),
            (-35.45, -52, 9),
            (-28, -63, 7),
            (-59, -19, -3),
            (-59, 34, -3),
            (-37.1, 37, 0),
            (8, 27, 0),
            (-43.2, -32, 7),
            (-26, -6, 0),
            (-5.28, -31, 0),
            (34, -4, 0),
            (-4, -21, -5),
            (-3.8, -46, -9),
        ],
        1,
    ):
        r.thing("crystal", p, 0, 1, name=f"green{i}")


def fittings(r):
    """Clues to the old jobs of the quieter rooms, concentrated at the turns."""
    # One hanging pan and a stack of weights on the other side of the balance.
    with r.piece(origin=(24, -6, 9)):
        r.beam((22, -6, 9.87), (26, -6, 10.48), 0.16, mat="iron_rust")
        r.beam((24, -6, 10.14), (24, -6, 10.8), 0.18, mat="timber")
        for x, z in ((22, 8.11), (26, 8.82)):
            r.block((x - 0.61, -6.71, z), (x + 0.61, -5.29, z + 0.13), "iron_plate")
            for y in (-6.57, -5.43):
                r.beam((x, y, z), (x, -6, 9.9 + (x - 22) * 0.15), 0.064, mat="iron_rust")
        for y in (-6.42, -5.81):
            r.block((21.65, y, 8.24), (22.34, y + 0.39, 8.66), "iron_rust")
    r.lamp((25.35, -6.83, 9.73), (2.66, 1.08, 0.27), 5)
    # A gutter follows the first water one sees from the desk.
    for x in (-15.54, -11.71, -8.21):
        lintel(r, (x, -24, 7), 90, 2.62, 3.04, "brick_moss", 0.24)
    r.beam((-16.83, -25.34, 9.72), (-7, -25.34, 9.72), 0.31, mat="iron_rust", lux=1)
    # Loose chips collect on the protected side of the pale wall.
    for p in [
        (-52, -2.68, -3),
        (-59, -10.7, -3),
        (-56.7, 0.27, -3),
        (-53.4, 7, -3),
        (-56.62, 20.43, -3),
        (-52.3, 35.54, -3),
    ]:
        r.rubble(p, 4, 0.51, "lime_worn")
    for x in (-59.38, -50.34):
        with r.piece(origin=(x, 29.1, -0.6)):
            r.block((x - 0.43, 28.61, -3), (x + 0.43, 29.49, 1.88), "lime_big")
            for z in (-2.77, 0.86):
                r.block((x - 0.58, 28.48, z), (x + 0.58, 29.6, z + 0.42), "lime_trim_3")
    panel(r, (-54.5, 35.95, -2.74), -90, "lime_trim_2", 5, 1.14)
    r.lamp((-55.7, 34.76, -1.71), (2.18, 1.24, 0.46), 5)
    # Only the ragged feet remain where the points were removed.
    for x, y, z in [(23.3, -25.24, 7), (-33.6, 30.75, 0), (42.76, -39, 7)]:
        with r.piece(origin=(x, y, z + 0.53)):
            r.block((x - 0.39, y - 0.31, z), (x + 0.39, y + 0.31, z + 0.11), "iron_rust")
    # Old repair stock and the numbered desk face the shortcut.
    r.block((28.46, 5.24, 0), (33, 6.22, 1.03), "timber")
    prop(r, "book", (30, 5.56, 1.03), 17)
    prop(r, "cup", (31, 5.75, 1.03))
    prop(r, "bench", (30.5, 4.67, 0), 90, 30)
    r.lamp((30.32, 5.4, 2.58), (2.66, 1.03, 0.24), 6)
    for y in (-4, 3):
        lintel(r, (30, y, 0), 0, 10.94, 4.37, "timber", 0.39)
    for x in (-3.3, 3.3):
        r.block((x - 0.35, -40, 0), (x + 0.35, -39.31, 3.5), "lime_big")
        r.block((x - 0.54, -40.19, 2.41), (x + 0.54, -39.2, 2.91), "lime_trim")
    for y in (-43, -40.85):
        for x in (-4.48, 4.48):
            r.block((x - 0.36, y - 0.4, -9), (x + 0.36, y + 0.4, -4), "lime_big_3")
            r.block((x - 0.45, y - 0.52, -5.23), (x + 0.45, y + 0.52, -4.78), "lime_trim")
