"""The great eel of the Still Sea: head, body segment, and tail at 8 vpm.

The game strings the head (3 m), 12 body segments (2 m each), and tail into a
single blind ancient leviathan gliding under the dark water. Sculpted with
scarred slate-blue hide, pale chalk belly, milky-white blind eyes, trailing
sensory whiskers, a tall dorsal fin crest, and flank rows of small blue lights.
"""
import math
import numpy as np
import vox

HIDE_DARK = (0.09, 0.14, 0.22)
HIDE_MID = (0.15, 0.23, 0.34)
HIDE_SCAR = (0.34, 0.42, 0.50)
BELLY = (0.48, 0.56, 0.62)
FIN_COL = (0.14, 0.30, 0.42)
BLIND_EYE = (0.86, 0.90, 0.96)
WHISKER = (0.62, 0.72, 0.80)
TEETH = (0.88, 0.86, 0.78)
LIGHT_OFF = (0.10, 0.22, 0.32)
LIGHT_ON = (0.34, 0.78, 1.00)


def _eel_head_pose(jaw_deg, lunging=False):
    """Sculpt the 3-block (24-voxel) eel head with jaws shut, open, or biting."""
    c = vox.Canvas(20, 26, 20)
    cy = 8.5
    # Neck/skull body running from -11.5 (joins body segment) to +11.5 (snout).
    s = c.sdf()
    s.capsule((0.0, cy, -10.5), (0.0, cy + 0.6, 2.0), 4.6, 4.8, k=0.0)
    # Upper cranium and heavy blunt snout projecting forward (+z).
    up_pitch = -10.0 if lunging else (-6.0 if jaw_deg > 10.0 else 0.0)
    ur = vox.rot_matrix(pitch=up_pitch)
    hinge = np.array([0.0, cy - 0.8, 1.5], dtype=np.float32)
    snout_a = hinge + ur @ np.array([0.0, 2.0, 0.5])
    snout_b = hinge + ur @ np.array([0.0, 1.4, 9.6])
    s.capsule(snout_a, snout_b, 4.2, 2.6, k=1.0)
    # Prominent old ridged brow plates over the blind eyes.
    for sgn in (-1.0, 1.0):
        brow = hinge + ur @ np.array([sgn * 2.8, 3.0, 4.2])
        s.ellipsoid(brow, (1.6, 1.3, 2.6), rot=ur, k=0.8)

    # Lower jaw hinging downward by jaw_deg.
    jr = vox.rot_matrix(pitch=jaw_deg)
    jaw_a = hinge + jr @ np.array([0.0, -1.6, 0.2])
    jaw_b = hinge + jr @ np.array([0.0, -1.2, 8.8])
    s.capsule(jaw_a, jaw_b, 3.6, 2.1, k=0.8)

    # Tall ancient notched dorsal crest sweeping back along the skull.
    s.sheet((0.0, cy + 4.4, -10.5), (0.0, cy + 8.0, -6.5),
            (0.0, cy + 4.2, 1.5), (0.0, cy + 6.4, -1.5), thickness=0.75, k=0.8)

    m = c.fill_sdf(s, HIDE_MID)
    c.paint_height(0.0, cy - 1.6, BELLY, mask=m)
    c.paint_height(cy + 4.5, 20.0, FIN_COL, mask=m)
    # Pale ancient scars across the upper snout and crown.
    c.paint_near_line((-2.2, cy + 3.8, 3.5), (2.4, cy + 3.6, 6.0), 0.9, HIDE_SCAR, mask=m)
    c.paint_near_line((-1.8, cy + 4.2, -4.0), (1.6, cy + 4.0, -2.5), 0.8, HIDE_SCAR, mask=m)

    # Curved pale teeth inside the jaws when open or biting.
    if jaw_deg > 8.0:
        for tz in (3.5, 5.8, 8.0):
            for sgn in (-1.0, 1.0):
                ut = hinge + ur @ np.array([sgn * 1.9, 0.2, tz])
                lt = hinge + jr @ np.array([sgn * 1.6, 0.0, tz - 0.5])
                c.capsule(ut, ut + ur @ np.array([0.0, -1.4, 0.0]), 0.55, 0.35, TEETH)
                c.capsule(lt, lt + jr @ np.array([0.0, 1.2, 0.0]), 0.50, 0.35, TEETH)

    # Large milky-white blind eyes & long sensory whiskers on both sides.
    for sgn in (-1.0, 1.0):
        ep = hinge + ur @ np.array([sgn * 3.5, 1.7, 4.6])
        c.ellipsoid(ep, (1.25, 1.25, 1.45), BLIND_EYE, glow=vox.GLOW_OWN)
        # Long upper and lower whiskers sweeping backward along the cheeks.
        w_base1 = hinge + ur @ np.array([sgn * 2.6, 0.8, 8.4])
        w_mid1 = hinge + np.array([sgn * (6.8 if lunging else 5.8), 0.6, 3.2])
        w_tip1 = hinge + np.array([sgn * (8.6 if lunging else 7.4), -0.4, -4.5])
        c.capsule(w_base1, w_mid1, 0.72, 0.62, WHISKER)
        c.capsule(w_mid1, w_tip1, 0.62, 0.52, WHISKER)

        w_base2 = hinge + jr @ np.array([sgn * 2.1, -1.8, 7.2])
        w_tip2 = hinge + np.array([sgn * 6.0, -3.2, -1.5])
        c.capsule(w_base2, w_tip2, 0.62, 0.50, WHISKER)

        # Row of small glowing blue flank lights behind the jaw.
        for lz in (-8.0, -4.5, -1.0):
            c.ellipsoid((sgn * 4.4, cy, lz), (0.85, 0.85, 0.85), LIGHT_ON, glow=vox.GLOW_OWN)

    c.fill_interior(HIDE_DARK)
    return c


def _eel_body_pose(bright):
    """Sculpt one 2-block (16-voxel) body segment with dark or bright blue side lights."""
    c = vox.Canvas(14, 18, 16)
    cy = 7.0
    s = c.sdf()
    # Slightly longer capsule overlap (-7.5..+7.5) so strung segments join cleanly on curves.
    s.capsule((0.0, cy, -7.2), (0.0, cy, 7.2), 4.5, 4.5, k=0.0)
    # Continuous dorsal fin ribbon along top spine.
    s.round_box((0.0, cy + 5.2, 0.0), (0.85, 2.4, 7.6), 0.35, k=0.7)
    m = c.fill_sdf(s, HIDE_MID)
    c.paint_height(0.0, cy - 1.8, BELLY, mask=m)
    c.paint_height(cy + 4.0, 16.0, FIN_COL, mask=m)
    c.paint_band("y", cy + 1.5, cy + 3.2, HIDE_DARK, mask=m)
    # Two small blue light organs on each side (dark vs bright for travelling wave).
    lcol = LIGHT_ON if bright else LIGHT_OFF
    lglow = vox.GLOW_OWN if bright else vox.GLOW_NONE
    for sgn in (-1.0, 1.0):
        for lz in (-4.0, 4.0):
            c.ellipsoid((sgn * 4.3, cy, lz), (0.90, 0.90, 0.95), lcol, glow=lglow)
    c.fill_interior(HIDE_DARK)
    return c


def _eel_tail_pose(bright):
    """Sculpt the tapering 3-block (24-voxel) eel tail with sweeping ribbon fin."""
    c = vox.Canvas(14, 24, 16)
    cy = 7.0
    s = c.sdf()
    # Joins body at +z = +10.0 and tapers gracefully to a point at -z = -10.5.
    s.capsule((0.0, cy, 10.0), (0.0, cy, -1.0), 4.5, 2.4, k=0.0)
    s.capsule((0.0, cy, -1.0), (0.0, cy, -10.2), 2.4, 0.75, k=0.9)
    # Sweeping dorsal & ventral caudal fins tapering cleanly to a pointed tip at -z.
    s.sheet((0.0, cy + 4.0, 10.0), (0.0, cy + 6.2, 2.0),
            (0.0, cy + 0.5, -10.8), (0.0, cy + 2.2, -7.5), thickness=0.70, k=0.7)
    s.sheet((0.0, cy - 2.4, 5.0), (0.0, cy - 3.4, -2.0),
            (0.0, cy - 0.4, -10.8), (0.0, cy - 1.4, -7.5), thickness=0.65, k=0.7)
    m = c.fill_sdf(s, HIDE_MID)
    c.paint_height(0.0, cy - 1.6, BELLY, mask=m)
    c.paint_height(cy + 3.4, 16.0, FIN_COL, mask=m)
    lcol = LIGHT_ON if bright else LIGHT_OFF
    lglow = vox.GLOW_OWN if bright else vox.GLOW_NONE
    for sgn in (-1.0, 1.0):
        for lz, lx in ((6.0, 3.8), (0.0, 2.4), (-5.5, 1.4)):
            c.ellipsoid((sgn * lx, cy, lz), (0.82, 0.82, 0.85), lcol, glow=lglow)
    c.fill_interior(HIDE_DARK)
    return c


def build():
    """Return eel_head, eel_body, and eel_tail ModelDefs (8 voxels per metre)."""
    head = vox.ModelDef(
        "eel_head", 8,
        [
            ("shut", [_eel_head_pose(2.0, False)]),
            ("open", [_eel_head_pose(32.0, False)]),
            ("bite", [_eel_head_pose(16.0, True)]),
        ],
        keep_ground=False,
    )
    body = vox.ModelDef(
        "eel_body", 8,
        [("dark", [_eel_body_pose(False)]), ("bright", [_eel_body_pose(True)])],
        keep_ground=False,
    )
    tail = vox.ModelDef(
        "eel_tail", 8,
        [("dark", [_eel_tail_pose(False)]), ("bright", [_eel_tail_pose(True)])],
        keep_ground=False,
    )
    return [head, body, tail]
