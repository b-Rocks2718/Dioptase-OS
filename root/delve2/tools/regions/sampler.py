"""A vaulted nave with side chapels and a raised gallery, descending through
a crypt to a flooded cavern. Look north from (0, -3, 1.6), then try the
opposite view from (2, 17, 2) and the bridge from (0, 49, -4.35).
"""

from kit import scatter

GOLD = (1.7, 1.06, 0.42)
BLUE = (0.42, 0.74, 1.5)
TEAL = (0.24, 1.35, 1.08)


def nave(r):
    """Warm pools of light under a high blue barrel vault."""
    with r.zone("Nave", (0, 0, 1)):
        r.vault((0, -9, 0), 11, 18, 10)
    r.thing("start", (0, -3, 0), 90, name="Entry")
    r.patterned_floor((-1, -4, 0), (1, 9), ("floor_mosaic", "floor_chequer"))
    for side in (-1, 1):
        x = side * 5
        r.box((min(x, side * 9), -9, 0), (max(x, side * 9), 9, 5.4))
        r.row((x, -3, 0), (x, 6, 0), 3, 5.4, radius=0.38, sides=6)
        r.lamp((side * 3, -1, 2.7), GOLD, 8, style=1 if side < 0 else 2)
        r.lamp((side * 4, 6, 3), GOLD, 8)
        with r.at((side * 9, 2, 0), -90 * side):
            label = "East" if side > 0 else "West"
            with r.zone(label):
                r.room((-3, 1, 0), (3, 6, 5.5), cornice=0.2, skirting=0)
            r.doorway((0, 0.5, 0), 3, 4, 1, label + "_arch", shape="round", frame=False)
            r.arch((0, 0, 0), 3, 4, stones=10, key="metal")
            r.window((0, 6, 1), 1.9, 3.8, mat="window_warm")
            r.stalls((-1.5, 4, 0), 3)
            r.lamp((0, 3, 2.4), (0.8, 0.6, 1.7) if side < 0 else GOLD, 8)
    r.lamp((0, 2, 7.5), BLUE, 12)
    r.lamp((0, 6, 3.1), GOLD, 8)
    r.lamp((0, -2, 3.2), (0.65, 0.82, 1.35), 8)
    r.block((-8.8, -8.9, 2.72), (8.8, -5, 3), "floor")
    r.row((-5, -5.5, 0), (5, -5.5, 0), 3, 2.72, radius=0.25, sides=6)
    r.railing((-5.8, -5, 3), (8.7, -5, 3), 1.55, mat="trim")
    r.lamp((1, -6, 0.95), GOLD, 6)
    r.stairs((-7, 2, 0), (-7, -5, 3), width=2.2)
    r.lamp((0, -6, 4.6), BLUE, 9)
    r.doorway((0, 9.5, 0), 6, 7, 1, "Choir", shape="pointed", frame=False)
    r.arch((0, 9, 0), 6, 7, "pointed", 0.43, 0.65, 10, key="metal")


def crossing(r):
    """Crossing with a lantern dome above the head of the stair."""
    with r.zone("Crossing"):
        r.box((-8, 10, 0), (8, 19, 7), {"floor": "floor_chequer"})
    r.dome((0, 14.5, 7), 4.15, bands=3)
    r.lamp((0, 14, 9), BLUE, 13)
    r.hanging_lamp((0, 14.5, 11), 5.8, GOLD, 12, name="Chandelier", style="own")
    for x in (-5.4, 5.4):
        r.column((x, 14.5, 0), 7, 0.58, 8)
        r.lamp((x, 12.5, 2), GOLD, 7)
        r.stalls((x - 1.5, 17.8, 0), 3)
    # Each end of the stair has its own plane. Nothing spans two portals.
    r.doorway((0, 19.5, 0), 3.6, 4, 1, "Upper", shape="round")
    with r.zone("Stair", (0, 25, -1)):
        r.box((-1.8, 20, -6), (1.8, 30, 4), "lime_worn")
    r.stairs((0, 20, 0), (0, 30, -6), 3.6, 28)
    for i in range(3):
        r.lamp(((-1) ** i * 1.1, 22 + 3 * i, 0.8 - 1.8 * i), GOLD, 5, style=1 + i)
    r.doorway((0, 30.5, -6), 3.6, 3.8, 1, "Lower", shape="round", frame=False)


def crypt(r):
    """A low ribbed room with a torn opening in its far wall."""
    with r.zone("Crypt"):
        r.vault((0, 31, -6), 10, 11, 4.8, cross=True, ribs=1, mat="lime_worn", lux=1)
    for side in (-1, 1):
        x = 3.6 * side
        r.row((x, 33, -6), (x, 40, -6), 2, 2.8, radius=0.27, sides=6)
        r.block((x - 1, 40.5, -6), (x + 1, 41.1, -4.3), "slate_shelf")
        r.lamp((x * 0.68, 36, -4.3), BLUE if side < 0 else GOLD, 8)
    r.rubble_along((-3, 41, -6), (-1.8, 41, -6), 1)
    r.doorway((0, 43, -6), 3.5, 3.2, 2, "Breach", shape="mine", frame=False)


def lake(r):
    """A dark high chamber crossed by a narrow timber bridge."""
    with r.palette("mine"):
        with r.zone("Shore", (0, 51, -5)):
            r.tunnel([(0, 44, -6), (0, 51, -6)], 3.5, 3.2, "mine", sets=3.5)
            r.cave(
                [(0, 52, -6), (-1, 57, -6), (0, 61, -6)],
                radius=7,
                height=10,
                floor="slate_floor",
                ledges=2,
            )
        r.pool((-3.2, 53, -8.4), (3.2, 60, -6), steps=1)
        # A submerged shelf and two treads lead out on either bank.
        for side in (-1, 1):
            with r.at((0, 56.5, -8.4), 0 if side > 0 else 180):
                for i in range(3):
                    r.block(
                        (1.22 + i * 0.53, -1, 0),
                        (1.75 + i * 0.53, 1, 0.55 * (i + 1)),
                        "slate_floor",
                    )
        r.bridge((0, 52.7, -5.82), (0, 60.3, -5.82), 2.3, "planks")
        r.rock_column((-3.9, 56, -6), 10, 0.76)
        r.glow("crystal_green", (0.12, 1, 0.5))
        for x, y in ((-2, 51), (2.5, 52), (2.1, 60.5), (-1.8, 61.5)):
            r.crystals((x, y, -6), 4, height=1.45)
            r.lamp((x, y, -4.5), TEAL, 6)
        for x, y in scatter((-1.4, 47), (1.4, 50), 4, 0.7, seed=7):
            r.rubble((x, y, -6), 3, 0.34)
        r.lamp((0, 46, -4), GOLD, 6)
        r.lamp((1, 56, -7.2), (0.2, 0.9, 1.7), 10)
        r.lamp((-2, 56, 0), BLUE, 12)
        r.tunnel([(0, 61, -6), (0, 69, -6)], 3.6, 3.6)
        r.doorway((0, 69.5, -6), 3.6, 3.6, 1, "Pit", frame=False)
        with r.zone("Drift"):
            path = [(0, 70, -6), (0, 77, -6), (5, 82, -6)]
            r.tunnel(path, 3.6, 3.6, "mine", sets=2.4)
            r.rails(path)
            for p in [(0, 67, -4), (0, 73, -4), (2, 79, -4)]:
                r.lamp(p, GOLD, 7, style=1)
            r.thing("dog", (4.3, 81, -5.9), 225, name="Far_end")


def build(r):
    """Build in excavation order and select useful planes for review."""
    r.storeys = {"nave": 1, "gallery": 4, "crypt": -5}
    r.sections = {"longitudinal": ("x", 0), "across": ("y", 2)}
    nave(r)
    crossing(r)
    crypt(r)
    lake(r)
