"""Nineteen additional world props, craft tools, keepsakes, and nursery items (16 vpm).

Adds bellows, anvil, tongs, telescope, drawing_board, music_stand,
rocking_horse, building_blocks, doll, clapper, reel_of_string, glass_float,
chest, sack, seed_basket, books_heap, cup, candle, and broom.
"""
import math
import numpy as np
import vox

WOOD_LIGHT = (0.64, 0.46, 0.26)
WOOD_MID = (0.48, 0.31, 0.17)
WOOD_DARK = (0.30, 0.19, 0.10)
IRON_DARK = (0.18, 0.20, 0.24)
IRON_MID = (0.36, 0.38, 0.44)
BRASS = (0.78, 0.60, 0.22)
LEATHER = (0.38, 0.22, 0.14)
PAPER = (0.90, 0.88, 0.80)
BURLAP = (0.66, 0.56, 0.38)
BURLAP_DARK = (0.48, 0.38, 0.24)


def _bellows():
    """Smithy leather-and-wood bellows with forged iron nozzle (open and squeezed)."""
    poses = []
    for spread in (22.0, 6.0):
        c = vox.Canvas(14, 22, 16)
        cy = 6.5
        # Forged iron blast nozzle projecting forward (+z).
        c.cone((0.0, cy, 4.0), (0.0, cy, 10.2), 1.9, 0.75, IRON_MID)
        # Pleated leather air chamber between hinged wooden paddles.
        top_r = vox.rot_matrix(pitch=-spread)
        bot_r = vox.rot_matrix(pitch=spread)
        c.ellipsoid((0.0, cy, -0.8), (4.2, 1.4 + spread * 0.12, 4.8), LEATHER)
        # Hinged wooden paddles and twin grip handles extending backward (-z).
        for rot, off_y in ((top_r, 1.6), (bot_r, -1.6)):
            piv = np.array([0.0, cy, 3.8], dtype=np.float32)
            p_ctr = piv + rot @ np.array([0.0, off_y, -4.6])
            c.round_box(p_ctr, (4.4, 0.75, 4.6), 0.3, WOOD_MID, rot=rot)
            h0 = piv + rot @ np.array([0.0, off_y, -8.8])
            h1 = piv + rot @ np.array([0.0, off_y, -12.6])
            c.capsule(h0, h1, 0.85, 0.78, WOOD_DARK)
        c.fill_interior(LEATHER)
        c.ground()
        poses.append(c)
    return vox.ModelDef("bellows", 16, [("open", [poses[0]]), ("squeeze", [poses[1]])])


def _anvil():
    """Heavy horned forged-iron smithy anvil seated on a banded timber stump."""
    c = vox.Canvas(14, 24, 18)
    # Sturdy timber base block bound with iron hoops.
    c.cylinder((0.0, 0.0, 0.0), (0.0, 8.2, 0.0), 5.4, WOOD_DARK)
    c.paint_height(1.8, 3.0, IRON_DARK)
    c.paint_height(6.0, 7.2, IRON_DARK)
    # Anvil waist, broad flat face, tapered conical horn (+z), and square heel (-z).
    c.round_box((0.0, 9.2, 0.0), (4.6, 1.2, 6.2), 0.3, IRON_DARK)
    c.round_box((0.0, 11.4, 0.0), (3.0, 1.6, 4.2), 0.3, IRON_DARK)
    c.round_box((0.0, 14.4, -1.0), (4.2, 1.8, 6.0), 0.35, IRON_MID)
    # Pointed conical horn projecting forward along +z.
    c.cone((0.0, 14.2, 4.2), (0.0, 14.8, 11.2), 2.4, 0.65, IRON_MID)
    # Square hardy heel projecting aft along -z.
    c.round_box((0.0, 14.8, -8.0), (2.4, 1.3, 2.2), 0.25, IRON_MID)
    c.fill_interior(IRON_DARK)
    c.ground()
    return vox.ModelDef("anvil", 16, [("idle", [c])])


def _tongs():
    """Long forged-iron blacksmith tongs with curved gripping jaws."""
    c = vox.Canvas(10, 22, 6)
    cy = 2.0
    for sgn in (-1.0, 1.0):
        # Long forged reins converging at the rivet pivot, then flaring into curved jaws.
        c.capsule((sgn * 2.2, cy, -9.5), (sgn * 0.4, cy, 2.5), 0.72, 0.72, IRON_DARK)
        c.capsule((sgn * 0.4, cy, 2.5), (sgn * 1.9, cy, 6.5), 0.85, 0.75, IRON_MID)
        c.capsule((sgn * 1.9, cy, 6.5), (sgn * 0.8, cy, 9.2), 0.75, 0.68, IRON_MID)
    c.ellipsoid((0.0, cy, 2.5), (1.3, 1.0, 1.3), BRASS)
    c.ground()
    return vox.ModelDef("tongs", 16, [("idle", [c])])


def _telescope():
    """Brass-and-mahogany refracting telescope angled skyward on a wooden tripod."""
    c = vox.Canvas(18, 22, 26)
    piv = np.array([0.0, 14.5, 0.0], dtype=np.float32)
    # Three splayed wooden tripod legs with brass ferrules.
    for i in range(3):
        a = math.radians(i * 120.0 + 30.0)
        ft = np.array([6.6 * math.cos(a), 0.6, 6.6 * math.sin(a)], dtype=np.float32)
        c.capsule(ft, piv, 0.85, 0.82, WOOD_DARK)
    c.ellipsoid(piv, (1.8, 1.6, 1.8), BRASS)
    # Tapered brass optical tube pitched upward 32 degrees toward +z.
    rot = vox.rot_matrix(pitch=-32.0)
    eye_end = piv + rot @ np.array([0.0, 2.2, -7.8])
    obj_end = piv + rot @ np.array([0.0, 2.2, 9.6])
    c.cone(eye_end, obj_end, 1.25, 2.6, BRASS)
    c.cone(piv + rot @ np.array([0.0, 2.2, -3.0]), piv + rot @ np.array([0.0, 2.2, 4.5]), 1.9, 2.35, WOOD_MID)
    # Gleaming pale blue glass objective lens at the skyward mouth.
    c.ellipsoid(obj_end, (2.1, 2.1, 0.8), (0.64, 0.86, 0.96), rot=rot)
    c.ground()
    return vox.ModelDef("telescope", 16, [("idle", [c])])


def _drawing_board():
    """Tilted drafting table with pinned cream parchment sheet and wooden T-square."""
    c = vox.Canvas(20, 18, 20)
    # A-frame trestle legs and cross-bar.
    for sx in (-6.8, 6.8):
        c.capsule((sx, 0.6, -5.2), (sx, 14.2, -1.5), 0.95, 0.90, WOOD_DARK)
        c.capsule((sx, 0.6, 5.2), (sx, 12.2, 1.5), 0.95, 0.90, WOOD_DARK)
    c.capsule((-6.8, 5.0, 0.0), (6.8, 5.0, 0.0), 0.85, 0.85, WOOD_MID)
    # Tilted drawing board slab + pinned pale blueprint parchment + T-square.
    rot = vox.rot_matrix(pitch=26.0)
    ctr = np.array([0.0, 13.8, 0.0], dtype=np.float32)
    c.round_box(ctr, (8.6, 0.9, 6.4), 0.25, WOOD_LIGHT, rot=rot)
    c.round_box(ctr + rot @ np.array([-0.4, 0.95, 0.0]), (6.8, 0.45, 5.0), 0.1, PAPER, rot=rot)
    # T-square bar resting across the parchment.
    c.capsule(ctr + rot @ np.array([-7.2, 1.35, 1.2]), ctr + rot @ np.array([5.8, 1.35, 1.2]), 0.55, 0.55, WOOD_DARK)
    c.ground()
    return vox.ModelDef("drawing_board", 16, [("idle", [c])])


def _music_stand():
    """Slender iron tripod music stand holding open cream sheet music."""
    c = vox.Canvas(14, 12, 24)
    for i in range(3):
        a = math.radians(i * 120.0 + 30.0)
        c.capsule((4.2 * math.cos(a), 0.6, 4.2 * math.sin(a)), (0.0, 3.8, 0.0), 0.80, 0.78, IRON_DARK)
    c.capsule((0.0, 3.4, 0.0), (0.0, 17.6, 0.0), 0.80, 0.75, IRON_MID)
    # Tilted wooden desk ledge + open double-page sheet music.
    rot = vox.rot_matrix(pitch=34.0)
    ctr = np.array([0.0, 18.8, 0.4], dtype=np.float32)
    c.round_box(ctr, (5.4, 0.65, 3.6), 0.2, WOOD_DARK, rot=rot)
    # Open left & right pages with dark musical staff bars.
    pm = c.round_box(ctr + rot @ np.array([0.0, 0.75, 0.2]), (4.8, 0.45, 3.1), 0.1, PAPER, rot=rot)
    c.paint_band("x", -0.4, 0.4, (0.58, 0.56, 0.50), mask=pm)
    c.ground()
    return vox.ModelDef("music_stand", 16, [("idle", [c])])


def _rocking_horse():
    """Carved painted wooden nursery rocking horse on curved timber rockers (3 rock poses)."""
    poses = []
    for tilt in (-14.0, 0.0, 14.0):
        c = vox.Canvas(14, 26, 20)
        rot = vox.rot_matrix(pitch=tilt)
        piv = np.array([0.0, 6.0, 0.0], dtype=np.float32)

        def w(x, y, z):
            return piv + rot @ np.array([x, y, z], dtype=np.float32)

        # Two long curved wooden rockers joined by end crossbars.
        for sx in (-3.4, 3.4):
            r_pts = [w(sx, -4.4 + 0.025 * z * z, z) for z in (-10.0, -5.0, 0.0, 5.0, 10.0)]
            for i in range(4):
                c.capsule(r_pts[i], r_pts[i + 1], 0.85, 0.85, WOOD_DARK)
        c.capsule(w(-3.4, -2.2, -9.2), w(3.4, -2.2, -9.2), 0.72, 0.72, WOOD_MID)
        c.capsule(w(-3.4, -2.2, 9.2), w(3.4, -2.2, 9.2), 0.72, 0.72, WOOD_MID)

        # Carved cream-painted horse body, splayed legs, red saddle, neck, head, and tail.
        cream = (0.88, 0.84, 0.76)
        red = (0.72, 0.22, 0.20)
        mane = (0.44, 0.28, 0.16)
        for sx in (-2.4, 2.4):
            c.capsule(w(sx, 2.8, 3.4), w(sx * 1.35, -3.5, 6.0), 1.0, 0.85, cream)
            c.capsule(w(sx, 2.8, -3.6), w(sx * 1.35, -3.5, -6.2), 1.0, 0.85, cream)
        c.capsule(w(0.0, 3.4, -4.4), w(0.0, 3.6, 4.2), 2.5, 2.6, cream)
        c.round_box(w(0.0, 5.2, -0.2), (2.7, 1.0, 2.4), 0.4, red, rot=rot)
        # Neck & head projecting up-forward (+z), plus flowing mane & tail.
        c.capsule(w(0.0, 4.4, 3.8), w(0.0, 9.2, 6.2), 1.9, 1.4, cream)
        c.capsule(w(0.0, 9.2, 6.2), w(0.0, 8.2, 9.6), 1.6, 1.05, cream)
        c.capsule(w(0.0, 5.6, 2.6), w(0.0, 10.0, 5.0), 0.9, 0.8, mane)
        c.capsule(w(0.0, 3.8, -5.6), w(0.0, 1.2, -8.8), 1.1, 0.65, mane)
        c.fill_interior(cream)
        c.ground()
        poses.append(c)
    return vox.ModelDef("rocking_horse", 16, [("rock", poses)])


def _building_blocks():
    """Playful stacked nursery wooden blocks in four geode colours."""
    c = vox.Canvas(14, 14, 14)
    # Three base cubes + one angled top cube + triangular roof prism.
    c.round_box((-2.6, 2.2, 0.6), (2.2, 2.2, 2.2), 0.35, (0.76, 0.24, 0.22))
    c.round_box((2.4, 2.2, -0.4), (2.2, 2.2, 2.2), 0.35, (0.20, 0.46, 0.72))
    c.round_box((0.0, 2.2, -4.4), (2.0, 2.0, 2.0), 0.35, (0.86, 0.70, 0.22))
    c.round_box((-0.2, 6.6, 0.2), (2.1, 2.1, 2.1), 0.35, (0.20, 0.60, 0.38), rot=vox.rot_matrix(yaw=18.0))
    c.cone((-0.2, 8.8, 0.2), (-0.2, 12.6, 0.2), 2.5, 0.45, (0.62, 0.38, 0.76))
    c.ground()
    return vox.ModelDef("building_blocks", 16, [("idle", [c])])


def _doll():
    """Small handmade seated cloth nursery rag doll with button eyes and stitched coat."""
    c = vox.Canvas(10, 10, 12)
    cloth = (0.86, 0.78, 0.68)
    dress = (0.76, 0.44, 0.54)
    yarn = (0.48, 0.30, 0.16)
    c.cone((0.0, 0.4, 0.0), (0.0, 6.2, 0.0), 2.8, 1.6, dress)
    c.ellipsoid((0.0, 8.2, 0.0), (2.1, 2.1, 2.0), cloth)
    # Yarn hair tufts & two tiny dark button eyes.
    c.ellipsoid((0.0, 9.2, -0.5), (2.2, 1.4, 1.8), yarn)
    c.put(-0.8, 8.2, 1.9, IRON_DARK)
    c.put(0.8, 8.2, 1.9, IRON_DARK)
    # Floppy stuffed arms & seated legs sticking forward.
    for sgn in (-1.0, 1.0):
        c.capsule((sgn * 1.6, 5.4, 0.0), (sgn * 3.6, 3.2, 1.2), 0.85, 0.72, cloth)
        c.capsule((sgn * 1.2, 1.2, 1.4), (sgn * 1.8, 1.0, 4.2), 0.90, 0.78, cloth)
    c.fill_interior(dress)
    c.ground()
    return vox.ModelDef("doll", 16, [("idle", [c])])


def _clapper():
    """Felt-wrapped wooden bell striker mallet of the Hush."""
    c = vox.Canvas(10, 18, 8)
    cy = 2.6
    # Turned dark timber shaft + plump ivory-felt padded striking head.
    c.capsule((0.0, cy, -7.5), (0.0, cy, 4.5), 0.85, 0.80, WOOD_DARK)
    c.ellipsoid((0.0, cy, 5.5), (2.4, 2.4, 2.6), (0.88, 0.86, 0.82))
    c.paint_band("z", 4.6, 6.2, (0.52, 0.34, 0.64))
    c.ground()
    return vox.ModelDef("clapper", 16, [("idle", [c])])


def _reel_of_string():
    """Wooden kite-string spool wound thick with pale twine (keepsake 3)."""
    c = vox.Canvas(10, 10, 11)
    c.cylinder((0.0, 0.0, 0.0), (0.0, 1.5, 0.0), 3.8, WOOD_MID)
    c.cylinder((0.0, 8.0, 0.0), (0.0, 9.5, 0.0), 3.8, WOOD_MID)
    # Thick pale wound twine cylinder + loose trailing string tail.
    c.cylinder((0.0, 1.5, 0.0), (0.0, 8.0, 0.0), 2.9, (0.86, 0.82, 0.72))
    c.paint_height(3.0, 6.5, (0.76, 0.70, 0.58), mask=c.filled & ((c.gy.astype(np.int32) % 2) == 0))
    c.capsule((2.6, 2.4, 1.0), (4.2, 0.8, 3.8), 0.65, 0.58, (0.88, 0.84, 0.74))
    c.fill_interior()
    c.ground()
    return vox.ModelDef("reel_of_string", 16, [("idle", [c])])


def _glass_float():
    """Rope-netted glowing blue-teal fisherman's glass buoy (keepsake 2)."""
    c = vox.Canvas(12, 12, 12)
    m = c.ellipsoid((0.0, 4.4, 0.0), (4.2, 4.2, 4.2), (0.34, 0.78, 0.94), glow=vox.GLOW_OWN)
    c.ellipsoid((0.0, 4.6, 0.0), (2.2, 2.2, 2.2), (0.80, 0.96, 1.00), glow=vox.GLOW_OWN)
    # Woven hemp rope net bands crisscrossing the glass sphere (ordinary non-glow).
    c.torus((0.0, 4.4, 0.0), 4.2, 0.62, BURLAP_DARK)
    c.torus((0.0, 4.4, 0.0), 4.2, 0.62, BURLAP_DARK, rot=vox.rot_matrix(pitch=90.0))
    c.torus((0.0, 4.4, 0.0), 4.2, 0.62, BURLAP_DARK, rot=vox.rot_matrix(roll=90.0))
    c.ground()
    return vox.ModelDef("glass_float", 16, [("idle", [c])])


def _chest():
    """Iron-strapped wooden storage chest: closed and lid-open poses."""
    poses = []
    for is_open in (False, True):
        c = vox.Canvas(18, 16, 16)
        # Lower chest box with forged iron corner straps and brass lock plate.
        bm = c.round_box((0.0, 3.4, 0.0), (7.0, 3.4, 4.8), 0.35, WOOD_MID)
        c.paint_band("x", -7.2, -5.6, IRON_DARK, mask=bm)
        c.paint_band("x", 5.6, 7.2, IRON_DARK, mask=bm)
        c.round_box((0.0, 5.8, 4.8), (1.3, 1.3, 0.6), 0.2, BRASS)
        if is_open:
            # Carve open hollow interior and hinge domed lid back 68 degrees.
            c.carve_sdf(vox.sd_round_box(c.gx, c.gy, c.gz, (0.0, 4.8, 0.0), (5.6, 2.4, 3.6), 0.2))
            lrot = vox.rot_matrix(pitch=-68.0)
            hinge = np.array([0.0, 6.8, -4.6], dtype=np.float32)
            lctr = hinge + lrot @ np.array([0.0, 1.4, 4.6])
            lm = c.round_box(lctr, (7.0, 1.5, 4.8), 0.6, WOOD_LIGHT, rot=lrot)
            c.paint_band("x", -7.2, -5.6, IRON_DARK, mask=lm)
            c.paint_band("x", 5.6, 7.2, IRON_DARK, mask=lm)
        else:
            lm = c.round_box((0.0, 7.8, 0.0), (7.0, 1.7, 4.8), 0.7, WOOD_LIGHT)
            c.paint_band("x", -7.2, -5.6, IRON_DARK, mask=lm)
            c.paint_band("x", 5.6, 7.2, IRON_DARK, mask=lm)
        c.ground()
        poses.append(c)
    return vox.ModelDef("chest", 16, [("closed", [poses[0]]), ("open", [poses[1]])])


def _sack():
    """Plump tied burlap sack of soil or grain with cinched neck ruff."""
    c = vox.Canvas(12, 12, 14)
    s = c.sdf()
    s.ellipsoid((0.0, 4.2, 0.0), (4.6, 4.4, 4.4))
    s.cone((0.0, 7.6, 0.0), (0.0, 10.6, 0.0), 2.2, 3.2, k=0.8)
    m = c.fill_sdf(s, BURLAP)
    c.paint_height(0.0, 2.2, BURLAP_DARK, mask=m)
    # Cord tied tightly around the pinched neck.
    c.torus((0.0, 8.2, 0.0), 2.3, 0.62, WOOD_DARK)
    c.fill_interior(BURLAP_DARK)
    c.ground()
    return vox.ModelDef("sack", 16, [("idle", [c])])


def _seed_basket():
    """Woven wicker basket heaped with plump glowing Underwood seeds."""
    c = vox.Canvas(14, 14, 14)
    # Tapered woven wicker bowl + arched handle.
    bm = c.cone((0.0, 0.0, 0.0), (0.0, 6.2, 0.0), 3.8, 5.2, BURLAP)
    c.paint_mask(bm & ((c.gy.astype(np.int32) % 2) == 0), BURLAP_DARK)
    c.torus((0.0, 6.4, 0.0), 4.9, 0.75, WOOD_MID, rot=vox.rot_matrix(pitch=90.0))
    # Heap of plump seeds with glowing pale-green sprout tips.
    c.ellipsoid((0.0, 6.2, 0.0), (4.2, 2.0, 4.2), (0.34, 0.24, 0.14))
    for sx, sy, sz in ((-1.8, 7.4, 1.0), (1.6, 7.6, -1.2), (0.0, 8.2, 0.4), (-1.0, 7.5, -1.6), (1.8, 7.2, 1.4)):
        c.ellipsoid((sx, sy, sz), (1.1, 1.1, 1.1), (0.64, 0.52, 0.32))
        c.put(sx, sy + 1.0, sz, (0.58, 1.00, 0.72), glow=vox.GLOW_OWN)
    c.fill_interior(WOOD_DARK)
    c.ground()
    return vox.ModelDef("seed_basket", 16, [("idle", [c])])


def _books_heap():
    """Crooked stacked heap of four coloured leather-bound books."""
    c = vox.Canvas(14, 14, 10)
    books = [
        ((0.0, 1.0, 0.0), (4.4, 1.0, 3.2), 6.0, (0.54, 0.16, 0.18)),
        ((-0.4, 3.0, 0.2), (4.2, 1.0, 3.0), -14.0, (0.16, 0.34, 0.56)),
        ((0.5, 5.0, -0.3), (3.9, 0.95, 2.8), 22.0, (0.18, 0.46, 0.30)),
        ((0.0, 6.9, 0.1), (3.5, 0.9, 2.5), -6.0, (0.52, 0.34, 0.60)),
    ]
    for pos, hsz, yaw, col in books:
        r = vox.rot_matrix(yaw=yaw)
        m = c.round_box(pos, hsz, 0.2, col, rot=r)
        # Cream paper page edges peeking along three sides.
        c.round_box(np.array(pos, dtype=np.float32) + r @ np.array([0.4, 0.0, 0.2]),
                    (hsz[0] - 0.5, hsz[1] - 0.35, hsz[2] - 0.4), 0.1, PAPER, rot=r)
    c.ground()
    return vox.ModelDef("books_heap", 16, [("idle", [c])])


def _cup():
    """Small glazed stoneware mug with side ear handle."""
    c = vox.Canvas(8, 8, 8)
    s = c.sdf()
    s.cylinder((0.0, 0.0, 0.0), (0.0, 5.2, 0.0), 2.2)
    s.cylinder((0.0, 1.2, 0.0), (0.0, 6.0, 0.0), 1.4, op="sub")
    m = c.fill_sdf(s, (0.64, 0.60, 0.52))
    c.paint_height(3.6, 5.4, (0.28, 0.50, 0.56), mask=m)
    c.torus((2.4, 2.7, 0.0), 1.2, 0.55, (0.64, 0.60, 0.52), rot=vox.rot_matrix(pitch=90.0))
    c.ground()
    return vox.ModelDef("cup", 16, [("idle", [c])])


def _candle():
    """Ivory wax stub in a small brass saucer: dark and lit with flickering flame."""
    poses = []
    for lit in (False, True):
        c = vox.Canvas(8, 8, 12)
        c.cone((0.0, 0.0, 0.0), (0.0, 1.4, 0.0), 3.0, 3.3, BRASS)
        c.cylinder((0.0, 1.2, 0.0), (0.0, 6.4, 0.0), 1.45, (0.92, 0.88, 0.78))
        c.put(0.0, 6.8, 0.0, IRON_DARK)
        if lit:
            c.cone((0.0, 7.0, 0.0), (0.0, 10.2, 0.0), 1.05, 0.35, (1.00, 0.84, 0.34), glow=vox.GLOW_OWN)
            c.put(0.0, 7.8, 0.0, (1.00, 0.98, 0.86), glow=vox.GLOW_OWN)
        c.ground()
        poses.append(c)
    return vox.ModelDef("candle", 16, [("dark", [poses[0]]), ("lit", [poses[1]])])


def _broom():
    """Long ash broomstick with bound golden straw bristles."""
    c = vox.Canvas(10, 8, 28)
    # Flared straw bristle fan at bottom + cord binding + tall wooden handle.
    bm = c.cone((0.0, 0.0, 0.0), (0.0, 7.4, 0.0), 3.8, 1.4, (0.78, 0.66, 0.32))
    c.paint_height(0.0, 1.5, (0.60, 0.48, 0.22), mask=bm)
    c.cylinder((0.0, 5.2, 0.0), (0.0, 6.4, 0.0), 2.1, (0.56, 0.24, 0.16))
    c.capsule((0.0, 6.5, 0.0), (0.0, 26.5, 0.0), 0.85, 0.80, WOOD_MID)
    c.ground()
    return vox.ModelDef("broom", 16, [("idle", [c])])


def build():
    """Return all 19 additional prop ModelDefs."""
    return [
        _bellows(),
        _anvil(),
        _tongs(),
        _telescope(),
        _drawing_board(),
        _music_stand(),
        _rocking_horse(),
        _building_blocks(),
        _doll(),
        _clapper(),
        _reel_of_string(),
        _glass_float(),
        _chest(),
        _sack(),
        _seed_basket(),
        _books_heap(),
        _cup(),
        _candle(),
        _broom(),
    ]
