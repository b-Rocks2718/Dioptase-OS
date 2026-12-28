#!/usr/bin/env python3
"""The small forms of the ground, data/grain.dat: for each GRAIN_* of cover.h a picture of 256 x 256 texels of 25 cm
that goes round at its edges, and the same at 128, 64 and 32 texels. A texel is a word: how it rises to the east and to
the north, its height, its tone, a signed byte each (relief.c). Ripples as the wind makes them, pebbles, cracks, rock,
weed, woven cloth, wood.

    python3 tools/grain.py            writes data/grain.dat
    python3 tools/grain.py OUT.png    and a sheet to look at"""
import os
import sys
import numpy as np

N = 256
HERE = os.path.dirname(os.path.abspath(__file__))
rng = np.random.default_rng(5)


def noise(cells_x, cells_y, seed):
    """Smooth noise of -1..1 with that many knots across; it goes round."""
    r = np.random.default_rng(seed)
    g = r.uniform(-1, 1, (cells_y, cells_x))
    y = np.arange(N) * cells_y / N
    x = np.arange(N) * cells_x / N
    j, i = y.astype(int), x.astype(int)
    fy, fx = y - j, x - i
    fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    a = g[j % cells_y][:, i % cells_x]
    b = g[j % cells_y][:, (i + 1) % cells_x]
    c = g[(j + 1) % cells_y][:, i % cells_x]
    d = g[(j + 1) % cells_y][:, (i + 1) % cells_x]
    fy, fx = fy[:, None], fx[None, :]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fractal(cells, octaves, seed):
    """Several noises on top of one another, each twice as fine and half as strong."""
    s, k = 0, 1.0
    for o in range(octaves):
        s = s + k * noise(cells << o, cells << o, seed + o)
        k *= 0.5
    return s


def nearest(points, seed):
    """Distance to the nearest and to the second nearest of some points strewn over the picture, and which it is."""
    r = np.random.default_rng(seed)
    p = r.uniform(0, N, (points, 2))
    y, x = np.mgrid[0:N, 0:N]
    d1 = np.full((N, N), 1e9)
    d2 = np.full((N, N), 1e9)
    who = np.zeros((N, N), int)
    for k, (py, px) in enumerate(p):
        dy = np.abs(y - py)
        dx = np.abs(x - px)
        d = np.hypot(np.minimum(dy, N - dy), np.minimum(dx, N - dx))
        closer = d < d1
        d2 = np.where(closer, d1, np.minimum(d2, d))
        who = np.where(closer, k, who)
        d1 = np.where(closer, d, d1)
    return d1, d2, who


def ripples():
    """Long low waves of sand across the wind, steep on one side, that fork and end."""
    y, x = np.mgrid[0:N, 0:N] / N
    bend = 0.030 * noise(4, 4, 11) + 0.012 * noise(9, 9, 12)
    phase = (y + bend) * 16 + 0.5 * noise(3, 6, 13)
    t = phase % 1.0
    wave = np.where(t < 0.68, t / 0.68, (1 - t) / 0.32)
    strength = 0.65 + 0.45 * noise(5, 5, 14)
    h = wave * strength * 0.42 + 0.07 * fractal(8, 4, 15)
    tone = (wave - 0.5) * 16 + 12 * fractal(16, 4, 17) + rng.normal(0, 7, (N, N))
    return h, tone


def pebbles():
    """Stones of several sizes, some of them light, some dark."""
    h = np.zeros((N, N))
    tone = np.zeros((N, N))
    for n, size, seed in ((70, 9, 21), (420, 4.6, 22), (1500, 2.4, 23)):
        d1, _, who = nearest(n, seed)
        r = size * (0.6 + 0.7 * np.random.default_rng(seed + 50).uniform(0, 1, n))[who]
        up = np.sqrt(np.clip(1 - (d1 / r) ** 2, 0, 1)) * r * 0.17
        colour = np.random.default_rng(seed + 90).uniform(-46, 40, n)[who]
        tone = np.where(up > h, colour, tone)
        h = np.maximum(h, up)
    return h, tone + rng.normal(0, 5, (N, N))


def cracks():
    """Plates of dried mud, a little bent up at their edges."""
    d1, d2, who = nearest(46, 31)
    edge = d2 - d1 + 1.6 * fractal(16, 3, 32)
    gap = np.clip(edge / 3.2, 0, 1)
    f1, f2, _ = nearest(330, 33)
    fine = np.clip((f2 - f1) / 1.6, 0, 1)
    h = gap * 0.55 + 0.25 * np.exp(-edge / 9) * gap + 0.07 * fine
    tone = (gap - 1) * 74 + (fine - 1) * 18 + np.random.default_rng(34).uniform(-12, 12, 46)[who] + 8 * fractal(8, 4, 35)
    return h, tone


def rock():
    """Layers and breaks."""
    a = 1 - np.abs(fractal(4, 6, 41))
    b = fractal(3, 6, 47)
    layers = (b * 4 + a * 1.4) % 1.0
    h = a * 1.6 + layers * 0.6 + 0.3 * fractal(24, 3, 53)
    return h, (layers - 0.5) * 34 + 30 * (a - 0.7) + rng.normal(0, 6, (N, N))


def weed():
    """Strands and bladders lying over one another."""
    y, x = np.mgrid[0:N, 0:N] / N
    h = np.zeros((N, N))
    tone = np.zeros((N, N))
    for k, (cx, cy) in enumerate(((7, 2), (-5, 3), (4, 5), (-8, 1), (3, -6))):
        w = np.sin(2 * np.pi * (cx * x + cy * y + 0.35 * noise(3 + k, 4, 60 + k)))
        strand = np.clip(w - 0.55, 0, 1) / 0.45
        up = strand * (0.8 + 0.4 * k)
        tone = np.where(up > h, 26 - 13 * k + 34 * (strand - 0.6), tone)
        h = np.maximum(h, up)
    d1, _, _ = nearest(260, 66)
    ball = np.sqrt(np.clip(1 - (d1 / 3.6) ** 2, 0, 1))
    return h + ball * 1.1, tone + ball * 34 + 10 * fractal(16, 3, 67)


def cloth():
    """Threads over and under one another: a loop is two metres wide."""
    y, x = np.mgrid[0:N, 0:N]
    a = np.sin(np.pi * x / 4)
    b = np.sin(np.pi * y / 4)
    over = ((x // 4 + y // 4) & 1) == 0
    h = np.where(over, np.abs(a) * (0.55 + 0.45 * np.abs(b)), np.abs(b) * (0.55 + 0.45 * np.abs(a))) * 0.62
    fuzz = fractal(32, 3, 71)
    return h + 0.12 * fuzz + 0.25 * noise(6, 6, 72), (h - 0.35) * 66 + 14 * fuzz


def wood():
    """Fibres along x, cracks, a knot or two."""
    f = 0.5 * noise(4, 64, 81) + 0.35 * noise(8, 128, 82) + 0.5 * noise(3, 20, 83)
    crack = np.clip(np.abs(noise(3, 26, 84)) * 9, 0, 1)
    return f * 0.55 + crack * 0.8, f * 40 + (crack - 1) * 62 + rng.normal(0, 4, (N, N))


def words(h, tone, size):
    """Pack a picture of heights in metres; its rises are those between neighbours on either side."""
    step = 0.25 * N / size
    e = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2 * step)
    n = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / (2 * step)
    b = lambda v: np.clip(np.round(v), -127, 127).astype(np.int64) & 255
    return (b(e * 128) << 24 | b(n * 128) << 16 | b(h * 64) << 8 | b(tone)).astype(np.uint32)


def main():
    none = (np.zeros((N, N)), np.zeros((N, N)))
    kinds = [none, ripples(), pebbles(), cracks(), rock(), weed(), cloth(), wood()]
    out = []
    for h, tone in kinds:
        h = h - h.mean()
        tone = tone - tone.mean()
        size = N
        while size >= 32:
            out.append(words(h, tone, size).ravel())
            h = (h[0::2, 0::2] + h[1::2, 0::2] + h[0::2, 1::2] + h[1::2, 1::2]) / 4
            tone = (tone[0::2, 0::2] + tone[1::2, 0::2] + tone[0::2, 1::2] + tone[1::2, 1::2]) / 4
            size //= 2
    path = os.path.join(HERE, "..", "data", "grain.dat")
    np.concatenate(out).astype("<u4").tofile(path)
    if len(sys.argv) > 1:
        from PIL import Image
        rows = []
        for h, tone in kinds[1:]:
            e = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 0.5
            n = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 0.5
            light = (0.55 - 0.6 * e - 0.45 * n) / np.sqrt(1 + e * e + n * n)
            rows.append(np.clip(128 * (0.45 + np.clip(light, 0, 1.2)) + tone, 0, 255))
        Image.fromarray(np.hstack(rows).astype(np.uint8)).save(sys.argv[1])


if __name__ == "__main__":
    main()
