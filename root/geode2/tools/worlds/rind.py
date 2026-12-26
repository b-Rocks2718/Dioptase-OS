"""The Rind: the inside of the sky. Long undulating waves of banded blue, grey
and white agate beneath a second lower dark, strewn with warm star boulders and
deep cracks looking down on faint lantern-lit island paths below. A quiet uphill
walk of 160 blocks in three long steps crests the last ridge before the 24-high
dark Ninth Lamp on its 40-across round terrace (signals 70..78, heart), and
thirty blocks further in the unlit dark waits a scratched patch (signal 79)
hiding a 14-long filled tunnel of gravel, stone and snow to the world's edge.
"""
import numpy as np
import worldkit as k

B = k.brick
X, Z = np.ogrid[:k.SIZE, :k.SIZE]
Y = k.Y

VIEWS = (
    ("01_arrival_wave",  24.5, 34, 120.5,    0,   2),  # agate waves, warm star boulders, uphill
    ("02_crack_down",    52.5, 41, 112.0,  -90, -48),  # looking down deep crack at faint paths
    ("03_last_ridge",   143.5, 61, 120.5,    0,  10),  # Hero view: 24-high Ninth Lamp from last ridge.
    ("04_ninth_plaza",  164.5, 67, 120.5,    0,  16),  # 40-wide terrace, 8 ring lamps & great lamp
    ("05_scratch_wall", 213.5, 59, 120.5,    0,   4),  # unlit wall, ladder, flower trail, patch
)


def _agate_landscape(w):
    """Sculpt the 160+ block uphill agate landscape in three quiet long steps
    (y 32 -> 42 -> 52 -> 60), banded in rind_sky, rind_blue, rind_white,
    rind_opal and rind_black beneath a second lower dark sky vault.
    """
    w.type.fill(k.block("rind_black"))
    grain = k.noise(X, Z, scale=36, octaves=2, seed=91)
    wave = 1.6 * np.sin(X / 15.0 + Z / 22.0) + 1.4 * grain

    # Three quiet uphill steps from x=16 (y=32) to the Last Ridge at x=144 (y=60),
    # dipping gently into a saddle (y=58) before the round Ninth Lamp terrace (x=180),
    # and extending flat at y=58 to the silent dark wall at x=222.
    xf = X.astype(np.float32)
    step1 = np.clip((xf - 24.0) / 36.0, 0.0, 1.0) * 10.0   # 32 -> 42 (x 24..60)
    step2 = np.clip((xf - 72.0) / 36.0, 0.0, 1.0) * 10.0   # 42 -> 52 (x 72..108)
    step3 = np.clip((xf - 118.0) / 24.0, 0.0, 1.0) * 8.0   # 52 -> 60 (x 118..142)
    saddle = -2.0 * np.clip((xf - 146.0) / 8.0, 0.0, 1.0)  # 60 -> 58 (x 146..154)
    base_h = 32.0 + step1 + step2 + step3 + saddle

    # Gentle cross-slope rising toward the north/south valley walls (z=68..172).
    dz = np.abs(Z - 120.0)
    valley = np.maximum(0.0, dz - 26.0) * 0.28
    # Keep the central walking path (|z-120| <= 8) smooth and quiet.
    path_blend = np.clip((dz - 6.0) / 8.0, 0.0, 1.0)
    floor_h = k.smooth_floor(base_h + path_blend * (wave + valley))

    # Second, lower dark ceiling rising gracefully over the 24-high Ninth Lamp.
    ceil_base = 76.0 + np.clip((xf - 20.0) / 140.0, 0.0, 1.0) * 26.0  # 76 -> 102
    ceil_h = np.rint(ceil_base - np.maximum(0.0, dz - 24.0) * 0.65 + 2.2 * grain).astype(np.int32)
    ceil_h = np.clip(ceil_h, floor_h + 6, 118)

    # Open the vast gallery between x=14..221 and z=66..174.
    inside_xz = (X >= 14) & (X <= 221) & (dz <= 54 + 4 * grain)
    air_mask = inside_xz[..., None] & (Y > floor_h[..., None]) & (Y < ceil_h[..., None])
    w.carve(air_mask)

    # Paint long flowing agate bands (dark blue, grey/black, sky-blue, white)
    # across the exposed agate landscape floor and lower walls.
    band_val = np.mod((0.24 * X + 0.14 * Z + 3.2 * grain)[..., None] + 0.45 * Y, 16.0)
    exposed = (k.top_faces(w) | k.wall_faces(w)) & inside_xz[..., None] & (Y <= floor_h[..., None] + 2)
    agate = np.full(w.type.shape, k.block("rind_black"), np.uint8)
    agate[(band_val >= 0.0) & (band_val < 5.0)]   = k.block("rind_blue")
    agate[(band_val >= 5.0) & (band_val < 8.5)]   = k.block("rind_sky")
    agate[(band_val >= 8.5) & (band_val < 10.5)]  = k.block("rind_white")
    agate[(band_val >= 10.5) & (band_val < 12.0)] = k.block("rind_opal")
    w.type[exposed] = agate[exposed]

    # Subtle dark-blue wave bands overhead in the second lower dark ceiling.
    c_exp = k.ceiling_faces(w) & inside_xz[..., None]
    w.fill(c_exp & (band_val >= 4.0) & (band_val < 8.0), "rind_blue")

    # Smooth old_slab stepping strip along the 160-block walk + two quiet stone
    # resting benches along the climb.
    for x in range(18, 155):
        fy = int(floor_h[x, 120])
        for z in (119, 120, 121):
            w.type[x, z, fy] = k.block("old_slab")
            B(w, (x, fy + 1, z), (x, fy + 5, z), "air")
    for rx in (64, 112):
        ry = int(floor_h[rx, 114])
        B(w, (rx - 2, ry, 112), (rx + 2, ry, 115), "old_slab")
        B(w, (rx - 2, ry + 1, 112), (rx + 2, ry + 5, 115), "air")
        B(w, (rx - 1, ry + 1, 113), (rx + 1, ry + 1, 113), "old_carved")

    # Arrival shaft hole coming up through the sky from the island's tower ladder.
    ay = int(floor_h[18, 120])
    B(w, (17, 14, 119), (19, ay + 4, 121), "air")
    B(w, (17, 13, 119), (19, 13, 121), "rind_sky")
    # The rope is on the far side, so that one comes up with the whole land before one.
    B(w, (19, 14, 120), (19, ay + 1, 120), "ropework")
    B(w, (16, ay, 118), (20, ay, 122), "old_carved")
    B(w, (17, ay, 119), (19, ay, 121), "air")

    # One region throughout the Rind (region 0 with the heart).
    w.region[:] = 0
    return floor_h


def _stars_and_cracks(w, floor_h):
    """Scatter warm star and dark star_out boulders (3 to 9 across) across the
    agate waves, and carve two deep cracks looking down onto faint lantern-lit
    miniature island paths far below.
    """
    # Star boulders (star = warm glow, star_out = extinguished) 3..9 across.
    boulders = (
        (36, 108, 3.2, "star"),
        (44, 132, 4.4, "star_out"),
        (60, 128, 2.8, "star"),
        (76, 106, 4.2, "star"),
        (92, 134, 3.5, "star_out"),
        (106, 108, 2.6, "star"),
        (124, 130, 4.6, "star"),
        (132, 106, 3.4, "star_out"),
        (152, 102, 3.8, "star"),
        (154, 138, 3.0, "star_out"),
    )
    for bx, bz, br, mat in boulders:
        by = int(floor_h[bx, bz]) + int(br * 0.55)
        w.fill(k.ellipsoid((bx, by, bz), (br, br * 0.85, br)), mat)
        # Subtle pale crystal skirt where the star rests in the agate.
        if mat == "star":
            w.fill(k.cylinder((bx, int(floor_h[bx, bz]), bz),
                              (bx, int(floor_h[bx, bz]) + 1, bz), br * 0.9), "crystal_white")

    # Two deep cracks looking down onto faint lantern paths far below (y=6..8).
    cracks = [
        (46, 59, 105, 111),   # north of Step 1
        (96, 110, 129, 135),  # south of Step 2
    ]
    for x0, x1, z0, z1 in cracks:
        fy = int(floor_h[(x0 + x1) // 2, (z0 + z1) // 2])
        # Low flush curb around the crack lip and a climbable ropework seam on
        # the west wall so dropping in never traps the player.
        B(w, (x0 - 1, fy, z0 - 1), (x1 + 1, fy, z1 + 1), "old_slab")
        B(w, (x0, 7, z0), (x1, fy + 4, z1), "air")
        B(w, (x0, 6, z0), (x1, 6, z1), "rind_black")
        B(w, (x0 - 1, 7, (z0 + z1) // 2), (x0 - 1, fy, (z0 + z1) // 2), "ropework")
        # Faint lantern blocks at the bottom tracing miniature island paths.
        mz = (z0 + z1) // 2
        for lx in range(x0 + 2, x1 - 1, 3):
            B(w, (lx, 6, mz), (lx, 6, mz), "lantern")
        B(w, ((x0 + x1) // 2, 6, mz - 2), ((x0 + x1) // 2, 6, mz - 2), "lantern")
        B(w, ((x0 + x1) // 2, 6, mz + 2), ((x0 + x1) // 2, 6, mz + 2), "lantern")


def _ninth_lamp_plaza(w):
    """Raise the 40-across round terrace of old stone, 8 steps up (y 58 -> 66),
    ringed by 8 small lamps (signal 70..77), crowned in its center by the dark
    24-high Ninth Lamp with the heart at its foot and signal 78 before it.
    """
    cx, cz = 180, 120
    # Eight concentric circular stone steps rising from y=58 (r=27) to y=66 (r=20).
    for step in range(9):
        r = 27.5 - step
        y = 58 + step
        w.fill(k.cylinder((cx, 54, cz), (cx, y, cz), r), "old_slab")
        w.carve(k.cylinder((cx, y + 1, cz), (cx, 102, cz), r - 0.3))
    # Grand 40-across paved round plaza at y=66 (radius 20).
    w.fill(k.cylinder((cx, 65.5, cz), (cx, 66.2, cz), 19.6), "old_tile")
    w.fill(k.cylinder((cx, 65.5, cz), (cx, 66.2, cz), 13.0), "old_slab")
    w.fill(k.cylinder((cx, 65.5, cz), (cx, 66.2, cz), 11.2), "old_tile")

    # Eight small lamps in a ring (radius 12, clockwise from west/north): signal 70..77.
    for i in range(8):
        a = -np.pi / 2.0 + i * (np.pi / 4.0)
        lx = int(round(cx + 12.0 * np.cos(a)))
        lz = int(round(cz + 12.0 * np.sin(a)))
        B(w, (lx, 67, lz), (lx, 67, lz), "old_carved")
        B(w, (lx, 68, lz), (lx, 69, lz), "old_pillar")
        B(w, (lx, 70, lz), (lx, 70, lz), "star_out")
        w.mark("signal", lx + 0.5, 67, lz + 0.5, number=70 + i)

    # --- The Ninth Lamp: 24 blocks high, dark (y=67..90) ---
    # Stepped carved stone plinth (y=67..70).
    w.fill(k.cylinder((cx, 67, cz), (cx, 68, cz), 3.3), "old_carved")
    w.fill(k.cylinder((cx, 69, cz), (cx, 70, cz), 2.3), "old_slab")
    # Tall tapered fluted post shaft (y=71..82).
    w.fill(k.cylinder((cx, 71, cz), (cx, 76, cz), 1.6), "old_pillar")
    w.fill(k.cylinder((cx, 77, cz), (cx, 82, cz), 1.25), "old_pillar")
    for cy in (74, 78, 82):
        w.fill(k.cylinder((cx, cy, cz), (cx, cy + 0.4, cz), 1.9), "iron")
    # Flared lantern gallery (y=83..84).
    B(w, (cx - 2, 83, cz - 2), (cx + 2, 84, cz + 2), "old_carved")
    B(w, (cx - 3, 84, cz - 1), (cx + 3, 84, cz + 1), "brass")
    B(w, (cx - 1, 84, cz - 3), (cx + 1, 84, cz + 3), "brass")
    # Colossal dark lantern cage (y=85..89): glass panes, iron corner posts, dark star_out core.
    B(w, (cx - 2, 85, cz - 2), (cx + 2, 88, cz + 2), "glass")
    for dx_p in (-2, 2):
        for dz_p in (-2, 2):
            B(w, (cx + dx_p, 85, cz + dz_p), (cx + dx_p, 88, cz + dz_p), "iron")
    B(w, (cx - 1, 85, cz - 1), (cx + 1, 88, cz + 1), "star_out")
    # Stepped dark cap & finial spire (y=89..91).
    B(w, (cx - 2, 89, cz - 2), (cx + 2, 89, cz + 2), "basalt")
    B(w, (cx - 1, 90, cz - 1), (cx + 1, 90, cz + 1), "basalt")
    B(w, (cx, 91, cz), (cx, 91, cz), "iron")

    # Heart at the west foot of the Ninth Lamp, and signal 78 standing before it.
    w.mark("heart",  cx - 4.5, 67, cz + 0.5, yaw=0)
    w.mark("signal", cx - 6.5, 67, cz + 0.5, yaw=180, number=78)


def _scratched_wall_and_tunnel(w):
    """Thirty blocks behind the Ninth Lamp (unlit, x=222): the silent rind wall
    with a 5x4 scratched patch of stone and gravel (signal 79), a leaning old
    ladder, a trail of dropped white flowers, and the 14-long slightly rising
    filled tunnel of gravel, stone and snow leading to the world's edge (x=239).
    """
    # Quiet unlit floor extending from the east plaza steps (x=207, y=58) to x=221.
    B(w, (206, 56, 114), (221, 58, 126), "rind_black")
    B(w, (206, 59, 114), (221, 74, 126), "air")
    # The lowest step on this side.
    B(w, (206, 59, 114), (206, 59, 126), "old_slab")
    # Sheer dark rind wall at x=222..239.
    B(w, (222, 56, 110), (239, 82, 130), "rind_black")

    # Scratched patch of stone and gravel (5 wide z=118..122, 4 high y=59..62)
    # right in the rind wall at x=222.
    B(w, (222, 59, 118), (222, 62, 122), "stone")
    for gy, gz in ((59, 119), (59, 121), (60, 118), (60, 120), (61, 121), (62, 119)):
        B(w, (222, gy, gz), (222, gy, gz), "gravel")
    w.mark("signal", 222.5, 60.5, 120.5, number=79)

    # Leaning old ladder beside the scratched patch.
    w.mark("prop", 221.2, 59, 121.5, model="ladder", yaw=180)

    # Trail of white flowers dropped one behind another from the wall back toward the plaza.
    trail = (
        (220, 59, 120), (218, 59, 119), (216, 59, 120), (214, 59, 121),
        (212, 59, 120), (210, 59, 119), (208, 59, 120), (205, 61, 120),
        (202, 64, 120), (198, 67, 120),
    )
    for n, (fx, fy, fz) in enumerate(trail, 1):
        w.mark("flower", fx + 0.5, fy, fz + 0.5, number=n)

    # Filled tunnel 14+ blocks long (x=223..239, reaching the edge of the world),
    # 3 wide x 4 high, rising gently (+4 blocks over 16), packed with gravel, stone & snow.
    for i in range(17):
        tx = 223 + i
        y0 = 59 + i // 4
        # Solid stone floor beneath so gravel never lacks support.
        B(w, (tx, y0 - 1, 119), (tx, y0 - 1, 121), "stone")
        for tz in (119, 120, 121):
            for ty in range(y0, y0 + 4):
                if i >= 10:
                    mat = "snow" if (tx + ty + tz) % 3 != 0 else "stone"
                elif i >= 5:
                    mat = "gravel" if (tx + ty + tz) % 2 == 0 else "stone"
                else:
                    mat = "stone" if (tx + ty + tz) % 3 == 0 else "gravel"
                B(w, (tx, ty, tz), (tx, ty, tz), mat)


def _marks(w, floor_h):
    """Place start, exit, and 3 quiet lamps along the 160-block uphill walk.
    No motes, no shards.
    """
    w.mark("start", 22.5, int(floor_h[22, 120]) + 1, 120.5, yaw=0)
    # Below the rim, on the rope: one comes from a rope on the island and climbs on with
    # the same key, up through the hole; whoever climbs down here goes back.
    w.mark("exit",  18.69, int(floor_h[18, 120]) - 6, 120.5, world="island", yaw=0)

    # Three lamps spaced ~53 m apart along the three uphill steps.
    for n, (lx, lz, nxt) in enumerate(((30, 120, 2), (82, 118, 3), (134, 122, 0)), 1):
        ly = int(floor_h[lx, lz]) + 1
        B(w, (lx, ly, lz), (lx, ly + 3, lz), "air")
        kw = {"number": n}
        if nxt:
            kw["next"] = nxt
        w.mark("lamp", lx + 0.5, ly, lz + 0.5, yaw=0, **kw)


def build():
    """Build The Rind: seal first, then cut the outer-edge filled tunnel so the
    way out truly reaches the edge of the world (x=239).
    """
    w = k.World("rind", seed=97)
    floor_h = _agate_landscape(w)
    _stars_and_cracks(w, floor_h)
    _ninth_lamp_plaza(w)
    _marks(w, floor_h)
    k.seal(w)
    # Apply the scratched wall and 14-long filled tunnel after seal so the tunnel
    # reaches the actual x=239 world boundary without being re-sealed shut.
    _scratched_wall_and_tunnel(w)
    return w
