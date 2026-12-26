"""Glowcaps: clusters of small glowing Underwood mushrooms in three kinds (16 vpm).

Each kind has a distinct silhouette at 12 m while sharing curved pale stalks and
luminous caps/gills: domed teal-green caps, slender hanging lantern bells with
warm chartreuse undersides, and wide tiered parasol fans.
"""
import math
import vox

SOIL = (0.20, 0.14, 0.10)
MOSS = (0.14, 0.34, 0.22)
STEM_LIGHT = (0.74, 0.78, 0.68)
STEM_DARK = (0.48, 0.52, 0.44)


def _add_mushroom(c, base, top, stem_r, cap_rx, cap_ry, cap_top_col, cap_glow_col, gill_col, kind="dome"):
    """Sculpt one curved mushroom stalk and cap with glowing undersides and rim."""
    mid = (
        0.5 * (base[0] + top[0]) + (top[0] - base[0]) * 0.25,
        0.5 * (base[1] + top[1]) + 0.6,
        0.5 * (base[2] + top[2]) + (top[2] - base[2]) * 0.25,
    )
    c.capsule(base, mid, stem_r * 1.15, stem_r * 0.9, STEM_DARK)
    c.capsule(mid, top, stem_r * 0.9, stem_r * 0.75, STEM_LIGHT)

    if kind == "dome":
        # Rounded dome cap with glowing lower skirt and rim.
        cap = c.sdf()
        cap.ellipsoid((top[0], top[1] + cap_ry * 0.35, top[2]), (cap_rx, cap_ry, cap_rx))
        # Flatten underside so gills overhang the stalk cleanly.
        cap.round_box((top[0], top[1] - cap_ry * 0.85, top[2]), (cap_rx + 1.5, cap_ry * 0.85, cap_rx + 1.5),
                      0.2, op="sub")
        m = c.fill_sdf(cap, cap_top_col)
        c.paint_height(top[1] - 0.5, top[1] + 1.3, gill_col, glow=vox.GLOW_OWN, mask=m)
        c.paint_height(top[1] + 1.2, top[1] + 2.2, cap_glow_col, glow=vox.GLOW_OWN,
                       mask=m & (c.surface_exposure() >= 2))
    elif kind == "bell":
        # Tall conical lantern bell cap with bright glowing rim and inner mouth.
        c.cone((top[0], top[1] - 0.5, top[2]), (top[0], top[1] + cap_ry * 1.45, top[2]),
               cap_rx, cap_rx * 0.25, cap_top_col)
        c.ellipsoid((top[0], top[1] - 0.3, top[2]), (cap_rx * 0.88, 1.0, cap_rx * 0.88),
                    gill_col, glow=vox.GLOW_OWN)
        c.paint_height(top[1] - 0.6, top[1] + 0.8, cap_glow_col, glow=vox.GLOW_OWN,
                       mask=c.filled & (c.gy <= top[1] + 0.8))
    else:
        # Wide flat parasol / shelf cap with glowing scalloped rim and pale top spots.
        c.ellipsoid((top[0], top[1] + 0.6, top[2]), (cap_rx, cap_ry * 0.65, cap_rx), cap_top_col)
        c.ellipsoid((top[0], top[1] - 0.1, top[2]), (cap_rx * 0.88, 0.75, cap_rx * 0.88),
                    gill_col, glow=vox.GLOW_OWN)
        # Glowing outer lip ring.
        dx = c.gx - top[0]
        dz = c.gz - top[2]
        r2 = dx * dx + dz * dz
        rim = c.filled & (r2 >= (cap_rx * 0.62) ** 2) & (c.gy >= top[1] - 0.4) & (c.gy <= top[1] + 1.4)
        c.paint_mask(rim, cap_glow_col, glow=vox.GLOW_OWN)


def _kind_dome():
    """Cluster of three plump dioptase-green glowing dome mushrooms on a moss tuft."""
    c = vox.Canvas(16, 16, 16)
    c.ellipsoid((0.0, 0.6, 0.0), (4.6, 1.4, 4.4), MOSS)
    c.paint_height(0.0, 0.9, SOIL)
    top_col = (0.14, 0.52, 0.38)
    rim_col = (0.34, 0.96, 0.62)
    gill_col = (0.64, 1.00, 0.80)
    _add_mushroom(c, (0.0, 1.0, -0.4), (0.5, 9.2, 0.4), 1.15, 4.1, 3.2, top_col, rim_col, gill_col, "dome")
    _add_mushroom(c, (-2.6, 1.0, 1.2), (-4.0, 5.4, 2.4), 0.95, 2.9, 2.2, top_col, rim_col, gill_col, "dome")
    _add_mushroom(c, (2.8, 1.0, -1.2), (4.2, 6.2, -2.0), 0.95, 3.1, 2.3, top_col, rim_col, gill_col, "dome")
    c.fill_interior()
    c.ground()
    return c


def _kind_bell():
    """Four tall slender bell-shaped lantern mushrooms glowing warm chartreuse-gold."""
    c = vox.Canvas(16, 16, 16)
    c.ellipsoid((0.0, 0.6, 0.0), (4.2, 1.3, 4.0), MOSS)
    top_col = (0.28, 0.56, 0.24)
    rim_col = (0.78, 1.00, 0.48)
    gill_col = (1.00, 0.94, 0.56)
    specs = [
        ((-0.2, 1.0, -0.2), (-0.6, 10.6, 0.2), 0.85, 2.7, 2.9),
        ((2.2, 1.0, 0.8), (4.4, 7.6, 2.2), 0.78, 2.3, 2.3),
        ((-2.4, 1.0, 1.2), (-4.6, 5.8, 2.6), 0.75, 2.1, 2.1),
        ((0.6, 1.0, -2.2), (1.6, 6.4, -4.0), 0.75, 2.0, 2.0),
    ]
    for base, top, sr, crx, cry in specs:
        _add_mushroom(c, base, top, sr, crx, cry, top_col, rim_col, gill_col, "bell")
    c.fill_interior()
    c.ground()
    return c


def _kind_fan():
    """Wide tiered pale cyan-mint parasol mushrooms glowing along their thin rims."""
    c = vox.Canvas(16, 16, 16)
    c.ellipsoid((0.0, 0.6, 0.0), (4.5, 1.3, 4.3), MOSS)
    top_col = (0.20, 0.48, 0.58)
    rim_col = (0.64, 0.98, 0.96)
    gill_col = (0.86, 1.00, 0.98)
    _add_mushroom(c, (0.0, 1.0, 0.0), (-0.4, 9.6, 0.0), 1.10, 5.2, 2.2, top_col, rim_col, gill_col, "fan")
    _add_mushroom(c, (2.2, 1.0, 1.4), (3.6, 5.6, 2.4), 0.90, 3.6, 1.8, top_col, rim_col, gill_col, "fan")
    _add_mushroom(c, (-2.6, 1.0, -1.2), (-3.8, 4.4, -2.0), 0.85, 3.1, 1.6, top_col, rim_col, gill_col, "fan")
    c.fill_interior()
    c.ground()
    return c


def build():
    """Construct the glowcaps ModelDef with three distinct glowing mushroom kinds."""
    return vox.ModelDef(
        "glowcaps",
        16,
        [
            ("dome", [_kind_dome()]),
            ("bell", [_kind_bell()]),
            ("fan", [_kind_fan()]),
        ],
    )
