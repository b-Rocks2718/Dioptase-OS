"""Shared skeleton, flowing hooded coat, and posing helpers for the eight figures.

All eight figures share one articulated humanoid skeleton and one smooth-unioned
long coat with a deep overhanging hood, wide bell sleeves, and luminous hands.
Each figure customizes proportions (height, shoulder breadth, stoop, hood size),
colour palette, edge-glow treatment, and optional held props while reusing
common pose generators for breathing, walking, sitting, and lifting a lamp.
"""
import math
import numpy as np
import vox


class FigureStyle:
    """Visual and proportional parameters that differentiate one of the eight."""

    def __init__(
        self,
        coat_main,
        coat_dark,
        coat_trim,
        sash_col,
        boot_col,
        face_col,
        hand_col,
        face_glow=vox.GLOW_OWN,
        hand_glow=vox.GLOW_OWN,
        rim_col=None,
        rim_glow=vox.GLOW_NONE,
        dark_hood_interior=False,
        scale_h=1.0,
        scale_w=1.0,
        hem_flare=1.0,
        hood_scale=1.0,
        hood_peak=2.6,
        stoop=0.0,
        head_tilt=0.0,
        coat_hem_y=3.2,
    ):
        self.coat_main = coat_main
        self.coat_dark = coat_dark
        self.coat_trim = coat_trim
        self.sash_col = sash_col
        self.boot_col = boot_col
        self.face_col = face_col
        self.hand_col = hand_col
        self.face_glow = face_glow
        self.hand_glow = hand_glow
        self.rim_col = rim_col
        self.rim_glow = rim_glow
        self.dark_hood_interior = dark_hood_interior
        self.scale_h = scale_h
        self.scale_w = scale_w
        self.hem_flare = hem_flare
        self.hood_scale = hood_scale
        self.hood_peak = hood_peak
        self.stoop = stoop
        self.head_tilt = head_tilt
        self.coat_hem_y = coat_hem_y


def make_skeleton(style):
    """Build the shared humanoid joint hierarchy scaled to style proportions."""
    sh = style.scale_h
    sw = style.scale_w
    # Pelvis sits at ~12.2 voxels (0.76 m) on a 27-voxel (1.7 m) figure.
    return vox.Skeleton([
        ("pelvis", None, (0.0, 12.2 * sh, 0.0)),
        ("spine", "pelvis", (0.0, 4.4 * sh, 0.0)),
        ("chest", "spine", (0.0, 4.2 * sh, 0.0)),
        ("neck", "chest", (0.0, 1.8 * sh, 0.2)),
        ("head", "neck", (0.0, 2.2 * sh, 0.3)),

        ("sh_l", "chest", (3.3 * sw, 0.4 * sh, 0.0)),
        ("el_l", "sh_l", (0.8 * sw, -4.6 * sh, 0.0)),
        ("ha_l", "el_l", (0.2 * sw, -4.5 * sh, 0.6)),

        ("sh_r", "chest", (-3.3 * sw, 0.4 * sh, 0.0)),
        ("el_r", "sh_r", (-0.8 * sw, -4.6 * sh, 0.0)),
        ("ha_r", "el_r", (-0.2 * sw, -4.5 * sh, 0.6)),

        ("hip_l", "pelvis", (1.8 * sw, -0.8 * sh, 0.0)),
        ("kn_l", "hip_l", (0.0, -5.2 * sh, 0.2)),
        ("ft_l", "kn_l", (0.0, -5.4 * sh, 0.0)),

        ("hip_r", "pelvis", (-1.8 * sw, -0.8 * sh, 0.0)),
        ("kn_r", "hip_r", (0.0, -5.2 * sh, 0.2)),
        ("ft_r", "kn_r", (0.0, -5.4 * sh, 0.0)),
    ])


def _apply_base_posture(angles, style):
    """Layer a figure's habitual stoop and head tilt onto a pose angle dict."""
    out = dict(angles)
    if style.stoop != 0.0:
        sp = out.get("spine", (0.0, 0.0, 0.0))
        out["spine"] = (sp[0] + style.stoop, sp[1], sp[2])
    if style.head_tilt != 0.0:
        hd = out.get("head", (0.0, 0.0, 0.0))
        out["head"] = (hd[0] + style.head_tilt, hd[1], hd[2])
    return out


def sculpt_figure(
    style,
    angles,
    canvas_size=(28, 30, 36),
    prop_fn=None,
    coat_mode="stand",
    ground_align=True,
    hood_off=False,
):
    """Sculpt one complete posed figure into a Canvas using smooth SDF unions.

    coat_mode adjusts the lower coat skirt silhouette for standing/walking
    ('stand'), kneeling ('kneel'), or sitting ('sit') so cloth always drapes
    plausibly over the legs without hollow gaps.
    """
    w, d, h = canvas_size
    c = vox.Canvas(w, d, h)
    skel = make_skeleton(style)
    p = skel.pose(_apply_base_posture(angles, style))
    sh, sw = style.scale_h, style.scale_w
    hs = style.hood_scale

    # --- 1. Boots and legs (peeking below the coat hem) ---
    for side in ("l", "r"):
        hip = p["hip_" + side]
        kn = p["kn_" + side]
        ft = p["ft_" + side]
        # Leg trousers / lower shin
        c.capsule(hip, kn, 1.55 * sw, 1.35 * sw, style.coat_dark)
        c.capsule(kn, ft, 1.30 * sw, 1.15 * sw, style.boot_col)
        # Elongated boot projecting forward (+z in foot frame)
        toe = ft + p.rot["ft_" + side] @ np.array([0.0, -0.35, 1.9], dtype=np.float32)
        heel = ft + p.rot["ft_" + side] @ np.array([0.0, -0.35, -0.5], dtype=np.float32)
        c.capsule(heel, toe, 1.25 * sw, 1.05 * sw, style.boot_col)

    # --- 2. Flowing hooded coat (smooth SDF union) ---
    coat = c.sdf()
    pel = p["pelvis"]
    spn = p["spine"]
    chs = p["chest"]
    nck = p["neck"]
    hd = p["head"]
    sh_l, el_l, ha_l = p["sh_l"], p["el_l"], p["ha_l"]
    sh_r, el_r, ha_r = p["sh_r"], p["el_r"], p["ha_r"]

    # Torso core and broad shoulder mantle.
    coat.capsule(pel, chs, 2.9 * sw, 2.7 * sw, k=0.0)
    coat.capsule(sh_l, sh_r, 2.15 * sw, 2.15 * sw, k=1.3)
    coat.capsule(chs, nck, 2.5 * sw, 2.1 * sw, k=1.0)
    # Draped capelet over upper back & shoulders.
    back_drape = chs + p.rot["chest"] @ np.array([0.0, -2.0 * sh, -1.7 * sw], dtype=np.float32)
    coat.ellipsoid(back_drape, (3.6 * sw, 3.0 * sh, 2.2 * sw), rot=p.rot["chest"], k=1.2)

    # Coat skirt driven by posture & stride.
    fl = style.hem_flare
    if coat_mode == "sit":
        # Skirt drapes over thighs toward knees and down between legs.
        kn_mid = 0.5 * (p["kn_l"] + p["kn_r"])
        seat_low = pel + np.array([0.0, -3.4 * sh, -0.6], dtype=np.float32)
        coat.capsule(pel, seat_low, 3.4 * sw * fl, 3.9 * sw * fl, k=1.2)
        coat.capsule(pel + np.array([0.0, -0.6, 0.5]), kn_mid + np.array([0.0, 0.2, 0.3]),
                     3.0 * sw * fl, 2.8 * sw * fl, k=1.2)
        # Hanging front apron between knees down to shins.
        ft_mid = 0.5 * (p["ft_l"] + p["ft_r"])
        apron_bot = 0.55 * kn_mid + 0.45 * ft_mid
        coat.capsule(kn_mid, apron_bot, 2.6 * sw * fl, 2.4 * sw * fl, k=1.0)
    elif coat_mode == "kneel":
        # Skirt sweeps backward onto the ground behind the kneeling figure.
        kn_mid = 0.5 * (p["kn_l"] + p["kn_r"])
        trail = pel + np.array([0.0, -4.5 * sh, -3.4], dtype=np.float32)
        trail[1] = max(1.4, float(trail[1]))
        coat.cone(trail, pel + np.array([0.0, 1.0, 0.0]), 4.3 * sw * fl, 3.0 * sw, k=1.2)
        coat.capsule(pel, kn_mid + np.array([0.0, -0.5, 0.4]), 3.0 * sw, 2.7 * sw, k=1.1)
    else:
        # Standing / walking: flared skirt that splits and tracks leg swing.
        ft_l, ft_r = p["ft_l"], p["ft_r"]
        kn_l, kn_r = p["kn_l"], p["kn_r"]
        hem_y = max(style.coat_hem_y * sh, min(float(ft_l[1]), float(ft_r[1])) + 2.4 * sh)
        hem_mid_z = 0.5 * (float(kn_l[2]) + float(kn_r[2])) - 0.3
        hem_base = np.array([float(pel[0]), hem_y, hem_mid_z], dtype=np.float32)
        coat.cone(hem_base, pel + np.array([0.0, 1.4 * sh, 0.0]), 4.4 * sw * fl, 3.0 * sw, k=1.3)
        # Dynamic cloth folds tracking each thigh/knee during a stride.
        for kn in (kn_l, kn_r):
            fold_end = np.array([float(kn[0]) * 0.85, hem_y + 0.6, float(kn[2]) * 0.92], dtype=np.float32)
            coat.capsule(pel + np.array([float(kn[0]) * 0.35, -0.5, 0.0]), fold_end,
                         2.1 * sw, 2.25 * sw * fl, k=1.1)

    # Wide bell sleeves wrapping upper arms and forearms (stop just shy of hands).
    for sh_j, el_j, ha_j in ((sh_l, el_l, ha_l), (sh_r, el_r, ha_r)):
        wrist = el_j + 0.82 * (ha_j - el_j)
        coat.capsule(sh_j, el_j, 1.75 * sw, 1.65 * sw, k=1.1)
        coat.capsule(el_j, wrist, 1.60 * sw, 1.75 * sw, k=0.7)

    # Large dramatic cowl / hood with back peak and overhanging brow.
    if not hood_off:
        hd_r = p.rot["head"]
        hood_ctr = hd + hd_r @ np.array([0.0, 0.4 * hs, -0.1 * hs], dtype=np.float32)
        coat.ellipsoid(hood_ctr, (3.25 * hs, 3.55 * hs, 3.65 * hs), rot=hd_r, k=1.1)
        # Pointed hood tail curving backward for unmistakable profile silhouette.
        peak_a = hd + hd_r @ np.array([0.0, 1.2 * hs, -1.6 * hs], dtype=np.float32)
        peak_b = hd + hd_r @ np.array([0.0, 0.1 * hs, -(1.6 + style.hood_peak) * hs], dtype=np.float32)
        coat.capsule(peak_a, peak_b, 2.2 * hs, 0.85 * hs, k=0.9)
        # Projecting brow brim over the face opening.
        brow = hd + hd_r @ np.array([0.0, 1.8 * hs, 2.1 * hs], dtype=np.float32)
        coat.ellipsoid(brow, (2.7 * hs, 1.45 * hs, 1.85 * hs), rot=hd_r, k=0.7)
        # Carve out the front face opening inside the hood.
        face_cav = hd + hd_r @ np.array([0.0, -0.25 * hs, 2.35 * hs], dtype=np.float32)
        coat.ellipsoid(face_cav, (2.05 * hs, 2.35 * hs, 2.35 * hs), rot=hd_r, k=0.3, op="sub")
    else:
        # Hood resting down on the shoulders, revealing the glowing light head.
        back_hood = nck + p.rot["chest"] @ np.array([0.0, -0.4, -2.5], dtype=np.float32)
        coat.ellipsoid(back_hood, (2.8 * hs, 2.1 * hs, 2.2 * hs), rot=p.rot["chest"], k=0.9)

    coat_mask = c.fill_sdf(coat, style.coat_main)

    # --- 3. Coat shading bands, broad vertical folds, sash, trim ---
    y_pel = float(pel[1])
    c.paint_gradient_y(0.0, y_pel + 4.0 * sh, style.coat_dark, style.coat_main, mask=coat_mask)
    # Two to three broad vertical cloth folds one step darker along the coat sides & skirt.
    if not style.dark_hood_interior:
        rel_x = c.gx - float(pel[0])
        rel_z = c.gz - float(pel[2])
        ang = np.arctan2(rel_z, rel_x)
        # Three broad drapery troughs on the flanks and back/front skirt below chest level.
        fold_wave = np.cos(3.0 * ang + 0.55)
        skirt_zone = coat_mask & (c.gy < chs[1] - 0.5) & (c.gy > 1.8)
        fold_mask = skirt_zone & (fold_wave < -0.22)
        c.paint_mask(fold_mask, style.coat_dark)
        # Subtle under-mantle shadow tuck beneath the shoulder capelet on the flanks.
        under_cape = coat_mask & (c.gy >= y_pel + 2.5 * sh) & (c.gy < chs[1] - 1.2) & (np.abs(rel_x) > 1.6 * sw)
        c.paint_mask(under_cape, style.coat_dark)
    # Waist sash / belt band around the spine-pelvis waist.
    c.paint_height(y_pel + 1.0 * sh, y_pel + 3.0 * sh, style.sash_col, mask=coat_mask)
    # Hem trim along the bottom edge of the coat.
    coat_ys = np.where(coat_mask)[1]
    if len(coat_ys) > 0:
        min_cy = float(coat_ys.min())
        c.paint_height(min_cy, min_cy + 1.8, style.coat_trim, mask=coat_mask)
    # Cuff trim near wrists.
    for el_j, ha_j in ((el_l, ha_l), (el_r, ha_r)):
        wrist = el_j + 0.80 * (ha_j - el_j)
        c.paint_near_point(wrist, 1.85 * sw, style.coat_trim, mask=coat_mask)
    # Shoulder mantle trim ridge (skip on dark rim-lit figure so no bright collar forms).
    if not style.dark_hood_interior:
        c.paint_near_line(sh_l, sh_r, 1.6 * sw, style.coat_trim, mask=coat_mask & (c.gy > chs[1] - 0.8))

    # --- 4. Glowing face inside the hood (or pitch dark void for the eighth) ---
    hd_r = p.rot["head"]
    if hood_off:
        c.ellipsoid(hd + hd_r @ np.array([0.0, 0.2, 0.1], dtype=np.float32),
                    (2.1 * hs, 2.4 * hs, 2.1 * hs), style.face_col, glow=style.face_glow, rot=hd_r)
    elif style.dark_hood_interior:
        # Deep dark void inside the hood: nothing glows under the cowl.
        inner = hd + hd_r @ np.array([0.0, -0.2 * hs, 0.5 * hs], dtype=np.float32)
        c.ellipsoid(inner, (1.85 * hs, 2.15 * hs, 1.65 * hs), style.face_col, glow=vox.GLOW_NONE, rot=hd_r)
    else:
        # Bright face of light nestled under the overhanging hood brow.
        face_pt = hd + hd_r @ np.array([0.0, -0.25 * hs, 1.25 * hs], dtype=np.float32)
        c.ellipsoid(face_pt, (1.75 * hs, 2.05 * hs, 1.55 * hs), style.face_col, glow=style.face_glow, rot=hd_r)

    # --- 5. Exaggerated expressive hands ---
    hand_masks = {}
    for side, el_j, ha_j in (("l", el_l, ha_l), ("r", el_r, ha_r)):
        arm_dir = ha_j - el_j
        nrm = float(np.linalg.norm(arm_dir))
        u = arm_dir / max(1e-4, nrm)
        palm = ha_j + u * 0.4
        tip = ha_j + u * 1.65
        hand_masks[side] = c.capsule(palm, tip, 1.15 * sw, 0.85 * sw, style.hand_col, glow=style.hand_glow)

    # --- 6. Optional rim light (razor-thin silver edge: hood rim, one shoulder, one hand) ---
    if style.rim_col is not None:
        f = c.filled
        # Strict 1-voxel outer skin checks along -x (one side) and +y (top).
        right_open = np.zeros_like(f)
        right_open[1:, :, :] = ~f[:-1, :, :]
        right_open[0, :, :] = True
        top_open = np.zeros_like(f)
        top_open[:, :-1, :] = ~f[:, 1:, :]
        top_open[:, -1, :] = True
        front_open = np.zeros_like(f)
        front_open[:, :, :-1] = ~f[:, :, 1:]
        front_open[:, :, -1] = True

        # 1) Thin 1-voxel hairline along the outer front rim of the hood cowl only.
        lx, ly, lz = vox._local_coords(c.gx, c.gy, c.gz, hd, hd_r)
        r2_hd = lx * lx + (ly - 0.1 * hs) ** 2
        hood_rim = (
            coat_mask
            & front_open
            & (lz > 1.45 * hs) & (lz < 3.0 * hs)
            & (r2_hd > (1.85 * hs) ** 2) & (r2_hd < (3.35 * hs) ** 2)
            & (right_open | top_open)
        )
        c.paint_mask(hood_rim, style.rim_col, glow=style.rim_glow)

        # 2) Thin 1-voxel silver line catching only the right (-x) shoulder outer crest.
        sh_r_dist = (
            (c.gx - sh_r[0]) ** 2 + (c.gy - sh_r[1]) ** 2 + (c.gz - sh_r[2]) ** 2
        )
        one_shoulder = (
            coat_mask & top_open & right_open
            & (sh_r_dist < (2.8 * sw) ** 2) & (c.gx < -1.8 * sw) & (c.gy < nck[1] - 0.5)
        )
        c.paint_mask(one_shoulder, style.rim_col, glow=style.rim_glow)

        # 3) Thin 1-voxel silver catch-line on the outer edge of the right hand only.
        one_hand = hand_masks["r"] & right_open & front_open
        c.paint_mask(one_hand, style.rim_col, glow=style.rim_glow)

    # --- 7. Optional held prop drawn in pose space ---
    if prop_fn is not None:
        prop_fn(c, p)

    # Keep interior solid so column run-length lists stay short and fast.
    c.fill_interior()
    if ground_align:
        c.ground()
    return c


# ---------------------------------------------------------------------------
# Reusable pose templates for the eight figures
# ---------------------------------------------------------------------------

def poses_stand(n=3, arm_relax=12.0, sway=3.0):
    """Subtle breathing cycle while standing."""
    k0 = {
        "spine": (2.0, 0.0, 0.0),
        "head": (0.0, 0.0, 0.0),
        "sh_l": (4.0, 0.0, arm_relax),
        "el_l": (-18.0, 0.0, -4.0),
        "sh_r": (4.0, 0.0, -arm_relax),
        "el_r": (-18.0, 0.0, 4.0),
    }
    k1 = {
        "root": (0.0, 0.45, 0.0),
        "spine": (-2.0, 0.0, 0.0),
        "head": (-3.0, 0.0, 0.0),
        "sh_l": (2.0, 0.0, arm_relax + sway),
        "el_l": (-22.0, 0.0, -4.0),
        "sh_r": (2.0, 0.0, -(arm_relax + sway)),
        "el_r": (-22.0, 0.0, 4.0),
    }
    return vox.pose_cycle([k0, k1], n, closed=True, ease=True)


def poses_walk(n=6, stride=34.0, arm_swing=30.0, lean=7.0, bob=0.8):
    """Six-frame walking cycle with counter-swinging arms and vertical bob."""
    # Positive pitch rotates downward limb (-y) backward (-z); negative pitches forward (+z).
    k_a = {
        "root": (0.0, 0.0, 0.0),
        "spine": (lean, 5.0, 0.0),
        "head": (-lean * 0.5, -4.0, 0.0),
        "hip_l": (-stride, 0.0, 0.0),
        "kn_l": (12.0, 0.0, 0.0),
        "hip_r": (stride, 0.0, 0.0),
        "kn_r": (22.0, 0.0, 0.0),
        "sh_l": (arm_swing, 0.0, 12.0),
        "el_l": (-18.0, 0.0, 0.0),
        "sh_r": (-arm_swing, 0.0, -12.0),
        "el_r": (-34.0, 0.0, 0.0),
    }
    k_b = {
        "root": (0.0, bob, 0.0),
        "spine": (lean - 2.0, 0.0, 0.0),
        "head": (-lean * 0.4, 0.0, 0.0),
        "hip_l": (0.0, 0.0, 0.0),
        "kn_l": (4.0, 0.0, 0.0),
        "hip_r": (-16.0, 0.0, 0.0),
        "kn_r": (46.0, 0.0, 0.0),
        "sh_l": (0.0, 0.0, 14.0),
        "el_l": (-22.0, 0.0, 0.0),
        "sh_r": (0.0, 0.0, -14.0),
        "el_r": (-22.0, 0.0, 0.0),
    }
    k_c = {
        "root": (0.0, 0.0, 0.0),
        "spine": (lean, -5.0, 0.0),
        "head": (-lean * 0.5, 4.0, 0.0),
        "hip_l": (stride, 0.0, 0.0),
        "kn_l": (22.0, 0.0, 0.0),
        "hip_r": (-stride, 0.0, 0.0),
        "kn_r": (12.0, 0.0, 0.0),
        "sh_l": (-arm_swing, 0.0, 12.0),
        "el_l": (-34.0, 0.0, 0.0),
        "sh_r": (arm_swing, 0.0, -12.0),
        "el_r": (-18.0, 0.0, 0.0),
    }
    k_d = {
        "root": (0.0, bob, 0.0),
        "spine": (lean - 2.0, 0.0, 0.0),
        "head": (-lean * 0.4, 0.0, 0.0),
        "hip_l": (-16.0, 0.0, 0.0),
        "kn_l": (46.0, 0.0, 0.0),
        "hip_r": (0.0, 0.0, 0.0),
        "kn_r": (4.0, 0.0, 0.0),
        "sh_l": (0.0, 0.0, 14.0),
        "el_l": (-22.0, 0.0, 0.0),
        "sh_r": (0.0, 0.0, -14.0),
        "el_r": (-22.0, 0.0, 0.0),
    }
    return vox.pose_cycle([k_a, k_b, k_c, k_d], n, closed=True, ease=False)


def poses_sit(n=2, head_bow=18.0):
    """Seated resting cycle with gentle breathing."""
    k0 = {
        "root": (0.0, -6.2, 0.0),
        "spine": (10.0, 0.0, 0.0),
        "head": (head_bow, 0.0, 0.0),
        "hip_l": (-82.0, 10.0, 0.0),
        "kn_l": (84.0, 0.0, 0.0),
        "hip_r": (-82.0, -10.0, 0.0),
        "kn_r": (84.0, 0.0, 0.0),
        "sh_l": (-22.0, 0.0, 10.0),
        "el_l": (-56.0, 0.0, -16.0),
        "sh_r": (-22.0, 0.0, -10.0),
        "el_r": (-56.0, 0.0, 16.0),
    }
    k1 = dict(k0)
    k1["spine"] = (14.0, 0.0, 0.0)
    k1["head"] = (head_bow + 5.0, 0.0, 0.0)
    return vox.pose_cycle([k0, k1], n, closed=True, ease=True)


def poses_sit_down(n=3, head_bow=18.0):
    """Transition from standing down into the seated resting posture."""
    stand = poses_stand(1)[0]
    mid = {
        "root": (0.0, -3.2, -0.8),
        "spine": (18.0, 0.0, 0.0),
        "head": (12.0, 0.0, 0.0),
        "hip_l": (-52.0, 6.0, 0.0),
        "kn_l": (58.0, 0.0, 0.0),
        "hip_r": (-52.0, -6.0, 0.0),
        "kn_r": (58.0, 0.0, 0.0),
        "sh_l": (-30.0, 0.0, 16.0),
        "el_l": (-36.0, 0.0, -10.0),
        "sh_r": (-30.0, 0.0, -16.0),
        "el_r": (-36.0, 0.0, 10.0),
    }
    sat = poses_sit(1, head_bow=head_bow)[0]
    return vox.pose_cycle([stand, mid, sat], n, closed=False, ease=True)


def poses_lift_lamp(n=3):
    """Raise the right hand high ahead to lift a burning lamp."""
    low = {
        "spine": (4.0, -6.0, 0.0),
        "head": (-8.0, 0.0, 0.0),
        "sh_r": (-55.0, 0.0, -10.0),
        "el_r": (-42.0, 0.0, 0.0),
        "sh_l": (6.0, 0.0, 14.0),
        "el_l": (-22.0, 0.0, 0.0),
    }
    high = {
        "root": (0.0, 0.4, 0.0),
        "spine": (-6.0, -8.0, 0.0),
        "head": (-22.0, 0.0, 0.0),
        "sh_r": (-132.0, 0.0, -14.0),
        "el_r": (-24.0, 0.0, 0.0),
        "sh_l": (-18.0, 0.0, 18.0),
        "el_l": (-34.0, 0.0, 0.0),
    }
    return vox.pose_cycle([low, high], n, closed=False, ease=True)


def draw_held_lamp(canvas, pose_state, hand="ha_r", glow_col=(1.0, 0.90, 0.56)):
    """Attach a small glowing brass-caged hand lamp hanging from the chosen hand."""
    hpos = pose_state[hand]
    iron = (0.24, 0.24, 0.28)
    brass = (0.74, 0.56, 0.22)
    # Bail handle held in the hand, lantern hanging down vertically in world space.
    top = hpos + np.array([0.0, -0.4, 0.6], dtype=np.float32)
    mid = top + np.array([0.0, -2.0, 0.0], dtype=np.float32)
    bot = top + np.array([0.0, -3.6, 0.0], dtype=np.float32)
    canvas.capsule(hpos + np.array([0.0, 0.2, 0.4]), top, 0.5, 0.5, iron)
    canvas.cone(top + np.array([0.0, -0.7, 0.0]), top + np.array([0.0, 0.3, 0.0]), 1.35, 0.5, brass)
    canvas.ellipsoid(mid, (1.15, 1.25, 1.15), glow_col, glow=vox.GLOW_OWN)
    canvas.cone(bot, bot + np.array([0.0, 0.7, 0.0]), 1.35, 1.15, brass)
