"""The Eclipse: a dark star twelve blocks across, the ring that turns about it, and its eight lights.

While it fights, it is a ball of night with something burning thinly in its cracks. When it has
fallen it is only stone. When it has been given the lights it glows from the cracks outwards, and in
the end it is all light. The ring is four equal pieces, each a quarter of the way round, so that it
may be much wider than one figure can be. The lights are crystals: small ones for the ring, dark
or burning, and one kind as high as a man, to be reached.
"""
import math
import numpy as np
import vox

NIGHT = (0.05, 0.04, 0.09)
NIGHT_HIGH = (0.13, 0.10, 0.22)
SEAM = (0.56, 0.34, 0.86)
STONE = (0.20, 0.19, 0.24)
STONE_HIGH = (0.34, 0.32, 0.38)
STONE_CRACK = (0.06, 0.06, 0.08)
WARM = (1.00, 0.72, 0.30)
HOT = (1.00, 0.92, 0.62)
WHITE = (1.00, 1.00, 0.94)
RING = (0.46, 0.40, 0.62)
RING_LIGHT = (0.96, 0.90, 1.00)
HUES = {"green": (0.36, 1.00, 0.48), "blue": (0.32, 0.60, 1.00), "white": (1.00, 1.00, 1.00), "yellow": (1.00, 0.88, 0.32),
        "violet": (0.72, 0.42, 1.00), "red": (1.00, 0.34, 0.26), "opal": (1.00, 0.66, 0.92), "black": (0.52, 0.36, 0.70)}


def _cracks(c, y):
    """How near every voxel is to a crack in the surface: planes that cut the ball aslant, bent."""
    out = np.full(c.filled.shape, 9.0, dtype=np.float32)
    rng = np.random.RandomState(8)
    for i in range(7):
        n = rng.normal(size=3)
        n /= np.linalg.norm(n)
        off = rng.uniform(-7, 7)
        d = n[0] * c.gx + n[1] * (c.gy - y) + n[2] * c.gz + off + 1.6 * np.sin(c.gx * 0.45 + i) + 1.2 * np.sin(c.gz * 0.6 + c.gy * 0.4 + i * 2)
        out = np.minimum(out, np.abs(np.broadcast_to(d, out.shape)))
    return out


def _ball(stage):
    """0 night, 1 night whose cracks burn, 2 stone, 3 to 5 the light comes, 6 a sun."""
    c = vox.Canvas(48, 48, 48)
    y = 23.5
    m = c.ellipsoid((0, y, 0), (23.2, 23.2, 23.2), NIGHT if stage < 2 else STONE)
    d = _cracks(c, y)
    lump = np.sin(c.gx * 0.5) * np.sin(c.gy * 0.44 + 1.0) * np.sin(c.gz * 0.52 + 2.0)
    c.paint_mask(m & np.broadcast_to(lump > 0.25, m.shape), NIGHT_HIGH if stage < 2 else STONE_HIGH)
    if stage == 0:
        c.paint_mask(m & (d < 0.45), SEAM, glow=vox.GLOW_OWN)
    elif stage == 1:
        c.paint_mask(m & (d < 0.9), SEAM, glow=vox.GLOW_OWN)
        c.paint_mask(m & (d < 0.35), WHITE, glow=vox.GLOW_OWN)
    elif stage == 2:
        c.paint_mask(m & (d < 0.8), STONE_CRACK)
    else:
        w = (0.7, 1.9, 4.2, 99.0)[stage - 3]
        c.paint_mask(m & (d < w), WARM, glow=vox.GLOW_OWN)
        c.paint_mask(m & (d < w * 0.55), HOT, glow=vox.GLOW_OWN)
        c.paint_mask(m & (d < w * (0.2 if stage < 6 else 0.03)), WHITE, glow=vox.GLOW_OWN)
    return c


def _ring(lit):
    """A quarter of the ring, of 9 to 10 blocks radius, about the corner of the canvas."""
    c = vox.Canvas(44, 44, 5, cx=1.0, cz=1.0)
    rad = np.sqrt(c.gx ** 2 + c.gz ** 2)
    quarter = (c.gx > 0) & (c.gz > 0)
    band = np.broadcast_to(quarter & (rad > 34.5) & (rad < 39.5) & (np.abs(c.gy - 2.0) < 1.2), c.filled.shape)
    c.fill_mask(band, STONE if lit == 2 else RING)
    edge = np.broadcast_to(quarter & (rad > 36.2) & (rad < 37.8) & (np.abs(c.gy - 2.0) < 1.6), c.filled.shape)
    c.fill_mask(edge, STONE_HIGH if lit == 2 else RING_LIGHT, glow=vox.GLOW_NONE if lit == 2 else vox.GLOW_OWN)
    if lit == 1:
        c.fill_mask(np.broadcast_to(quarter & (rad > 35.2) & (rad < 38.8) & (np.abs(c.gy - 2.0) < 1.6), c.filled.shape), HOT, glow=vox.GLOW_OWN)
    return c


def _light(hue, burns, large, crack=0):
    """A crystal of eight sides with a point at both ends, and splinters about its foot if it is large."""
    c = vox.Canvas(26, 26, 40)
    col = HUES[hue]
    dim = vox.scale_rgb(col, 0.45)
    h = 26.0
    r = 5.0 if large else 5.4
    mid = h * 0.45
    ang = np.arctan2(c.gz, c.gx)
    face = np.cos(np.mod(ang, math.tau / 6) - math.tau / 12)
    rad = np.sqrt(c.gx ** 2 + c.gz ** 2) * face
    at = np.where(c.gy < mid, c.gy / mid, (h - c.gy) / (h - mid))
    m = c.fill_mask(np.broadcast_to((rad < r * np.clip(at * 1.5, 0.0, 1.0)) & (c.gy < h), c.filled.shape), col if burns else dim, glow=vox.GLOW_OWN if burns else vox.GLOW_NONE)
    m = c.filled.copy()
    side = np.broadcast_to(np.mod(np.floor(ang / (math.tau / 6)), 2.0) < 1.0, m.shape)
    c.paint_mask(m & side, vox.lerp_rgb(col, (1, 1, 1), 0.55) if burns else vox.scale_rgb(col, 0.7), glow=vox.GLOW_OWN if burns else vox.GLOW_NONE)
    c.paint_mask(m & np.broadcast_to(np.abs(c.gy - mid) < 0.7, m.shape), WHITE if burns else col, glow=vox.GLOW_OWN)
    if crack:
        # What has been struck shows it: cracks full of white light, then more and wider ones.
        rng = np.random.RandomState(3)
        d = np.full(m.shape, 9.0, dtype=np.float32)
        for i in range(3 if crack == 1 else 7):
            n = rng.normal(size=3)
            n /= np.linalg.norm(n)
            d = np.minimum(d, np.abs(np.broadcast_to(n[0] * c.gx + n[1] * (c.gy - mid) + n[2] * c.gz + rng.uniform(-3, 3) + 0.8 * np.sin(c.gy * 0.7 + i), m.shape)))
        c.paint_mask(m & (d < 1.5), vox.scale_rgb(col, 0.25), glow=vox.GLOW_NONE)
        c.paint_mask(m & (d < (0.7 if crack == 1 else 1.0)), WHITE, glow=vox.GLOW_OWN)
    if large:
        for i in range(5):
            a = i * math.tau / 5 + 0.3
            c.cone((math.cos(a) * 7.0, 9.0 + 3 * (i % 2), math.sin(a) * 7.0), (math.cos(a) * 8.2, 17.0 + 3 * (i % 2), math.sin(a) * 8.2), 1.4, 0.3, col, glow=vox.GLOW_OWN)
    return c


def build():
    return [
        vox.ModelDef("eclipse_ball", 4, [("night", [_ball(0), _ball(1)]), ("stone", [_ball(2)]), ("wakes", [_ball(3), _ball(4), _ball(5)]), ("sun", [_ball(6)])]),
        vox.ModelDef("eclipse_ring", 4, [("quarter", [_ring(0), _ring(1), _ring(2)])]),
        vox.ModelDef("eclipse_light", 8, [("dark", [_light(h, 0, 0) for h in vox.CRYSTAL_HUES]), ("burns", [_light(h, 1, 0) for h in vox.CRYSTAL_HUES])]),
        vox.ModelDef("eclipse_key", 8, [("burns", [_light(h, 1, 1) for h in vox.CRYSTAL_HUES]), ("cracks", [_light(h, 1, 1, 1) for h in vox.CRYSTAL_HUES]), ("breaks", [_light(h, 1, 1, 2) for h in vox.CRYSTAL_HUES])]),
    ]
