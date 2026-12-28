"""The signs of a guardian's blows: flat pieces of light that lie on the floor where it will hit.

They are the same in every fight, the colour of iron in the fire, so that whoever has learned to
read one reads all: an outline that says where, and something in it that grows and says when. In
the last moment all of it is white.
"""
import math
import numpy as np
import vox

LOW = (0.74, 0.20, 0.08)
MID = (1.00, 0.42, 0.10)
HIGH = (1.00, 0.74, 0.26)
WHITE = (1.00, 0.98, 0.86)
STAGES = 4


def _lit(c, mask, col):
    c.fill_mask(np.broadcast_to(mask & (c.gy < 1.0), c.filled.shape), col, glow=vox.GLOW_OWN)


def _lane(wide, stage):
    """Three blocks of a lane, along +z; chevrons run in it towards its end."""
    c = vox.Canvas(28, 24, 2)
    half = wide / 2.0
    ax = np.abs(c.gx)
    edge = (ax < half) & (ax > half - 1.6)
    if stage == 3:
        _lit(c, ax < half, WHITE)
        return c
    run = np.mod(c.gz + ax * 0.9, 12.0)
    if stage:
        _lit(c, (ax < half - 1.0) & (run < (2.2 if stage == 1 else 5.0)), MID if stage == 1 else HIGH)
    _lit(c, edge, (LOW, MID, HIGH)[stage])
    return c


def _disc(r, stage, n):
    """A round place of radius r voxels: a rim with n teeth, and a ring that closes in on its middle
    or, from the first stage on, a floor that fills."""
    c = vox.Canvas(48, 48, 2)
    rad = np.sqrt(c.gx ** 2 + c.gz ** 2)
    ang = np.arctan2(c.gz, c.gx)
    if stage == 3:
        _lit(c, rad < r, WHITE)
        return c
    col = (LOW, MID, HIGH)[stage]
    fill = r * (0.0, 0.42, 0.78)[stage]
    if stage:
        _lit(c, (rad < fill) & (np.mod(np.floor(c.gx) + np.floor(c.gz), 2.0) < 1.0), LOW if stage == 1 else MID)
        _lit(c, (rad < fill) & (rad > fill - 1.5), HIGH)
    _lit(c, (rad < r) & (rad > r - 1.6), col)
    tooth = np.abs(np.mod(ang * n / math.tau, 1.0) - 0.5) * 2.0
    _lit(c, (rad < r - 1.0) & (rad > r - 1.0 - 4.0 * (tooth - 0.55) * 2.2) & (tooth > 0.55), col)
    return c


def _arrow(stage):
    """One chevron that points along +z."""
    c = vox.Canvas(16, 14, 2)
    ax = np.abs(c.gx)
    d = c.gz + ax * 0.9
    _lit(c, (ax < 7.0) & (d < 4.5) & (d > 0.5), (LOW, MID, HIGH, WHITE)[stage])
    return c


def build():
    st = range(STAGES)
    return [
        vox.ModelDef("sign_lane", 8, [("slim", [_lane(11, i) for i in st]), ("wide", [_lane(16, i) for i in st]), ("broad", [_lane(24, i) for i in st])]),
        vox.ModelDef("sign_disc", 8, [("small", [_disc(13.0, i, 8) for i in st]), ("large", [_disc(23.0, i, 12) for i in st])]),
        vox.ModelDef("sign_field", 4, [("four", [_disc(16.0, i, 12) for i in st]), ("six", [_disc(23.4, i, 16) for i in st])]),
        vox.ModelDef("sign_arrow", 8, [("points", [_arrow(i) for i in st])]),
    ]
