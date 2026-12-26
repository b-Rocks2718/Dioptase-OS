"""The Hearts staging world (WORLD_HEARTS): a 3 x 3 grid of 78 x 78 cutouts
around the seven hearts and the breached Rind wall, so the second ending cuts
instantly between all eight opening shots without reloading a world mid-score.

Build this world last. It reads finished data/*.geo files directly;
whenever any of underwood, still_sea, drift, works, hush, ember, nursery, or
rind changes, rebuild hearts (`python3 tools/build_world.py hearts`).
"""
import struct
from pathlib import Path
import numpy as np
import worldkit as k

B = k.brick
DATA_DIR = Path(__file__).resolve().parents[2] / "data"

# (tile_gx, tile_gz, world_name, src_x, src_y, src_z, view_dir_z)
# view_dir_z: +1 means camera sits south (+z) looking north; -1 means north (-z) looking south.
FIELDS = [
    (0, 0, "underwood", 120, 80, 120, +1),
    (1, 0, "still_sea", 120,  6, 120, +1),
    (2, 0, "drift",     120, 95, 124, +1),
    (0, 1, "works",     120, 10, 120, +1),
    (1, 1, "hush",      120, 34, 120, +1),
    (2, 1, "ember",     120, 22, 146, -1),
    (0, 2, "nursery",   154, 35, 115, -1),
]


def _read_vox(name):
    """Decode a finished data/<name>.geo into a uint8 (240, 240, 128) [x, z, y] array."""
    path = DATA_DIR / f"{name}.geo"
    data = path.read_bytes()
    magic, ver, nmarks, ncols, nreg = struct.unpack_from("<5I", data, 0)
    if magic != 0x324F4547:
        raise ValueError(f"{path} is not a GEO2 file")
    raw = np.frombuffer(data[64:64 + ncols], dtype=np.uint8).reshape(-1, 2)
    return np.repeat(raw[:, 0], raw[:, 1]).reshape(240, 240, 128).transpose(1, 0, 2)


def _copy_field(w, gx, gz, src, sx, sz):
    """Copy a 78 x 78 x 128 slice centered on (sx, sz) into tile (gx, gz)."""
    dx0 = gx * 80 + 1
    dz0 = gz * 80 + 1
    cx = gx * 80 + 40
    cz = gz * 80 + 40
    # Compute source bounds clipped safely to [0, 240).
    for lx in range(78):
        ox = sx + (dx0 + lx - cx)
        if not (0 <= ox < 240):
            continue
        for lz in range(78):
            oz = sz + (dz0 + lz - cz)
            if not (0 <= oz < 240):
                continue
            w.type[dx0 + lx, dz0 + lz, :] = src[ox, oz, :]


def _copy_field_fast(w, gx, gz, src, sx, sz):
    """Vectorized copy of a 78 x 78 x 128 slice centered on (sx, sz) into tile (gx, gz)."""
    dx0, dz0 = gx * 80 + 1, gz * 80 + 1
    cx, cz = gx * 80 + 40, gz * 80 + 40
    x_src0 = sx + (dx0 - cx)
    z_src0 = sz + (dz0 - cz)
    x_src1 = x_src0 + 78
    z_src1 = z_src0 + 78
    # Clip to [0, 240).
    cx0, cx1 = max(0, x_src0), min(240, x_src1)
    cz0, cz1 = max(0, z_src0), min(240, z_src1)
    tx0, tz0 = dx0 + (cx0 - x_src0), dz0 + (cz0 - z_src0)
    w.type[tx0:tx0 + (cx1 - cx0), tz0:tz0 + (cz1 - cz0), :] = src[cx0:cx1, cz0:cz1, :]


def _carve_heart_stage(w, cx, cy, cz, view_dz, is_water=False):
    """Open a clean close-up sightline (2.5..4 blocks) directly before the figure
    and carve a narrow skylight shaft straight overhead so real morning light
    pours onto the waking heart while preserving the world's coloured backdrop.
    """
    # Clear figure standing core and narrow front viewing window (keep side and back crystal).
    B(w, (cx - 1, cy, cz - 1), (cx + 1, cy + 4, cz + 1), "air")
    z_a = cz + (1 if view_dz > 0 else -5)
    z_b = cz + (5 if view_dz > 0 else -1)
    B(w, (cx - 1, cy, z_a), (cx + 1, cy + 4, z_b), "air")
    # Ensure solid floor directly beneath figure & camera.
    if w.type[cx, cz, cy - 1] == 0:
        B(w, (cx - 1, cy - 1, cz - 1), (cx + 1, cy - 1, cz + 1), "old_slab")
    if is_water:
        # Keep camera pocket dry so underwater fog does not obscure the close-up.
        B(w, (cx - 2, cy, cz + 1), (cx + 2, cy + 5, cz + 6), "air")
    # Narrow overhead skylight shaft admitting real directional daylight onto the figure.
    if cy + 5 < 127:
        B(w, (cx - 1, cy + 5, cz - 1), (cx + 1, 127, cz + 1), "air")


def _build_rind_breach(w):
    """Build Field (1, 2) centered at (120, 59, 200): the dark Rind wall with a
    real jagged irregular breach opening out to sunlit morning sky, so real
    daylight floods across the dark floor around the standing figure.
    """
    src = _read_vox("rind")
    _copy_field_fast(w, 1, 2, src, 222, 120)
    cx, cy, cz = 120, 59, 200

    # Keep the interior chamber (x = 82..121) roofed in deep dark rind_black so
    # all ambient light enters strictly through the jagged breach opening.
    B(w, (82, 72, 162), (123, 76, 238), "rind_black")
    B(w, (82, 59, 162), (121, 71, 238), "air")
    B(w, (82, 56, 162), (122, 58, 238), "rind_black")
    # Subtle smooth basalt floor apron just inside the opening so incoming light catches it.
    B(w, (112, 58, 194), (122, 58, 206), "basalt")
    # Dark shadow strip behind the figure's feet stretching west away from the hole.
    B(w, (113, 58, 199), (119, 58, 201), "rind_black")

    # Thick dark eastern rind wall (x = 122..126) rising to the ceiling.
    B(w, (122, 58, 162), (126, 76, 238), "rind_black")
    # Carve a jagged, irregular breach through the wall (x = 122..126).
    B(w, (122, 59, 199), (126, 62, 201), "air")
    B(w, (122, 60, 198), (125, 62, 202), "air")
    B(w, (123, 63, 199), (126, 63, 201), "air")
    B(w, (122, 63, 200), (126, 64, 200), "air")
    # Rough broken stone teeth & fallen gravel rubble framing the irregular edges.
    B(w, (122, 59, 198), (123, 59, 198), "stone")
    B(w, (122, 59, 202), (124, 59, 202), "gravel")
    B(w, (122, 63, 199), (122, 63, 199), "stone")
    B(w, (122, 62, 202), (123, 62, 202), "stone")
    B(w, (123, 64, 201), (124, 64, 201), "stone")
    B(w, (121, 59, 198), (121, 59, 198), "gravel")
    B(w, (121, 59, 202), (121, 59, 202), "stone")

    # Open morning sky-well outside the breach (x = 127..158): pure air up to y=127
    # with sunlit snow and pale stone slope so morning light pours in.
    B(w, (127, 59, 162), (158, 127, 238), "air")
    B(w, (127, 56, 162), (158, 58, 238), "snow")
    for dx in range(1, 28):
        sy = 58 + min(12, dx // 2)
        B(w, (127 + dx, 56, 162), (127 + dx, sy, 238), "stone")
        B(w, (127 + dx, sy, 162), (127 + dx, sy, 238), "snow")
    # Warm daylight sky glow right outside the opening rim so edges gleam bright.
    B(w, (127, 58, 198), (132, 58, 202), "snow")


def build():
    """Assemble all seven heart cutouts and the sunlit Rind breach into hearts.geo."""
    w = k.World("hearts", seed=911)
    # Every column in region 1 so daylight wakes uniformly across all 8 cutouts.
    w.region[:, :] = 1
    w.type[:, :, :3] = k.block("rind_black")

    for gx, gz, name, sx, sy, sz, vdz in FIELDS:
        src = _read_vox(name)
        _copy_field_fast(w, gx, gz, src, sx, sz)
        cx, cz = gx * 80 + 40, gz * 80 + 40
        _carve_heart_stage(w, cx, sy, cz, vdz, is_water=(name == "still_sea"))

    _build_rind_breach(w)

    # Solid 1-block isolation walls on all 3x3 tile seams so light never bleeds across fields.
    for s in (0, 79, 80, 159, 160, 239):
        w.type[s, :, :] = k.block("rind_black")
        w.type[:, s, :] = k.block("rind_black")

    w.mark("start", 120.5, 59, 200.5, yaw=0)
    return w
