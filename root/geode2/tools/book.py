"""Generate GEODE 2 picture book plates (data/book.dat and book_data.h).

Runs build/host/play to capture each of the 15 silent scenes on its stage
(plus the two final pages) at a hand-chosen dramatic moment, turns each
world stage into a 112x84 lamplight pen-and-wash background on the shared
TEX2 palette (data/textures.dat), and inks crisp 1:1 figures, faces/hoods,
gestures, lamps, crystals, and focal props onto the stage so every plate
reads clearly at native 1:1 display size.

Output format (data/book.dat, < 200 KB):
    uint32 magic   = 0x324B4F42 ("BOK2")
    uint32 count   = 17 (chronological story pages 0..14, plus final pages 15..16)
    For each page i:
        uint32 w_h   = w | (h << 16)
        uint32 off   = byte offset of w*h indexed pixels from start of file
        uint32 hot   = 0 (unused hot spot, matching icons.dat / held.dat)
    Followed by raw 8-bit TEX2 palette indices (0 = transparent paper margin).

How to regenerate after any scene or world change:
    cd Dioptase-OS/root/geode2
    make host
    python3 tools/book.py

Optional contact sheets for visual inspection:
    python3 tools/book.py --sheet work/plates_1x.png --sheet2x work/plates_2x.png --raw work/raw.png
"""

import argparse
import math
import struct
import subprocess
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

TOOLS_DIR = Path(__file__).resolve().parent
GAME_DIR = TOOLS_DIR.parent
DATA_DIR = GAME_DIR / "data"
TEX_DAT = DATA_DIR / "textures.dat"
BOOK_DAT = DATA_DIR / "book.dat"
BOOK_DATA_H = GAME_DIR / "book_data.h"
PLAY_BIN = GAME_DIR / "build" / "host" / "play"

BOOK_MAGIC = 0x324B4F42  # "BOK2"
PLATE_W = 112
PLATE_H = 84
MAP_W = 116
MAP_H = 126
MAP_SPINE = 2
ISLAND_GEO = DATA_DIR / "island.geo"

# Load the 256-entry 12-bit BGR palette from data/textures.dat.
PAL_U16 = np.fromfile(TEX_DAT, "<u2", 256, offset=8)
PAL_RGB = np.stack([
    ((PAL_U16 & 15) * 17).astype(np.float32),
    (((PAL_U16 >> 4) & 15) * 17).astype(np.float32),
    (((PAL_U16 >> 8) & 15) * 17).astype(np.float32),
], axis=1)


def nearest_idx(rgb):
    """Map an (R, G, B) triple in 0..255 to the closest ordinary TEX2 index (1..207)."""
    r, g, b = rgb
    dr = PAL_RGB[1:208, 0] - r
    dg = PAL_RGB[1:208, 1] - g
    db = PAL_RGB[1:208, 2] - b
    d = dr * dr * 3.0 + dg * dg * 4.0 + db * db * 2.0
    return int(np.argmin(d)) + 1


# Shared lamplight paper, sepia ink, and character wash palette indices.
PAPER_BRIGHT = nearest_idx((255, 244, 224))  # 0xdef warm cream paper
PAPER_MID = nearest_idx((238, 221, 187))     # 0xbde yellowed journal paper
PAPER_WARM = nearest_idx((221, 204, 170))    # 0xacd aged parchment tone
INK_DARK = nearest_idx((51, 34, 17))         # 0x123 deep sepia dip-pen ink
INK_MID = nearest_idx((102, 76, 52))         # medium sepia pen line
INK_LIGHT = nearest_idx((156, 128, 102))     # faint sketch line
LAMP_GOLD = nearest_idx((255, 224, 112))     # 0x7df lamplight glow
LAMP_CORE = nearest_idx((255, 255, 221))     # 0xdff bright star/lamp core
WHITE_PETAL = nearest_idx((255, 255, 238))   # 0xeff white petal / daylight
WOOD_MID = nearest_idx((136, 92, 56))        # wooden ladder/boat/table

# Character coat colours (muted storybook washes matching story.md).
C_GARDENER = nearest_idx((72, 134, 96))      # emerald / dioptase
C_DIVER = nearest_idx((66, 112, 158))        # azurite blue
C_KITE = nearest_idx((176, 184, 198))        # pale selenite white-blue
C_MACHINIST = nearest_idx((176, 136, 62))    # citrine ochre
C_SINGER = nearest_idx((124, 86, 154))       # amethyst violet
C_SMITH = nearest_idx((158, 72, 64))         # garnet red
C_GRANDMA = nearest_idx((178, 138, 148))     # soft opal rose
C_EIGHTH = nearest_idx((48, 46, 58))         # dark obsidian cloak
C_PLAYER = nearest_idx((68, 84, 104))        # coat-on-hook slate blue

# Crystal accent washes.
CR_GREEN = nearest_idx((112, 208, 144))
CR_BLUE = nearest_idx((112, 182, 238))
CR_WHITE = nearest_idx((228, 238, 248))
CR_YELLOW = nearest_idx((248, 206, 92))
CR_VIOLET = nearest_idx((196, 144, 234))
CR_RED = nearest_idx((214, 94, 86))
CR_OPAL = nearest_idx((238, 208, 224))
GREEN_LEAF = nearest_idx((88, 172, 106))

# Chronological page definitions (following design/story.md):
#   0..14: S1, S2, S4, S6, S10, S7, S8, S3, S5, S9, S11, S12, S13, S14, S15
#   15:    Final page 1
#   16:    Final page 2
PAGES = [
    {
        "id": "p00_s1",
        "world": "island",
        "setup": ["set suns 0", "set lamps 1"],
        "place": (120.5, 47.0, 127.8, -90.0),
        "shard": (120.5, 49.0, 126.5),
        "cam": (120.5, 50.0, 126.2, -90.0, 18.0),
        "wait": 20.5,
        "crop": (36, 10, 248, 180),
        "wash": ((214, 210, 204), (144, 152, 174), (72, 82, 108)),
    },
    {
        "id": "p01_s2",
        "world": "underwood",
        "setup": ["set suns 0", "set lamps 63"],
        "place": (92.5, 50.0, 166.8, -90.0),
        "shard": (92.5, 51.4, 165.5),
        "cam": (91.2, 50.6, 166.8, -90.0, 14.0),
        "wait": 18.0,
        "crop": (36, 8, 248, 178),
        "wash": ((196, 232, 188), (112, 184, 120), (48, 108, 64)),
    },
    {
        "id": "p02_s4",
        "world": "still_sea",
        "setup": ["set suns 15", "set lamps 63"],
        "place": (82.7, 45.0, 180.5, 50.0),
        "shard": (83.5, 46.4, 181.5),
        "cam": (82.7, 45.8, 180.5, 55.0, -4.0),
        "wait": 17.5,
        "crop": (36, 16, 248, 176),
        "wash": ((204, 218, 226), (124, 160, 186), (60, 88, 124)),
    },
    {
        "id": "p03_s6",
        "world": "drift",
        "setup": ["set suns 15", "set lamps 63"],
        "place": (82.3, 63.0, 155.8, 0.0),
        "shard": (83.5, 64.5, 155.5),
        "cam": (82.3, 63.5, 155.8, 0.0, 14.0),
        "wait": 14.5,
        "crop": (36, 8, 248, 178),
        "wash": ((230, 220, 218), (178, 166, 180), (108, 98, 120)),
    },
    {
        "id": "p04_s10",
        "world": "hush",
        "setup": ["set suns 15", "set lamps 63"],
        "place": (70.5, 34.0, 91.5, 90.0),
        "shard": (70.5, 34.8, 93.5),
        "cam": (70.5, 34.4, 92.0, 90.0, 10.0),
        "wait": 23.0,
        "crop": (32, 12, 256, 180),
        "wash": ((222, 210, 226), (160, 136, 180), (92, 68, 120)),
    },
    {
        "id": "p05_s7",
        "world": "drift",
        "setup": ["set suns 15", "set lamps 63"],
        "place": (172.5, 89.0, 200.8, -90.0),
        "shard": (172.5, 90.5, 199.5),
        "cam": (173.2, 89.0, 200.2, -80.0, 10.0),
        "wait": 15.0,
        "crop": (36, 10, 248, 178),
        "wash": ((224, 224, 224), (162, 170, 188), (92, 100, 122)),
    },
    {
        "id": "p06_s8",
        "world": "works",
        "setup": ["set suns 15", "set lamps 63"],
        "place": (91.5, 30.0, 176.5, -90.0),
        "shard": (91.5, 30.8, 174.5),
        "cam": (91.8, 30.2, 175.8, -90.0, -1.0),
        "wait": 19.5,
        "crop": (44, 16, 232, 172),
        "wash": ((234, 220, 186), (188, 156, 98), (118, 86, 46)),
    },
    {
        "id": "p07_s3",
        "world": "underwood",
        "setup": ["set suns 1", "set lamps 63"],
        "place": (120.5, 28.0, 137.3, -90.0),
        "shard": (120.5, 29.4, 136.0),
        "cam": (120.5, 28.4, 136.5, -90.0, -2.0),
        "wait": 10.5,
        "crop": (40, 16, 240, 172),
        "wash": ((204, 220, 198), (114, 158, 126), (50, 88, 68)),
    },
    {
        "id": "p08_s5",
        "world": "still_sea",
        "setup": ["set suns 1", "set lamps 63"],
        "place": (118.5, 45.0, 135.2, 90.0),
        "shard": (118.5, 46.4, 136.5),
        "cam": (118.5, 45.4, 136.0, 86.0, -5.0),
        "wait": 17.5,
        "crop": (40, 14, 240, 174),
        "wash": ((200, 214, 224), (112, 146, 180), (54, 78, 116)),
    },
    {
        "id": "p09_s9",
        "world": "works",
        "setup": ["set suns 1", "set lamps 63"],
        "place": (120.5, 30.0, 159.0, -90.0),
        "shard": (120.5, 30.8, 157.5),
        "cam": (120.5, 30.2, 158.2, -90.0, -2.0),
        "wait": 19.0,
        "crop": (44, 18, 232, 170),
        "wash": ((230, 216, 182), (180, 146, 84), (112, 82, 42)),
    },
    {
        "id": "p10_s11",
        "world": "hush",
        "setup": ["set suns 1", "set lamps 63"],
        "place": (120.5, 34.0, 155.5, -90.0),
        "shard": (120.5, 34.8, 153.5),
        "cam": (120.5, 34.2, 154.5, -90.0, 8.0),
        "wait": 19.0,
        "crop": (36, 12, 248, 178),
        "wash": ((218, 204, 224), (150, 122, 174), (84, 60, 114)),
    },
    {
        "id": "p11_s12",
        "world": "ember",
        "setup": ["set suns 1", "set lamps 7"],
        "place": (117.8, 92.0, 131.5, 180.0),
        "shard": (116.5, 93.6, 131.5),
        "cam": (117.8, 92.0, 131.5, 180.0, 18.0),
        "wait": 16.5,
        "crop": (40, 8, 240, 176),
        "wash": ((232, 210, 190), (178, 122, 96), (108, 58, 48)),
    },
    {
        "id": "p12_s13",
        "world": "nursery",
        "setup": ["set suns 1", "set lamps 7"],
        "place": (120.5, 21.0, 155.5, -90.0),
        "shard": (120.5, 21.8, 153.5),
        "cam": (120.5, 21.2, 153.8, -92.0, -1.0),
        "wait": 8.0,
        "crop": (44, 18, 232, 172),
        "wash": ((234, 218, 216), (186, 152, 162), (112, 82, 96)),
    },
    {
        "id": "p13_s14",
        "world": "obsidian",
        "setup": ["set suns 0", "set lamps 7"],
        "place": (120.5, 39.0, 113.5, 90.0),
        "shard": (120.5, 39.8, 115.5),
        "cam": (120.5, 39.2, 114.6, 90.0, -2.0),
        "wait": 14.5,
        "crop": (44, 18, 232, 170),
        "wash": ((214, 200, 198), (150, 114, 118), (80, 58, 68)),
    },
    {
        "id": "p14_s15",
        "world": "obsidian",
        "setup": ["set suns 0", "set lamps 7"],
        "place": (116.8, 38.0, 134.5, 65.0),
        "shard": (117.5, 39.5, 135.5),
        "cam": (120.5, 38.2, 134.8, 90.0, 2.0),
        "wait": 17.5,
        "crop": (40, 14, 240, 174),
        "wash": ((210, 204, 202), (138, 132, 146), (68, 68, 86)),
    },
    {
        "id": "p15_end1",
        "world": "island",
        "setup": ["set suns 1", "set lamps 1"],
        "place": (120.5, 38.0, 132.0, 90.0),
        "shard": None,
        "cam": (120.5, 39.2, 135.2, 90.0, 6.0),
        "wait": 0.0,
        "crop": (36, 10, 248, 178),
        "wash": ((208, 210, 218), (132, 142, 172), (62, 72, 102)),
    },
    {
        "id": "p16_end2",
        "world": "meadow",
        "setup": ["set suns 1", "set lamps 1"],
        "place": (117.0, 41.0, 88.0, 76.0),
        "shard": None,
        "cam": (117.0, 41.0, 88.0, 76.0, -4.0),
        "wait": 0.0,
        "crop": (32, 14, 256, 180),
        "wash": ((214, 228, 224), (138, 176, 152), (76, 118, 96)),
    },
]


def capture_page(spec, work_dir):
    """Run build/host/play to capture HUD-free native 320x236 stage & scene frames."""
    pid = spec["id"]
    script_path = work_dir / f"{pid}.txt"
    save_dir = work_dir / f"save_{pid}"
    pics_dir = work_dir / f"pics_{pid}"
    save_dir.mkdir(parents=True, exist_ok=True)
    pics_dir.mkdir(parents=True, exist_ok=True)

    lines = list(spec["setup"])
    lines.append("set pick 0")
    lines.append("set belt 0")
    lines.append("hold - 3.2")
    lines.append("hold w 1.3")
    lines.append("hold - 1.5")

    px, py, pz, pyaw = spec["place"]
    cx, cy, cz, cyaw, cpitch = spec["cam"]

    if spec["shard"] is not None:
        lines.append(f"place {cx:.2f} {cy:.2f} {cz:.2f} {cyaw:.1f}")
        lines.append(f"face {cyaw:.1f} {cpitch:.1f}")
        lines.append("shot bg")

        sx, sy, sz = spec["shard"]
        lines.append(f"place {px:.2f} {py:.2f} {pz:.2f} {pyaw:.1f}")
        lines.append(f"at {sx:.2f} {sy:.2f} {sz:.2f}")
        lines.append("tap e")
        lines.append(f"place {cx:.2f} {cy:.2f} {cz:.2f} {cyaw:.1f}")
        lines.append(f"face {cyaw:.1f} {cpitch:.1f}")
        lines.append(f"hold - {spec['wait']:.2f}")
        lines.append("shot fg")
    else:
        lines.append(f"place {cx:.2f} {cy:.2f} {cz:.2f} {cyaw:.1f}")
        lines.append(f"face {cyaw:.1f} {cpitch:.1f}")
        lines.append("hold - 0.3")
        lines.append("shot bg")
        lines.append("shot fg")

    lines.append("quit")
    script_path.write_text("\n".join(lines) + "\n")

    cmd = [
        str(PLAY_BIN),
        "-root", str(GAME_DIR),
        "-world", spec["world"],
        "-save", str(save_dir),
        "-pics", str(pics_dir),
        str(script_path),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"play failed for {pid}: {res.stdout}\n{res.stderr}")

    bg = Image.open(pics_dir / "bg.png").convert("RGB").resize((320, 236), Image.Resampling.NEAREST)
    fg = Image.open(pics_dir / "fg.png").convert("RGB").resize((320, 236), Image.Resampling.NEAREST)
    return _clean_reticle(bg), _clean_reticle(fg)


def _clean_reticle(im):
    """Remove the tiny 11x11 center aim reticle cleanly from the captured frame."""
    arr = np.asarray(im, dtype=np.uint8).copy()
    cx, cy, r = 160, 118, 6
    xs = np.arange(cx - r, cx + r + 1)
    for y in range(cy - r, cy + r + 1):
        arr[y, cx - r:cx + r + 1] = (
            arr[y, cx - r - 1].astype(np.int32) * (cx + r - xs)[:, None]
            + arr[y, cx + r + 1].astype(np.int32) * (xs - (cx - r))[:, None]
        ) // (2 * r + 1)
    return Image.fromarray(arr)


def _sobel_mag(arr):
    """Compute gradient magnitude of a 2D float32 array."""
    p = np.pad(arr, 1, mode="edge")
    gx = (
        -p[:-2, :-2] + p[:-2, 2:]
        - 2.0 * p[1:-1, :-2] + 2.0 * p[1:-1, 2:]
        - p[2:, :-2] + p[2:, 2:]
    )
    gy = (
        -p[:-2, :-2] - 2.0 * p[:-2, 1:-1] - p[:-2, 2:]
        + p[2:, :-2] + 2.0 * p[2:, 1:-1] + p[2:, 2:]
    )
    return np.hypot(gx, gy)


def _deckle_mask(w, h, seed):
    """Organic slightly uneven hand-drawn plate boundary (True = inside plate)."""
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)

    def edge_wave(n):
        t = np.linspace(0.0, 1.0, n, dtype=np.float32)
        v = np.zeros(n, dtype=np.float32)
        for freq, amp in ((2.0, 0.7), (5.0, 0.45), (11.0, 0.25)):
            ph = float(rng.uniform(0.0, 2.0 * math.pi))
            v += amp * np.sin(2.0 * math.pi * freq * t + ph)
        return v

    top_m = 2.4 + edge_wave(w)
    bot_m = (h - 2.4) + edge_wave(w)
    left_m = 2.6 + edge_wave(h)
    right_m = (w - 2.6) + edge_wave(h)

    inside = (
        (yy >= top_m[None, :])
        & (yy <= bot_m[None, :])
        & (xx >= left_m[:, None])
        & (xx <= right_m[:, None])
    )
    dist_corner = np.minimum(
        np.minimum(np.hypot(xx - 3, yy - 3), np.hypot(xx - (w - 4), yy - 3)),
        np.minimum(np.hypot(xx - 3, yy - (h - 4)), np.hypot(xx - (w - 4), yy - (h - 4))),
    )
    inside &= ~((xx < 4) & (yy < 4) & (dist_corner > 2.2))
    inside &= ~((xx > w - 5) & (yy < 4) & (dist_corner > 2.2))
    inside &= ~((xx < 4) & (yy > h - 5) & (dist_corner > 2.2))
    inside &= ~((xx > w - 5) & (yy > h - 5) & (dist_corner > 2.2))

    p = np.pad(inside, 1, mode="constant", constant_values=False)
    border = inside & ~(p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:])
    return inside, border


def stage_watercolor(bg_img, fg_img, spec, page_index):
    """Turn the captured world stage (bg + soft light pools from fg) into a clean
    paper-first lamplight watercolor-and-ink background (112x84)."""
    x0, y0, cw, ch = spec["crop"]
    box = (x0, y0, x0 + cw, y0 + ch)
    bg_s = np.asarray(
        bg_img.crop(box).resize((PLATE_W, PLATE_H), Image.Resampling.BILINEAR),
        dtype=np.float32,
    ) / 255.0
    fg_s = np.asarray(
        fg_img.crop(box).resize((PLATE_W, PLATE_H), Image.Resampling.BILINEAR),
        dtype=np.float32,
    ) / 255.0

    luma_bg = 0.299 * bg_s[:, :, 0] + 0.587 * bg_s[:, :, 1] + 0.114 * bg_s[:, :, 2]
    luma_fg = 0.299 * fg_s[:, :, 0] + 0.587 * fg_s[:, :, 1] + 0.114 * fg_s[:, :, 2]

    # Smooth architectural luminance so block grain dissolves into soft watercolor washes.
    lo_bg, hi_bg = np.percentile(luma_bg, [6, 95])
    norm_bg = np.clip((luma_bg - lo_bg) / max(0.15, hi_bg - lo_bg), 0.0, 1.0)
    bg_smooth = np.asarray(
        Image.fromarray((norm_bg * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.6)),
        dtype=np.float32,
    ) / 255.0
    bg_edge = _sobel_mag(bg_smooth)

    # Extract soft warm glow pools from the live scene (lamps, bells, sunlight, fire).
    glow_delta = np.clip(luma_fg - luma_bg, 0.0, 1.0)
    glow_soft = np.asarray(
        Image.fromarray((glow_delta * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2.5)),
        dtype=np.float32,
    ) / 255.0

    wash_pale = nearest_idx(spec["wash"][0])
    wash_mid = nearest_idx(spec["wash"][1])

    rng = np.random.default_rng(1000 + page_index * 37)
    yy, xx = np.mgrid[0:PLATE_H, 0:PLATE_W].astype(np.float32)
    nx = (xx - PLATE_W * 0.5) / (PLATE_W * 0.5)
    ny = (yy - PLATE_H * 0.5) / (PLATE_H * 0.5)
    lamp_pool = np.exp(-0.70 * (nx * nx + ny * ny))
    grain = rng.normal(0.0, 0.015, (PLATE_H, PLATE_W)).astype(np.float32)

    out = np.full((PLATE_H, PLATE_W), PAPER_MID, dtype=np.uint8)

    # Paper-first lamplight wash: warm paper glows in lit zones & center; 2 soft washes tint
    # shadowed architectural planes cleanly without ever muddying the drawing.
    val = 0.50 * bg_smooth + 0.34 * lamp_pool + 0.38 * glow_soft + 0.08 + grain
    out[val > 0.62] = PAPER_BRIGHT
    out[(val <= 0.62) & (val > 0.44)] = PAPER_MID
    out[(val <= 0.44) & (val > 0.28)] = wash_pale
    out[val <= 0.28] = wash_mid

    # Soft warm paper glow where live scene light is strongest (never muddy yellow puddles).
    out[glow_soft > 0.34] = PAPER_BRIGHT
    out[(glow_soft > 0.56) & (yy < PLATE_H * 0.72)] = LAMP_GOLD

    # Clean, sparse sepia ink strokes only on genuine architectural silhouettes.
    out[(bg_edge > 0.42) & (bg_edge <= 0.72) & (glow_soft < 0.30)] = INK_LIGHT
    out[(bg_edge > 0.72) & (glow_soft < 0.36)] = INK_MID

    return out


def apply_deckle(out, page_index):
    """Apply an organic slightly uneven paper border with broken sepia pen ticks."""
    rng = np.random.default_rng(2000 + page_index * 19)
    yy, xx = np.mgrid[0:PLATE_H, 0:PLATE_W].astype(np.float32)
    inside, border = _deckle_mask(PLATE_W, PLATE_H, seed=700 + page_index * 19)
    out[~inside] = 0
    rim_ink = border & (
        (np.sin(xx * 0.45 + yy * 0.32 + page_index * 1.7) + rng.uniform(-0.3, 0.5, (PLATE_H, PLATE_W))) > 0.15
    )
    out[rim_ink] = INK_LIGHT
    return out


# ---- Hand-drawn 1:1 ink & wash drawing primitives ----

def _put(img, x, y, c):
    if 3 <= x < PLATE_W - 3 and 3 <= y < PLATE_H - 3:
        img[y, x] = c


def _line(img, x0, y0, x1, y1, c):
    steps = max(1, abs(int(x1) - int(x0)), abs(int(y1) - int(y0)))
    for i in range(steps + 1):
        x = int(round(x0 + (x1 - x0) * i / steps))
        y = int(round(y0 + (y1 - y0) * i / steps))
        _put(img, x, y, c)


def _glow(img, cx, cy, r=5, core=LAMP_CORE, halo=LAMP_GOLD):
    """Soft warm lamplight pool on paper behind a lamp, bell, or star."""
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            d2 = dx * dx + dy * dy
            if d2 <= r * r:
                x, y = cx + dx, cy + dy
                if 3 <= x < PLATE_W - 3 and 3 <= y < PLATE_H - 3:
                    if d2 <= max(1, (r // 3) ** 2):
                        img[y, x] = core
                    elif d2 <= max(2, (r * 2 // 3) ** 2) and img[y, x] != INK_DARK:
                        img[y, x] = halo
                    elif img[y, x] not in (INK_DARK, INK_MID, core, halo):
                        img[y, x] = PAPER_BRIGHT


def _star(img, cx, cy, r=3, core=LAMP_CORE, halo=LAMP_GOLD):
    for d in range(-r, r + 1):
        _put(img, cx + d, cy, core if abs(d) <= 1 else halo)
        _put(img, cx, cy + d, core if abs(d) <= 1 else halo)
    if r >= 2:
        for dx, dy in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
            _put(img, cx + dx, cy + dy, halo)
    _put(img, cx, cy, core)


def _lamp(img, cx, cy, lit=True):
    """Crisp hand-drawn lantern on ground or table (lit or dark with wisp)."""
    if lit:
        _glow(img, cx, cy - 2, r=5)
    # Lantern housing.
    for dy in (-3, -2, -1, 0):
        _put(img, cx - 2, cy + dy, INK_DARK)
        _put(img, cx + 2, cy + dy, INK_DARK)
        for dx in (-1, 0, 1):
            _put(img, cx + dx, cy + dy, LAMP_CORE if (lit and dy in (-2, -1)) else (INK_MID if not lit else LAMP_GOLD))
    for dx in (-2, -1, 0, 1, 2):
        _put(img, cx + dx, cy - 4, INK_DARK)
        _put(img, cx + dx, cy + 1, INK_DARK)
    _put(img, cx, cy - 5, INK_DARK)
    if not lit:
        # Thin curled wisp of smoke rising from the dark lamp.
        _put(img, cx, cy - 6, INK_LIGHT)
        _put(img, cx + 1, cy - 7, INK_LIGHT)
        _put(img, cx, cy - 8, INK_LIGHT)
        _put(img, cx - 1, cy - 9, INK_LIGHT)


def _flower(img, cx, cy):
    """Tiny unmistakable five-petal white flower with green stem."""
    _put(img, cx, cy + 2, GREEN_LEAF)
    _put(img, cx, cy + 3, INK_DARK)
    for dx, dy in ((0, -1), (-1, 0), (1, 0), (-1, 1), (1, 1)):
        _put(img, cx + dx, cy + dy, WHITE_PETAL)
    _put(img, cx, cy, LAMP_GOLD)


def _crystal(img, cx, base_y, h, w, col):
    """Faceted crystalline shard rising from the floor."""
    for dy in range(h):
        y = base_y - dy
        t = dy / max(1, h - 1)
        hw = max(0, int(round(w * (1.0 - 0.85 * t))))
        for dx in range(-hw, hw + 1):
            if abs(dx) == hw or dy == 0 or dy == h - 1:
                _put(img, cx + dx, y, INK_DARK)
            elif dx < 0:
                _put(img, cx + dx, y, LAMP_CORE if t > 0.45 else col)
            else:
                _put(img, cx + dx, y, col)


def _bell(img, cx, cy, ringing=True, halo_r=5):
    """Small hanging bronze/gold bell with optional glow & sound arcs."""
    if ringing and halo_r > 0:
        _glow(img, cx, cy, r=halo_r)
    _put(img, cx, cy - 3, INK_DARK)
    for dx in (-1, 0, 1):
        _put(img, cx + dx, cy - 2, INK_DARK if abs(dx) == 1 else LAMP_GOLD)
        _put(img, cx + dx, cy - 1, LAMP_GOLD)
    for dx in (-2, -1, 0, 1, 2):
        _put(img, cx + dx, cy, INK_DARK if abs(dx) == 2 else LAMP_GOLD)
    _put(img, cx, cy + 1, INK_DARK)
    if ringing:
        _put(img, cx - 4, cy - 1, INK_LIGHT)
        _put(img, cx + 4, cy - 1, INK_LIGHT)


def _pearls(img, cx, bell_y, count):
    """Draw 1..8 crisp countable pearl lights above a bell (up to 4 per row, uniform 3px pitch),
    each inked as a tiny bright star-bead with a hairline sepia rim so every dot counts at 1:1."""
    y_bot = bell_y - 6
    for k in range(count):
        r = k // 4
        in_row = min(count, 4) if r == 0 else count - 4
        col = k % 4
        px = cx + col * 3 - ((in_row - 1) * 3) // 2
        py = y_bot - r * 3
        for ox, oy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            _put(img, px + ox, py + oy, INK_DARK)
        _put(img, px, py, WHITE_PETAL)


def _ladder(img, x, y_bot, y_top, tilt=0.0):
    """Crisp hand-inked wooden ladder with clear rungs."""
    steps = max(1, y_bot - y_top)
    for y in range(y_top, y_bot + 1):
        ox = int(round((y_bot - y) * tilt))
        _put(img, x - 2 + ox, y, INK_DARK)
        _put(img, x + 2 + ox, y, INK_DARK)
        if (y_bot - y) % 4 == 2:
            for dx in (-1, 0, 1):
                _put(img, x + dx + ox, y, WOOD_MID)


def _fig(img, cx, foot_y, h, coat, pose="stand", facing=1, dark_hood=False, hood_glow=LAMP_CORE):
    """Draw a readable 1:1 hooded figure with unmistakable face-light and gesture."""
    h = max(12, int(h))
    head_r = max(2, min(4, h // 6))
    is_sit = pose in ("sit", "kneel", "float")
    body_h = int(h * (0.58 if is_sit else 0.72))
    head_y = foot_y - body_h - head_r + 1
    body_top = head_y + head_r
    half_w = max(2, h // 5)

    # Special reclining/floating pose (for S4 floating in water).
    if pose == "float":
        for dx in range(-7, 8):
            _put(img, cx + dx, foot_y - 1, INK_DARK)
            _put(img, cx + dx, foot_y, coat)
            _put(img, cx + dx, foot_y + 1, INK_DARK)
        # Head resting buoyantly on left/right with glowing hood-face.
        hx = cx - 6 * facing
        for dy in (-2, -1, 0, 1):
            for dx in (-2, -1, 0, 1, 2):
                if dx * dx + dy * dy <= 4:
                    _put(img, hx + dx, foot_y - 2 + dy, INK_DARK if dx * dx + dy * dy >= 3 else coat)
        _put(img, hx, foot_y - 3, hood_glow)
        _put(img, hx + facing, foot_y - 3, LAMP_GOLD)
        return

    # Long hooded coat silhouette with crisp sepia ink outline.
    lean = facing * 2 if pose in ("bow", "kneel") else 0
    for y in range(body_top, foot_y + 1):
        t = (y - body_top) / max(1, foot_y - body_top)
        w = int(round(half_w * ((0.95 + 0.65 * t) if is_sit else (0.72 + 0.55 * t))))
        ox = int(round(lean * (1.0 - t)))
        for x in range(cx + ox - w, cx + ox + w + 1):
            if x == cx + ox - w or x == cx + ox + w or y == foot_y:
                _put(img, x, y, INK_DARK)
            else:
                _put(img, x, y, coat)

    # Hooded head with unmistakable glowing face-light (or pale rim light for the eighth).
    hx = cx + lean
    for dy in range(-head_r, head_r + 1):
        for dx in range(-head_r, head_r + 1):
            d2 = dx * dx + dy * dy
            if d2 <= head_r * head_r + 1:
                rim = d2 >= max(2, (head_r - 1) * (head_r - 1) + 1)
                _put(img, hx + dx, head_y + dy, INK_DARK if (rim or dark_hood) else coat)

    if dark_hood:
        # Dark hood with crisp pale rim light along his face edge (story.md).
        _put(img, hx + facing * (head_r - 1), head_y, PAPER_BRIGHT)
        _put(img, hx + facing * (head_r - 1), head_y - 1, PAPER_MID)
        if head_r >= 3:
            _put(img, hx + facing * head_r, head_y, WHITE_PETAL)
    else:
        # Warm light shining from inside the hood.
        fx = hx + facing * max(0, head_r - 2)
        _put(img, fx, head_y, hood_glow)
        _put(img, fx + facing, head_y, LAMP_GOLD)
        if head_r >= 3:
            _put(img, fx, head_y + 1, LAMP_GOLD)

    # Expressive arms & hands readable at 1:1.
    arm_y = body_top + max(2, body_h // 5)
    ax = cx + lean
    if pose == "lift_lamp":
        for k in range(1, max(5, h // 3 + 1)):
            _put(img, ax + facing * (half_w - 1), arm_y - k, INK_DARK)
            _put(img, ax + facing * half_w, arm_y - k, coat)
        lx, ly = ax + facing * half_w, arm_y - max(5, h // 3 + 1) - 1
        _glow(img, lx, ly, r=5)
        _put(img, lx, ly, LAMP_CORE)
    elif pose == "point_up":
        for k in range(1, max(6, h // 3 + 2)):
            _put(img, ax + facing * (half_w + k // 2), arm_y - k, INK_DARK)
            _put(img, ax + facing * (half_w + k // 2) - facing, arm_y - k, coat)
        _put(img, ax + facing * (half_w + max(6, h // 3 + 2) // 2), arm_y - max(6, h // 3 + 2), PAPER_BRIGHT)
    elif pose == "clap":
        _line(img, ax + facing * half_w, arm_y, ax + facing * (half_w + 3), arm_y - 2, INK_DARK)
        _line(img, ax + facing * half_w, arm_y + 2, ax + facing * (half_w + 3), arm_y, INK_DARK)
        _put(img, ax + facing * (half_w + 4), arm_y - 1, PAPER_BRIGHT)
    elif pose == "reach":
        _line(img, ax + facing * half_w, arm_y, ax + facing * (half_w + 5), arm_y + 1, INK_DARK)
        _line(img, ax + facing * half_w, arm_y + 1, ax + facing * (half_w + 4), arm_y + 2, coat)
        _put(img, ax + facing * (half_w + 5), arm_y + 1, PAPER_BRIGHT)
    elif pose == "hands_up":
        # Staring down at both raised hands in astonishment (S14).
        _line(img, ax + facing * half_w, arm_y + 1, ax + facing * (half_w + 4), arm_y - 1, INK_DARK)
        _line(img, ax + facing * half_w, arm_y + 3, ax + facing * (half_w + 3), arm_y + 1, INK_DARK)
        _put(img, ax + facing * (half_w + 4), arm_y - 1, WHITE_PETAL)
        _put(img, ax + facing * (half_w + 3), arm_y + 1, WHITE_PETAL)
    elif pose == "carry_ladder":
        # Long wooden ladder resting horizontally/diagonally across his shoulder (S7).
        _line(img, ax - 10, arm_y + 1, ax + 11, arm_y - 5, INK_DARK)
        _line(img, ax - 10, arm_y + 3, ax + 11, arm_y - 3, INK_DARK)
        for k in range(-8, 10, 4):
            ry = arm_y + 2 - int(round(k * 6 / 21))
            _put(img, ax + k, ry, WOOD_MID)
    elif pose == "stir_hand":
        # Seated figure lifting one large hand slightly (S14).
        _line(img, ax + facing * half_w, arm_y + 2, ax + facing * (half_w + 5), arm_y - 2, INK_DARK)
        _put(img, ax + facing * (half_w + 5), arm_y - 2, WHITE_PETAL)
        _put(img, ax + facing * (half_w + 6), arm_y - 2, LAMP_GOLD)
    elif pose == "bow":
        _line(img, ax + facing * half_w, arm_y + 2, ax + facing * (half_w + 4), arm_y + 5, INK_DARK)
        _put(img, ax + facing * (half_w + 4), arm_y + 5, PAPER_BRIGHT)


def ink_scene(img, spec):
    """Hand-ink crisp 1:1 figures, faces, hands, and focal props onto the real world stage."""
    pid = spec["id"]

    if pid == "p00_s1":
        # S1: Eight on the high tower terrace before the dark door; lamp lifted high, two stars kindling.
        # Soft twilight night-sky wash across the upper sky so the kindled stars gleam clearly.
        sky_w = nearest_idx(spec["wash"][1])
        for y in range(3, 24):
            for x in range(3, PLATE_W - 3):
                if img[y, x] in (PAPER_BRIGHT, PAPER_MID):
                    img[y, x] = sky_w
        _star(img, 44, 14, r=3)
        _star(img, 67, 11, r=2)
        # Back row across terrace.
        _fig(img, 24, 53, 18, C_SINGER, "stand", 1)
        _fig(img, 36, 54, 19, C_DIVER, "lift_lamp", 1)
        _fig(img, 49, 55, 20, C_GARDENER, "lift_lamp", 1)
        _fig(img, 61, 55, 19, C_SMITH, "stand", -1)
        _fig(img, 72, 54, 18, C_KITE, "point_up", -1)
        _fig(img, 83, 55, 16, C_GRANDMA, "clap", -1)
        _fig(img, 94, 54, 20, C_EIGHTH, "stand", -1, dark_hood=True)
        _ladder(img, 99, 54, 34)
        # Small Machinist slightly forward.
        _fig(img, 42, 58, 16, C_MACHINIST, "stand", 1)

    elif pid == "p01_s2":
        # S2: Greenhouse — green daylight floods the house as a line of light rises straight
        # from the planted sprout up into the hanging bud under the glass roof.
        green_pale = nearest_idx((196, 232, 188))
        green_soft = nearest_idx((156, 212, 152))
        # Flood the glasshouse softly with luminous green daylight radiating from the beam & bud.
        for y in range(4, 68):
            for x in range(4, PLATE_W - 4):
                if img[y, x] in (INK_DARK, INK_MID):
                    continue
                d = abs(x - 56)
                r_bud = math.hypot(x - 56, y - 14)
                if r_bud < 18 or d < 7 + (58 - y) // 9:
                    img[y, x] = PAPER_BRIGHT if (d < 4 or r_bud < 9) else green_soft
                elif y < 54 or img[y, x] in (PAPER_BRIGHT, PAPER_MID):
                    img[y, x] = green_pale
        # Hanging root-bud under the glasshouse roof at top center (56, 13), bursting with green dawn.
        _glow(img, 56, 14, r=10, core=WHITE_PETAL, halo=CR_GREEN)
        for dy in range(-5, 5):
            w = 5 - abs(dy) // 2
            for dx in range(-w, w + 1):
                if abs(dx) == w or dy in (-5, 4):
                    _put(img, 56 + dx, 13 + dy, INK_DARK)
                else:
                    _put(img, 56 + dx, 13 + dy, WHITE_PETAL if dy > 0 and abs(dx) <= 2 else CR_GREEN)
        # Straight glowing green line of light rising from the planted sprout (56, 59) to the bud (56, 17).
        for y in range(18, 60):
            _put(img, 56, y, WHITE_PETAL if y % 3 != 0 else LAMP_CORE)
            _put(img, 55, y, CR_GREEN if y % 2 == 0 else PAPER_BRIGHT)
            _put(img, 57, y, CR_GREEN if y % 2 == 1 else PAPER_BRIGHT)
            if y % 4 == 0:
                _put(img, 54, y, green_soft)
                _put(img, 58, y, green_soft)
        # Organic green sparks drifting gently off the rising line of light.
        for sx, sy in ((49, 25), (63, 23), (51, 35), (61, 33), (48, 45), (64, 44), (52, 51), (60, 49)):
            _put(img, sx, sy, WHITE_PETAL)
            _put(img, sx + 1, sy, CR_GREEN)
        # Sprouting green fern & moss cushion at the foot of the beam.
        for dx, dy in ((0, -4), (-2, -3), (2, -3), (-4, -1), (4, -1), (-1, -1), (1, -1), (-3, 1), (3, 1)):
            _put(img, 56 + dx, 61 + dy, GREEN_LEAF)
        _line(img, 56, 62, 56, 57, INK_DARK)
        _line(img, 56, 60, 52, 58, INK_DARK)
        _line(img, 56, 60, 60, 58, INK_DARK)
        # Watering can beside the planting bed.
        for y in (59, 60, 61):
            for x in (45, 46, 47, 48):
                _put(img, x, y, INK_DARK if (x in (45, 48) or y in (59, 61)) else C_GARDENER)
        _line(img, 48, 60, 50, 58, INK_DARK)
        # Gardener clapping and friends gathered in an open semicircle around the beam.
        _fig(img, 36, 64, 21, C_GARDENER, "clap", 1)
        _fig(img, 18, 60, 21, C_SMITH, "stand", 1)
        _fig(img, 27, 68, 21, C_EIGHTH, "stand", 1, dark_hood=True)
        _fig(img, 74, 64, 18, C_MACHINIST, "clap", -1)
        _fig(img, 84, 59, 20, C_KITE, "point_up", -1)
        _fig(img, 94, 63, 21, C_SINGER, "stand", -1)
        _fig(img, 65, 58, 15, C_GRANDMA, "sit", -1)

    elif pid == "p02_s4":
        # S4: Still Sea sandbank — diver teaches grandmother to float; everybody laughs.
        # Gentle ripples around the two floating in the pool (center-right).
        _line(img, 52, 52, 68, 52, CR_BLUE)
        _line(img, 56, 55, 76, 55, CR_BLUE)
        _fig(img, 61, 49, 17, C_GRANDMA, "float", 1)
        _fig(img, 74, 52, 19, C_DIVER, "lift_lamp", -1)
        # Friends laughing & clapping from the foreground banks.
        _fig(img, 28, 66, 24, C_GARDENER, "clap", 1)
        _fig(img, 42, 54, 18, C_KITE, "point_up", 1)
        _fig(img, 88, 65, 24, C_SMITH, "clap", -1)
        _fig(img, 18, 56, 17, C_MACHINIST, "stand", 1)
        _fig(img, 96, 55, 18, C_EIGHTH, "stand", -1, dark_hood=True)

    elif pid == "p03_s6":
        # S6: Drift meadow — kite flyer on floating rock with kite high; friends pulled on trailing rope.
        # High soaring diamond kite + taut string down to the kite flyer.
        kx, ky = 79, 14
        for dy in range(-5, 6):
            w = 5 - abs(dy)
            for dx in range(-w, w + 1):
                _put(img, kx + dx, ky + dy, INK_DARK if abs(dx) == w else PAPER_BRIGHT)
        _put(img, kx, ky, CR_OPAL)
        _line(img, kx, ky + 5, 70, 32, INK_DARK)
        # Floating crystal-veined rock lifting high off the meadow grass.
        for dy in range(-4, 5):
            w = 8 - abs(dy)
            for dx in range(-w, w + 1):
                c = INK_DARK if abs(dx) == w or abs(dy) == 4 else (CR_WHITE if dy < 0 else INK_LIGHT)
                _put(img, 69 + dx, 46 + dy, c)
        _fig(img, 69, 42, 18, C_KITE, "point_up", 1)
        # Trailing rope arcing from the lifting rock down to the four clinging friends.
        _line(img, 61, 47, 50, 56, INK_DARK)
        _line(img, 50, 56, 39, 60, INK_DARK)
        _line(img, 39, 60, 29, 63, INK_DARK)
        _line(img, 29, 63, 19, 65, INK_DARK)
        _fig(img, 50, 64, 18, C_DIVER, "reach", 1)
        _fig(img, 39, 68, 19, C_GARDENER, "reach", 1)
        _fig(img, 29, 70, 16, C_MACHINIST, "reach", 1)
        _fig(img, 19, 71, 19, C_EIGHTH, "reach", 1, dark_hood=True)
        _fig(img, 88, 69, 15, C_GRANDMA, "sit", -1)

    elif pid == "p04_s10":
        # S10: Hush gallery — eight companions in an arc matching the live view (8..1 left-to-right,
        # singer center-front with 7 raised high) and countable pearl rows 1..8 over every bell.
        sky_w = nearest_idx((104, 82, 134))
        sky_fade = nearest_idx((156, 134, 176))
        for y in range(4, 48):
            for x in range(4, PLATE_W - 4):
                if img[y, x] in (INK_DARK, INK_MID):
                    continue
                edge = 44 + int(2.5 * math.sin(x * 0.14))
                if y < edge - 3:
                    img[y, x] = sky_w
                elif y < edge:
                    img[y, x] = sky_fade
        # Left-to-right matches S10 camera (looking south): Eighth(8), Smith(6), Machinist(5),
        # Diver(4), Grandmother(3), Kite(2), Gardener(1), plus Singer(7) raised at center.
        arc = [
            (15, 67, 19, C_EIGHTH, True,  8, 34),
            (30, 69, 18, C_SMITH,  False, 6, 41),
            (44, 70, 16, C_MACHINIST, False, 5, 34),
            (64, 70, 18, C_DIVER,  False, 4, 41),
            (77, 69, 14, C_GRANDMA, False, 3, 34),
            (88, 68, 17, C_KITE,   False, 2, 41),
            (99, 67, 18, C_GARDENER, False, 1, 34),
        ]
        for fx, fy, fh, fc, dh, n_pearls, by in arc:
            _fig(img, fx, fy, fh, fc, "sit" if fc == C_GRANDMA else "stand", 1 if fx < 54 else -1, dark_hood=dh)
            _bell(img, fx, by, ringing=True, halo_r=3)
            _pearls(img, fx, by, n_pearls)
        # Singer center-front in the open gap between Machinist and Diver, her 7th bell held high.
        _fig(img, 54, 76, 21, C_SINGER, "lift_lamp", 1)
        _bell(img, 54, 20, ringing=True, halo_r=3)
        _pearls(img, 54, 20, 7)

    elif pid == "p05_s7":
        # S7: Lighthouse parapet — kite flyer points straight up at sky; eighth shoulders the ladder.
        _star(img, 64, 14, r=3)
        _fig(img, 74, 71, 28, C_KITE, "point_up", -1)
        _fig(img, 36, 71, 29, C_EIGHTH, "carry_ladder", 1, dark_hood=True)

    elif pid == "p06_s8":
        # S8: Works yard — machinist and eighth beside counting table with four glowing lamps.
        # Wooden counting table center.
        for x in range(44, 69):
            _put(img, x, 58, INK_DARK)
            _put(img, x, 59, WOOD_MID)
            _put(img, x, 60, INK_DARK)
        for y in range(60, 71):
            _put(img, 46, y, INK_DARK)
            _put(img, 66, y, INK_DARK)
        # Four lit counting lamps in a glowing row behind the table.
        for lx in (45, 52, 60, 67):
            _lamp(img, lx, 55, lit=True)
        # Eighth on left leaning slightly, Machinist on right counting.
        _fig(img, 32, 72, 26, C_EIGHTH, "bow", 1, dark_hood=True)
        _fig(img, 80, 72, 23, C_MACHINIST, "clap", -1)

    elif pid == "p07_s3":
        # S3: Hall under tree — gardener sits by lamp; eighth gently lays coat round her; emerald crystal.
        _lamp(img, 28, 68, lit=True)
        _crystal(img, 39, 69, 13, 3, CR_GREEN)
        _crystal(img, 51, 69, 17, 4, CR_GREEN)
        _fig(img, 46, 69, 23, C_GARDENER, "sit", 1)
        # Folded coat/blanket draped over her shoulders.
        for dx in range(-4, 5):
            _put(img, 46 + dx, 59, INK_DARK)
            _put(img, 46 + dx, 60, C_EIGHTH)
        _fig(img, 63, 70, 26, C_EIGHTH, "bow", -1, dark_hood=True)

    elif pid == "p08_s5":
        # S5: Still Sea jetty — diver sits in blue crystal; eighth holds line to drifting boat.
        # Rowing boat out on the dark water (upper-right) with hull, gunwale, and resting oar.
        for dx in range(-10, 11):
            _put(img, 81 + dx, 40, INK_DARK)
            if abs(dx) <= 9:
                _put(img, 81 + dx, 41, WOOD_MID)
            if abs(dx) <= 7:
                _put(img, 81 + dx, 42, WOOD_MID)
            if abs(dx) <= 6:
                _put(img, 81 + dx, 43, INK_DARK)
        _line(img, 75, 39, 86, 40, INK_DARK)
        # Water ripples around boat.
        _line(img, 69, 45, 93, 45, CR_BLUE)
        _line(img, 73, 47, 89, 47, CR_BLUE)
        # Diver seated on left jetty with blue crystals and lamp.
        _lamp(img, 24, 67, lit=True)
        _crystal(img, 34, 68, 16, 4, CR_BLUE)
        _crystal(img, 45, 68, 11, 3, CR_BLUE)
        _fig(img, 39, 68, 22, C_DIVER, "sit", 1)
        # Eighth at the jetty rim holding the taut rope out to the boat.
        _fig(img, 60, 62, 24, C_EIGHTH, "reach", 1, dark_hood=True)
        _line(img, 65, 51, 74, 42, INK_DARK)

    elif pid == "p09_s9":
        # S9: Works alcove — machinist sits still inside tall yellow citrine crystals; counter ticks on.
        _lamp(img, 24, 69, lit=True)
        _crystal(img, 40, 70, 22, 5, CR_YELLOW)
        _crystal(img, 54, 70, 16, 4, CR_YELLOW)
        _fig(img, 46, 70, 22, C_MACHINIST, "sit", 1)
        _crystal(img, 33, 70, 12, 3, CR_YELLOW)
        # Counting table on the right still ticking with a glowing lamp.
        for x in range(69, 87):
            _put(img, x, 61, INK_DARK)
            _put(img, x, 62, WOOD_MID)
            _put(img, x, 63, INK_DARK)
        for y in range(63, 71):
            _put(img, 71, y, INK_DARK)
            _put(img, 84, y, INK_DARK)
        _lamp(img, 78, 59, lit=True)

    elif pid == "p10_s11":
        # S11: Choir door — tall arched barred doorway in soft violet wash; singer sits alone
        # inside violet crystals with three bells (1, 2, 3 pearls); eighth stands quietly apart.
        door_w = nearest_idx((102, 78, 128))
        bar_w = nearest_idx((74, 54, 98))
        # Tall arched shut Choir doorway behind the singer & bells (x=14..72, rising to y=8).
        for y in range(6, 71):
            arch_dx = 29 if y >= 24 else int(round(29.0 * math.sqrt(max(0.0, 1.0 - ((24 - y) / 18.0) ** 2))))
            for x in range(43 - arch_dx, 43 + arch_dx + 1):
                if img[y, x] in (INK_DARK, INK_MID):
                    continue
                if abs(x - 43) == arch_dx:
                    img[y, x] = INK_MID
                else:
                    img[y, x] = bar_w if (x % 5 == 0 and y > 12) else door_w
        _lamp(img, 20, 71, lit=True)
        _crystal(img, 34, 72, 16, 4, CR_VIOLET)
        _crystal(img, 52, 72, 18, 4, CR_VIOLET)
        _fig(img, 43, 72, 21, C_SINGER, "sit", 1)
        for bx, by, n_pearls in ((29, 39, 1), (43, 30, 2), (57, 39, 3)):
            _bell(img, bx, by, ringing=True, halo_r=3)
            _pearls(img, bx, by, n_pearls)
        # The eighth standing quietly apart outside the door on the right, listening.
        _fig(img, 84, 72, 26, C_EIGHTH, "stand", -1, dark_hood=True)

    elif pid == "p11_s12":
        # S12: Ember chimney — long ladder climbing up the dark shaft; sudden white-gold daylight on him.
        # Broad luminous beam of daylight pouring down from the breach at top.
        for y in range(4, 62):
            half = 5 + (y - 4) // 4
            for x in range(56 - half, 56 + half + 1):
                if 3 <= x < PLATE_W - 3:
                    d = abs(x - 56)
                    if d <= half * 0.55:
                        img[y, x] = LAMP_CORE
                    elif d <= half * 0.85 and (x + y) % 2 == 0:
                        img[y, x] = LAMP_GOLD
                    elif img[y, x] != INK_DARK:
                        img[y, x] = PAPER_BRIGHT
        # Tall ladder running straight up into the light.
        _ladder(img, 56, 78, 36)
        # The eighth near the top of the ladder, hood thrown back, bathed in daylight.
        _fig(img, 56, 45, 22, C_EIGHTH, "stand", 1, dark_hood=True)
        # Tiny sun-bright breach overhead.
        _star(img, 56, 11, r=4, core=WHITE_PETAL, halo=LAMP_CORE)

    elif pid == "p12_s13":
        # S13: Nursery — grandmother sleeps in opal crystal; eighth leans in holding white flower.
        _lamp(img, 26, 68, lit=True)
        _crystal(img, 35, 69, 15, 4, CR_OPAL)
        _crystal(img, 49, 69, 13, 3, CR_OPAL)
        _fig(img, 42, 69, 20, C_GRANDMA, "sit", 1)
        _fig(img, 65, 70, 26, C_EIGHTH, "reach", -1, dark_hood=True)
        # Five-petal white flower held between them with subtle dark rim.
        for dy in (-2, -1, 0, 1, 2):
            for dx in (-2, -1, 0, 1, 2):
                if dx * dx + dy * dy == 4:
                    _put(img, 55 + dx, 54 + dy, INK_LIGHT)
        _flower(img, 55, 54)

    elif pid == "p13_s14":
        # S14: Obsidian — dark guttered lamp with smoke; smith's hand stirs in red crystal; eighth stares at hands.
        _crystal(img, 67, 68, 17, 4, CR_RED)
        _crystal(img, 82, 68, 14, 4, CR_RED)
        _fig(img, 74, 68, 24, C_SMITH, "stir_hand", -1)
        # Guttered dark lamp between them with rising curl of smoke.
        _lamp(img, 55, 67, lit=False)
        # Eighth stepped back on the left, staring down at his own raised hands.
        _fig(img, 36, 68, 25, C_EIGHTH, "hands_up", 1, dark_hood=True)

    elif pid == "p14_s15":
        # S15: Obsidian dark house — warm lit window and doorway; eighth bows laying white flower on doorstep.
        _glow(img, 56, 48, r=11, core=LAMP_CORE, halo=LAMP_GOLD)
        _glow(img, 32, 46, r=6, core=LAMP_GOLD, halo=PAPER_BRIGHT)
        _glow(img, 80, 46, r=6, core=LAMP_GOLD, halo=PAPER_BRIGHT)
        _fig(img, 46, 70, 25, C_EIGHTH, "bow", 1, dark_hood=True)
        for dx in (-2, -1, 0, 1, 2):
            _put(img, 56 + dx, 69, INK_MID)
            _put(img, 56 + dx, 70, INK_DARK)
        _flower(img, 56, 66)

    elif pid == "p15_end1":
        # Final page 1: lone small figure before warm house under full starry sky (all 9 stars).
        stars = [(18, 13, 2), (31, 9, 2), (45, 16, 2), (56, 8, 3), (69, 13, 2),
                 (83, 10, 2), (95, 17, 2), (39, 21, 1), (77, 20, 1)]
        for sx, sy, sr in stars:
            _star(img, sx, sy, r=sr)
        _glow(img, 56, 57, r=8, core=LAMP_GOLD, halo=PAPER_BRIGHT)
        _fig(img, 55, 73, 19, C_PLAYER, "stand", 1, hood_glow=LAMP_GOLD)
        _star(img, 61, 64, r=2)

    elif pid == "p16_end2":
        # Final page 2: morning outside — kite high, all companions in wildflowers, small lamp set in grass.
        kx, ky = 82, 17
        for dy in range(-4, 5):
            w = 4 - abs(dy)
            for dx in range(-w, w + 1):
                _put(img, kx + dx, ky + dy, INK_DARK if abs(dx) == w else PAPER_BRIGHT)
        _line(img, kx - 1, ky + 4, 73, 49, INK_MID)
        _fig(img, 20, 62, 16, C_SMITH, "stand", 1)
        _fig(img, 29, 63, 15, C_GARDENER, "stand", 1)
        _fig(img, 38, 64, 16, C_DIVER, "stand", 1)
        _fig(img, 47, 63, 13, C_GRANDMA, "sit", 1)
        _fig(img, 59, 63, 15, C_MACHINIST, "stand", -1)
        _fig(img, 66, 62, 16, C_EIGHTH, "stand", -1, dark_hood=True)
        _fig(img, 74, 61, 15, C_KITE, "point_up", 1)
        _fig(img, 84, 62, 16, C_SINGER, "stand", -1)
        _fig(img, 52, 74, 15, C_PLAYER, "stand", 1, hood_glow=LAMP_CORE)
        _lamp(img, 60, 74, lit=True)
        for fx, fy in ((16, 74), (27, 76), (39, 75), (69, 75), (81, 72), (92, 74)):
            _flower(img, fx, fy)

    return img


def _load_island_surface():
    """Decode data/island.geo into top non-air height and block-id grids (240x240)."""
    data = ISLAND_GEO.read_bytes()
    vox = np.zeros((240, 240, 128), dtype=np.uint8)
    p = 64
    for z in range(240):
        for x in range(240):
            y = 0
            while y < 128:
                t = data[p]
                n = data[p + 1]
                p += 2
                vox[z, x, y:y + n] = t
                y += n
    top_y = np.zeros((240, 240), dtype=np.int32)
    top_b = np.zeros((240, 240), dtype=np.uint8)
    for z in range(240):
        for x in range(240):
            nz = np.nonzero(vox[z, x])[0]
            if len(nz):
                y = int(nz[-1])
                top_y[z, x] = y
                top_b[z, x] = vox[z, x, y]
    return top_y, top_b


def _dilate4(mask):
    """Expand a 2D boolean mask by one orthogonal pixel."""
    out = mask.copy()
    out[1:, :] |= mask[:-1, :]
    out[:-1, :] |= mask[1:, :]
    out[:, 1:] |= mask[:, :-1]
    out[:, :-1] |= mask[:, 1:]
    return out


def make_island_map():
    """Draw the opening two-page bird's-eye island map from the south onto a
    continuous (2*MAP_W + MAP_SPINE) x MAP_H canvas and split it across the spine.
    Sky signs are omitted here so book.c can draw them live from w_island.c."""
    full_w = MAP_W * 2 + MAP_SPINE
    top_y, top_b = _load_island_surface()
    rng = np.random.default_rng(4242)
    img = np.full((MAP_H, full_w), PAPER_MID, dtype=np.uint8)
    land_mask = np.zeros((MAP_H, full_w), dtype=bool)
    islet_mask = np.zeros((MAP_H, full_w), dtype=bool)

    sky_top = nearest_idx((92, 104, 128))
    sky_mid = nearest_idx((116, 126, 146))
    sky_low = nearest_idx((154, 158, 168))
    sky_horiz = nearest_idx((196, 192, 178))
    sea_deep = nearest_idx((110, 134, 154))
    sea_mid = nearest_idx((134, 156, 172))
    sea_shore = nearest_idx((174, 188, 194))
    land_warm = nearest_idx((194, 188, 148))
    land_grass = nearest_idx((152, 164, 118))
    land_shade = nearest_idx((126, 136, 98))
    wood_dark = nearest_idx((74, 108, 76))
    wood_mid_g = nearest_idx((98, 136, 92))
    cliff_light = nearest_idx((236, 232, 220))
    cliff_mid = nearest_idx((194, 190, 178))
    cliff_dark = nearest_idx((142, 138, 132))
    stone_light = nearest_idx((214, 208, 194))
    stone_mid = nearest_idx((166, 160, 148))

    def proj(x, z, y=30.0):
        # Shift x=120 slightly left of the spine (116..117) so central landmarks stay unbroken.
        return 109.0 + (x - 120.0) * 1.02, 84.0 + (z - 120.0) * 0.40 - (y - 30.0) * 0.40

    def mput(x, y, c):
        xi, yi = int(round(x)), int(round(y))
        if 0 <= xi < full_w and 0 <= yi < MAP_H:
            img[yi, xi] = c

    def mline(x0, y0, x1, y1, c, dotted=0):
        steps = max(1, abs(int(round(x1)) - int(round(x0))), abs(int(round(y1)) - int(round(y0))))
        for i in range(steps + 1):
            if dotted and (i % dotted) != 0:
                continue
            mput(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, c)

    def poly_dotted(pts, c, step=2):
        acc = 0
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            steps = max(1, int(round(math.hypot(x1 - x0, y1 - y0))))
            for i in range(steps):
                if acc % step == 0:
                    mput(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, c)
                acc += 1

    horiz_y = 42
    grain = rng.normal(0.0, 0.022, (MAP_H, full_w)).astype(np.float32)

    # Upper third: twilight parchment wash giving contrast to both dark ink and lit stars.
    for y in range(horiz_y):
        t = y / float(horiz_y - 1)
        for x in range(full_w):
            v = t + grain[y, x] + 0.022 * math.sin(x * 0.05 + y * 0.08)
            if v < 0.42:
                img[y, x] = sky_top
            elif v < 0.72:
                img[y, x] = sky_mid
            elif v < 0.90:
                img[y, x] = sky_low
            else:
                img[y, x] = sky_horiz

    for x in range(full_w):
        img[horiz_y, x] = INK_LIGHT if (x % 4 != 0) else sky_horiz

    # Surrounding sea wash and sparse horizontal ink ripples.
    for y in range(horiz_y + 1, MAP_H):
        t = (y - horiz_y) / float(MAP_H - horiz_y)
        for x in range(full_w):
            v = t + grain[y, x] * 1.1 + 0.025 * math.sin(x * 0.07 + y * 0.20)
            if v < 0.22:
                img[y, x] = sea_shore
            elif v < 0.76:
                img[y, x] = sea_mid
            else:
                img[y, x] = sea_deep

    for y in range(horiz_y + 5, MAP_H - 3, 6):
        for x in range(6, full_w - 7, 15):
            ox = int(rng.integers(-3, 4))
            oy = int(rng.integers(-1, 2))
            w = int(rng.integers(2, 5))
            c = sea_shore if (x + y) % 2 == 0 else INK_LIGHT
            for dx in range(w):
                mput(x + ox + dx, y + oy, c)

    # Project the real island shape and terrain relief from island.geo back-to-front.
    for z in range(20, 222):
        for x in range(18, 222):
            b = int(top_b[z, x])
            y = int(top_y[z, x])
            if b == 1 or b == 0:
                continue
            is_islet = (x < 46 and z < 65) or (x < 50 and z > 178) or (x > 175 and z > 176)
            base_y = min(y, 48 if not is_islet else 36)
            y0 = max(29, min(base_y, int(top_y[min(239, z + 1), x])))
            sx_f, sy_top_f = proj(x, z, base_y)
            _, sy_bot_f = proj(x, z, y0)
            sx = int(round(sx_f))
            sy0 = max(horiz_y + 1, int(round(sy_top_f)))
            sy1 = min(MAP_H - 2, int(round(sy_bot_f)))
            if not (2 <= sx < full_w - 2):
                continue

            dy = (int(top_y[z, max(0, x - 1)]) - int(top_y[z, min(239, x + 1)])) + \
                 (int(top_y[max(0, z - 1), x]) - int(top_y[min(239, z + 1), x]))
            if is_islet:
                col = stone_mid if dy >= 0 else cliff_dark
            elif b in (41, 42):
                col = wood_dark if dy < -1 else wood_mid_g
            elif b == 64:
                col = cliff_light if dy >= 0 else cliff_mid
            elif b in (39, 34, 65, 73):
                col = cliff_mid if dy >= 0 else cliff_dark
            elif b == 35:
                col = land_warm
            elif b == 44:
                col = PAPER_WARM
            else:
                if y >= 42:
                    col = PAPER_WARM if dy > 0 else land_warm
                else:
                    col = land_grass if dy > 1 else (land_shade if dy < -1 else land_warm)

            for sy in range(sy0, sy1 + 1):
                if is_islet:
                    c = cliff_dark if sy > sy0 else col
                    img[sy, sx] = c
                    islet_mask[sy, sx] = True
                else:
                    c = cliff_dark if (sy > sy0 and b in (39, 34, 64, 65)) else (INK_LIGHT if sy > sy0 + 1 else col)
                    img[sy, sx] = c
                    land_mask[sy, sx] = True
                    if sx + 1 < full_w - 2 and not land_mask[sy, sx + 1]:
                        img[sy, sx + 1] = c
                        land_mask[sy, sx + 1] = True

    # Sepia coastline contour and pale foam ripples around the real island silhouette.
    d1 = _dilate4(land_mask) & (~land_mask)
    d2 = _dilate4(land_mask | d1) & (~(land_mask | d1))
    d3 = _dilate4(land_mask | d1 | d2) & (~(land_mask | d1 | d2))
    img[d2 & (~islet_mask)] = sea_shore
    for y in range(horiz_y + 2, MAP_H - 2):
        for x in range(2, full_w - 2):
            if d3[y, x] and not islet_mask[y, x] and ((x + y * 2) % 4 < 2):
                img[y, x] = sea_shore
    for y in range(horiz_y + 1, MAP_H - 1):
        for x in range(1, full_w - 1):
            if d1[y, x]:
                south_edge = (y > 0 and land_mask[y - 1, x])
                img[y, x] = INK_DARK if south_edge else INK_MID
    id1 = _dilate4(islet_mask) & (~islet_mask) & (~land_mask)
    img[id1] = INK_MID

    # Small pitched roof hint on the NW sea bell-shrine islet.
    bx, by = proj(35, 44, 38)
    bx, by = int(round(bx)), int(round(by))
    mline(bx - 3, by - 1, bx + 3, by - 1, INK_MID)
    mline(bx - 2, by - 2, bx + 2, by - 2, stone_light)
    mline(bx - 1, by - 3, bx + 1, by - 3, INK_MID)
    mput(bx, by - 4, INK_DARK)

    # Inner brook winding past the house toward the southwest lagoon.
    brook_world = [(111, 128), (112, 138), (110, 148), (102, 155), (90, 161), (74, 165)]
    brook_pts = [proj(x, z, 32) for x, z in brook_world]
    for (x0, y0), (x1, y1) in zip(brook_pts, brook_pts[1:]):
        mline(x0, y0, x1, y1, sea_shore)
        mline(x0, y0 + 1, x1, y1 + 1, sea_mid)

    # Thin dotted sepia paths linking the island landmarks along the real routes.
    path_routes = [
        [(120, 143), (120, 124)],
        [(120, 102), (119, 80), (118, 56)],
        [(112, 151), (97, 156), (82, 162), (67, 165)],
        [(110, 146), (92, 138), (82, 124), (80, 108)],
        [(88, 92), (104, 78), (118, 66)],
        [(118, 66), (138, 66), (156, 70)],
        [(130, 108), (144, 96), (156, 80)],
        [(130, 148), (148, 144), (160, 134), (168, 122)],
    ]
    for route in path_routes:
        poly_dotted([proj(x, z, 36) for x, z in route], INK_MID, step=2)

    # 1. Ring of standing stones (118, 45) at the back behind the tower.
    rx, ry = proj(118, 45, 38)
    rx, ry = int(round(rx)), int(round(ry))
    for dy in range(-5, 5):
        for dx in range(-10, 11):
            if (dx * dx) / 100.0 + (dy * dy) / 22.0 <= 1.0:
                mput(rx + dx, ry + dy, land_warm if dy > -1 else stone_light)
    for dx in range(-7, 8):
        curve = int(round(-4 + (dx * dx) * 0.04))
        mput(rx + dx, ry + curve, INK_MID)
    for k in range(8):
        ang = k * math.pi * 2.0 / 8.0 + 0.39
        sx = int(round(rx + math.cos(ang) * 8.0))
        sy = int(round(ry + math.sin(ang) * 3.4))
        mput(sx, sy + 1, INK_LIGHT)
        mput(sx, sy, INK_DARK)
        mput(sx, sy - 1, INK_DARK)
        mput(sx, sy - 2, INK_DARK)
        mput(sx - 1, sy - 1, stone_light if k < 4 else cliff_mid)
        mput(sx - 1, sy - 2, cliff_light)

    # 2. Quarry with timber crane (166, 66) on the northeast slope.
    qx, qy = proj(166, 66, 38)
    qx, qy = int(round(qx)), int(round(qy))
    for dy in range(-4, 5):
        for dx in range(-10, 11):
            if abs(dx) == 10 or dy in (-4, 4):
                mput(qx + dx, qy + dy, INK_MID)
            elif dy == -3 or abs(dx) == 9:
                mput(qx + dx, qy + dy, stone_light)
            elif dy == -2 or abs(dx) == 8:
                mput(qx + dx, qy + dy, stone_mid)
            elif dy == -1:
                mput(qx + dx, qy + dy, cliff_dark)
            elif dy == 0:
                mput(qx + dx, qy + dy, INK_LIGHT)
            else:
                mput(qx + dx, qy + dy, PAPER_WARM)
    mline(qx - 8, qy - 2, qx + 8, qy - 2, INK_MID)
    mline(qx - 7, qy, qx + 7, qy, INK_LIGHT)
    mline(qx - 9, qy + 3, qx + 9, qy + 3, INK_DARK)
    cx = qx - 5
    mline(cx, qy + 1, cx, qy - 12, INK_DARK)
    mline(cx + 1, qy + 1, cx + 1, qy - 12, WOOD_MID)
    mline(cx - 3, qy - 12, cx + 12, qy - 12, INK_DARK)
    mline(cx - 2, qy - 11, cx + 11, qy - 11, WOOD_MID)
    mline(cx + 1, qy - 8, cx + 5, qy - 12, INK_DARK)
    mline(cx + 9, qy - 11, cx + 9, qy - 3, INK_MID)
    mput(cx + 8, qy - 2, INK_DARK)
    mput(cx + 9, qy - 2, INK_DARK)
    mput(cx + 10, qy - 2, INK_DARK)

    # 3. The wood with one much larger tree (77, 95) on the northwest lobe.
    wx, wy = proj(77, 95, 38)
    wx, wy = int(round(wx)), int(round(wy))

    def draw_tree(tx, ty, r, big=False):
        tw = 2 if big else 1
        th = 7 if big else 2
        if big:
            mput(tx - 3, ty + th - 1, INK_DARK)
            mput(tx + 3, ty + th - 1, INK_DARK)
        for dy in range(0, th):
            for dx in range(-tw, tw + 1):
                mput(tx + dx, ty + dy, INK_DARK if abs(dx) == tw else WOOD_MID)
        puffs = (
            [(-6, -5, 5), (6, -5, 5), (-3, -9, 5), (3, -9, 5), (0, -11, 5), (0, -6, 6)]
            if big else [(0, -r, r)]
        )
        for px, py, pr in puffs:
            for dy in range(-pr, pr + 1):
                for dx in range(-pr, pr + 1):
                    d2 = dx * dx + dy * dy
                    if d2 <= pr * pr:
                        if d2 >= (pr - 1) * (pr - 1) + 1:
                            mput(tx + px + dx, ty + py + dy, INK_DARK if dy > 0 else INK_MID)
                        else:
                            c = land_grass if (dx + dy) < -1 else (wood_dark if dy > 1 else wood_mid_g)
                            mput(tx + px + dx, ty + py + dy, c)

    back_trees = [
        (78, 62), (90, 63), (100, 66), (66, 66), (82, 68), (94, 70), (104, 72),
        (56, 72), (70, 74), (88, 76), (99, 78), (107, 78),
        (48, 82), (62, 82), (94, 84), (104, 86),
        (46, 94), (56, 94), (96, 94),
    ]
    for tx, tz in back_trees:
        px, py = proj(tx, tz, 36)
        draw_tree(int(round(px)), int(round(py)), r=3, big=False)
    draw_tree(wx, wy, r=6, big=True)
    for tx, tz in ((50, 106), (60, 110), (88, 108), (98, 104), (68, 114)):
        px, py = proj(tx, tz, 35)
        draw_tree(int(round(px)), int(round(py)), r=3, big=False)

    # 4. White chalk cliff headland with dark cave mouth (177, 120) on the east flank.
    fx, fy = proj(177, 120, 41)
    fx, fy = int(round(fx)), int(round(fy))
    # Angular stepped headland crag: flat grassy plateau on top, sheer white chalk face below.
    cliff_rows = [
        (-7, -4, 11, True),
        (-6, -6, 15, True),
        (-5, -8, 17, True),
        (-4, -9, 19, False),
        (-3, -9, 20, False),
        (-2, -9, 20, False),
        (-1, -8, 19, False),
        ( 0, -8, 18, False),
        ( 1, -8, 17, False),
        ( 2, -7, 16, False),
        ( 3, -7, 15, False),
        ( 4, -6, 14, False),
        ( 5, -5, 11, False),
        ( 6, -4,  8, False),
    ]
    for dy, x0, x1, is_top in cliff_rows:
        for dx in range(x0, x1 + 1):
            if dx == x0 or (dy == 6) or (dx == x1 and dy > -3):
                c = INK_DARK if (dx == x0 or dy == 6) else INK_MID
            elif is_top:
                if dy == -7 or dx in (x0, x1):
                    c = INK_MID
                else:
                    c = land_grass if (dx + dy) % 3 != 0 else land_warm
            elif dy == -4:
                c = INK_MID if dx % 5 == 0 else cliff_light
            elif dy < 2:
                # Sheer sunlit white chalk with angular vertical crag ribs.
                c = cliff_mid if dx in (-5, 1, 7, 12, 16) else cliff_light
            else:
                c = cliff_dark if dx in (-4, 2, 8, 12) else cliff_mid
            mput(fx + dx, fy + dy, c)
    # Recessed dark arched cave mouth cut into the west cliff face.
    cx, cy = fx - 2, fy + 2
    for dy in range(-3, 4):
        hw = 2 if dy >= -1 else (1 if dy == -2 else 0)
        for dx in range(-hw, hw + 1):
            mput(cx + dx, cy + dy, INK_DARK)
    for dx in (-3, -2, -1, 0, 1, 2, 3):
        arch_y = cy - 4 if abs(dx) <= 1 else (cy - 3 if abs(dx) == 2 else cy - 2)
        mput(cx + dx, arch_y, cliff_light)

    # 5. Terraced hill and tall white stone tower (120, 112) behind the house.
    tx, ty = proj(120, 112, 42)
    tx, ty = int(round(tx)), int(round(ty))
    for rad_x, rad_y, fill, rim in (
        (15, 6, land_warm, INK_LIGHT),
        (12, 5, stone_light, INK_LIGHT),
        (8, 3, cliff_light, INK_MID),
    ):
        for dy in range(-rad_y, rad_y + 1):
            for dx in range(-rad_x, rad_x + 1):
                v = (dx * dx) / float(rad_x * rad_x) + (dy * dy) / float(rad_y * rad_y)
                if v <= 1.0:
                    mput(tx + dx, ty + 3 + dy, rim if (v > 0.78 and dy > 0) else fill)
    for dy in range(-16, 4):
        hw = 4 if dy <= -13 else 3
        for dx in range(-hw, hw + 1):
            if abs(dx) == hw or dy in (-16, 3):
                c = INK_DARK
            elif dy == -13:
                c = INK_MID
            elif dx < 0:
                c = cliff_light
            elif dx == 0:
                c = stone_light
            else:
                c = cliff_mid
            mput(tx + dx, ty + dy, c)
    for dx in (-3, -1, 1, 3):
        mput(tx + dx, ty - 17, INK_DARK)
    for dy in (0, 1, 2):
        mput(tx, ty + dy, INK_DARK)
        if dy > 0:
            mput(tx - 1, ty + dy, INK_DARK)

    # 6. Small house (120, 150) in front in the middle.
    hx, hy = proj(120, 150, 38)
    hx, hy = int(round(hx)), int(round(hy))
    for dy in range(-2, 4):
        for dx in range(-5, 6):
            c = INK_DARK if (abs(dx) == 5 or dy == 3) else (PAPER_BRIGHT if dx < 2 else PAPER_WARM)
            mput(hx + dx, hy + dy, c)
    for dy in range(-6, -2):
        hw = 6 - (-2 - dy)
        for dx in range(-hw, hw + 1):
            c = INK_DARK if (abs(dx) == hw or dy == -6) else (WOOD_MID if dy < -4 else INK_MID)
            mput(hx + dx, hy + dy, c)
    mput(hx + 3, hy - 6, INK_DARK)
    mput(hx + 3, hy - 5, INK_DARK)
    mput(hx + 4, hy - 6, INK_DARK)
    mput(hx - 7, hy + 2, wood_dark)
    mput(hx - 6, hy + 2, wood_mid_g)
    mput(hx + 6, hy + 2, wood_mid_g)
    mput(hx + 7, hy + 2, wood_dark)
    mput(hx - 1, hy + 1, INK_DARK)
    mput(hx - 1, hy + 2, INK_DARK)
    mput(hx + 2, hy, LAMP_GOLD)
    mput(hx + 2, hy + 1, LAMP_CORE)

    # 7. Lagoon with its jetty and moored rowboat (59, 165) on the left in front.
    lx, ly = proj(59, 165, 31)
    lx, ly = int(round(lx)), int(round(ly))
    for dy in range(-5, 6):
        for dx in range(-8, 14):
            if (dx * dx) / 72.0 + (dy * dy) / 26.0 <= 1.0:
                mput(lx + dx, ly + dy, sea_shore if dy < 1 else sea_mid)
    for dx in range(-5, 11):
        mput(lx + dx, ly - 5 + int(abs(dx - 2) * 0.25), INK_MID)
    mline(lx + 2, ly + 1, lx + 12, ly + 1, INK_DARK)
    mline(lx + 2, ly, lx + 12, ly, WOOD_MID)
    for px in (lx + 4, lx + 7, lx + 10):
        mput(px, ly + 2, INK_DARK)
    mline(lx + 5, ly + 4, lx + 8, ly + 4, INK_DARK)
    mline(lx + 6, ly + 3, lx + 7, ly + 3, WOOD_MID)
    for dy in range(-4, 3):
        for dx in range(-3, 3):
            if dx in (-3, 2) or dy in (-4, 2):
                c = INK_DARK
            elif dy == -3:
                c = stone_light
            else:
                c = PAPER_WARM
            mput(lx + dx, ly + dy, c)
    mput(lx - 1, ly, INK_DARK)
    mput(lx - 1, ly + 1, INK_DARK)
    mput(lx, ly + 1, INK_DARK)

    # Thin dotted guide lines dropping from the five island sky signs toward their places.
    # Coordinates match map_sign_x / map_sign_y in book.c.
    guides = [
        (69, 26, wx, wy - 15),
        (44, 34, lx, ly - 6),
        (180, 36, fx + 3, fy - 8),
        (151, 25, qx, qy - 13),
        (104, 27, rx, ry - 7),
    ]
    for x0, y0, x1, y1 in guides:
        steps = max(1, abs(int(round(x1)) - int(round(x0))), abs(int(round(y1)) - int(round(y0))))
        for i in range(0, steps + 1, 4):
            gx = int(round(x0 + (x1 - x0) * i / steps))
            gy = int(round(y0 + (y1 - y0) * i / steps))
            mput(gx, gy, INK_LIGHT if gy < 34 else INK_MID)

    # Split cleanly across the 2 px center spine; deckle only the three outer edges of each half.
    left = img[:, 0:MAP_W].copy()
    right = img[:, MAP_W + MAP_SPINE:full_w].copy()

    def deckle_half(plate, is_right, seed):
        r = np.random.default_rng(seed)
        h, w = plate.shape
        for y in range(h):
            wob_out = int(round(1.4 + 0.9 * math.sin(y * 0.21 + seed)))
            for x in range(w):
                wob_top = int(round(1.4 + 0.9 * math.sin(x * 0.19 + seed)))
                wob_bot = int(round(1.4 + 0.9 * math.cos(x * 0.17 + seed)))
                out_dist = (w - 1 - x) if is_right else x
                if out_dist < wob_out or y < wob_top or (h - 1 - y) < wob_bot:
                    plate[y, x] = 0
                elif out_dist == wob_out or y == wob_top or (h - 1 - y) == wob_bot:
                    if (x + y + int(r.integers(0, 2))) % 3 != 0:
                        plate[y, x] = INK_LIGHT
        return plate

    return deckle_half(left, False, 911), deckle_half(right, True, 917)


def read_existing_plates(limit):
    """Read the first `limit` indexed plates from an existing data/book.dat."""
    raw = BOOK_DAT.read_bytes()
    magic, count = struct.unpack_from("<II", raw, 0)
    if magic != BOOK_MAGIC or count < limit:
        raise RuntimeError(f"cannot reuse plates from {BOOK_DAT} (count={count})")
    out = []
    for i in range(limit):
        wh, off, _ = struct.unpack_from("<III", raw, 8 + i * 12)
        w, h = wh & 0xFFFF, wh >> 16
        arr = np.frombuffer(raw, dtype=np.uint8, count=w * h, offset=off).reshape(h, w).copy()
        out.append(arr)
    return out


def palette_to_rgb(indexed):
    """Convert an indexed (H, W) uint8 array to an RGB PIL Image (0 = warm paper preview)."""
    h, w = indexed.shape
    rgb = np.empty((h, w, 3), dtype=np.uint8)
    for y in range(h):
        for x in range(w):
            k = int(indexed[y, x])
            rgb[y, x] = (232, 214, 180) if k == 0 else PAL_RGB[k].astype(np.uint8)
    return Image.fromarray(rgb)


def write_book_dat(plates):
    """Write data/book.dat (BOK2) and book_data.h, verifying size < 200 KB."""
    count = len(plates)
    head_bytes = 8 + count * 12
    off = head_bytes
    header = [struct.pack("<II", BOOK_MAGIC, count)]
    blobs = []
    for p in plates:
        h, w = p.shape
        header.append(struct.pack("<III", w | (h << 16), off, 0))
        raw = p.astype(np.uint8).tobytes()
        blobs.append(raw)
        off += len(raw)

    data = b"".join(header) + b"".join(blobs)
    if len(data) >= 200 * 1024:
        raise RuntimeError(f"book.dat too large: {len(data)} bytes (limit 204800)")
    BOOK_DAT.write_bytes(data)

    h_text = (
        "#ifndef BOOK_DATA_H\n"
        "#define BOOK_DATA_H\n"
        f"#define BOOK_MAGIC 0x{BOOK_MAGIC:08X}u\n"
        f"#define BOOK_PAGES {count}\n"
        f"#define BOOK_SCENE_PAGES 15\n"
        f"#define BOOK_PAGE_END1 15\n"
        f"#define BOOK_PAGE_END2 16\n"
        f"#define BOOK_PAGE_MAP_L 17\n"
        f"#define BOOK_PAGE_MAP_R 18\n"
        f"#define BOOK_PLATE_W {PLATE_W}\n"
        f"#define BOOK_PLATE_H {PLATE_H}\n"
        f"#define BOOK_MAP_W {MAP_W}\n"
        f"#define BOOK_MAP_H {MAP_H}\n"
        "#define HINT_BOOK 7\n"
        "/* Fade (0..8) for an active HUD hint, and permanent dismissal (hud.c). */\n"
        "int hud_hint_fade(int which);\n"
        "void hud_hint_done(int which);\n"
        "/* Loose-sheet preview shown briefly when a scene is first unlocked (book.c). */\n"
        "struct Frame;\n"
        "void book_sheet_tick(void);\n"
        "void book_sheet_draw(struct Frame* f);\n"
        "#endif\n"
    )
    BOOK_DATA_H.write_text(h_text)
    print(f"wrote {BOOK_DAT} ({len(data)} bytes, {count} plates)")


def make_sheet(images, labels, out_path, cols=5, scale=1):
    """Save a labelled grid contact sheet at the given integer pixel scale."""
    w = max(im.width for im in images) * scale
    h = max(im.height for im in images) * scale
    pad = 10
    lbl_h = 14
    rows = (len(images) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * (w + pad) + pad, rows * (h + pad + lbl_h) + pad), (42, 38, 34))
    draw = ImageDraw.Draw(sheet)
    for idx, (im, label) in enumerate(zip(images, labels)):
        r, c = divmod(idx, cols)
        x = pad + c * (w + pad)
        y = pad + r * (h + pad + lbl_h)
        sw, sh = im.width * scale, im.height * scale
        scaled = im if scale == 1 else im.resize((sw, sh), Image.Resampling.NEAREST)
        sheet.paste(scaled, (x + (w - sw) // 2, y + (h - sh) // 2))
        draw.text((x + 2, y + h + 2), label, fill=(235, 224, 200))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out_path)
    print(f"wrote {out_path}")


def main():
    ap = argparse.ArgumentParser(description="Build GEODE 2 picture book plates.")
    ap.add_argument("--sheet", type=Path, default=None, help="Output 1:1 native pixel contact sheet")
    ap.add_argument("--sheet2x", type=Path, default=None, help="Output 2x zoomed contact sheet")
    ap.add_argument("--raw", type=Path, default=None, help="Output raw captured scene sheet")
    ap.add_argument("--map-only", action="store_true", help="Reuse plates 0..16 from book.dat and rebuild only the island map")
    args = ap.parse_args()

    plates = []
    preview_1x = []
    raw_crops = []
    labels = []

    if args.map_only:
        plates = read_existing_plates(len(PAGES))
        for idx, (p, spec) in enumerate(zip(plates, PAGES)):
            preview_1x.append(palette_to_rgb(p))
            labels.append(f"{idx:02d} {spec['id']}")
    else:
        if not PLAY_BIN.exists():
            raise SystemExit(f"missing {PLAY_BIN}; run `make host` first")
        with tempfile.TemporaryDirectory(prefix="geode2_book_") as tmp:
            work_dir = Path(tmp)
            for idx, spec in enumerate(PAGES):
                bg, fg = capture_page(spec, work_dir)
                x0, y0, cw, ch = spec["crop"]
                raw_crops.append(fg.crop((x0, y0, x0 + cw, y0 + ch)).resize((PLATE_W, PLATE_H), Image.Resampling.BILINEAR))
                plate = stage_watercolor(bg, fg, spec, idx)
                plate = ink_scene(plate, spec)
                plate = apply_deckle(plate, idx)
                plates.append(plate)
                preview_1x.append(palette_to_rgb(plate))
                labels.append(f"{idx:02d} {spec['id']}")

    map_l, map_r = make_island_map()
    plates.extend([map_l, map_r])
    preview_1x.extend([palette_to_rgb(map_l), palette_to_rgb(map_r)])
    labels.extend(["17 p17_map_l", "18 p18_map_r"])

    write_book_dat(plates)
    if args.sheet:
        make_sheet(preview_1x, labels, args.sheet, cols=5, scale=1)
    if args.sheet2x:
        make_sheet(preview_1x, labels, args.sheet2x, cols=5, scale=2)
    if args.raw and raw_crops:
        make_sheet(raw_crops, labels[:len(raw_crops)], args.raw, cols=5, scale=2)


if __name__ == "__main__":
    main()
