"""Draws the textures of everything that is not a wall and writes
data/things.dat: int count, then count 32x32 RGB565 pictures, bottom row first.
The order is that of the PIC_ names in models.h.

    python3 tools/gen_things.py [preview.png]
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
S = 8  # drawn this much larger, then averaged down
rng = np.random.default_rng(7)


class Pic:
    """A 32x32 picture drawn with smooth edges; y counts up from the bottom."""

    def __init__(self, rgb):
        self.im = Image.new("RGB", (32 * S, 32 * S), self.c(rgb))
        self.d = ImageDraw.Draw(self.im)

    @staticmethod
    def c(rgb):
        return tuple(int(max(0, min(1, v)) * 255) for v in rgb)

    def pt(self, x, y):
        return x * S, (32 - y) * S

    def rect(self, x0, y0, x1, y1, rgb):
        a, b = self.pt(x0, y1), self.pt(x1, y0)
        self.d.rectangle((a[0], a[1], b[0] - 1, b[1] - 1), fill=self.c(rgb))

    def poly(self, pts, rgb):
        self.d.polygon([self.pt(*p) for p in pts], fill=self.c(rgb))

    def disc(self, x, y, r, rgb):
        a, b = self.pt(x - r, y + r), self.pt(x + r, y - r)
        self.d.ellipse((a[0], a[1], b[0], b[1]), fill=self.c(rgb))

    def ring(self, x, y, r, w, rgb):
        a, b = self.pt(x - r, y + r), self.pt(x + r, y - r)
        self.d.ellipse((a[0], a[1], b[0], b[1]), outline=self.c(rgb), width=int(w * S))

    def out(self, noise=0.0):
        a = np.asarray(self.im, float).reshape(32, S, 32, S, 3).mean((1, 3)) / 255
        a = a[::-1].copy()
        if noise:
            a *= 1 + rng.normal(0, noise, (32, 32, 1))
        return np.clip(a, 0, 0.94)


TEAL = (0.10, 0.92, 0.74)
AMBER = (1.0, 0.62, 0.12)
DARK = (0.10, 0.11, 0.13)
STEEL = (0.44, 0.46, 0.49)


def cube(lit):
    """A box is a 32 bit word: eight LEDs to a side. 24 texels wide."""
    p = Pic((0.78, 0.79, 0.80))
    p.rect(0, 0, 24, 1, (0.45, 0.46, 0.48))
    p.rect(0, 0, 1, 24, (0.5, 0.51, 0.53))
    p.rect(23, 0, 24, 24, (0.45, 0.46, 0.48))
    p.rect(0, 23, 24, 24, (0.9, 0.9, 0.9))
    p.rect(4, 4, 20, 20, (0.40, 0.42, 0.45))
    p.rect(5, 5, 19, 19, (0.13, 0.15, 0.17))
    for x, y in ((0, 0), (17, 0), (0, 17), (17, 17)):
        p.rect(x + 1, y + 1, x + 6, y + 6, (0.62, 0.64, 0.66))
        p.disc(x + 3.5, y + 3.5, 1.0, (0.35, 0.36, 0.38))
    bits = (1, 0, 1, 1, 0, 1, 0, 0)
    for i, b in enumerate(bits):
        x = 6.6 + (i % 4) * 3
        y = 13 - (i // 4) * 4.6
        on = (0.25, 1.0, 0.85) if lit else (0.16, 0.62, 0.52)
        p.rect(x, y, x + 1.9, y + 3.2, on if b else (0.07, 0.17, 0.16))
    return p.out(0.015)


def prism(front):
    p = Pic((0.13, 0.52, 0.43))
    p.poly(((0, 0), (24, 0), (12, 12)), (0.07, 0.34, 0.29))
    p.poly(((0, 24), (24, 24), (12, 12)), (0.40, 0.88, 0.74))
    p.poly(((0, 0), (0, 24), (12, 12)), (0.20, 0.66, 0.54))
    p.rect(0, 0, 24, 1, (0.5, 0.95, 0.8))
    p.rect(0, 23, 24, 24, (0.7, 1, 0.9))
    p.rect(0, 0, 1, 24, (0.5, 0.95, 0.8))
    p.rect(23, 0, 24, 24, (0.5, 0.95, 0.8))
    if front:
        p.disc(12, 12, 7.5, (0.09, 0.12, 0.13))
        p.ring(12, 12, 7.5, 1.4, (0.75, 0.78, 0.8))
        p.disc(12, 12, 3.6, (1.0, 0.35, 0.25))
        p.disc(12, 12, 1.8, (1.0, 0.85, 0.7))
    else:
        p.rect(7, 7, 17, 17, (0.62, 0.98, 0.86))
        p.rect(8.5, 8.5, 15.5, 15.5, (0.25, 0.78, 0.64))
    return p.out(0.01)


def door(kind):
    p = Pic((0.62, 0.64, 0.66))
    for y in (0, 16):
        p.rect(0, y, 32, y + 1, (0.36, 0.38, 0.40))
        p.rect(0, y + 1, 32, y + 2, (0.74, 0.76, 0.78))
        p.rect(3, y + 5, 29, y + 12, (0.50, 0.52, 0.55))
        p.rect(4, y + 6, 28, y + 11, (0.56, 0.58, 0.61))
    if kind:
        for i in range(-1, 5):
            p.poly(((26, i * 8), (32, i * 8 + 6), (32, i * 8 + 10), (26, i * 8 + 4)), (0.95, 0.66, 0.14))
        p.rect(25, 0, 26, 32, (0.3, 0.3, 0.32))
    return p.out(0.015)


def button(on):
    p = Pic((0.33, 0.35, 0.38))
    glow = TEAL if on else AMBER
    p.disc(16, 16, 14.2, (0.20, 0.21, 0.23))
    p.ring(16, 16, 13.4, 1.8, glow)
    p.disc(16, 16, 9.8, (0.72, 0.73, 0.74))
    p.disc(16, 16, 8.8, (0.60, 0.61, 0.63))
    for a in range(3):
        t = math.radians(90 + 120 * a)
        p.disc(16 + 4.6 * math.cos(t), 16 + 4.6 * math.sin(t), 1.5, glow)
    return p.out(0.012)


def metal():
    p = Pic((0.30, 0.32, 0.35))
    p.rect(0, 31, 32, 32, (0.5, 0.52, 0.55))
    p.rect(0, 0, 32, 1, (0.17, 0.18, 0.2))
    p.rect(0, 15.5, 32, 16.5, (0.2, 0.21, 0.23))
    for x in (4, 12, 20, 28):
        p.disc(x, 8, 0.9, (0.5, 0.52, 0.55))
        p.disc(x, 24, 0.9, (0.5, 0.52, 0.55))
    return p.out(0.03)


def lift():
    p = Pic((0.38, 0.40, 0.43))
    for x in range(0, 32, 4):
        for y in range(0, 32, 4):
            if (x + y) % 8 == 0:
                p.poly(((x + 0.6, y + 2), (x + 2, y + 1.3), (x + 3.4, y + 2), (x + 2, y + 2.7)), (0.62, 0.64, 0.67))
            else:
                p.poly(((x + 1.3, y + 2), (x + 2, y + 0.6), (x + 2.7, y + 2), (x + 2, y + 3.4)), (0.62, 0.64, 0.67))
    p.rect(0, 0, 32, 1, (0.9, 0.62, 0.15))
    p.rect(0, 0, 1, 32, (0.9, 0.62, 0.15))
    return p.out(0.02)


def eyepiece(rgb, core):
    """Front of an emitter or receiver, 24 texels wide."""
    p = Pic((0.36, 0.38, 0.41))
    p.rect(0, 0, 24, 1.2, (0.22, 0.23, 0.25))
    p.rect(0, 22.8, 24, 24, (0.56, 0.58, 0.61))
    p.disc(12, 12, 10, (0.17, 0.18, 0.2))
    p.ring(12, 12, 10, 1.6, (0.62, 0.64, 0.67))
    p.disc(12, 12, 6.4, rgb)
    p.disc(12, 12, 3.2, core)
    return p.out(0.012)


def pad(frame):
    p = Pic((0.24, 0.26, 0.29))
    p.rect(1, 1, 31, 31, (0.34, 0.36, 0.40))
    for i in range(3):
        y = 3 + i * 9
        level = 1.0 if (i == frame) else 0.35
        c = tuple(v * level for v in (0.35, 0.95, 1.0))
        p.poly(((5, y), (16, y + 7), (27, y), (27, y + 4), (16, y + 11), (5, y + 4)), c)
    return p.out(0.01)


def field(frame):
    """The flush field: bits blowing past. Added to what is behind it."""
    a = np.zeros((32, 32, 3))
    r = np.random.default_rng(99)
    for i in range(46):
        x, y, n = r.integers(0, 32), r.integers(0, 32), r.integers(2, 6)
        v = r.uniform(0.10, 0.42)
        for k in range(n):
            a[(y - frame * 4 + k) % 32, x] += np.array((0.35, 0.75, 1.0)) * v * (k + 1) / n
    a += np.array((0.03, 0.07, 0.10))
    return np.clip(a, 0, 0.94)


def bus(frame):
    """A bus carries 32 bits side by side, all the same way (towards +v)."""
    a = np.zeros((32, 32, 3))
    r = np.random.default_rng(5)
    for x in range(0, 32, 2):
        pattern = r.random(8) < 0.55
        speed = 1
        for y in range(32):
            on = pattern[((y - frame * 4 * speed) % 32) // 4]
            a[y, x] = np.array((0.20, 0.85, 1.0)) * (0.62 if on else 0.16)
            a[y, x + 1] = np.array((0.10, 0.45, 0.6)) * (0.30 if on else 0.14)
    a[:, :1] = a[:, 31:] = (0.45, 0.9, 1.0)
    return np.clip(a, 0, 0.94)


def membrane(frame, rgb):
    """What a cleft shows while its other end is not open: slow facets."""
    y, x = np.mgrid[0:32, 0:32] / 32 * 2 * math.pi
    t = frame * 2 * math.pi / 4
    v = np.sin(x * 2 + np.sin(y + t)) + np.sin(y * 3 - np.cos(x + t) * 1.5 + t) + np.sin((x + y) * 2 + t)
    v = np.round((v + 3) * 1.6) / 9.6
    a = np.array(rgb)[None, None] * (0.25 + 0.75 * v[..., None]) + (v[..., None] > 0.82) * 0.35
    return np.clip(a, 0, 0.94)


def shell():
    """The front of the player's own body."""
    p = Pic((0.86, 0.87, 0.88))
    p.rect(0, 0, 32, 3, (0.35, 0.36, 0.38))
    p.rect(0, 15, 32, 16, (0.45, 0.46, 0.48))
    return p.out(0.01)


def gem(tip):
    """A face of a dioptase crystal: planes of cleavage seen inside it. tip is
    one of the triangles at its end."""
    r = np.random.default_rng(41 + tip)
    p = Pic((0.07, 0.42, 0.34))
    for _ in range(26):
        # Slanting planes, all parallel to one of two directions.
        x, y = r.uniform(-8, 34), r.uniform(-8, 34)
        w, h = r.uniform(3, 12), r.uniform(4, 16)
        lean = r.choice((-0.55, 0.62))
        v = r.uniform(0.25, 1.0) ** 1.6
        p.poly(((x, y), (x + w, y + w * lean), (x + w, y + h + w * lean), (x, y + h)),
               (0.02 + 0.45 * v ** 3, 0.18 + 0.72 * v, 0.15 + 0.60 * v))
    for _ in range(5):
        x, y, n = r.uniform(2, 30), r.uniform(2, 30), r.uniform(6, 14)
        lean = r.choice((-0.55, 0.62))
        p.poly(((x, y), (x + n, y + n * lean), (x + n, y + n * lean + 0.8), (x, y + 0.8)), (0.75, 1.0, 0.92))
    if tip:
        p.poly(((0, 0), (1.6, 0), (16.8, 32), (15.2, 32)), (0.72, 1.0, 0.9))
        p.poly(((32, 0), (30.4, 0), (15.2, 32), (16.8, 32)), (0.3, 0.8, 0.66))
        p.rect(0, 0, 32, 0.8, (0.6, 1.0, 0.88))
    else:
        p.rect(0, 0, 1.4, 32, (0.72, 1.0, 0.9))
        p.rect(30.9, 0, 32, 32, (0.3, 0.8, 0.66))
    return p.out(0.01)


PICTURES = (
    [cube(0), cube(1), prism(0), prism(1), door(0), door(1), button(0), button(1), metal(), lift(),
     eyepiece((0.75, 0.12, 0.10), (1.0, 0.75, 0.6)), eyepiece((0.16, 0.20, 0.22), (0.24, 0.30, 0.32)),
     eyepiece((0.10, 0.80, 0.62), (0.8, 1.0, 0.95)), shell(), gem(0), gem(1)]
    + [pad(f % 3) for f in range(4)]
    + [field(f) for f in range(8)]
    + [bus(f) for f in range(8)]
    + [membrane(f, TEAL) for f in range(4)]
    + [membrane(f, AMBER) for f in range(4)]
)


def main():
    q = [np.clip(np.floor(p * np.array((31, 63, 31)) + rng.random((32, 32, 1))), 0, (31, 63, 31)).astype(int) for p in PICTURES]
    with open(os.path.join(HERE, "../data/things.dat"), "wb") as f:
        np.array([len(PICTURES)], "<i4").tofile(f)
        for p in q:
            (p[..., 0] | p[..., 1] << 5 | p[..., 2] << 11).astype("<u2").tofile(f)
    if len(sys.argv) > 1:
        cols = 16
        pics = [p[::-1] for p in PICTURES] + [np.zeros((32, 32, 3))] * (-len(PICTURES) % cols)
        rows = [np.concatenate(pics[i:i + cols], 1) for i in range(0, len(pics), cols)]
        Image.fromarray((np.concatenate(rows, 0) * 255).astype(np.uint8)).resize((cols * 80, len(rows) * 80), 0).save(sys.argv[1])
    print(len(PICTURES), "pictures")


if __name__ == "__main__":
    main()
