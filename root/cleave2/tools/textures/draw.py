"""What the texture modules share: noise that tiles, seams, and shapes."""
import numpy as np

N = 64


def solid(rgb, n=N):
    return np.ones((n, n, 3)) * np.array(rgb, float)


def smooth_noise(cells, seed, n=N):
    """Tiling value noise in -1..1 with the given number of cells per side."""
    r = np.random.default_rng(seed)
    g = r.uniform(-1, 1, (cells, cells))
    t = np.arange(n) * cells / n
    i = t.astype(int)
    f = t - i
    f = f * f * (3 - 2 * f)
    j = (i + 1) % cells
    a = g[np.ix_(i, i)] * (1 - f)[None, :] + g[np.ix_(i, j)] * f[None, :]
    b = g[np.ix_(j, i)] * (1 - f)[None, :] + g[np.ix_(j, j)] * f[None, :]
    return a * (1 - f)[:, None] + b * f[:, None]


def cloud(cells, seed, n=N, octaves=3):
    """Smooth noise of several sizes, in about -1..1."""
    out, amp = np.zeros((n, n)), 1.0
    for k in range(octaves):
        out += amp * smooth_noise(min(cells << k, n // 2), seed * 7 + k, n)
        amp *= 0.5
    return out / 1.75


def grain(amount, seed, n=N):
    return np.random.default_rng(seed).normal(0, amount, (n, n))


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


def hexes(columns, rows, seed, spread, jitter=0.9, n=N):
    """Tiling hexagon mosaic: (cell brightness, distance to the nearest seam)."""
    r = np.random.default_rng(seed)
    pts, val = [], []
    for j in range(rows):
        for i in range(columns):
            pts.append(((i + 0.5 * (j & 1) + 0.25) * n / columns, (j + 0.5) * n / rows))
            val.append(r.uniform(-spread, spread))
    pts = np.array(pts) + r.uniform(-jitter, jitter, (len(pts), 2))
    y, x = np.mgrid[0:n, 0:n] + 0.5
    dx = np.abs(x[..., None] - pts[:, 0])
    dy = np.abs(y[..., None] - pts[:, 1])
    dx = np.minimum(dx, n - dx)
    dy = np.minimum(dy, n - dy)
    d = np.sqrt(dx * dx + dy * dy)
    order = np.sort(d, axis=-1)
    return np.array(val)[np.argmin(d, axis=-1)], order[..., 1] - order[..., 0]


def crack(img, x, y, angle, length, seed, dark=0.80):
    """A hairline that wanders over a tiling picture."""
    r = np.random.default_rng(seed)
    n = img.shape[0]
    for _ in range(length):
        img[int(y) % n, int(x) % n] *= dark
        img[int(y - 1) % n, int(x) % n] *= 1.03
        angle += r.normal(0, 0.35)
        x += np.cos(angle)
        y += np.sin(angle)
