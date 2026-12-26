"""World creatures and mechanical beings for GEODE 2.

Includes:
- clerk (16 vpm, 1 m brass figure carrying a box: walk 6, stand, turn, hold_box)
- foreman & foreman_arm (4 vpm, colossal iron hand with central eye + arm segment)
- listener (4 vpm, 12 m blind ear-snail shell of the Hush: rest, listen, glide, turn, calm)
- drift_bird (16 vpm, long-tailed selenite glider)
- jellyfish (16 vpm, glowing Still Sea medusa)
- crab (16 vpm, chalk-and-coral shore crab)
- lantern_moth (16 vpm, warm glowing paper-lantern island moth)
- dust_bot (16 vpm, small brass dusting automaton of the machinist)
"""
import math
import numpy as np
import vox

BRASS_BRIGHT = (0.86, 0.68, 0.24)
BRASS_MID = (0.64, 0.48, 0.16)
BRASS_DARK = (0.38, 0.28, 0.10)
IRON_DARK = (0.18, 0.20, 0.24)
IRON_MID = (0.32, 0.34, 0.40)
IRON_LIGHT = (0.50, 0.54, 0.60)
AMBER_GLOW = (1.00, 0.78, 0.24)
WOOD_MID = (0.50, 0.32, 0.18)


# ---------------------------------------------------------------------------
# 1. Clerk (brass automaton of The Works, 1 m high, carries a box)
# ---------------------------------------------------------------------------

def _sculpt_clerk(stride=0.0, turn_yaw=0.0, box_out=0.0, bob=0.0):
    """Sculpt one pose of the 1 m (16-voxel) brass clockwork clerk."""
    c = vox.Canvas(14, 16, 18)
    yr = vox.rot_matrix(yaw=turn_yaw)
    by = 6.2 + bob

    def bw(x, y, z):
        return np.array([0.0, by, 0.0], dtype=np.float32) + yr @ np.array([x, y, z], dtype=np.float32)

    # Sturdy brass cylindrical body + dome cap + wind-up key on back.
    c.cylinder(bw(0.0, 0.0, 0.0), bw(0.0, 5.4, 0.0), 2.7, BRASS_MID)
    c.paint_height(by + 1.8, by + 3.0, IRON_DARK)
    # Rounded brass dome head with glowing amber visor eye-slit.
    c.ellipsoid(bw(0.0, 7.6, 0.0), (2.4, 2.3, 2.4), BRASS_BRIGHT)
    c.round_box(bw(0.0, 7.6, 2.0), (1.4, 0.65, 0.65), 0.15, AMBER_GLOW, glow=vox.GLOW_OWN, rot=yr)
    # Wind-up key loop sticking out of back (-z) for unmistakable clockwork outline.
    c.capsule(bw(0.0, 3.2, -2.5), bw(0.0, 3.2, -4.6), 0.55, 0.55, IRON_MID)
    c.torus(bw(0.0, 3.2, -5.2), 1.15, 0.48, BRASS_BRIGHT, rot=yr @ vox.rot_matrix(roll=90.0))

    # Articulated legs marching briskly along +z.
    for sgn, st in ((1.0, stride), (-1.0, -stride)):
        hip = bw(sgn * 1.4, 0.2, 0.0)
        foot = bw(sgn * 1.4, -5.2 + max(0.0, st) * 1.1, st * 2.6)
        c.capsule(hip, foot, 0.85, 0.80, IRON_DARK)
        c.round_box(foot + yr @ np.array([0.0, -0.4, 0.6]), (1.0, 0.75, 1.5), 0.25, BRASS_DARK, rot=yr)

    # Arms carrying a wooden-and-brass ledger box cleanly out in front (+z).
    box_z = 3.8 + box_out * 2.4
    box_y = 2.4 + box_out * 1.0
    for sgn in (-1.0, 1.0):
        sh = bw(sgn * 3.0, 4.4, 0.0)
        ha = bw(sgn * 2.6, box_y, box_z)
        c.capsule(sh, ha, 0.78, 0.72, IRON_MID)
    bm = c.round_box(bw(0.0, box_y + 0.5, box_z + 0.4), (2.3, 1.6, 1.8), 0.25, WOOD_MID, rot=yr)
    c.paint_height(by + box_y + 0.3, by + box_y + 1.0, BRASS_BRIGHT, mask=bm)

    c.fill_interior(BRASS_DARK)
    c.ground()
    return c


def _build_clerk():
    """Build the clerk ModelDef: walk (6), stand (2), turn (1), hold_box (2)."""
    walk = [
        _sculpt_clerk(stride=math.sin(i * math.tau / 6.0), bob=0.45 * abs(math.cos(i * math.tau / 6.0)))
        for i in range(6)
    ]
    stand = [_sculpt_clerk(bob=0.0), _sculpt_clerk(bob=0.4)]
    turn = [_sculpt_clerk(turn_yaw=32.0)]
    hold_box = [_sculpt_clerk(box_out=0.6), _sculpt_clerk(box_out=1.2)]
    return vox.ModelDef("clerk", 16, [("walk", walk), ("stand", stand), ("turn", turn), ("hold_box", hold_box)])


# ---------------------------------------------------------------------------
# 2. Foreman (colossal iron hand with central eye, 4 vpm) + foreman_arm
# ---------------------------------------------------------------------------

def _sculpt_foreman_hand(curl, eye_lit):
    """Sculpt the huge iron hand of The Works (curl 0=open .. 1=closed fist)."""
    c = vox.Canvas(24, 24, 24)
    cy = 12.0
    # Heavy bolted wrist collar at back (-z) and broad iron palm plate.
    c.cylinder((0.0, cy, -9.5), (0.0, cy, -5.5), 3.6, IRON_MID)
    c.cylinder((0.0, cy, -6.2), (0.0, cy, -5.2), 4.2, BRASS_MID)
    palm = c.round_box((0.0, cy, -1.5), (6.0, 2.6, 4.4), 0.9, IRON_DARK)
    c.paint_band("y", cy + 1.4, cy + 3.2, IRON_MID, mask=palm)

    # One great cyclops eye mounted prominently on the palm & back housing.
    eye_col = AMBER_GLOW if eye_lit else (0.14, 0.18, 0.22)
    eye_g = vox.GLOW_OWN if eye_lit else vox.GLOW_NONE
    # Brass iris bezel ring + glowing lens visible from below/front AND above.
    c.cylinder((0.0, cy - 3.2, -1.2), (0.0, cy + 3.2, -1.2), 3.0, BRASS_MID)
    c.ellipsoid((0.0, cy - 2.6, -1.2), (2.2, 1.3, 2.2), eye_col, glow=eye_g)
    c.ellipsoid((0.0, cy + 2.6, -1.2), (2.2, 1.3, 2.2), eye_col, glow=eye_g)

    # Four massive articulated iron fingers extending forward (+z) and curling down (-y).
    a1 = math.radians(8.0 + 72.0 * curl)
    a2 = math.radians(16.0 + 132.0 * curl)
    for fx, flen in ((-4.6, 5.4), (-1.6, 6.2), (1.6, 6.0), (4.6, 5.0)):
        kn = np.array([fx, cy, 2.8], dtype=np.float32)
        mid = kn + np.array([0.0, -math.sin(a1) * flen, math.cos(a1) * flen], dtype=np.float32)
        tip = mid + np.array([0.0, -math.sin(a2) * (flen * 0.85), math.cos(a2) * (flen * 0.85)], dtype=np.float32)
        c.ellipsoid(kn, (1.35, 1.35, 1.35), BRASS_MID)
        c.capsule(kn, mid, 1.25, 1.15, IRON_MID)
        c.ellipsoid(mid, (1.2, 1.2, 1.2), BRASS_DARK)
        c.capsule(mid, tip, 1.12, 0.88, IRON_LIGHT)

    # Heavy opposing iron thumb on the side (+x), swinging inward as hand closes.
    t_ang = math.radians(28.0 - 44.0 * curl)
    t_dn = math.radians(15.0 + 55.0 * curl)
    tk = np.array([6.0, cy - 0.8, -1.2], dtype=np.float32)
    tm = tk + np.array([math.sin(t_ang) * 4.5, -math.sin(t_dn) * 3.8, math.cos(t_ang) * 4.2], dtype=np.float32)
    tt = tm + np.array([-2.8 * curl, -2.6 * curl - 0.8, 3.4 * (1.0 - 0.4 * curl)], dtype=np.float32)
    c.ellipsoid(tk, (1.45, 1.45, 1.45), BRASS_MID)
    c.capsule(tk, tm, 1.35, 1.20, IRON_MID)
    c.capsule(tm, tt, 1.18, 0.92, IRON_LIGHT)

    c.fill_interior(IRON_DARK)
    return c


def _build_foreman():
    """Build foreman (hand) and foreman_arm (gantry segment) at 4 vpm."""
    lit_open = [_sculpt_foreman_hand(0.0, True)]
    lit_close = [_sculpt_foreman_hand(t, True) for t in (0.30, 0.62, 0.86)]
    lit_shut = [_sculpt_foreman_hand(1.0, True)]
    dk_open = [_sculpt_foreman_hand(0.0, False)]
    dk_close = [_sculpt_foreman_hand(t, False) for t in (0.30, 0.62, 0.86)]
    dk_shut = [_sculpt_foreman_hand(1.0, False)]
    hand = vox.ModelDef(
        "foreman", 4,
        [
            ("open", lit_open),
            ("closing", lit_close),
            ("closed", lit_shut),
            ("open_dark", dk_open),
            ("closing_dark", dk_close),
            ("closed_dark", dk_shut),
        ],
        keep_ground=False,
    )

    # Foreman arm segment: 4 m (16 voxels) heavy iron truss & brass piston segment along z.
    arm_poses = []
    for lit in (False, True):
        c = vox.Canvas(10, 18, 10)
        cy = 5.0
        # End knuckle collars at z = -7.5 and +7.5.
        c.cylinder((0.0, cy, -8.0), (0.0, cy, -5.8), 3.4, IRON_MID)
        c.cylinder((0.0, cy, 5.8), (0.0, cy, 8.0), 3.4, IRON_MID)
        # Main iron beam + twin brass hydraulic pistons along flanks.
        c.round_box((0.0, cy, 0.0), (2.2, 2.2, 6.2), 0.4, IRON_DARK)
        for sgn in (-1.0, 1.0):
            c.capsule((sgn * 2.8, cy, -6.4), (sgn * 2.8, cy, 6.4), 0.95, 0.95, BRASS_MID)
        # Top power cable strip glowing amber when energized.
        c.capsule((0.0, cy + 2.6, -6.8), (0.0, cy + 2.6, 6.8), 0.85, 0.85,
                  AMBER_GLOW if lit else IRON_LIGHT, glow=vox.GLOW_OWN if lit else vox.GLOW_NONE)
        c.fill_interior(IRON_DARK)
        arm_poses.append(c)
    arm = vox.ModelDef("foreman_arm", 4, [("dark", [arm_poses[0]]), ("lit", [arm_poses[1]])], keep_ground=False)
    return [hand, arm]


# ---------------------------------------------------------------------------
# 3. Listener (12 m blind ear-and-snail shell of the Hush, 4 vpm)
# ---------------------------------------------------------------------------

def _sculpt_listener(ear_tilt=0.0, ear_yaw=0.0, glide_ph=0.0, glow_level=0, calm=False):
    """Sculpt one pose of the 12 m (48-voxel) blind ear-snail shell creature."""
    c = vox.Canvas(26, 48, 28)
    ivory_hi = (0.92, 0.90, 0.86)
    ivory_mid = (0.78, 0.76, 0.72)
    ivory_dk = (0.56, 0.54, 0.56)
    mantle_col = (0.24, 0.20, 0.30)
    violet_dim = (0.48, 0.28, 0.68)
    violet_hi = (0.84, 0.62, 1.00)

    # Long soft blind gliding body running from z = -22 to +22 (44..48 voxels = ~11.5-12 m).
    body = c.sdf()
    pts = []
    for i in range(6):
        z = -21.0 + i * 8.4
        wx = 1.6 * math.sin(glide_ph + i * 0.9) + (ear_yaw * 0.08 * max(0.0, z / 18.0))
        wy = 2.6 + (0.4 if not calm else -0.2) + 0.5 * math.cos(glide_ph + i * 1.1)
        pts.append(np.array([wx, wy, z], dtype=np.float32))
    radii = [1.8, 3.4, 4.2, 4.0, 3.2, 2.0]
    for i in range(5):
        body.capsule(pts[i], pts[i + 1], radii[i], radii[i + 1], k=1.1)
    # Pair of blind drooping acoustic feeler lobes at the front snout (+z).
    front = pts[-1]
    for sgn in (-1.0, 1.0):
        body.capsule(front, front + np.array([sgn * 3.4, -0.4, 2.0]), 1.15, 0.70, k=0.9)
    bm = c.fill_sdf(body, mantle_col)
    c.paint_height(0.0, 2.0, (0.14, 0.11, 0.18), mask=bm)

    # Colossal ivory shell combining a coiled snail whorl in back with a sweeping
    # forward-facing cupped ear trumpet opening toward +z (fits cleanly in 7x8 halls).
    srot = vox.rot_matrix(pitch=ear_tilt, yaw=ear_yaw)
    s_ctr = np.array([0.0, 8.6 if not calm else 7.2, -1.5], dtype=np.float32)

    def sw(x, y, z):
        return s_ctr + srot @ np.array([x, y, z], dtype=np.float32)

    sh = c.sdf()
    # Coiled posterior snail spiral (stacked tapering whorls spiraling backward-down).
    sh.ellipsoid(sw(0.0, 0.0, -5.5), (6.0, 6.4, 10.5), rot=srot)
    sh.ellipsoid(sw(2.8, 1.4, -11.5), (4.0, 4.4, 5.4), rot=srot, k=1.4)
    sh.ellipsoid(sw(-2.8, 1.4, -11.5), (4.0, 4.4, 5.4), rot=srot, k=1.4)
    sh.ellipsoid(sw(0.0, -0.8, -16.5), (3.0, 3.0, 3.8), rot=srot, k=1.2)

    # Sculpted cupped ear-pinna flaring wide & tall toward the front (+z).
    sh.cone(sw(0.0, 1.0, -2.0), sw(0.0, 3.8, 12.2), 5.8, 8.6, k=1.5)
    # Carve deep acoustic ear-bowl hollow inside the flared front trumpet.
    sh.cone(sw(0.0, 1.2, -0.5), sw(0.0, 4.2, 13.8), 3.4, 7.0, k=0.9, op="sub")
    # Sculpted curved helix ridge framing the outer ear rim.
    sh.torus(sw(0.0, 3.7, 11.2), 7.7, 1.25, rot=srot @ vox.rot_matrix(pitch=80.0), k=0.8)

    sm = c.fill_sdf(sh, ivory_mid)
    c.paint_gradient_y(3.5, 19.0, ivory_dk, ivory_hi, mask=sm)
    # Subtle carved spiral ribs along the shell exterior.
    c.paint_mask(sm & (((c.gz.astype(np.int32) // 4) % 2) == 0), ivory_dk)

    # Inner acoustic resonance deep inside the cupped ear bowl (kept inside the shell walls).
    if glow_level > 0:
        inner_pt = sw(0.0, 2.0, 2.8)
        rad = 2.4 + glow_level * 0.65
        col = violet_hi if glow_level >= 2 else violet_dim
        c.paint_near_point(inner_pt, rad, col, glow=vox.GLOW_OWN, mask=sm)
        c.ellipsoid(sw(0.0, 1.8, 1.4), (1.4, 1.6, 1.4), violet_hi, glow=vox.GLOW_OWN)

    c.fill_interior(ivory_dk)
    c.ground()
    return c


def _build_listener():
    """Build the 12 m listener ModelDef (4 vpm): rest, listen(3), glide(4), turn(2), calm(2)."""
    rest = [_sculpt_listener(ear_tilt=8.0, glow_level=0, calm=True)]
    listen = [
        _sculpt_listener(ear_tilt=-10.0, ear_yaw=0.0, glow_level=1),
        _sculpt_listener(ear_tilt=-22.0, ear_yaw=14.0, glow_level=3),
        _sculpt_listener(ear_tilt=-18.0, ear_yaw=-14.0, glow_level=2),
    ]
    glide = [
        _sculpt_listener(ear_tilt=-4.0, glide_ph=i * math.tau / 4.0, glow_level=1)
        for i in range(4)
    ]
    turn = [
        _sculpt_listener(ear_tilt=-8.0, ear_yaw=22.0, glow_level=1),
        _sculpt_listener(ear_tilt=-8.0, ear_yaw=-22.0, glow_level=1),
    ]
    calm = [
        _sculpt_listener(ear_tilt=4.0, glow_level=1, calm=True),
        _sculpt_listener(ear_tilt=8.0, glow_level=1, calm=True),
    ]
    return vox.ModelDef(
        "listener", 4,
        [("rest", rest), ("listen", listen), ("glide", glide), ("turn", turn), ("calm", calm)],
    )


# ---------------------------------------------------------------------------
# 4. Drift bird (long-tailed selenite glider, 16 vpm)
# ---------------------------------------------------------------------------

def _build_drift_bird():
    """Build a slender Drift glider bird with a very long trailing twin-ribbon tail."""
    white = (0.94, 0.94, 0.98)
    rose = (0.94, 0.72, 0.80)
    silver = (0.68, 0.74, 0.84)
    beak = (0.92, 0.76, 0.34)

    def sculpt(wing_deg, tail_ph):
        c = vox.Canvas(26, 42, 16)
        cy = 8.0
        # Sleek body + head + beak forward at +z = +11..+16.
        c.ellipsoid((0.0, cy, 10.5), (1.5, 1.3, 3.8), white)
        c.ellipsoid((0.0, cy + 0.8, 13.8), (1.15, 1.1, 1.3), white)
        c.cone((0.0, cy + 0.7, 14.8), (0.0, cy + 0.5, 17.0), 0.65, 0.35, beak)

        # Swept crescent gliding wings.
        rad = math.radians(wing_deg)
        cw, sw = math.cos(rad), math.sin(rad)
        for sgn in (-1.0, 1.0):
            sh = np.array([sgn * 1.1, cy + 0.4, 11.4], dtype=np.float32)
            el = np.array([sgn * (1.1 + 5.4 * cw), cy + 0.5 + 5.4 * sw, 10.2], dtype=np.float32)
            tip = np.array([sgn * (1.1 + 11.2 * cw), cy + 0.2 + 9.2 * sw, 6.2], dtype=np.float32)
            bk = np.array([sgn * 1.0, cy + 0.2, 8.0], dtype=np.float32)
            c.sheet(sh, el, bk, el + np.array([0.0, -0.2, -2.5]), thickness=0.68, color=white)
            c.capsule(el, tip, 1.0, 0.62, rose)

        # Very long undulating twin ribbon tail (~28 voxels trailing to z = -19).
        for sgn in (-1.0, 1.0):
            prev = np.array([sgn * 0.6, cy, 7.2], dtype=np.float32)
            for k in range(1, 6):
                tz = 7.2 - k * 5.2
                ty = cy - 0.5 * k + 1.4 * math.sin(tail_ph - k * 0.9)
                tx = sgn * (0.8 + k * 0.65)
                nxt = np.array([tx, ty, tz], dtype=np.float32)
                c.capsule(prev, nxt, 0.72, 0.65 if k < 5 else 0.95, silver if k < 4 else rose)
                prev = nxt
            # Glowing pale moonlight feather plume at very tip of each tail streamer.
            c.ellipsoid(prev, (1.0, 0.75, 1.4), white, glow=vox.GLOW_OWN)
        return c

    fly = [sculpt(a, i * math.tau / 4.0) for i, a in enumerate((32.0, 8.0, -26.0, 10.0))]
    glide = [sculpt(6.0, 0.4), sculpt(12.0, 3.5)]
    return vox.ModelDef("drift_bird", 16, [("fly", fly), ("glide", glide)], keep_ground=False)


# ---------------------------------------------------------------------------
# 5. Glowing jellyfish (Still Sea, 16 vpm)
# ---------------------------------------------------------------------------

def _build_jellyfish():
    """Build a glowing azurite-and-teal Still Sea jellyfish with trailing tentacles."""
    bell_outer = (0.28, 0.68, 0.98)
    bell_core = (0.78, 0.96, 1.00)
    tent_col = (0.32, 0.86, 0.92)
    poses = []
    for f in range(4):
        ph = f * math.tau / 4.0
        pulse = math.sin(ph)
        c = vox.Canvas(16, 16, 22)
        by = 14.5 + 1.0 * math.cos(ph)
        rx = 5.2 - 0.9 * pulse
        ry = 3.6 + 0.8 * pulse
        # Domed glowing bell with hollow underside.
        s = c.sdf()
        s.ellipsoid((0.0, by, 0.0), (rx, ry, rx))
        s.round_box((0.0, by - ry * 0.95, 0.0), (rx + 2.0, ry * 0.85, rx + 2.0), 0.2, op="sub")
        c.fill_sdf(s, bell_outer, glow=vox.GLOW_OWN)
        c.ellipsoid((0.0, by + 0.6, 0.0), (rx * 0.52, ry * 0.55, rx * 0.52), bell_core, glow=vox.GLOW_OWN)
        # Six trailing undulating luminous tentacles hanging below the bell.
        for i in range(6):
            a = i * math.tau / 6.0
            r0 = rx * 0.65
            p0 = (math.cos(a) * r0, by - 0.8, math.sin(a) * r0)
            sw = 1.2 * math.sin(ph + i * 1.1)
            p1 = (math.cos(a) * (r0 * 0.8) + sw, by - 6.2, math.sin(a) * (r0 * 0.8))
            p2 = (math.cos(a) * (r0 * 0.5) - sw, by - 12.2, math.sin(a) * (r0 * 0.5))
            c.capsule(p0, p1, 0.68, 0.62, tent_col, glow=vox.GLOW_OWN)
            c.capsule(p1, p2, 0.62, 0.52, bell_outer, glow=vox.GLOW_OWN)
        poses.append(c)
    return vox.ModelDef("jellyfish", 16, [("pulse", poses)], keep_ground=False)


# ---------------------------------------------------------------------------
# 6. Crab (Still Sea chalk & coral shore crab, 16 vpm)
# ---------------------------------------------------------------------------

def _build_crab():
    """Build a broad coral-and-chalk shore crab with scuttling legs and raised pincers."""
    shell = (0.74, 0.30, 0.24)
    shell_hi = (0.90, 0.56, 0.44)
    belly = (0.86, 0.82, 0.72)
    claw_tip = (0.96, 0.76, 0.54)

    def sculpt(leg_ph, claw_lift=0.0):
        c = vox.Canvas(18, 14, 10)
        # Wide flattened oval carapace.
        m = c.ellipsoid((0.0, 3.2, -0.5), (4.8, 1.9, 3.4), shell)
        c.paint_height(4.2, 6.0, shell_hi, mask=m)
        c.paint_height(0.0, 2.3, belly, mask=m)
        # Little eye stalks on front rim.
        for sgn in (-1.0, 1.0):
            c.capsule((sgn * 1.5, 4.2, 2.2), (sgn * 1.8, 5.6, 2.9), 0.58, 0.52, shell_hi)
            c.put(sgn * 1.8, 5.8, 3.0, (0.10, 0.12, 0.16))
        # Six jointed side legs stepping in alternating gait.
        for iz, lz in enumerate((-2.4, -0.6, 1.1)):
            for sgn in (-1.0, 1.0):
                lift = max(0.0, math.sin(leg_ph + iz * 1.8 + (0.0 if sgn > 0 else math.pi))) * 1.4
                hip = (sgn * 4.2, 2.8, lz)
                kn = (sgn * 6.8, 4.0 + lift * 0.6, lz)
                ft = (sgn * 7.8, 0.7 + lift, lz + 0.4)
                c.capsule(hip, kn, 0.75, 0.65, shell)
                c.capsule(kn, ft, 0.65, 0.55, belly)
        # Two bold forward pincers.
        for sgn in (-1.0, 1.0):
            sh = (sgn * 3.4, 2.8, 2.0)
            el = (sgn * 5.0, 3.4 + claw_lift * 1.8, 4.2)
            c.capsule(sh, el, 0.95, 1.15, shell)
            c.ellipsoid((sgn * 4.2, 3.8 + claw_lift * 2.2, 5.4), (1.4, 1.3, 1.6), shell_hi)
            c.capsule((sgn * 4.0, 4.2 + claw_lift * 2.2, 5.8),
                      (sgn * 2.4, 4.8 + claw_lift * 2.8, 6.6), 0.75, 0.55, claw_tip)
        c.fill_interior(shell)
        c.ground()
        return c

    walk = [sculpt(i * math.tau / 4.0, 0.1) for i in range(4)]
    pinch = [sculpt(0.0, 0.5), sculpt(0.0, 1.0)]
    return vox.ModelDef("crab", 16, [("walk", walk), ("pinch", pinch)])


# ---------------------------------------------------------------------------
# 7. Paper lantern moth (warm glowing island moth, 16 vpm)
# ---------------------------------------------------------------------------

def _build_lantern_moth():
    """Build a warm pleated paper-lantern moth that glows gently on the dusk island."""
    body_col = (0.34, 0.22, 0.14)
    paper_glow = (1.00, 0.90, 0.56)
    paper_warm = (1.00, 0.72, 0.30)
    rib_col = (0.48, 0.28, 0.14)

    def sculpt(wing_deg, rest=False):
        c = vox.Canvas(20, 16, 14)
        cy = 2.4 if rest else 6.5
        c.capsule((0.0, cy, -3.2), (0.0, cy + 0.5, 2.8), 1.0, 1.25, body_col)
        for sgn in (-1.0, 1.0):
            c.capsule((sgn * 0.5, cy + 1.0, 3.0), (sgn * 2.0, cy + 2.5, 4.8), 0.55, 0.45, paper_warm)
        rad = math.radians(wing_deg)
        cw, sw = math.cos(rad), math.sin(rad)
        for sgn in (-1.0, 1.0):
            r0 = np.array([sgn * 0.8, cy + 0.6, 2.2], dtype=np.float32)
            r1 = np.array([sgn * 0.7, cy + 0.2, -3.2], dtype=np.float32)
            t0 = np.array([sgn * (0.8 + 7.4 * cw), cy + 0.8 + 7.4 * sw, 2.8], dtype=np.float32)
            t1 = np.array([sgn * (0.8 + 6.4 * cw), cy + 0.2 + 6.4 * sw, -3.0], dtype=np.float32)
            # Rounded warm paper-lantern wing panels with dark wooden ribs.
            wm = c.sheet(r0, t0, r1, t1, thickness=0.72, color=paper_glow, glow=vox.GLOW_OWN)
            c.paint_near_line(t0, t1, 1.25, paper_warm, glow=vox.GLOW_OWN, mask=wm)
            c.capsule(r0, t0, 0.62, 0.55, rib_col)
            c.capsule(0.5 * (r0 + r1), 0.5 * (t0 + t1), 0.55, 0.50, rib_col)
        if rest:
            c.ground()
        return c

    fly = [sculpt(a) for a in (34.0, 6.0, -28.0, 10.0)]
    rest = [sculpt(58.0, rest=True)]
    return vox.ModelDef("lantern_moth", 16, [("fly", fly), ("rest", rest)], keep_ground=False)


# ---------------------------------------------------------------------------
# 8. Dust bot (small brass robot of the machinist's that dusts, 16 vpm)
# ---------------------------------------------------------------------------

def _build_dust_bot():
    """Build a small brass kettle-bodied automaton waving a fluffy feather duster."""
    feather_hi = (0.92, 0.90, 0.84)
    feather_lo = (0.74, 0.70, 0.62)

    def sculpt(sweep_yaw, bob=0.0):
        c = vox.Canvas(14, 16, 14)
        # Twin little iron wheels + brass axle base.
        for sgn in (-1.0, 1.0):
            c.cylinder((sgn * 2.8, 1.8, 0.0), (sgn * 3.8, 1.8, 0.0), 1.8, IRON_DARK)
            c.cylinder((sgn * 3.0, 1.8, 0.0), (sgn * 3.9, 1.8, 0.0), 0.9, BRASS_MID)
        # Plump little riveted brass kettle body + dome lid.
        by = 4.6 + bob
        c.ellipsoid((0.0, by, 0.0), (3.0, 3.0, 3.0), BRASS_MID)
        c.cylinder((0.0, by + 2.4, 0.0), (0.0, by + 3.4, 0.0), 2.0, BRASS_BRIGHT)
        c.ellipsoid((0.0, by + 3.8, 0.0), (0.9, 0.8, 0.9), IRON_MID)
        # Single bright round amber headlight eye on front (+z).
        c.ellipsoid((0.0, by + 0.6, 2.8), (1.1, 1.1, 0.85), AMBER_GLOW, glow=vox.GLOW_OWN)
        # Articulated front arm holding a pale feather duster sweeping side to side.
        dr = vox.rot_matrix(yaw=sweep_yaw)
        arm_base = np.array([0.0, by - 0.4, 2.6], dtype=np.float32)
        arm_mid = arm_base + dr @ np.array([0.0, 1.2, 2.8])
        d_tip = arm_base + dr @ np.array([0.0, 2.4, 5.6])
        c.capsule(arm_base, arm_mid, 0.62, 0.55, IRON_MID)
        c.capsule(arm_mid, d_tip, 0.55, 0.48, WOOD_MID)
        dm = c.ellipsoid(d_tip, (2.1, 1.6, 2.0), feather_hi, rot=dr)
        c.paint_near_point(arm_mid, 2.2, feather_lo, mask=dm)
        c.fill_interior(BRASS_DARK)
        c.ground()
        return c

    dust = [sculpt(a, 0.35 if i % 2 else 0.0) for i, a in enumerate((-34.0, 0.0, 34.0, 0.0))]
    idle = [sculpt(0.0, 0.0)]
    return vox.ModelDef("dust_bot", 16, [("dust", dust), ("idle", idle)])


def build():
    """Return all nine world creature and automaton ModelDefs."""
    out = [_build_clerk()]
    out.extend(_build_foreman())
    out.extend([
        _build_listener(),
        _build_drift_bird(),
        _build_jellyfish(),
        _build_crab(),
        _build_lantern_moth(),
        _build_dust_bot(),
    ])
    return out
