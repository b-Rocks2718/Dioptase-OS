"""Build GEODE 2 voxel models into data/models.dat, models.h, and contact sheets.

Discovers model modules in tools/models/*.py (skipping helpers prefixed with '_'),
quantizes every sculpted pose into the shared 256-colour palette from
data/textures.dat (or a 12-bit fallback palette until textures.dat exists),
writes the run-length encoded binary archive data/models.dat and C constants in
models.h, and verifies the binary file by decoding every voxel back.

Usage:
    python3 tools/gen_models.py
    python3 tools/gen_models.py --sheet out.png [NAME ...]
    python3 tools/gen_models.py --sheet-dir DIR [NAME ...]
"""
import argparse
import importlib
import math
import os
import struct
import sys
import time
import numpy as np
from PIL import Image, ImageDraw

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
GAME_DIR = os.path.dirname(TOOLS_DIR)
MODELS_DIR = os.path.join(TOOLS_DIR, "models")
DATA_DIR = os.path.join(GAME_DIR, "data")
TEX_DAT = os.path.join(DATA_DIR, "textures.dat")
MOD_DAT = os.path.join(DATA_DIR, "models.dat")
MOD_H = os.path.join(GAME_DIR, "models.h")

if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import vox

MAGIC_MDL2 = 0x324C444D
MAGIC_TEX2 = 0x32584554

# Stable ordering so model indices stay fixed as later groups are added.
MODULE_ORDER = [
    "gardener",
    "eighth",
    "dimling",
    "lamp_post",
    "glowcaps",
    "figures_rest",
    "gnawer",
    "still_one",
    "props",
    "flora",
    "crystals",
    "animals",
    "moth_queen",
    "eel",
    "world_creatures",
    "props_more",
    "ending_figures",
    "home_props",
    # The sandbox's; new ones at the end.
    "sand_shells",
    "sand_dark",
    "sand_wild",
    "sand_table",
    "sand_beasts",
    "sand_fixtures",
    "sand_root",
    "sand_signs",
    "sand_wyrm",
    "sand_gale",
    "sand_dynamo",
    "sand_lands",
    "sand_hollow",
    "sand_bells",
    "sand_kiln",
    "sand_prism",
    "sand_umbra",
    "sand_eclipse",
    "sand_heart",
]


def _make_fallback_palette():
    """Construct a 256-entry 12-bit palette used before data/textures.dat exists.

    Entry 0 is reserved black; 1..199 are ordinary shaded colours covering the
    eight crystal families, stone, wood, fabric, and foliage; 200..223 shine
    always (kind=1); 224..255 are four brightness steps per crystal hue (2..9).
    """
    pal = np.zeros((256, 3), dtype=np.float32)
    kind = np.zeros(256, dtype=np.uint8)

    def set_c(idx, r, g, b, k=0):
        pal[idx] = (round(r * 15) / 15.0, round(g * 15) / 15.0, round(b * 15) / 15.0)
        kind[idx] = k

    idx = 1
    # 1..15: neutrals from near-black charcoal to bright white.
    for s in range(1, 16):
        v = s / 15.0
        set_c(idx, v, v, v, 0)
        idx += 1

    # 16..27: cool slate / stone greys and warm limestone / parchment.
    cool_warm = [
        (0.13, 0.16, 0.22), (0.24, 0.28, 0.34), (0.38, 0.42, 0.48), (0.55, 0.59, 0.64),
        (0.73, 0.77, 0.82), (0.88, 0.91, 0.96),
        (0.22, 0.20, 0.17), (0.36, 0.33, 0.28), (0.52, 0.48, 0.41), (0.68, 0.64, 0.56),
        (0.83, 0.79, 0.70), (0.94, 0.90, 0.82),
    ]
    for r, g, b in cool_warm:
        set_c(idx, r, g, b, 0)
        idx += 1

    # Rich ramps (dark -> light, desaturated & saturated) for core hues.
    families = [
        # Wood / soil / bark / leather browns (24 entries)
        [(0.16, 0.10, 0.06), (0.26, 0.16, 0.09), (0.38, 0.24, 0.13), (0.52, 0.34, 0.19),
         (0.66, 0.46, 0.27), (0.78, 0.60, 0.40),
         (0.20, 0.14, 0.10), (0.33, 0.25, 0.19), (0.47, 0.37, 0.29), (0.62, 0.52, 0.42)],
        # Dioptase / moss / leaf greens (22 entries)
        [(0.06, 0.18, 0.13), (0.09, 0.30, 0.22), (0.14, 0.44, 0.32), (0.22, 0.58, 0.43),
         (0.35, 0.72, 0.55), (0.55, 0.85, 0.68), (0.75, 0.94, 0.82),
         (0.14, 0.22, 0.10), (0.22, 0.36, 0.14), (0.34, 0.50, 0.20), (0.48, 0.66, 0.28),
         (0.66, 0.80, 0.42), (0.08, 0.26, 0.24), (0.14, 0.42, 0.39), (0.25, 0.58, 0.54)],
        # Azurite / sea / teal blues (20 entries)
        [(0.06, 0.12, 0.26), (0.09, 0.20, 0.42), (0.14, 0.31, 0.58), (0.22, 0.45, 0.74),
         (0.38, 0.60, 0.86), (0.60, 0.78, 0.94), (0.80, 0.90, 0.98),
         (0.08, 0.22, 0.30), (0.12, 0.35, 0.46), (0.20, 0.50, 0.62), (0.36, 0.68, 0.76),
         (0.58, 0.82, 0.86), (0.16, 0.20, 0.34), (0.28, 0.34, 0.50)],
        # Citrine / brass / amber / ochre yellows (18 entries)
        [(0.28, 0.20, 0.05), (0.44, 0.32, 0.08), (0.60, 0.46, 0.11), (0.76, 0.60, 0.16),
         (0.88, 0.74, 0.24), (0.96, 0.86, 0.42), (0.98, 0.94, 0.68),
         (0.36, 0.22, 0.08), (0.54, 0.34, 0.12), (0.72, 0.48, 0.18), (0.86, 0.64, 0.28),
         (0.46, 0.42, 0.20), (0.66, 0.62, 0.34)],
        # Amethyst / plum / violet (16 entries)
        [(0.16, 0.08, 0.24), (0.26, 0.13, 0.40), (0.39, 0.20, 0.56), (0.54, 0.31, 0.72),
         (0.68, 0.46, 0.84), (0.82, 0.66, 0.93), (0.92, 0.84, 0.98),
         (0.22, 0.14, 0.26), (0.36, 0.24, 0.40), (0.52, 0.38, 0.56), (0.68, 0.56, 0.72)],
        # Garnet / coral / rust / crimson reds (18 entries)
        [(0.24, 0.06, 0.07), (0.38, 0.09, 0.11), (0.54, 0.14, 0.15), (0.70, 0.20, 0.20),
         (0.84, 0.32, 0.28), (0.94, 0.50, 0.44), (0.98, 0.72, 0.66),
         (0.32, 0.12, 0.09), (0.48, 0.19, 0.14), (0.66, 0.28, 0.20), (0.82, 0.44, 0.32),
         (0.76, 0.34, 0.48), (0.90, 0.56, 0.68), (0.96, 0.78, 0.84)],
        # Opal / selenite / rose / moonlight pastels (14 entries)
        [(0.82, 0.88, 0.94), (0.90, 0.86, 0.94), (0.94, 0.84, 0.88), (0.88, 0.94, 0.90),
         (0.96, 0.92, 0.84), (0.74, 0.86, 0.90), (0.84, 0.76, 0.90), (0.92, 0.76, 0.80),
         (0.76, 0.90, 0.82), (0.66, 0.74, 0.84)],
        # Obsidian / deep charcoal / iron / soot (10 entries)
        [(0.07, 0.07, 0.10), (0.10, 0.11, 0.15), (0.15, 0.16, 0.21), (0.20, 0.22, 0.28),
         (0.12, 0.10, 0.13), (0.18, 0.16, 0.20), (0.28, 0.26, 0.32), (0.07, 0.10, 0.09)],
    ]
    for fam in families:
        for r, g, b in fam:
            if idx < 200:
                set_c(idx, r, g, b, 0)
                idx += 1

    # Fill any remaining ordinary slots up to 199 with muted earthy/moss midtones.
    extras = [
        (0.30, 0.34, 0.26), (0.44, 0.48, 0.38), (0.58, 0.60, 0.50), (0.24, 0.26, 0.20),
        (0.42, 0.36, 0.32), (0.58, 0.50, 0.46), (0.34, 0.44, 0.42), (0.50, 0.62, 0.58),
    ]
    for r, g, b in extras:
        if idx < 200:
            set_c(idx, r, g, b, 0)
            idx += 1

    # 200..223: GLOW_OWN (kind=1, shines always).
    own_glows = [
        (1.00, 1.00, 1.00), (1.00, 0.96, 0.84), (1.00, 0.90, 0.62), (1.00, 0.80, 0.36),
        (1.00, 0.64, 0.20), (1.00, 0.42, 0.14), (0.96, 0.24, 0.18), (0.86, 0.94, 1.00),
        (0.68, 0.86, 1.00), (0.42, 0.74, 1.00), (0.26, 0.58, 0.98), (0.54, 1.00, 0.76),
        (0.32, 0.94, 0.58), (0.18, 0.80, 0.44), (0.76, 1.00, 0.58), (0.88, 0.68, 1.00),
        (0.72, 0.44, 0.98), (1.00, 0.72, 0.88), (0.98, 0.52, 0.68), (0.80, 0.98, 0.96),
        (0.60, 0.70, 0.82), (0.46, 0.54, 0.66), (0.92, 0.86, 0.72), (0.74, 0.68, 0.56),
    ]
    for i, (r, g, b) in enumerate(own_glows):
        set_c(200 + i, r, g, b, 1)

    # 224..255: Crystal glows (kind=2..9, 4 brightness steps for each of 8 hues).
    crystal_bases = [
        (0.22, 0.92, 0.60),  # 0 green (dioptase)
        (0.24, 0.62, 1.00),  # 1 blue (azurite)
        (0.92, 0.95, 1.00),  # 2 white (selenite)
        (1.00, 0.82, 0.24),  # 3 yellow (citrine)
        (0.74, 0.44, 1.00),  # 4 violet (amethyst)
        (1.00, 0.30, 0.24),  # 5 red (garnet)
        (0.90, 0.84, 0.96),  # 6 opal
        (0.46, 0.52, 0.64),  # 7 black (obsidian rim glow)
    ]
    for h_idx, base in enumerate(crystal_bases):
        for s_idx, scale in enumerate((0.45, 0.68, 0.88, 1.0)):
            r = min(1.0, base[0] * scale + (0.15 if s_idx == 3 else 0.0))
            g = min(1.0, base[1] * scale + (0.15 if s_idx == 3 else 0.0))
            b = min(1.0, base[2] * scale + (0.15 if s_idx == 3 else 0.0))
            set_c(224 + h_idx * 4 + s_idx, r, g, b, 2 + h_idx)

    return pal, kind


def load_palette():
    """Load the 256-colour palette from data/textures.dat or build the fallback."""
    if os.path.exists(TEX_DAT):
        with open(TEX_DAT, "rb") as f:
            head = f.read(8 + 256 * 2 + 256)
        if len(head) == 8 + 512 + 256:
            magic, _n_tiles = struct.unpack_from("<II", head, 0)
            if magic == MAGIC_TEX2:
                raw_pal = struct.unpack_from("<256H", head, 8)
                raw_kind = head[8 + 512:8 + 512 + 256]
                pal = np.zeros((256, 3), dtype=np.float32)
                for i, v in enumerate(raw_pal):
                    pal[i, 0] = (v & 0xF) / 15.0
                    pal[i, 1] = ((v >> 4) & 0xF) / 15.0
                    pal[i, 2] = ((v >> 8) & 0xF) / 15.0
                kind = np.frombuffer(raw_kind, dtype=np.uint8).copy()
                return pal, kind, "textures.dat"
    pal, kind = _make_fallback_palette()
    return pal, kind, "fallback"


class PaletteMapper:
    """Fast nearest-colour quantizer respecting palette kind (ordinary vs glowing)."""

    def __init__(self, pal, kind):
        self.pal = pal
        self.kind = kind
        self._by_kind = {}
        for k in range(10):
            idxs = np.where((kind == k) & (np.arange(256) > 0))[0]
            self._by_kind[k] = idxs
        self._cache = {}

    def lookup(self, r12, g12, b12, gkind):
        """Map one 12-bit quantized colour and glow kind to a non-zero palette index."""
        key = (r12, g12, b12, gkind)
        hit = self._cache.get(key)
        if hit is not None:
            return hit
        idxs = self._by_kind.get(gkind)
        if idxs is None or len(idxs) == 0:
            idxs = self._by_kind.get(1 if gkind > 0 else 0)
        if idxs is None or len(idxs) == 0:
            idxs = np.arange(1, 256)
        target = np.array([r12 / 15.0, g12 / 15.0, b12 / 15.0], dtype=np.float32)
        diff = self.pal[idxs] - target
        # Perceptual weighting favors green luminance accuracy at 4-bit depth.
        dist = 2.2 * diff[:, 0] ** 2 + 4.0 * diff[:, 1] ** 2 + 2.8 * diff[:, 2] ** 2
        best = int(idxs[int(np.argmin(dist))])
        self._cache[key] = best
        return best

    def quantize_canvas(self, canvas):
        """Return a uint8 (w, h, d) array of palette indices (0 = empty)."""
        out = np.zeros((canvas.w, canvas.h, canvas.d), dtype=np.uint8)
        f = canvas.filled
        if not np.any(f):
            return out
        rgb12 = np.clip(np.rint(canvas.rgb[f] * 15.0), 0, 15).astype(np.int32)
        gk = canvas.glow[f].astype(np.int32)
        packed = (rgb12[:, 0] | (rgb12[:, 1] << 4) | (rgb12[:, 2] << 8) | (gk << 12))
        uniq, inv = np.unique(packed, return_inverse=True)
        mapped = np.empty(len(uniq), dtype=np.uint8)
        for i, u in enumerate(uniq):
            u = int(u)
            mapped[i] = self.lookup(u & 15, (u >> 4) & 15, (u >> 8) & 15, (u >> 12) & 15)
        out[f] = mapped[inv]
        return out


def encode_pose(grid):
    """Encode a uint8 (w, h, d) pose grid into the exact half-word RLE byte layout."""
    w, h, d = grid.shape
    col_table = [0] * (w * d)
    body = bytearray()
    # Half-word offset starts right after the w * d column offset table.
    hw_offset = w * d
    for z in range(d):
        row_base = z * w
        for x in range(w):
            col = grid[x, :, z]
            nz = np.flatnonzero(col)
            if len(nz) == 0:
                continue
            assert hw_offset <= 65535, "pose column offset overflow (%d)" % hw_offset
            col_table[row_base + x] = hw_offset
            # Split contiguous filled spans into (y0, y1) runs.
            splits = np.where(np.diff(nz) > 1)[0] + 1
            runs = np.split(nz, splits)
            body += struct.pack("<H", len(runs))
            hw_offset += 1
            for run in runs:
                y0 = int(run[0])
                y1 = int(run[-1]) + 1
                body += struct.pack("<H", y0 | (y1 << 8))
                n = y1 - y0
                body += col[y0:y1].tobytes()
                if n & 1:
                    body.append(0)
                hw_offset += 1 + ((n + 1) // 2)
    out = bytearray(struct.pack("<%dH" % (w * d), *col_table))
    out += body
    # Keep each pose 4-byte aligned inside the model block.
    if len(out) & 2:
        out += b"\x00\x00"
    return bytes(out)


def write_models_dat(path, built_models):
    """Write G/data/models.dat in the exact little-endian MDL2 format."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    m = len(built_models)
    model_blobs = []
    for bm in built_models:
        n_poses = len(bm["grids"])
        pose_blobs = [encode_pose(g) for g in bm["grids"]]
        # Pose offsets are relative to the start of this model's data block.
        cur = n_poses * 4
        offsets = []
        for pb in pose_blobs:
            offsets.append(cur)
            cur += len(pb)
        blob = bytearray(struct.pack("<%dI" % n_poses, *offsets))
        for pb in pose_blobs:
            blob += pb
        if len(blob) & 3:
            blob += b"\x00" * (4 - (len(blob) & 3))
        bm["byte_size"] = len(blob)
        model_blobs.append(bytes(blob))

    header_size = 8 + m * 32
    cur_off = header_size
    header = bytearray(struct.pack("<II", MAGIC_MDL2, m))
    for bm, blob in zip(built_models, model_blobs):
        header += struct.pack(
            "<8I",
            cur_off,
            bm["w"],
            bm["d"],
            bm["h"],
            bm["vpm"],
            bm["anchor_x"],
            bm["anchor_z"],
            len(bm["grids"]),
        )
        cur_off += len(blob)

    with open(path, "wb") as f:
        f.write(header)
        for blob in model_blobs:
            f.write(blob)


def verify_models_dat(path, built_models):
    """Decode data/models.dat from scratch and assert every voxel matches."""
    with open(path, "rb") as f:
        data = f.read()
    magic, m = struct.unpack_from("<II", data, 0)
    assert magic == MAGIC_MDL2, "bad magic 0x%x" % magic
    assert m == len(built_models), "model count mismatch"
    for i, bm in enumerate(built_models):
        off, w, d, h, vpm, ax, az, n_poses = struct.unpack_from("<8I", data, 8 + i * 32)
        assert (w, d, h, vpm, ax, az, n_poses) == (
            bm["w"], bm["d"], bm["h"], bm["vpm"], bm["anchor_x"], bm["anchor_z"], len(bm["grids"])
        ), "header mismatch on %s" % bm["name"]
        pose_offs = struct.unpack_from("<%dI" % n_poses, data, off)
        for p_idx, p_off in enumerate(pose_offs):
            base = off + p_off
            col_offs = struct.unpack_from("<%dH" % (w * d), data, base)
            decoded = np.zeros((w, h, d), dtype=np.uint8)
            for z in range(d):
                for x in range(w):
                    co = col_offs[z * w + x]
                    if co == 0:
                        continue
                    pos = base + co * 2
                    (n_runs,) = struct.unpack_from("<H", data, pos)
                    pos += 2
                    for _ in range(n_runs):
                        (span,) = struct.unpack_from("<H", data, pos)
                        pos += 2
                        y0, y1 = span & 0xFF, (span >> 8) & 0xFF
                        assert 0 <= y0 < y1 <= h
                        n = y1 - y0
                        decoded[x, y0:y1, z] = np.frombuffer(data[pos:pos + n], dtype=np.uint8)
                        pos += n + (n & 1)
            assert np.array_equal(decoded, bm["grids"][p_idx]), (
                "round-trip voxel mismatch in %s pose %d" % (bm["name"], p_idx)
            )


def write_models_h(path, built_models):
    """Write G/models.h using only #define constants for bcc and gcc compatibility."""
    lines = [
        "/* Generated by tools/gen_models.py -- do not edit by hand. */",
        "#ifndef GEODE2_MODELS_H",
        "#define GEODE2_MODELS_H",
        "",
        "#define MODEL_COUNT %d" % len(built_models),
        "",
    ]
    for i, bm in enumerate(built_models):
        up = bm["name"].upper()
        lines.append("#define MODEL_%s %d" % (up, i))
        lines.append("#define POSES_%s %d" % (up, len(bm["grids"])))
        cur = 0
        for gname, count in bm["group_counts"]:
            gu = gname.upper()
            lines.append("#define POSE_%s_%s %d" % (up, gu, cur))
            lines.append("#define POSES_%s_%s %d" % (up, gu, count))
            cur += count
        lines.append("")
    lines.append("#endif")
    lines.append("")
    with open(path, "w") as f:
        f.write("\n".join(lines))


# ---------------------------------------------------------------------------
# Contact sheet renderer (front, side, 3/4 at 4 m; small & black outline at 12 m)
# ---------------------------------------------------------------------------

def _render_ortho(grid, pal, kind, view="front", scale=3, bg=(18, 20, 26), silhouette=False):
    """Render an orthographic front (+z) or side (+z facing right) image of grid."""
    w, h, d = grid.shape
    if view == "front":
        # Viewer looks from +z toward -z; +x is viewer right, +y is up.
        img_w, img_h = w, h
        # Depth order: highest z is closest.
        occ = grid > 0
        rev = occ[:, :, ::-1]
        has = np.any(rev, axis=2)
        first = np.argmax(rev, axis=2)
        z_idx = d - 1 - first
        xi, yi = np.indices((w, h))
        col_idx = np.where(has, grid[xi, yi, z_idx], 0)
        # Flip y so y=0 is at bottom of image.
        col_idx = col_idx[:, ::-1].T
        has_2d = has[:, ::-1].T
        z_norm = (z_idx[:, ::-1].T / max(1.0, d - 1.0))
        # Exposed top check for slight top-edge bevel.
        top_open = np.zeros_like(has)
        top_open[:, :-1] = ~occ[xi[:, :-1], yi[:, :-1] + 1, z_idx[:, :-1]]
        top_open[:, -1] = True
        top_2d = top_open[:, ::-1].T
    else:
        # Side view: viewer looks from -x toward +x so +z (front) faces right.
        img_w, img_h = d, h
        occ = grid > 0
        has = np.any(occ, axis=0)  # (h, d)
        x_idx = np.argmax(occ, axis=0)
        yi, zi = np.indices((h, d))
        col_idx = np.where(has, grid[x_idx, yi, zi], 0)
        col_idx = col_idx[::-1, :]
        has_2d = has[::-1, :]
        z_norm = 1.0 - (x_idx[::-1, :] / max(1.0, w - 1.0))
        top_open = np.zeros_like(has)
        top_open[:-1, :] = ~occ[x_idx[:-1, :], yi[:-1, :] + 1, zi[:-1, :]]
        top_open[-1, :] = True
        top_2d = top_open[::-1, :]

    img = np.empty((img_h, img_w, 3), dtype=np.uint8)
    img[:, :] = bg
    if silhouette:
        img[has_2d] = (14, 14, 18)
    else:
        rgb = pal[col_idx]
        is_glow = kind[col_idx] > 0
        # Gentle depth cue + top-face highlight matching the game's directional shading.
        shade = 0.72 + 0.16 * z_norm + np.where(top_2d, 0.12, 0.0)
        shade = np.where(is_glow, 1.08, shade)
        lit = np.clip(rgb * shade[..., None] * 255.0, 0, 255).astype(np.uint8)
        img[has_2d] = lit[has_2d]

    pil = Image.fromarray(img, mode="RGB")
    if scale != 1:
        pil = pil.resize((max(1, img_w * scale), max(1, img_h * scale)), Image.NEAREST)
    return pil


def _render_three_quarter(grid, pal, kind, scale=3, bg=(18, 20, 26), silhouette=False):
    """Render a crisp 3/4 oblique voxel view with shaded top/front/side faces.

    Uses painter's-order projection of visible surface voxels so every voxel
    shows clean shaded cube faces (top bright, front medium, side darker).
    """
    w, h, d = grid.shape
    occ = grid > 0
    if not np.any(occ):
        return Image.new("RGB", (max(4, w * scale), max(4, h * scale)), bg)

    # Keep only surface voxels (at least one empty 6-neighbor) to stay fast.
    interior = np.zeros_like(occ)
    interior[1:-1, 1:-1, 1:-1] = (
        occ[2:, 1:-1, 1:-1] & occ[:-2, 1:-1, 1:-1]
        & occ[1:-1, 2:, 1:-1] & occ[1:-1, :-2, 1:-1]
        & occ[1:-1, 1:-1, 2:] & occ[1:-1, 1:-1, :-2]
    )
    surf = occ & ~interior
    xs, ys, zs = np.where(surf)
    cidx = grid[xs, ys, zs]

    # Projection basis: camera at (-x, +y, +z) looking toward origin so front (+z)
    # faces right-down and right side (-x) is visible on the left.
    # Screen right u = 0.82*z + 0.56*x, screen up v = 0.94*y - 0.24*z + 0.28*x,
    # depth toward camera = 0.56*z - 0.82*x + 0.24*y.
    ux_x, ux_z = 0.56, 0.82
    vy_x, vy_y, vy_z = 0.28, 0.94, -0.24
    # Bounding box of all 8 corners of the model box so all poses align on one floor.
    corners_x = np.array([0, w, 0, w, 0, w, 0, w], dtype=np.float32)
    corners_y = np.array([0, 0, h, h, 0, 0, h, h], dtype=np.float32)
    corners_z = np.array([0, 0, 0, 0, d, d, d, d], dtype=np.float32)
    cu = ux_x * corners_x + ux_z * corners_z
    cv = vy_x * corners_x + vy_y * corners_y + vy_z * corners_z
    u_min, u_max = float(cu.min()) - 1.0, float(cu.max()) + 1.5
    v_min, v_max = float(cv.min()) - 1.0, float(cv.max()) + 1.5

    s = float(scale)
    img_w = max(4, int(math.ceil((u_max - u_min) * s)))
    img_h = max(4, int(math.ceil((v_max - v_min) * s)))
    buf = np.empty((img_h, img_w, 3), dtype=np.uint8)
    buf[:, :] = bg

    # Sort surface voxels back-to-front by depth toward the camera.
    depth = 0.56 * zs - 0.82 * xs + 0.24 * ys
    order = np.argsort(depth)
    xs, ys, zs, cidx = xs[order], ys[order], zs[order], cidx[order]

    su = np.rint((ux_x * xs + ux_z * zs - u_min) * s).astype(np.int32)
    sv = np.rint((v_max - (vy_x * xs + vy_y * ys + vy_z * zs)) * s).astype(np.int32)

    if scale <= 1:
        # 12 m pixel scale: 1x1 or 2x2 crisp footprint.
        valid = (su >= 0) & (su < img_w) & (sv >= 0) & (sv < img_h)
        su, sv, cidx = su[valid], sv[valid], cidx[valid]
        if silhouette:
            buf[sv, su] = (14, 14, 18)
        else:
            is_glow = kind[cidx] > 0
            rgb = pal[cidx]
            sh = np.where(is_glow, 1.08, 0.88)[:, None]
            buf[sv, su] = np.clip(rgb * sh * 255.0, 0, 255).astype(np.uint8)
        return Image.fromarray(buf, mode="RGB")

    # Build a small exact 3-face cube stamp for this scale (side=0.66, front=0.86, top=1.02).
    rad = max(1, int(math.ceil(s * 0.72)))
    st_w = 2 * rad + 1
    st_h = 2 * rad + 1
    # Face code: 0 empty, 1 top, 2 front (+z), 3 right-side (-x).
    face = np.zeros((st_h, st_w), dtype=np.uint8)
    for py in range(st_h):
        dy = (rad - py) / s
        for px in range(st_w):
            dx = (px - rad) / s
            # Solve local cube projections:
            # Top face (y=+0.5, x in [-0.5,0.5], z in [-0.5,0.5]):
            # dx = 0.56*x + 0.82*z, dy - 0.47 = 0.28*x - 0.24*z
            det_t = ux_x * vy_z - ux_z * vy_x
            dy_t = dy - 0.5 * vy_y
            tx = (dx * vy_z - ux_z * dy_t) / det_t
            tz = (ux_x * dy_t - dx * vy_x) / det_t
            if -0.56 <= tx <= 0.56 and -0.56 <= tz <= 0.56:
                face[py, px] = 1
                continue
            # Front face (+z = +0.5, x in [-0.5,0.5], y in [-0.5,0.5]):
            # dx - 0.41 = 0.56*x, dy + 0.12 = 0.28*x + 0.94*y
            fx = (dx - 0.5 * ux_z) / ux_x
            fy = (dy - 0.5 * vy_z - vy_x * fx) / vy_y
            if -0.56 <= fx <= 0.56 and -0.56 <= fy <= 0.56:
                face[py, px] = 2
                continue
            # Side face (-x = -0.5, z in [-0.5,0.5], y in [-0.5,0.5]):
            # dx + 0.28 = 0.82*z, dy + 0.14 = -0.24*z + 0.94*y
            sz = (dx + 0.5 * ux_x) / ux_z
            sy = (dy + 0.5 * vy_x - vy_z * sz) / vy_y
            if -0.56 <= sz <= 0.56 and -0.56 <= sy <= 0.56:
                face[py, px] = 3

    top_oy, top_ox = np.where(face == 1)
    frt_oy, frt_ox = np.where(face == 2)
    sid_oy, sid_ox = np.where(face == 3)
    top_oy, top_ox = top_oy - rad, top_ox - rad
    frt_oy, frt_ox = frt_oy - rad, frt_ox - rad
    sid_oy, sid_ox = sid_oy - rad, sid_ox - rad
    all_oy, all_ox = np.where(face > 0)
    all_oy, all_ox = all_oy - rad, all_ox - rad

    if silhouette:
        col = np.array([14, 14, 18], dtype=np.uint8)
        for cx, cy in zip(su, sv):
            yy = cy + all_oy
            xx = cx + all_ox
            ok = (xx >= 0) & (xx < img_w) & (yy >= 0) & (yy < img_h)
            buf[yy[ok], xx[ok]] = col
        return Image.fromarray(buf, mode="RGB")

    # Precompute 3 shaded RGB values per palette index.
    sh_top = np.clip(pal * np.where(kind > 0, 1.08, 1.04)[:, None] * 255.0, 0, 255).astype(np.uint8)
    sh_frt = np.clip(pal * np.where(kind > 0, 1.04, 0.84)[:, None] * 255.0, 0, 255).astype(np.uint8)
    sh_sid = np.clip(pal * np.where(kind > 0, 0.98, 0.64)[:, None] * 255.0, 0, 255).astype(np.uint8)

    for cx, cy, ci in zip(su, sv, cidx):
        for oy, ox, ctab in ((sid_oy, sid_ox, sh_sid), (frt_oy, frt_ox, sh_frt), (top_oy, top_ox, sh_top)):
            yy = cy + oy
            xx = cx + ox
            ok = (xx >= 0) & (xx < img_w) & (yy >= 0) & (yy < img_h)
            buf[yy[ok], xx[ok]] = ctab[ci]

    return Image.fromarray(buf, mode="RGB")


def render_model_strip(bm, pal, kind):
    """Build one contact-sheet strip for a single model across all its poses.

    Rows: Front (4 m), Side (4 m), 3/4 (4 m), Small (12 m), Black Outline (12 m).
    Long pose lists wrap cleanly into rows of at most 10 poses so sheets stay
    compact and easy to inspect.
    """
    w, d, h, vpm = bm["w"], bm["d"], bm["h"], bm["vpm"]
    # Game scale: at 4 m a 16-vpm voxel is 3 px; at 12 m it is 1 px.
    base_4m = max(1, int(round(48.0 / vpm)))
    # Cap giant models (e.g. 7 m moth queen) so cells fit comfortably on a sheet.
    max_dim = max(w, d, h)
    s4 = base_4m
    while max_dim * s4 > 140 and s4 > 2:
        s4 -= 1
    s12 = max(1, int(round(16.0 / vpm)))
    if max_dim * s12 > 52:
        s12 = max(1, 52 // max_dim)

    bg_dark = (18, 20, 26)
    bg_sil = (216, 218, 212)
    bg_hdr = (30, 34, 44)
    labels = bm["pose_labels"]
    grids = bm["grids"]
    n_poses = len(grids)

    # Render all views for every pose.
    views = []
    for g in grids:
        im_f = _render_ortho(g, pal, kind, "front", scale=s4, bg=bg_dark)
        im_s = _render_ortho(g, pal, kind, "side", scale=s4, bg=bg_dark)
        im_q = _render_three_quarter(g, pal, kind, scale=s4, bg=bg_dark)
        # 12 m small: front + 3/4 side by side on dark background.
        sm_f = _render_ortho(g, pal, kind, "front", scale=s12, bg=bg_dark)
        sm_q = _render_three_quarter(g, pal, kind, scale=s12, bg=bg_dark)
        # 12 m black silhouette: side + 3/4 side by side on light parchment.
        ol_s = _render_ortho(g, pal, kind, "side", scale=s12, bg=bg_sil, silhouette=True)
        ol_q = _render_three_quarter(g, pal, kind, scale=s12, bg=bg_sil, silhouette=True)
        views.append((im_f, im_s, im_q, sm_f, sm_q, ol_s, ol_q))

    pad = 8
    label_h = 16
    row_names = ["Front 4m", "Side 4m", "3/4 4m", "Small 12m", "Outline 12m"]
    left_margin = 76

    cell_w = max(
        72,
        max(v[0].width for v in views),
        max(v[1].width for v in views),
        max(v[2].width for v in views),
        max(v[3].width + v[4].width + 6 for v in views),
        max(v[5].width + v[6].width + 6 for v in views),
    ) + pad
    row_hs = [
        max(v[0].height for v in views) + pad,
        max(v[1].height for v in views) + pad,
        max(v[2].height for v in views) + pad,
        max(max(v[3].height, v[4].height) for v in views) + pad + 4,
        max(max(v[5].height, v[6].height) for v in views) + pad + 4,
    ]

    max_cols = 10
    n_bands = (n_poses + max_cols - 1) // max_cols
    cols_used = min(n_poses, max_cols)
    band_h = label_h + sum(row_hs) + 6
    hdr_h = 26
    total_w = left_margin + cols_used * cell_w + pad
    total_h = hdr_h + n_bands * band_h + pad

    sheet = Image.new("RGB", (total_w, total_h), bg_dark)
    draw = ImageDraw.Draw(sheet)

    # Header bar with key metrics.
    draw.rectangle([0, 0, total_w, hdr_h], fill=bg_hdr)
    hdr_txt = "%s   |   %dx%dx%d @ %d vpm (%.2fm tall)   |   %d poses   |   %d voxels   |   %d B" % (
        bm["name"], w, d, h, vpm, h / float(vpm), n_poses, bm["total_voxels"], bm["byte_size"]
    )
    draw.text((8, 7), hdr_txt, fill=(232, 236, 242))

    for band in range(n_bands):
        by = hdr_h + band * band_h
        start = band * max_cols
        end = min(n_poses, start + max_cols)

        # Light parchment strip behind the black outline row.
        sil_y = by + label_h + sum(row_hs[:4])
        draw.rectangle([0, sil_y, total_w, sil_y + row_hs[4]], fill=bg_sil)

        # Row labels on left margin.
        ry = by + label_h
        for r_idx, rname in enumerate(row_names):
            txt_col = (28, 30, 36) if r_idx == 4 else (160, 170, 186)
            draw.text((6, ry + row_hs[r_idx] // 2 - 5), rname, fill=txt_col)
            ry += row_hs[r_idx]

        # Pose columns.
        for c_off, p_idx in enumerate(range(start, end)):
            cx = left_margin + c_off * cell_w
            draw.text((cx + 4, by + 2), labels[p_idx], fill=(195, 205, 220))
            im_f, im_s, im_q, sm_f, sm_q, ol_s, ol_q = views[p_idx]

            ry = by + label_h
            for im, rh in ((im_f, row_hs[0]), (im_s, row_hs[1]), (im_q, row_hs[2])):
                px = cx + (cell_w - im.width) // 2
                py = ry + rh - pad // 2 - im.height
                sheet.paste(im, (px, py))
                ry += rh

            # Row 4: Small 12m (front + 3/4)
            pair_w = sm_f.width + 6 + sm_q.width
            px = cx + (cell_w - pair_w) // 2
            sheet.paste(sm_f, (px, ry + row_hs[3] - pad // 2 - sm_f.height))
            sheet.paste(sm_q, (px + sm_f.width + 6, ry + row_hs[3] - pad // 2 - sm_q.height))
            ry += row_hs[3]

            # Row 5: Black outline 12m (side + 3/4)
            pair_w = ol_s.width + 6 + ol_q.width
            px = cx + (cell_w - pair_w) // 2
            sheet.paste(ol_s, (px, ry + row_hs[4] - pad // 2 - ol_s.height))
            sheet.paste(ol_q, (px + ol_s.width + 6, ry + row_hs[4] - pad // 2 - ol_q.height))

        # Divider between bands.
        draw.line([0, by + band_h - 2, total_w, by + band_h - 2], fill=(48, 54, 68))

    return sheet


def discover_models(filter_names=None):
    """Import all model modules in deterministic order and collect ModelDefs."""
    found = []
    if os.path.isdir(MODELS_DIR):
        for fn in sorted(os.listdir(MODELS_DIR)):
            if fn.endswith(".py") and not fn.startswith("_"):
                found.append(fn[:-3])
    ordered = [m for m in MODULE_ORDER if m in found]
    ordered += [m for m in found if m not in ordered]

    models = []
    for mod_name in ordered:
        mod = importlib.import_module("models.%s" % mod_name)
        res = mod.build()
        if isinstance(res, vox.ModelDef):
            models.append(res)
        else:
            models.extend(res)

    if filter_names:
        want = set(filter_names)
        models = [m for m in models if m.name in want]
    return models


def build_all(filter_names=None, write_outputs=True):
    """Trim, quantize, and optionally export models.dat and models.h."""
    t0 = time.time()
    pal, kind, pal_src = load_palette()
    mapper = PaletteMapper(pal, kind)
    model_defs = discover_models(filter_names)
    built = []

    for mdef in model_defs:
        w, d, h, ax, az, canvases = vox.trim_model(mdef)
        grids = [mapper.quantize_canvas(c) for c in canvases]
        total_vox = int(sum(int(np.count_nonzero(g)) for g in grids))
        group_counts = [(g, len(ps)) for g, ps in mdef.groups]
        pose_labels = []
        for g, ps in mdef.groups:
            for idx in range(len(ps)):
                pose_labels.append("%s %d" % (g, idx) if len(ps) > 1 else g)
        built.append({
            "name": mdef.name,
            "w": w, "d": d, "h": h, "vpm": mdef.vpm,
            "anchor_x": ax, "anchor_z": az,
            "grids": grids,
            "group_counts": group_counts,
            "pose_labels": pose_labels,
            "total_voxels": total_vox,
            "byte_size": 0,
        })

    if write_outputs and not filter_names:
        write_models_dat(MOD_DAT, built)
        verify_models_dat(MOD_DAT, built)
        write_models_h(MOD_H, built)
    else:
        # Still compute byte sizes for sheet headers.
        for bm in built:
            bm["byte_size"] = len(bm["grids"]) * 4 + sum(len(encode_pose(g)) for g in bm["grids"])

    elapsed = time.time() - t0
    print("Built %d models (palette: %s) in %.2fs" % (len(built), pal_src, elapsed))
    for bm in built:
        print("  %-18s %2dx%2dx%2d @%2dvpm  %2d poses  %6d vox  %6d B" % (
            bm["name"], bm["w"], bm["d"], bm["h"], bm["vpm"],
            len(bm["grids"]), bm["total_voxels"], bm["byte_size"]
        ))
    return built, pal, kind


def main():
    """CLI entry point for building models.dat, models.h, and contact sheets."""
    ap = argparse.ArgumentParser(description="Build GEODE 2 voxel models and sheets.")
    ap.add_argument("--sheet", help="Write one combined PNG contact sheet to FILE.")
    ap.add_argument("--sheet-dir", help="Write one PNG contact sheet per model into DIR.")
    ap.add_argument("names", nargs="*", help="Optional model names (for sheet generation).")
    args = ap.parse_args()

    filter_names = args.names if (args.sheet or args.sheet_dir) and args.names else None
    write_outputs = not (args.sheet or args.sheet_dir)
    built, pal, kind = build_all(filter_names=filter_names, write_outputs=write_outputs)

    if args.sheet:
        strips = [render_model_strip(bm, pal, kind) for bm in built]
        if not strips:
            print("No matching models for sheet.")
            return
        out_w = max(s.width for s in strips)
        out_h = sum(s.height for s in strips) + 6 * (len(strips) - 1)
        comb = Image.new("RGB", (out_w, out_h), (12, 14, 18))
        y = 0
        for s in strips:
            comb.paste(s, (0, y))
            y += s.height + 6
        os.makedirs(os.path.dirname(os.path.abspath(args.sheet)), exist_ok=True)
        comb.save(args.sheet)
        print("Wrote sheet: %s (%dx%d)" % (args.sheet, out_w, out_h))

    if args.sheet_dir:
        os.makedirs(args.sheet_dir, exist_ok=True)
        for bm in built:
            st = render_model_strip(bm, pal, kind)
            out_p = os.path.join(args.sheet_dir, "%s.png" % bm["name"])
            st.save(out_p)
        print("Wrote %d sheets to %s" % (len(built), args.sheet_dir))


if __name__ == "__main__":
    main()
