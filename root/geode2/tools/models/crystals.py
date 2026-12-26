"""Crystal clusters in three sizes across all eight crystal hues (dark & glowing).

Each size (crystal_small @16vpm, crystal_med @16vpm, crystal_large @8vpm) has
16 poses ordered as <hue>_dark and <hue>_glow for green, blue, white, yellow,
violet, red, opal, and black. Glowing crystal voxels use vox.glow_crystal(hue)
so they awaken smoothly with their world's light.
"""
import math
import numpy as np
import vox

BASE_ROCK = (0.20, 0.21, 0.24)

# Dark unlit glassy tint and awakened glowing tint for each of the eight hues.
HUE_COLORS = {
    "green":  ((0.08, 0.24, 0.18), (0.24, 0.90, 0.60)),
    "blue":   ((0.08, 0.16, 0.30), (0.28, 0.66, 1.00)),
    "white":  ((0.36, 0.38, 0.44), (0.94, 0.96, 1.00)),
    "yellow": ((0.28, 0.22, 0.08), (1.00, 0.84, 0.28)),
    "violet": ((0.18, 0.10, 0.28), (0.76, 0.44, 1.00)),
    "red":    ((0.26, 0.08, 0.09), (1.00, 0.34, 0.26)),
    "opal":   ((0.34, 0.32, 0.38), (0.94, 0.84, 0.96)),
    "black":  ((0.09, 0.09, 0.13), (0.56, 0.50, 0.84)),
}


def _add_spire(c, base, tip, r_base, dark_col, glow_col, lit, gkind):
    """Sculpt one tapered faceted crystal spire with a pointed tip."""
    base = np.asarray(base, dtype=np.float32)
    tip = np.asarray(tip, dtype=np.float32)
    mid = base + 0.76 * (tip - base)
    if lit:
        # Glowing core rising cleanly to a bright tip.
        m1 = c.cone(base, mid, r_base, r_base * 0.78, dark_col)
        m2 = c.cone(mid, tip, r_base * 0.78, 0.45, glow_col, glow=gkind)
        # Bright glowing veins along the upper 60% of the spire.
        c.paint_near_line(base + 0.42 * (tip - base), tip, r_base * 0.95, glow_col, glow=gkind, mask=m1 | m2)
    else:
        m1 = c.cone(base, mid, r_base, r_base * 0.78, dark_col)
        m2 = c.cone(mid, tip, r_base * 0.78, 0.45, vox.scale_rgb(dark_col, 1.35))
        c.paint_rim(vox.scale_rgb(dark_col, 1.45), min_exposed=3, mask=m1 | m2)


def _build_cluster(name, vpm, canvas_size, base_r, spires):
    """Generate dark and glowing poses for all eight hues of one crystal size."""
    groups = []
    for hue in vox.CRYSTAL_HUES:
        dark_col, glow_col = HUE_COLORS[hue]
        gkind = vox.glow_crystal(hue)
        for lit, suffix in ((False, "dark"), (True, "glow")):
            c = vox.Canvas(*canvas_size)
            c.ellipsoid((0.0, 1.0, 0.0), (base_r, 1.8, base_r), BASE_ROCK)
            for b, t, r in spires:
                _add_spire(c, b, t, r, dark_col, glow_col, lit, gkind)
            c.fill_interior(dark_col)
            c.ground()
            groups.append(("%s_%s" % (hue, suffix), [c]))
    return vox.ModelDef(name, vpm, groups)


def build():
    """Return crystal_small, crystal_med, and crystal_large ModelDefs."""
    small = _build_cluster(
        "crystal_small", 16, (12, 12, 12), 3.4,
        [
            ((0.0, 1.0, 0.0), (0.6, 8.8, 0.4), 1.65),
            ((-1.6, 1.0, 0.8), (-3.8, 6.2, 2.0), 1.25),
            ((1.8, 1.0, -0.6), (3.6, 5.6, -1.8), 1.20),
        ],
    )
    med = _build_cluster(
        "crystal_med", 16, (18, 18, 22), 5.4,
        [
            ((0.0, 1.2, 0.0), (0.8, 18.0, 0.5), 2.4),
            ((-2.4, 1.2, 1.2), (-6.2, 12.6, 3.2), 1.8),
            ((2.6, 1.2, -1.0), (6.4, 11.4, -2.8), 1.7),
            ((0.4, 1.2, 2.2), (1.8, 9.2, 5.6), 1.5),
            ((-1.2, 1.2, -2.4), (-3.6, 8.4, -5.4), 1.45),
        ],
    )
    large = _build_cluster(
        "crystal_large", 8, (22, 22, 28), 6.6,
        [
            ((0.0, 1.5, 0.0), (1.0, 24.5, 0.6), 3.0),
            ((-3.2, 1.5, 1.6), (-8.4, 17.5, 4.2), 2.2),
            ((3.4, 1.5, -1.4), (8.6, 16.0, -3.6), 2.1),
            ((0.8, 1.5, 3.0), (2.8, 13.5, 7.6), 1.9),
            ((-1.8, 1.5, -3.0), (-5.4, 12.5, -7.2), 1.8),
            ((3.6, 1.5, 2.2), (7.6, 9.8, 5.0), 1.5),
        ],
    )
    return [small, med, large]
