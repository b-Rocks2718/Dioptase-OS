"""AFTER YOU. A fan of petals recurs in the carpets, the lamp and the ceiling.
Only the marble has a grid of light square slabs. Its brass corner ornaments
get larger as the seams get farther apart, all the way up to the ballroom.
"""
from functools import partial

import numpy as np
from .draw import N, cloud, grain, smooth_noise, solid

Y, X = np.mgrid[:N, :N]
GOLD = (0.85, 0.62, 0.29)


def veins(seed, n):
    """Fold several beds of mineral through the same softly broken diagonal."""
    y, x = np.mgrid[:n, :n]
    warp = cloud(4, seed, n) + 0.15 * cloud(14, seed + 1, n)
    phase = (x + 2 * y) / N + 0.55 * warp + seed * 0.3
    line = np.abs(np.sin(np.pi * phase))
    hair = np.abs(np.sin(np.pi * (phase * 2 - 0.2 + warp * 0.26)))
    return np.exp(-line * 7) + 0.4 * np.exp(-hair * 10) - warp * 0.45


def marble(v, side, lip):
    """A mitred line of brass and a lozenge at each corner of the larger slabs."""
    n = max(N, side)
    seed = 3100 + 40 * lip + 3 * v
    img = solid((0.932, 0.893, 0.81), n)
    img -= veins(seed, n)[..., None] * (0.105, 0.13, 0.145)
    img += cloud(3, seed + 2, n)[..., None] * 0.046
    y, x = np.mgrid[:n, :n] % side
    a, b = np.minimum(x, side - 1 - x), np.minimum(y, side - 1 - y)
    edge = np.minimum(a, b)
    img[edge < lip] *= 0.91
    img[edge == 0] = (0.55, 0.45, 0.36) if lip > 1 else (0.68, 0.60, 0.51)
    if lip >= 2:
        img[(a + b < lip * 3) & (edge > 0)] = (0.64, 0.43, 0.21)
    if lip >= 3:
        # A clipped corner and a *single* fine line inside the main joint.
        trim = np.minimum(edge, (a + b - 2 * lip) / 2)
        img[(trim >= lip + 1) & (trim < lip + 2)] = (0.77, 0.64, 0.44)
        gem = np.abs(a - 2 * lip) + np.abs(b - 2 * lip)
        img[gem <= lip] = (0.63, 0.43, 0.24)
        img[gem < lip - 1] = GOLD
    if lip >= 5:
        img[edge == 1] = (0.58, 0.47, 0.35)
        img[(edge == 3) | (edge == 12)] = (0.80, 0.69, 0.51)
    return img


def green(v):
    """Dark verde antico with an octagonal brass string and little corner stars."""
    img = solid((0.112, 0.305, 0.26))
    img += cloud(5, 3300 + v)[..., None] * (0.055, 0.12, 0.09)
    img += veins(3410 + 3 * v, N)[..., None] * (0.21, 0.18, 0.125)
    a, b = np.minimum(X, 63 - X), np.minimum(Y, 63 - Y)
    octagon = np.minimum(np.minimum(a, b), (a + b - 10) * 0.707)
    img[octagon < 4] *= 0.70
    img[(octagon >= 3) & (octagon < 5)] = GOLD
    img[(a + b * 2 < 9) | (b + a * 2 < 9)] = GOLD
    img[a + b < 3] = (0.132, 0.274, 0.192)
    return img


def walnut(v):
    """Bookmatched panels, narrow stiles, and a chair rail edged in brass."""
    a, b = np.abs(X % 32 - 15.5), np.abs(Y % 32 - 15.5)
    phase = a + 3.3 * np.cos((Y + v * 8) * np.pi / 32) + smooth_noise(5, 3500 + v)
    figure = np.cos(phase * 1.55) + 0.45 * np.sin(phase * 3.2)
    img = solid((0.478, 0.271, 0.169))
    img *= (1 + 0.064 * figure + 0.094 * cloud(4, 3520 + v))[..., None]
    edge = 15.5 - np.maximum(a, b)
    img[edge < 5] *= 0.68
    img[(edge == 3) | (edge == 6)] *= 1.37
    img[(edge == 2) | (edge == 4)] *= 0.73
    img[Y % 32 == 0] = (0.165, 0.082, 0.060)
    img[29:34] = (0.29, 0.14, 0.085)
    img[30:32] = (0.70, 0.44, 0.20)
    img[34] = (0.16, 0.073, 0.047)
    return img


def parquet(v):
    """Opposing runs of four-to-one oak blocks interlock across the repeat."""
    i, j = X // 8, Y // 8
    run = (i - j) % 8
    across = run < 4
    along = np.where(across, run * 8 + X % 8, (7 - run) * 8 + Y % 8)
    width = np.where(across, Y, X) % 8
    board = np.where(across, j, i + 8)
    tone = np.random.default_rng(3540 + v).uniform(-0.1, 0.1, 16)[board]
    tone += 0.052 * np.cos(width * 2.4 + np.sin(along * 0.24) + board)
    img = solid((0.69, 0.42, 0.213))
    img *= (1 + tone + np.where(across, 0.045, -0.045))[..., None]
    img[(width == 0) | (along == 0)] *= 0.68
    return img


def wallpaper(v):
    """Staggered stems with curling olive leaves and a little rose-coloured fan."""
    img = solid((0.805, 0.694, 0.507))
    y = (Y % 32) - 15.5
    x = np.abs((X + (Y // 32 % 2) * 16) % 32 - 15.5)
    outline = 8 + 6 * np.cos(y * np.pi / 16)
    img[np.abs(x - outline) < 1] = (0.694, 0.535, 0.34)
    olive = (0.472, 0.432, 0.245)
    img[(x < 1) & (y >= -12) & (y < 4)] = olive
    for root in (-12, -6):
        leaf = ((x - 4) / 4.4) ** 2 + ((y - root - x * 0.88) / 2.15) ** 2
        img[leaf < 1] = olive
    petal = ((x - 4) / 3.5) ** 2 + ((y - 3 - x * 0.82) / 2.7) ** 2
    img[(petal < 1) | (x / 3 + np.abs(y - 8) / 6 < 1)] = (0.659, 0.333, 0.246)
    img[(x + np.abs(y - 3)) < 3] = (0.835, 0.58, 0.275)
    return img


def sage(v):
    """A brushed plaster field for signs or for the spaces between pictures."""
    return solid((0.475, 0.61, 0.49)) + 0.045 * cloud(5, 3650 + v)[..., None]


def brass(v):
    """Fine straight brushing stays continuous across the joints of a lift door."""
    t = smooth_noise(6, 3680)
    stroke = grain(0.016, 3681)[:, 0]
    return solid((0.775, 0.539, 0.237)) + (0.04 * t + stroke[:, None])[..., None]


def curtain(v):
    """Vertical gathered velvet with a narrow gold cord in every fourth pleat."""
    phase = (X + 0.5) * (np.pi / 8) + 0.36 * smooth_noise(3, 3710)
    fold = 0.76 - 0.24 * np.cos(phase) - 0.055 * np.cos(2 * phase)
    img = solid((0.65, 0.114, 0.186)) * fold[..., None]
    img[:, 6:8] = (0.81, 0.51, 0.235)
    img[:, 10:11] = (0.61, 0.34, 0.16)
    return img


def ceiling(v):
    """Eight lobes of cast plaster set into an unbroken biscuit-coloured field."""
    x, y = X - 31.5, Y - 31.5
    r, a = np.hypot(x, y), np.arctan2(y, x)
    img = solid((0.838, 0.777, 0.662))
    lobe = np.hypot((r - 14) / 8, np.sin(4 * a) / 0.82)
    img[(lobe < 1) | (r < 5)] *= 1.08
    img[(np.abs(lobe - 1) < 0.17) | (np.abs(r - 24) < 1.1) | (np.abs(r - 5) < 1)] *= 0.81
    img[np.abs(r - 27.5) < 0.7] *= 0.89
    return img


def lamp(v):
    """Milk glass with a scalloped brass grille on a square of warm amber."""
    x, y = X - 31.5, Y - 31.5
    r, a = np.hypot(x, y), np.arctan2(y, x)
    img = solid((0.93, 0.68, 0.34))
    img[r < 28] = (0.98, 0.884, 0.689)
    scallop = 21 + 3 * np.cos(8 * a)
    brass = (0.581, 0.33, 0.145)
    img[(np.abs(r - 28) < 1.1) | (np.abs(r - scallop) < 1.05)] = brass
    img[(r > 19) & (r < 28) & (np.abs(np.cos(4 * a)) < 0.18)] = brass
    img[(np.abs(x) > 30) | (np.abs(y) > 30)] = brass
    return img


def braid(img, depth, along):
    """A chain of little gold lozenges between two bands of darker wool."""
    wine = (0.339, 0.063, 0.112)
    img[depth < 14] = wine
    img[(depth == 2) | (depth == 11) | (depth == 12)] = GOLD
    diamond = np.abs(depth - 6.5) + np.abs(along % 16 - 7.5) * 0.56
    img[diamond <= 4.5] = (0.732, 0.418, 0.192)
    img[diamond < 3] = wine
    img[diamond <= 1.5] = (0.926, 0.727, 0.366)


def rosette(img, x, y, size):
    """The hotel's eight-petal fan, woven into a stepped medallion."""
    r = np.hypot(x, y) / size
    a = np.arctan2(y, x)
    wave = np.cos(8 * a)
    rim = r - 0.125 * wave
    img[rim < 1.06] = (0.402, 0.062, 0.094)
    img[(rim > 0.87) & (rim < 0.99)] = GOLD
    img[rim < 0.77] = (0.69, 0.135, 0.139)
    petal = np.abs(np.sin(4 * a)) + np.abs(r - 0.50) * 2.6
    img[petal < 0.86] = (0.90, 0.574, 0.239)
    img[r < 0.255] = (0.37, 0.064, 0.118)
    img[r < 0.15] = (0.945, 0.745, 0.373)


def carpet(v):
    """A four metre square with an unmistakable centre, even seen in a drop."""
    n = 2 * N
    img = solid((0.677, 0.102, 0.142), n)
    y, x = np.abs(np.mgrid[:n, :n] - (n - 1) / 2)
    a, b = np.minimum(x, y), np.maximum(x, y)
    diamond = np.abs((x + y) % 24 - 12) + np.abs((x - y) % 24 - 12)
    img[diamond < 4.5] = (0.805, 0.22, 0.162)
    img[diamond < 2] = (0.91, 0.564, 0.241)
    # Fold a fan into each corner, with buds reaching along the sides.
    corner = np.hypot(49 - x, 49 - y)
    img[corner < 22] = (0.423, 0.074, 0.13)
    img[np.abs(corner - 22) < 1] = GOLD
    rosette(img, x - 49, y - 49, 17)
    sprig = np.abs(a - 17) + np.abs(b - 44)
    img[sprig < 5.5] = GOLD
    img[sprig < 2.5] = (0.54, 0.08, 0.113)
    rosette(img, x, y, 30)
    braid(img, (n - 1) / 2 - b, a)
    return img


def runner(v):
    """The side braid follows the corridor along the second surface axis."""
    img = solid((0.664, 0.092, 0.133))
    x = np.abs(X - 31.5)
    y = np.abs(Y - 31.5)
    rosette(img, x, y, 14)
    bud = x + (31.5 - y) * 0.78
    img[bud < 8] = (0.415, 0.062, 0.116)
    img[(bud >= 4) & (bud < 6)] = GOLD
    img[bud < 2] = GOLD
    braid(img, 31.5 - x, Y)
    return img


def canvas(v):
    """Linen under the two framed oils supplied as PNGs in tools/art."""
    return solid((0.72, 0.64, 0.50), 2 * N)


TEXTURES = {
    "hotel_fine": (1, 2, partial(marble, side=32, lip=1)),
    "hotel_plain": (1, 4, partial(marble, side=32, lip=2)),
    "hotel_coarse": (1, 4, partial(marble, side=64, lip=3)),
    "hotel_great": (2, 1, partial(marble, side=128, lip=5)),
    "hotel_green": (1, 4, green),
    "hotel_walnut": (1, 4, walnut),
    "hotel_parquet": (1, 1, parquet),
    "hotel_wallpaper": (1, 1, wallpaper),
    "hotel_sage": (1, 2, sage),
    "hotel_brass": (1, 1, brass),
    "hotel_curtain": (1, 1, curtain),
    "hotel_ceiling": (1, 1, ceiling),
    "hotel_carpet": (2, 1, carpet),
    "hotel_runner": (1, 1, runner),
    "hotel_lamp": (1, 1, lamp),
    "hotel_porter": (2, 1, canvas),
    "hotel_queue": (2, 1, canvas),
}
