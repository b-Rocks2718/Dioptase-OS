"""The great creature of the Drift: a 44-block whale of cloudstone and bone
swimming on its radius-75 orbit around the Mast. Walkable grassy back with
three wind-bent trees, sculpted face with glass-over-lantern eyes, eight
tethered ballast weights, and an enclosed 16x6x6 ribbed church cave holding
the third sun.
"""
import numpy as np
import worldkit as k
from .geo import sun_cluster

B = k.brick

# Centre sits on the r=75 orbit due south of the Mast, facing west (-x) so its
# face, eye, arched back and tail fluke present cleanly to Arrival, the Meadow
# and the Dock. Bounding box: x=94..137 (44), y=52..70 (19), z=188..202 (15).
X0, ZC, YC = 94, 195, 60
LENGTH, WIDTH, BODY_H = 44, 15, 12


def _interp_profile(dx, knots):
    """Linearly interpolate a piecewise profile over local nose-to-tail dx."""
    kx, kv = zip(*knots)
    return np.interp(dx, kx, kv)


def _hull(w):
    """Sculpt the whale's solid torso, sculpted head, pectoral fins, narrow
    peduncle and wide crescent tail fluke.
    """
    xs = np.arange(X0, X0 + LENGTH, dtype=np.float32)[:, None, None]
    zs = np.arange(ZC - 7, ZC + 8, dtype=np.float32)[None, :, None]
    ys = np.arange(52, 71, dtype=np.float32)[None, None, :]

    dx = xs - X0
    dz = zs - ZC
    adz = np.abs(dz)

    # Dorsal crest, ventral belly and lateral half-width from snout (0) to peduncle (36).
    y_top = _interp_profile(dx, [
        (0, 60.5), (1.5, 62.8), (4, 64.5), (8, 65.4), (16, 65.2),
        (22, 64.6), (25, 65.8), (27, 64.0), (31, 61.5), (35, 60.3), (43, 60.2),
    ])
    y_bot = _interp_profile(dx, [
        (0, 58.2), (2, 56.0), (5, 54.4), (10, 53.8), (19, 54.2),
        (25, 55.7), (30, 57.4), (34, 58.5), (37, 58.8), (43, 59.0),
    ])
    hw = _interp_profile(dx, [
        (0, 2.2), (2, 4.0), (5, 5.4), (9, 6.2), (18, 6.1),
        (24, 4.9), (29, 3.0), (33, 1.7), (36, 1.3), (38, 0.0),
    ])

    ymid = 0.5 * (y_top + y_bot)
    hy = np.maximum(0.6, 0.5 * (y_top - y_bot))

    # Superellipse cross-section: flattens the upper back gently for walking
    # while keeping a rounded whale barrel below. Narrow the dorsal hump ridge
    # around dx=24..26 so it reads as a true sculpted dorsal fin.
    yn = (ys - ymid) / hy
    zn = adz / np.maximum(0.5, hw)
    upper = ys >= ymid
    p_exp = np.where(upper, 2.4, 2.0)
    body = (dx <= 36.5) & ((np.abs(yn) ** p_exp + zn ** 2.2) <= 1.0)
    # Trim the dorsal hump (y > 64.8 around dx=23..27) into a crisp central fin.
    body &= ~((dx >= 23) & (dx <= 27) & (ys > 64.6) & (adz > 1.3))
    # Trim the very front upper forehead into a crisp blunt brow.
    body &= ~((dx < 1.2) & (ys > 61.8))

    # Sweeping pectoral flippers flaring down-and-back from the lower chest.
    fin_lead = 10.0 + 0.90 * np.maximum(0.0, adz - 3.8)
    fin_trail = 17.5 + 0.55 * np.maximum(0.0, adz - 3.8)
    fin_y = 55.2 - 0.35 * np.maximum(0.0, adz - 4.2)
    flippers = ((adz >= 4.0) & (adz <= 7.3) &
                (dx >= fin_lead) & (dx <= fin_trail) &
                (np.abs(ys - fin_y) <= np.where(adz > 6.2, 0.65, 1.1)))

    # Wide crescent tail fluke spanning the full 15-block width with a V-notch
    # and a graceful upward arch toward the tips so it reads clearly in profile.
    fluke_lead = 34.5 + 0.65 * adz
    fluke_trail = 39.2 + 0.58 * adz + 0.28 * np.maximum(0.0, adz - 2.0)
    fluke_trail = np.where(adz <= 1.6, 38.0 + 0.9 * adz, fluke_trail)
    fluke_y = 59.3 + 0.42 * adz
    fluke_thick = np.where(adz <= 2.5, 1.25, np.where(adz <= 5.5, 0.95, 0.7))
    fluke = ((dx >= fluke_lead) & (dx <= np.minimum(43.2, fluke_trail)) &
             (adz <= 7.3) & (np.abs(ys - fluke_y) <= fluke_thick))

    solid = body | flippers | fluke
    view = w.type[X0:X0 + LENGTH, ZC - 7:ZC + 8, 52:71]
    cloud = k.block("cloudstone")
    basalt = k.block("basalt")
    bone = k.block("bone")
    grass = k.block("windgrass")

    mat = np.full(view.shape, cloud, np.uint8)
    # Dark basalt ventral keel and brow ridge give sculptural shadow and a face.
    keel = solid & (ys <= y_bot + 1.4) & (dx >= 4) & (dx <= 33)
    mat[keel] = basalt
    # Serene curved mouth seam along the lower jaw (dx 0..9, y ~57..58).
    mouth_y = 58.2 - 0.14 * dx
    mouth = solid & (dx <= 9.5) & (np.abs(ys - mouth_y) <= 0.65) & (adz >= hw - 1.4)
    mat[mouth] = basalt
    # Pale bone lower jaw lip beneath the mouth line.
    jaw = solid & (dx <= 8.5) & (ys < mouth_y - 0.5) & (ys >= mouth_y - 1.8) & (adz >= hw - 1.5)
    mat[jaw] = bone
    # Exposed bone ribs curving up the flanks at intervals along the torso.
    rib_x = np.isin(dx.astype(int), (12, 16, 20, 24, 28))
    rib_band = solid & rib_x & (ys >= 56) & (ys <= 63) & (adz >= hw - 1.3)
    mat[rib_band] = bone
    # Pale bone leading/trailing accents on the tail fluke and flippers.
    mat[fluke & (dx >= fluke_trail - 1.2)] = bone
    mat[flippers & (adz >= 6.4)] = bone

    # Subtle glowing float flecks along the ventral keel explain how stone swims.
    ventral_float = solid & (ys <= y_bot + 1.1) & (adz <= 1.2) & np.isin(dx.astype(int), (9, 15, 21, 27))
    mat[ventral_float] = k.block("float")

    # Walkable windgrass meadow across the broad upper back (dx 7..25).
    is_top = solid & np.concatenate([~solid[:, :, 1:], np.ones(solid.shape[:2] + (1,), bool)], axis=2)
    back_grass = is_top & (dx >= 7) & (dx <= 26) & (ys >= 63) & (adz <= 4.6)
    mat[back_grass] = grass

    view[solid] = mat[solid]


def _face_and_eyes(w):
    """Carve recessed sockets under dark basalt brows and set one glowing
    glass-before-lantern eye on each side of the head.
    """
    # Sculpted dark brow ridge & cheekbone framing each eye at dx=6..7 (x=100..101).
    for sign in (-1, 1):
        ey_z = ZC + sign * 5   # outer flank face (190 north, 200 south)
        in_z = ZC + sign * 4   # lantern directly behind the glass
        # Brow overhang above the eye.
        B(w, (X0 + 5, 62, ey_z), (X0 + 8, 62, ey_z), "basalt")
        # Carve outer skin at eye socket so the recessed glass catches light cleanly.
        B(w, (X0 + 6, 60, ey_z + sign), (X0 + 7, 61, ey_z + sign), "air")
        # Glass before lantern (2 wide x 1 high eye).
        B(w, (X0 + 6, 60, ey_z), (X0 + 7, 60, ey_z), "glass")
        B(w, (X0 + 6, 60, in_z), (X0 + 7, 60, in_z), "lantern")
        # Cheekbone under eye.
        B(w, (X0 + 5, 59, ey_z), (X0 + 8, 59, ey_z), "cloudstone")
    # Recessed dark smile crease right at the prow (x=94..95) so the front face reads.
    B(w, (X0, 58, ZC - 2), (X0, 58, ZC + 2), "basalt")
    B(w, (X0, 57, ZC - 1), (X0, 57, ZC + 1), "bone")
    # Blowhole ridge on top of the forehead (x=101, y=65, z=195).
    B(w, (X0 + 7, 65, ZC), (X0 + 8, 65, ZC), "basalt")


def _trees_and_ballast(w):
    """Plant three small wind-bent trees on the whale's back and drive eight
    ballast blocks on short ropes into its back, flanks and belly.
    """
    # Four small wind-bent blossom trees staggered off the spine (two on the
    # forward shoulders flanking the stairheads, two mid/aft) so a clear 2-wide
    # grass path runs down the whale's back and every stretch has a nearby tree
    # to brace against during shakes.
    trees = [
        (X0 + 11, 65, ZC - 3, 3),  # front-north shoulder (x=105, top y=69)
        (X0 + 11, 65, ZC + 3, 3),  # front-south shoulder (x=105, top y=69)
        (X0 + 17, 65, ZC + 3, 4),  # mid-south            (x=111, top y=70)
        (X0 + 22, 64, ZC - 2, 3),  # aft-north            (x=116, top y=68)
    ]
    for tx, ty, tz, h in trees:
        B(w, (tx, ty + 1, tz), (tx, ty + h - 1, tz), "palewood")
        B(w, (tx + 1, ty + h - 1, tz), (tx + 1, ty + h, tz), "palewood")
        # Compact airy blossom crown leaning slightly east (tailward with wind).
        B(w, (tx, ty + h, tz - 1), (tx + 2, ty + h, tz + 1), "blossom")
        B(w, (tx + 1, ty + h + 1, tz), (tx + 2, ty + h + 1, tz), "blossom")
        B(w, (tx + 1, ty + h, tz), (tx + 1, ty + h, tz), "palewood")

    # Eight blocks of ballast on short ropes (2 back, 4 flanks, 2 belly), all
    # physically reachable while riding the whale:
    # 1. Back (2): on short ropework pins along the grassy meadow spine.
    for bx, bz in ((X0 + 15, ZC - 2), (X0 + 21, ZC + 1)):
        B(w, (bx, 66, bz), (bx, 66, bz), "ropework")
        B(w, (bx, 67, bz), (bx, 67, bz), "ballast")
    # 2. North & South flanks (4): 2-wide carved bone-rib flank galleries at
    #    y=60 (inner sheltered alcove iz=ZC+-5 under the upper hull + outer lip
    #    fz=ZC+-6 beside the tethered ballast), reached by 3-step rib stairs.
    for sign in (-1, 1):
        fz = ZC + sign * 6
        iz = ZC + sign * 5
        lo_z, hi_z = min(iz, fz), max(iz, fz)
        # Carved 4-step rib stair (y=64 -> 63 -> 62 -> 61 -> 60) with a 2-high
        # outer bone handrail (fz) so riders walk cleanly down and back up.
        for sx, sy in ((8, 64), (9, 63), (10, 62), (11, 61)):
            B(w, (X0 + sx, sy, iz), (X0 + sx, sy, iz), "bone")
            B(w, (X0 + sx, sy + 1, iz), (X0 + sx, sy + 4, iz), "air")
            B(w, (X0 + sx, sy, fz), (X0 + sx, sy + 2, fz), "bone")
        # Keep the landing at X0+8 flush with the inner back meadow (z=ZC+-4).
        B(w, (X0 + 8, 64, ZC + sign * 4), (X0 + 9, 64, ZC + sign * 4), "windgrass")
        B(w, (X0 + 8, 65, ZC + sign * 4), (X0 + 9, 68, ZC + sign * 4), "air")
        # 2-wide bone gallery floor (y=60) with 5-high headroom (y=61..65), aft bone stop at X0+24,
        # and an arching bone rib canopy at y=66 above the inner lane (iz, x=13..23) so descending
        # riders never clip their head on the stair entry and can tuck cleanly into shelter.
        B(w, (X0 + 12, 60, lo_z), (X0 + 23, 60, hi_z), "bone")
        B(w, (X0 + 12, 61, lo_z), (X0 + 23, 65, hi_z), "air")
        B(w, (X0 + 13, 66, iz), (X0 + 23, 66, iz), "bone")
        B(w, (X0 + 24, 60, lo_z), (X0 + 24, 63, hi_z), "bone")
        # Two flank ballast weights hanging directly under single ropework blocks
        # along the outer lip of the rib gallery (6-connected and reachable on foot).
        for bx in (X0 + 15, X0 + 22):
            B(w, (bx, 61, fz + sign), (bx, 61, fz + sign), "ropework")
            B(w, (bx, 60, fz + sign), (bx, 60, fz + sign), "ballast")
    # 3. Belly (2): hanging straight under the ventral keel at y=53, each held
    #    by a single visible ropework knot in a recessed 1x1 well (y=54) tucked
    #    against the front (X0+11) and aft (X0+23) nave bulkheads so cutting the
    #    rope drops the weight without opening a pitfall in the walking aisle.
    for bx in (X0 + 11, X0 + 23):
        B(w, (bx, 55, ZC), (bx, 55, ZC), "air")
        B(w, (bx, 54, ZC), (bx, 54, ZC), "ropework")
        B(w, (bx, 53, ZC), (bx, 53, ZC), "ballast")
        B(w, (bx, 52, ZC), (bx, 52, ZC), "air")


def _church_cave(w):
    """Carve an enclosed 16x6x6 rib-vaulted nave inside the whale's torso and
    seat the third sun in its centre. A faint crystal seam on the back hints
    where to dig in.
    """
    # Interior nave: x=104..119 (16 long), y=56..61 (6 high), z=192..198 (7 wide,
    # narrowed to 6 clear between side ribs).
    B(w, (X0 + 10, 56, ZC - 3), (X0 + 25, 61, ZC + 3), "air")
    # Paved stone floor aisle inside the belly (resting over solid belly hull y=54..55).
    B(w, (X0 + 10, 55, ZC - 3), (X0 + 25, 55, ZC + 3), "old_slab")
    B(w, (X0 + 10, 54, ZC - 2), (X0 + 25, 54, ZC + 2), "basalt")

    # Six arched bone cathedral ribs framing the nave every 3 blocks, plus a solid
    # aft bulkhead at X0+25 so the narrowing tail hull never opens a gap out the rear.
    for rx in (X0 + 11, X0 + 14, X0 + 17, X0 + 20, X0 + 23, X0 + 25):
        for s in (-1, 1):
            B(w, (rx, 56, ZC + s * 3), (rx, 60, ZC + s * 3), "bone")
            B(w, (rx, 61, ZC + s * 2), (rx, 61, ZC + s * 2), "bone")
        B(w, (rx, 62, ZC - 1), (rx, 62, ZC + 1), "bone")
    B(w, (X0 + 25, 55, ZC - 3), (X0 + 25, 62, ZC + 3), "cloudstone")

    # Ensure the nave stays enclosed on the back, with a bright 2x2 1-thick
    # crystal_white skylight pane at y=65 (x=X0+12..13, z=ZC..ZC+1) over an open
    # shaft flared slightly aft (x=X0+12..15, y=62..64) so riders dropping in
    # while the whale swims forward fall straight into the nave without snagging.
    B(w, (X0 + 10, 63, ZC - 2), (X0 + 25, 64, ZC + 2), "cloudstone")
    B(w, (X0 + 12, 62, ZC), (X0 + 15, 64, ZC + 1), "air")
    B(w, (X0 + 12, 65, ZC), (X0 + 13, 65, ZC + 1), "crystal_white")
    # 1-block-per-step bone choir stair rising along the north aisle to the hatch.
    for step_i, (sx, sy, sz) in enumerate((
        (10, 56, ZC - 2), (11, 57, ZC - 2), (12, 58, ZC - 2),
        (13, 59, ZC - 2), (14, 60, ZC - 2), (14, 61, ZC - 1),
        (13, 62, ZC - 1), (12, 63, ZC - 1),
    )):
        B(w, (X0 + sx, 56, sz), (X0 + sx, sy, sz), "bone")
        B(w, (X0 + sx, sy + 1, sz), (X0 + sx, min(64, sy + 3), sz), "air")

    # Sun 3 seated on a centered 3x1x3 stone plinth in the middle of the nave,
    # leaving clean 1-wide north (z=ZC-2) and south (z=ZC+2) aisles past it to the aft belly rope.
    cx = X0 + 18   # x = 112
    B(w, (cx - 1, 56, ZC - 1), (cx + 1, 56, ZC + 1), "cloudstone")
    for dx_f, dz_f in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
        B(w, (cx + dx_f, 56, ZC + dz_f), (cx + dx_f, 56, ZC + dz_f), "float")
    sun_cluster(w, (cx, 57, ZC), region=3, mark=True)


def build(w):
    """Build the Whale of Stone in clear air and register its body mark."""
    # Guarantee a full 1-block shell of air all around the whale's bounding box.
    B(w, (X0 - 1, 51, ZC - 8), (X0 + LENGTH, 71, ZC + 8), "air")
    _hull(w)
    _face_and_eyes(w)
    _church_cave(w)
    _trees_and_ballast(w)
    # Register as dynamic body kind=1 (the whale).
    w.mark("body", X0 + LENGTH / 2.0, 61.5, ZC + 0.5, yaw=180,
           w=LENGTH, h=19, d=WIDTH, kind=1)
