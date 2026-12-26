"""The Meadow: a wide morning hillside outside under an open blue sky.

From north to south: a weathered rocky escarpment with the narrow dark crack
where the tunnel opens (signal 80 at 120, 41, 82), a gentle sunlit slope of
long grass and hundreds of white flowers descending to a winding mountain
brook with a small footbridge, a handful of framing spring trees, and far
jagged peaks across the southern horizon with melting patches of snow.
"""
import numpy as np
import worldkit as k

B = k.brick
X = k.X[:, :, 0]
Z = k.Z[:, :, 0]

# Brook centreline curving smoothly west-to-east across the lower meadow.
BROOK_PTS = [
    (28, 126), (56, 128), (86, 134), (118, 132),
    (148, 128), (178, 136), (212, 142),
]

SECTIONS = [((120, 0), (120, 239)), ((0, 112), (239, 112))]
VIEWS = [
    (120, 42, 86, 90, -4),     # Looking out from the rock crack over meadow & peaks
    (120, 38, 120, 270, 6),    # Looking back from the brook toward the crack
    (96, 40, 108, 45, -2),     # Diagonal sweep across flowers, brook & east peak
    (148, 39, 114, 140, -4),   # Diagonal sweep across bridge, trees & west peak
    (120, 44, 158, 270, 0),    # From southern knoll looking across the whole valley
    (82, 46, 96, 70, -6),      # Wide establishing vista of hillside & mountains
]


def _dist(x0, z0):
    return np.hypot(X - x0, Z - z0)


def _brook_curve(x):
    """Smooth z coordinate of the brook as a function of x."""
    return 132.0 + 4.8 * np.sin((x - 40.0) * 0.042) + 2.4 * np.cos((x - 95.0) * 0.021)


def _terrain(w):
    """Sculpt the rocky north escarpment, broad rolling sunlit meadow, shallow
    brook bed, southern grassy knoll, and far jagged snow-patched peaks.
    """
    n_big = k.noise(X, Z, scale=54, octaves=3, seed=701)
    n_med = k.noise(X, Z, scale=22, octaves=3, seed=709)
    n_fine = k.noise(X, Z, scale=9, octaves=2, seed=719)

    # Gentle valley floor: slopes from y=41 near the north crack (z=84) down to
    # y=33 around the brook (z=132), then rises gently to a sunny knoll (z=156).
    base = 35.5 + 3.2 * n_big + 1.1 * n_med
    north_rise = np.clip((92.0 - Z) / 28.0, 0.0, 1.0) ** 1.35 * 14.0
    # North rock cliff wall rising steeply behind the crack (z < 76).
    escarp = np.clip((76.0 - Z) / 22.0, 0.0, 1.0) ** 1.2 * 28.0
    # Soft amphitheatre shoulders framing east and west edges of the meadow.
    side_bowl = np.clip((np.abs(X - 120.0) - 52.0) / 56.0, 0.0, 1.0) ** 1.6 * 22.0
    # Gentle sunny rise south of the brook, kept low so the snowy peaks rise behind it.
    knoll = np.exp(-(((X - 120.0) / 58.0) ** 2 + ((Z - 160.0) / 22.0) ** 2)) * 2.8

    h = base + north_rise + escarp + side_bowl + knoll

    # Keep the amphitheatre apron directly in front of the rock crack (120, 82..120)
    # broad, gentle, and easy to walk on (y=41 sloping smoothly to y=35).
    apron = np.exp(-(((X - 120.0) / 36.0) ** 2 + ((Z - 98.0) / 20.0) ** 2))
    apron_target = 40.5 - (Z - 82.0) * 0.16 + 0.9 * n_med
    h = h * (1.0 - apron * 0.85) + apron_target * (apron * 0.85)

    # Carve the shallow brook bed smoothly down to y = 31 (water at y = 32).
    bz = _brook_curve(X)
    bdist = np.abs(Z - bz)
    brook_t = np.clip(1.0 - bdist / 9.5, 0.0, 1.0) ** 1.8
    h = h * (1.0 - brook_t) + (30.5 + 0.6 * n_fine) * brook_t

    # --- Far mountains across the southern horizon (z = 166..238) ---
    # Three distinct peaks + jagged ridge crests with melting spring snow.
    peaks = [
        (58.0, 208.0, 46.0, 30.0, 68.0),   # West snow peak
        (124.0, 214.0, 56.0, 34.0, 82.0),  # Central grand peak
        (190.0, 204.0, 48.0, 30.0, 72.0),  # East snow peak
        (90.0, 196.0, 34.0, 24.0, 42.0),   # Mid-west foothill saddle
        (160.0, 194.0, 36.0, 24.0, 44.0),  # Mid-east foothill saddle
        (24.0, 174.0, 32.0, 34.0, 38.0),   # Far west shoulder
        (216.0, 170.0, 32.0, 34.0, 40.0),  # Far east shoulder
    ]
    mtn = np.zeros_like(h)
    for px, pz, rx, rz, ph in peaks:
        d = np.hypot((X - px) / rx, (Z - pz) / rz)
        # Sharp Alpine ridge profile modulated by ridged noise.
        cone = np.clip(1.0 - d, 0.0, 1.0) ** 1.35
        ridge = 1.0 - np.abs(n_med) * 0.42
        mtn = np.maximum(mtn, cone * ph * ridge + cone * 5.0 * n_fine)
    # Keep mountain curtain rising cleanly behind z=174.
    south_mask = np.clip((Z - 168.0) / 24.0, 0.0, 1.0)
    h = h + mtn * (0.35 + 0.65 * south_mask)
    h = np.clip(np.rint(h), 24, 114).astype(int)

    # Fill solid stone base and natural geological cover.
    w.fill(k.Y <= h[..., None], "stone")
    u, v = np.indices(h.shape)
    slope = np.hypot(np.gradient(h.astype(float), axis=0), np.gradient(h.astype(float), axis=1))

    # Subsurface dirt under grass, bare cliff/stone on steep faces and mountain peaks.
    for depth in (2, 1, 0):
        mat = np.full(h.shape, k.block("dirt" if depth else "grass"), dtype=np.uint8)
        # Steep rock escarpment & high mountain crags.
        rocky = (slope > 1.35) | (h >= 60) | (Z < 76)
        mat = np.where(rocky, k.block("cliff" if depth == 0 else "stone"), mat)
        # Patchy melting spring snow on high peaks and shadowed north-facing gullies.
        if depth == 0:
            snow_line = 68.0 + 6.5 * n_med + 4.0 * n_fine - np.clip((Z - 180.0) * 0.14, 0.0, 6.0)
            snow_patch = (h >= snow_line) & (Z > 164) & (slope < 2.3)
            # Lingering snow tongues in mountain gullies down to y=60.
            gully = (h >= 60) & (Z > 176) & (n_med < -0.18) & (slope < 2.0)
            mat = np.where(snow_patch | gully, k.block("snow"), mat)
            # Sandy/pebble brook banks.
            bank = (bdist < 4.8) & (h <= 33)
            mat = np.where(bank, k.block("sand"), mat)
            # Lush moss and swaying windgrass patches across the sunlit hillside.
            meadow_ok = (~rocky) & (bdist >= 4.5) & (h >= 33) & (h <= 52) & (Z >= 82) & (Z <= 176)
            wg = meadow_ok & (n_fine > 0.24) & (n_big > -0.15)
            mat = np.where(wg, k.block("windgrass"), mat)
            moss_p = meadow_ok & (n_med < -0.30) & (bdist < 11.0)
            mat = np.where(moss_p, k.block("moss"), mat)
        w.type[u, v, h - depth] = mat

    # Fill the brook cleanly up to y = 32 (crystal-clear shallow water).
    water_mask = (k.Y <= 32) & (k.Y > h[..., None]) & (bdist[..., None] < 6.0)
    w.fill(water_mask, "water")

    # Bedrock floor seal.
    w.type[:, :, :3] = k.block("rind_black")
    return h


def _crack_and_bridge(w, h):
    """Carve the narrow rock crack where they emerged from the geode on the
    north hillside (120, 41, 80) and build a small weathered timber footbridge
    over the brook.
    """
    # Rugged, asymmetrical cliff outcrop framing the narrow vertical crack at (120, 41, 78..83).
    brow = k.warp(k.ellipsoid((121, 47, 74), (15.0, 9.5, 8.5)), lambda x, y, z: k.noise(x, z, scale=11, octaves=2, seed=733), 3.2)
    west_crag = k.warp(k.ellipsoid((111, 45, 78), (7.5, 6.5, 5.5)), lambda x, y, z: k.noise(x, z, scale=9, octaves=2, seed=739), 2.5)
    east_crag = k.warp(k.ellipsoid((129, 43, 79), (6.5, 5.2, 5.0)), lambda x, y, z: k.noise(x, z, scale=9, octaves=2, seed=743), 2.3)
    w.fill(k.union(brow, west_crag, east_crag), "cliff")
    w.fill(k.top_faces(w) & (w.type == k.block("cliff")) & (k.Y >= 47) & (k.Z >= 68) & (k.Z <= 84), "grass")
    # Dark inner passage lined with rind_black deep inside, opening out to stone.
    B(w, (117, 40, 68), (123, 49, 75), "rind_black")
    B(w, (118, 41, 69), (122, 46, 83), "air")
    B(w, (119, 41, 69), (121, 48, 83), "air")
    # Floor of the crack & gravel threshold spilling out onto the grass.
    B(w, (118, 40, 69), (122, 40, 84), "stone")
    B(w, (117, 40, 82), (123, 40, 86), "gravel")
    B(w, (116, 41, 83), (124, 46, 88), "air")
    # Small tumbled stone boulders right outside the crack mouth.
    for bx, bz in ((115, 84), (125, 84), (116, 86), (124, 87)):
        by = int(h[bx, bz])
        B(w, (bx, by, bz), (bx, by + 1, bz), "stone")
    # Signal 80 marks the exact crack threshold for ending.c and w_meadow.c.
    w.mark("signal", 120.5, 41, 82.5, yaw=90, number=80)

    # Small arched timber footbridge crossing the brook around x=128..131.
    bx_mid = 129
    bz_mid = int(round(_brook_curve(bx_mid)))
    for dz in range(-5, 6):
        arch = 1 if abs(dz) <= 2 else 0
        y = 33 + arch
        B(w, (bx_mid - 1, y, bz_mid + dz), (bx_mid + 2, y, bz_mid + dz), "planks")
        B(w, (bx_mid - 1, y + 1, bz_mid + dz), (bx_mid + 2, y + 4, bz_mid + dz), "air")
    for dx in (-1, 2):
        for dz in (-4, 0, 4):
            B(w, (bx_mid + dx, 30, bz_mid + dz), (bx_mid + dx, 34 + (1 if dz == 0 else 0), bz_mid + dz), "log")


def _trees(w, h):
    """Plant eight sunlit spring trees framing the meadow without blocking the
    view from the rock crack toward the distant snowy peaks.
    """
    # (x, z, trunk_h, crown_r, mat)
    trees = [
        (92, 92, 9, 5.2, "leaves"),
        (82, 114, 11, 5.8, "blossom"),
        (150, 94, 10, 5.5, "leaves"),
        (162, 118, 12, 6.0, "blossom"),
        (68, 146, 10, 5.6, "leaves"),
        (174, 148, 11, 5.8, "leaves"),
        (98, 158, 9, 4.8, "blossom"),
        (146, 162, 10, 5.2, "leaves"),
    ]
    for tx, tz, th, cr, crown_mat in trees:
        ty = int(h[tx, tz])
        if ty < 33:
            continue
        # Solid trunk rooted slightly into the ground.
        w.fill(k.cylinder((tx, ty - 1, tz), (tx, ty + th, tz), 0.95), "log")
        # Layered, airy sunlit canopy (two overlapping flattened lobes).
        w.fill(k.ellipsoid((tx, ty + th + 1, tz), (cr, cr * 0.62, cr)), crown_mat)
        w.fill(k.ellipsoid((tx + 1.5, ty + th + 3.2, tz - 1.0), (cr * 0.68, cr * 0.48, cr * 0.68)), crown_mat)


def _meadow_details(w, h):
    """Scatter hundreds of white flowers in natural sunlit drifts, reeds along
    the brook, and ferns under the trees, plus start mark and kite wind zone.
    """
    rng = w.rng
    bz = _brook_curve(X)
    bdist = np.abs(Z - bz)

    # Start mark just outside the rock crack, looking south across the morning meadow.
    w.mark("start", 120.5, 41, 86.5, yaw=90)

    # Gentle warm hillside wind zone so gliding with the kite carries across the valley.
    w.mark("zone", 120.5, 44, 134.5, yaw=90, kind="wind", size=48, height=16, depth=42)

    # Organic clusters of ~185 white five-petal flowers across the sunlit meadow.
    # Concentrated in natural drifts around the crack, across the middle slope,
    # and down by the brook banks (never inside water or tree trunks).
    flower_n = 0
    drift_centers = [
        (114, 92, 9), (127, 94, 9), (105, 104, 11), (120, 108, 12),
        (136, 106, 11), (96, 120, 10), (112, 122, 10), (144, 120, 10),
        (118, 145, 12), (134, 150, 11), (102, 148, 10),
    ]
    used = set()
    for cx, cz, rad in drift_centers:
        for _ in range(18):
            fx = int(round(cx + rng.normal(0.0, rad * 0.45)))
            fz = int(round(cz + rng.normal(0.0, rad * 0.45)))
            if not (48 <= fx <= 192 and 84 <= fz <= 172):
                continue
            if (fx, fz) in used or bdist[fx, fz] < 4.5:
                continue
            fy = int(h[fx, fz])
            top_blk = int(w.type[fx, fz, fy])
            if top_blk not in (k.block("grass"), k.block("windgrass"), k.block("moss")):
                continue
            if w.type[fx, fz, fy + 1] != 0:
                continue
            used.add((fx, fz))
            flower_n += 1
            w.mark("flower", fx + 0.5, fy + 1, fz + 0.5, yaw=int(rng.integers(0, 360)), number=flower_n)

    # Reeds along the sunny brook banks & a few ferns near the trees.
    for rx in range(66, 180, 6):
        rz_c = _brook_curve(rx)
        for sgn in (-1, 1):
            rz = int(round(rz_c + sgn * 4.5))
            ry = int(h[rx, rz])
            if 31 <= ry <= 34 and w.type[rx, rz, ry + 1] == 0:
                w.mark("prop", rx + 0.5, ry + 1, rz + 0.5, model="reeds", yaw=int(rng.integers(0, 360)))
    for fx, fz in ((90, 96), (95, 90), (85, 116), (148, 97), (153, 93), (159, 118)):
        fy = int(h[fx, fz])
        if w.type[fx, fz, fy + 1] == 0:
            w.mark("prop", fx + 0.5, fy + 1, fz + 0.5, model="fern", yaw=int(rng.integers(0, 360)))


def build():
    """Assemble the sunlit morning meadow world."""
    w = k.World("meadow", seed=909)
    # Every column in region 1 so morning daylight fills the whole sky and valley.
    w.region[:, :] = 1
    h = _terrain(w)
    _crack_and_bridge(w, h)
    _trees(w, h)
    _meadow_details(w, h)
    return w
