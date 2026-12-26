"""Lamp post of the eight: 3 m tall, eight-sided old stone with crystal cage (16 vpm).

Stands 48 voxels (3.0 m) tall on an octagonal stepped plinth, rising through a
fluted octagonal shaft to an open iron lantern cage holding a faceted crystal
beneath an octagonal peaked roof. Open air between the four corner cage ribs
and the central crystal makes the silhouette unmistakable from afar.
"""
import math
import vox

STONE_LIGHT = (0.64, 0.62, 0.56)
STONE_MID = (0.50, 0.48, 0.43)
STONE_DARK = (0.35, 0.34, 0.31)
IRON = (0.20, 0.22, 0.26)
BRASS = (0.66, 0.52, 0.24)
CRYSTAL_DARK = (0.18, 0.24, 0.32)
CRYSTAL_DARK_HI = (0.30, 0.38, 0.48)
CRYSTAL_LIT = (1.00, 0.90, 0.56)
CRYSTAL_CORE = (1.00, 0.98, 0.86)
SPARK_COL = (1.00, 0.84, 0.40)


def _octagon(radius, rot_deg=22.5):
    """Return 8 (x, z) vertices of a regular octagon of given circumradius."""
    pts = []
    for i in range(8):
        a = math.radians(rot_deg + i * 45.0)
        pts.append((radius * math.cos(a), radius * math.sin(a)))
    return pts


def _build_post(lit_frame=None):
    """Sculpt one lamp post pose; lit_frame=None is dark, 0..2 are burning frames."""
    c = vox.Canvas(14, 14, 48)

    # Stepped octagonal plinth (y = 0..7).
    c.prism_xz(_octagon(5.6), 0.0, 3.0, STONE_DARK)
    c.prism_xz(_octagon(4.5), 3.0, 5.5, STONE_MID)
    c.prism_xz(_octagon(3.6), 5.5, 7.5, STONE_LIGHT)

    # Tall octagonal shaft (y = 7.5..29) with carved ring bands at y=13 and y=25.
    c.prism_xz(_octagon(2.6), 7.5, 29.0, STONE_MID)
    c.prism_xz(_octagon(3.2), 12.5, 14.5, STONE_LIGHT)
    c.prism_xz(_octagon(3.2), 24.5, 26.5, STONE_LIGHT)
    # Subtle weather banding along the shaft.
    c.paint_height(15.0, 24.0, STONE_DARK, mask=c.filled & (c.gy % 4.0 < 1.0))

    # Flared octagonal lantern capital & tray (y = 29..33).
    c.prism_xz(_octagon(3.6), 29.0, 31.0, STONE_LIGHT)
    c.prism_xz(_octagon(5.0), 31.0, 33.0, STONE_MID)
    c.prism_xz(_octagon(4.6), 32.5, 33.5, BRASS)

    # Open iron cage: four solid corner ribs leaving clear air around the crystal.
    cage_r = 4.0
    for i in range(4):
        a = math.radians(45.0 + i * 90.0)
        rx, rz = cage_r * math.cos(a), cage_r * math.sin(a)
        c.capsule((rx, 33.2, rz), (rx * 1.06, 37.8, rz * 1.06), 0.78, 0.76, IRON)
        c.capsule((rx * 1.06, 37.8, rz * 1.06), (rx * 0.94, 42.6, rz * 0.94), 0.76, 0.78, IRON)

    # Faceted crystal suspended in the heart of the cage (y = 34.5..41.5).
    if lit_frame is None:
        c.cone((0.0, 38.0, 0.0), (0.0, 41.8, 0.0), 1.9, 0.35, CRYSTAL_DARK)
        c.cone((0.0, 38.0, 0.0), (0.0, 34.4, 0.0), 1.9, 0.45, CRYSTAL_DARK)
        c.paint_band("x", 0.4, 2.2, CRYSTAL_DARK_HI, mask=(c.gy >= 35.0) & (c.gy <= 41.0))
    else:
        pulse = (0.0, 0.25, -0.15)[lit_frame]
        c.cone((0.0, 38.0, 0.0), (0.0, 41.8 + pulse, 0.0), 2.05, 0.4, CRYSTAL_LIT, glow=vox.GLOW_OWN)
        c.cone((0.0, 38.0, 0.0), (0.0, 34.3, 0.0), 2.05, 0.45, CRYSTAL_LIT, glow=vox.GLOW_OWN)
        c.ellipsoid((0.0, 38.0, 0.0), (1.35, 2.0, 1.35), CRYSTAL_CORE, glow=vox.GLOW_OWN)

    # Octagonal overhanging roof hood & finial spire (y = 42.5..48).
    c.prism_xz(_octagon(5.4), 42.2, 43.8, IRON)
    c.cone((0.0, 43.6, 0.0), (0.0, 46.8, 0.0), 4.6, 1.0, IRON)
    c.capsule((0.0, 46.2, 0.0), (0.0, 47.6, 0.0), 0.9, 0.45, BRASS)

    # Subtle rising warm sparks drifting outside the cage when burning.
    if lit_frame is not None:
        sparks = [
            [(2.8, 36.2, 2.2), (-2.6, 39.8, -1.8)],
            [(2.4, 38.8, 2.6), (-2.2, 42.0, -2.0)],
            [(1.8, 41.2, 2.4), (-2.8, 36.6, -2.2)],
        ][lit_frame]
        for sx, sy, sz in sparks:
            c.put(sx, sy, sz, SPARK_COL, glow=vox.GLOW_OWN)

    c.fill_interior()
    return c


def build():
    """Construct the lamp_post ModelDef with dark and burning poses."""
    return vox.ModelDef(
        "lamp_post",
        16,
        [
            ("dark", [_build_post(None)]),
            ("burning", [_build_post(0), _build_post(1), _build_post(2)]),
        ],
    )
