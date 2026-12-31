"""The Carillon, who sleeps under the violet heart: four bells on top of each other, the great one
below and the small one above, on four stilts of old wood shod with brass.

Each bell wears a band in a colour of its own, which burns while its note is due, and the same four
stand as small bells in the floor of the hall. The great one is hollow, for one can get into it;
there the clapper hangs, and that is of gold.
"""
import math
import numpy as np
import vox

BRONZE = (0.52, 0.36, 0.26)
BRONZE_DARK = (0.30, 0.20, 0.20)
BRONZE_LIGHT = (0.82, 0.62, 0.38)
GREEN_RUST = (0.34, 0.54, 0.48)
INSIDE = (0.20, 0.14, 0.18)
ROOF = (0.36, 0.22, 0.50)
ROOF_LIGHT = (0.60, 0.42, 0.74)
WOOD = (0.40, 0.26, 0.22)
WOOD_LIGHT = (0.58, 0.40, 0.30)
BRASS = (0.86, 0.66, 0.34)
GOLD = (1.00, 0.84, 0.32)
GOLD_HOT = (1.00, 0.98, 0.76)
BANDS = [(0.22, 0.46, 1.00), (0.20, 0.92, 0.56), (1.00, 0.36, 0.66), (0.94, 0.96, 1.00)]
BANDS_DIM = [(0.14, 0.22, 0.50), (0.12, 0.40, 0.30), (0.50, 0.18, 0.34), (0.56, 0.58, 0.66)]


def _profile(t):
    """How wide a bell is at a height, 0 the rim .. 1 the crown, of its widest."""
    waist = 0.88 - 0.31 * ((t - 0.11) / 0.69) * (1.4 - 0.4 * (t - 0.11) / 0.69)
    crown = 0.57 * np.sqrt(np.clip(1.0 - ((t - 0.80) / 0.21) ** 2, 0.0, 1.0))
    return np.where(t < 0.11, 1.0 - 1.09 * t, np.where(t < 0.80, waist, crown))


def _bell(c, r, h, y0, n, lit=False, wall=0.0, lean=0.0, roof=True, crack=0.0, petals=0.0):
    """A bell of radius r and height h whose rim is at y0; n: which of the four; wall: so thick, 0 it
    is solid; lean: how far it has swung, in degrees; crack 0 .. 1; petals: opened like a flower."""
    a = math.radians(lean)
    top = y0 + h
    # It swings round its crown.
    ry = (c.gy - top) * math.cos(a) - c.gz * math.sin(a) + top
    rz = (c.gy - top) * math.sin(a) + c.gz * math.cos(a)
    t = (ry - y0) / h
    rad = np.sqrt(c.gx ** 2 + rz ** 2)
    ang = np.arctan2(rz, c.gx)
    wide = r * _profile(np.clip(t, 0.0, 1.0))
    if petals:
        wide = wide + petals * r * 0.55 * np.clip(1.0 - t, 0.0, 1.0) ** 1.5
    body = (t >= 0.0) & (t <= 1.0) & (rad <= wide)
    if wall:
        body &= (rad >= wide - wall) | (t > 0.93)
    if petals:
        body &= np.abs(np.sin(ang * 3.0)) > 0.16 + 0.5 * petals * np.clip(1.0 - t, 0.0, 1.0)
    c.fill_mask(body, BRONZE)
    if wall:
        c.paint_mask(body & (rad < wide - wall + 1.1) & (t < 0.93), INSIDE)
    skin = body & (rad > wide - 1.6)
    grain = np.sin(ang * 7.0 + ry * 0.9) + np.sin(ang * 13.0 - ry * 0.7)
    c.paint_mask(skin & (grain > 1.15), GREEN_RUST)
    c.paint_mask(skin & (np.abs(t - 0.05) < 0.05), BRONZE_LIGHT)
    c.paint_mask(skin & (np.abs(t - 0.80) < 0.03), BRONZE_LIGHT)
    c.paint_mask(skin & (np.abs(t - 0.14) < 0.022), BRONZE_DARK)
    band = skin & (t > 0.24) & (t < 0.38)
    c.paint_mask(band, BANDS[n] if lit else BANDS_DIM[n], glow=vox.GLOW_OWN if lit else vox.GLOW_NONE)
    # Figures in the metal over the band: rows of small arches.
    arch = skin & (t > 0.44) & (t < 0.70) & (np.abs(np.sin(ang * (4 + 2 * (n == 0)))) < 0.24 + 0.5 * (t - 0.44))
    c.paint_mask(arch, BANDS[n] if lit else BRONZE_DARK, glow=vox.GLOW_OWN if lit else vox.GLOW_NONE)
    if crack:
        zig = np.abs(ang - math.pi / 2 - 0.10 * np.sin(ry * 0.8)) * r < 1.0 + 1.2 * crack
        cut = body & zig & (t < 0.25 + 0.6 * crack)
        if wall:
            c.paint_mask(cut, GOLD, glow=vox.GLOW_OWN)
    if roof:
        # A roof with turned up corners that belongs to it and hides what it hangs on.
        tr = (c.gy - (top - h * 0.10)) / (h * 0.42)
        ar = np.arctan2(c.gz, c.gx)
        rr = np.sqrt(c.gx ** 2 + c.gz ** 2)
        lift = 0.10 * np.cos(ar * 6.0)
        w = r * (0.98 - 0.80 * np.sqrt(np.clip(tr - lift * 0.5, 0.0, 1.0)))
        m = (tr >= lift) & (tr <= 1.0) & (rr <= w) & (rr >= w - 3.2 - r * 0.1)
        c.fill_mask(m, ROOF, overwrite=False)
        c.paint_mask(m & (np.abs(np.sin(ar * 3.0)) > 0.96), ROOF_LIGHT)
        c.paint_mask(m & (tr - lift < 0.13), ROOF_LIGHT)
    return body


def _coarse(w, d, h, cz=None):
    """Sample the large pieces at four voxels per block in the same eighth-block coordinates."""
    c = vox.Canvas(w // 2, d // 2, h // 2, cz=None if cz is None else cz / 2)
    c.gx *= 2
    c.gy *= 2
    c.gz *= 2
    return c


def _great(lean=0.0, lit=False, crack=0.0, petals=0.0, roof=True):
    """The hollow shell also has a roofless pose for the last movement."""
    c = _coarse(48, 48, 44)
    r = 21.5 if not petals else 21.5 - 7.0 * petals
    if roof and not lean:
        r = 21.5
    _bell(c, r, 31.0, 0.0, 0, lit=lit, wall=2.4, lean=lean, roof=roof, crack=crack, petals=petals)
    return c


def _high(size, n, lean=0.0, lit=False, last=False):
    """Each higher bell hangs from the roof of the one below."""
    r, h, w = size
    c = vox.Canvas(w, w, int(h * 1.75) + 4)
    _bell(c, r, h, 0.0, n, lit=lit, lean=lean)
    # What hangs out below it: a tongue of brass.
    a = math.radians(lean * 1.7)
    c.capsule((0.0, 1.5, 0.0), (0.0, -1.0 + 0.2, -4.0 * math.sin(a)), 1.2, 1.4, BRASS, overwrite=False)
    if last:
        c.capsule((0.0, h * 1.25, 0.0), (0.0, h * 1.72, 0.0), 1.2, 0.5, BRASS)
        c.ellipsoid((0.0, h * 1.42, 0.0), (1.9, 1.9, 1.9), GOLD if lit else BRASS, glow=vox.GLOW_OWN if lit else vox.GLOW_NONE)
    return c


def _strut(tilt, foot):
    """A leg's bone, three blocks long, from its lower end at the middle of the canvas; tilt: degrees
    over the floor, towards +z."""
    c = _coarse(12, 48, 34, cz=8.0)
    a = math.radians(tilt)
    d = np.array([0.0, math.sin(a), math.cos(a)])
    p = np.array([0.0, 4.0, 0.0])
    q = p + d * 24.0
    c.capsule(p, q, 2.3, 1.9, WOOD)
    for k in (0.2, 0.5, 0.8):
        m = p + d * 24.0 * k
        c.ellipsoid(m, (2.9, 2.5, 2.5), WOOD_LIGHT)
    c.ellipsoid(q, (3.1, 3.1, 3.1), BRASS)
    if foot:
        c.cone((0.0, 0.0, 0.0), (0.0, 5.0, 0.0), 4.2, 1.8, BRASS)
        c.paint_mask(c.gy < 1.2, BRONZE_DARK)
    c.fill_interior(WOOD)
    return c


def _ring():
    """What the stilts carry: a hoop round the crown of the great bell, with four sockets."""
    c = _coarse(48, 48, 10)
    rad = np.sqrt(c.gx ** 2 + c.gz ** 2)
    m = (rad < 20.5) & (rad > 16.8) & (c.gy > 2.0) & (c.gy < 6.0)
    c.fill_mask(m, WOOD)
    c.paint_mask(m & (rad > 19.4), WOOD_LIGHT)
    for i in range(4):
        a = i * math.tau / 4 + math.pi / 4
        c.round_box((math.cos(a) * 20.0, 4.0, math.sin(a) * 20.0), (3.0, 3.4, 3.0), 0.8, BRASS)
    for i in range(16):
        a = i * math.tau / 16
        c.ellipsoid((math.cos(a) * 20.3, 4.0, math.sin(a) * 20.3), (1.0, 1.0, 1.0), BRASS)
    return c


def _post(n, lit, lean=0.0):
    """One of the four in the floor: a yoke as high as a child, and a bell in it."""
    c = vox.Canvas(18, 14, 24)
    for s in (-1.0, 1.0):
        c.capsule((s * 6.8, 0.0, 0.0), (s * 6.8, 17.0, 0.0), 1.2, 1.0, WOOD)
        c.capsule((s * 6.8, 17.0, 0.0), (s * 3.0, 21.0, 0.0), 1.1, 1.1, WOOD_LIGHT)
    c.capsule((-3.4, 21.0, 0.0), (3.4, 21.0, 0.0), 1.5, 1.5, BRASS)
    _bell(c, 5.4, 11.5, 7.0, n, lit=lit, lean=lean, roof=False)
    c.round_box((0.0, 0.6, 0.0), (8.0, 0.6, 4.2), 0.3, BRONZE_DARK)
    return c


def _drop(n):
    """A note that falls: a small bell all of light."""
    c = vox.Canvas(18, 18, 18)
    _bell(c, 7.4, 13.0, 0.0, n, lit=True, roof=False)
    c.paint_mask(c.filled & (np.mod(np.floor(c.gy), 4.0) < 2.0), BANDS[n], glow=vox.GLOW_OWN)
    return c


def _clapper(lean):
    """The clapper of the great bell; it hangs from y = 27."""
    c = vox.Canvas(28, 40, 30)
    a = math.radians(lean)
    top = np.array([0.0, 27.5, 0.0])
    d = np.array([0.0, -math.cos(a), math.sin(a)])
    c.capsule(top, top + d * 15.0, 1.3, 1.7, BRASS)
    c.ellipsoid(top + d * 18.0, (5.0, 5.0, 5.0), GOLD, glow=vox.GLOW_OWN)
    c.ellipsoid(top + d * 18.0 + np.array([0.0, 0.0, 1.6]), (3.6, 3.6, 4.2), GOLD_HOT, glow=vox.GLOW_OWN)
    c.ellipsoid(top + d * 24.0, (1.8, 1.8, 1.8), BRASS)
    return c


def _rim(stage):
    """The sign of its fall: hot where the rim will be, and in the middle, where nothing falls, a
    golden mark. As the signs of all guardians (sand_signs.py), at four voxels to the block."""
    c = vox.Canvas(32, 32, 2)
    rad = np.sqrt(c.gx ** 2 + c.gz ** 2)
    ang = np.arctan2(c.gz, c.gx)
    flat = c.gy < 1.0
    low, mid, high, white = (0.74, 0.20, 0.08), (1.00, 0.42, 0.10), (1.00, 0.74, 0.26), (1.00, 0.98, 0.86)
    band = (rad < 13.0) & (rad > 7.6)
    shape = lambda m, col: c.fill_mask(np.broadcast_to(m & flat, c.filled.shape), col, glow=vox.GLOW_OWN)
    if stage == 3:
        shape(band, white)
    else:
        col = (low, mid, high)[stage]
        shape(band & (rad > 11.6), col)
        shape(band & (rad < 8.9), col)
        if stage:
            shape(band & (np.mod(ang * 16 / math.tau + rad * 0.15, 1.0) < (0.3, 0.3, 0.6)[stage]), col)
    shape((np.abs(c.gx) + np.abs(c.gz) < 3.2) & (np.abs(c.gx) + np.abs(c.gz) > (1.2 if stage < 3 else -1.0)), GOLD)
    return c


SIZES = [None, (11.5, 13.0, 30), (8.6, 10.0, 24), (6.0, 8.0, 18)]


def build():
    """Keep the four notes in the same order on the tower and on the floor."""
    out = [
        vox.ModelDef("bell_great", 4, [("hangs", [_great(), _great(lit=True), _great(crack=0.6), _great(lit=True, crack=0.6)]), ("bare", [_great(roof=False), _great(roof=False, lit=True)]),
                                       ("tilts", [_great(roof=False, lean=-11.0, crack=0.5)]), ("opens", [_great(roof=False, crack=1.0), _great(roof=False, crack=1.0, petals=0.5), _great(roof=False, petals=1.0)])]),
    ]
    for n, name in ((1, "bell_two"), (2, "bell_three"), (3, "bell_four")):
        out.append(vox.ModelDef(name, 8, [("swings", [_high(SIZES[n], n, a, lit, last=n == 3) for lit in (False, True) for a in (0.0, -9.0, 9.0)])]))
    out += [
        vox.ModelDef("bell_ring", 4, [("lies", [_ring()])]),
        vox.ModelDef("bell_strut", 4, [("shin", [_strut(t, True) for t in range(0, 91, 15)]), ("thigh", [_strut(t, False) for t in range(0, 91, 15)])]),
        vox.ModelDef("bell_post", 8, [("dark", [_post(n, False) for n in range(4)]), ("lit", [_post(n, True) for n in range(4)]), ("rings", [_post(n, True, 9.0) for n in range(4)])]),
        vox.ModelDef("bell_drop", 8, [("falls", [_drop(2)])]),
        vox.ModelDef("bell_clapper", 8, [("swings", [_clapper(a) for a in (-16.0, 0.0, 16.0)])]),
        vox.ModelDef("sign_rim", 4, [("stage", [_rim(i) for i in range(4)])]),
    ]
    return out
