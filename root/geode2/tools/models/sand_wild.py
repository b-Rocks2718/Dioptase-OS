"""Creatures of the sandbox that belong to its woods and skies: puffcap, nightwing, spindle.

A puffcap is a fat mushroom on two feet that is cross about everything; struck, it fills
with air until it is a ball. A nightwing is a kite of dark skin with one eye. A spindle is
mostly legs: standing still it is a dead young tree, until its lamp opens.
"""
import math
import numpy as np
import vox

CAP = (0.78, 0.20, 0.18)
CAP_DARK = (0.50, 0.10, 0.14)
CAP_SPOT = (0.98, 0.90, 0.76)
STEM = (0.92, 0.82, 0.64)
STEM_DARK = (0.70, 0.56, 0.42)
GILL = (0.86, 0.62, 0.48)
FACE = (0.20, 0.10, 0.12)
FOOT = (0.56, 0.36, 0.26)


def _puffcap(phase=None, lean=0.0, stamp=0.0, air=0.0, dizzy=False):
    """phase: of its waddle; lean: 0 upright .. 1 head down; air: 0 as it is .. 1 a ball."""
    c = vox.Canvas(26, 26, 26)
    side = 0.0 if phase is None else 1.0 * math.sin(phase)
    y0 = 2.0 + (0.6 * abs(math.sin(phase)) if phase is not None else 0.0) + 2.6 * air
    r = 4.4 + 3.2 * air
    h = 4.8 + 2.0 * air
    fwd = 4.0 * lean
    # Feet.
    for sx in (-1.0, 1.0):
        up = 0.0
        if phase is not None:
            up = max(0.0, sx * math.sin(phase)) * 1.8
        if stamp and sx > 0:
            up = stamp * 2.6
        c.ellipsoid((sx * (2.4 + 1.2 * air), 1.0 + up + 0.9 * air, 0.6), (1.7, 1.2, 2.3), FOOT)
    # Body: a stem that is wider below.
    b = c.sdf()
    b.ellipsoid((side * 0.3, y0 + h * 0.55, 0.0), (r, h * 0.72, r))
    m = c.fill_sdf(b, STEM)
    c.paint_mask(m & (c.gy < y0 + 1.6), STEM_DARK)
    # Cap: a dome that hangs over, tipped forward when it butts.
    top = np.array([side * 0.8, y0 + h * 1.05 - 1.6 * lean, fwd], dtype=np.float32)
    rot = vox.rot_matrix(pitch=48.0 * lean, roll=side * 5.0)
    cr = 7.4 + 1.6 * air
    ch = 5.4 - 1.4 * air
    s = c.sdf()
    s.ellipsoid(top, (cr, ch, cr), rot=rot)
    cut = c.sdf()
    cut.ellipsoid(top + rot @ np.array([0.0, -ch * 0.95, 0.0], dtype=np.float32), (cr * 1.2, ch * 0.9, cr * 1.2), rot=rot)
    s.combine(cut, op="sub")
    cap = c.fill_sdf(s, CAP)
    # Spots of three sizes, and the rim darker.
    lx, ly, lz = vox._local_coords(c.gx, c.gy, c.gz, top, rot)
    c.paint_mask(cap & (ly < ch * 0.12), CAP_DARK)
    for ax, az, rr in ((0.0, 0.0, 2.1), (4.2, 2.6, 1.6), (-4.0, 3.2, 1.7), (3.0, -4.4, 1.5), (-3.4, -3.6, 1.4), (0.2, 5.8, 1.3)):
        c.paint_mask(cap & ((lx - ax) ** 2 + (lz - az) ** 2 < rr * rr) & (ly > 0.6), CAP_SPOT)
    # Face: two slanting brows, small eyes, a mouth that turns down (or a round one, full of air).
    fy = y0 + h * 0.62 - 1.2 * lean
    fz = r + 0.4
    for sx in (-1.0, 1.0):
        if dizzy:
            for d in (-1, 0, 1):
                c.put(sx * 2.0 + d, fy + d, fz - 0.4, FACE)
                c.put(sx * 2.0 + d, fy - d, fz - 0.4, FACE)
        else:
            for d in range(3):
                c.put(sx * (1.2 + d), fy + 1.0 + d * 0.7, fz - 0.5 - d * 0.35, FACE)
                c.put(sx * (1.2 + d), fy + 1.0 + d * 0.7, fz - 1.5 - d * 0.35, FACE)
            c.ellipsoid((sx * 2.0, fy, fz - 0.8), (0.8, 0.9, 0.9), FACE)
    if air > 0.3:
        c.ellipsoid((0.0, fy - 2.6, fz - 0.8), (1.3, 1.2, 1.0), FACE)
    else:
        for d in range(-1, 2):
            c.put(d, fy - 2.4 - abs(d) * 0.8, fz - 0.8, FACE)
            c.put(d, fy - 2.4 - abs(d) * 0.8, fz - 1.6, FACE)
    c.fill_interior(STEM)
    return c


def puffcap():
    """Everything a puffcap does."""
    return vox.ModelDef("puffcap", 16, [
        ("walk", [_puffcap(phase=i * math.tau / 4) for i in range(4)]),
        ("stamp", [_puffcap(lean=0.45, stamp=1.0), _puffcap(lean=0.6)]),
        ("butt", [_puffcap(phase=0.8, lean=1.0)]),
        ("air", [_puffcap(air=1.0), _puffcap(air=0.86)]),
        ("dizzy", [_puffcap(phase=0.9, dizzy=True), _puffcap(phase=-0.9, dizzy=True)]),
    ])


SKIN = (0.17, 0.14, 0.26)
SKIN_LIGHT = (0.36, 0.28, 0.48)
BONE = (0.62, 0.52, 0.66)
HOT = (1.00, 0.46, 0.20)
HOT_CORE = (1.00, 0.92, 0.60)


def _nightwing(flap=0.0, fold=0.0, wide=1.0, eye=1.0, ground=False, crumple=0.0):
    """flap: degrees the wings are up; fold: 0 spread .. 1 swept back; eye: how far it is open."""
    c = vox.Canvas(48, 40, 26)
    y = 3.0 if ground else 11.0
    a = math.radians(flap)
    # Two sheets of skin on each side: from the shoulder to the tip, from the tip to the tail.
    nose = np.array([0.0, y + 0.6, 7.0], dtype=np.float32)
    tail = np.array([0.0, y, -9.0], dtype=np.float32)
    for sx in (-1.0, 1.0):
        span = (17.0 - 9.0 * fold) * wide
        tip = np.array([sx * span * math.cos(a), y + span * math.sin(a), 1.5 - 9.0 * fold], dtype=np.float32)
        mid = np.array([sx * span * 0.52 * math.cos(a), y + span * 0.52 * math.sin(a) + 1.2 - 3.0 * crumple, -6.0 - 3.0 * fold], dtype=np.float32)
        m1 = c.sheet(nose, tip, tail, mid, thickness=0.75, color=SKIN)
        c.sheet((sx * 0.6, y, 0.0), tip, tail, mid, thickness=0.7, color=SKIN)
        c.capsule(nose, tip, 0.95, 0.6, BONE)
        c.capsule((0.0, y + 0.4, 1.0), mid, 0.8, 0.5, SKIN_LIGHT)
        c.paint_near_point(tip, 1.8, HOT, glow=vox.GLOW_OWN)
    # The body, and a tail that ends in a small kite.
    c.capsule((0.0, y, -8.0), (0.0, y + 0.6, 6.0), 1.2, 2.2, SKIN_LIGHT)
    c.capsule((0.0, y, -8.0), (0.0, y - 0.8 if not ground else y - 1.4, -16.0), 0.8, 0.5, SKIN_LIGHT)
    c.ellipsoid((0.0, y - 0.8 if not ground else y - 1.4, -17.0), (2.4, 0.8, 2.0), SKIN)
    # One eye, in front and seen from below as well.
    if eye > 0.0:
        c.ellipsoid((0.0, y + 0.2, 7.4), (2.3, 2.3 * eye, 2.0), HOT, glow=vox.GLOW_OWN)
        c.ellipsoid((0.0, y + 0.1, 8.8), (1.0, 1.1 * eye, 1.1), HOT_CORE, glow=vox.GLOW_OWN)
    else:
        c.ellipsoid((0.0, y + 0.2, 7.4), (2.3, 2.0, 2.0), SKIN_LIGHT)
        for d in range(-2, 3):
            c.put(d, y, 9.0, HOT, vox.GLOW_OWN)
    if ground:
        c.ground()
    return c


def nightwing():
    """Everything a nightwing does."""
    return vox.ModelDef("nightwing", 16, [
        ("glide", [_nightwing(4.0), _nightwing(20.0), _nightwing(6.0), _nightwing(-14.0)]),
        ("cry", [_nightwing(34.0, wide=0.95, eye=1.25), _nightwing(44.0, wide=0.95, eye=1.4)]),
        ("dive", [_nightwing(8.0, fold=1.0, eye=1.2), _nightwing(-4.0, fold=1.0, eye=1.2)]),
        ("down", [_nightwing(24.0, fold=0.3, wide=0.8, eye=0.0, ground=True, crumple=1.0), _nightwing(4.0, fold=0.2, wide=0.8, eye=0.0, ground=True), _nightwing(38.0, fold=0.4, wide=0.8, eye=0.0, ground=True, crumple=1.0)]),
    ])


BARK = (0.42, 0.32, 0.26)
BARK_DARK = (0.24, 0.17, 0.16)
BARK_LIGHT = (0.62, 0.50, 0.40)
LID = (0.34, 0.25, 0.22)
LAMP = (0.60, 0.92, 1.00)
LAMP_CORE = (0.96, 1.00, 1.00)


def _spindle(phase=None, lamp=0.0, crouch=0.0, arms=0.0, droop=0.0):
    """lamp: 0 shut .. 1 wide open; arms: the two front legs lifted; droop: it hangs its head."""
    c = vox.Canvas(34, 34, 48)
    y = 33.0 - 6.0 * crouch - 4.0 * droop
    hub = np.array([0.0, y, 0.0], dtype=np.float32)
    # Four legs, each with a high knee.
    for i, (sx, sz) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        ph = 0.0 if phase is None else math.sin(phase + (0 if i in (0, 3) else math.pi))
        lift = 0.0 if phase is None else max(0.0, math.cos(phase + (0 if i in (0, 3) else math.pi))) * 3.0
        spread = 6.0 + 2.4 * crouch
        knee = hub + np.array([sx * spread * 0.9, 2.0 + 4.0 * crouch, sz * spread * 0.8 + ph * 1.6], dtype=np.float32)
        foot = np.array([sx * (spread + 2.0), 0.4 + lift, sz * (spread + 1.0) + ph * 4.0], dtype=np.float32)
        if arms and sz > 0:
            knee = hub + np.array([sx * 7.0, 5.0 * arms, 4.0], dtype=np.float32)
            foot = hub + np.array([sx * 4.0, 11.0 * arms, 9.0], dtype=np.float32)
        c.capsule(hub, knee, 1.1, 0.85, BARK)
        c.capsule(knee, foot, 0.95, 0.6, BARK_DARK)
        c.ellipsoid(knee, (1.25, 1.25, 1.25), BARK_LIGHT)
    # The body: a knot of wood, with some twigs that stand up like a bare crown.
    head = hub + np.array([0.0, 1.5 - 2.0 * droop, 1.5 + 2.0 * droop], dtype=np.float32)
    c.ellipsoid(hub, (3.0, 3.4, 3.0), BARK)
    c.ellipsoid(head, (3.4, 3.4, 3.4), BARK)
    for tx, tz, th in ((-2.4, -1.0, 8.0), (1.8, -2.0, 9.5), (0.0, 0.6, 7.0), (3.2, 0.4, 5.5), (-3.8, 1.0, 5.0)):
        tip = hub + np.array([tx * 1.9, 3.0 + th * (1.0 - 0.4 * droop), tz * 1.8 - 1.5], dtype=np.float32)
        c.capsule(hub + np.array([tx * 0.4, 2.4, tz * 0.4], dtype=np.float32), tip, 0.8, 0.5, BARK_DARK)
    # The lamp in front.
    eye = head + np.array([0.0, 0.2, 2.6], dtype=np.float32)
    if lamp > 0.0:
        c.ellipsoid(eye, (1.4 + 1.5 * lamp, 1.0 + 1.9 * lamp, 1.5), LAMP, glow=vox.GLOW_OWN)
        c.ellipsoid(eye + np.array([0.0, 0.0, 0.9], dtype=np.float32), (0.7 + 1.2 * lamp, 0.6 + 1.3 * lamp, 1.2), LAMP_CORE, glow=vox.GLOW_OWN)
    else:
        c.ellipsoid(eye, (2.2, 2.0, 1.4), LID)
    return c


def spindle():
    """Everything a spindle does."""
    return vox.ModelDef("spindle", 16, [
        ("still", [_spindle()]),
        ("walk", [_spindle(phase=i * math.tau / 4, lamp=0.35) for i in range(4)]),
        ("eye", [_spindle(lamp=0.5, crouch=0.2), _spindle(lamp=0.8, crouch=0.35), _spindle(lamp=1.1, crouch=0.5)]),
        ("arms", [_spindle(lamp=0.3, arms=0.6), _spindle(lamp=0.3, arms=1.0)]),
        ("droop", [_spindle(phase=0.5, lamp=0.12, droop=0.8), _spindle(phase=-0.5, lamp=0.12, droop=1.0)]),
    ])


def build():
    return [puffcap(), nightwing(), spindle()]
