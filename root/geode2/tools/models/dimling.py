"""Dimling: a palm-sized puff of dark with two pale glowing eyes (16 vpm).

Lives wherever it is dark and feeds gently on light. Built as a soft smoky puff
with curling shadow wisps and two widely-spaced pale eyes that remain clear at
12 m. Includes hover, dart, sit-and-eat (progressively swelling with warm light
in its belly), and burst poses.
"""
import math
import vox

DARK_CORE = (0.09, 0.09, 0.13)
DARK_WISP = (0.16, 0.17, 0.23)
EYE_COL = (0.94, 0.96, 1.00)
WARM_BELLY = (0.96, 0.80, 0.38)
SPARK_COL = (0.86, 0.92, 1.00)


def _make_hover(phase):
    """Bobbing soot-puff with undulating shadow tendrils and wide pale eyes."""
    c = vox.Canvas(18, 18, 18)
    bob = 4.5 + 1.2 * math.sin(phase)
    s = c.sdf()
    s.ellipsoid((0.0, bob + 2.6, 0.4), (3.4, 3.1, 3.6))
    # Two wispy shadow ears/tufts lifting slightly on top for crisp silhouette.
    ear_sway = 0.5 * math.cos(phase)
    s.capsule((-1.9, bob + 4.4, -0.2), (-2.9, bob + 6.4 + ear_sway, -1.6), 1.3, 0.5, k=0.9)
    s.capsule((1.9, bob + 4.4, -0.2), (2.9, bob + 6.4 - ear_sway, -1.6), 1.3, 0.5, k=0.9)
    # Three trailing smoke tails curving softly behind and underneath.
    for sx, off in ((-1.7, 0.0), (0.0, 1.4), (1.7, 2.8)):
        sw = 0.7 * math.sin(phase + off)
        s.capsule((sx, bob + 1.4, -0.6), (sx * 0.9 + sw, bob - 1.6, -2.8), 1.35, 0.5, k=0.9)
    m = c.fill_sdf(s, DARK_CORE)
    c.paint_rim(DARK_WISP, min_exposed=3, mask=m)
    # Two distinct pale glowing eyes spaced well apart on the +z face.
    for sx in (-1.6, 1.6):
        c.ellipsoid((sx, bob + 2.9, 3.25), (0.95, 1.08, 0.78), EYE_COL, glow=vox.GLOW_OWN)
    c.fill_interior(DARK_CORE)
    return c


def _make_dart(frame):
    """Stretched soot-comet lunging forward along +z with trailing shadow streamers."""
    c = vox.Canvas(18, 18, 18)
    stretch = (0.0, 0.4, 0.8)[frame]
    bob = 5.2 + (0.0, 0.4, -0.2)[frame]
    s = c.sdf()
    s.ellipsoid((0.0, bob + 2.2, 1.4 + stretch), (2.8, 2.4, 3.8 + stretch * 0.6))
    # Swept-back shadow streamers trailing along -z.
    s.capsule((0.0, bob + 2.3, -1.2), (0.0, bob + 2.5, -6.2 - stretch), 1.9, 0.45, k=1.0)
    s.capsule((-1.5, bob + 3.2, -0.6), (-2.6, bob + 4.1, -5.2), 1.1, 0.4, k=0.8)
    s.capsule((1.5, bob + 3.2, -0.6), (2.6, bob + 4.1, -5.2), 1.1, 0.4, k=0.8)
    m = c.fill_sdf(s, DARK_CORE)
    c.paint_rim(DARK_WISP, min_exposed=3, mask=m)
    for sx in (-1.35, 1.35):
        c.ellipsoid((sx, bob + 2.4, 4.4 + stretch), (0.85, 0.88, 0.72), EYE_COL, glow=vox.GLOW_OWN)
    c.fill_interior(DARK_CORE)
    return c


def _make_eat(step):
    """Perched directly on the ground (y=0), swelling larger as it drinks light."""
    c = vox.Canvas(18, 18, 18)
    t = step / 3.0
    rx = 3.6 + 2.0 * t
    ry = 2.6 + 1.8 * t
    rz = 3.5 + 1.9 * t
    s = c.sdf()
    s.ellipsoid((0.0, ry * 0.88, 0.0), (rx, ry, rz))
    # Squashed flat base hugging the lamp or glowcap beneath.
    s.cylinder((0.0, 0.0, 0.0), (0.0, 1.8, 0.0), rx * 0.92, k=0.7)
    # Flattened ears drooping outwards with fullness.
    s.capsule((-rx * 0.55, ry * 1.35, -0.4), (-rx * 0.95, ry * 1.55, -1.2), 1.1, 0.5, k=0.8)
    s.capsule((rx * 0.55, ry * 1.35, -0.4), (rx * 0.95, ry * 1.55, -1.2), 1.1, 0.5, k=0.8)
    m = c.fill_sdf(s, DARK_CORE)
    c.paint_rim(DARK_WISP, min_exposed=3, mask=m)
    # Warm swallowed glow shining softly from the lower belly as it swells.
    if step >= 1:
        c.paint_near_point((0.0, 1.4, rz * 0.55), 1.2 + 0.9 * t, WARM_BELLY, glow=vox.GLOW_OWN, mask=m)
    for sx in (-1.6 - 0.5 * t, 1.6 + 0.5 * t):
        c.ellipsoid((sx, ry * 1.05, rz * 0.80), (0.90, 0.75 + 0.25 * (1.0 - t), 0.72), EYE_COL, glow=vox.GLOW_OWN)
    c.fill_interior(DARK_CORE)
    c.ground()
    return c


def _make_burst(step):
    """Puff apart into expanding dark soot clouds and two fading pale sparks."""
    c = vox.Canvas(18, 18, 18)
    cy = 7.0
    if step == 0:
        # Sudden over-inflated flash before popping.
        c.ellipsoid((0.0, cy, 0.0), (4.8, 4.4, 4.6), DARK_WISP)
        for sx in (-2.0, 2.0):
            c.ellipsoid((sx, cy + 0.4, 3.6), (1.1, 1.1, 0.9), EYE_COL, glow=vox.GLOW_OWN)
    else:
        spread = 2.0 + 2.1 * step
        rad = max(0.85, 2.4 - 0.55 * step)
        offsets = [
            (-1.0, 0.5, 0.4), (1.0, 0.5, 0.4), (0.0, 1.1, -0.4),
            (-0.8, -0.8, -0.6), (0.8, -0.8, -0.6), (0.0, -0.3, 1.0),
        ]
        for ox, oy, oz in offsets:
            c.ellipsoid((ox * spread, cy + oy * spread * 0.75, oz * spread),
                        (rad, rad * 0.9, rad), DARK_CORE if step == 1 else DARK_WISP)
        # Two bright sparks drifting upward where the eyes were.
        if step <= 2:
            sp_r = 1.2 if step == 1 else 0.85
            for sx in (-1.6 - step, 1.6 + step):
                c.ellipsoid((sx, cy + 1.0 + step * 1.1, 2.4), (sp_r, sp_r, sp_r), SPARK_COL, glow=vox.GLOW_OWN)
    return c


def build():
    """Construct the dimling ModelDef with hover, dart, eat, and burst poses."""
    hover = [_make_hover(i * math.tau / 4.0) for i in range(4)]
    dart = [_make_dart(i) for i in range(3)]
    eat = [_make_eat(i) for i in range(4)]
    burst = [_make_burst(i) for i in range(4)]
    return vox.ModelDef(
        "dimling",
        16,
        [
            ("hover", hover),
            ("dart", dart),
            ("eat", eat),
            ("burst", burst),
        ],
    )
