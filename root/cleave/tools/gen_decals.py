"""Draws the marks painted on walls and writes data/decals.dat: int count, then
count 32x32 pictures of 16 bit words, bottom row first. A word is a display
colour (0x0BGR) as paint; with 0x8000 added it shines by itself; 0xF000 is
unpainted. Numbers 33..95 are letters at their ASCII codes.

    python3 tools/gen_decals.py [preview.png]
"""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import font

COUNT = 96
CLEAR = 0xF000
BRIGHT = 0x8000
S = 16  # shapes are drawn this much larger, then sampled

INK = 0x222
TEAL = BRIGHT | 0xBE2
AMBER = BRIGHT | 0x29F
RED = BRIGHT | 0x33E


class Mark:
    """One picture; every shape is one flat colour with hard edges."""

    def __init__(self):
        self.px = np.full((32, 32), CLEAR, int)

    def shape(self, color, draw):
        im = Image.new("L", (32 * S, 32 * S), 0)
        draw(ImageDraw.Draw(im))
        cover = np.asarray(im, float).reshape(32, S, 32, S).mean((1, 3))[::-1]
        self.px[cover > 110] = color
        return self

    @staticmethod
    def at(*pts):
        return [(x * S, (32 - y) * S) for x, y in pts]

    def poly(self, color, *pts):
        return self.shape(color, lambda d: d.polygon(self.at(*pts), fill=255))

    def line(self, color, width, *pts):
        def draw(d):
            p = self.at(*pts)
            d.line(p, fill=255, width=int(width * S), joint="curve")
            r = width * S / 2
            for x, y in (p[0], p[-1]):
                d.ellipse((x - r, y - r, x + r, y + r), fill=255)
        return self.shape(color, draw)

    def disc(self, color, x, y, r):
        (a, b), = self.at((x, y))
        return self.shape(color, lambda d: d.ellipse((a - r * S, b - r * S, a + r * S, b + r * S), fill=255))

    def ring(self, color, x, y, r, w):
        (a, b), = self.at((x, y))
        return self.shape(color, lambda d: d.ellipse((a - r * S, b - r * S, a + r * S, b + r * S), outline=255, width=int(w * S)))

    def rect(self, color, x0, y0, x1, y1):
        return self.poly(color, (x0, y0), (x1, y0), (x1, y1), (x0, y1))

    def gem(self, color, x, y, w, h, cut, width=0):
        pts = [(x - w + cut, y - h), (x + w - cut, y - h), (x + w, y - h + cut), (x + w, y + h - cut),
               (x + w - cut, y + h), (x - w + cut, y + h), (x - w, y + h - cut), (x - w, y - h + cut)]
        if width:
            return self.line(color, width, *pts, pts[0])
        return self.poly(color, *pts)

    def man(self, x, y, lean=0, arms=0, color=INK):
        """A figure whose feet are at (x, y), 14 texels tall."""
        self.disc(color, x + lean * 1.3, y + 12.6, 1.9)
        self.line(color, 2.6, (x + lean, y + 9), (x + lean * 0.4, y + 5.4))
        self.line(color, 1.5, (x + lean * 0.4, y + 5), (x - 1.8, y + 0.6))
        self.line(color, 1.5, (x + lean * 0.4, y + 5), (x + 1.8 + lean * 0.3, y + 0.6))
        self.line(color, 1.2, (x + lean, y + 9.2), (x + 3 + arms, y + 7 + arms))
        self.line(color, 1.2, (x + lean, y + 9.2), (x - 2.6, y + 6.4 - arms))
        return self


marks = [Mark() for _ in range(COUNT)]


def make():
    m = marks
    # 0, 1: one dot of the line between a switch and what it moves
    m[0].rect(0x433, 14, 14, 18, 18)
    m[1].rect(TEAL, 14, 14, 18, 18)
    # 2: a box;  3: a box goes on a button
    m[2].rect(INK, 7, 7, 25, 25).rect(CLEAR, 9, 9, 23, 23).rect(INK, 12, 12, 20, 20)
    m[3].rect(INK, 10, 15, 22, 27).rect(CLEAR, 12, 17, 20, 25).rect(INK, 14, 19, 18, 23)
    m[3].poly(INK, (13, 12), (19, 12), (16, 8.6)).rect(INK, 6, 3, 26, 5).rect(INK, 9, 5, 23, 7)
    # 4: walk through a cleft
    m[4].gem(INK, 21, 16, 5, 12, 2.4, 1.8).man(9, 7, 0.8, 0.6)
    m[4].line(INK, 1.6, (2, 4), (13, 4)).poly(INK, (13, 1.6), (13, 6.4), (16.6, 4))
    # 5: fast in, fast out
    m[5].line(INK, 1.4, (3, 29), (3, 13)).line(INK, 1.4, (3, 13), (6, 6), (14, 3))
    m[5].man(7, 17, 0, 1.6).line(INK, 1.4, (15, 9), (23, 14), (29, 15)).poly(INK, (27, 12), (27, 18), (31.6, 15.2))
    m[5].gem(INK, 11, 4.6, 6, 2.6, 1.2, 1.4)
    # 6: beam and receiver
    m[6].rect(INK, 3, 11, 7, 21).line(0x33C, 1.6, (8, 16), (23, 16)).ring(INK, 26, 16, 4.6, 1.8).disc(0x33C, 26, 16, 1.6)
    # 7: do not fall
    m[7].man(15, 13, -1.4, 3).line(INK, 1.4, (3, 9), (8, 9)).line(INK, 1.4, (24, 9), (29, 9))
    for x in (9, 13, 17, 21):
        m[7].rect(INK, x, 2, x + 2, 5)
    # 8: the bus
    m[8].rect(INK, 2, 12, 5, 21).line(INK, 1.6, (6, 14), (30, 14)).man(18, 15, 0.8, 0.6)
    for x in (9, 14, 19, 24):
        m[8].rect(INK, x, 10, x + 2, 12)
    # 9, 10: the way out, to the right and to the left
    for k in (9, 10):
        f = (lambda x: x) if k == 9 else (lambda x: 32 - x)
        m[k].poly(INK, *[(f(x), y) for x, y in ((3, 13), (17, 13), (17, 7), (29, 16), (17, 25), (17, 19), (3, 19))])
    # 11: the pad;  12: hurry
    m[11].rect(INK, 3, 5, 15, 7).man(9, 11, 0.6, 2).line(INK, 1.4, (14, 14), (19, 22), (25, 22), (28, 15))
    m[11].poly(INK, (25, 16.4), (31, 16), (28.6, 11.6))
    m[12].ring(INK, 16, 16, 11, 2).line(INK, 1.8, (16, 16), (16, 23)).line(INK, 1.8, (16, 16), (21, 13)).rect(INK, 14, 27, 18, 30)
    # 13: somebody watches
    m[13].line(INK, 1.8, (3, 16), (9, 22), (16, 24), (23, 22), (29, 16), (23, 10), (16, 8), (9, 10), (3, 16))
    m[13].disc(INK, 16, 16, 4.6).disc(CLEAR, 17.6, 17.6, 1.4)
    # 14, 15: a lock that is shut (amber) and open (teal)
    m[14].gem(0x222, 16, 16, 9, 9, 3).line(AMBER, 2.4, (12, 12), (20, 20)).line(AMBER, 2.4, (12, 20), (20, 12))
    m[15].gem(0x222, 16, 16, 9, 9, 3).line(TEAL, 2.4, (11, 16), (14.6, 12), (21, 20.6))
    # 16: the stone;  17: it, cleft in two
    for k, split in ((16, 0), (17, 2.4)):
        for side in (-1, 1):
            x = 16 + side * split
            m[k].poly(0x9B2, (x, 4), (x + side * 4, 4), (x + side * 8, 9), (x + side * 8, 23), (x + side * 4, 28), (x, 28))
            m[k].poly(0xCE6, (x, 9), (x + side * 2.6, 9), (x + side * 4.4, 11), (x + side * 4.4, 21), (x + side * 2.6, 23), (x, 23))
            m[k].poly(0x561, (x, 4), (x + side * 4, 4), (x + side * 8, 9), (x + side * 4.4, 11), (x + side * 2.6, 9), (x, 9))
    # 18..: scratched by somebody who had a lot of time
    for i in range(5):
        x = 4 + i * 5.4
        m[18].line(0x112, 1.0, (x, 9 + i % 2), (x + 0.8, 22 - i % 3))
    m[18].line(0x112, 1.0, (2, 11), (27, 20))
    # a loop with nothing in it
    for k in range(11):
        a0, a1 = math.radians(60 + k * 28), math.radians(60 + k * 28 + 28)
        m[19].line(0x112, 1.4, (16 + 10 * math.cos(a0), 16 + 10 * math.sin(a0)), (16 + 10 * math.cos(a1), 16 + 10 * math.sin(a1)))
    m[19].poly(0x112, (18, 21.6), (18.6, 29.6), (25.6, 25))
    # a sleeping face
    m[20].ring(0x112, 14, 14, 10, 1.4).line(0x112, 1.2, (8, 16), (10, 15), (12, 16)).line(0x112, 1.2, (16, 16), (18, 15), (20, 16))
    m[20].line(0x112, 1.2, (11, 9), (14, 8), (17, 9))
    m[20].line(0x112, 1.2, (23, 30), (28, 30), (23, 25), (28, 25))
    # an arrow that means up;  a hand
    m[21].poly(INK, (13, 3), (19, 3), (19, 17), (25, 17), (16, 29), (7, 17), (13, 17))
    m[22].disc(0x33A, 16, 12, 6)
    for i, a in enumerate((150, 112, 90, 68, 30)):
        r = (9, 14, 16, 14, 10)[i]
        t = math.radians(a)
        m[22].line(0x33A, 2.6, (16 + 5 * math.cos(t), 12 + 5 * math.sin(t)), (16 + r * math.cos(t), 12 + r * math.sin(t)))
    # stripes, a corner of a frame, a bar of it
    for i in range(-1, 5):
        m[23].poly(0x2AD, (i * 8, 12), (i * 8 + 4, 12), (i * 8 + 12, 20), (i * 8 + 8, 20))
    for code in range(33, 96):
        for x, y in font.pixels(chr(code)):
            m[code].px[y + 11, x + 13] = INK


def main():
    make()
    data = struct.pack("<i", COUNT) + b"".join(m.px.astype("<u2").tobytes() for m in marks)
    with open(os.path.join(HERE, "..", "data", "decals.dat"), "wb") as f:
        f.write(data)
    if len(sys.argv) > 1:
        sheet = Image.new("RGB", (16 * 34, 6 * 34), (150, 152, 156))
        for i, m in enumerate(marks):
            for y in range(32):
                for x in range(32):
                    c = int(m.px[y, x])
                    if c != CLEAR:
                        sheet.putpixel((i % 16 * 34 + x, i // 16 * 34 + 31 - y), ((c & 15) * 17, (c >> 4 & 15) * 17, (c >> 8 & 15) * 17))
        sheet.resize((sheet.width * 3, sheet.height * 3), Image.NEAREST).save(sys.argv[1])


main()
