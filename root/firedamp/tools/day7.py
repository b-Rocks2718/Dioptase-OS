#!/usr/bin/env python3
"""Paints data/7.day: what is seen through the openings of the last hall once the
sun is out again. It has the size and the place of the far view in 7.look: the
black disc there and the sun here are the same circle.

    python3 tools/day7.py [picture.png]

The file is 256 tones (look.h) and then VISTA_W x VISTA_H bytes. stratum7_dawn.c
puts it in the place of the other one."""
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pack import vista_palette  # noqa: E402

W, H = 512, 384
SUN = 147, 122, 33                   # middle and radius, as in stratum7_hall.c
HORIZON = 195
Y, X = np.mgrid[0:H, 0:W].astype(float)


def noise(seed, nx, ny, octaves=5, x=X, y=Y):
    """Smooth noise -1 .. 1 that repeats after W pixels, with nx x ny hills."""
    rng = np.random.default_rng(seed)
    total = np.zeros(x.shape)
    size, all_ = 1., 0.
    for _ in range(octaves):
        grid = rng.uniform(-1, 1, (int(ny) + 2, int(nx)))
        u, v = (x / W * nx) % nx, np.clip(y / H, 0, .9999) * ny
        i, j = u.astype(int), v.astype(int)
        fu, fv = u - i, v - j
        fu, fv = fu * fu * (3 - 2 * fu), fv * fv * (3 - 2 * fv)
        i2 = (i + 1) % int(nx)
        a = grid[j, i % int(nx)] * (1 - fu) + grid[j, i2] * fu
        b = grid[j + 1, i % int(nx)] * (1 - fu) + grid[j + 1, i2] * fu
        total += (a * (1 - fv) + b * fv) * size
        all_ += size
        size /= 2
        nx, ny = nx * 2, ny * 2
    return total / all_ * 1.8


def ramp(t, stops):
    """Colours along t, given at some places."""
    at = [s[0] for s in stops]
    return np.stack([np.interp(t, at, [s[1][k] for s in stops]) for k in range(3)], -1)


def step(lo, hi, v):
    t = np.clip((v - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def over(p, c, a):
    return p * (1 - a[..., None]) + np.asarray(c, float) * a[..., None]


def sky(y):
    """The air, by how far up it is."""
    dx = (X - SUN[0] + W / 2) % W - W / 2
    d = np.hypot(dx, y - SUN[1])
    p = ramp(y, [(0, (.055, .13, .36)), (50, (.13, .23, .50)), (100, (.34, .36, .58)), (140, (.72, .50, .52)),
                 (170, (1.05, .66, .42)), (HORIZON, (1.25, .86, .46))])
    # Around the sun it is brighter, and warmer farther away.
    p += np.exp(-d / 26)[..., None] * (1.7, 1.25, .62)
    p += np.exp(-d / 95)[..., None] * (.62, .34, .10)
    # Rays: as many as chance gives, wider farther out.
    a = np.arctan2(y - SUN[1], dx)
    rays = np.zeros(a.shape)
    for k, (n, s) in enumerate(((9, .5), (17, .35), (31, .2))):
        rays += s * np.sin(a * n + k * 2.1 + np.sin(a * 3 + k) * 1.5)
    p *= 1 + (step(.1, .9, rays) * np.exp(-d / 120) * .38)[..., None]
    return p, d


def clouds(p, d, y):
    """Bands that hang in it, lit from the sun: gold where they are thin, plum
    where they are thick, with a bright lower edge."""
    dx = (X - SUN[0] + W / 2) % W - W / 2
    for k, (seed, nx, ny, lo, hi, middle, tall) in enumerate(((3, 3, 26, .16, .66, 62, 44), (5, 4, 34, .08, .55, 104, 34), (8, 5, 44, .05, .5, 150, 26), (13, 6, 60, .1, .5, 178, 13))):
        warp = noise(seed + 50, 5, 9, 3) * 9
        n = noise(seed, nx, ny, 5, X + warp * 2, y + warp)
        under = noise(seed, nx, ny, 5, X + warp * 2, y + warp + 5)
        near = np.exp(-((y - middle) / tall) ** 2)
        a = step(lo, hi, n) * near
        b = step(lo, hi, under) * near
        light = np.exp(-np.abs(dx) / 150) * np.exp(-np.abs(y - SUN[1]) / 130)
        body = ramp(np.clip(a, 0, 1), [(0, (.98, .60, .40)), (.45, (.62, .33, .38)), (1, (.27, .19, .34))])
        body *= (.6 + 1.1 * light)[..., None]
        p = p * (1 - .86 * a[..., None]) + body * .86 * a[..., None]
        rim = np.clip(a - b, 0, 1)
        p += rim[..., None] * (1.5, .95, .45) * (.35 + 1.9 * light)[..., None]
    return p


def sun(p, d):
    disc = step(SUN[2] + 1, SUN[2] - 1, d)
    face = ramp(d, [(0, (5.5, 4.9, 3.6)), (24, (5., 4.1, 2.6)), (33, (3.7, 2.7, 1.3))])
    p = p * (1 - disc[..., None]) + face * disc[..., None]
    return p + (np.exp(-np.maximum(d - SUN[2], 0) / 5) * (1 - disc))[..., None] * (1.6, 1.15, .5)


def shore(p):
    """Hills behind hills, and on them what stands above every mine."""
    for k, (base, high, seed, c, haze) in enumerate(((186, 13, 21, (.62, .40, .42), .55), (190, 11, 22, (.36, .25, .34), .3), (194, 8, 23, (.17, .13, .22), .1))):
        top = base - high * (.5 + .5 * noise(seed, 6 + k * 3, 1, 4, X, Y * 0))
        # It opens where the sun's path comes in.
        gap = 1 - np.exp(-(((X - SUN[0] + W / 2) % W - W / 2) / 62) ** 2)
        top = HORIZON + 1 - (HORIZON + 1 - top) * gap
        a = step(top - .7, top + .7, Y) * (Y < HORIZON + .5)
        p = over(p, c, a)
    dark = np.zeros((H, W))

    def line(x0, y0, x1, y1, w=.9):
        t = np.clip(((X - x0) * (x1 - x0) + (Y - y0) * (y1 - y0)) / ((x1 - x0) ** 2 + (y1 - y0) ** 2 + 1e-9), 0, 1)
        far = np.hypot(X - x0 - t * (x1 - x0), Y - y0 - t * (y1 - y0))
        np.maximum(dark, step(w + .5, w - .5, far), dark)

    def frame(x, foot, h, way):
        top = foot - h
        line(x - 5, foot, x - 1.5, top)
        line(x + 5, foot, x + 1.5, top)
        line(x + way * 17, foot, x + way * 2, top + 2)
        for k in range(1, 4):
            y = foot - h * k / 4
            half = 5 - 3.5 * k / 4
            line(x - half, y, x + half, y, .5)
        far = np.hypot(X - x, Y - top - 1)
        np.maximum(dark, step(1.1, .2, np.abs(far - 5.4)), dark)
        line(x - 5, top + 1, x + 5, top + 1, .4)
        line(x, top - 4, x, top + 6, .4)
        line(x - 14 * way - 9, foot + 1, x - 14 * way + 9, foot + 1, 3.2)
        line(x - 14 * way - 9, foot - 3, x - 14 * way, foot - 8, 1.2)
        line(x - 14 * way, foot - 8, x - 14 * way + 9, foot - 3, 1.2)
        line(x - 14 * way + 6, foot - 4, x - 14 * way + 6, foot - 15, 1.)

    frame(236, 190, 34, 1)
    frame(292, 191, 26, -1)
    frame(42, 191, 30, 1)
    frame(398, 191, 30, 1)
    return over(p, (.075, .055, .105), dark * .94)


def sea():
    """The same upside down, drawn out by the waves, and the sun's way over it."""
    depth = np.maximum(Y - HORIZON, 0)
    wave = noise(41, 9, 90, 4, X, Y) * (1.5 + depth * .34)
    up = np.clip(HORIZON - depth * 1.12 + wave, 0, HORIZON - 1)
    p, d = sky(up)
    p = clouds(p, d, up)
    p *= (.80 - .34 * np.clip(depth / 150, 0, 1))[..., None]
    p *= np.array([.72, .80, .96])
    dx = (X - SUN[0] + W / 2) % W - W / 2
    # Crests that catch it: rare far from its way, everywhere on it.
    n = noise(43, 26, 200, 3, X, Y)
    path = np.exp(-(dx / (16 + depth * .42)) ** 2)
    crest = step(.62 - path * .75, .95 - path * .6, n)
    p += (crest * (.10 + 2.6 * path) * np.exp(-depth / 170))[..., None] * (1.55, 1.12, .55)
    trough = step(.1, .8, -n) * (1 - path)
    p *= (1 - .3 * trough)[..., None]
    # Mist on the line.
    return p + (np.exp(-depth / 5) * .5)[..., None] * (1.1, .8, .5)


def main():
    air, d = sky(Y)
    air = clouds(air, d, Y)
    air = sun(air, d)
    air = shore(air)
    p = np.where((Y > HORIZON)[..., None], sea(), air)
    # Bright enough for the brightest thing in the game, and nothing burnt out but the sun.
    p = np.clip(p * .80, 1 / 256, 6)
    index, tones = palette(p)
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, '..', 'data', '7.day'), 'wb') as f:
        f.write(struct.pack('<256I', *tones))
        f.write(index.astype(np.uint8).tobytes())
    if len(sys.argv) > 1:
        from PIL import Image
        t = np.array(tones)
        c = np.stack([t >> 20 & 1023, t >> 10 & 1023, t & 1023], -1) / 64. - 12
        v = 2 ** c
        v = 1 - np.exp(-v * 1.35)
        Image.fromarray((np.sqrt(v[index]) * 255).astype(np.uint8)).save(sys.argv[1])


def palette(p):
    """vista_palette takes light up to 1 only: the sun is brighter than that."""
    top = 6.
    index, tones = vista_palette(p / top)
    more = int(round(16 * np.log2(top))) * 4
    out = []
    for t in tones:
        r, g, b = (min((t >> s & 1023) + more, 1000) for s in (20, 10, 0))
        out.append(r << 20 | g << 10 | b)
    return index, out


main()
