#!/usr/bin/env python3
"""Generate GEODE's interface fonts and icons: ui_data.c and ui_data.h.

The art lives here as text so it can be read and edited. Run from the geode
directory (`make assets` does):

    python3 tools/gen_ui.py                 write ui_data.c and ui_data.h
    python3 tools/gen_ui.py --preview x.png  also draw a specimen sheet

Two fonts:
  main   proportional, capitals 7 pixels tall, rows 7 and 8 for descenders
  small  3 x 5 capitals and digits, for labels

Glyph codes 1..5 are the symbols GLYPH_* below; everything else is ASCII.
"""
import sys

MAIN_ROWS = 9
SMALL_ROWS = 5

GLYPH_UP, GLYPH_DOWN, GLYPH_LEFT, GLYPH_RIGHT, GLYPH_DOT = 1, 2, 3, 4, 5


def rows(text, height):
    """Split "row/row/..." into `height` rows of equal width, padding below."""
    parts = text.split("/")
    width = len(parts[0])
    assert all(len(p) == width for p in parts), text
    assert len(parts) <= height, text
    return parts + ["." * width] * (height - len(parts))


MAIN = {
    "A": ".###./#...#/#...#/#####/#...#/#...#/#...#",
    "B": "####./#...#/#...#/####./#...#/#...#/####.",
    "C": ".###./#...#/#..../#..../#..../#...#/.###.",
    "D": "####./#...#/#...#/#...#/#...#/#...#/####.",
    "E": "#####/#..../#..../####./#..../#..../#####",
    "F": "#####/#..../#..../####./#..../#..../#....",
    "G": ".###./#...#/#..../#.###/#...#/#...#/.###.",
    "H": "#...#/#...#/#...#/#####/#...#/#...#/#...#",
    "I": "###/.#./.#./.#./.#./.#./###",
    "J": "..###/...#./...#./...#./...#./#..#./.##..",
    "K": "#...#/#..#./#.#../##.../#.#../#..#./#...#",
    "L": "#.../#.../#.../#.../#.../#.../####",
    "M": "#...#/##.##/#.#.#/#.#.#/#...#/#...#/#...#",
    "N": "#...#/##..#/##..#/#.#.#/#..##/#..##/#...#",
    "O": ".###./#...#/#...#/#...#/#...#/#...#/.###.",
    "P": "####./#...#/#...#/####./#..../#..../#....",
    "Q": ".###./#...#/#...#/#...#/#.#.#/#..#./.##.#",
    "R": "####./#...#/#...#/####./#.#../#..#./#...#",
    "S": ".####/#..../#..../.###./....#/....#/####.",
    "T": "#####/..#../..#../..#../..#../..#../..#..",
    "U": "#...#/#...#/#...#/#...#/#...#/#...#/.###.",
    "V": "#...#/#...#/#...#/#...#/.#.#./.#.#./..#..",
    "W": "#...#/#...#/#...#/#.#.#/#.#.#/##.##/#...#",
    "X": "#...#/#...#/.#.#./..#../.#.#./#...#/#...#",
    "Y": "#...#/#...#/.#.#./..#../..#../..#../..#..",
    "Z": "#####/....#/...#./..#../.#.../#..../#####",
    "a": "..../..../.##./...#/.###/#..#/.###",
    "b": "#.../#.../###./#..#/#..#/#..#/###.",
    "c": "..../..../.##./#..#/#.../#..#/.##.",
    "d": "...#/...#/.###/#..#/#..#/#..#/.###",
    "e": "..../..../.##./#..#/####/#.../.###",
    "f": ".##/#../###/#../#../#../#..",
    "g": "..../..../.###/#..#/#..#/#..#/.###/...#/.##.",
    "h": "#.../#.../###./#..#/#..#/#..#/#..#",
    "i": "#/./#/#/#/#/#",
    "j": ".#/../.#/.#/.#/.#/.#/.#/#.",
    "k": "#.../#.../#..#/#.#./##../#.#./#..#",
    "l": "#./#./#./#./#./#./.#",
    "m": "...../...../##.#./#.#.#/#.#.#/#.#.#/#.#.#",
    "n": "..../..../###./#..#/#..#/#..#/#..#",
    "o": "..../..../.##./#..#/#..#/#..#/.##.",
    "p": "..../..../###./#..#/#..#/#..#/###./#.../#...",
    "q": "..../..../.###/#..#/#..#/#..#/.###/...#/...#",
    "r": ".../.../#.#/##./#../#../#..",
    "s": "..../..../.###/#.../.##./...#/###.",
    "t": ".#./.#./###/.#./.#./.#./..#",
    "u": "..../..../#..#/#..#/#..#/#..#/.###",
    "v": "...../...../#...#/#...#/.#.#./.#.#./..#..",
    "w": "...../...../#...#/#.#.#/#.#.#/#.#.#/.#.#.",
    "x": ".../.../#.#/#.#/.#./#.#/#.#",
    "y": "..../..../#..#/#..#/#..#/#..#/.###/...#/.##.",
    "z": "..../..../####/...#/.##./#.../####",
    "0": ".##./#..#/#..#/#..#/#..#/#..#/.##.",
    "1": "..#./.##./..#./..#./..#./..#./.###",
    "2": ".##./#..#/...#/..#./.#../#.../####",
    "3": "###./...#/...#/.##./...#/...#/###.",
    "4": "#..#/#..#/#..#/####/...#/...#/...#",
    "5": "####/#.../###./...#/...#/#..#/.##.",
    "6": ".##./#.../#.../###./#..#/#..#/.##.",
    "7": "####/...#/...#/..#./..#./.#../.#..",
    "8": ".##./#..#/#..#/.##./#..#/#..#/.##.",
    "9": ".##./#..#/#..#/.###/...#/...#/.##.",
    " ": ".../.../.../.../.../.../...",
    ".": "/".join(["."] * 6 + ["#"]),
    ",": "../../../../../../.#/#.",
    ":": "././#/././#/.",
    ";": "../../.#/../../.#/.#/#.",
    "!": "#/#/#/#/#/./#",
    "?": ".##./#..#/...#/..#./.#../..../.#..",
    "-": ".../.../.../###/.../.../...",
    "+": ".../.../.#./###/.#./.../...",
    "/": "..#/..#/.#./.#./.#./#../#..",
    "(": ".#/#./#./#./#./#./.#",
    ")": "#./.#/.#/.#/.#/.#/#.",
    "[": "##/#./#./#./#./#./##",
    "]": "##/.#/.#/.#/.#/.#/##",
    "<": ".../..#/.#./#../.#./..#/...",
    ">": ".../#../.#./..#/.#./#../...",
    "'": "#/#/./././././.",
    '"': "#.#/#.#/.../.../.../.../...",
    "%": "##..#/##.#./..#../..#../.#.../.#.##/#..##",
    "=": ".../.../###/.../###/.../...",
    "*": ".../#.#/.#./#.#/.../.../...",
    "_": "..../..../..../..../..../..../..../####",
    "#": ".#.#./.#.#./#####/.#.#./#####/.#.#./.#.#.",
    chr(GLYPH_UP): "..#../.###./#.#.#/..#../..#../..#../..#..",
    chr(GLYPH_DOWN): "..#../..#../..#../..#../#.#.#/.###./..#..",
    chr(GLYPH_LEFT): "...../..#../.#.../#####/.#.../..#../.....",
    chr(GLYPH_RIGHT): "...../..#../...#./#####/...#./..#../.....",
    chr(GLYPH_DOT): "../../../##/##/../..",
}

SMALL = {
    "0": "###/#.#/#.#/#.#/###",
    "1": ".#./##./.#./.#./###",
    "2": "###/..#/###/#../###",
    "3": "###/..#/###/..#/###",
    "4": "#.#/#.#/###/..#/..#",
    "5": "###/#../###/..#/###",
    "6": "###/#../###/#.#/###",
    "7": "###/..#/..#/..#/..#",
    "8": "###/#.#/###/#.#/###",
    "9": "###/#.#/###/..#/###",
    "A": ".#./#.#/###/#.#/#.#",
    "B": "##./#.#/##./#.#/##.",
    "C": ".##/#../#../#../.##",
    "D": "##./#.#/#.#/#.#/##.",
    "E": "###/#../##./#../###",
    "F": "###/#../##./#../#..",
    "G": ".##/#../#.#/#.#/.##",
    "H": "#.#/#.#/###/#.#/#.#",
    "I": "###/.#./.#./.#./###",
    "J": "..#/..#/..#/#.#/.#.",
    "K": "#.#/#.#/##./#.#/#.#",
    "L": "#../#../#../#../###",
    "M": "#.#/###/###/#.#/#.#",
    "N": "##./#.#/#.#/#.#/#.#",
    "O": ".#./#.#/#.#/#.#/.#.",
    "P": "##./#.#/##./#../#..",
    "Q": ".#./#.#/#.#/###/.##",
    "R": "##./#.#/##./#.#/#.#",
    "S": ".##/#../.#./..#/##.",
    "T": "###/.#./.#./.#./.#.",
    "U": "#.#/#.#/#.#/#.#/###",
    "V": "#.#/#.#/#.#/#.#/.#.",
    "W": "#.#/#.#/###/###/#.#",
    "X": "#.#/#.#/.#./#.#/#.#",
    "Y": "#.#/#.#/.#./.#./.#.",
    "Z": "###/..#/.#./#../###",
    " ": "../../../../..",
    ":": "./#/./#/.",
    ".": "././././#",
    "-": ".../.../###/.../...",
    "/": "..#/..#/.#./#../#..",
    "+": ".../.#./###/.#./...",
    chr(GLYPH_UP): ".#./###/.#./.#./.#.",
    chr(GLYPH_DOWN): ".#./.#./.#./###/.#.",
    chr(GLYPH_LEFT): ".../.#./###/.#./...",
    chr(GLYPH_RIGHT): ".../.#./###/.#./...",
}
# The small left and right arrows are told apart by a notch.
SMALL[chr(GLYPH_LEFT)] = "..#/.##/###/.##/..#"
SMALL[chr(GLYPH_RIGHT)] = "#../##./###/##./#.."

# Colors the icons use, as 0x0BGR framebuffer pixels. Index 0 is transparent.
PALETTE = [
    (".", None),
    ("k", 0x0000),      # black
    ("w", 0x0FFF),      # white
    ("g", 0x0999),      # grey
    ("d", 0x0555),      # dark grey
    ("t", 0x0AC2),      # dioptase teal
    ("T", 0x0DF9),      # its highlight
    ("e", 0x0571),      # its shade
    ("y", 0x02DF),      # gold
    ("o", 0x017E),      # orange
    ("b", 0x0FED),      # moonlight
    ("n", 0x0C96),      # the moon's shade
    ("r", 0x044F),      # red
]

ICONS = {}
ICONS["GEM"] = "...k.../..kTk../.kTTtk./kTTttek/.kttek./..kek../...k..."
ICONS["GEM_EMPTY"] = "...d.../..d.d../.d...d./d.....d/.d...d./..d.d../...d..."
ICONS["WAYPOINT"] = ("....k..../...kTk.../..kTTtk../.kTTttek./kTTttteek/"
                     ".kttteek./..kteek../...kek.../....k....")
ICONS["ARROW_LEFT"] = "....k./...kTk/..kTtk/.kTttk/kTtttk/.kettk/..ketk/...kek/....k."
ICONS["SUN"] = ("....y..../.y.....y./...yyy.../..yyyyy../y.yyyyy.y/"
                "..yyyyy../...yyy.../.y.....y./....y....")
ICONS["MOON"] = ("...bbb.../..bbn..../.bbn...../.bbn...../.bbn...../"
                 ".bbbn..../..bbbnn../...bbb.../.........")
ICONS["CURSOR"] = "y.../yy../yyy./yyyy/yyy./yy../y..."


def flip_h(art):
    return "/".join(r[::-1] for r in art.split("/"))


def transpose(art):
    r = art.split("/")
    return "/".join("".join(r[y][x] for y in range(len(r))) for x in range(len(r[0])))


ICONS["ARROW_RIGHT"] = flip_h(ICONS["ARROW_LEFT"])
ICONS["ARROW_UP"] = transpose(ICONS["ARROW_LEFT"])
ICONS["ARROW_DOWN"] = transpose(ICONS["ARROW_RIGHT"])
ICON_ORDER = ["GEM", "GEM_EMPTY", "WAYPOINT", "ARROW_LEFT", "ARROW_RIGHT", "ARROW_UP", "ARROW_DOWN",
              "SUN", "MOON", "CURSOR"]


def font_tables(glyphs, height):
    """Per-code widths and row bitmaps (bit 7 is the leftmost pixel)."""
    widths = [0] * 128
    bits = [0] * (128 * height)
    for ch, art in glyphs.items():
        r = rows(art, height)
        assert len(r[0]) <= 8, ch
        widths[ord(ch)] = len(r[0])
        for y, line in enumerate(r):
            value = 0
            for x, c in enumerate(line):
                assert c in "#.", (ch, line)
                if c == "#":
                    value |= 0x80 >> x
            bits[ord(ch) * height + y] = value
    return widths, bits


def c_array(ctype, name, values, per_line=16, fmt="%d"):
    out = ["%s %s[%d] = {" % (ctype, name, len(values))]
    for i in range(0, len(values), per_line):
        out.append("  " + ", ".join(fmt % v for v in values[i:i + per_line]) + ",")
    out.append("};")
    return "\n".join(out)


def build():
    main_w, main_bits = font_tables(MAIN, MAIN_ROWS)
    small = dict(SMALL)
    for c in "abcdefghijklmnopqrstuvwxyz":
        small[c] = SMALL[c.upper()]
    small_w, small_bits = font_tables(small, SMALL_ROWS)
    index = {name: i for i, (name, _) in enumerate(PALETTE)}
    icon_w, icon_h, icon_at, icon_data = [], [], [], []
    for name in ICON_ORDER:
        r = ICONS[name].split("/")
        assert all(len(x) == len(r[0]) for x in r), name
        icon_w.append(len(r[0]))
        icon_h.append(len(r))
        icon_at.append(len(icon_data))
        for line in r:
            icon_data.extend(index[c] for c in line)
    return main_w, main_bits, small_w, small_bits, icon_w, icon_h, icon_at, icon_data


def write_sources():
    main_w, main_bits, small_w, small_bits, icon_w, icon_h, icon_at, icon_data = build()
    palette = [0 if color is None else color for _, color in PALETTE]
    with open("ui_data.h", "w") as f:
        f.write("/* Generated by tools/gen_ui.py: do not edit. Fonts and icons for ui.c. */\n")
        f.write("#ifndef GEODE_UI_DATA_H\n#define GEODE_UI_DATA_H\n\n")
        f.write("/* Rows of a glyph in each font. */\n")
        f.write("#define UI_MAIN_ROWS %d\n#define UI_SMALL_ROWS %d\n\n" % (MAIN_ROWS, SMALL_ROWS))
        f.write("/* Glyph codes below 32, for symbols. */\n")
        for name, code in (("UP", GLYPH_UP), ("DOWN", GLYPH_DOWN), ("LEFT", GLYPH_LEFT),
                           ("RIGHT", GLYPH_RIGHT), ("DOT", GLYPH_DOT)):
            f.write("#define UI_GLYPH_%s %d\n" % (name, code))
        f.write("\n/* Icons. */\n")
        for i, name in enumerate(ICON_ORDER):
            f.write("#define ICON_%s %d\n" % (name, i))
        f.write("#define ICON_COUNT %d\n\n" % len(ICON_ORDER))
        f.write("/* Width in pixels of each glyph code 0..127 (0: no such glyph), and its\n")
        f.write(" * rows, top first, bit 7 the leftmost pixel. */\n")
        f.write("extern unsigned char g_ui_main_width[128];\n")
        f.write("extern unsigned char g_ui_main_rows[%d];\n" % len(main_bits))
        f.write("extern unsigned char g_ui_small_width[128];\n")
        f.write("extern unsigned char g_ui_small_rows[%d];\n" % len(small_bits))
        f.write("/* Each icon's size, and where its pixels start in g_ui_icon_pixels: one\n")
        f.write(" * byte a pixel, row by row, an index into g_ui_palette (0: transparent). */\n")
        f.write("extern unsigned char g_ui_icon_width[ICON_COUNT];\n")
        f.write("extern unsigned char g_ui_icon_height[ICON_COUNT];\n")
        f.write("extern unsigned short g_ui_icon_start[ICON_COUNT];\n")
        f.write("extern unsigned char g_ui_icon_pixels[%d];\n" % len(icon_data))
        f.write("extern unsigned short g_ui_palette[%d];\n" % len(palette))
        f.write("\n#endif\n")
    with open("ui_data.c", "w") as f:
        f.write("/* Generated by tools/gen_ui.py: do not edit. Fonts and icons for ui.c. */\n")
        f.write('#include "ui_data.h"\n\n')
        f.write(c_array("unsigned char", "g_ui_main_width", main_w) + "\n\n")
        f.write(c_array("unsigned char", "g_ui_main_rows", main_bits, 18, "0x%02X") + "\n\n")
        f.write(c_array("unsigned char", "g_ui_small_width", small_w) + "\n\n")
        f.write(c_array("unsigned char", "g_ui_small_rows", small_bits, 20, "0x%02X") + "\n\n")
        f.write(c_array("unsigned char", "g_ui_icon_width", icon_w) + "\n\n")
        f.write(c_array("unsigned char", "g_ui_icon_height", icon_h) + "\n\n")
        f.write(c_array("unsigned short", "g_ui_icon_start", icon_at) + "\n\n")
        f.write(c_array("unsigned char", "g_ui_icon_pixels", icon_data, 24) + "\n\n")
        f.write(c_array("unsigned short", "g_ui_palette", palette, 8, "0x%04X") + "\n")


def preview(path):
    """Draw a specimen sheet: both fonts and every icon, six times life size."""
    import numpy as np
    from pngio import write_png
    main_w, main_bits, small_w, small_bits, icon_w, icon_h, icon_at, icon_data = build()
    img = np.full((150, 330, 3), (36, 44, 56), dtype=np.uint8)

    def text(x, y, s, widths, bits, height, color=(240, 240, 240), scale=1):
        for ch in s:
            code = ord(ch)
            w = widths[code]
            for pass_color, dx, dy in (((0, 0, 0), scale, scale), (color, 0, 0)):
                for r in range(height):
                    for c in range(w):
                        if bits[code * height + r] & (0x80 >> c):
                            y0 = y + r * scale + dy
                            x0 = x + c * scale + dx
                            img[y0:y0 + scale, x0:x0 + scale] = pass_color
            x += (w + 1) * scale
        return x

    lines = ["ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz", "0123456789 .,:;!?-+/()[]<>'\"%=*_#",
             "The quick brown fox jumps over the lazy dog.", "Explore this island   Raise a new island",
             "Paused   Save game   Quit to title   07:32", "\x01\x02\x03\x04 \x05 right click a switch to flip it"]
    for i, s in enumerate(lines):
        text(4, 4 + i * 11, s, main_w, main_bits, MAIN_ROWS)
    text(4, 84, "GEODE Paused", main_w, main_bits, MAIN_ROWS, (120, 230, 190), 2)
    text(4, 108, "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789 :.-/+ \x01\x02\x03\x04", small_w, small_bits, SMALL_ROWS)
    text(4, 116, "FPS 31  X 115 Y 38 Z 115  ENTER ESC FLY", small_w, small_bits, SMALL_ROWS, (200, 200, 120))
    x = 4
    for i in range(len(icon_w)):
        for r in range(icon_h[i]):
            for c in range(icon_w[i]):
                p = icon_data[icon_at[i] + r * icon_w[i] + c]
                if p:
                    v = PALETTE[p][1]
                    img[126 + r, x + c] = ((v & 15) * 17, ((v >> 4) & 15) * 17, ((v >> 8) & 15) * 17)
        x += icon_w[i] + 4
    big = np.kron(img, np.ones((4, 4, 1), dtype=np.uint8))
    write_png(path, big)


if __name__ == "__main__":
    sys.path.insert(0, "tools")
    write_sources()
    if len(sys.argv) > 2 and sys.argv[1] == "--preview":
        preview(sys.argv[2])
