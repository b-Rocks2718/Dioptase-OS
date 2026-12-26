"""One instant on a snowy platform. The porcelain has a cold blue edge where
the glaze is thick and little trees of ice at the joints. The same frost eats
into the warm panes. Save the strongest colours for iron, enamel and fire.
"""
from functools import partial

import numpy as np

from .draw import N, cloud, solid


def frost(side, seed):
    """Grow little firs of hoarfrost inward, branching off both sides of a stem."""
    rng = np.random.default_rng(seed)
    tree = np.zeros((side, side), bool)
    for _ in range(4):
        tree = np.rot90(tree)
        for _ in range(side // 8):
            x = rng.integers(3, side - 3)
            length = rng.integers(side // 9 + 2, side // 4 + 3)
            slope = rng.uniform(-0.85, 0.85)
            for y in range(length):
                u = int(x + y * slope)
                if not 1 <= u < side - 1:
                    break
                tree[y, u] = True
                if y % 3 == 1:
                    for k in range(1, (length - y) // 3 + 1):
                        if u - k >= 0 and u + k < side:
                            tree[y + k, u - k] = tree[y + k, u + k] = True
    return tree


def porcelain(v, grade):
    """One square per cut. Wider rebates and a diamond stamp distinguish the big sizes."""
    side = (32, 32, 64, 128)[grade]
    n = max(N, side)
    img = solid((0.848, 0.894, 0.914), n)
    y, x = np.mgrid[:side, :side]
    u, w = np.minimum(x, side - 1 - x), np.minimum(y, side - 1 - y)
    d = np.minimum(u, w)
    rim = (2, 3, 5, 9)[grade]
    for j in range(0, n, side):
        for i in range(0, n, side):
            seed = 800 + v * 4 + 2 * (j // side) + i // side
            face = img[j:j + side, i:i + side]
            face += 0.022 * cloud(3, seed, side)[..., None]
            # The opaque fringe stands out against pooled blue glaze.
            rime = (d - rim) / rim - 1.6 * cloud(6, seed + 80, side)
            face[rime < 0.6] = (0.76, 0.845, 0.89)
            face[rime < 0] = (0.88, 0.922, 0.94)
            tree = frost(side, seed)
            # The film between ice needles is still transparent.
            wet = np.roll(tree, 1, 0) | np.roll(tree, -1, 1)
            face[wet] = (0.695, 0.8, 0.864)
            face[tree] = (0.94, 0.94, 0.94)
            face[d < rim // 2 + 1] = (0.685, 0.78, 0.84)
            face[d < max(1, grade)] = (0.355, 0.46, 0.54)
            if grade == 0:
                face[(x == side - 1) | (y == side - 1)] = (0.68, 0.752, 0.8)
                continue
            inset = rim + grade
            diamond = abs(u - inset) + abs(w - inset)
            face[diamond <= grade] = (0.45, 0.59, 0.67)
            if grade >= 2:
                face[(d == inset) & (u + w > 2 * inset + grade + 1)] *= 0.87
                face[diamond < grade - 1] = (0.93, 0.94, 0.94)
            if grade == 3:
                face[(u + w == 2 * inset + 6) & (d >= inset)] *= 0.8
                face[d == rim] *= 0.83
    return img


def brick(v):
    """Stagger a course of dark kiln brick, with plum faces and a grey lime joint."""
    y, x = np.mgrid[:N, :N]
    rng = np.random.default_rng(40 + v)
    u, w = (x + 8 * ((y // 8) % 2)) % N, y % 8
    values = rng.uniform(-0.052, 0.052, (8, 4))
    # A brick straddling the edge must match whichever picture comes next.
    values[1::2, 0] = (0.023, -0.018, 0, -0.025)
    shade = values[y // 8, u // 16]
    img = solid((0.35, 0.212, 0.207))
    img += shade[..., None] * (1.5, 0.74, 0.48)
    img += 0.055 * cloud(10, 50)[..., None]
    corner = abs(u % 16 - 8) + abs(w - 4)
    img[corner > 9] *= 0.84
    img[(u % 16 == 0) | (w == 0)] = (0.178, 0.164, 0.176)
    return img


def iron(v):
    """Oxide green paint over a riveted joint and the ribs of a girder."""
    y, x = np.mgrid[:N, :N]
    u, w = np.minimum(x, 63 - x), np.minimum(y, 63 - y)
    img = solid((0.15, 0.365, 0.332))
    img += 0.067 * cloud(4, 99 + v)[..., None]
    img[(u == 9) | (w == 5)] *= 0.42
    img[(u < 8) | (w < 4)] *= 1.19
    img[(u == 0) | (w == 0)] *= 0.56
    img[(u == 8) | (w == 4)] *= 1.36
    # Both edges of the web carry a row of round bolt heads.
    rivet = np.minimum((u - 4)**2 + (y % 16 - 8)**2, (w - 2)**2 + (x % 16 - 8)**2)
    img[rivet <= 6] = (0.065, 0.14, 0.14)
    img[rivet <= 3] = (0.374, 0.61, 0.519)
    return img


def snow(v):
    """Long, shallow tongues left by the wind, with no regular seam."""
    n = 2 * N
    y, x = np.mgrid[:n, :n]
    drift = cloud(4, 43, n)
    ridge = cloud(5, 15, n)[(y + x) % n, x]
    ripple = cloud(9, 151, n)[(2 * y + x) % n, x]
    level = 0.132 * drift + 0.054 * ripple + 0.034 * (ridge > 0.21)
    img = solid((0.602, 0.708, 0.808), n)
    img += level[..., None] * (1.3, 1.0, 0.72)
    return img


def cobbles(v):
    """Snow gathers in the hollows between worn granite setts, then buries them."""
    n = 2 * N
    y, x = np.mgrid[:n, :n]
    rng = np.random.default_rng(55)
    u = (x + 8 * (y // 8)) % n
    tone = rng.uniform(-0.088, 0.088, (16, 8))[y // 8, u // 16]
    edge = np.maximum(abs(u % 16 - 8) - 6, abs(y % 8 - 4) - 2)
    corner = abs(u % 16 - 8) + abs(y % 8 - 4) - 9
    d = np.maximum(corner, edge)
    img = solid((0.355, 0.394, 0.433), n)
    img += (tone + 0.06 * cloud(20, 90, n))[..., None]
    img[d == 1] *= 0.85
    img[d >= 2] = (0.167, 0.194, 0.245)
    cover = cloud(6, 41, n) + 0.28 * cloud(18, 131, n) + 0.06 * d
    cover -= np.median(cover)
    img[cover > -0.08] = (0.483, 0.572, 0.683)
    buried = cover > 0.03
    img[buried] = snow(v)[buried]
    return img


def ice(v, wall=False):
    """A screen of fissures and trapped air. A wheel shows through the upright ice."""
    n = 2 * N
    y, x = np.mgrid[:n, :n]
    veil = cloud(5, 601, n)
    deep = cloud(4, 44, n)
    img = solid((0.282, 0.56, 0.666) if wall else (0.395, 0.63, 0.731), n)
    img += (0.195 * deep + 0.077 * veil)[..., None]
    if wall:
        # Refraction displaces each spoke, especially at the hub.
        u = x - 61 + 4 * veil + 3 * np.sin(6 * np.pi * y / n)
        w = y - 55 + 3 * deep
        radius = np.hypot(u, w)
        spoke = abs(np.sin(5 * np.arctan2(w, u) + 1) * radius)
        wheel = np.minimum(abs(radius - 35) - 3.5, np.minimum(radius - 7, np.maximum(spoke - 2, radius - 35)))
        opacity = np.clip(0.5 - wheel / 5, 0, 1) * np.clip(0.75 - 0.6 * veil, 0.36, 0.95)
        img *= 1 - 0.76 * opacity[..., None]
    # Two main fractures and plates of milky ice at their edges.
    for field in (cloud(3, 453, n), cloud(3, 522, n)):
        img += 0.058 * (field > 0)[..., None]
        img[(abs(field) < 0.034) & (veil > -0.16)] *= (1.24, 1.11, 1.084)
        img[(abs(field) < 0.014) & (veil > -0.04)] = (0.703, 0.831, 0.856)
    rng = np.random.default_rng(911)
    for _ in range(17):
        a, b = rng.integers(6, n - 18, 2)
        for k in range(rng.integers(2, 6)):
            i, j = a + rng.integers(-3, 4), b + 3 * k
            r = 2 if k == 0 else 1
            img[j:j + r, i:i + r] = (0.655, 0.815, 0.855)
    # Two intersecting fractures can make a channel brighter than white.
    return np.minimum(img, 1)


def planks(v):
    """Close-grained boards, with knots and two nail heads at the ends."""
    y, x = np.mgrid[:N, :N]
    rng = np.random.default_rng(219 + v)
    u = (x + 16 * (y // 16)) % N
    img = solid((0.487, 0.331, 0.226))
    end = np.minimum(x, 63 - x)
    blend = np.minimum(end / 14, 1)
    img += rng.uniform(-0.06, 0.055, (4, 1, 1)).repeat(16, axis=0) * blend[..., None]
    grain = y + 1.6 * cloud(3, 815 + v) * blend
    knot = np.hypot((x - rng.integers(20, 44)) / 2.5, y - (16 * v + 7))
    grain += 3 * np.exp(-knot / 5)
    img *= (1 + 0.058 * np.sin(2.4 * grain))[..., None]
    img[(knot < 1.9) | (abs(knot - 3) < 0.38)] *= 0.69
    img[(u == 0) | (y % 16 == 0)] *= 0.44
    img[(u == 1) | (y % 16 == 1)] *= 0.8
    img[(u == 4) & (abs(y % 16 - 8) == 4)] *= 0.32
    return img


def window(v):
    """Amber light behind a tall sash, cleared in the middle of each cold pane."""
    y, x = np.mgrid[:N, :N]
    u = np.minimum(x % 32, 31 - x % 32)
    w = np.minimum(y, 63 - y)
    edge = np.minimum(np.minimum(u, w), abs(y - 43))
    haze = cloud(7, 993 + v)
    img = solid((0.94, 0.72, 0.372))
    img += 0.063 * haze[..., None]
    mist = np.clip(1.33 - 0.137 * edge + 0.43 * haze, 0, 1)[..., None]
    img += ((0.66, 0.74, 0.787) - img) * mist
    fern = frost(N, 115 + v)
    img[fern | (np.roll(fern, 32, 1) & (edge < 9))] = (0.865, 0.883, 0.85)
    # A leaded diamond in each transom picks up the tile stamp below.
    diamond = abs(u - 15) + abs(y - 53)
    img[diamond < 8] = (0.889, 0.55, 0.232)
    img[diamond == 8] = (0.231, 0.26, 0.225)
    img[edge <= 3] = (0.46, 0.39, 0.268)
    img[(edge <= 1) | (x < 3) | (x >= 61) | (w < 3)] = (0.102, 0.153, 0.147)
    return img


def lamp(v):
    """A gas mantle inside eight panels of amber glass with a pierced brass collar."""
    y, x = np.mgrid[:N, :N] - 31.5
    u, w = abs(x), abs(y)
    r = np.maximum(np.maximum(u, w), (u + w) * 0.71)
    img = solid((0.108, 0.164, 0.148))
    img[r < 30] = (0.626, 0.417, 0.201)
    img[r < 28] = (0.258, 0.185, 0.133)
    img[r < 25] = (0.94, 0.584, 0.222)
    img[r < 21] = (0.94, 0.737, 0.349)
    img[r < 16] = (0.94, 0.871, 0.601)
    rib = abs(np.minimum(u, w) - 0.41 * np.maximum(u, w)) < 1.25
    img[rib & (r > 15) & (r < 29)] = (0.427, 0.274, 0.126)
    img[(r >= 13) & (r <= 15)] = (0.728, 0.431, 0.167)
    img[r < 9] = (0.94, 0.931, 0.816)
    return img


def rails(v):
    """A pair of rails running north over timber sleepers and snowy ballast."""
    y, x = np.mgrid[:N, :N]
    u, w = np.minimum(x, 63 - x), y % 16
    gravel = cloud(17, 62)
    drift = cloud(5, 216)
    img = solid((0.244, 0.253, 0.267))
    img += gravel[..., None] * 0.26
    img[drift > -0.1] = (0.573, 0.661, 0.764)
    img[drift > 0.04] = (0.708, 0.767, 0.828)
    img[(w >= 3) & (w <= 12)] = (0.149, 0.111, 0.108)
    img[(w >= 4) & (w <= 11)] = (0.324, 0.218, 0.156)
    img[(w == 6) | (w == 10)] *= 0.84
    img[(drift > 0.31) & (w <= 6)] = (0.621, 0.704, 0.796)
    plate = (u >= 2) & (u < 16) & (abs(w - 8) <= 4)
    img[plate] = (0.253, 0.243, 0.224)
    img[plate & (abs(u - 9) == 5) & (abs(w - 8) < 2)] = (0.475, 0.424, 0.349)
    img[abs(u - 9) <= 3] = (0.147, 0.145, 0.177)
    img[abs(u - 9) == 2] = (0.371, 0.265, 0.184)
    img[abs(u - 9) < 2] = (0.604, 0.647, 0.693)
    return img


def board(v):
    """Split flaps in groups for time, destination and platform, one row mid-change."""
    n = 2 * N
    img = solid((0.055, 0.077, 0.089), n)
    rng = np.random.default_rng(1142)
    brass = (0.836, 0.572, 0.192)
    ivory = (0.85, 0.837, 0.707)
    # Seven short strokes seen across the platform. Nothing here has to be read.
    digits = (0x77, 0x24, 0x5D, 0x6D, 0x2E, 0x6B, 0x7B, 0x25, 0x7F, 0x6F)
    strokes = ((1, 1, 8, 3), (1, 3, 3, 6), (6, 3, 8, 6), (1, 5, 8, 8),
               (1, 8, 3, 11), (6, 8, 8, 11), (1, 10, 8, 12))
    for j, time in enumerate(("1647", "1650", "1652", "1655", "1700", "1704", "1709")):
        y = 6 + j * 17
        img[y + 14, 3:-3] = (0.28, 0.27, 0.234)
        limit = rng.integers(7, 11)
        for i in range(11):
            x = 5 + 10 * i + 4 * (i >= 4) + 4 * (i >= 10)
            flap = img[y:y + 13, x:x + 9]
            flap[:] = (0.133, 0.161, 0.178)
            flap[7:] *= 1.49
            if i < 4:
                code = digits[int(time[i])]
            elif i == 10:
                code = digits[rng.integers(1, 7)]
            elif i < limit and j != 1:
                code = rng.integers(23, 128)
            else:
                code = 0
            ink = brass if i < 4 else ivory
            for k, (a, b, c, d) in enumerate(strokes):
                if code & (1 << k):
                    flap[b:d, a:c] = ink
            flap[6] *= 0.06
            if j == 4 and 5 <= i <= 8:
                flap[7:] *= 0.2
        img[y + 3:y + 10, 109:112] = brass if j != 4 else (0.85, 0.223, 0.11)
    img[:, :2] = img[:, -2:] = (0.282, 0.34, 0.317)
    img[1:3] = img[-3:-1] = brass
    return img[::-1]


def sign(v):
    """A blank four-metre enamel nameplate. Each metre-high band accepts lettering."""
    n = 2 * N
    y, x = np.mgrid[:n, :n]
    u, w = np.minimum(x, n - 1 - x), np.minimum(y % 32, 31 - y % 32)
    d = np.minimum(np.minimum(u, w), u + w - 4)
    img = solid((0.061, 0.174, 0.294), n)
    img[d < 1] = (0.097, 0.129, 0.158)
    img[(d == 2) | (d == 3)] = (0.873, 0.856, 0.764)
    img[(u == 6) & (w == 6)] = (0.7, 0.68, 0.585)
    img[(abs(u - 8) + abs(w - 15)) <= 3] = (0.821, 0.571, 0.227)
    return img


TEXTURES = {
    "station_fine": (1, 2, partial(porcelain, grade=0)),
    "station_plain": (1, 2, partial(porcelain, grade=1)),
    "station_coarse": (1, 4, partial(porcelain, grade=2)),
    "station_great": (2, 1, partial(porcelain, grade=3)),
    "station_brick": (1, 4, brick),
    "station_iron": (1, 2, iron),
    "station_snow": (2, 1, snow),
    "station_cobbles": (2, 1, cobbles),
    "station_ice": (2, 1, ice),
    "station_ice_wall": (2, 1, partial(ice, wall=True)),
    "station_planks": (1, 4, planks),
    "station_window": (1, 2, window),
    "station_lamp": (1, 1, lamp),
    "station_rails": (1, 1, rails),
    "station_board": (2, 1, board),
    "station_sign": (2, 1, sign),
}
