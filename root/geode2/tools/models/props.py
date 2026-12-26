"""Things and furniture of the eight: 16 props at 16 voxels per metre.

Includes every personal item and household object listed in the brief:
watering_can, oar, kite, tool_box, bell, fire_pan, blanket, ladder, flower,
hand_lamp, wooden_bowl, stool, bed, small_table, rowing_boat, and coat_on_hook.
"""
import math
import numpy as np
import vox

WOOD_LIGHT = (0.64, 0.45, 0.26)
WOOD_MID = (0.48, 0.31, 0.17)
WOOD_DARK = (0.30, 0.19, 0.10)
IRON = (0.22, 0.24, 0.28)
BRASS = (0.78, 0.60, 0.22)
COPPER_GREEN = (0.24, 0.56, 0.44)
COPPER_DARK = (0.14, 0.36, 0.28)
STONE_LIGHT = (0.62, 0.60, 0.54)


def _watering_can():
    """Verdigris-copper watering can with long angled spout, rose head, and loop handle."""
    c = vox.Canvas(14, 20, 14)
    # Tapered cylindrical body with banded copper lip.
    c.cone((0.0, 0.0, -1.0), (0.0, 7.6, -1.0), 3.6, 3.0, COPPER_GREEN)
    c.paint_height(0.0, 1.5, COPPER_DARK)
    c.paint_height(6.4, 7.8, BRASS)
    # Angled spout projecting forward (+z) ending in a flared watering rose.
    c.capsule((0.0, 1.8, 2.0), (0.0, 7.8, 7.0), 1.05, 0.72, COPPER_GREEN)
    c.cone((0.0, 7.4, 6.7), (0.0, 9.0, 8.2), 0.75, 1.95, BRASS)
    # Curved rear + top carry handle arch.
    c.capsule((0.0, 2.0, -4.4), (0.0, 7.2, -5.8), 0.68, 0.68, COPPER_DARK)
    c.capsule((0.0, 7.2, -5.8), (0.0, 10.6, -2.2), 0.68, 0.68, COPPER_DARK)
    c.capsule((0.0, 10.6, -2.2), (0.0, 7.4, 1.2), 0.68, 0.68, COPPER_DARK)
    c.fill_interior()
    c.ground()
    return vox.ModelDef("watering_can", 16, [("idle", [c])])


def _oar():
    """Tall wooden rowing oar standing slightly angled with painted azurite blade."""
    c = vox.Canvas(10, 10, 38)
    # Handle grip at bottom, long tapered shaft, broad paddle blade aloft.
    c.capsule((0.0, 0.8, 0.0), (0.0, 25.5, 0.0), 0.85, 0.78, WOOD_MID)
    c.capsule((0.0, 0.6, 0.0), (0.0, 4.5, 0.0), 1.15, 0.95, WOOD_DARK)
    # Broad flat paddle blade (wide in x, thin in z) with azurite band.
    blade = c.round_box((0.0, 31.2, 0.0), (2.6, 5.8, 0.75), 0.45, WOOD_LIGHT)
    c.paint_height(28.5, 34.5, (0.24, 0.48, 0.74), mask=blade)
    c.paint_height(34.5, 37.5, (0.52, 0.78, 0.88), mask=blade)
    c.ground()
    return vox.ModelDef("oar", 16, [("idle", [c])])


def _kite():
    """Diamond selenite cloth kite with rose cross-spars and streaming tail."""
    poses = []
    for tilt, sway in ((8.0, 0.0), (28.0, 1.6)):
        c = vox.Canvas(18, 16, 26)
        r = vox.rot_matrix(pitch=tilt)
        ctr = np.array([0.0, 14.5, 0.0], dtype=np.float32)
        p_top = ctr + r @ np.array([0.0, 7.8, 0.0])
        p_bot = ctr + r @ np.array([0.0, -7.2, 0.0])
        p_l = ctr + r @ np.array([5.8, 0.8, 0.0])
        p_r = ctr + r @ np.array([-5.8, 0.8, 0.0])
        c.sheet(p_top, p_l, p_r, p_bot, thickness=0.62, color=(0.94, 0.94, 0.98), sag=(0.0, 0.0, -0.8))
        c.capsule(p_top, p_bot, 0.55, 0.55, (0.76, 0.46, 0.56))
        c.capsule(p_l, p_r, 0.55, 0.55, (0.76, 0.46, 0.56))
        # Ribbon tail with little bow knots.
        t1 = p_bot + np.array([sway, -3.2, -1.6], dtype=np.float32)
        t2 = t1 + np.array([-sway * 1.2, -3.2, -1.8], dtype=np.float32)
        c.capsule(p_bot, t1, 0.48, 0.42, (0.94, 0.72, 0.80))
        c.capsule(t1, t2, 0.42, 0.36, (0.94, 0.72, 0.80))
        c.ellipsoid(t1, (1.1, 0.65, 0.65), (0.96, 0.80, 0.86))
        c.ground()
        poses.append(c)
    return vox.ModelDef("kite", 16, [("rest", [poses[0]]), ("fly", [poses[1]])])


def _tool_box():
    """Iron-bound wooden chest with brass clasps, top handle, and peeking wrench."""
    c = vox.Canvas(14, 10, 12)
    m = c.round_box((0.0, 3.2, 0.0), (5.2, 3.0, 3.4), 0.4, WOOD_MID)
    c.paint_band("x", -5.4, -4.1, IRON, mask=m)
    c.paint_band("x", 4.1, 5.4, IRON, mask=m)
    c.paint_height(4.2, 5.2, BRASS, mask=m)
    # Raised carry bar across the top.
    c.capsule((-3.6, 6.0, 0.0), (-3.6, 8.8, 0.0), 0.6, 0.6, IRON)
    c.capsule((3.6, 6.0, 0.0), (3.6, 8.8, 0.0), 0.6, 0.6, IRON)
    c.capsule((-3.6, 8.8, 0.0), (3.6, 8.8, 0.0), 0.7, 0.7, WOOD_LIGHT)
    c.fill_interior()
    c.ground()
    return vox.ModelDef("tool_box", 16, [("idle", [c])])


def _bell():
    """Cast brass bell of the Hush: still and ringing (tilted with glowing rim)."""
    poses = []
    for tilt, lit in ((0.0, False), (22.0, True)):
        c = vox.Canvas(14, 14, 16)
        r = vox.rot_matrix(pitch=tilt)
        base = np.array([0.0, 6.5, 0.0], dtype=np.float32)
        mouth = base + r @ np.array([0.0, -4.4, 0.0])
        crown = base + r @ np.array([0.0, 3.2, 0.0])
        handle = base + r @ np.array([0.0, 6.4, 0.0])
        m = c.cone(mouth, crown, 4.4, 1.8, BRASS)
        c.ellipsoid(crown, (2.0, 1.4, 2.0), BRASS)
        c.capsule(crown, handle, 0.9, 0.75, WOOD_DARK)
        # Clapper peeking below the bell mouth.
        clapper = base + r @ np.array([0.0, -5.2, 1.0 if lit else 0.0])
        c.ellipsoid(clapper, (1.1, 1.1, 1.1), IRON)
        if lit:
            c.paint_near_point(mouth, 4.6, (1.00, 0.92, 0.56), glow=vox.GLOW_OWN,
                               mask=m & (c.gy < mouth[1] + 2.2))
        c.fill_interior()
        c.ground()
        poses.append(c)
    return vox.ModelDef("bell", 16, [("still", [poses[0]]), ("ring", [poses[1]])])


def _fire_pan():
    """Wide tripod iron brazier pan: dark ashes vs burning embers and flames."""
    poses = []
    for lit in (False, True):
        c = vox.Canvas(16, 16, 16)
        # Three sturdy forged iron legs.
        for i in range(3):
            a = math.radians(i * 120.0 + 30.0)
            fx, fz = 4.6 * math.cos(a), 4.6 * math.sin(a)
            c.capsule((fx, 0.5, fz), (fx * 0.55, 4.8, fz * 0.55), 0.85, 0.75, IRON)
        # Wide shallow pan bowl + side handles.
        c.cone((0.0, 4.0, 0.0), (0.0, 6.8, 0.0), 4.2, 5.8, IRON)
        c.torus((-6.0, 6.0, 0.0), 1.1, 0.55, IRON, rot=vox.rot_matrix(roll=90.0))
        c.torus((6.0, 6.0, 0.0), 1.1, 0.55, IRON, rot=vox.rot_matrix(roll=90.0))
        if not lit:
            c.ellipsoid((0.0, 6.6, 0.0), (4.4, 1.4, 4.4), (0.28, 0.26, 0.28))
        else:
            c.ellipsoid((0.0, 6.9, 0.0), (4.4, 1.6, 4.4), (1.00, 0.36, 0.14), glow=vox.GLOW_OWN)
            c.cone((0.0, 7.2, 0.0), (0.3, 13.4, 0.0), 2.8, 0.45, (1.00, 0.74, 0.24), glow=vox.GLOW_OWN)
            c.cone((-1.6, 7.0, 1.0), (-2.2, 11.0, 1.2), 1.4, 0.35, (1.00, 0.90, 0.46), glow=vox.GLOW_OWN)
            c.cone((1.8, 7.0, -0.8), (2.2, 10.6, -1.0), 1.3, 0.35, (1.00, 0.56, 0.18), glow=vox.GLOW_OWN)
        c.fill_interior()
        c.ground()
        poses.append(c)
    return vox.ModelDef("fire_pan", 16, [("dark", [poses[0]]), ("burning", [poses[1]])])


def _blanket():
    """Thick folded iridescent opal-striped wool blanket with soft fringed ends."""
    c = vox.Canvas(14, 12, 8)
    m = c.round_box((0.0, 2.2, 0.0), (5.0, 2.1, 3.6), 0.9, (0.90, 0.86, 0.92))
    c.paint_band("x", -2.2, 2.2, (0.76, 0.90, 0.88), mask=m)
    c.paint_band("z", -1.2, 1.2, (0.94, 0.78, 0.84), mask=m & (c.gy > 2.4))
    c.paint_height(0.0, 1.5, (0.78, 0.74, 0.88), mask=m)
    # Soft folded lip along the front edge.
    c.capsule((-4.4, 1.6, 3.5), (4.4, 1.6, 3.5), 0.9, 0.9, (0.94, 0.88, 0.82))
    c.fill_interior()
    c.ground()
    return vox.ModelDef("blanket", 16, [("folded", [c])])


def _ladder():
    """Tall wooden ladder of the eight (2.8 m high at 16 vpm, 9 solid rungs)."""
    c = vox.Canvas(12, 6, 46)
    for sx in (-3.5, 3.5):
        c.capsule((sx, 0.5, 0.0), (sx, 44.5, 0.0), 0.92, 0.90, WOOD_MID)
    for y in range(4, 44, 5):
        c.capsule((-3.5, y + 0.5, 0.0), (3.5, y + 0.5, 0.0), 0.85, 0.85, WOOD_LIGHT)
    c.ground()
    return vox.ModelDef("ladder", 16, [("upright", [c])])


def _flower():
    """Delicate single-voxel-stem white five-petal wildflower: standing and laid down."""
    stem_col = (0.18, 0.50, 0.24)
    leaf_col = (0.26, 0.64, 0.30)
    petal_col = (0.98, 0.98, 1.00)
    center_col = (1.00, 0.88, 0.34)

    # Standing pose: slender unbroken 1-voxel stem (6 voxels tall = 0.38 m)
    # with two tiny leaf flicks and a fragile 3-voxel-radius five-petal blossom.
    cs = vox.Canvas(9, 9, 9)
    for iy, iz in ((0, 0), (1, 0), (2, 0), (3, 0), (4, 1), (5, 1)):
        cs.put(0.0, float(iy), float(iz), stem_col)
    cs.put(-1.0, 2.0, 0.0, leaf_col)
    cs.put(1.0, 3.0, 0.0, leaf_col)
    # Five delicate single-voxel white petals around one warm-gold center.
    cs.put(0.0, 6.0, 2.0, center_col, glow=vox.GLOW_OWN)
    for dx, dy, dz in ((0, 1, 0), (1, 0, 0), (-1, 0, 0), (1, -1, 0), (-1, -1, 0)):
        cs.put(float(dx), 6.0 + dy, 2.0 + dz, petal_col, glow=vox.GLOW_OWN)
    cs.ground()

    # Laid pose: resting gently flat on the ground beside a lamp post.
    cl = vox.Canvas(9, 9, 9)
    for iz in (-3, -2, -1, 0, 1):
        cl.put(0.0, 0.0, float(iz), stem_col)
    cl.put(-1.0, 0.0, -1.0, leaf_col)
    cl.put(1.0, 0.0, 0.0, leaf_col)
    cl.put(0.0, 1.0, 2.0, center_col, glow=vox.GLOW_OWN)
    for dx, dy, dz in ((0, 1, 1), (1, 0, 0), (-1, 0, 0), (1, 0, 1), (-1, 0, 1)):
        cl.put(float(dx), 1.0 + dy, 2.0 + dz, petal_col, glow=vox.GLOW_OWN)
    cl.ground()

    return vox.ModelDef("flower", 16, [("standing", [cs]), ("laid", [cl])])


def _hand_lamp():
    """Small brass-and-iron caged lantern of the eight: dark and lit."""
    poses = []
    for lit in (False, True):
        c = vox.Canvas(10, 10, 14)
        c.cone((0.0, 0.0, 0.0), (0.0, 2.2, 0.0), 3.4, 2.8, BRASS)
        # Four slender corner struts.
        for sx in (-2.4, 2.4):
            for sz in (-2.4, 2.4):
                c.capsule((sx, 2.0, sz), (sx, 8.2, sz), 0.55, 0.55, IRON)
        # Inner crystal / flame core.
        if lit:
            c.ellipsoid((0.0, 5.1, 0.0), (1.8, 2.4, 1.8), (1.00, 0.90, 0.54), glow=vox.GLOW_OWN)
        else:
            c.ellipsoid((0.0, 5.1, 0.0), (1.6, 2.1, 1.6), (0.24, 0.30, 0.38))
        # Conical cap + arched carry ring.
        c.cone((0.0, 8.0, 0.0), (0.0, 10.6, 0.0), 3.5, 1.0, IRON)
        c.torus((0.0, 11.4, 0.0), 1.4, 0.48, BRASS, rot=vox.rot_matrix(pitch=90.0))
        c.fill_interior()
        c.ground()
        poses.append(c)
    return vox.ModelDef("hand_lamp", 16, [("dark", [poses[0]]), ("lit", [poses[1]])])


def _wooden_bowl():
    """Hand-turned thick wooden bowl with recessed interior."""
    c = vox.Canvas(10, 10, 6)
    s = c.sdf()
    s.cone((0.0, 0.0, 0.0), (0.0, 4.4, 0.0), 2.6, 4.4)
    s.ellipsoid((0.0, 4.8, 0.0), (3.4, 2.6, 3.4), op="sub")
    m = c.fill_sdf(s, WOOD_MID)
    c.paint_height(3.6, 5.0, WOOD_LIGHT, mask=m)
    c.paint_height(0.0, 1.4, WOOD_DARK, mask=m)
    c.ground()
    return vox.ModelDef("wooden_bowl", 16, [("idle", [c])])


def _stool():
    """Round three-legged timber stool with cross-stretchers."""
    c = vox.Canvas(12, 12, 11)
    c.cylinder((0.0, 7.8, 0.0), (0.0, 9.6, 0.0), 4.6, WOOD_LIGHT)
    c.paint_height(7.8, 8.5, WOOD_MID)
    for i in range(3):
        a = math.radians(i * 120.0 + 30.0)
        tx, tz = 3.0 * math.cos(a), 3.0 * math.sin(a)
        bx, bz = 4.2 * math.cos(a), 4.2 * math.sin(a)
        c.capsule((bx, 0.5, bz), (tx, 8.0, tz), 0.9, 0.85, WOOD_DARK)
    # Cross ring stretcher joining the three legs.
    c.torus((0.0, 3.2, 0.0), 3.2, 0.55, WOOD_MID)
    c.ground()
    return vox.ModelDef("stool", 16, [("idle", [c])])


def _bed():
    """Low timber cot with headboard, pale linen mattress, pillow, and folded quilt."""
    c = vox.Canvas(20, 34, 18)
    # Four corner posts and sturdy headboard/footboard.
    for sx in (-7.8, 7.8):
        c.capsule((sx, 0.6, -14.2), (sx, 14.5, -14.2), 1.1, 1.0, WOOD_DARK)
        c.capsule((sx, 0.6, 14.2), (sx, 9.5, 14.2), 1.1, 1.0, WOOD_DARK)
    c.round_box((0.0, 9.8, -14.2), (7.6, 3.8, 0.9), 0.3, WOOD_MID)
    c.round_box((0.0, 6.4, 14.2), (7.6, 2.2, 0.9), 0.3, WOOD_MID)
    # Bed frame & mattress.
    c.round_box((0.0, 4.4, 0.0), (8.2, 1.4, 14.6), 0.3, WOOD_DARK)
    c.round_box((0.0, 7.0, 0.0), (7.4, 2.0, 13.4), 0.7, (0.86, 0.84, 0.78))
    # Plump pillow near headboard.
    c.ellipsoid((0.0, 9.4, -10.2), (5.6, 1.8, 2.8), (0.94, 0.92, 0.88))
    # Soft blanket draped over the lower two-thirds of the bed.
    bm = c.round_box((0.0, 7.8, 4.2), (7.9, 2.1, 9.4), 0.8, (0.30, 0.44, 0.52))
    c.paint_band("z", -5.2, -2.5, (0.76, 0.66, 0.48), mask=bm)
    c.fill_interior()
    c.ground()
    return vox.ModelDef("bed", 16, [("idle", [c])])


def _small_table():
    """Sturdy square work table with thick plank top and four splayed legs."""
    c = vox.Canvas(18, 18, 15)
    top = c.round_box((0.0, 12.6, 0.0), (7.6, 1.1, 7.6), 0.35, WOOD_LIGHT)
    c.paint_band("x", -0.4, 0.4, WOOD_MID, mask=top)
    c.round_box((0.0, 10.6, 0.0), (6.0, 1.1, 6.0), 0.2, WOOD_MID)
    for sx in (-5.8, 5.8):
        for sz in (-5.8, 5.8):
            c.capsule((sx * 1.06, 0.6, sz * 1.06), (sx, 11.4, sz), 1.0, 0.95, WOOD_DARK)
    # Lower cross-rails for silhouette strength.
    c.capsule((-5.8, 3.6, -5.8), (5.8, 3.6, -5.8), 0.65, 0.65, WOOD_MID)
    c.capsule((-5.8, 3.6, 5.8), (5.8, 3.6, 5.8), 0.65, 0.65, WOOD_MID)
    c.ground()
    return vox.ModelDef("small_table", 16, [("idle", [c])])


def _rowing_boat():
    """Clinker-built wooden rowing boat with tapered prow, two thwarts, iron
    oarlocks, and four poses: idle (oars shipped) plus a 3-pose rowing stroke (8 vpm).
    """
    # At 8 vpm, 28 voxels long = 3.5 m, 26 wide = 3.25 m across extended oar blades.
    def make_hull():
        c = vox.Canvas(26, 30, 11)
        hull = c.sdf()
        hull.ellipsoid((0.0, 4.4, 0.0), (6.2, 4.4, 13.5))
        hull.round_box((0.0, 10.2, 0.0), (9.0, 4.6, 16.0), 0.2, op="sub")
        hull.ellipsoid((0.0, 6.0, 0.0), (4.6, 3.8, 10.8), op="sub")
        m = c.fill_sdf(hull, WOOD_MID)
        c.paint_height(0.0, 2.2, WOOD_DARK, mask=m)
        c.paint_height(4.8, 6.2, WOOD_LIGHT, mask=m)
        # Curved prow stempost rising cleanly at +z and subtle transom keel rib.
        c.capsule((0.0, 3.0, 12.0), (0.0, 7.6, 13.8), 1.0, 0.85, WOOD_DARK)
        # Two cross-bench seats (thwarts) inside the cockpit.
        c.round_box((0.0, 4.4, -3.5), (5.0, 0.65, 1.4), 0.2, WOOD_LIGHT)
        c.round_box((0.0, 4.4, 3.5), (4.8, 0.65, 1.4), 0.2, WOOD_LIGHT)
        # Pair of forged iron oarlocks on port and starboard gunwales.
        for sx in (-5.6, 5.6):
            c.capsule((sx, 5.6, 0.5), (sx, 6.8, 0.5), 0.55, 0.5, IRON)
        return c

    def add_oar(c, side, tip_y, tip_z):
        # Grip inside cockpit, shaft pivoting through oarlock at (side*5.6, 6.4, 0.5),
        # broad azurite-painted paddle blade extending outboard.
        gx, gy, gz = side * 1.4, 6.4 + (6.4 - tip_y) * 0.22, 0.5 - (tip_z - 0.5) * 0.28
        ox, oy, oz = side * 5.6, 6.4, 0.5
        tx, ty, tz = side * 11.4, tip_y, tip_z
        c.capsule((gx, gy, gz), (ox, oy, oz), 0.48, 0.46, WOOD_DARK)
        c.capsule((ox, oy, oz), (tx, ty, tz), 0.46, 0.42, WOOD_LIGHT)
        # Painted azurite paddle blade near the outboard tip.
        bx = side * 10.6
        by = oy + (ty - oy) * 0.86
        bz = oz + (tz - oz) * 0.86
        c.capsule((bx, by, bz), (side * 12.2, ty, tz), 0.85, 0.72, (0.34, 0.58, 0.78))

    # Pose 0: idle (both oars resting diagonally inboard).
    idle = make_hull()
    idle.capsule((-2.2, 5.4, -7.5), (2.4, 5.8, 7.8), 0.45, 0.45, (0.34, 0.56, 0.72))
    idle.ground()

    # Poses 1..3: rowing stroke cycle (reach forward, pull deep amidships, finish aft).
    row_frames = []
    for tip_y, tip_z in ((5.8, 6.8), (3.0, 0.2), (4.6, -6.2)):
        c = make_hull()
        add_oar(c, -1.0, tip_y, tip_z)
        add_oar(c, 1.0, tip_y, tip_z)
        c.ground()
        row_frames.append(c)

    return vox.ModelDef("rowing_boat", 8, [("idle", [idle]), ("row", row_frames)])


def _coat_on_hook():
    """An empty long hooded coat hanging limply from a forged iron wall peg."""
    c = vox.Canvas(14, 10, 26)
    # Wall timber backing plate + curved iron peg at top.
    c.round_box((0.0, 22.5, -3.2), (2.6, 2.2, 0.7), 0.25, WOOD_DARK)
    c.capsule((0.0, 22.5, -2.8), (0.0, 23.4, -0.4), 0.65, 0.55, IRON)
    # Limp draped hood + drooping empty shoulders + tapering hanging coat folds.
    coat = c.sdf()
    coat.capsule((0.0, 22.6, -0.2), (0.0, 19.6, 0.8), 2.1, 2.8, k=0.0)
    coat.cone((0.0, 2.2, 0.4), (0.0, 19.6, 0.4), 4.4, 2.6, k=1.2)
    # Two empty sleeves hanging limp down the sides.
    coat.capsule((-2.8, 17.8, 0.2), (-4.2, 8.2, 0.6), 1.45, 1.25, k=0.9)
    coat.capsule((2.8, 17.8, 0.2), (4.2, 8.2, 0.6), 1.45, 1.25, k=0.9)
    m = c.fill_sdf(coat, (0.28, 0.34, 0.42))
    c.paint_gradient_y(0.0, 16.0, (0.18, 0.22, 0.28), (0.32, 0.38, 0.46), mask=m)
    c.paint_height(1.8, 3.6, (0.48, 0.56, 0.64), mask=m)
    c.fill_interior()
    c.ground()
    return vox.ModelDef("coat_on_hook", 16, [("idle", [c])])


def build():
    """Return all 16 props and furniture ModelDefs of the eight."""
    return [
        _watering_can(),
        _oar(),
        _kite(),
        _tool_box(),
        _bell(),
        _fire_pan(),
        _blanket(),
        _ladder(),
        _flower(),
        _hand_lamp(),
        _wooden_bowl(),
        _stool(),
        _bed(),
        _small_table(),
        _rowing_boat(),
        _coat_on_hook(),
    ]
