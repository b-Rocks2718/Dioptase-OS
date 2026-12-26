"""Writes font.c: the letters of tools/font.py as bitmaps for the text layer,
characters 32..126, 16 rows of 8 pixels each, top row first, leftmost pixel in
the highest bit.

    python3 tools/gen_font.py > font.c
"""
import font

BASE = 11  # row of the base line

print("/* The letters of the text layer. Written by tools/gen_font.py. */")
print('#include "hud.h"')
print()
print("unsigned char font_rows[1520] = {")
for code in range(32, 127):
    rows = [0] * 16
    for x, y in font.pixels(chr(code)):
        rows[BASE - y] |= 128 >> x
    note = chr(code) if chr(code) not in "\\*/" else {"\\": "backslash", "*": "star", "/": "slash"}[chr(code)]
    print("  " + ", ".join("%d" % r for r in rows) + ("," if code < 126 else "") + ("  /* %s */" % note if code > 32 else "  /* space */"))
print("};")
