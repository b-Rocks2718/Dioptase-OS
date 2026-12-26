"""Small animals for worlds that are lit again (16 voxels per metre).

Original creatures built for clear 12 m silhouettes: cave moth, drifting cloud
of fireflies, moss frog, lantern fish, forked-tail white bird, shoe-sized
spiral-shelled giant snail, and a graceful leaf-eared cavern deer.
"""
import math
import numpy as np
import vox


def _moth():
    """Velvety pale-sage and gold cave moth with scalloped wings and antennae."""
    body_col = (0.64, 0.56, 0.42)
    wing_main = (0.78, 0.84, 0.72)
    wing_edge = (0.34, 0.46, 0.36)
    spot_col = (1.00, 0.90, 0.50)

    def sculpt(wing_deg, rest=False):
        c = vox.Canvas(20, 16, 16)
        cy = 2.0 if rest else 7.0
        # Fuzzy segmented moth thorax & abdomen along +z.
        c.capsule((0.0, cy, -3.5), (0.0, cy + 0.6, 2.8), 1.05, 1.35, body_col)
        c.ellipsoid((0.0, cy + 0.8, 3.2), (1.1, 1.0, 1.1), (0.42, 0.36, 0.28))
        # Feathery curving antennae projecting forward.
        for sgn in (-1.0, 1.0):
            c.capsule((sgn * 0.6, cy + 1.2, 3.6), (sgn * 2.2, cy + 2.8, 5.4), 0.55, 0.48, (0.86, 0.74, 0.42))
        # Forewings and smaller hindwings angled by wing_deg.
        rad = math.radians(wing_deg)
        cw, sw = math.cos(rad), math.sin(rad)
        for sgn in (-1.0, 1.0):
            r0 = np.array([sgn * 0.8, cy + 0.8, 2.0], dtype=np.float32)
            r1 = np.array([sgn * 0.8, cy + 0.4, -2.6], dtype=np.float32)
            tip_f = np.array([sgn * (0.8 + 7.2 * cw), cy + 0.8 + 7.2 * sw, 3.2], dtype=np.float32)
            tip_m = np.array([sgn * (0.8 + 6.4 * cw), cy + 0.6 + 6.4 * sw, -0.6], dtype=np.float32)
            tip_b = np.array([sgn * (0.8 + 4.4 * cw), cy + 0.2 + 4.4 * sw, -4.4], dtype=np.float32)
            m1 = c.sheet(r0, tip_f, r1, tip_m, thickness=0.68, color=wing_main)
            m2 = c.sheet(r1, tip_m, (sgn * 0.6, cy, -3.4), tip_b, thickness=0.62, color=wing_edge)
            # Glowing golden eyespots on the forewings.
            eye = 0.55 * tip_f + 0.45 * r0 + np.array([0.0, 0.0, -0.6], dtype=np.float32)
            c.paint_near_point(eye, 1.35, spot_col, glow=vox.GLOW_OWN, mask=m1 | m2)
        if rest:
            c.ground()
        return c

    fly = [sculpt(a) for a in (34.0, 8.0, -28.0, 6.0)]
    rest = [sculpt(62.0, rest=True)]
    return vox.ModelDef("moth", 16, [("fly", fly), ("rest", rest)], keep_ground=False)


def _fireflies():
    """Swirling cloud of tiny glowing amber and chartreuse fireflies."""
    # Nine fireflies orbiting gently on different radii and heights.
    specs = [
        (4.5, 6.5, 0.0, (1.00, 0.88, 0.36)),
        (6.2, 10.2, 1.1, (0.78, 1.00, 0.48)),
        (3.4, 13.0, 2.2, (1.00, 0.92, 0.52)),
        (7.0, 8.0, 3.3, (1.00, 0.82, 0.28)),
        (5.2, 15.2, 4.4, (0.74, 1.00, 0.54)),
        (2.6, 5.0, 5.1, (1.00, 0.90, 0.42)),
        (6.8, 12.2, 0.7, (1.00, 0.86, 0.34)),
        (4.0, 9.4, 2.9, (0.82, 1.00, 0.50)),
        (5.6, 4.2, 3.9, (1.00, 0.94, 0.56)),
    ]
    poses = []
    for f in range(4):
        ph = f * math.tau / 4.0
        c = vox.Canvas(20, 20, 20)
        for rad, y0, off, col in specs:
            x = math.cos(ph + off) * rad
            z = math.sin(ph + off) * rad
            y = y0 + 1.4 * math.sin(ph * 2.0 + off)
            c.ellipsoid((x, y, z), (0.82, 0.82, 0.82), col, glow=vox.GLOW_OWN)
        poses.append(c)
    return vox.ModelDef("fireflies", 16, [("drift", poses)], keep_ground=False)


def _frog():
    """Plump moss-green cave frog with bright amber eyes (sit and mid-hop)."""
    body_col = (0.18, 0.48, 0.26)
    belly_col = (0.64, 0.72, 0.46)
    spot_col = (0.10, 0.28, 0.16)
    eye_col = (1.00, 0.80, 0.24)

    def make_sit(puff):
        c = vox.Canvas(12, 16, 12)
        s = c.sdf()
        s.ellipsoid((0.0, 2.6 + puff * 0.3, -0.4), (3.1, 2.3 + puff * 0.25, 3.6))
        s.ellipsoid((0.0, 3.4, 2.2), (2.4, 1.6, 2.0), k=0.8)
        m = c.fill_sdf(s, body_col)
        c.paint_height(0.0, 1.8, belly_col, mask=m)
        c.paint_near_point((0.0, 4.4, -1.2), 1.8, spot_col, mask=m)
        # Tucked muscular hind legs & braced forelegs.
        for sgn in (-1.0, 1.0):
            c.capsule((sgn * 2.6, 1.8, -2.0), (sgn * 3.8, 2.8, -0.8), 1.25, 1.0, spot_col)
            c.capsule((sgn * 3.8, 2.8, -0.8), (sgn * 3.0, 0.8, -3.2), 0.95, 0.85, body_col)
            c.capsule((sgn * 2.1, 2.4, 2.0), (sgn * 2.5, 0.7, 3.4), 0.85, 0.75, body_col)
            c.ellipsoid((sgn * 1.4, 4.7, 2.4), (0.95, 0.95, 0.95), eye_col, glow=vox.GLOW_OWN)
        c.fill_interior(body_col)
        c.ground()
        return c

    def make_hop(lift):
        c = vox.Canvas(12, 16, 12)
        rot = vox.rot_matrix(pitch=-26.0 if lift == 0 else 10.0)
        by = 4.6 + lift * 2.2
        c.ellipsoid((0.0, by, 0.5), (2.6, 1.9, 4.0), body_col, rot=rot)
        for sgn in (-1.0, 1.0):
            # Outstretched kicking hind legs behind (-z) and reaching forelegs ahead (+z).
            c.capsule((sgn * 1.8, by - 0.6, -2.4), (sgn * 2.6, by - 2.6, -6.4), 1.05, 0.75, body_col)
            c.capsule((sgn * 1.8, by + 0.2, 2.8), (sgn * 2.4, by - 0.8, 5.2), 0.78, 0.68, body_col)
            c.ellipsoid((sgn * 1.3, by + 1.6, 3.2), (0.90, 0.90, 0.90), eye_col, glow=vox.GLOW_OWN)
        return c

    return vox.ModelDef("frog", 16, [("sit", [make_sit(0.0), make_sit(1.0)]),
                                     ("hop", [make_hop(0), make_hop(1)])])


def _fish():
    """Sleek azure-and-silver lantern fish with tall dorsal sail and undulating tail."""
    body_top = (0.16, 0.42, 0.72)
    body_bot = (0.76, 0.86, 0.92)
    fin_col = (0.44, 0.76, 0.88)
    eye_col = (1.00, 0.92, 0.54)
    poses = []
    for i in range(4):
        sw = math.sin(i * math.tau / 4.0)
        c = vox.Canvas(12, 18, 12)
        cy = 5.5
        s = c.sdf()
        s.ellipsoid((sw * 0.4, cy, 2.2), (1.8, 2.3, 4.4))
        s.capsule((sw * 0.4, cy, -1.6), (-sw * 1.8, cy, -5.4), 1.5, 0.75, k=0.9)
        m = c.fill_sdf(s, body_top)
        c.paint_height(0.0, cy - 0.2, body_bot, mask=m)
        # Tall dorsal fin + forked sweeping tail fin.
        c.sheet((sw * 0.2, cy + 2.0, 2.6), (sw * 0.0, cy + 4.8, -1.2),
                (-sw * 0.8, cy + 1.2, -3.4), (-sw * 0.6, cy + 3.2, -4.4), thickness=0.58, color=fin_col)
        tx = -sw * 2.6
        c.capsule((-sw * 1.6, cy, -5.2), (tx, cy + 2.6, -7.8), 0.85, 0.55, fin_col)
        c.capsule((-sw * 1.6, cy, -5.2), (tx, cy - 2.4, -7.8), 0.85, 0.55, fin_col)
        # Glowing lantern spots on cheeks.
        for sgn in (-1.0, 1.0):
            c.ellipsoid((sw * 0.4 + sgn * 1.4, cy + 0.4, 4.4), (0.72, 0.72, 0.72), eye_col, glow=vox.GLOW_OWN)
        c.fill_interior(body_top)
        poses.append(c)
    return vox.ModelDef("fish", 16, [("swim", poses)], keep_ground=False)


def _white_bird():
    """Pure selenite-white swift with arched wings and long forked tail streamers."""
    white = (0.94, 0.95, 0.98)
    wing_tip = (0.64, 0.68, 0.76)
    beak = (0.90, 0.70, 0.30)

    def make_fly(wing_deg):
        c = vox.Canvas(24, 20, 18)
        cy = 8.5
        c.ellipsoid((0.0, cy, 0.8), (1.7, 1.5, 4.2), white)
        c.ellipsoid((0.0, cy + 1.0, 4.4), (1.35, 1.3, 1.5), white)
        c.cone((0.0, cy + 0.9, 5.5), (0.0, cy + 0.7, 7.6), 0.75, 0.35, beak)
        # Long forked swallow-like tail streamers.
        for sgn in (-1.0, 1.0):
            c.capsule((sgn * 0.5, cy, -2.6), (sgn * 2.2, cy - 0.6, -8.4), 0.75, 0.48, white)
        rad = math.radians(wing_deg)
        cw, sw = math.cos(rad), math.sin(rad)
        for sgn in (-1.0, 1.0):
            sh = np.array([sgn * 1.2, cy + 0.4, 1.8], dtype=np.float32)
            el = np.array([sgn * (1.2 + 5.2 * cw), cy + 0.6 + 5.2 * sw, 0.8], dtype=np.float32)
            tip = np.array([sgn * (1.2 + 10.2 * cw), cy + 0.2 + 8.8 * sw, -2.2], dtype=np.float32)
            back = np.array([sgn * 1.0, cy + 0.2, -1.8], dtype=np.float32)
            m1 = c.sheet(sh, el, back, el + np.array([0.0, -0.2, -2.6]), thickness=0.68, color=white)
            m2 = c.capsule(el, tip, 1.05, 0.62, wing_tip)
            c.paint_near_point(tip, 2.2, wing_tip, mask=m1 | m2)
        return c

    def make_perch(head_turn):
        c = vox.Canvas(24, 20, 18)
        rot = vox.rot_matrix(pitch=-28.0)
        c.ellipsoid((0.0, 4.8, 0.0), (1.9, 2.1, 3.8), white, rot=rot)
        hr = vox.rot_matrix(yaw=head_turn)
        c.ellipsoid((0.0, 7.6, 2.4), (1.4, 1.4, 1.5), white)
        b_tip = np.array([0.0, 7.4, 2.4], dtype=np.float32) + hr @ np.array([0.0, -0.2, 3.2])
        c.cone((0.0, 7.4, 3.2), b_tip, 0.72, 0.32, beak)
        # Folded wings & hanging forked tail.
        for sgn in (-1.0, 1.0):
            c.capsule((sgn * 1.5, 5.4, 0.2), (sgn * 1.4, 3.0, -3.4), 1.0, 0.68, wing_tip)
            c.capsule((sgn * 0.5, 3.0, -2.6), (sgn * 1.5, 0.8, -6.8), 0.72, 0.45, white)
            c.capsule((sgn * 0.9, 3.2, 0.6), (sgn * 0.9, 0.6, 1.2), 0.55, 0.55, beak)
        c.ground()
        return c

    fly = [make_fly(a) for a in (38.0, 8.0, -30.0, 12.0)]
    perch = [make_perch(0.0), make_perch(26.0)]
    return vox.ModelDef("white_bird", 16, [("fly", fly), ("perch", perch)], keep_ground=False)


def _giant_snail():
    """Shoe-sized cave snail with tall spiral amber-opal shell and waving eye-stalks."""
    foot_col = (0.74, 0.68, 0.58)
    shell_main = (0.64, 0.46, 0.30)
    shell_band = (0.86, 0.76, 0.62)
    shell_dark = (0.38, 0.26, 0.16)
    eye_col = (1.00, 0.92, 0.62)

    def sculpt(phase, hidden=False):
        c = vox.Canvas(12, 16, 12)
        # Coiled spiral shell perched on back.
        sh_ctr = (0.0, 4.4 if not hidden else 3.6, -1.6 if not hidden else 0.0)
        m = c.ellipsoid(sh_ctr, (3.4, 3.8, 4.2), shell_main)
        c.ellipsoid((sh_ctr[0] + 2.4, sh_ctr[1] + 0.4, sh_ctr[2] - 0.6), (1.8, 2.2, 2.2), shell_band)
        c.ellipsoid((sh_ctr[0] - 2.4, sh_ctr[1] + 0.4, sh_ctr[2] - 0.6), (1.8, 2.2, 2.2), shell_band)
        c.paint_near_point((sh_ctr[0], sh_ctr[1] + 3.2, sh_ctr[2]), 2.2, shell_dark, mask=m)
        if not hidden:
            stretch = 0.8 * math.sin(phase)
            c.capsule((0.0, 1.2, -5.2), (0.0, 1.4, 4.8 + stretch), 2.1, 1.7, foot_col)
            # Head & two long curving eye-stalks reaching forward-up.
            sw = 0.6 * math.cos(phase)
            for sgn in (-1.0, 1.0):
                tip = (sgn * 1.8 + sw * 0.4, 5.2 + 0.4 * math.sin(phase + sgn), 6.2 + stretch)
                c.capsule((sgn * 0.8, 2.0, 4.2 + stretch), tip, 0.68, 0.52, foot_col)
                c.ellipsoid(tip, (0.68, 0.68, 0.68), eye_col, glow=vox.GLOW_OWN)
        c.fill_interior(shell_main)
        c.ground()
        return c

    crawl = [sculpt(i * math.tau / 3.0, False) for i in range(3)]
    hide = [sculpt(0.0, True)]
    return vox.ModelDef("giant_snail", 16, [("crawl", crawl), ("hide", hide)])


def _leaf_deer():
    """Graceful original cavern deer with huge sweeping emerald leaf-shaped ears (16 vpm)."""
    coat = (0.56, 0.44, 0.32)
    coat_dark = (0.36, 0.28, 0.20)
    belly = (0.82, 0.78, 0.68)
    leaf_main = (0.20, 0.58, 0.32)
    leaf_vein = (0.52, 0.90, 0.54)
    hoof = (0.20, 0.18, 0.18)

    skel = vox.Skeleton([
        ("body", None, (0.0, 11.2, 0.0)),
        ("neck", "body", (0.0, 1.6, 5.2)),
        ("head", "neck", (0.0, 5.4, 1.8)),
        ("fl", "body", (2.1, -1.0, 4.2)),
        ("fl_k", "fl", (0.0, -4.8, 0.0)),
        ("fl_f", "fl_k", (0.0, -5.0, 0.0)),
        ("fr", "body", (-2.1, -1.0, 4.2)),
        ("fr_k", "fr", (0.0, -4.8, 0.0)),
        ("fr_f", "fr_k", (0.0, -5.0, 0.0)),
        ("bl", "body", (2.1, -1.0, -4.4)),
        ("bl_k", "bl", (0.0, -4.8, -0.6)),
        ("bl_f", "bl_k", (0.0, -5.0, 0.4)),
        ("br", "body", (-2.1, -1.0, -4.4)),
        ("br_k", "br", (0.0, -4.8, -0.6)),
        ("br_f", "br_k", (0.0, -5.0, 0.4)),
    ])

    def sculpt(angles):
        c = vox.Canvas(22, 32, 28)
        p = skel.pose(angles)
        s = c.sdf()
        # Slender curved torso + chest + neck.
        s.capsule(p["body"] + np.array([0.0, 0.0, -4.8]), p["body"] + np.array([0.0, 0.2, 4.8]), 2.6, 2.8, k=0.0)
        s.capsule(p["neck"], p["head"], 1.75, 1.35, k=1.0)
        # Elongated delicate snout + head.
        hr = p.rot["head"]
        hd = p["head"]
        s.ellipsoid(hd + hr @ np.array([0.0, 0.4, 0.8]), (1.6, 1.5, 2.4), rot=hr, k=0.7)
        s.capsule(hd + hr @ np.array([0.0, 0.0, 1.8]), hd + hr @ np.array([0.0, -0.4, 4.0]), 1.15, 0.72, k=0.5)
        # Short upturned cream tail at rear.
        s.capsule(p["body"] + np.array([0.0, 1.0, -5.6]), p["body"] + np.array([0.0, 2.6, -7.4]), 1.15, 0.65, k=0.7)
        m = c.fill_sdf(s, coat)
        c.paint_height(0.0, float(p["body"][1]) - 0.6, belly, mask=m)
        c.paint_near_point(p["body"] + np.array([0.0, 2.4, -7.2]), 1.6, belly, mask=m)
        # Four slender deer legs with dark hooves.
        for leg in ("fl", "fr", "bl", "br"):
            c.capsule(p[leg], p[leg + "_k"], 1.15, 0.85, coat_dark)
            c.capsule(p[leg + "_k"], p[leg + "_f"], 0.82, 0.72, coat)
            c.ellipsoid(p[leg + "_f"], (0.85, 0.75, 0.95), hoof)
        # Signature large emerald leaf-shaped ears sweeping out and back from the crown.
        for sgn in (-1.0, 1.0):
            eb = hd + hr @ np.array([sgn * 1.1, 1.4, -0.2], dtype=np.float32)
            em = hd + hr @ np.array([sgn * 4.4, 3.8, -1.2], dtype=np.float32)
            et = hd + hr @ np.array([sgn * 6.8, 5.4, -2.4], dtype=np.float32)
            # Broad leaf blade via angled ellipsoid + glowing pale central vein.
            erot = hr @ vox.rot_matrix(pitch=-18.0, yaw=sgn * 20.0, roll=-sgn * 34.0)
            lm = c.ellipsoid(em, (3.4, 1.75, 0.85), leaf_main, rot=erot)
            c.capsule(eb, et, 0.75, 0.55, leaf_vein, glow=vox.GLOW_OWN)
            c.paint_near_line(eb, et, 0.85, leaf_vein, glow=vox.GLOW_OWN, mask=lm)
        c.fill_interior(coat)
        c.ground()
        return c

    st0 = {"neck": (8.0, 0.0, 0.0), "head": (-8.0, 0.0, 0.0)}
    st1 = {"neck": (4.0, 10.0, 0.0), "head": (-10.0, 14.0, 0.0)}
    stand = [sculpt(st0), sculpt(st1)]

    # Six-frame graceful deer trot/walk.
    w_a = {"neck": (10.0, 0.0, 0.0), "head": (-8.0, 0.0, 0.0),
           "fl": (-28.0, 0.0, 0.0), "fl_k": (14.0, 0.0, 0.0),
           "fr": (24.0, 0.0, 0.0), "fr_k": (24.0, 0.0, 0.0),
           "bl": (24.0, 0.0, 0.0), "bl_k": (-12.0, 0.0, 0.0),
           "br": (-26.0, 0.0, 0.0), "br_k": (18.0, 0.0, 0.0)}
    w_b = {"body": (0.0, 0.0, 0.0), "root": (0.0, 0.6, 0.0), "neck": (6.0, 0.0, 0.0), "head": (-6.0, 0.0, 0.0),
           "fl": (0.0, 0.0, 0.0), "fr": (-16.0, 0.0, 0.0), "fr_k": (42.0, 0.0, 0.0),
           "bl": (-14.0, 0.0, 0.0), "bl_k": (34.0, 0.0, 0.0), "br": (0.0, 0.0, 0.0)}
    w_c = {"neck": (10.0, 0.0, 0.0), "head": (-8.0, 0.0, 0.0),
           "fl": (24.0, 0.0, 0.0), "fl_k": (24.0, 0.0, 0.0),
           "fr": (-28.0, 0.0, 0.0), "fr_k": (14.0, 0.0, 0.0),
           "bl": (-26.0, 0.0, 0.0), "bl_k": (18.0, 0.0, 0.0),
           "br": (24.0, 0.0, 0.0), "br_k": (-12.0, 0.0, 0.0)}
    w_d = {"root": (0.0, 0.6, 0.0), "neck": (6.0, 0.0, 0.0), "head": (-6.0, 0.0, 0.0),
           "fl": (-16.0, 0.0, 0.0), "fl_k": (42.0, 0.0, 0.0), "fr": (0.0, 0.0, 0.0),
           "bl": (0.0, 0.0, 0.0), "br": (-14.0, 0.0, 0.0), "br_k": (34.0, 0.0, 0.0)}
    walk = [sculpt(a) for a in vox.pose_cycle([w_a, w_b, w_c, w_d], 6, closed=True)]

    # Lowering long neck gently down to graze on cavern moss.
    gr0 = {"neck": (68.0, 0.0, 0.0), "head": (22.0, 0.0, 0.0), "fl": (-12.0, 0.0, 0.0), "fr": (10.0, 0.0, 0.0)}
    gr1 = {"neck": (76.0, 6.0, 0.0), "head": (26.0, -6.0, 0.0), "fl": (-12.0, 0.0, 0.0), "fr": (10.0, 0.0, 0.0)}
    graze = [sculpt(gr0), sculpt(gr1)]

    return vox.ModelDef("leaf_deer", 16, [("stand", stand), ("walk", walk), ("graze", graze)])


def build():
    """Return all seven small animal ModelDefs."""
    return [
        _moth(),
        _fireflies(),
        _frog(),
        _fish(),
        _white_bird(),
        _giant_snail(),
        _leaf_deer(),
    ]
