"""Draws the pictures on everything that is not a wall and writes data/things.dat
and, with their numbers, pics.h:

    int count, int lit, count times int fit, count 32x32 RGB565 pictures,
    bottom row first

The first `lit` of them take the light of the room, the others shine by
themselves. fit is how many texels of a picture are stretched over the side of a
block, or 0 for one that repeats every metre. A PNG tools/art/things/NAME.png
(frames side by side) replaces what is drawn here.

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
        """Start with a solid ground at the larger drawing resolution."""
        self.im = Image.new("RGB", (32 * S, 32 * S), self.c(rgb))
        self.d = ImageDraw.Draw(self.im)

    @staticmethod
    def c(rgb):
        """Clamp the artist's floating-point colours to an eight-bit canvas."""
        return tuple(int(max(0, min(1, v)) * 255) for v in rgb)

    def pt(self, x, y):
        """Map the bottom-up picture coordinates onto Pillow's top-down grid."""
        return x * S, (32 - y) * S

    def rect(self, x0, y0, x1, y1, rgb):
        """Exclude the upper bounds so adjacent rectangles share a clean edge."""
        a, b = self.pt(x0, y1), self.pt(x1, y0)
        self.d.rectangle((a[0], a[1], b[0] - 1, b[1] - 1), fill=self.c(rgb))

    def poly(self, pts, rgb):
        """Fill a polygon after transforming all its vertices together."""
        self.d.polygon([self.pt(*p) for p in pts], fill=self.c(rgb))

    def line(self, rgb, width, *pts):
        """Pull a round-nibbed pen along a stroke in picture coordinates."""
        self.d.line([self.pt(*pt) for pt in pts], fill=self.c(rgb), width=round(width*S), joint="curve")
        for x, y in (pts[0], pts[-1]):
            self.disc(x, y, width/2, rgb)

    def disc(self, x, y, r, rgb):
        """Place a round feature, such as a rivet or a lens."""
        a, b = self.pt(x - r, y + r), self.pt(x + r, y - r)
        self.d.ellipse((a[0], a[1], b[0], b[1]), fill=self.c(rgb))

    def ring(self, x, y, r, w, rgb):
        """Draw a rim of width w inside the given radius."""
        a, b = self.pt(x - r, y + r), self.pt(x + r, y - r)
        self.d.ellipse((a[0], a[1], b[0], b[1]), outline=self.c(rgb), width=int(w * S))

    def out(self, noise=0.0):
        """Average the samples into bottom-up texels before adding material grain."""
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
    """A faceted crystal block with a beam outlet on its forward side."""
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


def door(edge):
    """IDLE's steel shutters, with inlaid rails and a striped safety edge."""
    p = Pic((.56, .60, .62))
    for h in (0, 16):
        p.rect(0, h, 32, h+1.3, (.24, .29, .32))
        p.poly(((2, h+4), (19, h+4), (24, h+9), (19, h+13), (2, h+13)), (.35, .4, .44))
        p.poly(((3, h+5), (18, h+5), (22, h+9), (18, h+12), (3, h+12)), (.47, .53, .55))
        p.rect(5, h+8, 16, h+9.5, (.32, .36, .4))
    if edge:
        p.rect(25, 0, 32, 32, DARK)
        for i in range(-1, 4):
            p.poly(((26, i*8), (31, i*8+5), (31, i*8+9), (26, i*8+4)), AMBER)
    return p.out(.012)


def contact_ring(p, on):
    """Three gaps in the amber ring close under pressure as it turns teal."""
    glow = TEAL if on else AMBER
    p.disc(16, 16, 15.3, DARK)
    p.ring(16, 16, 14.2, 2.7, glow)
    if not on:
        # Three gaps close on contact, a cue that survives in greyscale.
        for a in range(3):
            t = math.radians(90 + 120*a)
            c, s = math.cos(t), math.sin(t)
            p.poly([(16+r*c-w*s, 16+r*s+w*c) for r, w in
                    ((11, -1.5), (15, -1.5), (15, 1.5), (11, 1.5))], DARK)


def button(on):
    """Three pressure contacts inside a continuous ring when the plate is live."""
    p = Pic((.29, .32, .34))
    glow = TEAL if on else AMBER
    for x in (3, 29):
        for y in (3, 29):
            p.disc(x, y, 1.5, DARK)
            p.disc(x, y, .8, (.58, .63, .62))
    contact_ring(p, on)
    p.disc(16, 16, 10.1, (.34, .46, .47) if on else (.69, .71, .71))
    for a in range(3):
        t = math.radians(90 + 120*a)
        x, y = 16+5*math.cos(t), 16+5*math.sin(t)
        p.disc(x, y, 3.1, DARK)
        p.disc(x, y, 2.1, glow)
    return p.out(.012)


def metal():
    """Riveted steel strips for the moving machinery."""
    p = Pic((0.30, 0.32, 0.35))
    p.rect(0, 31, 32, 32, (0.5, 0.52, 0.55))
    p.rect(0, 0, 32, 1, (0.17, 0.18, 0.2))
    p.rect(0, 15.5, 32, 16.5, (0.2, 0.21, 0.23))
    for x in (4, 12, 20, 28):
        p.disc(x, 8, 0.9, (0.5, 0.52, 0.55))
        p.disc(x, 24, 0.9, (0.5, 0.52, 0.55))
    return p.out(0.03)


def lift():
    """Raised diamond tread inside an amber safety stripe."""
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
    """Light successive chevrons to show the direction of the launch."""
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
    """A stationary cut crystal with light advancing through its facets.

    Keep the edges steady between frames. A four-frame loop moving the edges
    themselves flickers badly when a cleft fills most of the screen.
    """
    y, x = np.mgrid[0:32, 0:32]
    x, y = (x+.5)/16-1, (y+.5)/16-1
    # The centre is a deep, unbroken pane. Beyond it, octagonal facets follow
    # the perimeter and catch the same pulse at different instants.
    u, v = np.abs(x), np.abs(y)
    radius = np.maximum(np.maximum(u, v), (u+v)*.68)
    sector = np.floor((np.arctan2(y, x)+math.pi)*4/math.pi + .5)
    phase = frame*math.pi/2
    gleam = .5+.5*np.cos(phase+sector*1.57)
    edge = np.where(radius > .80, .54+.37*gleam, .35+.24*gleam)
    plane = .22+.04*np.cos(phase) + .10*(x-y > .2) + .08*(x-y > .7)
    value = np.where(radius < .62, plane, edge)
    vein = (np.abs(radius-.62)<.037) | (np.abs(x-y+.36)<.044)
    result = value[..., None]*np.array(rgb)
    result += vein[..., None] * (.12+.12*gleam[..., None])
    return np.clip(result, 0, .94)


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


def lamp(on):
    """The same pause bars as sign 110, cut through a cold blue Fresnel lens."""
    p = Pic((.23, .25, .29))
    rim = (.51, .57, .63)
    for x in (2, 22):
        for y in (2, 22):
            p.disc(x, y, 1.1, rim)
    p.disc(12, 12, 11.4, DARK)
    p.ring(12, 12, 10.7, 1.1, rim)
    p.disc(12, 12, 9, (.43, .75, .99) if on else (.19, .30, .40))
    p.disc(12, 12, 7, (.84, .95, 1) if on else (.33, .48, .58))
    for x in (8, 13):
        p.rect(x, 7.5, x+3, 16.5, (.09, .20, .32) if on else DARK)
    return p.out(.01)


def planks(rgb, boards=4, seed=3):
    """Boards that run along u."""
    r = np.random.default_rng(seed)
    p = Pic(rgb)
    h = 32 / boards
    for i in range(boards):
        v = r.uniform(0.86, 1.1)
        p.rect(0, i * h, 32, (i + 1) * h, tuple(c * v for c in rgb))
        for _ in range(4):
            y = i * h + r.uniform(1, h - 1.4)
            x = r.uniform(-6, 26)
            p.rect(x, y, x + r.uniform(5, 16), y + 0.5, tuple(c * v * 0.86 for c in rgb))
        p.rect(0, i * h, 32, i * h + 0.8, tuple(c * 0.5 for c in rgb))
    return p.out(0.02)


def cloth(rgb, seed=5):
    """Folds that hang down."""
    a = np.ones((32, 32, 3)) * np.array(rgb)
    x = np.arange(32) / 32 * 2 * math.pi
    a *= (0.86 + 0.10 * np.sin(x * 3) + 0.07 * np.sin(x * 5 + 1))[None, :, None]
    a *= 1 + np.random.default_rng(seed).normal(0, 0.02, (32, 32, 1))
    return np.clip(a, 0, 0.94)


def leaves(seed=11):
    """Scatter overlapping lanceolate leaves across the texture's side seam."""
    r = np.random.default_rng(seed)
    p = Pic((0.04, 0.10, 0.05))
    for _ in range(90):
        x, y, t = r.uniform(-2, 34), r.uniform(-2, 34), r.uniform(0, math.pi * 2)
        n, w = r.uniform(3, 6), r.uniform(0.9, 1.7)
        v = r.uniform(0.35, 1.0)
        c, s = math.cos(t), math.sin(t)
        for ox in (-32, 0, 32):
            p.poly(((x + ox, y), (x + ox + c * n / 2 - s * w, y + s * n / 2 + c * w), (x + ox + c * n, y + s * n),
                    (x + ox + c * n / 2 + s * w, y + s * n / 2 - c * w)), (0.10 + 0.18 * v, 0.28 + 0.42 * v, 0.08 + 0.14 * v))
    return p.out(0.01)


def panel_door(wood, trim, edge):
    """A walnut leaf with brass inlay, book-matched around a small lozenge."""
    p = Pic(wood)
    p.rect(2, 1, 26, 31, (.21, .10, .06))
    p.rect(3, 2, 25, 30, (.60, .35, .19))
    p.rect(4.5, 3.5, 23.5, 28.5, (.34, .16, .09))
    p.rect(6, 5, 22, 27, (.48, .25, .13))
    for r, color in ((6, trim), (4, (.28, .12, .07)), (2, trim)):
        p.poly(((14-r, 16), (14, 16+r*1.4), (14+r, 16), (14, 16-r*1.4)), color)
    if edge:
        p.rect(27, 0, 32, 32, (.22, .11, .075))
        p.rect(28, 0, 31, 32, trim)
        p.rect(28, 14, 31, 18, (.52, .27, .09))
    return p.out(.015)


def hatch(edge):
    """The wheel's pressure door has a continuous green waist and orange grips."""
    p = Pic((.80, .84, .80))
    p.rect(0, 0, 32, 1.3, (.33, .43, .41))
    for h in (5, 23):
        p.poly(((3, h), (21, h), (24, h+2), (21, h+4), (3, h+4)), (.61, .70, .68))
        p.rect(5, h+1, 18, h+3, (.44, .56, .53))
    p.rect(0, 12, 32, 20, (.13, .55, .34))
    p.poly(((9, 12), (14, 16), (9, 20), (14, 20), (19, 16), (14, 12)), (.67, .92, .64))
    if edge:
        p.rect(25, 0, 32, 32, (.17, .29, .28))
        for i in range(2):
            y = 16*i
            p.rect(26, y+2, 31, y+15, (.97, .46, .12))
            p.rect(27, y+5, 30, y+12, (.55, .24, .08))
    return p.out(.01)


def iron_door(edge):
    """A riveted green railway door with a diagonal brace and a brass edge bead."""
    p = Pic((.15, .31, .26))
    p.rect(2, 3, 27, 29, (.10, .22, .21))
    for x in (3, 11, 19):
        p.rect(x, 4, x+7, 28, (.24, .40, .35))
    p.poly(((0, 3), (5, 3), (27, 25), (27, 30), (22, 30), (0, 8)), (.14, .28, .26))
    p.poly(((1, 4), (5, 4), (26, 25), (26, 29), (22, 29), (1, 8)), (.33, .49, .40))
    for x in (3, 10, 17, 24):
        for y in (1.8, 30.2):
            p.disc(x, y, 1.3, (.54, .61, .51))
    if edge:
        p.rect(27, 0, 32, 32, (.12, .20, .17))
        p.rect(28, 0, 30, 32, (.86, .61, .30))
        for y in (3, 26):
            p.rect(26, y, 31, y+3, (.44, .53, .48))
    return p.out(.022)


def steel_door(edge):
    """The workshop's sheet steel, punched vents and interrupted white rule."""
    p = Pic((.41, .44, .46))
    p.rect(0, 0, 32, 1, (.20, .22, .26))
    p.rect(2, 3, 23, 14, (.34, .36, .40))
    for y in (4, 7.5, 11):
        p.rect(4, y, 21, y+1.7, (.16, .18, .20))
    p.rect(0, 19, 27, 23, (.81, .80, .72))
    for x in (12, 16, 20):
        p.rect(x, 20.5, x+1.8, 23, DARK)
    if edge:
        p.rect(26, 0, 32, 32, (.22, .25, .27))
        p.rect(27, 6, 30, 27, (.58, .61, .60))
        p.rect(27, 19, 30, 23, (.91, .44, .21))
    return p.out(.02)


def dial():
    """Enamel with twelve broad hour marks and an empty centre for moving hands."""
    p = Pic((0.20, 0.14, 0.10))
    p.disc(16, 16, 15.9, (0.93, 0.68, 0.32))
    p.disc(16, 16, 14.8, (0.96, 0.90, 0.77))
    p.ring(16, 16, 9.3, .65, (0.68, 0.42, 0.17))
    for h in range(12):
        a = h * math.pi / 6
        c, s = math.cos(a), math.sin(a)
        w = 1.25 if h % 3 == 0 else .85
        p.poly([(16 + r*c - t*s, 16 + r*s + t*c)
                for r, t in ((10, w), (14, w), (14, -w), (10, -w))], DARK)
    return p.out()


def patchwork():
    """A repeating, hand-pieced quilt, with the odd patch sewn in backwards."""
    p = Pic((.2, .35, .35))
    colors = ((.1, .6, .54), (.99, .69, .23), (.99, .89, .69), (.85, .31, .2), (.19, .43, .52))
    for row, sequence in enumerate(((0, 1, 2, 3), (4, 2, 3, 0), (1, 3, 0, 2), (2, 0, 4, 1))):
        for col, index in enumerate(sequence):
            x, y = col*8, row*8
            p.rect(x, y, x+8, y+8, colors[index])
            if (row+col) % 2:
                p.poly(((x, y), (x+8, y+8), (x+8, y)), colors[(index+2)%5])
            else:
                p.poly(((x+1, y+4), (x+4, y+7), (x+7, y+4), (x+4, y+1)), colors[2 if index != 2 else 0])
    return p.out(.015)


def grille():
    """Dark speaker holes in a warm fabric weave."""
    p = Pic((.72, .52, .32))
    for y in range(0, 32, 4):
        for x in range(0, 32, 4):
            p.disc(x+1+(y//4)%2, y+2, 1.45, (.18, .13, .09))
    return p.out()


def gazette():
    """Masthead, three columns and a woodcut of the ridge beyond the station."""
    p = Pic((.88, .83, .71))
    ink = (.20, .20, .22)
    p.rect(1, 19, 23, 20, ink)
    for x in (2, 6, 10, 14, 18):
        p.rect(x, 21, x+3, 23, ink)
    for x in (2, 9, 16):
        for y in range(2, 18, 2):
            p.rect(x, y, x+(4 if y == 2 else 6), y+1, (.37, .34, .32))
    p.rect(2, 10, 15, 18, (.52, .57, .6))
    p.poly(((2, 10), (6, 16), (10, 12), (12, 14), (15, 10)), ink)
    return p.out(.02)


def phosphor():
    """Six unequal command lines, a blank line, then a waiting cursor."""
    p = Pic((.045, .13, .12))
    for y, end in ((17, 15), (15, 9), (13, 17), (11, 11), (9, 16), (7, 7)):
        for x in range(2, end, 4):
            p.rect(x, y, min(end, x+3), y+1, (.34, .79, .52))
    p.rect(2, 2, 4, 4, (.7, 1., .8))
    return p.out()


def keycaps():
    """The player sees this top face with its first coordinate pointing down."""
    p = Pic((.32, .31, .3))
    for row in range(5):
        for i in range(10):
            x, y = row*3, i*1.5
            p.rect(x+.3, y+.2, x+2.8, y+1.4, (.86, .84, .72) if row else (.69, .68, .62))
    p.rect(12, 4, 15, 11, (.92, .88, .78))
    p.rect(6, 13, 11, 15, (.78, .35, .2))
    return p.out()


def month():
    """A tear-off page with one date circled and yesterday struck through."""
    p = Pic((.94, .91, .81))
    red = (.83, .18, .1)
    p.rect(0, 19, 24, 24, red)
    for row in range(5):
        for day in range(7):
            if 1 <= 7*row + day <= 31:
                x, y = 2+day*3, 15-3*row
                p.rect(x, y, x+1.8, y+1.8, red if day==6 else DARK)
    p.ring(12, 10, 2.8, 1.1, red)
    p.rect(7, 9, 10, 10, red)
    return p.out()


def canopy():
    """Large groups of leaves keep the apple tree legible across the garden."""
    p = Pic((.18, .35, .12))
    r = np.random.default_rng(12)
    for i in range(30):
        x, y = r.uniform(0, 32, 2)
        w = r.uniform(3, 7)
        h = w*.62
        lean = (-1 if i%2 else 1)*h*.68
        color = ((.23, .49, .14), (.37, .59, .19), (.26, .43, .13), (.45, .64, .20))[i%4]
        for dx in (-32, 0, 32):
            for dy in (-32, 0, 32):
                u, v = x+dx, y+dy
                p.poly(((u-w, v-lean), (u, v+h), (u+w, v+lean), (u, v-h)), color)
    return p.out()


# name, fit, pictures; those with more than one get a number behind the name.
# The catches occupy the same five by five squares as the bolts of the first
# cube. The light spreads to the whole catch when the player picks up the box.
PLACES = ("hotel", "wheel", "station", "kernel")
BRASS, CLARET = (.91, .64, .25), (.52, .10, .12)
FLAX, LEATHER = (.89, .73, .49), (.38, .18, .09)
MINT, FIR = (.54, .82, .68), (.15, .34, .30)
INK, PAPER = (.12, .14, .18), (.93, .88, .73)


def trunk(p):
    """Twin saddle straps on oxblood leather with a four-way lozenge clasp."""
    p.rect(1, 1, 23, 23, CLARET)
    for y in (2, 21):
        p.rect(1, y, 23, y+1, (.69, .29, .17))
    for x in (4, 17):
        p.rect(x-1, 1, x+4, 23, LEATHER)
        p.rect(x, 1, x+3, 23, (.75, .44, .22))
        for y in (8, 12, 16):
            p.disc(x+1.5, y, .7, LEATHER)
    for r, color in ((5, LEATHER), (4, BRASS), (2, CLARET)):
        p.poly(((12-r, 12), (12, 12+r), (12+r, 12), (12, 12-r)), color)


def planter(p):
    """New growth escaping between the slats at opposite ends of a crate."""
    p.rect(1, 1, 23, 23, (.19, .24, .13))
    for x in (1, 20):
        p.rect(x, 1, x+3, 23, (.66, .42, .22))
    for y in (1, 10, 19):
        p.rect(4, y, 20, y+4, FLAX)
        p.rect(4, y, 20, y+1, (.78, .55, .31))
        p.rect(7, y+2, 11, y+2.6, (.94, .82, .57))
    for s in (-1, 1):
        for leaf, color in (
            (((6, 4), (10, 5), (13, 9), (8, 8)), (.32, .60, .09)),
            (((12, 9), (14, 6), (18, 5), (17, 8), (15, 9)), (.55, .79, .17)),
        ):
            p.poly([(12+s*(x-12), 12+s*(y-12)) for x, y in leaf], color)


def parcel(p):
    """Pale string, a red seal and a cancelled blue stamp on the station's buff
    parcel. The string is not red: with the four lit catches that is a flag."""
    p.rect(1, 1, 23, 23, (.76, .58, .37))
    for a, b, color in ((10.5, 13.5, LEATHER), (11.2, 12.8, (.95, .86, .62))):
        p.rect(a, 1, b, 23, color)
        p.rect(1, a, 23, b, color)
    p.disc(12, 12, 3.2, LEATHER)
    p.disc(12, 12, 2.4, (.86, .20, .13))
    p.rect(2, 6, 9, 10, PAPER)
    p.rect(3, 8, 8, 9, INK)
    p.rect(3, 7, 6, 7.5, INK)
    p.rect(14, 14, 18, 21, PAPER)
    p.rect(14.8, 15, 17.2, 20, (.19, .43, .58))
    p.ring(18, 15.5, 2.5, .8, INK)


def carton(p):
    """A taped carton marked in felt pen, with the last strip torn short."""
    p.rect(1, 1, 23, 23, (.67, .45, .25))
    p.rect(8, 1, 16, 23, (.84, .68, .45))
    p.rect(11.5, 1, 12.5, 23, (.59, .40, .25))
    p.poly(((4, 9), (21, 8), (20, 10), (21, 14), (3, 15), (4, 13)), FLAX)
    # One hesitant double stroke across the seam.
    p.poly(((7, 16), (8, 18), (17, 9), (16, 7)), INK)
    p.poly(((7, 9), (15, 16), (18, 17), (10, 8), (8, 7)), INK)
    for x in (16, 17.5, 20):
        p.rect(x, 5, x+.85, 8, LEATHER)


def freight(place, on):
    """All six faces use the same bottom-left 24 texels, in any orientation."""
    draw, metal = {"hotel": (trunk, BRASS), "wheel": (planter, (.84, .39, .12)),
                   "station": (parcel, FIR), "kernel": (carton, (.31, .29, .29))}[place]
    p = Pic(INK)
    draw(p)
    for x in (1, 18):
        for y in (1, 18):
            p.rect(x-1, y-1, x+6, y+6, INK)
            p.rect(x, y, x+5, y+5, TEAL if on else metal)
            p.disc(x+2.5, y+2.5, 1.4, (.81, 1., .90) if on else INK)
            if not on:
                p.disc(x+2.5, y+2.5, .72, FLAX)
    return p.out(.015)


def medallion(p, x, y, radius, color):
    """The hotel repeats its clasp shape on the carpet and the lift floor."""
    p.poly(((x-radius, y), (x, y+radius), (x+radius, y), (x, y-radius)), color)


def floor_button(place, on):
    """Keep the first plate's contact ring legible around four different inserts."""
    edge = {"hotel": LEATHER, "wheel": MINT, "station": FIR, "kernel": STEEL}[place]
    # Recess the rim in shadow so mint enamel cannot wash out the lamps.
    p = Pic(tuple(c*.44 for c in edge) if on else edge)
    for x in (3, 29):
        for y in (3, 29):
            # A centred 75 cm box hides almost the entire circular contact.
            # Carry the light around the four exposed corners of the plate.
            if on:
                u, v = (0 if x < 16 else 30), (0 if y < 16 else 30)
                p.rect(x-3, v, x+3, v+2, TEAL)
                p.rect(u, y-3, u+2, y+3, TEAL)
            p.disc(x, y, 1.7, INK)
            p.disc(x, y, 1, BRASS if place == "hotel" else PAPER)
    contact_ring(p, on)
    if place == "hotel":
        # A square of pile on the brass pan, with a little gold fringe.
        p.disc(16, 16, 10.5, BRASS)
        p.rect(9, 9, 23, 23, CLARET)
        for y in (9, 22):
            p.rect(11, y, 21, y+1, FLAX)
        medallion(p, 16, 16, 5, BRASS)
        medallion(p, 16, 16, 3, CLARET)
        p.disc(16, 16, 1.4, PAPER)
    elif place == "wheel":
        # Three spokes of a valve in the mint enamel.
        p.disc(16, 16, 10.4, FIR)
        p.ring(16, 16, 9, 2.3, MINT)
        for i in range(3):
            a = math.radians(90+120*i)
            c, s = math.cos(a), math.sin(a)
            p.poly([(16+r*c-w*s, 16+r*s+w*c) for r, w in
                    ((0, -1.4), (8, -1.4), (8, 1.4), (0, 1.4))], MINT)
        p.disc(16, 16, 3.7, INK)
        p.disc(16, 16, 2.5, TEAL if on else AMBER)
    elif place == "station":
        # The needle of the parcel scale swings across as the weight comes on.
        p.disc(16, 16, 10.4, PAPER)
        for i in range(9):
            a = math.radians(i*22.5)
            c, s = math.cos(a), math.sin(a)
            r = 6 if i%2 == 0 else 7.5
            p.poly([(16+d*c-w*s, 16+d*s+w*c) for d, w in
                    ((r, -.8), (10, -.8), (10, .8), (r, .8))], INK)
        p.poly(((14, 13), (22 if on else 10, 20), (18, 13)), (.84, .15, .13))
        p.disc(16, 13, 2.4, INK)
        p.disc(16, 13, 1.2, BRASS)
    else:
        p.disc(16, 16, 10.5, STEEL)
        p.disc(16, 16, 9.4, (.20, .19, .23))
        for y, w in ((10, 4), (13, 7), (16, 8), (19, 7), (22, 4)):
            p.rect(16-w, y-1, 16+w, y+1, INK)
            p.rect(16-w, y, 16+w, y+1, (.40, .40, .41))
    return p.out(.012)


def platform(place):
    """A pair of yellow chevrons on each tread, with a shared safety stripe."""
    ground = {"hotel": LEATHER, "wheel": FIR, "station": (.18, .26, .30), "kernel": INK}[place]
    p = Pic(ground)
    if place == "hotel":
        # Quartered parquet and the lozenge of the bellboy's brass buttons.
        for i in range(4):
            for j in range(4):
                x, y = 4+6*i, 4+6*j
                p.rect(x, y, x+6, y+6, (.57, .30, .15) if (i+j)%2 else (.67, .41, .21))
        for r, color in ((11, LEATHER), (9, BRASS), (7, CLARET), (3, BRASS)):
            medallion(p, 16, 16, r, color)
    elif place == "wheel":
        p.rect(4, 4, 28, 28, (.36, .58, .52))
        for x in range(7, 28, 6):
            for y in range(7, 28, 6):
                p.disc(x, y, 2, FIR)
                p.disc(x, y, 1.5, MINT)
    elif place == "station":
        for i in range(4):
            x = 4+i*6
            p.rect(x, 4, x+5.4, 28, (.51, .35, .24) if i%2 else (.62, .43, .27))
            p.rect(x+1, 7+i, x+2, 19+i, (.53, .33, .20))
        for y in (7, 22):
            p.rect(2, y, 30, y+3, FIR)
            for x in (6, 26):
                p.disc(x, y+1.5, 1.1, (.64, .72, .70))
    else:
        p.rect(4, 4, 28, 28, STEEL)
        for x in (6, 17):
            for y in range(7, 27, 4):
                p.rect(x, y, x+9, y+2, INK)
    for s in (-1, 1):
        for x in (3, 29):
            p.disc(x, 16+13*s, 1.5, INK)
            p.disc(x, 16+13*s, .8, PAPER)
        for w, color in ((7, INK), (5, AMBER)):
            p.poly([(16+x*w/5, 16+s*(y+(w-5)*dy/2)) for x, y, dy in
                    ((-5, 9, -1), (0, 12, -1), (5, 9, -1),
                     (5, 12, 1), (0, 15, 1), (-5, 12, 1))], color)
    p.rect(0, 0, 32, 1, AMBER)
    p.rect(0, 0, 1, 32, AMBER)
    return p.out(.02)


# On the 35 cm dice the renderer's density limit leaves about 22 of the
# requested 24 texels in view. Cut the figures well inside that margin.
WORDS = ("0", "1", "42", "139", "-1")


def inscription(p, text, color):
    """A broad chisel for single digits and a condensed cut for the long word."""
    if text == "0":
        p.poly(((5, 6), (8, 3), (15, 3), (18, 6), (18, 17), (15, 20),
                (8, 20), (5, 17)), color)
        p.poly(((9, 8), (10, 7), (13, 7), (14, 8), (14, 15), (13, 16),
                (10, 16), (9, 15)), (0, 0, 0))
    elif text in ("1", "-1"):
        x = 11 if text == "1" else 16
        if text == "-1":
            p.rect(2, 9, 9, 13, color)
        p.poly(((x-5, 14), (x-1, 19), (x+2, 19), (x+2, 7),
                (x+5, 7), (x+5, 4), (x-5, 4), (x-5, 7),
                (x-2, 7), (x-2, 14), (x-5, 11)), color)
    elif text == "42":
        p.rect(2, 8, 10, 11, color)
        p.rect(7, 4, 10, 19, color)
        p.poly(((2, 11), (4, 19), (7, 19), (5, 11)), color)
        p.poly(((12, 15), (12, 18), (13, 19), (19, 19), (21, 17), (21, 13),
                (15, 7), (21, 7), (21, 4), (12, 4), (12, 8),
                (18, 14), (18, 16), (15, 16), (15, 15)), color)
    else:
        # Three clear counters, including the two gaps to the left of the 3.
        p.poly(((2, 16), (4, 19), (6, 19), (6, 4), (4, 4), (4, 15), (2, 13)), color)
        for y in (4, 10, 16):
            p.rect(8, y, 13, y+3, color)
        p.rect(11, 5, 13, 18, color)
        p.rect(15, 10, 21, 19, color)
        p.rect(17, 12, 19, 17, (0, 0, 0))
        p.rect(19, 4, 21, 11, color)
        p.rect(15, 4, 20, 6, color)


def word(text, on):
    """Set the teal fill into a dark channel. The game lights active faces at full shade."""
    p = Pic((0, 0, 0))
    inscription(p, text, (1, 1, 1))
    cut = p.out()[..., :1] / .94
    # A stone lip on each side of a groove, even where a line is only two
    # texels wide. The rim darkens as the light comes on inside it.
    rim = np.maximum.reduce([np.roll(cut, d, a) for d in (-1, 1) for a in (0, 1)])
    p = Pic((.50, .57, .58))
    p.poly(((1, 3), (3, 1), (20, 1), (22, 3), (22, 20), (20, 22), (3, 22), (1, 20)),
           (.80, .84, .83) if on else (.88, .89, .86))
    p.rect(8, 1, 15, 2, TEAL if on else (.60, .66, .65))
    stone = p.out(.017)
    edge = (.04, .24, .22) if on else (.60, .62, .59)
    stone += rim * (edge - stone)
    return stone * (1-cut) + cut * (TEAL if on else (.07, .10, .12))


# The two yellow slips have the same handwriting. The one on the pedestal
# needs a smaller printing so the renderer can fit it onto a 22 cm square.
def reminder():
    """One quick, slightly uphill 'back in 5' in blue-black ballpoint."""
    p = Pic((.94, .85, .35))
    p.rect(0, 25, 28, 28, (.86, .72, .25))
    p.poly(((22, 0), (28, 6), (28, 0)), (.76, .53, .16))
    p.poly(((22, 0), (22, 6), (28, 6)), (.94, .91, .62))
    pen = (.10, .13, .20)
    for stroke in (
        ((4, 24), (3, 15), (6, 15), (7, 16), (7, 20), (5, 20), (3, 18)),
        ((13, 20), (10, 20), (9, 17), (9, 15), (11, 15), (13, 18)),
        ((13, 21), (13, 15)),
        ((19, 20), (18, 21), (16, 20), (15, 17), (16, 15), (19, 16)),
        ((22, 24), (21, 15)),
        ((26, 21), (21, 18), (25, 15)),
        ((5, 9), (4, 4)),
        ((9, 10), (8, 4), (9, 8), (11, 10), (12, 9), (12, 4)),
        ((22, 12), (17, 12), (16, 8), (19, 9), (21, 8), (20, 5), (17, 4), (15, 5)),
    ):
        p.line(pen, 1.65, *stroke)
    p.disc(5.4, 11.7, 1, pen)
    return p.out()


def folded_reminder():
    """Average each two by two patch of ink into the miniature slip."""
    small = reminder().reshape(16, 2, 16, 2, 3).mean((1, 3))
    return np.pad(small, ((0, 16), (0, 16), (0, 0)), mode="edge")


def rail_ticket():
    """Thick coloured stock with a detachable stub and two punch holes."""
    p = Pic((.93, .68, .38))
    for y in (0, 11):
        p.rect(0, y, 12, y+1, CLARET)
    p.rect(8, 1, 12, 11, (.75, .31, .18))
    for y in (2, 5, 8):
        p.rect(8, y, 8.7, y+1.6, FLAX)
    p.rect(1, 8, 7, 9.5, LEATHER)
    p.rect(1, 6, 5, 7, LEATHER)
    for x, y in ((2.5, 3.5), (10, 7.5)):
        p.disc(x, y, 1.8, FLAX)
        p.disc(x, y, 1.35, INK)
    return p.out()


def postage():
    """A serrated paper edge around the summit poster, cancelled in black."""
    p = Pic(PAPER)
    for d in range(1, 14, 3):
        for e in (0, 14):
            p.disc(d, e, .9, LEATHER)
            p.disc(e, d, .9, LEATHER)
    p.rect(2, 2, 12, 12, (.15, .47, .71))
    p.disc(9, 10, 1.6, BRASS)
    p.poly(((2, 4), (6, 10), (11, 4)), PAPER)
    p.poly(((6, 10), (7, 6), (9, 4), (11, 4)), (.48, .71, .78))
    p.rect(2, 2, 12, 4, CLARET)
    p.ring(12, 4, 4.5, 1.1, INK)
    p.line(INK, .95, (1, 5), (8, 6))
    return p.out()


def seed_packet():
    """An orange-red tomato with a fresh calyx on pale paper."""
    p = Pic(PAPER)
    p.rect(0, 10, 12, 12, FIR)
    p.rect(0, 0, 12, 1.5, FIR)
    p.disc(6, 5.6, 3.8, (.87, .15, .08))
    p.disc(4.5, 6.3, 1, FLAX)
    p.poly(((3, 9), (5, 8), (7, 10), (7, 8), (10, 9), (6, 6)), FIR)
    return p.out()


def cloak_number():
    """A number in ivory enamel under the eyelet of a cloakroom check."""
    p = Pic(CLARET)
    p.rect(1, 1, 11, 11, (.74, .18, .12))
    p.line(PAPER, 1.5, (2.2, 7.5), (4, 9), (4, 3))
    p.line(PAPER, 1.5, (2.5, 3), (5.5, 3))
    p.line(PAPER, 1.5, (7, 9), (10, 9), (8, 3))
    return p.out()


def platform_number():
    """An enamel 2 with the same clipped corners as the station's lettering."""
    p = Pic(INK)
    p.rect(1, 1, 31, 31, PAPER)
    p.rect(2, 2, 30, 30, (.12, .25, .32))
    p.line(PAPER, 4, (9, 21), (13, 26), (19, 26), (23, 22), (23, 19),
           (9, 8), (9, 6), (23, 6))
    return p.out()


def hush(side):
    """Two halves of the note on the cot, sharing a continuous baseline."""
    import font
    p = Pic(PAPER)
    for y, text in ((24, "low priority."), (14, "please do"), (4, "not wake")):
        x = 32 - 32*side - 2.35*len(text)
        for ch in text:
            for line in font.GLYPHS.get(ch, ()):
                path = font.points(line.lstrip("-"))
                p.line(INK if y < 24 else CLARET, 1.13, *((x+u*.59+1, y+v*.68) for u, v in path))
            x += 4.7
    return p.out()


def ledger_tile(row, column):
    """A quarter of the chalk slate, using the same hand as the kernel walls."""
    import font
    ground, rule = (.11, .20, .20), (.24, .34, .31)
    p = Pic(ground)
    p.rect(0 if column else 27, 0, 1 if column else 28, 28, rule)
    values = ("1", "0", "139", "42", "0", "")
    for j in range(3):
        index = 3*row+j
        y = (2-j)*28/3
        if index:
            p.rect(0, y+8.94, 28, y+9.34, rule)
        text = values[index] if column else str(12+index)
        for i, ch in enumerate(text):
            cx = (6.5 if column else 10) + i*7.6
            for path, width in font.pen_paths(ch, "kernel"):
                p.line((.94, .96, .92), width*.59, *((cx+(u-16)*.43, y+1.64+(v-7)*.35) for u, v in path))
    # A blunt chalk edge survives the room's dithering from the far doorway.
    return np.clip((p.out()-.46)*1.45+.46, ground, .94)


def inventory_number(n):
    """Ink on a square paper tag tied to a box on the cart."""
    import font
    p = Pic(PAPER)
    for i, ch in enumerate(str(n)):
        for path, width in font.pen_paths(ch, "station"):
            p.line(INK, width*.55, *((3.2+i*5.4+(u-16)*.42, 2.45+(v-7)*.4) for u, v in path))
    return p.out()


# IDLE draws in wax on the back of old blue work cards.
def likeness(attempt):
    """The visitor as remembered with a third leg, long rabbit ears or wings."""
    p = Pic((.10, .23, .27))
    wax, chalk, ochre = (.91, .80, .57), (.97, .96, .82), (.97, .65, .24)
    p.line(ochre, .85, (2, 3), (13, 2), (29, 3.5))
    for x in ((10, 16, 22) if attempt == 0 else (12, 20)):
        p.line(chalk, 2.2, (16+(x-16)*.65, 12), (x, 6), (x, 3), (x+2, 3.2))
        p.disc(x, 6, 1, ochre)
    for sign in (-1, 1):
        x = 16 + sign*5
        if attempt == 2:
            p.poly([(x, 16), (x+9*sign, 23), (x+7*sign, 15), (x, 12)], wax)
            p.line(ochre, 1, (x+sign, 14), (x+8*sign, 20))
        elif attempt == 1:
            p.line(wax, 2.5, (x-sign*2, 24), (x+sign*2, 30))
        p.line(chalk, 2.1, (x, 17), (x+2*sign, 13), (x+5*sign, 14+4*sign))
        p.disc(x+5*sign, 14+4*sign, 1.7, wax)
    p.poly([(11, 18), (21, 18.5), (20, 10), (12, 10.5)], chalk)
    p.poly([(10, 26), (21, 27-attempt), (22, 19.5), (10, 20)], chalk)
    p.line(DARK, 3, (12, 23), (20, 22.5))
    p.line(TEAL, 1.65, (12, 23), (19, 22.6))
    p.line(ochre, 1, (11, 14), (20, 13.5))
    p.line(TEAL, 1.8, (10, 19.2), (21, 19), (25, 7), (28, 6))
    return p.out()


def wind_wool():
    """Several overlapping bundles of strands wrap across a dark teal core."""
    p = Pic((.02, .33, .32))
    for a in (-16, 0, 14, 28):
        for i in range(7):
            x = a+2*i
            tint = (.13, .73, .65) if i%2 else (.22, .85, .73)
            p.line(tint, 1.6, (x+6, -2), (x, 16), (x+6, 34))
    for i in range(9):
        y = 2.2*i
        tint = (.08, .49, .48) if i%2 else (.20, .81, .73)
        p.line(tint, 2.25, (-2, y-5), (12, y+1), (22, y+8), (35, y+21))
    return p.out()


def tally():
    """Fourth stroke, fifth stroke, flower. The pattern eats up the counting."""
    p = Pic((.32, .17, .11))
    sand, gold = (.88, .61, .34), (.98, .79, .42)
    for row in range(4):
        for col in range(4):
            x, y = 4+8*col, 28-8*row
            if row + col < 3:
                for k in range(4):
                    p.line(sand, .88, (x-2.5+1.5*k, y-2.6), (x-2+1.5*k, y+2.3))
                p.line(gold, 1, (x-3.3, y-1.6), (x+3, y+1.9))
            else:
                w = 1.75 if row+col == 3 else 3
                for u, v in ((w, 2.9), (w, -2.9), (0, 3), (3, 0)):
                    p.line(sand if v*u else TEAL, 1, (x-u, y-v), (x+u, y+v))
                p.disc(x, y, 1.15, gold)
    return p.out()


def jigsaw():
    """An unprinted puzzle, right down to the socket of the last piece."""
    p = Pic((.10, .62, .55))
    cut = (.035, .25, .25)
    for y in (8, 16, 24):
        p.line(cut, 1, (0, y), (32, y))
        p.line(cut, 1, (y, 0), (y, 32))
        for x in (4, 12, 20, 28):
            shift = 1.4 if (x+y) % 16 == 4 else -1.4
            p.ring(x, y+shift, 1.85, .92, cut)
            p.ring(y-shift, x, 1.85, .92, cut)
    wood = (.34, .20, .10)
    p.rect(16, 16, 24, 24, wood)
    p.disc(20, 15, 1.6, wood)
    p.disc(25, 20, 1.6, wood)
    return p.out()


def rag_rug():
    """A field of little shuttles, with the same five-stroke flowers as the wall."""
    p = Pic((.07, .23, .24))
    for x in range(0, 32, 2):
        p.line((.42, .26, .18), .6, (x, 0), (x, 32))
    gold, red, jade = (.93, .66, .26), (.71, .26, .14), (.10, .68, .56)
    for i, tint in ((1.5, gold), (3, red), (5, jade)):
        p.line(tint, 1.3, (i, i), (32-i, i), (32-i, 32-i), (i, 32-i), (i, i))
    p.poly([(6, 16), (16, 26), (26, 16), (16, 6)], red)
    for u, v in ((5, 5), (5, -5), (0, 8), (7, 0)):
        p.line(gold, 1.55, (16-u, 16-v), (16+u, 16+v))
    p.disc(16, 16, 3, jade)
    return p.out()


def paper_lamp(dye):
    """Light through pleated paper. A brass rim and four-point cutout on each face."""
    p = Pic(dye)
    for x in range(32):
        mix = math.sin(math.pi*(x+.5)/32)**2
        for y in range(2, 30):
            halo = mix * math.sin(math.pi*(y-2)/28)
            fold = .86 if y%4 == 1 else 1
            p.rect(x, y, x+1, y+1, tuple(fold*(c*(.63+.37*mix)+.72*(1-c)*halo) for c in dye))
    for y in (0, 30):
        p.rect(0, y, 32, y+2, (.42, .20, .12))
        p.rect(2, y, 30, y+1, (1, .69, .28))
    p.poly([(16, 5), (18, 14), (26, 16), (18, 18), (16, 27),
            (14, 18), (6, 16), (14, 14)], (1, 1, .87))
    return p.out()


def again_diagram(step):
    """Three chalk panels over the waiting glass. The line is broken by the drop."""
    p = Pic((.072, .127, .14))
    chalk, gold, signal = (.86, .85, .71), (1, .61, .18), (.24, .87, .71)
    if step == 0:
        # A high lip, a small visitor with a dark visor, then empty air.
        p.line(chalk, 2, (3, 28), (3, 17), (12, 17), (12, 4), (29, 4))
        p.rect(14, 23, 22, 29, chalk)
        p.rect(17, 24, 22, 27, DARK)
        p.rect(15, 18, 21, 22, chalk)
        p.rect(14, 15, 17, 19, chalk)
        p.rect(19, 15, 22, 19, chalk)
        p.line(gold, 2.6, (26, 23), (26, 10))
        p.line(gold, 2.6, (22, 14), (26, 9), (30, 14))
    elif step == 1:
        # The amber press and a key the same shape as the one on the post.
        p.line(gold, 3, (12, 29), (12, 22))
        p.line(gold, 3, (7, 25), (12, 20), (17, 25))
        p.rect(4, 14, 20, 17, chalk)
        p.rect(6, 10, 18, 13, gold)
        p.rect(9, 4, 15, 10, chalk)
        p.rect(5, 3, 19, 5, chalk)
        p.line(signal, 2.5, (22, 12), (30, 12))
        p.line(signal, 2.5, (26, 16), (30, 12), (26, 8))
    else:
        p.line(chalk, 2, (4, 4), (4, 27), (28, 27), (28, 4))
        p.rect(5, 4, 10, 25, (.32, .43, .43))
        p.rect(22, 4, 27, 25, (.32, .43, .43))
        p.rect(12, 23, 20, 26, signal)
        for d in (-1, 1):
            p.line(chalk, 2.5, (16+3*d, 14), (16+11*d, 14))
            p.line(chalk, 2.5, (16+7*d, 18), (16+11*d, 14), (16+7*d, 10))
    return p.out()


LIT = [
    ("cube", 24, [cube(0)]), ("cube_on", 24, [cube(1)]), ("prism", 24, [prism(0)]), ("prism_front", 24, [prism(1)]),
    ("door", 0, [door(0)]), ("door_edge", 0, [door(1)]),
    ("hotel_door", 0, [panel_door((0.42, 0.24, 0.13), (0.85, 0.66, 0.30), 0)]), ("hotel_door_edge", 0, [panel_door((0.42, 0.24, 0.13), (0.85, 0.66, 0.30), 1)]),
    ("wheel_door", 0, [hatch(0)]), ("wheel_door_edge", 0, [hatch(1)]),
    ("station_door", 0, [iron_door(0)]), ("station_door_edge", 0, [iron_door(1)]),
    ("kernel_door", 0, [steel_door(0)]), ("kernel_door_edge", 0, [steel_door(1)]),
    ("plate", 32, [button(0)]), ("plate_on", 32, [button(1)]),
    ("metal", 0, [metal()]), ("lift", 0, [lift()]),
    ("emitter", 24, [eyepiece((0.75, 0.12, 0.10), (1.0, 0.75, 0.6))]),
    ("receiver", 24, [eyepiece((0.16, 0.20, 0.22), (0.24, 0.30, 0.32))]), ("receiver_on", 24, [eyepiece((0.10, 0.80, 0.62), (0.8, 1.0, 0.95))]),
    ("lamp", 24, [lamp(0)]), ("lamp_on", 24, [lamp(1)]),
    ("shell", 32, [shell()]), ("gem", 32, [gem(0)]), ("gem_tip", 32, [gem(1)]),
    ("pad", 32, [pad(f % 3) for f in range(4)]),
    ("wood", 0, [planks((0.46, 0.29, 0.16))]), ("pale_wood", 0, [planks((0.68, 0.54, 0.36), 4, 8)]),
    ("red_cloth", 0, [cloth((0.62, 0.10, 0.12))]), ("white_cloth", 0, [cloth((0.86, 0.86, 0.84))]), ("orange_cloth", 0, [cloth((0.90, 0.47, 0.14))]),
    ("leaves", 0, [leaves()]),
    ("dial", 32, [dial()]),
    ("patchwork", 0, [patchwork()]), ("grille", 12, [grille()]),
    ("gazette", 24, [gazette()]),
    ("keycaps", 15, [keycaps()]), ("month", 24, [month()]),
    ("canopy", 0, [canopy()]),
    *(("box_" + place + suffix, 24, [freight(place, on)])
      for place in PLACES for on, suffix in enumerate(("", "_on"))),
    *(("plate_" + place + suffix, 32, [floor_button(place, on)])
      for place in PLACES for on, suffix in enumerate(("", "_on"))),
    *(("lift_" + place, 0, [platform(place)]) for place in PLACES),
    *(("word_" + text.replace("-", "m") + suffix, 24, [word(text, on)])
      for text in WORDS for on, suffix in enumerate(("", "_on"))),
    ("art_ticket", 12, [rail_ticket()]), ("art_stamp", 14, [postage()]),
    ("art_seed", 12, [seed_packet()]), ("art_tag", 12, [cloak_number()]),
    ("art_note", 28, [reminder()]), ("art_note_small", 14, [folded_reminder()]),
    ("art_platform", 32, [platform_number()]),
    ("art_hush_left", 32, [hush(0)]), ("art_hush_right", 32, [hush(1)]),
    *(("art_ledger_%d%d" % (row, col), 28, [ledger_tile(row, col)]) for row in range(2) for col in range(2)),
    *(("art_inventory_%d" % n, 12, [inventory_number(n)]) for n in range(12, 17)),
    *(("idle_sketch_%d" % i, 32, [likeness(i)]) for i in range(3)),
    ("idle_tally", 32, [tally()]), ("idle_jigsaw", 32, [jigsaw()]),
    ("idle_rug", 32, [rag_rug()]), ("idle_wool", 32, [wind_wool()]),
]
SHINING = [
    ("field", 0, [field(f) for f in range(8)]), ("bus", 0, [bus(f) for f in range(8)]),
    ("film_teal", 32, [membrane(f, TEAL) for f in range(4)]), ("film_amber", 32, [membrane(f, AMBER) for f in range(4)]),
    ("film", 32, [membrane(f, (0.62, 0.66, 0.74)) for f in range(4)]),
    ("phosphor", 20, [phosphor()]),
    ("paper_teal", 32, [paper_lamp((.12, 1, .79))]),
    ("paper_rose", 32, [paper_lamp((1, .29, .26))]),
    ("paper_green", 32, [paper_lamp((.52, .95, .22))]),
    ("paper_ice", 32, [paper_lamp((.32, .72, 1))]),
    *(("again_"+scene, 32, [again_diagram(i)]) for i, scene in enumerate(("drop", "key", "door"))),
]


def numbers():
    """PIC_ number of the first picture of every name, and all pictures."""
    at, pics, fits = {}, [], []
    for name, fit, frames in LIT + SHINING:
        path = os.path.join(HERE, "art/things", name + ".png")
        if os.path.exists(path):
            im = np.asarray(Image.open(path).convert("RGB"), float)[::-1] / 255
            frames = [im[:, i:i + 32] for i in range(0, im.shape[1], 32)]
        at[name] = len(pics)
        pics += frames
        fits += [fit] * len(frames)
    return at, pics, fits


def main():
    """Write the RGB565 atlas and its matching picture indices together."""
    at, pics, fits = numbers()
    lit = at[SHINING[0][0]]
    q = [np.clip(np.floor(p * np.array((31, 63, 31)) + rng.random((32, 32, 1))), 0, (31, 63, 31)).astype(int) for p in pics]
    with open(os.path.join(HERE, "../data/things.dat"), "wb") as f:
        np.array([len(pics), lit] + fits, "<i4").tofile(f)
        for p in q:
            (p[..., 0] | p[..., 1] << 5 | p[..., 2] << 11).astype("<u2").tofile(f)
    with open(os.path.join(HERE, "../pics.h"), "w") as f:
        f.write("#ifndef CLEAVE_PICS_H\n#define CLEAVE_PICS_H\n\n/* Written by tools/gen_things.py: the pictures of data/things.dat. From\n"
                " * PIC_SHINING on they shine by themselves. */\n")
        for name, _, frames in LIT + SHINING:
            f.write(f"#define PIC_{name.upper()} {at[name]}" + (f"  /* and {len(frames) - 1} more */" if len(frames) > 1 else "") + "\n")
        f.write(f"#define PIC_SHINING {lit}\n#define PIC_COUNT {len(pics)}\n\n#endif\n")
    if len(sys.argv) > 1:
        cols = 16
        show = [p[::-1] for p in pics] + [np.zeros((32, 32, 3))] * (-len(pics) % cols)
        rows = [np.concatenate(show[i:i + cols], 1) for i in range(0, len(show), cols)]
        Image.fromarray((np.clip(np.concatenate(rows, 0), 0, 1) * 255).astype(np.uint8)).resize((cols * 80, len(rows) * 80), 0).save(sys.argv[1])
    print(len(pics), "pictures,", lit, "of them lit")


if __name__ == "__main__":
    main()
