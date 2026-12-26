"""Black glass under four stones. On the floor the same colours are tiny
witness marks inside the brass rings. The rest of the hall should fall away
until only the light, the people and their reflections remain.
"""
from functools import partial

import numpy as np

from .draw import N, cloud, solid

GEMS = ((0.125, 0.814, 0.738), (0.94, 0.487, 0.358),
        (0.464, 0.823, 0.297), (0.457, 0.701, 0.94))
BRASS = (0.853, 0.626, 0.297)


def glass(v):
    """Dust, scuffs and the occasional fine filament on otherwise unbroken glass."""
    rng = np.random.default_rng(187 + v)
    img = solid((0, 0, 0))
    for _ in range(46):
        x, y = rng.integers(0, N, 2)
        img[y, x] = (0.224, 0.253, 0.286)
    # A reflection leaves very little light for its own surface. Only
    # the long scrapes catch even one full step on the four-bit display.
    for _ in range(5):
        x, y = rng.integers(16, N - 16, 2)
        angle = rng.uniform(0, 2 * np.pi)
        k = np.arange(rng.integers(5, 17))
        i = x + np.rint(k * np.cos(angle)).astype(int)
        j = y + np.rint(k * np.sin(angle)).astype(int)
        img[j, i] = (0.42, 0.53, 0.66)
    if v == 1:
        k = np.arange(48)
        img[16+k//4, 6+k] = (0.83, 0.91, 0.94)
        img[17+k//4, 6+k] = (0.55, 0.69, 0.82)
    return img


def stone(v):
    """Long courses of near-black stone, cut across a faint bed of grey mica."""
    y, x = np.mgrid[:N, :N]
    img = solid((0.123, 0.134, 0.167))
    streak = cloud(4, 200 + v)[(y * 3 + x) % N, x]
    img += (0.06 * streak + 0.035 * cloud(6, 212 + v))[..., None]
    img[abs(streak + 0.27) < 0.035] *= 1.15
    img[(y % 32 == 0) | ((x + 32 * (y // 32)) % N == 0)] *= 0.4
    return img


def ashlar(v):
    """Tall blue slate slabs whose thinly dressed edges catch the light."""
    y, x = np.mgrid[:N, :N]
    s = cloud(4, 272+v)
    bed = cloud(5, 240+v)[(y+x//2) % N, x]
    img = solid((.262, .283, .319))
    img += (.044*s + .036*bed + .019*(x > 31))[..., None]
    img[(x % 32 == 0) | (y == 0)] *= .57
    img[(x % 32 == 31) | (y == 63)] *= 1.08
    return img


def fluted_glass(v, place):
    """A luminous shaft held inside a slim brass shoe, repeated every four metres."""
    y, x = np.mgrid[:N, :N]
    u = abs(x % 16 - 7.5)
    gem = np.array(GEMS[place])
    img = solid((.045, .055, .077))
    img[u < 7] = .38*gem
    img[u < 5] = .94*gem
    img[u < 2] = .75*gem + .23
    img[(u > 5) & (u < 6)] = .48*np.array(BRASS)
    # Brass collars align across all pier faces.
    img[y == 0] = np.array(BRASS)*.52
    img[y == 1] *= .45
    # One square medallion halfway up the doorway. The same course on
    # the gallery wall falls above the smaller doors (z=13).
    jade = inlay(v, place).reshape(16, 4, 16, 4, 3).mean(axis=(1, 3))
    img[16:32] = np.tile(jade, (1, 4, 1))
    return img


def device(x, y, place):
    """A basalt cell, a quatrefoil, two leaves and a sixfold ice crystal."""
    u, w = abs(x), abs(y)
    if place == 0:
        r = np.maximum(w, u * np.sqrt(0.75) + w * 0.5)
        return (abs(r - 10) < 1.6) | (r < 4.5)
    if place == 1:
        petal = np.hypot(np.maximum(u, w) - 7, np.minimum(u, w))
        return (abs(petal - 6) < 1.5) | (u + w < 3)
    if place == 2:
        leaf = ((u + y - 5) / 12)**2 + ((u - y - 6) / 5)**2
        return ((leaf < 1) & (abs(u - y - 6) > 1)) | ((u < 1.5) & (y > -14) & (y < 0))
    crystal = np.zeros_like(x, bool)
    for theta in np.arange(6) * np.pi / 3:
        along = x * np.sin(theta) + y * np.cos(theta)
        cross = abs(x * np.cos(theta) - y * np.sin(theta))
        stem = (along >= 0) & (along <= 15) & (cross < 1.2)
        crystal |= stem | ((cross <= 4.5) & (abs(along - 6 - cross) <= 1.3))
    return crystal


def inlay(v, place):
    """A single metre of coloured stone with a pale figure set in its centre."""
    y, x = np.mgrid[:N, :N] - 31.5
    rim = np.maximum(np.maximum(abs(x), abs(y)), (abs(x) + abs(y)) * 0.707)
    img = solid((0.036, 0.041, 0.057))
    gem = np.array(GEMS[place])
    img[rim < 30] = gem * 0.7
    img[rim < 28] = (0.129, 0.094, 0.072)
    field = rim < 26
    silk = cloud(4, 371 + place)
    tone = 0.67 + 0.3 * silk + 0.09 * (silk > 0)
    img[field] = tone[field, None] * gem
    img[(rim < 22) & (rim >= 20)] = gem * 0.37
    img[device(x, y, place)] = gem * 0.56 + 0.4
    return img


def line(v):
    """At sixteen texels per metre the four brass rings span the whole central aisle."""
    n = 4 * N
    y, x = np.mgrid[:n, :n]
    u, w = abs(x % N - 31.5), abs(y % 16 - 7.5)
    img = solid((0.019, 0.034, 0.051), n)
    r = np.hypot(u, w)
    # Wear from all four pairs of feet catches the warm light of the bob.
    warmth = np.exp(-((x-127.5)/94)**2) * (1.0-w/9)
    img += warmth[..., None] * (.39, .24, .095)
    img[(w < 1) & (r > 6)] = BRASS
    img[(r <= 7.5) & (r >= 5.5)] = BRASS
    mark = u + w <= 3
    img[mark] = np.array(GEMS)[x[mark] // N]
    return img


TEXTURES = {
    "hub_glass": (1, 4, glass),
    "hub_stone": (1, 4, stone),
    "hub_teal": (1, 1, partial(fluted_glass, place=0)),
    "hub_rose": (1, 1, partial(fluted_glass, place=1)),
    "hub_green": (1, 1, partial(fluted_glass, place=2)),
    "hub_ice": (1, 1, partial(fluted_glass, place=3)),
    "hub_line": (4, 1, line),
    "hub_ashlar": (1, 4, ashlar),
}
