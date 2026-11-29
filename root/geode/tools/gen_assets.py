#!/usr/bin/env python3
"""Generate GEODE's art and lookup tables.

Outputs (paths relative to root/geode/):
  assets.s             palette, textures, sine table for the Dioptase build
  assets_gen.h         TEX_* texture indices and table sizes
  host/assets_host.c   the same tables as C arrays for the host test harness

Usage: python3 tools/gen_assets.py [--preview DIR]
Needs numpy. The generated files are checked in, so an ordinary build does not
need Python.
"""
import argparse
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import textures  # noqa: E402
from pngio import write_png  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

PALETTE_SIZE = 256
# Sine table resolution: ANGLE_COUNT steps per turn, values in 2.14 fixed point.
ANGLE_COUNT = 4096
SIN_ONE = 1 << 14


def to_rgb444(tex):
    """Quantize float RGB to the display's 4 bits per channel (docs/mem_map.md)."""
    return np.clip(np.rint(tex * 15), 0, 15).astype(np.int32)


def pack_bgr(rgb444):
    """(…, 3) channel array -> packed 0x0BGR words, the framebuffer pixel format."""
    return rgb444[..., 0] | (rgb444[..., 1] << 4) | (rgb444[..., 2] << 8)


def build_palette(tex_list):
    """Collect every RGB444 color the textures use into one palette.

    Index 0 is black and index 1 white so UI code can rely on them. If the art
    ever needs more than 256 colors, the rarest colors are merged into their
    nearest neighbors.
    """
    counts = {}
    for tex in tex_list:
        packed = pack_bgr(to_rgb444(tex)).ravel()
        for value in packed:
            counts[int(value)] = counts.get(int(value), 0) + 1
    fixed = [0x000, 0xFFF]
    colors = fixed + [c for c in sorted(counts, key=lambda c: -counts[c]) if c not in fixed]
    remap = {}
    if len(colors) > PALETTE_SIZE:
        kept = colors[:PALETTE_SIZE]
        kept_rgb = np.array([[c & 15, (c >> 4) & 15, (c >> 8) & 15] for c in kept])
        for c in colors[PALETTE_SIZE:]:
            rgb = np.array([c & 15, (c >> 4) & 15, (c >> 8) & 15])
            remap[c] = kept[int(np.argmin(((kept_rgb - rgb) ** 2).sum(axis=1)))]
        colors = kept
    index = {c: i for i, c in enumerate(colors)}
    for c, target in remap.items():
        index[c] = index[target]
    palette = colors + [0] * (PALETTE_SIZE - len(colors))
    return palette, index, len(colors)


def index_texture(tex, index):
    """Float RGB texture -> palette indices, stored column-major: out[u][v].

    Column-major order keeps one texture column (fixed u, v running down the
    block face) in 16 consecutive bytes, which is what a wall slice reads.
    """
    packed = pack_bgr(to_rgb444(tex))
    rows = np.vectorize(index.get)(packed)   # rows[v][u]
    return rows.T.copy()                     # [u][v]


def average_color(tex):
    """The texture's mean color as a packed 0x0BGR word (used for distant blocks)."""
    mean = tex.reshape(-1, 3).mean(axis=0)
    return int(pack_bgr(to_rgb444(mean)))


def sine_table():
    """sin for ANGLE_COUNT + ANGLE_COUNT/4 angles, so cos(a) = sin(a + quarter turn)."""
    count = ANGLE_COUNT + ANGLE_COUNT // 4
    return [int(round(math.sin(2 * math.pi * i / ANGLE_COUNT) * SIN_ONE)) for i in range(count)]


def emit_words(lines, label, values, directive, per_line):
    lines.append("  .global %s" % label)
    lines.append("%s:" % label)
    for i in range(0, len(values), per_line):
        for value in values[i:i + per_line]:
            lines.append("  %s %d" % (directive, value))


def write_asm(path, palette, tex_indices, avg_colors, sines):
    """assets.s: one .fill/.fild/.filb per value (the assembler has no list form)."""
    lines = [
        "# GEODE generated assets. Do not edit: run `make assets`",
        "# (tools/gen_assets.py). Layouts are documented in geode.h.",
        "  .data",
        "  .align 4",
    ]
    emit_words(lines, "g_palette", palette, ".fild", 16)
    lines.append("  .align 4")
    emit_words(lines, "g_tex_avg", avg_colors, ".fild", 16)
    lines.append("  .align 4")
    emit_words(lines, "g_sin", sines, ".fild", 16)
    # Page-align the textures so a 256-byte texture never straddles a page.
    lines.append("  .align 4096")
    flat = [int(v) for tex in tex_indices for v in tex.ravel()]
    emit_words(lines, "g_textures", flat, ".filb", 16)
    lines.append("  .align 4")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def write_host_c(path, palette, tex_indices, avg_colors, sines):
    def array(ctype, name, values, per_line=16):
        out = ["%s %s[%d] = {" % (ctype, name, len(values))]
        for i in range(0, len(values), per_line):
            out.append("  " + ", ".join(str(int(v)) for v in values[i:i + per_line]) + ",")
        out.append("};")
        return "\n".join(out)

    flat = [int(v) for tex in tex_indices for v in tex.ravel()]
    parts = [
        "/* GEODE generated assets for the host harness. Do not edit: run",
        " * `make assets` (tools/gen_assets.py). */",
        array("unsigned short", "g_palette", palette),
        array("unsigned short", "g_tex_avg", avg_colors),
        array("short", "g_sin", sines),
        array("unsigned char", "g_textures", flat),
    ]
    with open(path, "w") as f:
        f.write("\n\n".join(parts) + "\n")


def write_header(path, names, used_colors):
    lines = [
        "#ifndef GEODE_ASSETS_GEN_H",
        "#define GEODE_ASSETS_GEN_H",
        "",
        "/* Generated by tools/gen_assets.py; do not edit. */",
        "",
        "#define TEX_COUNT %d" % len(names),
        "/* TEX_COUNT * 256, spelled out because bcc wants literal array bounds. */",
        "#define TEX_TOTAL_BYTES %d" % (len(names) * 256),
        "#define PALETTE_USED %d" % used_colors,
        "",
    ]
    for i, name in enumerate(names):
        lines.append("#define TEX_%s %d" % (name.upper(), i))
    lines += ["", "#endif", ""]
    with open(path, "w") as f:
        f.write("\n".join(lines))


def write_preview(directory, names, tex_list, palette, tex_indices):
    """Contact sheet of every texture as the game shows it (after quantization)."""
    os.makedirs(directory, exist_ok=True)
    pal_rgb = np.array([[(c & 15) * 17, ((c >> 4) & 15) * 17, ((c >> 8) & 15) * 17] for c in palette],
                       dtype=np.uint8)
    scale = 4
    per_row = 12
    rows = (len(names) + per_row - 1) // per_row
    cell = textures.SIZE * scale + 4
    sheet = np.full((rows * cell + 4, per_row * cell + 4, 3), 40, dtype=np.uint8)
    for i, tex in enumerate(tex_indices):
        img = pal_rgb[tex.T]                      # back to [v][u]
        img = np.repeat(np.repeat(img, scale, axis=0), scale, axis=1)
        y = 4 + (i // per_row) * cell
        x = 4 + (i % per_row) * cell
        sheet[y:y + img.shape[0], x:x + img.shape[1]] = img
    write_png(os.path.join(directory, "textures.png"), sheet)
    swatch = np.repeat(np.repeat(pal_rgb.reshape(16, 16, 3), 12, axis=0), 12, axis=1)
    write_png(os.path.join(directory, "palette.png"), swatch)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--preview", metavar="DIR", help="also write PNG contact sheets to DIR")
    args = parser.parse_args()

    names, tex_list = textures.build()
    palette, index, used = build_palette(tex_list)
    tex_indices = [index_texture(tex, index) for tex in tex_list]
    avg_colors = [average_color(tex) for tex in tex_list]
    sines = sine_table()

    write_asm(os.path.join(ROOT, "assets.s"), palette, tex_indices, avg_colors, sines)
    write_host_c(os.path.join(ROOT, "host", "assets_host.c"), palette, tex_indices, avg_colors, sines)
    write_header(os.path.join(ROOT, "assets_gen.h"), names, used)
    if args.preview:
        write_preview(args.preview, names, tex_list, palette, tex_indices)
    print("%d textures, %d palette colors" % (len(names), used))


if __name__ == "__main__":
    main()
