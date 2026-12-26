"""Shared geology and wind-carved ornament for the Drift. Every floating rock
draws from the same tilted strata field so islands read as pieces of one broken
plateau, flat or terraced on top and fractured into hanging points beneath.
"""
import numpy as np
import worldkit as k

B = k.brick
CLOUD = k.block("cloudstone")
BASALT = k.block("basalt")
BONE = k.block("bone")
FLOAT = k.block("float")
GRASS = k.block("windgrass")

# The whale orbits the Mast at radius 75, y 52..70. Keep this lane clear except
# where the Gate arches cleanly around it.
MAST_X, MAST_Z = 120, 120
WHALE_R_MIN, WHALE_R_MAX = 66, 86
WHALE_Y_MIN, WHALE_Y_MAX = 51, 71


def strata_material(x, y, z):
    """Assign continuous tilted rock bands across the whole hollow."""
    tilt = y + 0.055 * (x - MAST_X) - 0.042 * (z - MAST_Z)
    warp = 2.2 * k.noise(x, z, scale=46, seed=71, octaves=2)
    band = np.mod(tilt + warp, 16.0)
    out = np.full(x.shape, CLOUD, np.uint8)
    out[(band >= 2.4) & (band < 4.5)] = BASALT
    out[(band >= 11.2) & (band < 12.1)] = BASALT
    out[(band >= 7.6) & (band < 8.4)] = BONE
    return out


def floating_rock(w, center, top_y, rx, rz, depth, *, terraces=(), spires=3,
                  grass=True, float_veins=True, seed=0, min_y=8, rim_bare=1.6):
    """Sculpt a wind-carved floating island with a flat or stepped top,
    stratified walls, a basalt keel, hanging points and glowing float veins.
    """
    cx, cz = center
    rng = np.random.default_rng(w.seed * 97 + seed * 31 + cx * 7 + cz * 13)
    pad = 4
    x0, x1 = max(4, int(cx - rx - pad)), min(k.SIZE - 5, int(cx + rx + pad))
    z0, z1 = max(4, int(cz - rz - pad)), min(k.SIZE - 5, int(cz + rz + pad))
    if x0 > x1 or z0 > z1:
        return
    xs = np.arange(x0, x1 + 1, dtype=np.float32)[:, None]
    zs = np.arange(z0, z1 + 1, dtype=np.float32)[None, :]

    # Warp the plan outline asymmetrically: steeper windward west face, slight
    # leeward tail to the east so islands feel combed by one wind.
    n1 = k.noise(xs, zs, scale=max(8, (rx + rz) * 0.55), seed=101 + seed, octaves=2)
    n2 = k.noise(xs, zs, scale=max(5, (rx + rz) * 0.25), seed=211 + seed, octaves=2)
    dx = (xs - cx) / max(1.0, rx)
    dz = (zs - cz) / max(1.0, rz)
    # Slight easterly leeward elongation.
    dx_asym = np.where(dx > 0, dx * 0.88, dx * 1.06)
    rad = np.hypot(dx_asym, dz) + 0.22 * n1 + 0.09 * n2
    inside = rad <= 1.0
    if not inside.any():
        return

    # Flat main plateau, optionally stepped down or up on local terraces.
    top = np.full(xs.shape[:1] + zs.shape[1:], top_y, np.int32)
    for t_dx, t_dz, t_rx, t_rz, t_dy in terraces:
        tr = np.hypot((xs - (cx + t_dx)) / max(1.0, t_rx),
                      (zs - (cz + t_dz)) / max(1.0, t_rz)) + 0.16 * n2
        top = np.where(tr <= 1.0, top_y + t_dy, top)

    # Broken stepped underside: steep core tapering toward a thinner lip.
    edge = np.clip(1.0 - rad, 0.0, 1.0)
    rough = 0.5 + 0.5 * k.noise(xs, zs, scale=7, seed=307 + seed, octaves=2)
    keel = depth * (0.28 + 0.72 * (edge ** 0.72)) * (0.72 + 0.42 * rough)
    # Quantise underside slightly into fractured geological ledges.
    keel = np.where(edge > 0.25, np.floor(keel / 2.0) * 2.0 + (keel % 2.0) * 0.5, keel)

    # Add sharp off-center hanging points beneath the island.
    for _ in range(spires):
        ang = rng.uniform(0, 2 * np.pi)
        dist = rng.uniform(0.08, 0.52)
        sx = cx + np.cos(ang) * rx * dist
        sz = cz + np.sin(ang) * rz * dist
        sr = rng.uniform(1.6, max(2.2, min(rx, rz) * 0.34))
        sh = depth * rng.uniform(0.55, 1.28)
        sd = np.hypot(xs - sx, zs - sz) / sr
        spike = np.clip(1.0 - sd, 0.0, 1.0) ** 1.35 * sh
        keel = np.maximum(keel, spike)

    bot = np.maximum(min_y, np.rint(top - np.maximum(2.0, keel)).astype(np.int32))
    # Never let a rock slice extend above ceiling rind.
    y_lo = max(min_y, int(bot[inside].min()))
    y_hi = min(k.HEIGHT - 6, int(top[inside].max()))
    if y_lo > y_hi:
        return

    ys = np.arange(y_lo, y_hi + 1, dtype=np.int32)[None, None, :]
    solid = inside[:, :, None] & (ys >= bot[:, :, None]) & (ys <= top[:, :, None])
    if not solid.any():
        return

    xi, zi, yi = np.nonzero(solid)
    gx, gz, gy = xi + x0, zi + z0, yi + y_lo
    mat = strata_material(gx.astype(np.float32), gy.astype(np.float32), gz.astype(np.float32))

    # Basalt heart in the lower tapered keel gives dark contrast under pale stone.
    col_bot = bot[xi, zi]
    col_top = top[xi, zi]
    col_rad = rad[xi, zi]
    heart = (gy <= col_bot + 2) & (col_rad < 0.55) & (col_top - col_bot >= 5)
    mat[heart] = BASALT

    # Exposed veins of glowing float on the underside tell why the rock hangs.
    if float_veins and depth >= 4:
        vein_f = k.noise(gx.astype(np.float32), gz.astype(np.float32),
                         scale=6, seed=409 + seed, octaves=2)
        under = (gy <= col_bot + 1) & (gy < col_top - 1) & (col_rad < 0.82)
        mat[under & (vein_f > 0.32)] = FLOAT

    # Windgrass on the walkable top away from the sharpest wind-scoured lip.
    if grass:
        is_top = (gy == col_top) & (col_rad < max(0.45, 1.0 - rim_bare / max(2.0, min(rx, rz))))
        mat[is_top] = GRASS

    view = w.type[x0:x1 + 1, z0:z1 + 1, y_lo:y_hi + 1]
    view[solid] = mat


def blossom_tree(w, foot, height=8, lean=(2, 0), kite=None):
    """Grow a wind-bent palewood tree with layered drifting blossom clouds.
    Optionally snag a bright cloth kite and trailing rope tail in its crown.
    """
    x, y, z = foot
    lx, lz = lean
    top = (x + lx, y + height, z + lz)
    mid = (x + lx * 0.4, y + height * 0.55, z + lz * 0.4)
    w.fill(k.tube([foot, mid, top], 0.9, 0.55), "palewood")
    # Fork two side limbs downwind.
    limbs = [
        (top[0] + 2, top[1], top[2] - 1),
        (top[0] - 1, top[1] - 1, top[2] + 2),
        (top[0] + 1, top[1] + 1, top[2] + 1),
    ]
    for tip in limbs:
        w.fill(k.tube([mid, tip], 0.65, 0.45), "palewood")
    # Layered flat-ish blossom puffs swept slightly east.
    for cx, cy, cz, rx, ry, rz in (
        (top[0] + 1, top[1] + 1, top[2], 3.2, 1.6, 2.8),
        (top[0] + 3, top[1], top[2] - 1, 2.4, 1.3, 2.1),
        (top[0] - 1, top[1], top[2] + 2, 2.2, 1.3, 2.2),
    ):
        w.fill(k.ellipsoid((cx, cy, cz), (rx, ry, rz)), "blossom")
    # Tuck one soft lantern/float accent? Keep blossom dark-readable only when
    # intentional; caller may place a subtle light below if desired.
    if kite:
        kx, ky, kz = int(round(top[0] + 3)), int(round(top[1] + 1)), int(round(top[2] + 1))
        B(w, (kx, ky, kz), (kx + 1, ky + 1, kz), kite)
        B(w, (kx + 1, ky + 1, kz), (kx + 2, ky + 1, kz), "sailcloth")
        B(w, (kx + 2, ky - 1, kz), (kx + 2, ky, kz), "ropework")


def pennant_pole(w, foot, height=6, color="cloth_red", length=3, dx=1, dz=0):
    """A slender palewood mast with a wind-blown cloth pennant trailing downwind."""
    x, y, z = foot
    B(w, (x, y, z), (x, y + height - 1, z), "palewood")
    for i in range(1, length + 1):
        drop = 1 if i == length else 0
        B(w, (x + dx * i, y + height - 1 - drop, z + dz * i),
          (x + dx * i, y + height - 1 - drop, z + dz * i), color)


def flag_string(w, a, b, colors=("cloth_red", "cloth_yellow", "cloth_white", "cloth_blue"),
                sag=2, step=3):
    """String a sagging rope between two high anchor points with small flags."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    n = max(2, int(round(np.linalg.norm(b - a))))
    for i in range(n + 1):
        t = i / n
        p = a * (1 - t) + b * t
        p[1] -= 4 * sag * t * (1 - t)
        x, y, z = map(int, np.rint(p))
        if 1 <= y < k.HEIGHT - 2:
            w.type[x, z, y] = k.block("ropework")
            if i % step == 1 and 1 < i < n - 1:
                w.type[x, z, y - 1] = k.block(colors[(i // step) % len(colors)])


def bone_arch(w, a, b, rise=12, radius=1.4):
    """Span a pale, rib-like arch of bone between two rock anchors."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    mid = (a + b) * 0.5 + np.array([0.0, rise, 0.0])
    q1 = a * 0.72 + b * 0.28 + np.array([0.0, rise * 0.78, 0.0])
    q2 = a * 0.28 + b * 0.72 + np.array([0.0, rise * 0.78, 0.0])
    w.fill(k.tube([a, q1, mid, q2, b], radius, radius), "bone")


def sun_ring(w, center, region, radius=4, socket_depth=4):
    """Carve an open upward socket and set eight old_carved stones around its rim.
    center is the y-plane of the ring rim facing downward. Light drips out of it
    (signals 31 to 33) until the sun of this region is back in its place.
    """
    cx, cy, cz = center
    # Open circular hollow directly above the ring to receive the rising sun.
    w.carve(k.cylinder((cx, cy, cz), (cx, cy + socket_depth, cz), radius - 0.8))
    # Eight distinct carved stones placed evenly around radius.
    for i in range(8):
        ang = i * np.pi / 4.0
        sx = int(round(cx + radius * np.cos(ang)))
        sz = int(round(cz + radius * np.sin(ang)))
        B(w, (sx, cy, sz), (sx, cy, sz), "old_carved")
        # Support collar one block up so every stone joins the arch cleanly.
        B(w, (sx, cy + 1, sz), (sx, cy + 1, sz), "old_slab")
    w.mark("signal", cx + 0.5, cy, cz + 0.5, number=30 + region)


def sun_cluster(w, center, region, mark=True):
    """Build a 5x4x5 fallen sun crystal cluster centred on center=(x, y_base, z).
    y_base is the lowest block of the cluster (resting directly on its slab).
    """
    cx, y0, cz = center
    # Core cross and layered crystal bud (5 wide x 4 tall x 5 deep).
    B(w, (cx - 1, y0, cz - 1), (cx + 1, y0 + 2, cz + 1), "crystal_white")
    B(w, (cx - 2, y0 + 1, cz), (cx + 2, y0 + 1, cz), "crystal_white")
    B(w, (cx, y0 + 1, cz - 2), (cx, y0 + 1, cz + 2), "crystal_white")
    B(w, (cx, y0, cz - 2), (cx, y0, cz + 2), "crystal_white")
    B(w, (cx - 2, y0, cz), (cx + 2, y0, cz), "crystal_white")
    B(w, (cx - 1, y0 + 3, cz), (cx + 1, y0 + 3, cz), "crystal_white")
    B(w, (cx, y0 + 3, cz - 1), (cx, y0 + 3, cz + 1), "crystal_white")
    # Two star blocks form the unbreakable glowing heart of the sun.
    B(w, (cx, y0 + 1, cz), (cx, y0 + 2, cz), "star")
    if mark:
        w.mark("sun", cx + 0.5, y0 + 1, cz + 0.5, region=region)
