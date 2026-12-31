"""Creatures of the sandbox that belong each to one land: lanternjaw, furrow, shardback,
icehorn, bogmaw (16 voxels per metre).

The lanternjaw is mostly mouth, dark as the deep, with one warm light before it. The furrow is
a plough with a body behind it. The shardback carries a grove of crystals under which it is
soft. The icehorn is a stag of glass. The bogmaw is a lily pad with a red edge that is no edge.
"""
import math
import numpy as np
import vox

TAU = math.tau

# ---- lanternjaw ----

DEEP = (0.10, 0.14, 0.20)
DEEP_LIGHT = (0.20, 0.30, 0.36)
GUM = (0.52, 0.16, 0.22)
TOOTH = (0.90, 0.94, 0.86)
LURE = (1.00, 0.80, 0.40)
LURE_CORE = (1.00, 0.98, 0.84)
FISH_EYE = (0.70, 0.96, 0.60)


def _lanternjaw(phase=0.0, mouth=0.1, lure=1.0, flat=0.0):
    """mouth: 0 shut .. 1 a gate; lure: how brightly its light burns; flat: stunned, fins down."""
    c = vox.Canvas(34, 44, 36)
    y = 14.0
    sway = math.sin(phase)
    jaw = math.radians(8.0 + 62.0 * mouth)
    s = c.sdf()
    s.ellipsoid((0.0, y + 1.0, -2.0), (8.4, 8.0, 10.0))
    for i in range(5):
        t = i / 4.0
        s.ellipsoid((sway * 3.0 * t * t, y + 0.6, -8.0 - 8.0 * t), (5.8 - 4.0 * t, 5.6 - 3.4 * t, 4.4 - 1.4 * t), k=1.8)
    m = c.fill_sdf(s, DEEP)
    c.paint_mask(m & (c.gy > y + 4.6), DEEP_LIGHT)
    for k in range(6):
        c.paint_near_point((8.0 * math.sin(k * 1.9), y + 2.6 * math.cos(k * 2.3), -k * 2.4), 1.3, DEEP_LIGHT, mask=m)
    # Upper and lower jaw as two half bowls that open around a hinge at the back of the head.
    hinge = np.array([0.0, y, 1.0], dtype=np.float32)
    for up in (1.0, -1.0):
        rot = vox.rot_matrix(pitch=-up * math.degrees(jaw) * (0.42 if up > 0 else 0.58))
        ctr = hinge + rot @ np.array([0.0, up * 1.0, 6.0], dtype=np.float32)
        b = c.sdf()
        b.ellipsoid(ctr, (9.0, 4.8, 9.0), rot=rot)
        lx, ly, lz = vox._local_coords(c.gx, c.gy, c.gz, ctr, rot)
        half = (up * ly) > -0.4
        bowl = (b.d <= 0.0) & half
        hollow = (vox.sd_ellipsoid(c.gx, c.gy, c.gz, ctr + rot @ np.array([0.0, -up * 0.8, 0.6], dtype=np.float32), (7.2, 3.4, 7.6), rot) <= 0.0)
        c.fill_mask(bowl & ~hollow, DEEP)
        c.fill_mask(bowl & hollow & ((up * ly) > 1.6), GUM)
        c.paint_mask(bowl & (np.abs(ly) < 0.9), DEEP_LIGHT)
        # Teeth along the rim, long and short in turn.
        for k in range(-5, 6):
            a = k * 0.27
            p = ctr + rot @ np.array([8.0 * math.sin(a), 0.0, 8.0 * math.cos(a)], dtype=np.float32)
            tip = p + rot @ np.array([0.0, -up * (4.6 if k % 2 else 3.0), 0.4], dtype=np.float32)
            c.capsule(p, tip, 0.8, 0.45, TOOTH)
    for sx in (-1.0, 1.0):
        c.ellipsoid((sx * 6.8, y + 6.4 + 1.5 * mouth, 2.0), (1.5, 1.5, 1.5), FISH_EYE, glow=vox.GLOW_OWN if lure > 0.3 else vox.GLOW_NONE)
        c.sheet((sx * 7.0, y, -3.0), (sx * 7.0, y - 2.0, -8.0), (sx * 14.5, y - 3.0 - 4.0 * flat + 2.4 * sway, -6.0), (sx * 12.5, y - 5.0 - 3.0 * flat, -11.0), 0.7, DEEP_LIGHT)
    tail = np.array([sway * 3.4, y + 0.6, -17.0], dtype=np.float32)
    c.sheet(tail, tail + np.array([0, -1, 0], dtype=np.float32), tail + np.array([sway * 1.5, 6.5, -4.0], dtype=np.float32), tail + np.array([sway * 1.5, -6.5, -4.0], dtype=np.float32), 0.7, DEEP_LIGHT)
    # The stalk and its light.
    p = [(0.0, y + 8.0, 1.0), (0.0, y + 14.0, 4.0), (0.0, y + 16.0 - 4 * flat, 10.0), (0.0, y + 13.6 - 6 * flat, 15.6)]
    for i in range(3):
        c.capsule(p[i], p[i + 1], 0.9, 0.7, DEEP_LIGHT)
    if lure > 0.0:
        c.ellipsoid(p[3], (1.2 + 1.3 * lure,) * 3, LURE, glow=vox.GLOW_OWN)
        c.ellipsoid(p[3], (0.6 + 0.8 * lure,) * 3, LURE_CORE, glow=vox.GLOW_OWN)
        c.ellipsoid((p[3][0], p[3][1], p[3][2] + 1.0 + lure), (0.5 + 0.6 * lure,) * 3, LURE_CORE, glow=vox.GLOW_OWN)
    else:
        c.ellipsoid(p[3], (1.4, 1.4, 1.4), DEEP_LIGHT)
    return c


def lanternjaw():
    return vox.ModelDef("lanternjaw", 16, [
        ("swim", [_lanternjaw(i * TAU / 4) for i in range(4)]),
        ("flicker", [_lanternjaw(0.4, 0.2, 0.2), _lanternjaw(0.8, 0.35, 1.1)]),
        ("gape", [_lanternjaw(0.3, 0.75, 1.0), _lanternjaw(-0.3, 1.0, 1.1)]),
        ("dark", [_lanternjaw(i * 1.6, 0.45, 0.0, flat=1.0) for i in range(2)]),
    ])


# ---- furrow ----

SAND_BACK = (0.72, 0.50, 0.30)
SAND_DARK = (0.46, 0.30, 0.20)
SAND_LIGHT = (0.92, 0.76, 0.50)
SOFT = (0.98, 0.80, 0.70)
PLOUGH = (0.36, 0.28, 0.28)
PLOUGH_EDGE = (0.90, 0.86, 0.76)


def _furrow(bend, wave=0.0, gape=0.0, gasp=0.0):
    """bend: degrees its body turns downwards from one joint to the next: over its arch it is a bow; 0: it lies there."""
    c = vox.Canvas(26, 46, 44)
    n = 9
    pts, dirs = [], []
    ang = math.radians(bend * (n - 1) / 2.0)
    p = np.array([0.0, 0.0, 0.0], dtype=np.float32)
    for i in range(n):
        pts.append(p.copy())
        d = np.array([0.0, math.sin(ang), math.cos(ang)], dtype=np.float32)
        dirs.append(d)
        p = p + d * 4.4
        ang -= math.radians(bend)
    mid = sum(pts) / n
    base = 4.6 if bend == 0 else 20.0
    for i in range(n):
        pts[i] = pts[i] - np.array([0.0, mid[1] - base, mid[2]], dtype=np.float32) + np.array([1.6 * math.sin(wave + i * 0.8) * (bend == 0), 0.0, 0.0], dtype=np.float32)
    rad = [1.3, 2.2, 3.1, 3.9, 4.5, 4.9, 5.0, 4.6, 3.6]
    s = c.sdf()
    for i in range(n - 1):
        s.capsule(pts[i], pts[i + 1], rad[i] + 0.4 * gasp * (3 < i < 7), rad[i + 1] + 0.4 * gasp * (3 < i < 7), k=1.0)
    m = c.fill_sdf(s, SAND_BACK)
    for i in range(n):
        up = np.array([0.0, dirs[i][2], -dirs[i][1]], dtype=np.float32)
        side = (c.gx - pts[i][0]) * up[0] + (c.gy - pts[i][1]) * up[1] + (c.gz - pts[i][2]) * up[2]
        along = (c.gx - pts[i][0]) * dirs[i][0] + (c.gy - pts[i][1]) * dirs[i][1] + (c.gz - pts[i][2]) * dirs[i][2]
        near = m & (np.abs(along) < 2.4) & ((c.gy - pts[i][1]) ** 2 + (c.gz - pts[i][2]) ** 2 < 60.0)
        c.paint_mask(near & (side < -rad[i] * 0.25), SOFT)
        c.paint_mask(near & (side > rad[i] * 0.55), SAND_DARK if i % 2 else SAND_LIGHT)
        if 1 < i < 8:
            # A fin along the back, and paddles that throw the sand aside.
            top = pts[i] + up * rad[i]
            c.capsule(top, top + up * 2.6 - dirs[i] * 1.6, 1.1, 0.5, SAND_DARK)
        if i in (3, 5, 7):
            for sx in (-1.0, 1.0):
                a = pts[i] + np.array([sx * rad[i] * 0.8, 0, 0], dtype=np.float32)
                c.sheet(a, a - dirs[i] * 3.0, a + np.array([sx * 5.0, 0, 0], dtype=np.float32) - dirs[i] * 2.0 - up * 1.4, a + np.array([sx * 4.0, 0, 0], dtype=np.float32) - dirs[i] * 5.0 - up * 1.0, 0.8, SAND_LIGHT)
    # The plough: a wedge of horn before the head.
    d = dirs[-1]
    up = np.array([0.0, d[2], -d[1]], dtype=np.float32)
    h = pts[-1]
    for sx in (-1.0, 1.0):
        c.sheet(h + up * 3.0, h + d * 9.4 - up * 1.0, h + np.array([sx * 6.4, 0, 0], dtype=np.float32) - d * 1.0 - up * 0.4, h + d * 8.0 - up * 1.4, 1.1, PLOUGH)
        c.capsule(h + d * 9.4 - up * 1.0, h + np.array([sx * 6.4, 0, 0], dtype=np.float32) - d * 1.0 - up * 0.4, 0.95, 0.8, PLOUGH_EDGE)
        c.ellipsoid(h + np.array([sx * 3.2, 0, 0], dtype=np.float32) + up * 2.2 + d * 1.0, (0.9, 0.9, 0.9), (1.0, 0.86, 0.4), glow=vox.GLOW_OWN)
    if gape:
        c.ellipsoid(h + d * 3.0 - up * 3.0, (2.8, 1.6, 2.8), (0.56, 0.18, 0.2))
    if bend == 0:
        c.ground()
    return c


def furrow():
    return vox.ModelDef("furrow", 16, [
        ("arch", [_furrow(17.0), _furrow(13.0, gape=1.0)]),
        ("lies", [_furrow(0, i * TAU / 4, gasp=(i % 2)) for i in range(4)]),
    ])


# ---- shardback ----

HIDE = (0.34, 0.26, 0.40)
HIDE_LIGHT = (0.52, 0.42, 0.58)
BARE = (0.96, 0.66, 0.72)
BARE_DARK = (0.78, 0.44, 0.56)


def _shardback(phase=None, curl=0.0, spines=1.0, glow=0.0):
    """spines: how far they stand out; 0: it has just shot them, and its back is bare."""
    c = vox.Canvas(36, 38, 34)
    y = 7.0 - 2.4 * curl
    for i, (sx, sz) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        ph = 0.0 if phase is None else phase + (0 if i in (0, 3) else math.pi)
        fwd = 1.8 * math.sin(ph) if phase is not None else 0.0
        lift = max(0.0, math.cos(ph)) * 1.3 if phase is not None else 0.0
        if curl < 0.6:
            c.capsule((sx * 5.6, y, sz * 6.0), (sx * 6.6, 1.6 + lift, sz * 6.4 + fwd), 2.6, 2.2, HIDE)
            c.ellipsoid((sx * 6.6, 1.0 + lift, sz * 6.8 + fwd), (2.4, 1.1, 2.6), HIDE_LIGHT)
    s = c.sdf()
    s.ellipsoid((0.0, y + 2.4, -0.4), (8.6, 7.0 + curl, 10.4 - 1.6 * curl))
    m = c.fill_sdf(s, HIDE)
    bare = m & (c.gy > y + 3.0)
    c.paint_mask(bare, BARE if spines < 0.4 else HIDE_LIGHT)
    if spines < 0.4:
        c.paint_mask(bare & (np.mod(c.gx + c.gz, 5.0) < 1.2), BARE_DARK)
    # A blunt head with a broad brow.
    hz = 10.6 - 4.4 * curl
    hy = y + 1.6 - 1.6 * curl
    if curl < 0.9:
        c.ellipsoid((0.0, hy, hz + 1.4), (4.2, 3.6, 4.4), HIDE_LIGHT)
        for sx in (-1.0, 1.0):
            c.ellipsoid((sx * 3.0, hy + 1.0, hz + 4.4), (0.9, 0.9, 0.9), (0.98, 0.86, 1.0), glow=vox.GLOW_OWN)
    # The grove: eight great spines, one for each way it will shoot, and small ones between.
    if spines > 0.05:
        rng = np.random.RandomState(5)
        for k in range(8):
            a = k * TAU / 8
            d = np.array([math.sin(a) * 0.86, 0.62 + 0.5 * (1 - spines), math.cos(a) * 0.86], dtype=np.float32)
            p = np.array([math.sin(a) * 6.0, y + 6.0, math.cos(a) * 7.0 - 0.4], dtype=np.float32)
            long = (6.0 + 3.0 * (k % 2)) * spines
            kind = vox.glow_crystal("violet") if k % 2 else vox.glow_crystal("blue")
            col = (0.80, 0.52, 1.00) if k % 2 else (0.46, 0.72, 1.00)
            for j in range(3):
                q = p + d * long * j / 2.0
                c.capsule(p, p + d * long, 1.9, 0.5, col, glow=kind if glow or j else kind)
        for k in range(12):
            a = rng.rand() * TAU
            r = rng.rand() * 5.0
            p = np.array([math.sin(a) * r, y + 8.0, math.cos(a) * r - 0.4], dtype=np.float32)
            c.capsule(p, p + np.array([math.sin(a) * 2.2, 4.5 + 4.5 * rng.rand(), math.cos(a) * 2.2], dtype=np.float32) * spines, 1.4, 0.45, (0.72, 0.62, 1.0), glow=vox.glow_crystal("violet"))
    c.fill_interior(HIDE)
    return c


def shardback():
    return vox.ModelDef("shardback", 16, [
        ("walk", [_shardback(i * TAU / 4) for i in range(4)]),
        ("curl", [_shardback(curl=0.5), _shardback(curl=1.0, spines=1.15, glow=1.0)]),
        ("bare", [_shardback(i * TAU / 4, spines=0.0) for i in range(4)]),
        ("grows", [_shardback(0.8, spines=0.45), _shardback(2.4, spines=0.75)]),
    ])


# ---- icehorn ----

GLASS = (0.66, 0.84, 0.96)
GLASS_LIGHT = (0.90, 0.97, 1.00)
GLASS_DARK = (0.34, 0.54, 0.76)
FROST = (0.96, 0.98, 1.00)


def _icehorn(phase=None, run=0.0, bow=0.0, rear=0.0, graze=0.0):
    """bow: 0 proud .. 1 antlers to the ground; rear: it rises on its hind legs."""
    c = vox.Canvas(38, 44, 48)
    tilt = math.radians(34.0 * rear)

    def at(x, yy, z):
        # Around the hind legs.
        dz = z + 7.0
        return (x, 4.0 + (yy - 4.0) * math.cos(tilt) + dz * math.sin(tilt), -7.0 + dz * math.cos(tilt) - (yy - 4.0) * math.sin(tilt) * 0.4)

    y = 19.0 + (0.0 if phase is None else 1.2 * abs(math.sin(phase)) * run)
    for i, (sx, sz) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        ph = 0.0
        fwd = lift = 0.0
        if phase is not None:
            ph = phase + (0 if i in (0, 3) else math.pi) if run < 0.5 else phase + (0.5 if sx > 0 else 0.0) + (0 if sz > 0 else math.pi)
            fwd = (3.0 + 5.0 * run) * math.sin(ph)
            lift = max(0.0, math.cos(ph)) * (2.0 + 3.0 * run)
        hip = at(sx * 3.2, y - 3.0, sz * 7.0)
        if rear and sz > 0:
            foot = (sx * 3.2, hip[1] - 8.0, hip[2] + 6.0)
            knee = (sx * 3.2, hip[1] - 2.0, hip[2] + 5.0)
        else:
            foot = (sx * 3.4, 0.8 + lift, sz * 7.0 + fwd)
            knee = (sx * 3.2, 0.5 * (hip[1] + foot[1]), 0.5 * (hip[2] + foot[2]) + (1.6 if sz > 0 else -1.8))
        c.capsule(hip, knee, 2.0, 1.2, GLASS)
        c.capsule(knee, foot, 1.1, 0.8, GLASS_LIGHT)
        c.ellipsoid(foot, (1.3, 1.0, 1.5), GLASS_DARK)
    s = c.sdf()
    s.capsule(at(0, y, -7.5), at(0, y + 0.6, 7.0), 4.4, 4.9, k=1.0)
    m = c.fill_sdf(s, GLASS)
    c.paint_mask(m & (np.mod(c.gx * 1.3 + c.gy + c.gz * 0.7, 7.0) < 1.4), GLASS_LIGHT)
    c.paint_mask(m & (c.gy < at(0, y - 2.6, 0)[1]), GLASS_DARK)
    # A mantle of frost over the shoulders.
    c.ellipsoid(at(0, y + 1.6, 6.0), (5.4, 5.0, 4.4), FROST)
    ny = y + 9.6 - 13.4 * bow - 15.0 * graze + 0.0
    nz = 12.6 + 2.6 * bow + 2.4 * graze
    neck0 = at(0, y + 2.4, 7.0)
    head = at(0, ny, nz) if rear else (0.0, ny, nz)
    c.capsule(neck0, head, 3.6, 2.2, FROST)
    dn = np.array([0.0, -0.42 - 0.5 * bow, 0.9 - 0.3 * bow], dtype=np.float32)
    h = np.array(head, dtype=np.float32)
    c.capsule(h, h + dn * 5.4, 2.3, 1.4, GLASS_LIGHT)
    for sx in (-1.0, 1.0):
        c.ellipsoid(h + np.array([sx * 2.0, 0.8, 1.6], dtype=np.float32), (0.8, 0.9, 0.9), (0.40, 0.92, 1.0), glow=vox.GLOW_OWN)
        # Antlers: a beam that sweeps out and up with four tines; bowed they point ahead.
        up = np.array([0.0, 1.0 - 0.75 * bow, -0.25 + 1.15 * bow], dtype=np.float32)
        out = np.array([sx, 0.0, 0.0], dtype=np.float32)
        fw = np.array([0.0, 0.2 - 0.6 * bow, 1.0 - 0.4 * bow], dtype=np.float32)
        q0 = h + np.array([sx * 1.4, 1.6, -0.6], dtype=np.float32)
        q1 = q0 + out * 5.0 + up * 4.6
        q2 = q1 + out * 4.4 + up * 5.4
        q3 = q2 - out * 1.4 + up * 4.6
        ice = vox.glow_crystal("blue")
        for a, b, r in ((q0, q1, 1.2), (q1, q2, 1.05), (q2, q3, 0.85), (q1, q1 + fw * 5.0 + up * 1.4, 0.8), (q2, q2 + fw * 4.4 + up * 2.0, 0.75), (q1 + (q2 - q1) * 0.5, q1 + (q2 - q1) * 0.5 + up * 5.0 - out * 1.0, 0.75)):
            c.capsule(a, b, r, 0.5, (0.62, 0.88, 1.0), glow=ice)
    c.capsule(at(0, y + 2.0, -11.0), at(0, y - 1.0, -14.0), 1.8, 0.8, FROST)
    c.fill_interior(GLASS)
    return c


def icehorn():
    return vox.ModelDef("icehorn", 16, [
        ("stand", [_icehorn(), _icehorn(graze=0.8)]),
        ("walk", [_icehorn(i * TAU / 4) for i in range(4)]),
        ("bow", [_icehorn(bow=0.6), _icehorn(bow=1.0)]),
        ("run", [_icehorn(i * TAU / 4, run=1.0, bow=0.9) for i in range(4)]),
        ("rear", [_icehorn(rear=0.6), _icehorn(rear=1.0)]),
        ("tired", [_icehorn(bow=0.25, graze=0.2), _icehorn(bow=0.35, graze=0.25)]),
    ])


# ---- bogmaw ----

PAD = (0.26, 0.48, 0.22)
PAD_LIGHT = (0.46, 0.66, 0.28)
PAD_VEIN = (0.62, 0.78, 0.40)
RED = (0.84, 0.18, 0.22)
THROAT = (0.44, 0.10, 0.22)
THORN = (0.96, 0.90, 0.70)


def _bogmaw(shut=0.0, full=0.0, gulp=0.0, tongue=0.0):
    """shut: 0 a flat pad .. 1 two halves pressed together; full: it has something in it."""
    c = vox.Canvas(38, 38, 28)
    a = math.radians(86.0 * shut)
    r = 16.0
    # Two halves that fold up around the vein in the middle (the x axis).
    for sz in (-1.0, 1.0):
        for i in range(34):
            for j in range(34):
                x = i - 16.5
                d = j * 0.5
                if x * x + d * d > r * r:
                    continue
                if sz > 0 and abs(x) < d * 0.22:
                    continue
                bow = math.sin(min(d / r, 1.0) * math.pi) * (2.0 + 4.6 * full) * shut
                yy = 1.6 + d * math.sin(a) + bow * math.cos(a) * 0.4
                zz = sz * (d * math.cos(a) + bow * 1.0 + 0.4)
                rim = x * x + d * d > (r - 1.7) ** 2
                red = rim and sz > 0 and x > -9
                vein = abs(math.sin(math.atan2(d, x) * 5.0)) < 0.17
                c.put(x, yy, zz, RED if red else PAD_VEIN if vein else PAD_LIGHT if rim else PAD)
                c.put(x, yy - 1.0 * math.cos(a), zz + sz * math.sin(a), THROAT if shut > 0.1 and not rim else PAD)
        # Thorns round the rim, folded in while it lies flat.
        if shut > 0.12:
            for k in range(-5, 6):
                x = k * 2.7
                d = math.sqrt(max(r * r - x * x, 0.0))
                p = np.array([x, 1.6 + d * math.sin(a), sz * (d * math.cos(a) + 0.4)], dtype=np.float32)
                tip = p + np.array([0.0, 3.6 * math.cos(a) + 1.2, -sz * 3.4 * math.sin(a)], dtype=np.float32)
                c.capsule(p, tip, 0.75, 0.45, THORN)
    c.capsule((-15.0, 1.4, 0.0), (15.0, 1.4, 0.0), 1.3, 1.3, PAD_VEIN)
    if shut > 0.1:
        c.ellipsoid((0.0, 2.6 + gulp * 3.0, 0.0), (7.0, 2.4 + full * 2.0, 3.0 + 2.0 * full), RED if not full else (0.98, 0.70, 0.34), glow=vox.GLOW_OWN if full else vox.GLOW_NONE)
    return c


def bogmaw():
    return vox.ModelDef("bogmaw", 16, [
        ("flat", [_bogmaw()]),
        ("curls", [_bogmaw(0.16), _bogmaw(0.30), _bogmaw(0.42)]),
        ("shut", [_bogmaw(1.0, 0.7), _bogmaw(0.94, 0.9, 1.0)]),
        ("full", [_bogmaw(0.62, 1.0, 0.4), _bogmaw(0.56, 1.0, 0.0)]),
    ])


def build():
    return [lanternjaw(), furrow(), shardback(), icehorn(), bogmaw()]
