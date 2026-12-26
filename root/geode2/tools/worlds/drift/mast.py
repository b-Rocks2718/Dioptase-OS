"""The floorless selenite cavern and its central landmark: the Mast, a dark
basalt spire hanging from the ceiling down to y 44, ringed by the kite flyer's
palewood-and-sailcloth Nest (with forty kites) and crowned inside its upper
belly by the 26-across windowed Heart Room.
"""
import numpy as np
import worldkit as k
from .geo import MAST_X, MAST_Z, floating_rock, pennant_pole

B = k.brick
X, Z = np.ogrid[:k.SIZE, :k.SIZE]
Y = k.Y


def hollow(w):
    """Open a floorless 230-wide selenite hollow with banded white/opal rind
    and faint high ceiling crystals. Assign the four region footprints along
    empty sky channels.
    """
    k.cavern(
        w, hue="white", floor=None, bottom=False,
        center=(MAST_X, 66, MAST_Z), radii=(114, 57, 114),
        bands=[("white", 4), ("opal", 1), ("white", 6), ("black", 4)],
    )
    # Paint any lower vertical cut of the outer wall to rind_white so the abyss
    # edge never shows a raw black cross-section from inside the hollow.
    inner = (X >= 4) & (X < k.SIZE - 4) & (Z >= 4) & (Z < k.SIZE - 4)
    w.fill(k.wall_faces(w) & inner[..., None] & (w.type == k.block("rind_black")), "rind_white")

    # Subtle concentric opal bands across the dome ceiling so the pale sky
    # vault has quiet geological grain without visual clutter.
    u, v = k.domain(X, Z, scale=44, strength=12, seed=29)
    rad = np.hypot(u - MAST_X, v - MAST_Z)
    rim = rad[..., None] + 0.22 * (Y - 76) + 1.5 * np.sin(Y / 7.0)
    exposed = k.wall_faces(w) | k.ceiling_faces(w)
    w.fill(
        exposed & (w.type == k.block("rind_white")) &
        ((abs(rim - 96) < 1.1) | (abs(rim - 108) < 0.8) | (abs(rim - 82) < 0.6)),
        "rind_opal",
    )
    # A few slender white crystal sheaves hang high from the dome rim to give
    # distant orientation glints in the dark.
    for x, z, y, h in (
        (42, 64, 108, 10), (96, 26, 108, 11), (168, 36, 106, 10),
        (210, 92, 100, 9), (206, 166, 98, 10), (144, 212, 102, 10),
        (68, 200, 102, 10), (28, 152, 100, 9),
    ):
        k.cluster(w, (x, y, z), hue="white", height=h, count=4, down=True)

    # Region boundaries run through open air between island groups:
    # 0 = central Mast & Nest; 1 = West Near Rocks; 2 = North High Garden;
    # 3 = East & South Outer Ring (including Gate and Whale starting box).
    grain = k.noise(X, Z, scale=32, octaves=2, seed=19)
    dist = np.hypot(X - MAST_X, Z - MAST_Z)
    reg = np.full((k.SIZE, k.SIZE), 3, np.uint8)
    reg[(X < 114 + 2 * grain) & (Z >= 92 + 2 * grain) & (Z < 174 + 2 * grain)] = 1
    reg[(Z < 92 + 2 * grain) & (X < 172 + 2 * grain)] = 2
    reg[dist < 22 + 2 * grain] = 0
    w.region[:] = reg


def _nest_house(w):
    """Build the kite flyer's round palewood-and-sailcloth house around the
    lower waist of the Mast (y 54..64), with its trapdoor 12 blocks above the
    launch rock (signal 1), porch for Lamp 10, beds, table and forty kites.
    """
    cx, cz = MAST_X, MAST_Z
    # Angled palewood timber brackets bracing the Nest deck against the spire.
    for i in range(8):
        ang = i * np.pi / 4.0
        for step in range(5):
            r = 4.2 + step * 1.25
            y = 49 + step
            bx, bz = int(round(cx + r * np.cos(ang))), int(round(cz + r * np.sin(ang)))
            B(w, (bx, y, bz), (bx, y, bz), "beam")

    # Round timber floor (y=54, radius 10.5) and cleared interior (y=55..61).
    w.fill(k.cylinder((cx, 54, cz), (cx, 55, cz), 10.5), "planks")
    w.carve(k.cylinder((cx, 55, cz), (cx, 62, cz), 9.6))
    # Restore inner basalt Mast core (radius 4.4) through the Nest center.
    w.fill(k.cylinder((cx, 54, cz), (cx, 63, cz), 4.4), "basalt")

    # Cylindrical palewood-and-sailcloth outer wall (y=55..61, radius 9.6..10.5)
    # with four warm windows and an open south porch entry.
    xs = np.arange(cx - 12, cx + 13, dtype=np.float32)[:, None, None]
    zs = np.arange(cz - 12, cz + 13, dtype=np.float32)[None, :, None]
    ys = np.arange(55, 62, dtype=np.float32)[None, None, :]
    r = np.hypot(xs - cx, zs - cz)
    ang = np.arctan2(zs - cz, xs - cx)
    view = w.type[cx - 12:cx + 13, cz - 12:cz + 13, 55:62]
    wall = np.broadcast_to((r >= 9.4) & (r <= 10.5), view.shape)
    mat = np.full(view.shape, k.block("sailcloth"), np.uint8)
    # Eight timber stanchions around the drum.
    rib = np.abs(np.sin(4.0 * ang)) < 0.14
    mat[np.broadcast_to(rib, view.shape)] = k.block("palewood")
    mat[np.broadcast_to((ys == 55) | (ys == 61), view.shape)] = k.block("palewood")
    # Warm windows on West, North and East walls.
    win = ((ys >= 57) & (ys <= 59)) & (
        (np.abs(ang) < 0.25) | (np.abs(ang - np.pi) < 0.25) |
        (np.abs(ang + np.pi) < 0.25) | (np.abs(ang + np.pi / 2) < 0.25)
    )
    mat[np.broadcast_to(win, view.shape)] = k.block("old_window")
    view[wall] = mat[wall]

    # Flared sailcloth roof canopy (y=62..63) with projecting wing eaves;
    # keep guy-ropes offset from the lower timber brackets so no column exceeds 7 runs.
    w.fill(k.cylinder((cx, 62, cz), (cx, 63, cz), 12.2), "sailcloth")
    w.fill(k.cylinder((cx, 63, cz), (cx, 64, cz), 9.6), "sailcloth")
    for i in range(4):
        ang_i = (i + 0.5) * np.pi / 2.0 + 0.22
        for s in range(5):
            rx = int(round(cx + (11.2 - s * 1.1) * np.cos(ang_i)))
            rz = int(round(cz + (11.2 - s * 1.1) * np.sin(ang_i)))
            B(w, (rx, 63 + s, rz), (rx, 63 + s, rz), "ropework")

    # Trapdoor directly at (120, 54, 126), 12 blocks above the launch
    # rock top (y=42) directly beneath it. Frame in timber beams so opening the
    # inner 3x2 old_slab leaves keeps a solid walkway around the hole.
    B(w, (cx - 2, 54, cz + 5), (cx + 2, 54, cz + 8), "beam")
    B(w, (cx - 1, 54, cz + 6), (cx + 1, 54, cz + 7), "old_slab")  # trapdoor leaves
    w.mark("signal", cx + 0.5, 54, cz + 6.5, number=1)

    # South arrival porch (z=129..133, y=54) for Lamp 10 and ship mooring.
    B(w, (cx - 3, 54, cz + 9), (cx + 3, 54, cz + 13), "planks")
    B(w, (cx - 3, 55, cz + 11), (cx + 3, 59, cz + 13), "air")
    # Porch doorway sealed by old_carved shutters with one central old_window;
    # opens when three suns shine (signal 1 removes old_* within 3 blocks).
    B(w, (cx - 1, 55, cz + 9), (cx + 1, 58, cz + 11), "air")
    B(w, (cx - 1, 55, cz + 10), (cx + 1, 58, cz + 10), "old_carved")
    B(w, (cx, 57, cz + 10), (cx, 57, cz + 10), "old_window")
    w.mark("signal", cx + 0.5, 56.5, cz + 10.5, number=1)
    for x in (cx - 3, cx + 3):
        B(w, (x, 55, cz + 13), (x, 56, cz + 13), "palewood")
    B(w, (cx - 2, 55, cz + 13), (cx + 2, 55, cz + 13), "ropework")
    B(w, (cx - 3, 57, cz + 13), (cx - 3, 57, cz + 13), "lantern")

    # Interior warm lanterns hanging from rafters, shelves, beds, table, and forty kites.
    for lx, lz in ((cx - 6, cz - 4), (cx + 6, cz - 4), (cx - 6, cz + 4), (cx + 6, cz + 4)):
        B(w, (lx, 60, lz), (lx, 60, lz), "lantern")
    B(w, (cx + 5, 55, cz - 5), (cx + 7, 56, cz - 5), "shelf")
    w.mark("prop", cx - 6.5, 55, cz - 2.5, model="bed", yaw=90)
    w.mark("prop", cx - 6.5, 55, cz + 1.5, model="bed", yaw=90)
    w.mark("prop", cx + 6.5, 55, cz + 0.5, model="small_table")
    w.mark("prop", cx + 5.5, 55, cz + 2.5, model="stool")
    w.mark("prop", cx + 7.5, 55, cz - 1.5, model="stool")
    w.mark("prop", cx + 6.5, 56, cz + 0.5, model="wooden_bowl")
    w.mark("prop", cx - 2.5, 55, cz + 7.5, model="coat_on_hook")

    # Thirty kite props arrayed around the circular Nest rafters & walls,
    # plus ten bright cloth block-kites mounted along the inner ribs = 40 kites.
    for i in range(30):
        a = i * (2 * np.pi / 30.0)
        kr = 7.6 if i % 2 == 0 else 6.0
        ky = 55 if i % 3 == 0 else (58 if i % 3 == 1 else 60)
        kx, kz = cx + kr * np.cos(a), cz + kr * np.sin(a)
        w.mark("prop", kx, ky, kz, model="kite", turn=(i * 37) % 360)
    colors = ("cloth_red", "cloth_yellow", "cloth_blue", "cloth_orange", "cloth_white")
    for i in range(10):
        a = i * (2 * np.pi / 10.0) + 0.15
        kx, kz = int(round(cx + 8.3 * np.cos(a))), int(round(cz + 8.3 * np.sin(a)))
        ky = 56 + (i % 3)
        if w.type[kx, kz, ky] == 0:
            B(w, (kx, ky, kz), (kx, ky, kz), colors[i % len(colors)])


def _spiral_stair(w):
    """Carve a walkable spiral stair inside the basalt Mast spire from the
    Nest floor (y 55) up to the Heart Room (y 93), advancing 18 blocks per turn
    so every step is easy to walk and every column stays <= 7 runs.
    """
    cx, cz = MAST_X, MAST_Z
    # Carve doorway from the Nest north interior into the base of the spiral shaft.
    B(w, (cx - 1, 55, cz - 6), (cx + 1, 59, cz - 2), "air")
    # Hollow shaft inside the spire (radius 4.6, keeping a central basalt spine r=1.4).
    w.carve(k.cylinder((cx, 55, cz), (cx, 93, cz), 4.8))
    w.fill(k.cylinder((cx, 55, cz), (cx, 93, cz), 1.4), "basalt")

    # Continuous spiral stair treads (y=55..92, 18 vertical blocks per full turn).
    # Sample densely in angle so every tread is 2+ wide and smoothly walkable.
    for step in range(38 * 4):
        y = 55 + step // 4
        ang = -np.pi / 2.0 + (step / 4.0) * (2 * np.pi / 20.0)
        for rad in (2.2, 3.0, 3.8, 4.4):
            sx = int(round(cx + rad * np.cos(ang)))
            sz = int(round(cz + rad * np.sin(ang)))
            B(w, (sx, y, sz), (sx, y, sz), "old_slab")
            # Clear 3 blocks of headroom above each tread.
            B(w, (sx, y + 1, sz), (sx, min(92, y + 3), sz), "air")
    # Add one glowing lantern every 8 vertical blocks in the central spine so the
    # climb has warm orientation light.
    for ly in (60, 68, 76, 84):
        B(w, (cx, ly, cz + 1), (cx, ly, cz + 1), "lantern")

    # Narrow arrow-slit windows looking out to the four regions during the climb,
    # plus a small exterior crow's-nest balcony on the east face at y=80 (where
    # the spiral passes due east) for Mote 10.
    for wy, (dx_w, dz_w) in ((65, (-1, 0)), (73, (0, -1)), (85, (0, 1))):
        for d in range(4, 13):
            B(w, (cx + dx_w * d, wy, cz + dz_w * d),
              (cx + dx_w * d, wy + 2, cz + dz_w * d), "air")
    # East exterior balcony at y=80 (step straight off the east tread at y=80).
    B(w, (cx + 3, 81, cz - 1), (cx + 12, 84, cz + 1), "air")
    B(w, (cx + 5, 80, cz - 2), (cx + 12, 80, cz + 2), "old_slab")
    B(w, (cx + 12, 81, cz - 2), (cx + 12, 81, cz + 2), "ropework")


def _heart_room(w):
    """Hollow the 26-across Round Room (y 93..107) inside the upper belly of
    the Mast, ring it with 360-degree panoramic windows overlooking the whole
    Drift, and set the 5x7x5 dark crystal Heart in its centre.
    """
    cx, cz = MAST_X, MAST_Z
    # Floor at y=92..93 (radius 14.5 outer, 13.0 inner = 26 across), clear to y=106.
    w.fill(k.cylinder((cx, 92, cz), (cx, 93, cz), 14.5), "old_slab")
    w.fill(k.cylinder((cx, 93, cz), (cx, 93.4, cz), 12.6), "old_tile")
    w.carve(k.cylinder((cx, 94, cz), (cx, 107, cz), 13.0))
    # Vaulted basalt/cloudstone cap above the round room (y=107..111).
    w.fill(k.cylinder((cx, 107, cz), (cx, 111, cz), 14.5), "basalt")
    w.fill(k.cylinder((cx, 107, cz), (cx, 107.4, cz), 12.8), "cloudstone")

    # Carve twelve wide panoramic windows all round (y=95..104) between twelve
    # slender basalt-and-pillar columns so one sees every lit region 360 degrees.
    xs = np.arange(cx - 16, cx + 17, dtype=np.float32)[:, None, None]
    zs = np.arange(cz - 16, cz + 17, dtype=np.float32)[None, :, None]
    ys = np.arange(94, 107, dtype=np.float32)[None, None, :]
    r = np.hypot(xs - cx, zs - cz)
    ang = np.arctan2(zs - cz, xs - cx)
    ring = (r >= 12.6) & (r <= 15.5)
    view = w.type[cx - 16:cx + 17, cz - 16:cz + 17, 94:107]
    # Clear the ring, then place low sill (y=94), top lintel (y=105..106),
    # 12 slender columns, and clear glass panes in the upper half of each bay.
    view[np.broadcast_to(ring, view.shape)] = 0
    sill = np.broadcast_to(ring & (ys == 94), view.shape)
    lintel = np.broadcast_to(ring & (ys >= 105), view.shape)
    col_mask = np.broadcast_to(ring & (np.abs(np.sin(6.0 * ang)) < 0.16), view.shape)
    pane = np.broadcast_to((r >= 13.1) & (r <= 13.9) & (ys >= 95) & (ys <= 104), view.shape) & ~col_mask
    view[sill] = k.block("old_carved")
    view[lintel] = k.block("basalt")
    view[col_mask] = k.block("old_pillar")
    view[pane] = k.block("glass")

    # Subtle outer sill lanterns at the four diagonals so the dark Mast crown separates from the ceiling.
    for dx_m, dz_m in ((10, 10), (-10, 10), (10, -10), (-10, -10)):
        B(w, (cx + dx_m, 95, cz + dz_m), (cx + dx_m, 95, cz + dz_m), "lantern")

    # Central Heart dais & 5x7x5 dark selenite Heart crystal (x=118..122, y=95..101, z=118..122).
    w.fill(k.cylinder((cx, 93, cz), (cx, 94, cz), 4.0), "old_carved")
    B(w, (cx - 2, 95, cz - 2), (cx + 2, 101, cz + 2), "crystal_white")
    # Facet the corners and crown of the crystal prism.
    for dx_c in (-2, 2):
        for dz_c in (-2, 2):
            B(w, (cx + dx_c, 95, cz + dz_c), (cx + dx_c, 101, cz + dz_c), "air")
    B(w, (cx - 2, 101, cz - 2), (cx + 2, 101, cz + 2), "air")
    B(w, (cx - 1, 101, cz - 1), (cx + 1, 101, cz + 1), "crystal_white")
    # Dark resting core inside the crystal, visible through a south glass facet.
    B(w, (cx, 96, cz), (cx, 99, cz), "star_out")
    B(w, (cx, 96, cz + 2), (cx, 98, cz + 2), "glass")
    # Small warm lamp beside the heart (and a dark hand_lamp prop).
    B(w, (cx + 3, 95, cz + 2), (cx + 3, 95, cz + 2), "lantern")
    w.mark("prop", cx - 2.5, 95, cz + 2.5, model="hand_lamp")
    w.mark("heart", cx + 0.5, 95, cz + 4.5, yaw=-90)

    # Open the spiral stair arrival well after the dais so the final treads
    # (y=89..93) step smoothly outside r=4.2 onto the Heart Room floor (y=93).
    for step in range(32 * 4, 39 * 4):
        y = 55 + step // 4
        ang_s = -np.pi / 2.0 + (step / 4.0) * (2 * np.pi / 20.0)
        for rad in (4.2, 4.8, 5.4):
            sx = int(round(cx + rad * np.cos(ang_s)))
            sz = int(round(cz + rad * np.sin(ang_s)))
            B(w, (sx, y + 1, sz), (sx, 96, sz), "air")
            if y <= 93:
                B(w, (sx, y, sz), (sx, y, sz), "old_slab")
    top_ang = -np.pi / 2.0 + 38.0 * (2 * np.pi / 20.0)
    for rad in (5.0, 6.0, 7.0):
        lx, lz = int(round(cx + rad * np.cos(top_ang))), int(round(cz + rad * np.sin(top_ang)))
        B(w, (lx - 1, 93, lz - 1), (lx + 1, 93, lz + 1), "old_slab")
        B(w, (lx - 1, 94, lz - 1), (lx + 1, 96, lz + 1), "air")
    # Low carved curb framing the stair arrival well so nobody steps backward into the shaft.
    B(w, (cx - 5, 93, cz + 4), (cx - 2, 93, cz + 4), "palewood")
    B(w, (cx - 5, 94, cz + 4), (cx - 5, 94, cz + 4), "old_carved")
    # Keep cardinal open casement lookouts in the lower half of N/E/S/W bays
    # while preserving full glass panes on all other bays and upper clerestory.
    for dx_v, dz_v in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        for perp in (-2, -1, 0, 1, 2):
            vx = cx + dx_v * 13 + (perp if dz_v else 0)
            vz = cz + dz_v * 13 + (perp if dx_v else 0)
            B(w, (vx - 1, 95, vz - 1), (vx + 1, 98, vz + 1), "air")
    # North return portal arch framing the exit back to the island.
    B(w, (cx - 2, 94, cz - 12), (cx + 2, 99, cz - 12), "old_carved")
    B(w, (cx - 1, 94, cz - 12), (cx + 1, 97, cz - 12), "air")


def spire(w):
    """Hang the fluted basalt Mast from y 124 down to y 44 (26 wide above,
    5 wide below), set the launch rock 12 blocks below the Nest trapdoor,
    and carve the Nest, spiral stair and 26-across windowed Heart Room.
    """
    cx, cz = MAST_X, MAST_Z
    xs = np.arange(cx - 17, cx + 18, dtype=np.float32)[:, None, None]
    zs = np.arange(cz - 17, cz + 18, dtype=np.float32)[None, :, None]
    ys = np.arange(44, 125, dtype=np.float32)[None, None, :]

    dx, dz = xs - cx, zs - cz
    r = np.hypot(dx, dz)
    ang = np.arctan2(dz, dx)

    # Profile: 2.5 radius (5 wide) at y=44, swells cleanly to 14.5 outer radius
    # around the 26-across Heart Room (y=92..108) and grips the dome at y=124.
    t = np.clip((ys - 44.0) / (124.0 - 44.0), 0.0, 1.0)
    base_r = 2.4 + 10.8 * (t ** 0.78)
    belly = 3.2 * np.exp(-((ys - 100.0) / 10.5) ** 2)
    flutes = (0.45 + 0.55 * t) * 0.85 * np.cos(8.0 * ang + ys * 0.03)
    flare = 3.2 * np.clip((ys - 114.0) / 10.0, 0.0, 1.0) ** 2
    solid = r <= (base_r + belly + flutes + flare)

    view = w.type[cx - 17:cx + 18, cz - 17:cz + 18, 44:125]
    mat = np.full(view.shape, k.block("basalt"), np.uint8)
    band = np.isin(ys.astype(int), (52, 68, 84, 92, 108, 116))
    mat[np.broadcast_to(band, view.shape)] = k.block("cloudstone")
    vein = (np.abs(np.sin(4.0 * ang)) < 0.14) & (ys >= 46) & (ys <= 88) & (r >= base_r + belly - 1.2)
    mat[vein] = k.block("float")
    cryst = (np.abs(np.cos(4.0 * ang + 0.4)) > 0.92) & (ys >= 112) & (ys <= 121) & (r >= base_r + flare - 1.4)
    mat[cryst] = k.block("crystal_white")
    view[solid] = mat[solid]

    # Lower launch rock (top y=42, 12 blocks below Nest trapdoor y=54).
    floating_rock(w, (cx, cz + 6), top_y=42, rx=7, rz=6, depth=8,
                  spires=2, grass=True, float_veins=True, seed=1)
    B(w, (cx - 2, 42, cz + 5), (cx + 2, 42, cz + 8), "old_slab")
    B(w, (cx - 2, 43, cz + 5), (cx + 2, 47, cz + 8), "air")
    pennant_pole(w, (cx + 4, 43, cz + 8), height=5, color="cloth_orange", length=3)

    _nest_house(w)
    _spiral_stair(w)
    _heart_room(w)
