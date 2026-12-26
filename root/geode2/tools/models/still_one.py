"""The still one: a 2.2 m grey stone figure frozen in six uncanny poses (16 vpm).

Moves only when no light falls on it. Sculpted as an elongated, monolithic
figure of weathered pale limestone and dark slate cracks with impossibly long
slender limbs, angular stone shoulders, and a smooth faceless oval head. None
of its six frozen postures are aggressive or friendly -- simply watchful,
reaching, listening, stepping, crouching, or looming in silence.
"""
import numpy as np
import vox

STONE_LIGHT = (0.64, 0.65, 0.66)
STONE_MID = (0.48, 0.50, 0.52)
STONE_DARK = (0.30, 0.32, 0.35)
STONE_SEAM = (0.18, 0.20, 0.23)

SKEL = vox.Skeleton([
    # 2.2 m = 35 voxels tall (pelvis at y=17.5).
    ("pelvis", None, (0.0, 17.5, 0.0)),
    ("spine", "pelvis", (0.0, 5.2, 0.0)),
    ("chest", "spine", (0.0, 5.4, 0.0)),
    ("neck", "chest", (0.0, 2.2, 0.0)),
    ("head", "neck", (0.0, 2.8, 0.1)),

    ("sh_l", "chest", (4.0, 0.5, 0.0)),
    ("el_l", "sh_l", (0.6, -7.2, 0.0)),
    ("ha_l", "el_l", (0.2, -7.2, 0.4)),

    ("sh_r", "chest", (-4.0, 0.5, 0.0)),
    ("el_r", "sh_r", (-0.6, -7.2, 0.0)),
    ("ha_r", "el_r", (-0.2, -7.2, 0.4)),

    ("hip_l", "pelvis", (1.8, -0.6, 0.0)),
    ("kn_l", "hip_l", (0.0, -8.4, 0.0)),
    ("ft_l", "kn_l", (0.0, -8.4, 0.0)),

    ("hip_r", "pelvis", (-1.8, -0.6, 0.0)),
    ("kn_r", "hip_r", (0.0, -8.4, 0.0)),
    ("ft_r", "kn_r", (0.0, -8.4, 0.0)),
])


def _sculpt_still(angles):
    """Sculpt one monolithic grey stone pose with chiseled limbs and faceless head."""
    c = vox.Canvas(34, 30, 42)
    p = SKEL.pose(angles)
    body = c.sdf()

    pel, spn, chs, nck, hd = p["pelvis"], p["spine"], p["chest"], p["neck"], p["head"]
    # Tapered stone monolith torso and broad angular shoulders.
    body.capsule(pel, spn, 2.3, 1.9, k=0.0)
    body.capsule(spn, chs, 1.9, 2.9, k=0.8)
    body.capsule(p["sh_l"], p["sh_r"], 1.9, 1.9, k=1.0)
    body.capsule(chs, nck, 1.7, 1.25, k=0.8)

    # Smooth elongated faceless oval monolith head.
    hd_r = p.rot["head"]
    body.ellipsoid(hd + hd_r @ np.array([0.0, 0.5, 0.0], dtype=np.float32),
                   (2.1, 3.1, 2.3), rot=hd_r, k=0.7)

    # Impossibly long slender stone arms and tapering sculptural hands.
    for s in ("l", "r"):
        sh, el, ha = p["sh_" + s], p["el_" + s], p["ha_" + s]
        body.capsule(sh, el, 1.35, 1.05, k=0.7)
        body.capsule(el, ha, 1.05, 0.90, k=0.5)
        adir = ha - el
        u = adir / max(1e-4, float(np.linalg.norm(adir)))
        body.capsule(ha, ha + u * 2.8, 0.95, 0.55, k=0.4)

    # Long gaunt legs and heavy carved stone feet.
    for s in ("l", "r"):
        hip, kn, ft = p["hip_" + s], p["kn_" + s], p["ft_" + s]
        body.capsule(hip, kn, 1.65, 1.25, k=0.7)
        body.capsule(kn, ft, 1.25, 1.05, k=0.5)
        toe = ft + p.rot["ft_" + s] @ np.array([0.0, -0.4, 2.2], dtype=np.float32)
        body.capsule(ft, toe, 1.15, 0.85, k=0.4)

    m = c.fill_sdf(body, STONE_MID)
    # Stratified stone weathering bands and dark vertical face seam.
    c.paint_gradient_y(0.0, 36.0, STONE_DARK, STONE_LIGHT, mask=m)
    c.paint_mask(m & (((c.gy.astype(np.int32) // 4) % 3) == 0), STONE_MID)
    # Subtle carved vertical cleft down the front of the faceless oval head.
    seam_a = hd + hd_r @ np.array([0.0, -1.6, 2.1], dtype=np.float32)
    seam_b = hd + hd_r @ np.array([0.0, 2.2, 2.1], dtype=np.float32)
    c.paint_near_line(seam_a, seam_b, 0.72, STONE_SEAM, mask=m)
    # Darker chiseled collar & chest rib shadow line.
    c.paint_near_line(p["sh_l"], p["sh_r"], 0.85, STONE_DARK, mask=m & (c.gy < chs[1]))

    c.fill_interior(STONE_MID)
    c.ground()
    return c


def build():
    """Construct the still_one ModelDef with six frozen sculptural poses."""
    poses = [
        # 0: Watchful stillness, head tilted sharply to one side.
        {
            "spine": (3.0, 0.0, 0.0),
            "head": (4.0, 0.0, 24.0),
            "sh_l": (4.0, 0.0, 14.0),
            "el_l": (-10.0, 0.0, 0.0),
            "sh_r": (4.0, 0.0, -14.0),
            "el_r": (-10.0, 0.0, 0.0),
        },
        # 1: Frozen mid-step, silent long stride forward.
        {
            "root": (0.0, -0.8, 0.0),
            "spine": (10.0, 8.0, 0.0),
            "head": (-6.0, -8.0, -12.0),
            "hip_l": (-34.0, 0.0, 0.0),
            "kn_l": (16.0, 0.0, 0.0),
            "hip_r": (28.0, 0.0, 0.0),
            "kn_r": (22.0, 0.0, 0.0),
            "sh_l": (26.0, 0.0, 10.0),
            "el_l": (-14.0, 0.0, 0.0),
            "sh_r": (-38.0, 0.0, -10.0),
            "el_r": (-18.0, 0.0, 0.0),
        },
        # 2: Leaning slightly forward, one impossibly long arm reaching out.
        {
            "spine": (14.0, -10.0, 0.0),
            "head": (-8.0, 10.0, 10.0),
            "sh_r": (-94.0, 0.0, -6.0),
            "el_r": (-8.0, 0.0, 0.0),
            "sh_l": (16.0, 0.0, 16.0),
            "el_l": (-18.0, 0.0, 0.0),
            "hip_r": (-18.0, 0.0, 0.0),
            "kn_r": (14.0, 0.0, 0.0),
            "hip_l": (14.0, 0.0, 0.0),
            "kn_l": (10.0, 0.0, 0.0),
        },
        # 3: Listening -- torso turned, head cocked back, one hand near ear.
        {
            "spine": (-4.0, 26.0, 0.0),
            "head": (-6.0, -34.0, -18.0),
            "sh_l": (-126.0, -12.0, 22.0),
            "el_l": (-62.0, 0.0, -28.0),
            "sh_r": (12.0, 0.0, -16.0),
            "el_r": (-14.0, 0.0, 0.0),
        },
        # 4: Folded low on its haunches like a perched monolith, knees high.
        {
            "root": (0.0, -11.5, 0.0),
            "spine": (32.0, 0.0, 0.0),
            "head": (-22.0, 0.0, 14.0),
            "hip_l": (-118.0, 16.0, 0.0),
            "kn_l": (124.0, 0.0, 0.0),
            "hip_r": (-118.0, -16.0, 0.0),
            "kn_r": (124.0, 0.0, 0.0),
            "sh_l": (-34.0, 0.0, 14.0),
            "el_l": (-22.0, 0.0, -8.0),
            "sh_r": (-34.0, 0.0, -14.0),
            "el_r": (-22.0, 0.0, 8.0),
        },
        # 5: Looming upright with both long stone arms raised half-open like a gate.
        {
            "spine": (-6.0, 0.0, 0.0),
            "head": (-10.0, 0.0, 0.0),
            "sh_l": (-42.0, 18.0, 56.0),
            "el_l": (-26.0, 0.0, 10.0),
            "sh_r": (-42.0, -18.0, -56.0),
            "el_r": (-26.0, 0.0, -10.0),
        },
    ]
    return vox.ModelDef("still_one", 16, [("freeze", [_sculpt_still(a) for a in poses])])
