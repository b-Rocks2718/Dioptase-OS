"""The Tidewyrm, who sleeps under the blue heart: a serpent in plates of blue porcelain.

Its back is all armour, dark and glazed, with a pale seam at every plate and a sail of thin skin
along it; its belly is the colour of the inside of a shell and has no armour at all, and one sees
it when the sea has left it lying. Antlers of red coral grow out of its brows. In its throat it
carries a pearl that burns: shut jaws hide it. The pieces of the body are as long as they are
thick, so that a row of them bends every way.
"""
import math
import numpy as np
import vox

PLATE = (0.13, 0.24, 0.50)
PLATE_DEEP = (0.07, 0.13, 0.32)
PLATE_LIGHT = (0.32, 0.56, 0.84)
GLAZE = (0.72, 0.88, 0.98)
SAIL = (0.24, 0.72, 0.78)
SAIL_EDGE = (0.70, 0.98, 0.94)
BELLY = (0.96, 0.84, 0.74)
BELLY_LINE = (0.80, 0.58, 0.54)
CORAL = (0.90, 0.28, 0.26)
CORAL_TIP = (1.00, 0.68, 0.52)
TOOTH = (0.98, 0.96, 0.88)
EYE = (1.00, 0.84, 0.30)
EYE_DIM = (0.45, 0.42, 0.40)
PEARL = (1.00, 0.86, 0.40)
PEARL_HOT = (1.00, 0.98, 0.84)
THROAT = (0.62, 0.16, 0.26)


def _head(jaw=0.0, pearl=0, dazed=False, flare=0.4):
    """The head, 4 blocks long along +z; jaw: degrees it is open, flare: how far the fins at its
    cheeks stand off."""
    c = vox.Canvas(40, 42, 40)
    y = 14.0
    hinge = np.array([0.0, y - 1.0, -2.0])
    up = vox.rot_matrix(pitch=-jaw * 0.42)
    down = vox.rot_matrix(pitch=jaw * 0.58)

    def u(px, py, pz):
        return hinge + up @ np.array([px, py, pz])

    def d(px, py, pz):
        return hinge + down @ np.array([px, py, pz])

    # The neck, and in it the pearl.
    s = c.sdf()
    s.capsule((0.0, y, -17.0), (0.0, y + 0.5, -3.0), 7.0, 7.4)
    m = c.fill_sdf(s, PLATE)
    c.paint_mask(m & (c.gy < y - 3.0), BELLY)
    # Skull and snout.
    s = c.sdf()
    s.ellipsoid(u(0, 3.4, 0.0), (7.8, 5.4, 8.0), rot=up)
    s.capsule(u(0, 2.8, 4.0), u(0, 1.8, 16.0), 5.6, 3.5, k=2.0)
    m = c.fill_sdf(s, PLATE)
    c.paint_near_line(u(0, 9.0, -5.0), u(0, 5.6, 17.0), 2.2, PLATE_LIGHT, mask=m)
    for i in range(4):
        z = -4.0 + i * 5.2
        c.paint_near_line(u(-9, 5.0, z), u(0, 9.0 - i * 0.9, z + 1.6), 0.8, GLAZE, mask=m)
        c.paint_near_line(u(9, 5.0, z), u(0, 9.0 - i * 0.9, z + 1.6), 0.8, GLAZE, mask=m)
    # The lower jaw: pale.
    s = c.sdf()
    s.capsule(d(0, -2.4, 0.0), d(0, -2.2, 14.0), 4.8, 2.7)
    m = c.fill_sdf(s, BELLY)
    c.paint_near_line(d(0, -5.0, 0), d(0, -4.0, 16), 1.6, BELLY_LINE, mask=m)
    if jaw > 8:
        c.ellipsoid(u(0, -0.6, 2.0), (4.4, 1.2, 9.0), THROAT, rot=up)
        c.ellipsoid(d(0, 0.4, 5.0), (3.2, 0.9, 8.0), THROAT, rot=down)
        col = PEARL_HOT if pearl > 1 else PEARL if pearl else (0.80, 0.70, 0.58)
        c.ellipsoid(hinge + np.array([0.0, 0.4, 3.0]), (3.6, 3.6, 3.6), col, glow=vox.GLOW_OWN if pearl else vox.GLOW_NONE)
        for i in range(5):
            z = 4.0 + i * 2.7
            for sx in (-1, 1):
                w = 3.9 - i * 0.42
                c.capsule(u(sx * w, 0.2, z), u(sx * w, -2.6, z + 0.5), 0.8, 0.4, TOOTH)
                c.capsule(d(sx * (w - 0.6), 0.2, z), d(sx * (w - 0.6), 2.6, z + 0.3), 0.75, 0.4, TOOTH)
    else:
        for i in range(5):
            for sx in (-1, 1):
                c.capsule(u(sx * (5.0 - i * 0.5), 0.6, 3.0 + i * 2.8), u(sx * (5.2 - i * 0.5), -2.4, 3.6 + i * 2.8), 0.75, 0.4, TOOTH)
    for sx in (-1, 1):
        # Eyes deep under the brows, and the coral that grows there.
        c.ellipsoid(u(sx * 6.0, 4.6, 5.6), (1.6, 1.5, 2.0), EYE_DIM if dazed else EYE, glow=vox.GLOW_NONE if dazed else vox.GLOW_OWN)
        c.ellipsoid(u(sx * 5.8, 6.6, 5.0), (2.4, 1.3, 3.8), PLATE_DEEP, rot=up)
        a = u(sx * 4.6, 7.0, 0.0)
        b = u(sx * 8.4, 13.5, -5.0)
        e = u(sx * 11.5, 18.0, -12.0)
        c.capsule(a, b, 1.6, 1.25, CORAL)
        c.capsule(b, e, 1.25, 0.7, CORAL)
        for t, l in ((0.5, (2.6, 4.2, 2.4)), (0.95, (-1.8, 5.0, 1.6))):
            p = a + (b - a) * t
            c.capsule(p, p + np.array([sx * l[0], l[1], l[2]]), 1.0, 0.6, CORAL)
            c.paint_near_point(p + np.array([sx * l[0], l[1], l[2]]), 1.6, CORAL_TIP)
        c.paint_near_point(e, 2.2, CORAL_TIP)
        # The fins at its cheeks.
        for i in range(3):
            tip = np.array([sx * (8.0 + 10.0 * flare), y - 1.0 + i * 4.6 * (0.5 + flare), -11.0 - i * 1.5 + 5.0 * flare])
            r = np.array([sx * 6.6, y - 1.0 + i * 2.2, -3.0])
            c.sheet(r, tip, r + np.array([0, 2.0, -3.0]), tip + np.array([0, 2.6, -3.4]), thickness=0.75, color=SAIL)
            c.capsule(r, tip, 0.8, 0.5, SAIL_EDGE)
    return c


def _piece(r=6.8, belly=False, lit=False, sail=0.5, fins=0.0):
    """A piece of the body, two blocks long; belly: it lies on its back."""
    c = vox.Canvas(32, 22, 26)
    y = 7.6
    s = c.sdf()
    s.capsule((0.0, y, -5.4), (0.0, y, 5.4), r, r)
    m = c.fill_sdf(s, PLATE)
    side = -1.0 if belly else 1.0
    h = (c.gy - y) * side
    c.paint_mask(m & (h < -1.6), BELLY)
    c.paint_mask(m & (h < -1.6) & (np.mod(c.gz + 30.0, 3.6) < 0.9), BELLY_LINE)
    c.paint_mask(m & (h > r * 0.55), PLATE_LIGHT)
    # The rim of the plate, that lies over the next one.
    c.paint_mask(m & (h >= -1.6) & (np.abs(c.gz + 1.6 + np.abs(c.gx) * 0.5) < 0.9), GLAZE)
    c.paint_mask(m & (h >= -1.6) & (h < -0.6), PLATE_DEEP)
    if lit:
        c.paint_mask(m & (np.abs(h) < 0.9) & (np.mod(c.gz + 30.0, 4.0) < 2.4), SAIL_EDGE, glow=vox.GLOW_OWN)
    if not belly and sail > 0.0:
        top = y + r
        c.sheet((0.0, top - 1.5, 7.0), (0.0, top + 5.0 * sail, 3.0), (0.0, top - 1.5, -7.0), (0.0, top + 6.6 * sail, -7.6), thickness=0.75, color=SAIL)
        c.capsule((0.0, top - 1.0, 5.0), (0.0, top + 6.4 * sail, -1.0), 0.8, 0.5, SAIL_EDGE)
    if fins:
        for sx in (-1, 1):
            c.sheet((sx * (r - 1.0), y, 3.0), (sx * (r + 7.5 * fins), y - 2.5, -3.0), (sx * (r - 1.0), y, -3.0), (sx * (r + 5.0 * fins), y - 3.0, -8.0), thickness=0.8, color=SAIL)
            c.capsule((sx * (r - 1.0), y, 3.0), (sx * (r + 7.5 * fins), y - 2.5, -3.0), 0.9, 0.6, SAIL_EDGE)
    c.fill_interior(PLATE_DEEP)
    return c


def _tail(flat=0.0):
    """The end: thin, with a fluke that stands upright or lies."""
    c = vox.Canvas(36, 30, 30)
    y = 8.0
    c.capsule((0.0, y, 11.0), (0.0, y, -4.0), 4.4, 1.8, PLATE)
    c.paint_mask(c.filled & (c.gy < y - 1.2), BELLY)
    for s in (-1, 1):
        if flat:
            c.sheet((0, y, -2), (s * 15, y, -12), (0, y, -6), (s * 9, y, -13), thickness=0.85, color=SAIL)
            c.capsule((0, y, -2), (s * 15, y, -12), 1.0, 0.6, SAIL_EDGE)
        else:
            c.sheet((0, y, -2), (0, y + s * 7 + 4, -12), (0, y, -6), (0, y + s * 4, -13), thickness=0.85, color=SAIL)
            c.capsule((0, y, -2), (0, y + s * 7 + 4, -12), 1.0, 0.6, SAIL_EDGE)
    return c


def _jet(i):
    """A piece of the water it spits: two blocks of rushing white and blue."""
    c = vox.Canvas(18, 18, 18)
    y = 8.0
    ang = np.arctan2(c.gy - y, c.gx)
    rad = np.sqrt(c.gx ** 2 + (c.gy - y) ** 2)
    m = c.fill_mask(np.broadcast_to(rad < 5.0 + 1.4 * np.sin(ang * 3.0 + c.gz * 0.6 + i * 2.1), c.filled.shape), SAIL, glow=vox.GLOW_OWN)
    c.fill_mask(np.broadcast_to((rad < 6.4) & (np.sin(ang * 5.0 - c.gz * 0.9 + i * 2.1) > 0.45), c.filled.shape), GLAZE, glow=vox.GLOW_OWN)
    c.fill_mask(np.broadcast_to(rad < 2.4, c.filled.shape), (1.0, 1.0, 1.0), glow=vox.GLOW_OWN)
    return c


def build():
    head = vox.ModelDef("wyrm_head", 8, [
        ("shut", [_head()]), ("opens", [_head(20.0, 1, flare=0.7), _head(38.0, 1, flare=0.9)]), ("open", [_head(56.0, 2, flare=1.0), _head(50.0, 1, flare=0.9)]),
        ("dazed", [_head(30.0, 1, dazed=True, flare=0.1), _head(38.0, 2, dazed=True, flare=0.2)])])
    body = vox.ModelDef("wyrm_body", 8, [
        ("back", [_piece(), _piece(lit=True)]), ("fins", [_piece(fins=1.0), _piece(lit=True, fins=1.0)]), ("belly", [_piece(belly=True), _piece(belly=True, fins=0.6)]),
        ("thin", [_piece(r=5.2, sail=0.45), _piece(r=5.2, lit=True, sail=0.45), _piece(r=5.2, belly=True)])])
    tail = vox.ModelDef("wyrm_tail", 8, [("upright", [_tail()]), ("flat", [_tail(1.0)])])
    jet = vox.ModelDef("wyrm_jet", 8, [("runs", [_jet(0), _jet(1), _jet(2)])])
    return [head, body, tail, jet]
