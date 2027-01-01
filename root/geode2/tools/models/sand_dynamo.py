"""The Dynamo, who sleeps under the yellow heart: a wheel of old brass as high as a house, that
rolls on its teeth, and the coils of its four pylons.

The wheel stands upright and rolls along +z; its turning is four poses, a quarter of a spoke apart.
In the hub, behind copper windings, sits what burns: seen from the side while it stands, and from
above once it has fallen over. When it is full of current the windings shine.
"""
import math
import numpy as np
import vox

BRASS = (0.78, 0.60, 0.26)
BRASS_LIGHT = (0.98, 0.84, 0.46)
BRASS_DEEP = (0.46, 0.33, 0.15)
RUST = (0.36, 0.56, 0.48)
COPPER = (0.82, 0.42, 0.24)
COPPER_DEEP = (0.50, 0.24, 0.16)
IRON = (0.34, 0.33, 0.36)
CORE = (1.00, 0.84, 0.36)
CORE_HOT = (1.00, 0.98, 0.80)
SPARK = (0.60, 0.92, 1.00)
SPARK_HOT = (0.94, 1.00, 1.00)
PORCELAIN = (0.92, 0.90, 0.84)


def _wheel(turn=0.0, charged=False, flat=False, core=1):
    """The wheel: turn in radians; flat: it lies on its side."""
    c = vox.Canvas(48, 48, 48)
    if flat:
        ax, u, v = c.gy - 7.0, c.gx, c.gz
    else:
        ax, u, v = c.gx, c.gz, c.gy - 23.5
    ax, u, v = np.broadcast_arrays(ax, u, v)
    rad = np.sqrt(u ** 2 + v ** 2)
    ang = np.arctan2(v, u) + turn
    side = np.abs(ax)
    # The rim, with sixteen teeth, thicker in the middle of the tread.
    tooth = np.cos(ang * 16.0) > 0.0
    rim = (rad > 16.5) & (rad < np.where(tooth, 23.0, 20.6)) & (side < 5.0 - 0.12 * np.maximum(rad - 18.0, 0.0))
    c.fill_mask(rim, BRASS)
    c.paint_mask(rim & (rad > 20.4), BRASS_LIGHT)
    c.paint_mask(rim & (rad < 17.8), BRASS_DEEP)
    c.paint_mask(rim & (np.abs(rad - 19.2) < 0.6), COPPER)
    c.paint_mask(rim & (np.sin(ang * 3.0 + 0.6) > 0.86) & (rad < 20.4), RUST)
    # Rivets.
    c.paint_mask(rim & (side > 3.6) & (np.cos(ang * 24.0) > 0.86) & (np.abs(rad - 18.6) < 0.9), BRASS_LIGHT)
    # Six bent spokes.
    bent = ang + (rad - 8.0) * 0.035
    spoke = (np.abs(np.sin(bent * 3.0)) * rad < 5.0) & (rad > 7.0) & (rad < 17.5) & (side < 2.4)
    c.fill_mask(spoke, BRASS, overwrite=False)
    c.paint_mask(spoke & (side > 1.4) & (np.abs(np.sin(bent * 3.0)) * rad < 1.8), BRASS_LIGHT)
    # The windings round the hub, and in it the heart.
    wind = (rad < 10.0) & (rad > 5.4) & (side < 5.6)
    c.fill_mask(wind, COPPER)
    c.paint_mask(wind & (np.mod(rad, 1.8) < 0.8), COPPER_DEEP)
    if charged:
        c.paint_mask(wind & (np.mod(rad, 1.8) < 0.8), SPARK, glow=vox.GLOW_OWN)
        c.paint_mask(rim & tooth & (rad > 21.6), SPARK_HOT, glow=vox.GLOW_OWN)
    hub = (rad < 5.6) & (side < 7.0 - rad * 0.35)
    if core:
        c.fill_mask(hub, CORE, glow=vox.GLOW_OWN)
        c.paint_mask(hub & (rad < (3.4 if core > 1 else 2.0)), CORE_HOT, glow=vox.GLOW_OWN)
    else:
        c.fill_mask(hub, IRON)
    return c


def _coil(state):
    """What stands on a pylon: porcelain rings and a ball. 0 dark, 1 full of current, 2 broken."""
    c = vox.Canvas(22, 22, 24)
    for i in range(4):
        c.cylinder((0, i * 2.6, 0), (0, i * 2.6 + 1.5, 0), 5.6 - i * 0.7, PORCELAIN if state != 2 else IRON)
        c.cylinder((0, i * 2.6 + 1.4, 0), (0, i * 2.6 + 2.8, 0), 3.0, COPPER_DEEP)
    if state == 2:
        for i in range(5):
            a = i * math.tau / 5
            c.capsule((math.cos(a) * 1.6, 10.0, math.sin(a) * 1.6), (math.cos(a) * 4.6, 13.0 + (i % 2) * 2.0, math.sin(a) * 4.6), 0.9, 0.5, IRON)
        return c
    m = c.ellipsoid((0, 15.0, 0), (5.4, 5.4, 5.4), SPARK if state else IRON, glow=vox.GLOW_OWN if state else vox.GLOW_NONE)
    if state:
        c.ellipsoid((0, 15.0, 0), (5.6, 2.0, 5.6), SPARK_HOT, glow=vox.GLOW_OWN)
        for i in range(4):
            a = i * math.tau / 4 + 0.4
            c.capsule((math.cos(a) * 5.0, 17.0, math.sin(a) * 5.0), (math.cos(a) * 9.0, 20.5, math.sin(a) * 9.0), 0.8, 0.45, SPARK_HOT, glow=vox.GLOW_OWN)
    else:
        c.paint_mask(m & (np.abs(c.gy - 15.0) < 1.2), COPPER_DEEP)
        c.paint_mask(m & (c.gy > 18.0), BRASS)
    return c


def _arc(i):
    """Three blocks of lightning along +z: a crooked rod of light."""
    c = vox.Canvas(14, 26, 18)
    rng = np.random.RandomState(40 + i)
    pts = [np.array([0.0, 8.0, -12.0])]
    for k in range(1, 6):
        pts.append(np.array([rng.uniform(-3.6, 3.6), 8.0 + rng.uniform(-4.4, 4.4), -12.0 + k * 4.8]))
    pts[-1] = np.array([0.0, 8.0, 12.0])
    for a, b in zip(pts[:-1], pts[1:]):
        c.capsule(a, b, 1.5, 1.5, SPARK, glow=vox.GLOW_OWN)
    for a, b in zip(pts[:-1], pts[1:]):
        c.capsule(a, b, 0.8, 0.8, SPARK_HOT, glow=vox.GLOW_OWN)
    p = pts[2]
    c.capsule(p, p + np.array([rng.uniform(-5, 5), rng.uniform(-6, 6), 4.0]), 0.8, 0.5, SPARK, glow=vox.GLOW_OWN)
    return c


def build():
    step = math.tau / 6 / 4
    return [
        vox.ModelDef("dynamo_wheel", 8, [("rolls", [_wheel(-i * step) for i in range(4)]), ("charged", [_wheel(-i * step, True, core=2) for i in range(4)]),
                                         ("lies", [_wheel(0.0, flat=True), _wheel(0.0, flat=True, core=2)]), ("dead", [_wheel(0.0, flat=True, core=0)])]),
        vox.ModelDef("dynamo_coil", 8, [("dark", [_coil(0)]), ("lit", [_coil(1)]), ("broken", [_coil(2)])]),
        vox.ModelDef("dynamo_arc", 8, [("jumps", [_arc(i) for i in range(4)])]),
    ]
