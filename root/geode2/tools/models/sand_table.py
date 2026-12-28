"""The thornback: the mother of the skitters, as large as a table (16 voxels per metre).

A low broad beast under a dome of plates with thorns along the back, a wedge of horn in front
of a small head. Everything that is hard is dark and has a pale edge; what is soft is pale all
over: its belly, which one sees only when it has run into a wall and lies on its back.
"""
import math
import numpy as np
import vox

PLATE = (0.30, 0.17, 0.30)
PLATE_LIGHT = (0.48, 0.30, 0.42)
RIM = (0.86, 0.66, 0.56)
HORN = (0.94, 0.84, 0.66)
HORN_DARK = (0.62, 0.44, 0.36)
SKIN = (0.40, 0.24, 0.26)
BELLY = (0.98, 0.76, 0.58)
BELLY_DARK = (0.84, 0.54, 0.44)
EYE = (1.00, 0.70, 0.26)
CRACK = (1.00, 0.56, 0.30)


def _thornback(phase=None, low=0.0, head=0.0, scrape=0.0, up=0.0, over=None, cracked=False):
    """low: it crouches; head: 0 level .. 1 the horn on the ground; over: it lies on its back,
    its legs in the air at this phase."""
    c = vox.Canvas(36, 46, 34)
    y = 7.6 - 2.0 * low + 1.2 * up
    # Legs: four thick stumps with pale claws.
    for i, (sx, sz) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        ph = 0.0 if phase is None else phase + (0 if i in (0, 3) else math.pi)
        fwd = 2.6 * math.sin(ph) if phase is not None else 0.0
        lift = max(0.0, math.cos(ph)) * 2.2 if phase is not None else 0.0
        if scrape and i == 1:
            fwd, lift = 5.0 * math.cos(scrape), 1.6 + 1.4 * math.sin(scrape)
        hip = (sx * 7.0, y - 1.0, sz * 7.6)
        foot = (sx * 8.4, 1.4 + lift, sz * 8.4 + fwd)
        if over is not None:
            a = over + i * 1.7
            foot = (sx * 9.5 + 1.6 * math.sin(a), y - 9.0, sz * 9.0 + 2.6 * math.cos(a))
        c.capsule(hip, foot, 3.0, 2.2, SKIN)
        c.ellipsoid((foot[0], foot[1] - (0.4 if over is None else 1.6), foot[2] + 1.2), (2.4, 1.4, 2.6), RIM)
    # Belly and flanks.
    m = c.ellipsoid((0.0, y, 0.0), (9.6, 5.2, 13.4), SKIN)
    c.paint_mask(m & (c.gy < y - 1.0), BELLY)
    for bz in (-9.0, -5.0, -1.0, 3.0, 7.0):
        c.paint_mask(m & (c.gy < y - 1.0) & (np.abs(c.gz - bz) < 0.8), BELLY_DARK)
    # The dome of plates: five rings from front to back, each a little over the next.
    for i, bz in enumerate((9.0, 4.6, 0.0, -4.8, -9.4)):
        rx = (9.4, 11.6, 12.4, 11.4, 8.8)[i]
        ry = (7.4, 9.4, 10.2, 9.2, 6.8)[i]
        s = c.sdf()
        s.ellipsoid((0.0, y - 0.4, bz), (rx, ry, 4.6))
        s.round_box((0.0, y - 7.4, bz), (16.0, 7.0, 8.0), op="sub")
        p = c.fill_sdf(s, PLATE if i % 2 == 0 else PLATE_LIGHT)
        c.paint_mask(p & (c.gy < y + 0.9), RIM)
        if cracked:
            for k in range(-9, 10):
                zz = bz + 1.4 * math.sin(k * 1.9 + i)
                c.paint_mask(p & (np.abs(c.gx - k) < 0.6) & (np.abs(c.gz - zz) < 0.7), CRACK, glow=vox.GLOW_OWN)
        # Thorns: a tall one in the middle, one on each shoulder.
        for tx, th in ((0.0, 5.0), (-0.55, 3.4), (0.55, 3.4)):
            a = tx * 1.25
            base = np.array([math.sin(a) * rx * 0.9, y - 0.4 + math.cos(a) * ry * 0.92, bz - 0.6], dtype=np.float32)
            tip = base + np.array([math.sin(a) * th, math.cos(a) * th, -2.6], dtype=np.float32)
            c.capsule(base, tip, 1.5, 0.45, HORN_DARK)
            c.paint_near_point(tip, 1.6, HORN)
    # Head and horn: a wedge like the bow of a ship.
    hy = y - 0.5 - 3.4 * head
    c.capsule((0.0, y, 9.0), (0.0, hy, 15.0), 5.0, 3.6, SKIN)
    s = c.sdf()
    s.cone((0.0, hy + 0.6, 14.0), (0.0, hy - 0.8 - 1.2 * head, 21.6), 5.4, 0.9)
    m = c.fill_sdf(s, HORN)
    c.paint_mask(m & (c.gy < hy - 1.2), HORN_DARK)
    c.capsule((-6.6, hy + 2.6, 13.6), (-8.8, hy + 4.6, 18.0), 1.4, 0.6, HORN)
    c.capsule((6.6, hy + 2.6, 13.6), (8.8, hy + 4.6, 18.0), 1.4, 0.6, HORN)
    c.capsule((-6.8, hy + 2.4, 13.4), (6.8, hy + 2.4, 13.4), 1.9, 1.9, PLATE)
    for sx in (-1.0, 1.0):
        c.ellipsoid((sx * 4.4, hy + 1.0, 16.2), (1.1, 1.0, 1.2), EYE, glow=vox.GLOW_OWN)
    c.fill_interior(SKIN)
    if over is not None:
        c.filled = c.filled[:, ::-1, :].copy()
        c.rgb = c.rgb[:, ::-1, :].copy()
        c.glow = c.glow[:, ::-1, :].copy()
        c.ground()
    return c


def build():
    """Everything a thornback does, whole and with its armour cracked."""
    tau = math.tau
    return vox.ModelDef("thornback", 16, [
        ("walk", [_thornback(phase=i * tau / 4) for i in range(4)]),
        ("scrape", [_thornback(low=0.5, head=1.0, scrape=1.0 + i * tau / 3) for i in range(3)]),
        ("charge", [_thornback(phase=i * tau / 3, low=0.4, head=0.8, up=0.5 * (i % 2)) for i in range(3)]),
        ("over", [_thornback(over=i * tau / 3) for i in range(3)]),
        ("cracked", [_thornback(phase=i * tau / 4, cracked=True) for i in range(4)]),
    ])
