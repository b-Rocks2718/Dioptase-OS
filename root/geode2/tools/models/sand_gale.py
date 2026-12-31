"""The Gale, who sleeps under the white heart: a ray of glass, ten blocks from tip to tip.

Seen from below it is a pane of pale ice with darker ribs; its back is bright, and in the middle of
that, between two rows of vanes, burns the one warm thing it has. The body and the two wings are
figures of their own, so that it can beat its wings, bank, and fold them when it falls.
"""
import math
import numpy as np
import vox

GLASS = (0.72, 0.86, 0.94)
GLASS_LIGHT = (0.92, 0.98, 1.00)
GLASS_DEEP = (0.40, 0.58, 0.76)
RIB = (0.26, 0.42, 0.62)
EDGE = (0.98, 1.00, 1.00)
UNDER = (0.50, 0.66, 0.82)
VANE = (0.62, 0.56, 0.88)
HEART = (1.00, 0.84, 0.38)
HEART_HOT = (1.00, 0.98, 0.82)
EYE = (0.40, 0.92, 1.00)
CRACK = (0.98, 0.70, 0.40)


def _body(heart=1, open_=0.4, hurt=False):
    """The body, 6 blocks long along +z; heart: how it burns, open_: how far the vanes stand up."""
    c = vox.Canvas(26, 48, 26)
    y = 8.0
    s = c.sdf()
    s.ellipsoid((0.0, y, 3.0), (8.6, 3.8, 14.0))
    s.capsule((0.0, y, -6.0), (0.0, y + 0.4, -20.0), 4.2, 1.5, k=3.0)
    s.ellipsoid((0.0, y - 0.2, 15.0), (6.4, 2.8, 6.0), k=3.0)
    m = c.fill_sdf(s, GLASS)
    c.paint_mask(m & (c.gy < y - 0.8), UNDER)
    for i in range(6):
        z = -8.0 + i * 4.4
        c.paint_mask(m & (np.abs(c.gz - z + np.abs(c.gx) * 0.35) < 0.6), RIB if i % 2 else GLASS_DEEP)
    c.paint_mask(m & (np.abs(c.gx) < 1.0) & (c.gy > y), GLASS_LIGHT)
    # Two horns that lead the air into its mouth, and the eyes at their roots.
    for sx in (-1, 1):
        c.capsule((sx * 4.6, y, 17.0), (sx * 6.4, y - 1.0, 23.0), 1.6, 0.8, EDGE)
        c.ellipsoid((sx * 6.0, y + 1.6, 13.0), (1.3, 1.2, 1.6), EYE, glow=vox.GLOW_OWN)
    # The heart on its back.
    col = HEART_HOT if heart > 1 else HEART
    c.ellipsoid((0.0, y + 3.0, 2.0), (4.2, 2.6, 5.0), col if heart else GLASS_DEEP, glow=vox.GLOW_OWN if heart else vox.GLOW_NONE)
    if heart > 1:
        c.ellipsoid((0.0, y + 4.2, 2.0), (2.4, 2.2, 3.2), HEART_HOT, glow=vox.GLOW_OWN)
    # Vanes on both sides of it.
    for i in range(5):
        z = -6.0 + i * 4.2
        for sx in (-1, 1):
            r = np.array([sx * 5.2, y + 2.2, z])
            t = r + np.array([sx * (4.2 - 3.0 * open_), 2.0 + 6.5 * open_, -3.0])
            c.sheet(r, t, r + np.array([0, 0, 2.2]), t + np.array([0, 0.4, 1.6]), thickness=0.7, color=VANE)
            c.paint_near_point(t, 1.4, EDGE)
    if hurt:
        for k in range(3):
            a = k * 2.1
            c.paint_near_line((2.0 * math.cos(a), y + 3, 2 + 2 * math.sin(a)), (8.0 * math.cos(a), y + 1.5, 2 + 11 * math.sin(a)), 0.8, CRACK, glow=vox.GLOW_OWN)
    return c


def _wing(side, lift, tip=0.0, hurt=False):
    """A wing, 5 blocks out; lift: degrees it is raised, tip: how much more its end is."""
    c = vox.Canvas(48, 44, 48, cx=6.0 if side > 0 else 42.0)
    y = 22.0
    a0 = math.radians(lift)
    a1 = math.radians(lift + tip)

    def p(out, z):
        k = min(out, 20.0)
        x = math.cos(a0) * k + math.cos(a1) * max(out - 20.0, 0.0)
        h = math.sin(a0) * k + math.sin(a1) * max(out - 20.0, 0.0)
        return np.array([side * x, y + h, z])

    # From the shoulder to the point in strips, broad at the body and swept back.
    rows = [(0.0, 15.0, -11.0), (10.0, 13.0, -11.5), (20.0, 8.0, -12.0), (30.0, 0.0, -13.0), (39.0, -10.0, -15.0)]
    for i in range(len(rows) - 1):
        o0, f0, b0 = rows[i]
        o1, f1, b1 = rows[i + 1]
        m = c.sheet(p(o0, f0), p(o1, f1), p(o0, b0), p(o1, b1), thickness=1.05 - 0.08 * i, color=GLASS)
        c.paint_near_line(p(o0, (f0 + b0) * 0.5 + 2), p(o1, (f1 + b1) * 0.5 + 2), 0.9, GLASS_LIGHT, mask=m)
    everything = c.filled.copy()
    for k in range(5):
        z0 = 11.0 - k * 5.4
        c.paint_near_line(p(0.0, z0), p(37.0, -9.0 - k * 1.3), 0.75, RIB if k % 2 else GLASS_DEEP, mask=everything)
    # The leading edge shines.
    for i in range(len(rows) - 1):
        c.capsule(p(rows[i][0], rows[i][1]), p(rows[i + 1][0], rows[i + 1][1]), 1.25 - 0.15 * i, 1.1 - 0.15 * i, EDGE)
    c.paint_near_point(p(39.0, -12.0), 3.0, EDGE)
    if hurt:
        c.paint_near_line(p(4.0, 6.0), p(18.0, -6.0), 0.8, CRACK, glow=vox.GLOW_OWN)
        c.paint_near_line(p(18.0, -6.0), p(28.0, 0.0), 0.8, CRACK, glow=vox.GLOW_OWN)
    return c


def _tail(k):
    """A piece of the tail; the last one is the barb."""
    c = vox.Canvas(14, 20, 14)
    y = 5.0
    if k < 2:
        c.capsule((0.0, y, 3.4), (0.0, y, -3.4), 2.2 - 0.6 * k, 1.9 - 0.6 * k, GLASS if k == 0 else GLASS_LIGHT)
        c.capsule((0.0, y + 1.4, 1.0), (0.0, y + 4.2 - k, -2.6), 0.8, 0.45, VANE)
    else:
        c.cone((0.0, y, 4.0), (0.0, y, -8.0), 2.0, 0.3, EDGE)
        for sx in (-1, 1):
            c.capsule((0.0, y, -1.0), (sx * 4.0, y, 3.4), 0.9, 0.45, VANE)
    return c


def _shard(stage):
    """What it lets fall: a splinter two blocks long, point down; then stuck; then pieces."""
    c = vox.Canvas(18, 18, 22)
    if stage < 2:
        c.cone((0.0, 19.0, 0.0), (0.0, 0.0, 0.0), 3.4, 0.3, GLASS)
        c.paint_mask(c.filled & (c.gx > 0.4), GLASS_LIGHT)
        c.paint_mask(c.filled & (c.gz < -1.0), GLASS_DEEP)
        if stage == 0:
            c.paint_mask(c.filled & (c.gy < 5.0), EDGE, glow=vox.GLOW_OWN)
        c.cone((2.6, 15.0, 1.0), (3.4, 3.0, 1.4), 1.8, 0.3, GLASS_LIGHT)
    else:
        for i in range(7):
            a = i * math.tau / 7
            r = 2.0 + (i % 3) * 2.0
            c.cone((math.cos(a) * r, 0.0, math.sin(a) * r), (math.cos(a) * (r + 2.2), 3.0 + (i % 2) * 3.0, math.sin(a) * (r + 2.2)), 1.4, 0.3, GLASS if i % 2 else GLASS_LIGHT)
    return c


def build():
    wings = []
    for name, side in (("left", 1.0), ("right", -1.0)):
        wings.append(vox.ModelDef("gale_" + name, 8, [("beats", [_wing(side, 34.0, 14.0), _wing(side, 14.0, 6.0), _wing(side, -6.0, -8.0), _wing(side, -24.0, -14.0), _wing(side, 62.0, 8.0), _wing(side, -58.0, -6.0), _wing(side, -3.0, -6.0, hurt=True)])]))
    return wings + [
        vox.ModelDef("gale_body", 8, [("flies", [_body(1), _body(2, 0.8)]), ("dark", [_body(0, 0.0)]), ("lies", [_body(2, 1.0, hurt=True), _body(1, 0.8, hurt=True)])]),
        vox.ModelDef("gale_tail", 8, [("piece", [_tail(0), _tail(1), _tail(2)])]),
        vox.ModelDef("gale_shard", 8, [("falls", [_shard(0), _shard(1), _shard(2)])]),
    ]
