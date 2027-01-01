"""The Rootmother, who sleeps under the green heart: a bulb as high as a house, the bud she looks
with, the pieces her arms are strung from, and the thorns that break out of the floor.

The bulb wears papery skins, dark plum below and moss green above, split by veins that shine. The
bud lies along +z, for it always looks at somebody: shut it is a spike of thorny sepals, open a
wheel of crimson petals round a core of gold, and that gold is the only warm light she has. So
whoever sees gold sees where to strike.
"""
import math
import numpy as np
import vox

SKIN_LOW = (0.46, 0.24, 0.42)
SKIN_MID = (0.66, 0.42, 0.40)
SKIN_TOP = (0.52, 0.70, 0.32)
SKIN_LIGHT = (0.84, 0.76, 0.50)
VEIN = (0.36, 1.00, 0.48)
ROOT = (0.50, 0.34, 0.24)
ROOT_LIGHT = (0.74, 0.56, 0.36)
SEPAL = (0.30, 0.52, 0.24)
SEPAL_TIP = (0.52, 0.66, 0.28)
PETAL = (0.88, 0.16, 0.30)
PETAL_DEEP = (0.56, 0.08, 0.28)
PETAL_EDGE = (0.96, 0.44, 0.44)
CORE = (1.00, 0.86, 0.36)
CORE_HOT = (1.00, 0.98, 0.78)
THORN = (0.86, 0.80, 0.58)
STALK = (0.42, 0.62, 0.28)
STALK_DARK = (0.24, 0.38, 0.20)
DRY = (0.50, 0.44, 0.36)
DRY_LIGHT = (0.66, 0.58, 0.46)


def _bulb(swell=0.0, veins=1.0, dry=False, split=False):
    """The bulb, 48 wide; swell: how full she is, veins: how brightly they shine, 0 .. 1."""
    c = vox.Canvas(48, 48, 46)
    r = 17.0 + 1.6 * swell
    h = 17.5 + 0.8 * swell
    s = c.sdf()
    s.ellipsoid((0.0, h - 2.0, 0.0), (r, h, r))
    s.cone((0.0, h * 1.35, 0.0), (0.0, 43.0, 0.0), r * 0.72, 4.6, k=5.0)
    m = c.fill_sdf(s, DRY if dry else SKIN_MID)
    ang = np.arctan2(c.gz, c.gx)
    rad = np.sqrt(c.gx ** 2 + c.gz ** 2)
    if dry:
        c.paint_gradient_y(0.0, 40.0, DRY, DRY_LIGHT, mask=m)
    else:
        c.paint_gradient_y(2.0, 17.0, SKIN_LOW, SKIN_MID, mask=m)
        c.paint_gradient_y(17.0, 34.0, SKIN_MID, SKIN_TOP, mask=m & (c.gy > 17.0))
    # Ribs of the skins: a lighter line on every twelfth of the way round, bending with the height.
    bend = ang + c.gy * 0.018
    rib = np.abs(np.sin(bend * 6.0))
    c.paint_mask(m & (rib < 0.13), DRY if dry else SKIN_LIGHT)
    # Old skins that have peeled off below: a torn rim.
    torn = 13.0 + 3.0 * np.sin(ang * 5.0) + 2.0 * np.sin(ang * 11.0 + 1.0)
    c.paint_mask(m & (np.abs(c.gy - torn) < 0.9), DRY_LIGHT if dry else SKIN_LIGHT)
    if not dry and veins > 0.0:
        shine = m & (np.abs(np.sin(bend * 3.0 + 0.55)) < 0.05 + 0.05 * veins) & (c.gy > 5.0) & (c.gy < 14.0 + 26.0 * veins)
        c.paint_mask(shine, VEIN, glow=vox.glow_crystal("green"))
    # Roots that hold her: ten thick toes going down into the floor.
    for i in range(10):
        a = i * math.tau / 10 + 0.2 * math.sin(i * 2.3)
        ca, sa = math.cos(a), math.sin(a)
        far = 21.5 + 1.5 * math.sin(i * 1.7)
        c.capsule((ca * 11.0, 9.0, sa * 11.0), (ca * 18.0, 4.5, sa * 18.0), 3.4, 2.6, DRY if dry else ROOT)
        c.capsule((ca * 18.0, 4.5, sa * 18.0), (ca * far, 0.5, sa * far), 2.6, 1.5, DRY_LIGHT if dry else ROOT_LIGHT)
    # Thorns in a crown where the neck begins.
    for i in range(7):
        a = i * math.tau / 7 + 0.3
        ca, sa = math.cos(a), math.sin(a)
        c.capsule((ca * 9.5, 31.0, sa * 9.5), (ca * 15.5, 36.0, sa * 15.5), 1.5, 0.5, DRY_LIGHT if dry else THORN)
    if split:
        # A wound from top to bottom out of which the light runs.
        cut = m & (np.abs(c.gx + 1.6 * np.sin(c.gy * 0.35)) < 1.5) & (c.gz > 0.0) & (c.gy > 6.0)
        c.paint_mask(cut, CORE, glow=vox.GLOW_OWN)
    c.fill_interior(DRY if dry else SKIN_LOW)
    return c


def _bud(open_=0.0, core=1.0, dry=False, wilt=0.0):
    """The bud, its axis along +z: open_ 0 shut .. 1 a wheel; core 0 dark .. 1 burning."""
    c = vox.Canvas(48, 44, 46, cz=14.0)
    y = 22.0
    # The knob it sits on.
    c.ellipsoid((0.0, y, -4.0), (6.2, 6.2, 6.0), DRY if dry else STALK)
    # The core, seen as soon as the petals part.
    if open_ > 0.12:
        rc = 3.4 + 3.4 * open_
        c.ellipsoid((0.0, y, 5.0), (rc, rc, 3.4), CORE if not dry else DRY_LIGHT, glow=vox.GLOW_OWN if core > 0.1 and not dry else vox.GLOW_NONE)
        if core > 0.5 and not dry:
            c.ellipsoid((0.0, y, 7.4), (rc * 0.55, rc * 0.55, 1.8), CORE_HOT, glow=vox.GLOW_OWN)
        # Stamens like teeth round it.
        for i in range(10):
            a = i * math.tau / 10
            ca, sa = math.cos(a), math.sin(a)
            c.capsule((ca * rc, y + sa * rc, 5.0), (ca * (rc + 1.8 * open_), y + sa * (rc + 1.8 * open_), 11.0 - 2.0 * open_), 0.8, 0.55, DRY if dry else CORE)
    # Petals, eight, and between and behind them six sepals. Each is a sheet from the knob outwards.
    for ring, count, col, edge, long_, thick, back in (
            (0, 8, PETAL, PETAL_EDGE, 21.0, 1.05, 0.0), (1, 6, SEPAL, SEPAL_TIP, 18.0, 1.15, -2.0)):
        for i in range(count):
            a = (i + 0.5 * ring) * math.tau / count
            u = np.array([math.cos(a), math.sin(a), 0.0])
            v = np.array([-math.sin(a), math.cos(a), 0.0])
            f = np.array([0.0, 0.0, 1.0])
            # The angle it leans out by: shut it lies along the axis.
            lean = math.radians(14.0 + (78.0 + 16.0 * ring) * open_)
            out = math.sin(lean) * u + math.cos(lean) * f
            root = np.array([0.0, y, back]) + u * (4.6 if ring == 0 else 5.4)
            mid = root + out * long_ * 0.55 + u * (2.4 * (1.0 - open_))
            curl = u * (-3.6 * (1.0 - open_)) + f * (4.0 * open_ + 2.0)
            tip = root + out * long_ * 0.92 + curl
            if wilt:
                tip = tip + np.array([0.0, -7.0 * wilt, -2.0 * wilt])
                mid = mid + np.array([0.0, -2.5 * wilt, 0.0])
            w = 4.6 if ring == 0 else 3.6
            base_col = DRY if dry else col
            c.sheet(root - v * 2.4, root + v * 2.4, mid - v * w, mid + v * w, thickness=thick, color=PETAL_DEEP if ring == 0 and not dry else base_col)
            m = c.sheet(mid - v * w, mid + v * w, tip - v * 0.8, tip + v * 0.8, thickness=thick, color=base_col)
            c.paint_near_point(tip, 3.4, DRY_LIGHT if dry else edge, mask=m)
            if ring == 1:
                c.capsule(tip, tip + out * 2.2 + u * 0.6, 0.9, 0.45, DRY_LIGHT if dry else THORN)
    return c


def _bead(r, lit=False, thorns=2, turn=0.0, tip=False):
    """A piece of an arm: round, with a leaf-green back and thorns, so that a row of them looks like
    one thing from every side."""
    c = vox.Canvas(22, 22, 22)
    y = 8.0
    m = c.ellipsoid((0.0, y, 0.0), (r, r, r), STALK)
    ang = np.arctan2(c.gz, c.gx)
    c.paint_mask(m & (np.abs(np.sin(ang * 2.5 + c.gy * 0.3)) < 0.28), STALK_DARK)
    c.paint_mask(m & (c.gy < y - r * 0.55), STALK_DARK)
    if lit:
        c.paint_mask(m & (np.abs(np.sin(ang * 1.5 + c.gy * 0.35 + 0.7)) < 0.30), VEIN, glow=vox.glow_crystal("green"))
    for i in range(thorns):
        a = turn + i * math.tau / max(thorns, 1)
        ca, sa = math.cos(a), math.sin(a)
        c.capsule((ca * r * 0.8, y + r * 0.45, sa * r * 0.8), (ca * (r + 2.4), y + r * 0.9 + 1.2, sa * (r + 2.4)), 0.95, 0.45, THORN)
    if tip:
        c.capsule((0.0, y, 0.0), (0.0, y + r + 3.0, 0.0), r * 0.7, 0.6, THORN)
    c.fill_interior(STALK_DARK)
    return c


def _thorn(rise=1.0, lit=False, cut=0):
    """Roots that have broken out: a sheaf of bent spikes, the middle one two blocks high."""
    c = vox.Canvas(20, 20, 24)
    for i, (x, z, lx, lz, h, r) in enumerate(((0.0, 0.0, 1.0, -0.6, 20.0, 2.3), (3.6, 1.6, 3.6, 1.4, 13.0, 1.7), (-3.4, 2.4, -3.2, 2.6, 14.5, 1.7),
                                              (1.4, -3.8, 1.2, -3.2, 12.0, 1.6), (-2.6, -2.8, -3.4, -1.6, 10.0, 1.4))):
        top = h * rise
        if top < 1.5:
            continue
        mid = (x + lx * 0.7, top * 0.55, z + lz * 0.7)
        tip = (x + lx * 0.9, top, z + lz * 0.9)
        c.capsule((x, 0.0, z), mid, r, r * 0.8, ROOT)
        m = c.capsule(mid, tip, r * 0.8, 0.45, ROOT_LIGHT)
        c.paint_near_point(tip, 2.6, THORN, mask=m)
        if lit:
            c.paint_near_line((x, 1.0, z + 1.0), mid, 1.0, VEIN, glow=vox.glow_crystal("green"))
    # Earth thrown up around them.
    ang = np.arctan2(c.gz, c.gx)
    rad = np.sqrt(c.gx ** 2 + c.gz ** 2)
    c.fill_mask((rad < 7.5 + 1.5 * np.sin(ang * 5.0)) & (c.gy < 1.6 + 0.8 * np.sin(ang * 3.0 + 1.0)), SKIN_LOW, overwrite=False)
    return c


def _pod(lit=0):
    """What she throws: a seed as large as a head, with a burning seam."""
    c = vox.Canvas(16, 16, 16)
    m = c.ellipsoid((0.0, 7.0, 0.0), (4.6, 5.4, 4.6), SKIN_MID)
    ang = np.arctan2(c.gz, c.gx) + lit * 0.6
    c.paint_mask(m & (np.abs(np.sin(ang * 2.0)) < 0.34), CORE, glow=vox.GLOW_OWN)
    for i in range(4):
        a = i * math.tau / 4 + 0.4 + lit * 0.6
        c.capsule((math.cos(a) * 3.6, 8.5, math.sin(a) * 3.6), (math.cos(a) * 6.4, 10.5, math.sin(a) * 6.4), 0.9, 0.45, THORN)
    c.fill_interior(SKIN_LOW)
    return c


def build():
    bulb = vox.ModelDef("root_bulb", 8, [
        ("breathe", [_bulb(0.0), _bulb(0.5), _bulb(1.0)]), ("dim", [_bulb(0.0, veins=0.0)]), ("split", [_bulb(0.3, split=True)]), ("dry", [_bulb(dry=True)])])
    bud = vox.ModelDef("root_bud", 8, [
        ("shut", [_bud(0.0)]), ("opens", [_bud(0.18), _bud(0.45), _bud(0.75)]), ("open", [_bud(1.0), _bud(0.93, core=0.6)]),
        ("wilt", [_bud(0.9, core=0.6, wilt=0.5), _bud(0.95, dry=True, wilt=1.0)])])
    bead = vox.ModelDef("root_bead", 8, [
        ("big", [_bead(6.2, thorns=3), _bead(6.2, lit=True, thorns=3)]), ("mid", [_bead(5.0, turn=1.0), _bead(5.0, lit=True, turn=1.0)]),
        ("small", [_bead(4.0, turn=2.2), _bead(4.0, lit=True, turn=2.2)]), ("tip", [_bead(3.0, thorns=0, tip=True), _bead(3.0, lit=True, thorns=0, tip=True)])])
    thorn = vox.ModelDef("root_thorn", 8, [("rise", [_thorn(0.18, lit=True), _thorn(0.55, lit=True), _thorn(1.0, lit=True), _thorn(1.0)])])
    pod = vox.ModelDef("root_pod", 8, [("glow", [_pod(0), _pod(1), _pod(2)])])
    return [bulb, bud, bead, thorn, pod]
