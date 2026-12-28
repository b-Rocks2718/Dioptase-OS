"""Creatures of the sandbox that wear a shell: the skitter.

A skitter is a crab as wide as two hands, dark plate with a pale rim, on six legs that do not
keep still, with a blade of clear shell on its back. The blade is its sign: it lies flat
while the skitter runs and stands up, burning, before it leaps. Whoever makes it miss sees its
pale belly.
"""
import math
import numpy as np
import vox

PLATE = (0.30, 0.17, 0.30)
PLATE_LIGHT = (0.52, 0.32, 0.44)
RIM = (0.86, 0.66, 0.56)
LEG = (0.24, 0.13, 0.20)
LEG_TIP = (0.80, 0.56, 0.44)
BELLY = (0.94, 0.78, 0.60)
BLADE = (0.70, 0.40, 0.62)
BLADE_HOT = (1.00, 0.64, 0.20)
EYE = (1.00, 0.80, 0.36)


def turned(c, how):
    """A canvas stood against a wall ('wall': belly forward, head up) or hung upside down."""
    out = vox.Canvas(c.w, c.d, c.h, cx=c.cx, cz=c.cz)
    if how == "back":
        out.filled = c.filled[:, ::-1, :].copy()
        out.rgb = c.rgb[:, ::-1, :].copy()
        out.glow = c.glow[:, ::-1, :].copy()
    else:
        # up (+y) becomes backward (-z), forward (+z) becomes up.
        out.filled = np.transpose(c.filled, (0, 2, 1))[:, :, ::-1].copy()
        out.rgb = np.transpose(c.rgb, (0, 2, 1, 3))[:, :, ::-1].copy()
        out.glow = np.transpose(c.glow, (0, 2, 1))[:, :, ::-1].copy()
    return out


def _skitter(step=0.0, low=0.0, blade=0.0, hot=False, spread=1.0, sweep=0.0, kick=None):
    """step: phase of the legs; low: 0 stands .. 1 pressed to the ground; blade: 0 flat .. 1 up."""
    c = vox.Canvas(22, 22, 22)
    y = 4.4 - 2.4 * low
    s = c.sdf()
    s.ellipsoid((0.0, y, 0.0), (4.3, 2.2, 4.6))
    m = c.fill_sdf(s, PLATE)
    # Belly: the lower third, pale.
    c.paint_mask(m & (c.gy < y - 0.8), BELLY)
    # Three bands across the back and a pale rim all round.
    for bz in (-2.4, 0.0, 2.4):
        c.paint_mask(m & (np.abs(c.gz - bz) < 0.55) & (c.gy > y + 0.6), PLATE_LIGHT)
    c.paint_mask(m & (c.gy >= y - 0.8) & (c.gy < y + 0.4), RIM)
    # Head: two eyes on short stalks and two hooks.
    for sx in (-1.0, 1.0):
        c.capsule((sx * 1.4, y + 0.8, 3.6), (sx * 1.9, y + 2.4, 5.0), 0.65, 0.6, PLATE)
        c.ellipsoid((sx * 1.9, y + 2.9, 5.2), (0.95, 0.95, 0.95), EYE, glow=vox.GLOW_OWN)
        c.capsule((sx * 2.6, y - 0.4, 3.8), (sx * 3.4, y - 0.8, 6.2), 0.9, 0.7, PLATE_LIGHT)
        c.capsule((sx * 3.4, y - 0.8, 6.2), (sx * 1.7, y - 0.9, 8.0), 0.8, 0.5, RIM)
    # Six legs: knee up and out, foot down.
    for i, lz in enumerate((-3.0, 0.0, 2.8)):
        for sx in (-1.0, 1.0):
            ph = step + i * 2.1 + (math.pi if sx > 0 else 0.0)
            swing = 1.5 * math.sin(ph)
            lift = max(0.0, 1.5 * math.cos(ph)) if kick is None else kick * math.sin(ph) * 2.0
            hip = (sx * 3.2, y - 0.2, lz)
            knee = (sx * 6.2 * spread, y + 1.6 - low * 0.6 + lift * 0.5, lz + swing * 0.5 - sweep * 2.5)
            foot = (sx * 8.2 * spread, 0.4 + lift, lz + swing - sweep * 5.0)
            if kick is not None:
                foot = (sx * 7.4 * spread, y - 3.6 + lift, lz + swing)
            c.capsule(hip, knee, 0.75, 0.65, LEG)
            c.capsule(knee, foot, 0.65, 0.5, LEG)
            c.paint_near_point(foot, 1.1, LEG_TIP)
    # The blade on the back.
    a = math.radians(12.0 + 78.0 * blade)
    base = np.array([0.0, y + 1.6, 1.0], dtype=np.float32)
    n = 9
    for i in range(n):
        t = i / (n - 1.0)
        p = base + np.array([0.0, math.sin(a) * 8.6 * t, -math.cos(a) * 8.6 * t], dtype=np.float32)
        r = 1.5 * (1.0 - t) + 0.45
        col = vox.lerp_rgb(BLADE, BLADE_HOT, t if hot else 0.0)
        c.ellipsoid(p, (0.75, r, r), BLADE_HOT if hot and t > 0.3 else col, glow=vox.GLOW_OWN if hot and t > 0.3 else vox.GLOW_NONE)
    c.fill_interior(PLATE)
    return c


def skitter():
    """Everything a skitter does."""
    run = [_skitter(step=i * math.tau / 4) for i in range(4)]
    crouch = [_skitter(low=0.6, blade=0.5), _skitter(low=1.0, blade=1.0, hot=True), _skitter(step=1.2, low=0.9, blade=1.0, hot=True)]
    leap = [_skitter(low=-0.3, blade=0.75, hot=True, spread=0.85, sweep=0.9)]
    back = [turned(_skitter(step=i * 1.9, kick=1.0, spread=0.8), "back") for i in range(3)]
    for c in back:
        c.ground()
    wall = [turned(_skitter(step=i * math.tau / 2), "wall") for i in range(2)]
    return vox.ModelDef("skitter", 16, [("run", run), ("crouch", crouch), ("leap", leap), ("back", back), ("wall", wall)])


def build():
    return [skitter()]
