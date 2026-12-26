"""First-person held item sprites for GEODE 2 (data/held.dat + held.h).

Sculpts the player's three picks, bare hands (right & left), cupped block hand,
multi-stage health lamp (flare, full breathing, high, mid, low, guttering, dark),
Hush bell with clapper, gliding kite canopy + crossbar, and ship's helm hands as
3D voxel models, then raycasts each pose into flat 320x240 palette sprites under
one upper-left directional light with clean dark outlines. Output uses the exact
ICN2 binary layout of data/icons.dat (index 0 transparent, 1..255 from
data/textures.dat).

Usage:
    python3 tools/held.py
    python3 tools/held.py --sheet out.png
"""
import argparse
import math
import os
import struct
import sys
import time
import numpy as np
from PIL import Image, ImageDraw

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
GAME_DIR = os.path.dirname(TOOLS_DIR)
DATA_DIR = os.path.join(GAME_DIR, "data")
HELD_DAT = os.path.join(DATA_DIR, "held.dat")
HELD_H = os.path.join(GAME_DIR, "held.h")

if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import vox
import gen_models

HELD_MAGIC = 0x324E4349  # Exact flat-sprite container layout of icons.dat.

SLEEVE_DARK = (0.16, 0.19, 0.25)
SLEEVE_MID = (0.26, 0.30, 0.38)
CUFF_TRIM = (0.64, 0.66, 0.60)
SKIN_LIGHT = (0.84, 0.76, 0.66)
SKIN_MID = (0.68, 0.58, 0.48)
LEATHER = (0.34, 0.21, 0.12)
IRON_DARK = (0.22, 0.24, 0.29)
IRON_MID = (0.46, 0.50, 0.56)
IRON_BRIGHT = (0.78, 0.82, 0.88)
GOLD_MID = (0.78, 0.58, 0.18)
GOLD_BRIGHT = (0.98, 0.84, 0.38)
WOOD_MID = (0.54, 0.36, 0.19)
WOOD_DARK = (0.34, 0.22, 0.12)
MINT_GLOW = (0.58, 1.00, 0.82)
CYAN_GLOW = (0.38, 0.82, 1.00)
WARM_FLAME = (1.00, 0.90, 0.54)
WARM_CORE = (1.00, 0.98, 0.86)
AMBER_DIM = (0.96, 0.62, 0.18)
EMBER_LOW = (0.92, 0.38, 0.14)


def _smooth_normals(filled):
    """Estimate smooth outward surface normals from local 3x3x3 occupancy."""
    f = filled.astype(np.float32)
    p = np.pad(f, 1, mode="constant", constant_values=0.0)
    gx = np.zeros_like(f)
    gy = np.zeros_like(f)
    gz = np.zeros_like(f)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                if dx == 0 and dy == 0 and dz == 0:
                    continue
                w = 1.0 / math.sqrt(dx * dx + dy * dy + dz * dz)
                nb = p[1 + dx:1 + dx + f.shape[0], 1 + dy:1 + dy + f.shape[1], 1 + dz:1 + dz + f.shape[2]]
                gx -= nb * (dx * w)
                gy -= nb * (dy * w)
                gz -= nb * (dz * w)
    nlen = np.sqrt(gx * gx + gy * gy + gz * gz)
    safe = np.where(nlen > 1e-4, nlen, 1.0)
    return gx / safe, gy / safe, gz / safe


def _render_voxel_sprite(
    canvas,
    out_w,
    out_h,
    cam_pos,
    cam_target,
    fov_deg,
    mapper,
    dark_idx,
    clip_bottom=True,
    clip_side="none",
    clip_top=False,
    point_light=None,
):
    """Raycast a 3D voxel Canvas into an indexed 2D sprite with upper-left light."""
    cam_pos = np.asarray(cam_pos, dtype=np.float32)
    cam_target = np.asarray(cam_target, dtype=np.float32)
    fwd = cam_target - cam_pos
    fwd /= max(1e-6, float(np.linalg.norm(fwd)))
    up0 = np.array([0.0, 1.0, 0.0], dtype=np.float32)
    right = np.cross(fwd, up0)
    right /= max(1e-6, float(np.linalg.norm(right)))
    up = np.cross(right, fwd)

    light_dir = (-0.62 * right + 0.66 * up - 0.42 * fwd).astype(np.float32)
    light_dir /= float(np.linalg.norm(light_dir))

    tan_h = math.tan(math.radians(fov_deg) * 0.5)
    aspect = out_w / float(out_h)
    u = ((np.arange(out_w, dtype=np.float32) + 0.5) / out_w * 2.0 - 1.0) * (tan_h * aspect)
    v = (1.0 - (np.arange(out_h, dtype=np.float32) + 0.5) / out_h * 2.0) * tan_h
    uu, vv = np.meshgrid(u, v)

    rdx = fwd[0] + right[0] * uu + up[0] * vv
    rdy = fwd[1] + right[1] * uu + up[1] * vv
    rdz = fwd[2] + right[2] * uu + up[2] * vv
    rlen = np.sqrt(rdx * rdx + rdy * rdy + rdz * rdz)
    rdx, rdy, rdz = rdx / rlen, rdy / rlen, rdz / rlen

    ox = cam_pos[0] + canvas.cx
    oy = cam_pos[1]
    oz = cam_pos[2] + canvas.cz
    W, H, D = canvas.w, canvas.h, canvas.d

    def slab(o, d, lo, hi):
        inv = np.where(np.abs(d) > 1e-6, 1.0 / np.where(np.abs(d) > 1e-6, d, 1.0), 1e9)
        t0 = (lo - o) * inv
        t1 = (hi - o) * inv
        return np.minimum(t0, t1), np.maximum(t0, t1)

    tx0, tx1 = slab(ox, rdx, 0.0, float(W))
    ty0, ty1 = slab(oy, rdy, 0.0, float(H))
    tz0, tz1 = slab(oz, rdz, 0.0, float(D))
    tmin = np.maximum(0.05, np.maximum(tx0, np.maximum(ty0, tz0)))
    tmax = np.minimum(tx1, np.minimum(ty1, tz1))
    valid_ray = tmax > tmin

    hit = np.zeros((out_h, out_w), dtype=bool)
    hit_ix = np.zeros((out_h, out_w), dtype=np.int32)
    hit_iy = np.zeros((out_h, out_w), dtype=np.int32)
    hit_iz = np.zeros((out_h, out_w), dtype=np.int32)

    ys_v, xs_v = np.where(valid_ray)
    if len(xs_v) > 0:
        t0_v = tmin[ys_v, xs_v]
        t1_v = tmax[ys_v, xs_v]
        dx_v = rdx[ys_v, xs_v]
        dy_v = rdy[ys_v, xs_v]
        dz_v = rdz[ys_v, xs_v]
        max_span = float((t1_v - t0_v).max())
        step = 0.42
        n_steps = int(math.ceil(max_span / step)) + 2
        alive = np.ones(len(xs_v), dtype=bool)
        for s in range(n_steps):
            if not np.any(alive):
                break
            idx_a = np.flatnonzero(alive)
            t = t0_v[idx_a] + s * step
            in_r = t <= t1_v[idx_a]
            if not np.any(in_r):
                break
            idx_b = idx_a[in_r]
            t_b = t[in_r]
            ix = np.floor(ox + dx_v[idx_b] * t_b).astype(np.int32)
            iy = np.floor(oy + dy_v[idx_b] * t_b).astype(np.int32)
            iz = np.floor(oz + dz_v[idx_b] * t_b).astype(np.int32)
            inside = (ix >= 0) & (ix < W) & (iy >= 0) & (iy < H) & (iz >= 0) & (iz < D)
            idx_c = idx_b[inside]
            if len(idx_c) == 0:
                continue
            ix, iy, iz = ix[inside], iy[inside], iz[inside]
            occ = canvas.filled[ix, iy, iz]
            if np.any(occ):
                got = idx_c[occ]
                py = ys_v[got]
                px = xs_v[got]
                hit[py, px] = True
                hit_ix[py, px] = ix[occ]
                hit_iy[py, px] = iy[occ]
                hit_iz[py, px] = iz[occ]
                alive[got] = False

    out = np.zeros((out_h, out_w), dtype=np.uint8)
    if not np.any(hit):
        return out

    nx, ny, nz = _smooth_normals(canvas.filled)
    hy, hx = np.where(hit)
    ix, iy, iz = hit_ix[hy, hx], hit_iy[hy, hx], hit_iz[hy, hx]
    base_rgb = canvas.rgb[ix, iy, iz].copy()
    gkind = canvas.glow[ix, iy, iz]

    ndotl = nx[ix, iy, iz] * light_dir[0] + ny[ix, iy, iz] * light_dir[1] + nz[ix, iy, iz] * light_dir[2]
    shade = np.select(
        [ndotl > 0.52, ndotl > 0.14, ndotl > -0.26],
        [1.15, 0.94, 0.72],
        0.50,
    ).astype(np.float32)

    lit_rgb = np.clip(base_rgb * shade[:, None], 0.0, 1.0)

    if point_light is not None:
        lp, lrad, lcol, strength = point_light
        wx = ix + 0.5 - canvas.cx
        wy = iy + 0.5
        wz = iz + 0.5 - canvas.cz
        d2 = (wx - lp[0]) ** 2 + (wy - lp[1]) ** 2 + (wz - lp[2]) ** 2
        fall = np.clip(1.0 - np.sqrt(d2) / lrad, 0.0, 1.0) ** 1.5
        lit_rgb = np.clip(lit_rgb + fall[:, None] * np.asarray(lcol, dtype=np.float32) * strength, 0.0, 1.0)

    is_glow = gkind > 0
    lit_rgb[is_glow] = base_rgb[is_glow]

    rgb12 = np.clip(np.rint(lit_rgb * 15.0), 0, 15).astype(np.int32)
    packed = rgb12[:, 0] | (rgb12[:, 1] << 4) | (rgb12[:, 2] << 8) | (gkind.astype(np.int32) << 12)
    uniq, inv = np.unique(packed, return_inverse=True)
    mapped = np.empty(len(uniq), dtype=np.uint8)
    for i, u_val in enumerate(uniq):
        u_val = int(u_val)
        mapped[i] = mapper.lookup(u_val & 15, (u_val >> 4) & 15, (u_val >> 8) & 15, (u_val >> 12) & 15)
    out[hy, hx] = mapped[inv]

    occ = out > 0
    dil = occ.copy()
    dil[1:, :] |= occ[:-1, :]
    dil[:-1, :] |= occ[1:, :]
    dil[:, 1:] |= occ[:, :-1]
    dil[:, :-1] |= occ[:, 1:]
    outline = dil & ~occ
    if clip_bottom:
        outline[-1, :] = False
    if clip_top:
        outline[0, :] = False
    if clip_side == "right":
        outline[:, -1] = False
    elif clip_side == "left":
        outline[:, 0] = False
    elif clip_side == "both":
        outline[:, 0] = False
        outline[:, -1] = False
    out[outline] = dark_idx
    return out


# ---------------------------------------------------------------------------
# 3D voxel builders
# ---------------------------------------------------------------------------

def _add_forearm_and_hand(c, wrist_pos, rot, grip="tool", left=False):
    """Sculpt a sleeved forearm, cuff trim, and expressive gloved hand."""
    sx = -1.0 if left else 1.0

    def w(x, y, z):
        return wrist_pos + rot @ np.array([sx * x, y, z], dtype=np.float32)

    c.capsule(w(5.5, -30.0, -5.5), w(0.6, -4.0, -1.0), 5.6, 4.1, SLEEVE_MID)
    c.capsule(w(1.4, -6.5, -1.6), w(0.4, -3.2, -0.8), 4.5, 4.4, CUFF_TRIM)
    c.ellipsoid(w(0.0, 0.5, 0.2), (3.6, 3.8, 3.0), SKIN_MID, rot=rot)
    if grip == "tool":
        for fy in (-1.6, -0.2, 1.2, 2.6):
            a = w(-2.2, fy, 0.6)
            b = w(-3.0, fy + 0.3, 3.6)
            tip = w(-0.2, fy + 0.2, 4.6)
            c.capsule(a, b, 1.15, 1.05, SKIN_LIGHT)
            c.capsule(b, tip, 1.05, 0.90, SKIN_MID)
        c.capsule(w(2.4, 0.6, 1.2), w(1.2, 3.0, 3.6), 1.25, 1.05, SKIN_LIGHT)
        c.capsule(w(1.2, 3.0, 3.6), w(-1.4, 2.8, 4.2), 1.05, 0.90, SKIN_LIGHT)
    elif grip == "open":
        for fx, flen in ((-2.7, 6.8), (-0.9, 8.2), (1.0, 7.6), (2.7, 6.0)):
            base = w(fx, 3.0, 0.4)
            mid = w(fx * 1.12, 3.0 + flen * 0.55, 1.6)
            tip = w(fx * 1.18, 3.0 + flen, 2.8)
            c.capsule(base, mid, 1.12, 0.98, SKIN_LIGHT)
            c.capsule(mid, tip, 0.98, 0.80, SKIN_LIGHT)
        c.capsule(w(-3.0, 0.4, 0.8), w(-6.0, 3.0, 2.2), 1.30, 1.05, SKIN_LIGHT)
        c.capsule(w(-6.0, 3.0, 2.2), w(-7.4, 5.4, 3.2), 1.05, 0.85, SKIN_LIGHT)
    elif grip == "cup":
        # Palm turned upward-forward like a tray cradling a held block cube.
        c.ellipsoid(w(-1.2, 1.6, 2.4), (4.0, 2.2, 3.8), SKIN_LIGHT, rot=rot)
        for fx in (-3.2, -1.2, 0.8, 2.6):
            c.capsule(w(fx, 1.4, 4.2), w(fx * 0.95, 3.2, 6.8), 1.05, 0.85, SKIN_LIGHT)
        c.capsule(w(-3.6, 1.8, 1.2), w(-5.8, 3.6, 3.6), 1.15, 0.90, SKIN_LIGHT)
    elif grip == "bail":
        c.capsule(w(0.0, 2.4, 1.4), w(-2.8, 3.2, 2.6), 1.25, 1.05, SKIN_LIGHT)
        for fy in (-1.0, 0.5, 2.0):
            c.capsule(w(-2.0, fy, 0.8), w(-3.0, fy + 0.4, 3.4), 1.10, 0.98, SKIN_LIGHT)
            c.capsule(w(-3.0, fy + 0.4, 3.4), w(-0.4, fy + 0.2, 4.0), 0.98, 0.85, SKIN_MID)


def _sculpt_pick_pose(level, pose_idx):
    """Build one of 6 swing frames for pick 1 (iron), 2 (brass), or 3 (crystal)."""
    frames = [
        ((7.0, 24.0, 0.0),   (10.0, -34.0, 22.0)),
        ((10.5, 28.0, -3.0), (-12.0, -24.0, 32.0)),
        ((13.0, 32.0, -5.0), (-28.0, -18.0, 42.0)),
        ((1.5, 25.5, 3.0),   (28.0, -44.0, -4.0)),
        ((-0.5, 20.5, 5.0),  (46.0, -44.0, -18.0)),
        ((3.0, 22.0, 1.5),   (24.0, -38.0, 8.0)),
    ]
    pos, ang = frames[pose_idx]
    c = vox.Canvas(64, 64, 68)
    rot = vox.rot_matrix(pitch=ang[0], yaw=ang[1], roll=ang[2])
    ctr = np.array(pos, dtype=np.float32)

    def w(x, y, z):
        return ctr + rot @ np.array([x, y, z], dtype=np.float32)

    _add_forearm_and_hand(c, w(1.2, -3.0, -1.6), rot, grip="tool", left=False)

    haft_col = (WOOD_MID, (0.64, 0.44, 0.22), (0.24, 0.44, 0.48))[level]
    c.capsule(w(-0.2, -12.0, 2.4), w(-0.2, 16.5, 2.4), 1.45, 1.35, haft_col)
    c.capsule(w(-0.2, -5.5, 2.4), w(-0.2, 2.0, 2.4), 1.65, 1.60, LEATHER)

    ferr_col = (IRON_DARK, GOLD_MID, GOLD_BRIGHT)[level]
    c.round_box(w(-0.2, 15.2, 2.4), (2.3, 2.5, 2.7), 0.5, ferr_col, rot=rot)
    if level >= 1:
        c.cylinder(w(-0.2, 11.4, 2.4), w(-0.2, 13.2, 2.4), 1.80, GOLD_BRIGHT)
        c.ellipsoid(w(-2.0, 15.2, 2.4), (1.15, 1.25, 1.15), MINT_GLOW, glow=vox.GLOW_OWN)

    head_col = (IRON_MID, GOLD_MID, (0.22, 0.58, 0.50))[level]
    edge_col = (IRON_BRIGHT, GOLD_BRIGHT, MINT_GLOW)[level]
    edge_glow = vox.GLOW_OWN if level == 2 else vox.GLOW_NONE

    f0 = w(-0.2, 15.6, 3.8)
    f1 = w(-0.2, 14.0, 11.2)
    f2 = w(-0.2, 9.0, 17.6)
    c.capsule(f0, f1, 2.1, 1.7, head_col)
    c.capsule(f1, f2, 1.7, 0.65, head_col)

    b0 = w(-0.2, 15.6, 1.0)
    b1 = w(-0.2, 14.4, -6.0)
    b2 = w(-0.2, 11.0, -11.4)
    c.capsule(b0, b1, 2.0, 1.6, head_col)
    c.capsule(b1, b2, 1.6, 0.80, head_col)

    c.capsule(w(-0.2, 17.0, 4.0), w(-0.2, 15.2, 11.4), 0.85, 0.72, edge_col, glow=edge_glow)
    c.capsule(w(-0.2, 15.2, 11.4), f2, 0.72, 0.60, edge_col, glow=edge_glow)

    if level == 2:
        c.capsule(w(-0.2, 12.8, 9.2), w(-0.2, 7.2, 16.0), 1.25, 0.62, CYAN_GLOW, glow=vox.GLOW_OWN)
        c.capsule(w(-0.2, 16.8, -2.0), b2, 0.80, 0.60, GOLD_BRIGHT)

    return c


def _sculpt_bare_hand(pose_idx, left=False, cup=False):
    """Build a bare right (or mirrored left) hand pose, or cupped block-holding hand."""
    frames = [
        ((7.5, 25.0, 0.0),   (14.0, -28.0, 14.0)),
        ((10.5, 27.5, -3.5), (0.0, -20.0, 24.0)),
        ((12.5, 29.5, -5.5), (-12.0, -14.0, 32.0)),
        ((2.5, 25.5, 5.5),   (30.0, -30.0, -2.0)),
        ((0.5, 23.5, 7.0),   (38.0, -26.0, -10.0)),
        ((4.5, 25.5, 3.0),   (24.0, -28.0, 4.0)),
    ]
    pos, ang = frames[pose_idx]
    if left:
        pos = (-pos[0], pos[1], pos[2])
        ang = (ang[0], -ang[1], -ang[2])
    c = vox.Canvas(60, 60, 64)
    rot = vox.rot_matrix(pitch=ang[0], yaw=ang[1], roll=ang[2])
    _add_forearm_and_hand(c, np.array(pos, dtype=np.float32), rot, grip="cup" if cup else "open", left=left)
    return c


def _sculpt_left_lamp(stage="full", frame_idx=0):
    """Build the small caged lamp in the left hand at any health/flame stage.

    stage is one of: 'flare', 'full', 'high', 'mid', 'low', 'gutter0', 'gutter1', 'dark'.
    Flame height, core brightness, and warm bounce onto the iron cage all shrink
    progressively so the player reads their health directly from the lamp.
    """
    bob_y = (0.0, 1.4, 0.6)[frame_idx % 3] if stage == "full" else (0.8 if stage == "flare" else 0.0)
    sway_r = (0.0, 3.2, -2.2)[frame_idx % 3] if stage == "full" else 0.0
    if stage == "gutter0":
        bob_y, sway_r = -0.6, -4.0
    elif stage == "gutter1":
        bob_y, sway_r = -1.2, 3.5

    c = vox.Canvas(56, 56, 72)
    hpos = np.array([-8.0, 25.5 + bob_y, -2.5], dtype=np.float32)
    hrot = vox.rot_matrix(pitch=18.0, yaw=30.0, roll=-14.0 + sway_r * 0.5)
    _add_forearm_and_hand(c, hpos, hrot, grip="bail", left=True)

    lctr = np.array([1.2, 23.0 + bob_y, 2.5], dtype=np.float32)
    c.torus(lctr + np.array([0.0, 11.4, 0.0]), 3.0, 0.90, GOLD_MID, rot=vox.rot_matrix(pitch=90.0))
    c.cone(lctr + np.array([0.0, 6.2, 0.0]), lctr + np.array([0.0, 10.4, 0.0]), 7.0, 1.9, IRON_DARK)
    c.cylinder(lctr + np.array([0.0, 5.4, 0.0]), lctr + np.array([0.0, 6.5, 0.0]), 7.3, GOLD_MID)

    for sx in (-4.9, 4.9):
        for sz in (-4.9, 4.9):
            c.capsule(lctr + np.array([sx, -5.8, sz]), lctr + np.array([sx, 5.8, sz]), 1.0, 1.0, IRON_DARK)

    c.cone(lctr + np.array([0.0, -8.8, 0.0]), lctr + np.array([0.0, -5.5, 0.0]), 7.2, 6.0, IRON_DARK)
    c.cylinder(lctr + np.array([0.0, -6.2, 0.0]), lctr + np.array([0.0, -5.0, 0.0]), 6.4, GOLD_MID)

    # Dark unlit crystal spine always sits underneath when flame shrinks.
    if stage in ("dark", "gutter0", "gutter1", "low", "mid"):
        c.cone(lctr, lctr + np.array([0.0, 4.5, 0.0]), 2.8, 0.6, (0.18, 0.24, 0.32))
        c.cone(lctr, lctr + np.array([0.0, -4.2, 0.0]), 2.8, 0.8, (0.14, 0.19, 0.26))

    plight = None
    if stage == "flare":
        c.cone(lctr, lctr + np.array([0.0, 5.6, 0.0]), 4.0, 0.9, WARM_FLAME, glow=vox.GLOW_OWN)
        c.cone(lctr, lctr + np.array([0.0, -4.6, 0.0]), 4.0, 1.0, WARM_FLAME, glow=vox.GLOW_OWN)
        c.ellipsoid(lctr + np.array([0.0, 0.6, 0.0]), (3.0, 3.6, 3.0), WARM_CORE, glow=vox.GLOW_OWN)
        plight = (lctr, 24.0, (1.0, 0.88, 0.52), 0.72)
    elif stage == "full":
        pulse = (0.0, 0.65, -0.35)[frame_idx % 3]
        c.cone(lctr, lctr + np.array([0.0, 4.8 + pulse, 0.0]), 3.5, 0.72, WARM_FLAME, glow=vox.GLOW_OWN)
        c.cone(lctr, lctr + np.array([0.0, -4.4, 0.0]), 3.5, 0.90, WARM_FLAME, glow=vox.GLOW_OWN)
        c.ellipsoid(lctr + np.array([0.0, 0.4, 0.0]), (2.4, 2.9 + pulse * 0.4, 2.4), WARM_CORE, glow=vox.GLOW_OWN)
        plight = (lctr, 18.0, (1.0, 0.78, 0.36), 0.48)
    elif stage == "high":
        c.cone(lctr, lctr + np.array([0.0, 3.9, 0.0]), 3.0, 0.65, WARM_FLAME, glow=vox.GLOW_OWN)
        c.cone(lctr, lctr + np.array([0.0, -3.4, 0.0]), 3.0, 0.80, AMBER_DIM, glow=vox.GLOW_OWN)
        c.ellipsoid(lctr + np.array([0.0, 0.2, 0.0]), (1.8, 2.1, 1.8), WARM_CORE, glow=vox.GLOW_OWN)
        plight = (lctr, 15.0, (1.0, 0.72, 0.30), 0.35)
    elif stage == "mid":
        c.cone(lctr + np.array([0.0, -0.8, 0.0]), lctr + np.array([0.0, 2.6, 0.0]), 2.4, 0.55, AMBER_DIM, glow=vox.GLOW_OWN)
        c.ellipsoid(lctr + np.array([0.0, -0.4, 0.0]), (1.5, 1.5, 1.5), WARM_FLAME, glow=vox.GLOW_OWN)
        plight = (lctr, 12.0, (1.0, 0.58, 0.22), 0.22)
    elif stage == "low":
        c.ellipsoid(lctr + np.array([0.0, -1.6, 0.0]), (1.8, 1.9, 1.8), EMBER_LOW, glow=vox.GLOW_OWN)
        c.ellipsoid(lctr + np.array([0.0, -1.2, 0.0]), (1.1, 1.1, 1.1), AMBER_DIM, glow=vox.GLOW_OWN)
        plight = (lctr, 9.0, (0.96, 0.42, 0.14), 0.14)
    elif stage == "gutter0":
        c.ellipsoid(lctr + np.array([0.6, -2.4, 0.4]), (1.4, 1.4, 1.4), EMBER_LOW, glow=vox.GLOW_OWN)
        plight = (lctr, 7.0, (0.90, 0.30, 0.10), 0.08)
    elif stage == "gutter1":
        c.ellipsoid(lctr + np.array([-0.8, -3.0, 0.2]), (1.0, 1.0, 1.0), EMBER_LOW, glow=vox.GLOW_OWN)
    return c, plight


def _sculpt_left_bell(frame_idx):
    """Build the cast brass bell of the Hush held mouth-downward in the left hand."""
    bell_roll = (6.0, 28.0, -24.0)[frame_idx]
    bell_pitch = (6.0, -14.0, 18.0)[frame_idx]
    clap_roll = (0.0, 16.0, -34.0)[frame_idx]
    ringing = frame_idx == 2

    c = vox.Canvas(56, 56, 72)
    hpos = np.array([-6.5, 29.0, -1.0], dtype=np.float32)
    hrot = vox.rot_matrix(pitch=14.0 + bell_pitch * 0.4, yaw=28.0, roll=-10.0 + bell_roll * 0.3)
    _add_forearm_and_hand(c, hpos, hrot, grip="tool", left=True)

    brot = vox.rot_matrix(pitch=bell_pitch, yaw=18.0, roll=bell_roll)
    pivot = np.array([0.5, 31.5, 2.2], dtype=np.float32)

    def bw(x, y, z):
        return pivot + brot @ np.array([x, y, z], dtype=np.float32)

    c.capsule(bw(0.0, 6.0, 0.0), bw(0.0, -1.5, 0.0), 1.6, 1.4, WOOD_DARK)
    c.ellipsoid(bw(0.0, 6.6, 0.0), (2.1, 1.5, 2.1), GOLD_MID)
    c.ellipsoid(bw(0.0, -2.0, 0.0), (3.8, 2.6, 3.8), GOLD_BRIGHT)
    c.cone(bw(0.0, -13.5, 0.0), bw(0.0, -2.0, 0.0), 8.6, 3.4, GOLD_MID)
    c.carve_sdf(vox.sd_cone(c.gx, c.gy, c.gz, bw(0.0, -14.5, 0.0), bw(0.0, -5.0, 0.0), 7.2, 2.4))
    c.torus(bw(0.0, -13.2, 0.0), 8.2, 1.15, WARM_FLAME if ringing else GOLD_BRIGHT,
            glow=vox.GLOW_OWN if ringing else vox.GLOW_NONE, rot=brot)

    crot = brot @ vox.rot_matrix(roll=clap_roll)
    c_tip = pivot + crot @ np.array([0.0, -16.2, 0.0], dtype=np.float32)
    c.capsule(bw(0.0, -4.5, 0.0), c_tip, 0.85, 0.85, IRON_DARK)
    c.ellipsoid(c_tip, (2.3, 2.3, 2.3), WARM_CORE if ringing else IRON_BRIGHT,
                glow=vox.GLOW_OWN if ringing else vox.GLOW_NONE)

    plight = (c_tip, 16.0, (1.0, 0.86, 0.44), 0.45) if ringing else None
    return c, plight


def _render_kite_canopy(frame_idx, mapper, dark_idx):
    """Build the 320x38 underside of the white selenite kite cloth trembling in wind."""
    w, h = 320, 38
    img = np.zeros((h, w), dtype=np.uint8)
    cloth_hi = mapper.lookup(14, 14, 15, 0)
    cloth_mid = mapper.lookup(12, 12, 14, 0)
    cloth_shade = mapper.lookup(9, 10, 12, 0)
    rose_spar = mapper.lookup(13, 8, 9, 0)
    rose_dark = mapper.lookup(9, 5, 6, 0)
    cord_col = mapper.lookup(11, 10, 9, 0)

    # Arched wing profile dipping slightly lower toward the outer wingtips and trembling on frame 1.
    flutter = 1.6 if frame_idx == 1 else 0.0
    xs = np.arange(w, dtype=np.float32)
    nx = (xs - 159.5) / 159.5  # -1..+1 across screen
    # Soft vaulted canopy curve: 18 px deep in center, curving to 33 px near tips, fluttering subtly.
    edge_y = 17.5 + 15.0 * (nx * nx) + 1.8 * np.sin(nx * 9.0 + frame_idx * 2.4) + flutter * (nx * nx)
    edge_y = np.clip(edge_y, 10.0, h - 2.0)

    yy, xx = np.indices((h, w))
    inside = yy < edge_y[None, :]

    # Upper-left sunlit translucency across the underside cloth panels.
    shade_val = (1.0 - xx / 320.0) * 0.55 + (1.0 - yy / 36.0) * 0.45
    panel = np.where(shade_val > 0.62, cloth_hi, np.where(shade_val > 0.34, cloth_mid, cloth_shade))
    img[inside] = panel[inside]

    # Rose-tinted wooden centre spine and two diagonal bracing ribs across the canopy underside.
    img[(np.abs(xx - 160) <= 2) & inside] = rose_spar
    img[(np.abs(xx - 160) == 2) & inside] = rose_dark
    for sgn in (-1.0, 1.0):
        rib_y = 6.0 + 0.14 * np.abs(xx - 160) + (0.6 if frame_idx else 0.0)
        on_rib = (sgn * (xx - 160) > 0) & (np.abs(yy - rib_y) <= 1.3) & inside
        img[on_rib] = rose_spar
        # Pale taut rigging strings dropping off the lower edge toward the control bar.
        lx = int(160 + sgn * 56)
        for ry in range(int(edge_y[lx]) - 2, h):
            cx = int(lx - sgn * (ry - edge_y[lx]) * 0.35)
            if 0 <= cx < w:
                img[ry, cx] = cord_col

    # Crisp 1-pixel dark ink outline along the lower trailing cloth edge only.
    occ = img > 0
    below = np.zeros_like(occ)
    below[1:, :] = occ[:-1, :]
    img[below & ~occ] = dark_idx
    return img


def _sculpt_kite_bar():
    """Build both sleeved hands gripping the wooden kite bar across the lower center."""
    c = vox.Canvas(84, 48, 48)
    # Horizontal wooden control bar + taut vertical rigging cords rising up toward canopy.
    c.capsule((-22.0, 24.0, 4.0), (22.0, 24.0, 4.0), 1.55, 1.55, WOOD_MID)
    for sgn in (-1.0, 1.0):
        c.capsule((sgn * 16.0, 24.0, 4.0), (sgn * 19.0, 44.0, 4.0), 0.72, 0.68, CUFF_TRIM)
        rot = vox.rot_matrix(pitch=18.0, yaw=sgn * 14.0, roll=-sgn * 12.0)
        _add_forearm_and_hand(c, np.array([sgn * 13.0, 22.0, 1.5], dtype=np.float32),
                              rot, grip="tool", left=(sgn < 0))
    return c


def _sculpt_helm(turn_deg):
    """Build both hands resting low on the ship's brass-and-oak helm wheel."""
    c = vox.Canvas(84, 48, 52)
    wrot = vox.rot_matrix(pitch=22.0, roll=turn_deg)
    wctr = np.array([0.0, 10.0, 3.0], dtype=np.float32)
    # Curved top arc of the oak helm wheel + brass hub + protruding handles.
    c.torus(wctr, 19.0, 1.85, WOOD_MID, rot=wrot @ vox.rot_matrix(pitch=90.0))
    c.torus(wctr, 19.0, 1.05, GOLD_MID, rot=wrot @ vox.rot_matrix(pitch=90.0))
    for i in range(8):
        a = math.radians(i * 45.0 + turn_deg)
        p0 = wctr + wrot @ np.array([math.cos(a) * 5.0, math.sin(a) * 5.0, 0.0], dtype=np.float32)
        p1 = wctr + wrot @ np.array([math.cos(a) * 23.5, math.sin(a) * 23.5, 0.0], dtype=np.float32)
        c.capsule(p0, p1, 1.15, 0.95, WOOD_DARK)
        c.ellipsoid(p1, (1.4, 1.4, 1.4), GOLD_BRIGHT)
    # Both hands resting symmetrically on the upper rim of the wheel.
    for sgn in (-1.0, 1.0):
        rot = vox.rot_matrix(pitch=24.0, yaw=sgn * 18.0, roll=-sgn * 18.0)
        _add_forearm_and_hand(c, np.array([sgn * 15.0, 21.5, 1.0], dtype=np.float32),
                              rot, grip="tool", left=(sgn < 0))
    return c


def build_all():
    """Render all 44 first-person held sprites and return (items, pal, kind)."""
    t0 = time.time()
    pal, kind, pal_src = gen_models.load_palette()
    mapper = gen_models.PaletteMapper(pal, kind)
    dark_idx = mapper.lookup(1, 1, 2, 0)

    items = []
    cam_r = (0.0, 30.0, 52.0)
    tgt_r = (2.5, 29.0, 0.0)
    # 0..17: Picks 1..3 (6 frames each, 90x90).
    for lvl in range(3):
        for f in range(6):
            c = _sculpt_pick_pose(lvl, f)
            img = _render_voxel_sprite(c, 90, 90, cam_r, tgt_r, 42.0, mapper, dark_idx,
                                       clip_bottom=True, clip_side="right")
            items.append(("pick%d_%d" % (lvl + 1, f), img))

    # 18..23: Bare right hand (6 frames, 90x90).
    for f in range(6):
        c = _sculpt_bare_hand(f, left=False)
        img = _render_voxel_sprite(c, 90, 90, cam_r, (3.0, 26.5, 0.0), 40.0, mapper, dark_idx,
                                   clip_bottom=True, clip_side="right")
        items.append(("hand_%d" % f, img))

    # 24..27: Left-hand lamp full breathing (3) + dark (1) (52x72).
    cam_l = (0.0, 26.0, 48.0)
    tgt_l = (-2.0, 25.0, 0.0)
    for f in range(3):
        c, pl = _sculpt_left_lamp("full", f)
        img = _render_voxel_sprite(c, 52, 72, cam_l, tgt_l, 42.0, mapper, dark_idx,
                                   clip_bottom=True, clip_side="left", point_light=pl)
        items.append(("lamp_%d" % f, img))

    c_dk, _ = _sculpt_left_lamp("dark", 0)
    items.append(("lamp_dark", _render_voxel_sprite(c_dk, 52, 72, cam_l, tgt_l, 42.0, mapper, dark_idx,
                                                    clip_bottom=True, clip_side="left")))

    # 28..30: Left-hand bell of the Hush (3 frames, 52x72).
    for f in range(3):
        c, pl = _sculpt_left_bell(f)
        img = _render_voxel_sprite(c, 52, 72, cam_l, (-1.5, 25.0, 0.0), 44.0, mapper, dark_idx,
                                   clip_bottom=True, clip_side="left", point_light=pl)
        items.append(("bell_%d" % f, img))

    # 31..36: Lamp health stages (flare, high, mid, low, gutter0, gutter1, 52x72).
    for stage, name in (
        ("flare", "lamp_flare"),
        ("high", "lamp_high"),
        ("mid", "lamp_mid"),
        ("low", "lamp_low"),
        ("gutter0", "lamp_gutter_0"),
        ("gutter1", "lamp_gutter_1"),
    ):
        c, pl = _sculpt_left_lamp(stage, 0)
        img = _render_voxel_sprite(c, 52, 72, cam_l, tgt_l, 42.0, mapper, dark_idx,
                                   clip_bottom=True, clip_side="left", point_light=pl)
        items.append((name, img))

    # 37..38: Gliding kite underside cloth (320x38, 2 wind-tremble frames).
    for f in range(2):
        items.append(("kite_%d" % f, _render_kite_canopy(f, mapper, dark_idx)))

    # 39: Both hands on wooden kite bar (140x52).
    c_bar = _sculpt_kite_bar()
    items.append(("kite_bar", _render_voxel_sprite(
        c_bar, 140, 52, (0.0, 24.0, 56.0), (0.0, 22.0, 0.0), 34.0, mapper, dark_idx,
        clip_bottom=True, clip_side="none",
    )))

    # 40..41: Both hands on the ship's helm wheel (140x58, neutral & turned).
    for i, deg in enumerate((0.0, 18.0)):
        c_hm = _sculpt_helm(deg)
        items.append(("helm_%d" % i, _render_voxel_sprite(
            c_hm, 140, 58, (0.0, 25.0, 56.0), (0.0, 22.0, 0.0), 38.0, mapper, dark_idx,
            clip_bottom=True, clip_side="none",
        )))

    # 42: Cupped right hand cradling a block cube (90x90).
    c_cup = _sculpt_bare_hand(0, left=False, cup=True)
    items.append(("block_hand", _render_voxel_sprite(
        c_cup, 90, 90, cam_r, (3.0, 26.5, 0.0), 40.0, mapper, dark_idx,
        clip_bottom=True, clip_side="right",
    )))

    # 43: Bare left hand for underwater strokes & climbing (90x90).
    c_hl = _sculpt_bare_hand(0, left=True)
    items.append(("hand_l", _render_voxel_sprite(
        c_hl, 90, 90, cam_r, (-3.0, 26.5, 0.0), 40.0, mapper, dark_idx,
        clip_bottom=True, clip_side="left",
    )))

    print("Rendered %d held sprites (palette: %s) in %.2fs" % (len(items), pal_src, time.time() - t0))
    return items, pal, kind


def write_outputs(items):
    """Write data/held.dat (exact ICN2 layout) and held.h."""
    os.makedirs(DATA_DIR, exist_ok=True)
    n = len(items)
    header = bytearray(struct.pack("<II", HELD_MAGIC, n))
    body = bytearray()
    lines = [
        "/* Indices into held.dat, generated by tools/held.py -- do not edit. */",
        "#ifndef GEODE2_HELD_H",
        "#define GEODE2_HELD_H",
        "",
        "#define HELD_MAGIC 0x%08X" % HELD_MAGIC,
        "",
    ]
    for i, (name, arr) in enumerate(items):
        h, w = arr.shape
        abs_off = 8 + 12 * n + len(body)
        header += struct.pack("<HHIHH", w, h, abs_off, 0, 0)
        body += arr.tobytes()
        lines.append("#define HELD_%s %d" % (name.upper(), i))
    lines.append("")
    lines.append("#define HELD_COUNT %d" % n)
    lines.append("#endif")
    lines.append("")

    with open(HELD_DAT, "wb") as f:
        f.write(header)
        f.write(body)
    with open(HELD_H, "w") as f:
        f.write("\n".join(lines))

    raw = open(HELD_DAT, "rb").read()
    magic, cnt = struct.unpack_from("<II", raw, 0)
    assert magic == HELD_MAGIC and cnt == n
    for i, (name, arr) in enumerate(items):
        w, h, off, hx, hy = struct.unpack_from("<HHIHH", raw, 8 + i * 12)
        assert (h, w) == arr.shape and raw[off:off + w * h] == arr.tobytes(), name
    print("Wrote %s (%d B) and %s (%d sprites)" % (HELD_DAT, len(raw), HELD_H, n))


def write_sheet(items, pal, path):
    """Draw a contact sheet showing all 44 held sprites at 1:1 scale."""
    rgb_lut = np.clip(np.rint(pal * 255.0), 0, 255).astype(np.uint8)
    rows = [
        ("Pick 1 (iron)", items[0:6]),
        ("Pick 2 (brass)", items[6:12]),
        ("Pick 3 (crystal)", items[12:18]),
        ("Bare hand + block hand + left hand", items[18:24] + [items[42], items[43]]),
        ("Lamp health stages (flare -> full -> high -> mid -> low -> gutter -> dark)",
         [items[31], items[24], items[32], items[33], items[34], items[35], items[36], items[27]]),
        ("Bell + Kite bar + Helm hands", items[28:31] + [items[39], items[40], items[41]]),
        ("Gliding kite canopy (320x38)", [items[37], items[38]]),
    ]
    pad = 8
    sheet_w = 820
    row_hs = [114, 114, 114, 114, 98, 98, 66]
    sheet_h = 26 + sum(row_hs) + pad

    sheet = Image.new("RGB", (sheet_w, sheet_h), (20, 22, 28))
    draw = ImageDraw.Draw(sheet)
    draw.text((8, 6), "GEODE 2 first-person held sprites (44 sprites, 320x240 1:1)", fill=(230, 234, 240))

    y = 26
    for (title, group), rh in zip(rows, row_hs):
        draw.text((8, y + 2), title, fill=(185, 195, 210))
        x = 8
        for name, arr in group:
            h, w = arr.shape
            rgba = np.zeros((h, w, 4), dtype=np.uint8)
            occ = arr > 0
            rgba[occ, :3] = rgb_lut[arr[occ]]
            rgba[occ, 3] = 255
            tile = Image.fromarray(rgba, mode="RGBA")
            draw.rectangle([x, y + 16, x + w + 1, y + 16 + h + 1], fill=(16, 18, 24), outline=(44, 50, 62))
            sheet.paste(tile, (x + 1, y + 17), tile)
            draw.text((x + 2, y + 18 + h), name, fill=(150, 160, 176))
            x += w + pad
        y += rh

    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    sheet.save(path)
    print("Wrote held sheet: %s (%dx%d)" % (path, sheet_w, sheet_h))


def main():
    """CLI entry point for building held.dat, held.h, and optional preview sheet."""
    ap = argparse.ArgumentParser(description="Build GEODE 2 first-person held sprites.")
    ap.add_argument("--sheet", help="Write contact sheet PNG to FILE.")
    args = ap.parse_args()
    items, pal, _ = build_all()
    write_outputs(items)
    if args.sheet:
        write_sheet(items, pal, args.sheet)


if __name__ == "__main__":
    main()
