"""The Moth Queen of Underwood: a 7 m ancient furred moth (4 voxels per metre).

Huge, old, furred, and sad: built with a shaggy wool-collared thorax, drooping
banded abdomen, sweeping feathery crown-antennae, pale sorrowful eyes, and four
broad ancient wings with long trailing hindwing tails and glowing eyespots.
Includes fly (6), land (3), eat_light (3), turn (3), wounded (2), and rest (2).
"""
import math
import numpy as np
import vox

FUR_COLLAR = (0.76, 0.72, 0.62)
FUR_MID = (0.52, 0.46, 0.36)
FUR_DARK = (0.30, 0.25, 0.20)
WING_PALE = (0.68, 0.70, 0.58)
WING_MID = (0.42, 0.44, 0.34)
WING_EDGE = (0.24, 0.24, 0.20)
ANTENNA = (0.86, 0.76, 0.48)
EYE_GLOW = (1.00, 0.90, 0.56)
SPOT_GLOW = (0.58, 0.98, 0.74)
SPOT_CORE = (1.00, 0.94, 0.62)


def _sculpt_queen(
    wing_l=10.0,
    wing_r=10.0,
    tail_lag=0.0,
    body_pitch=0.0,
    body_roll=0.0,
    head_bow=10.0,
    cy=9.0,
    legs_down=False,
    folded=False,
    dim_eyes=False,
    ground=False,
):
    """Sculpt one pose of the 7 m moth queen at 4 voxels per metre."""
    c = vox.Canvas(34, 30, 26)
    brot = vox.rot_matrix(pitch=body_pitch, roll=body_roll)
    ctr = np.array([0.0, cy, 0.0], dtype=np.float32)

    def bw(x, y, z):
        return ctr + brot @ np.array([x, y, z], dtype=np.float32)

    # --- 1. Heavy furred body, shaggy collar, drooping abdomen, sad bowed head ---
    body = c.sdf()
    # Drooping segmented abdomen trailing along -z.
    body.capsule(bw(0.0, 0.2, 1.0), bw(0.0, -0.8, -5.8), 2.5, 1.9, k=0.0)
    body.capsule(bw(0.0, -0.8, -5.8), bw(0.0, -2.0, -9.2), 1.9, 0.95, k=0.9)
    # Massive plush furred thorax & hunched shaggy collar mantle.
    body.ellipsoid(bw(0.0, 1.1, 2.6), (3.4, 3.0, 3.4), rot=brot, k=1.1)
    body.ellipsoid(bw(0.0, 2.2, 4.0), (3.8, 2.4, 2.6), rot=brot, k=1.0)
    # Drooping sad head nestled low beneath the shaggy collar.
    hrot = brot @ vox.rot_matrix(pitch=head_bow)
    head = bw(0.0, 0.4, 6.4)
    body.ellipsoid(head, (2.2, 1.9, 2.0), rot=hrot, k=0.8)
    bm = c.fill_sdf(body, FUR_MID)

    # Banded fur shading on abdomen & bright pale shaggy collar around thorax.
    c.paint_near_point(bw(0.0, 2.4, 3.8), 3.6, FUR_COLLAR, mask=bm)
    for zb in (-2.5, -5.5, -8.0):
        c.paint_near_point(bw(0.0, -0.6, zb), 1.6, FUR_DARK, mask=bm)

    # Large sorrowful luminous eyes angled downward on the front of the head.
    ecol = (0.86, 0.64, 0.30) if dim_eyes else EYE_GLOW
    for sgn in (-1.0, 1.0):
        ep = head + hrot @ np.array([sgn * 1.45, -0.15, 1.45], dtype=np.float32)
        c.ellipsoid(ep, (0.95, 1.15, 0.85), ecol, glow=vox.GLOW_OWN)
        # Sweeping feathery crown-antennae arching backward over her collar.
        a0 = head + hrot @ np.array([sgn * 1.0, 1.4, 0.8], dtype=np.float32)
        a1 = head + hrot @ np.array([sgn * 3.4, 3.8, 2.0], dtype=np.float32)
        a2 = head + hrot @ np.array([sgn * 5.2, 4.6, -0.8], dtype=np.float32)
        c.capsule(a0, a1, 0.85, 0.72, ANTENNA)
        c.capsule(a1, a2, 0.72, 0.55, ANTENNA)

    # Six slender legs (planted downward when landing/resting, tucked under chest in flight).
    for iz, lz in enumerate((3.8, 1.6, -0.6)):
        for sgn in (-1.0, 1.0):
            hip = bw(sgn * 2.0, -1.6, lz)
            if legs_down:
                foot = bw(sgn * (3.2 + iz * 0.4), -6.2, lz + 0.8 - iz * 0.6)
            else:
                foot = bw(sgn * 2.2, -3.6, lz - 1.2)
            c.capsule(hip, foot, 0.68, 0.52, FUR_DARK)

    # --- 2. Four great ancient wings (~7 m span = 28..31 voxels across at 4 vpm) ---
    for sgn, wdeg in ((1.0, wing_l), (-1.0, wing_r)):
        if folded:
            # Steeply folded wings pitched upward over her back like a sad cloak/tent.
            r_f = bw(sgn * 1.8, 1.8, 3.4)
            r_b = bw(sgn * 1.5, 0.6, -3.2)
            top_f = bw(sgn * 4.4, 12.2, 0.6)
            top_b = bw(sgn * 4.0, 10.0, -6.2)
            tail = bw(sgn * 3.2, 4.6, -11.4)
            m1 = c.sheet(r_f, top_f, r_b, top_b, thickness=0.78, color=WING_MID, sag=bw(sgn * 0.8, 0.0, 0.0) - ctr)
            m2 = c.sheet(r_b, top_b, bw(sgn * 1.0, -0.8, -6.8), tail, thickness=0.72, color=WING_EDGE)
            c.paint_near_point(0.5 * (top_f + top_b), 2.3, SPOT_GLOW, glow=vox.GLOW_OWN, mask=m1 | m2)
            c.paint_near_point(0.5 * (top_f + top_b), 1.2, SPOT_CORE, glow=vox.GLOW_OWN, mask=m1 | m2)
            continue

        # Open flight wings: broad scalloped forewing + sweeping swallowtail hindwing.
        rad = math.radians(wdeg)
        cw, sw = math.cos(rad), math.sin(rad)
        h_rad = math.radians(wdeg + tail_lag)
        ch, sh = math.cos(h_rad), math.sin(h_rad)

        # Forewing spanning ~14 voxels (3.5 m) per side -> 7 m total wingspan.
        r_f = bw(sgn * 2.2, 1.6, 4.2)
        r_m = bw(sgn * 2.0, 0.8, -1.2)
        tip_f = bw(sgn * (2.2 + 13.8 * cw), 1.8 + 13.8 * sw, 5.2)
        tip_m = bw(sgn * (2.2 + 12.2 * cw), 1.0 + 11.4 * sw, -1.8)
        sag_v = brot @ np.array([0.0, -1.0 * math.sin(rad), -0.6], dtype=np.float32)
        fw_m = c.sheet(r_f, tip_f, r_m, tip_m, thickness=0.82, color=WING_PALE, sag=sag_v)

        # Hindwing with long graceful trailing swallowtail streamers.
        r_b = bw(sgn * 1.4, -0.4, -6.4)
        hw_outer = bw(sgn * (1.8 + 9.2 * ch), 0.2 + 8.6 * sh, -4.8)
        hw_tail = bw(sgn * (1.8 + 6.4 * ch), -0.8 + 5.8 * sh, -12.6)
        hw_m = c.sheet(r_m, hw_outer, r_b, hw_tail, thickness=0.75, color=WING_MID)
        c.capsule(hw_outer, hw_tail, 1.05, 0.58, WING_EDGE)

        # Dark ancient wing borders & thick leading costal vein.
        c.capsule(r_f, tip_f, 1.15, 0.72, WING_EDGE)
        c.paint_near_line(tip_f, tip_m, 1.6, WING_EDGE, mask=fw_m)
        c.paint_near_line(tip_m, hw_outer, 1.5, WING_EDGE, mask=fw_m | hw_m)

        # Luminous dioptase-green & golden eyespots glowing on both forewings and hindwings.
        f_spot = 0.58 * tip_f + 0.42 * r_m
        c.paint_near_point(f_spot, 2.35, SPOT_GLOW, glow=vox.GLOW_OWN, mask=fw_m)
        c.paint_near_point(f_spot, 1.25, SPOT_CORE, glow=vox.GLOW_OWN, mask=fw_m)
        h_spot = 0.55 * hw_outer + 0.45 * r_b
        c.paint_near_point(h_spot, 1.65, SPOT_GLOW, glow=vox.GLOW_OWN, mask=hw_m)

    c.fill_interior(FUR_MID)
    if ground:
        c.ground()
    return c


def build():
    """Construct the moth_queen ModelDef with all six required pose groups."""
    # 1. Fly (6 slow heavy wingbeats with trailing hindwing phase lag).
    fly_specs = [
        (42.0, -14.0, 4.0, 9.5),
        (20.0, -10.0, 0.0, 10.6),
        (-10.0, 8.0, -4.0, 11.2),
        (-34.0, 14.0, -6.0, 10.2),
        (-12.0, 10.0, -2.0, 8.8),
        (22.0, -8.0, 2.0, 8.6),
    ]
    fly = [
        _sculpt_queen(wing_l=w, wing_r=w, tail_lag=lag, body_pitch=bp, cy=cy)
        for w, lag, bp, cy in fly_specs
    ]

    # 2. Land (pitching nose-up, legs extended down, wings flaring back to settle).
    land = [
        _sculpt_queen(wing_l=38.0, wing_r=38.0, body_pitch=-22.0, head_bow=20.0, cy=10.0, legs_down=True),
        _sculpt_queen(wing_l=24.0, wing_r=24.0, body_pitch=-12.0, head_bow=16.0, cy=8.2, legs_down=True, ground=True),
        _sculpt_queen(wing_l=14.0, wing_r=14.0, body_pitch=-2.0, head_bow=14.0, cy=7.0, legs_down=True, ground=True),
    ]

    # 3. Eat light (crouched low, bowing head gently down toward a glow, wings quivering).
    eat_light = [
        _sculpt_queen(wing_l=18.0, wing_r=18.0, body_pitch=14.0, head_bow=26.0, cy=7.2, legs_down=True, ground=True),
        _sculpt_queen(wing_l=28.0, wing_r=28.0, body_pitch=20.0, head_bow=36.0, cy=6.8, legs_down=True, ground=True),
        _sculpt_queen(wing_l=14.0, wing_r=14.0, body_pitch=16.0, head_bow=30.0, cy=7.0, legs_down=True, ground=True),
    ]

    # 4. Turn round (banking heavily in a wide slow cavern wheel).
    turn = [
        _sculpt_queen(wing_l=32.0, wing_r=-8.0, body_roll=22.0, body_pitch=-4.0, cy=10.5),
        _sculpt_queen(wing_l=40.0, wing_r=-16.0, body_roll=34.0, body_pitch=-6.0, cy=11.0),
        _sculpt_queen(wing_l=16.0, wing_r=4.0, body_roll=16.0, body_pitch=-2.0, cy=10.0),
    ]

    # 5. Wounded (slumped unevenly on the ground, one wing drooping broken, sad dimmed eyes).
    wounded = [
        _sculpt_queen(wing_l=8.0, wing_r=-22.0, body_roll=-18.0, body_pitch=12.0, head_bow=34.0,
                      cy=6.5, legs_down=True, dim_eyes=True, ground=True),
        _sculpt_queen(wing_l=18.0, wing_r=-26.0, body_roll=-22.0, body_pitch=16.0, head_bow=40.0,
                      cy=6.2, legs_down=True, dim_eyes=True, ground=True),
    ]

    # 6. At rest with steeply folded wings (ancient cloaked silhouette, gentle breath).
    rest = [
        _sculpt_queen(body_pitch=4.0, head_bow=18.0, cy=7.2, legs_down=True, folded=True, ground=True),
        _sculpt_queen(body_pitch=8.0, head_bow=24.0, cy=7.0, legs_down=True, folded=True, ground=True),
    ]

    return vox.ModelDef(
        "moth_queen",
        4,
        [
            ("fly", fly),
            ("land", land),
            ("eat_light", eat_light),
            ("turn", turn),
            ("wounded", wounded),
            ("rest", rest),
        ],
    )
