"""Draws the wall materials and writes data/walls.dat.

Each material has four 64x64 texel variants covering 2x2 metres; the game picks
one per 2 m block of wall. File layout, little endian: int materials, int
variants, 4096 bytes of blue noise (the dither pattern baked into every lit
wall), then the variants as RGB565 half words, bottom row first.

    python3 tools/gentex.py [preview.png]
"""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
N = 64
rng = np.random.default_rng(20)


def blue_noise(n=N, sigma=1.5):
    """Void-and-cluster ranking of an n x n torus, as bytes 0..255."""
    d = np.minimum(np.arange(n), n - np.arange(n)).astype(float)
    kernel = np.exp(-(d[:, None] ** 2 + d[None, :] ** 2) / (2 * sigma * sigma))
    count = n * n
    pattern = np.zeros((n, n), bool)
    energy = np.zeros((n, n))

    def flip(y, x, sign):
        pattern[y, x] = sign > 0
        energy[:] += sign * np.roll(np.roll(kernel, y, 0), x, 1)

    first = count // 10
    for i in rng.permutation(count)[:first]:
        flip(i // n, i % n, 1)
    while True:
        tight = np.argmax(np.where(pattern, energy, -1))
        flip(tight // n, tight % n, -1)
        loose = np.argmin(np.where(pattern, 1e9, energy))
        flip(loose // n, loose % n, 1)
        if tight == loose:
            break
    rank = np.zeros((n, n), int)
    saved, saved_energy = pattern.copy(), energy.copy()
    for r in range(first - 1, -1, -1):
        i = np.argmax(np.where(pattern, energy, -1))
        rank[i // n, i % n] = r
        flip(i // n, i % n, -1)
    pattern[:], energy[:] = saved, saved_energy
    for r in range(first, count):
        i = np.argmin(np.where(pattern, 1e9, energy))
        rank[i // n, i % n] = r
        flip(i // n, i % n, 1)
    return (rank * 256 // count).astype(np.uint8)


def smooth_noise(cells, seed):
    """Tiling value noise in -1..1 with the given number of cells per side."""
    r = np.random.default_rng(seed)
    g = r.uniform(-1, 1, (cells, cells))
    t = np.arange(N) * cells / N
    i = t.astype(int)
    f = t - i
    f = f * f * (3 - 2 * f)
    j = (i + 1) % cells
    a = g[np.ix_(i, i)] * (1 - f)[None, :] + g[np.ix_(i, j)] * f[None, :]
    b = g[np.ix_(j, i)] * (1 - f)[None, :] + g[np.ix_(j, j)] * f[None, :]
    return a * (1 - f)[:, None] + b * f[:, None]


def grain(amount, seed):
    return np.random.default_rng(seed).normal(0, amount, (N, N))


def solid(rgb):
    return np.ones((N, N, 3)) * np.array(rgb, float)


def bevel(img, x0, y0, x1, y1, dark=0.62, light=1.05, sink=0.86):
    """Outline a panel: a dark seam, then a lit upper and shaded lower lip."""
    img[y0:y1, x0] *= dark
    img[y0:y1, x1 - 1] *= dark
    img[y0, x0:x1] *= dark
    img[y1 - 1, x0:x1] *= dark
    img[y1 - 2, x0 + 1:x1 - 1] *= light
    img[y0 + 1, x0 + 1:x1 - 1] *= sink
    img[y0 + 1:y1 - 1, x0 + 1] *= 0.97
    img[y0 + 1:y1 - 1, x1 - 2] *= 0.94


def ceramic(v):
    img = solid((0.90, 0.905, 0.895))
    img *= (1 + 0.018 * smooth_noise(4, 100 + v) + grain(0.007, 200 + v))[..., None]
    shade = np.linspace(-0.012, 0.012, N)[:, None, None]
    img *= 1 + shade
    if v == 0:
        bevel(img, 0, 0, 64, 64)
    elif v == 1:
        bevel(img, 0, 0, 32, 64)
        bevel(img, 32, 0, 64, 64)
        img[:, 32:] *= 0.985
    elif v == 2:
        bevel(img, 0, 0, 64, 32)
        bevel(img, 0, 32, 64, 64)
        img[:32] *= 0.985
    else:
        bevel(img, 0, 0, 64, 64)
        for y in (6, 57):
            for x in (6, 57):
                img[y - 1:y + 2, x - 1:x + 2] *= 0.80
                img[y, x] *= 0.75
    return img


def floor_tile(v):
    img = solid((0.71, 0.72, 0.715))
    img *= (1 + 0.03 * smooth_noise(8, 300 + v) + grain(0.02, 310 + v))[..., None]
    r = np.random.default_rng(320 + v)
    for _ in range(90):
        x, y = r.integers(0, N, 2)
        tint = [(0.50, 0.86, 0.74), (0.45, 0.47, 0.5), (0.95, 0.95, 0.93)][r.integers(0, 3)]
        img[y, x] = np.array(tint) * r.uniform(0.75, 1.0)
        if r.random() < 0.4:
            img[y, (x + 1) % N] = img[y, x]
    for y in (0, 32):
        for x in (0, 32):
            bevel(img, x, y, x + 32, y + 32, 0.78, 1.03, 0.95)
    return img


def hexes(columns, rows, seed, spread, jitter=0.9):
    """Tiling hexagon mosaic: (cell brightness, distance to the nearest seam)."""
    r = np.random.default_rng(seed)
    pts, val = [], []
    for j in range(rows):
        for i in range(columns):
            pts.append(((i + 0.5 * (j & 1) + 0.25) * N / columns, (j + 0.5) * N / rows))
            val.append(r.uniform(-spread, spread))
    pts = np.array(pts) + r.uniform(-jitter, jitter, (len(pts), 2))
    y, x = np.mgrid[0:N, 0:N] + 0.5
    dx = np.abs(x[..., None] - pts[:, 0])
    dy = np.abs(y[..., None] - pts[:, 1])
    dx = np.minimum(dx, N - dx)
    dy = np.minimum(dy, N - dy)
    d = np.sqrt(dx * dx + dy * dy)
    order = np.sort(d, axis=-1)
    return np.array(val)[np.argmin(d, axis=-1)], order[..., 1] - order[..., 0]


def basalt(v):
    """Ends of basalt columns, cut and polished: hexagons a metre wide."""
    val, seam = hexes(2, 2, 400 + v, 0.09, 0)
    img = solid((0.225, 0.237, 0.262))
    img *= (1 + val + 0.05 * smooth_noise(8, 410 + v) + grain(0.02, 420 + v))[..., None]
    up = np.roll(seam, -1, 0) < np.roll(seam, 1, 0)       # the lip that faces up
    img[(seam < 5) & up] *= 1.16
    img[(seam < 5) & ~up] *= 0.88
    img[seam < 2.2] *= 0.42
    return img


def steel(v):
    img = solid((0.41, 0.43, 0.455))
    streak = np.repeat(np.random.default_rng(500 + v).normal(0, 0.035, (N, 1)), N, 1)
    img *= (1 + streak + grain(0.012, 510 + v) + 0.03 * smooth_noise(4, 520 + v))[..., None]
    if v & 1:
        bevel(img, 0, 0, 64, 32, 0.5, 1.18, 0.8)
        bevel(img, 0, 32, 64, 64, 0.5, 1.18, 0.8)
    else:
        bevel(img, 0, 0, 64, 64, 0.5, 1.18, 0.8)
    for x in (4, 20, 43, 59):
        for y in (4, 59):
            img[y, x] *= 1.45
            img[y - 1, x] *= 0.6
    return img


def lamp(v, rgb):
    img = solid(rgb)
    for a in (0, 1, 62, 63):
        img[a] *= 0.72
        img[:, a] *= 0.72
    img[31:33] *= 0.90
    img[:, 31:33] *= 0.90
    return img


def crystal(v):
    val, seam = hexes(3, 4, 600 + v, 1.0)
    y, x = np.mgrid[0:N, 0:N] / N
    tilt = np.sin((x * (2 + v) + y * 3) * 2 * np.pi) * 0.25
    t = np.clip(0.45 + 0.35 * val + tilt * val, 0, 1)[..., None]
    lo, hi = np.array((0.02, 0.27, 0.24)), np.array((0.42, 0.99, 0.80))
    img = lo + (hi - lo) * t
    img[seam < 1.5] = np.array((0.62, 1.0, 0.88))
    return img


FONT = {
    "0": (7, 5, 5, 5, 7), "1": (2, 6, 2, 2, 7), "2": (7, 1, 7, 4, 7), "3": (7, 1, 3, 1, 7),
    "4": (5, 5, 7, 1, 1), "5": (7, 4, 7, 1, 7), "6": (7, 4, 7, 5, 7), "7": (7, 1, 1, 2, 2),
    "8": (7, 5, 7, 5, 7), "9": (7, 5, 7, 1, 7), "A": (2, 5, 7, 5, 5), "B": (6, 5, 6, 5, 6),
    "C": (7, 4, 4, 4, 7), "D": (6, 5, 5, 5, 6), "E": (7, 4, 6, 4, 7), "F": (7, 4, 6, 4, 4)}


def void(v):
    """The bottom of a pit: a dump of memory nobody ever mapped."""
    img = solid((0.012, 0.02, 0.035))
    r = np.random.default_rng(700 + v)
    for row in range(8):
        for col in range(16):
            if r.random() < 0.25:
                continue
            ch = FONT["0123456789ABCDEF"[r.integers(0, 16)]]
            level = r.uniform(0.08, 0.5) ** 1.3
            for j, bits in enumerate(ch):
                for i in range(3):
                    if bits >> (2 - i) & 1:
                        img[N - 1 - (row * 8 + 1 + j), col * 4 + i] = np.array((0.10, 0.75, 0.62)) * level
    return img


def hazard(v):
    y, x = np.mgrid[0:N, 0:N]
    stripe = ((x + y) // 16) & 1
    img = np.where(stripe[..., None] == 1, np.array((0.86, 0.60, 0.12)), np.array((0.13, 0.13, 0.14)))
    img = img * (1 + grain(0.03, 800 + v) + 0.08 * smooth_noise(8, 810 + v))[..., None]
    bevel(img, 0, 0, 64, 64, 0.6)
    return img


def grate(v):
    img = solid((0.05, 0.055, 0.06))
    for a in range(0, N, 8):
        img[a:a + 2] = (0.33, 0.35, 0.37)
    for a in range(0, N, 16):
        img[:, a:a + 2] = (0.42, 0.44, 0.46)
    img *= (1 + grain(0.04, 900 + v))[..., None]
    return img


def pipes(v):
    x = np.arange(N) % 16
    prof = np.where(x < 13, np.sin((x + 0.5) / 13 * np.pi) ** 0.7, 0.1)
    img = solid((0.42, 0.40, 0.37)) * (0.25 + 0.75 * prof)[None, :, None]
    for y in ((9 + 16 * v) % 64, (41 + 16 * v) % 64):
        img[y:y + 4] *= 1.25
        img[y] *= 0.6
    img *= (1 + grain(0.03, 950 + v))[..., None]
    return img


MATERIALS = [
    lambda v: solid((0.5, 0.0, 0.5)), ceramic, basalt, steel,
    lambda v: lamp(v, (0.99, 0.995, 1.0)), crystal, void, hazard, floor_tile,
    lambda v: lamp(v, (1.0, 0.80, 0.46)), grate, pipes,
]


def main():
    noise = blue_noise()
    shift = noise.astype(float) / 256
    images = [[np.clip(m(v), 0, 0.94) for v in range(4)] for m in MATERIALS]
    with open(os.path.join(HERE, "../data/walls.dat"), "wb") as f:
        np.array([len(MATERIALS), 4], "<i4").tofile(f)
        noise.tofile(f)
        for mat in images:
            for img in mat:
                q = np.floor(img * np.array((31, 63, 31)) + np.roll(shift, 17, 0)[..., None]).astype(int)
                q = np.clip(q, 0, (31, 63, 31))
                (q[..., 0] | q[..., 1] << 5 | q[..., 2] << 11).astype("<u2").tofile(f)
    if len(sys.argv) > 1:
        from PIL import Image
        sheet = np.concatenate([np.concatenate([np.tile(i[::-1], (1, 1, 1)) for i in mat], 1) for mat in images], 0)
        Image.fromarray((sheet * 255).astype(np.uint8)).resize((sheet.shape[1] * 2, sheet.shape[0] * 2), 0).save(sys.argv[1])


if __name__ == "__main__":
    main()
