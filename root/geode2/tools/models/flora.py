"""What grows across the worlds of GEODE 2: plants, mushrooms, roots, and reefs.

Includes ferns, moss cushions, four sizes of mushrooms (each in Underwood's
red, blue, and pale varieties), hanging roots, stalactites, sea grass, coral
fans, wind flowers, and reeds.
"""
import math
import numpy as np
import vox

BARK_DARK = (0.24, 0.16, 0.10)
BARK_MID = (0.38, 0.26, 0.16)
MOSS_DARK = (0.12, 0.28, 0.16)
MOSS_MID = (0.20, 0.44, 0.24)
MOSS_BRIGHT = (0.38, 0.64, 0.30)
STEM_PALE = (0.76, 0.74, 0.66)
STEM_SHADE = (0.56, 0.54, 0.48)
GILLS = (0.86, 0.82, 0.72)

MUSHROOM_CAPS = [
    ("red", (0.72, 0.20, 0.18), (0.92, 0.78, 0.66)),
    ("blue", (0.18, 0.36, 0.64), (0.58, 0.78, 0.90)),
    ("pale", (0.82, 0.80, 0.72), (0.64, 0.60, 0.52)),
]


def _fern():
    """Arching emerald cavern fern with five radiating scalloped fronds (16 vpm)."""
    poses = []
    for sway in (0.0, 1.4):
        c = vox.Canvas(20, 20, 16)
        c.ellipsoid((0.0, 1.0, 0.0), (2.2, 1.4, 2.2), BARK_DARK)
        for i in range(5):
            a = i * math.tau / 5.0 + 0.25
            ca, sa = math.cos(a), math.sin(a)
            p0 = (ca * 0.8, 1.2, sa * 0.8)
            p1 = (ca * 4.4 + sway * 0.4, 6.8, sa * 4.4)
            p2 = (ca * 8.4 + sway, 4.4, sa * 8.4)
            c.capsule(p0, p1, 1.15, 1.05, MOSS_DARK)
            c.capsule(p1, p2, 1.05, 0.68, MOSS_MID)
            # Side leaflets for crisp fern-frond outline.
            px, pz = -sa, ca
            for t, w in ((0.45, 2.1), (0.75, 1.6)):
                mx = p0[0] + (p1[0] - p0[0]) * t
                my = p0[1] + (p1[1] - p0[1]) * t
                mz = p0[2] + (p1[2] - p0[2]) * t
                c.capsule((mx - px * w, my, mz - pz * w), (mx + px * w, my, mz + pz * w), 0.75, 0.75, MOSS_BRIGHT)
        c.ground()
        poses.append(c)
    return vox.ModelDef("fern", 16, [("sway", poses)])


def _moss_cushion():
    """Soft layered mound of cavern moss in low and plump variants (16 vpm)."""
    poses = []
    for ry, blobs in ((2.6, [(-3.0, 1.2, 1.0, 2.8), (2.8, 1.4, -1.2, 2.6)]),
                      (4.0, [(-3.4, 1.8, 1.4, 3.2), (3.2, 2.0, -1.0, 3.0), (0.2, 2.8, 1.8, 2.5)])):
        c = vox.Canvas(16, 16, 10)
        s = c.sdf()
        s.ellipsoid((0.0, ry * 0.65, 0.0), (5.2, ry, 4.8))
        for bx, by, bz, br in blobs:
            s.ellipsoid((bx, by, bz), (br, br * 0.65, br), k=1.2)
        m = c.fill_sdf(s, MOSS_MID)
        c.paint_height(0.0, 1.6, MOSS_DARK, mask=m)
        c.paint_height(ry * 1.1, 10.0, MOSS_BRIGHT, mask=m)
        c.fill_interior(MOSS_DARK)
        c.ground()
        poses.append(c)
    return vox.ModelDef("moss_cushion", 16, [("low", [poses[0]]), ("plump", [poses[1]])])


def _make_mushroom(size_name, vpm, stem_h, stem_r, cap_rx, cap_ry, lean=0.0):
    """Build one mushroom size across red, blue, and pale Underwood cap varieties."""
    groups = []
    w = int(cap_rx * 2 + 6)
    h = int(stem_h + cap_ry + 5)
    for cname, cap_col, spot_col in MUSHROOM_CAPS:
        c = vox.Canvas(w, w, h)
        base = (0.0, 0.5, 0.0)
        mid = (lean * 0.4, stem_h * 0.55, 0.0)
        top = (lean, stem_h, 0.0)
        c.capsule(base, mid, stem_r * 1.25, stem_r * 0.95, STEM_SHADE)
        c.capsule(mid, top, stem_r * 0.95, stem_r * 0.82, STEM_PALE)
        # Domed cap with flat recessed gill underside.
        cap = c.sdf()
        cap.ellipsoid((top[0], top[1] + cap_ry * 0.3, top[2]), (cap_rx, cap_ry, cap_rx))
        cap.round_box((top[0], top[1] - cap_ry * 0.85, top[2]), (cap_rx + 2.0, cap_ry * 0.85, cap_rx + 2.0),
                      0.2, op="sub")
        m = c.fill_sdf(cap, cap_col)
        c.paint_height(top[1] - 0.5, top[1] + 1.2, GILLS, mask=m)
        # Characteristic speckles on larger caps.
        if cap_rx >= 3.5:
            for ang in (0.4, 1.9, 3.5, 5.0):
                sx = top[0] + math.cos(ang) * cap_rx * 0.55
                sz = top[2] + math.sin(ang) * cap_rx * 0.55
                c.paint_near_point((sx, top[1] + cap_ry * 0.8, sz), max(1.0, cap_rx * 0.2), spot_col, mask=m)
        c.fill_interior()
        c.ground()
        groups.append((cname, [c]))
    return vox.ModelDef("mushroom_" + size_name, vpm, groups)


def _hanging_root():
    """Twisted woody root tendrils hanging from a cavern ceiling (16 vpm)."""
    poses = []
    for length, branches in ((18.0, 2), (32.0, 4)):
        c = vox.Canvas(14, 14, 36)
        # Anchor top at y = length + 2 so the whole bundle hangs cleanly downward.
        top_y = length + 2.0
        pts = [(0.0, top_y, 0.0)]
        for i in range(1, 6):
            t = i / 5.0
            pts.append((math.sin(t * 4.2) * 1.8, top_y - t * length, math.cos(t * 3.1) * 1.4))
        for i in range(len(pts) - 1):
            r0 = 1.65 * (1.0 - i * 0.14)
            r1 = 1.65 * (1.0 - (i + 1) * 0.14)
            c.capsule(pts[i], pts[i + 1], max(0.75, r0), max(0.68, r1), BARK_MID)
        for b in range(branches):
            idx = 1 + (b % 3)
            p = pts[idx]
            a = b * 2.1 + 0.5
            tip = (p[0] + math.cos(a) * 3.4, p[1] - 4.8, p[2] + math.sin(a) * 3.4)
            c.capsule(p, tip, 0.95, 0.68, BARK_DARK)
        c.ground()
        poses.append(c)
    return vox.ModelDef("hanging_root", 16, [("short", [poses[0]]), ("long", [poses[1]])])


def _stalactite():
    """Tapered limestone cave stalactites (8 vpm: single 2.5 m spire and cluster)."""
    stone_hi = (0.56, 0.54, 0.50)
    stone_lo = (0.36, 0.36, 0.34)
    poses = []
    # Single spire (tip downward, broad ceiling collar on top).
    c1 = vox.Canvas(16, 16, 26)
    c1.cone((0.0, 22.0, 0.0), (0.0, 1.0, 0.0), 3.6, 0.75, stone_hi)
    c1.paint_gradient_y(0.0, 22.0, stone_lo, stone_hi)
    c1.fill_interior()
    c1.ground()
    poses.append(c1)

    # Multi-spire stalactite cluster.
    c2 = vox.Canvas(16, 16, 26)
    c2.cone((0.0, 24.0, 0.0), (0.0, 1.0, 0.0), 3.8, 0.75, stone_hi)
    c2.cone((-3.4, 24.0, 1.4), (-3.8, 7.5, 1.6), 2.4, 0.70, stone_hi)
    c2.cone((3.2, 24.0, -1.6), (3.6, 10.0, -1.8), 2.2, 0.70, stone_hi)
    c2.paint_gradient_y(0.0, 24.0, stone_lo, stone_hi)
    c2.fill_interior()
    c2.ground()
    poses.append(c2)
    return vox.ModelDef("stalactite", 8, [("single", [poses[0]]), ("cluster", [poses[1]])])


def _sea_grass():
    """Ribbon-like aquatic teal-green sea grass waving in Still Sea currents (16 vpm)."""
    poses = []
    blades = [(-2.4, -1.0, 15.0), (0.0, 0.4, 19.0), (2.2, -0.6, 14.0), (-0.8, 2.0, 12.0), (1.4, 1.8, 13.0)]
    for i in range(3):
        ph = i * math.tau / 3.0
        c = vox.Canvas(16, 14, 22)
        for bx, bz, bh in blades:
            sw = 2.6 * math.sin(ph + bx * 0.4)
            p0 = (bx, 0.5, bz)
            p1 = (bx + sw * 0.45, bh * 0.5, bz + sw * 0.2)
            p2 = (bx + sw, bh, bz + sw * 0.3)
            c.capsule(p0, p1, 0.92, 0.85, (0.09, 0.34, 0.36))
            c.capsule(p1, p2, 0.85, 0.68, (0.20, 0.58, 0.54))
        c.ground()
        poses.append(c)
    return vox.ModelDef("sea_grass", 16, [("sway", poses)])


def _coral_fan():
    """Branching lacy coral fans for The Still Sea in rose and gold varieties (16 vpm)."""
    groups = []
    for name, c_base, c_tip in (("rose", (0.68, 0.24, 0.34), (0.94, 0.56, 0.64)),
                                ("gold", (0.68, 0.44, 0.16), (0.94, 0.76, 0.34))):
        c = vox.Canvas(18, 8, 18)
        root = (0.0, 1.0, 0.0)
        trunk = (0.0, 4.6, 0.0)
        c.capsule(root, trunk, 1.5, 1.1, c_base)
        for ang, length in ((-55.0, 10.5), (-22.0, 12.5), (12.0, 12.0), (48.0, 10.0)):
            rad = math.radians(ang)
            mid = (math.sin(rad) * length * 0.55, 4.6 + math.cos(rad) * length * 0.55, 0.0)
            tip = (math.sin(rad) * length, 4.6 + math.cos(rad) * length, 0.0)
            c.capsule(trunk, mid, 1.0, 0.85, c_base)
            c.capsule(mid, tip, 0.85, 0.72, c_tip)
            # Forked sub-twig.
            r2 = math.radians(ang + (18.0 if ang >= 0 else -18.0))
            ftip = (mid[0] + math.sin(r2) * 4.5, mid[1] + math.cos(r2) * 4.5, 0.3)
            c.capsule(mid, ftip, 0.80, 0.68, c_tip)
        c.ground()
        groups.append((name, [c]))
    return vox.ModelDef("coral_fan", 16, groups)


def _wind_flower():
    """Slender nodding selenite-and-rose wind blossoms of The Drift (16 vpm)."""
    poses = []
    for i in range(3):
        sw = 2.0 * math.sin(i * math.tau / 3.0)
        c = vox.Canvas(16, 14, 22)
        stalks = [(-1.8, 0.4, 15.0, 0.8), (1.4, -0.8, 18.0, 1.0), (0.0, 1.8, 12.0, 0.7)]
        for bx, bz, bh, sc in stalks:
            p0 = (bx, 0.5, bz)
            p1 = (bx + sw * 0.4, bh * 0.55, bz)
            p2 = (bx + sw * sc, bh, bz + 0.6)
            c.capsule(p0, p1, 0.82, 0.75, (0.48, 0.58, 0.54))
            c.capsule(p1, p2, 0.75, 0.72, (0.64, 0.72, 0.68))
            # Cupped moon-white & pale-rose bell blossom with faint glowing heart.
            c.cone(p2, (p2[0] + 1.6, p2[1] - 1.2, p2[2] + 0.8), 1.0, 2.2 * sc, (0.94, 0.84, 0.90))
            c.ellipsoid((p2[0] + 1.2, p2[1] - 0.8, p2[2] + 0.6), (0.85, 0.85, 0.85),
                        (0.98, 0.94, 0.98), glow=vox.GLOW_OWN)
        c.ground()
        poses.append(c)
    return vox.ModelDef("wind_flower", 16, [("sway", poses)])


def _reeds():
    """Tall water-edge reeds with dark cylindrical cattail seed heads (16 vpm)."""
    poses = []
    stalks = [(-2.6, -0.8, 22.0, True), (-0.4, 1.2, 26.0, True), (2.2, 0.4, 20.0, True),
              (-1.4, -2.0, 17.0, False), (1.2, -1.6, 18.0, False)]
    for i in range(3):
        sw = 2.0 * math.sin(i * math.tau / 3.0)
        c = vox.Canvas(16, 14, 30)
        for bx, bz, bh, has_head in stalks:
            p0 = (bx, 0.5, bz)
            p1 = (bx + sw * 0.35, bh * 0.55, bz)
            p2 = (bx + sw, bh, bz)
            c.capsule(p0, p1, 0.85, 0.78, (0.18, 0.38, 0.20))
            c.capsule(p1, p2, 0.78, 0.72, (0.30, 0.52, 0.24))
            if has_head:
                h0 = (bx + sw * 0.72, bh * 0.76, bz)
                h1 = (bx + sw * 0.92, bh * 0.93, bz)
                c.capsule(h0, h1, 1.25, 1.15, (0.32, 0.18, 0.10))
        c.ground()
        poses.append(c)
    return vox.ModelDef("reeds", 16, [("sway", poses)])


def build():
    """Return all flora ModelDefs."""
    return [
        _fern(),
        _moss_cushion(),
        _make_mushroom("tiny", 16, stem_h=3.5, stem_r=0.9, cap_rx=2.4, cap_ry=1.8, lean=0.4),
        _make_mushroom("small", 16, stem_h=6.8, stem_r=1.15, cap_rx=3.8, cap_ry=2.6, lean=0.8),
        _make_mushroom("med", 16, stem_h=12.5, stem_r=1.6, cap_rx=6.2, cap_ry=4.2, lean=1.2),
        _make_mushroom("tall", 8, stem_h=18.5, stem_r=2.1, cap_rx=8.6, cap_ry=5.2, lean=1.6),
        _hanging_root(),
        _stalactite(),
        _sea_grass(),
        _coral_fan(),
        _wind_flower(),
        _reeds(),
    ]
