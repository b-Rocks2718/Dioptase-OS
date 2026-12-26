"""ANY MOMENT NOW. White composite clipped into green seals, surrounded by
the blue-grey hull and orange cushions of a garden in motion. Nothing needs a
particular way up. Even the plants face out of the soil towards the viewer.
"""
from functools import partial

import numpy as np
from .draw import N, cloud, smooth_noise, solid

Y, X = np.mgrid[:N, :N]
SEAL = (0.058, 0.423, 0.246)
STEEL = (0.365, 0.473, 0.512)
INK = (0.084, 0.158, 0.196)
ORANGE = (0.935, 0.399, 0.115)


def panel(v, side, lip, count):
    """A green compression seal, then one to three catches on the larger sizes."""
    n = max(N, side)
    img = solid((0.939, 0.94, 0.937), n)
    img += 0.009 * smooth_noise(5, 4300 + v, n)[..., None]
    y, x = np.mgrid[:n, :n] % side
    a = np.minimum(x, side - 1 - x)
    b = np.minimum(y, side - 1 - y)
    edge = np.minimum(a, b)
    bevel = np.minimum(edge, (a + b - lip) * 0.71)
    img[bevel < lip + 1] = (0.76, 0.882, 0.81)
    img[bevel < lip] = (0.469, 0.735, 0.582)
    img[bevel < max(1, lip // 2)] = SEAL
    if lip > 1:
        # A matched pair of leaves at a join. Keep the centres clear,
        # and keep the count visible even when one edge is foreshortened.
        u = np.maximum(a, b)
        for i in range(count):
            along = u - (lip * 2 + 3 + i * (lip + 4))
            across = edge - lip - 1.55 - .26*along
            mark = (np.abs(along)/(2.63+.28*lip))**1.45 + (np.abs(across)/(1.67+.15*lip))**1.45
            img[mark <= 1] = SEAL
    if lip == 7:
        img[(edge == 10) | (edge == 11)] = (0.653, 0.806, 0.705)
        img[np.hypot(a - 11, b - 11) < 4] = SEAL
    return img


def hull(v):
    """Staggered blue alloy plates with inset access slots and paired fasteners."""
    img = solid(STEEL)
    x, y = (X + 32 * (Y // 32)) % 64, Y % 32
    img += (cloud(5, 4400 + v) * 0.047)[..., None]
    img[Y < 32] += 0.015
    a, b = np.minimum(x, 63 - x), np.minimum(y, 31 - y)
    seam = np.minimum(np.minimum(a, b), (a + b - 3) * 0.71)
    img[seam < 3] *= 0.81
    img[seam < 1] = (0.181, 0.259, 0.315)
    bolt = np.hypot(a - 5, b - 5)
    img[bolt < 2] = INK
    img[bolt < 1.3] = (0.545, 0.637, 0.639)
    slot = np.hypot(np.maximum(np.abs(x - 31.5) - 6, 0), y - 6)
    img[slot < 2] = INK
    img[(slot < 2) & (x < 29)] = ORANGE
    return img


def padding(v):
    """Inflated bolster pads with a stitched edge and a recessed stud."""
    x = np.abs((X + (Y // 16) * 16) % 32 - 15.5)
    y = np.abs(Y % 16 - 7.5)
    edge = np.minimum(np.minimum(16 - x, 8 - y), (22 - x - y) * 0.71)
    img = solid(ORANGE)
    img += (0.042 * smooth_noise(6, 4450 + v))[..., None]
    img[edge < 3] *= (0.93, 0.79, 0.86)
    img[edge < 1] = (0.598, 0.206, 0.096)
    img[(edge <= 1.5) & (edge > 1) & ((x + y) % 4 < 2)] = (0.94, 0.568, 0.243)
    img[np.hypot(x, y) < 2] = (0.736, 0.264, 0.106)
    return img


def planks(v):
    """Ash boards plugged at the ends, with long, calm lines of grain."""
    swatch = np.array([[0.823, 0.689, 0.472], [0.874, 0.759, 0.566],
                       [0.788, 0.632, 0.425], [0.839, 0.721, 0.517]])
    board = Y // 16
    x = (X + board * 16) % N
    y = Y % 16
    img = swatch[board]
    streak = y + 1.65 * smooth_noise(2, 4490) + np.sin(x * np.pi / 32)
    img += (0.032 * np.cos(2.07 * streak) + 0.024 * np.sin(streak * 0.73))[..., None]
    img[(y == 0) | (x == 0)] = (0.535, 0.393, 0.25)
    img[np.hypot(np.minimum(x, N - x) - 4, y - 8) < 1.8] = (0.653, 0.51, 0.327)
    return img


def kitchen(v):
    """Mint subway tiles bedded in green grout, with the odd painted orange."""
    x, y = (X + (Y // 16) * 16) % 32, Y % 16
    col, row = ((X + (Y // 16) * 16) // 32) % 2, Y // 16
    img = solid((0.355, 0.75, 0.62))
    img += np.array([-0.058, 0.025, 0.0, 0.050])[(col * 2 + row) % 4][..., None]
    edge = np.minimum(np.minimum(x, 31 - x), np.minimum(y, 15 - y))
    img[edge == 1] *= 1.085
    img[edge == 0] = (0.172, 0.441, 0.381)
    special = (row == 1 + v) & (col == 1)
    img[special & (np.hypot(x - 15, y - 6) < 4)] = (0.94, 0.627, 0.168)
    img[special & (np.hypot((x - 18) / 2, y - 11 - 0.38 * (x - 18)) < 1.6)] = (0.144, 0.417, 0.286)
    return img


def lamp(v):
    """Two bars of diffusing glass, gripped by a clamp at each end."""
    img = solid((0.25, 0.358, 0.414))
    span = np.abs(X - 31.5)
    width = np.abs(Y - 31.5)
    img[width > 25] = STEEL
    img[(width < 21) & (width > 4)] = (0.596, 0.82, 0.786)
    img[(width < 18) & (width > 6) & (span < 30)] = (0.905, 0.943, 0.923)
    img[(span > 30) & (width < 24)] = INK
    img[(span > 28) & (width < 5)] = ORANGE
    return img


def grate(v):
    """Rows of punched slots with a solid bolted rail at each edge."""
    img = solid(STEEL)
    x, y = X % 16 - 7.5, Y % 8 - 3.5
    slot = np.hypot(np.maximum(np.abs(x) - 3.5, 0), y)
    img[slot <= 3] = (0.201, 0.271, 0.29)
    img[slot <= 2] = (0.056, 0.081, 0.104)
    rail = np.abs(Y - 31.5)
    img[rail > 24] = (0.326, 0.396, 0.428)
    img[rail > 30] = INK
    img[np.hypot(X % 32 - 15.5, rail - 27) < 2.1] = (0.61, 0.695, 0.705)
    return img


def hazard(v):
    """Pairs of marigold chevrons point inwards onto a broken line of ivory."""
    x, y = X % 32 - 15.5, np.abs(Y - 31.5)
    img = solid(INK)
    band = y - np.abs(x)
    img[(band > 5) & (band < 18) & (np.abs(x) < 12)] = (0.94, 0.707, 0.136)
    img[y > 28] = ORANGE
    img[(y < 2) & (np.abs(x) < 9)] = (0.899, 0.869, 0.703)
    return img


def local(x, y, angle=0):
    """Centre a little drawing at (x,y), even if it straddles the repeat."""
    dx, dy = (X - x + N / 2) % N - N / 2, (Y - y + N / 2) % N - N / 2
    s, c = np.sin(angle), np.cos(angle)
    return c * dx + s * dy, c * dy - s * dx


def leaf(img, x, y, angle, length, width, colour):
    """A pointed leaf from stem to tip, with a vein on the broader leaves."""
    u, w = local(x, y, angle)
    along = u / length
    cross = w / width
    inside = (along >= 0) & ((along - 0.5) ** 2 * 4 + cross ** 2 * (0.72 + along) < 1)
    img[inside] = colour
    img[inside & (w < 0)] *= (0.80, 0.89, 0.94)
    if width > 2.7:
        img[inside & (np.abs(w) < 0.7) & (along < 0.78)] *= (1.36, 1.18, 1.10)


def flower(img, x, y, colour, size):
    """A round button with five petals and a golden eye."""
    dx, dy = local(x, y)
    r = np.hypot(dx, dy) / size
    img[r < 0.85 + 0.28 * np.sin(5 * np.arctan2(dy, dx))] = colour
    img[r < 0.43] = (0.94, 0.58, 0.136)


def grass(v):
    """Tufts turn every which way. Share edge tufts across all four variants."""
    img = solid((0.322, 0.559, 0.211))
    img += cloud(6, 4700)[..., None] * (0.115, 0.109, 0.046)
    for seed, margin, count in [(4701, 0, 75), (4702 + v, 8, 63)]:
        rng = np.random.default_rng(seed)
        for x, y in rng.uniform(margin, N - margin, (count, 2)):
            angle = rng.uniform(0, 2 * np.pi)
            k = rng.uniform(-1, 1)
            colour = (0.348 + k * 0.195, 0.577 + k * 0.161, 0.192 + k * 0.069)
            for turn in (-0.81, 0, 0.72):
                leaf(img, x, y, angle + turn, rng.uniform(3.4, 7.8), 1.46, colour)
    petals = [(0.94, 0.922, 0.764), (0.94, 0.774, 0.196), (0.704, 0.594, 0.862)]
    for i in range((2, 0, 3, 1)[v]):
        x, y = rng.integers(6, 58, 2)
        flower(img, x, y, petals[(i + v) % 3], 3.1)
    return img


def earth(v):
    """Loam, dark clods and a few ochre grains show between the plants."""
    img = solid((0.353, 0.197, 0.137))
    img += cloud(10, 4800)[..., None] * (0.149, 0.123, 0.099)
    rng = np.random.default_rng(4820 + v)
    for x, y in rng.integers(3, N - 3, (72, 2)):
        dx, dy = local(x, y)
        img[dx**2 + 1.55 * dy**2 < rng.uniform(1, 5.5)] *= rng.uniform(0.58, 1.54)
    return img


def soil(v):
    """Pairs of cotyledons mark out the nursery rows."""
    img = earth(v)
    rng = np.random.default_rng(4830 + v)
    for j in range(8, N, 16):
        for i in range(8, N, 16):
            if rng.random() < 0.26:
                continue
            x, y = (i, j) + rng.uniform(-0.95, 0.95, 2)
            a = rng.uniform(0, 2 * np.pi)
            leaf(img, x, y, a, 6, 2.6, (0.426, 0.72, 0.245))
            leaf(img, x, y, a + 2.8, 5, 2.1, (0.646, 0.79, 0.241))
    return img


def lettuce(img, x, y, a):
    """A loose spiral of lettuce with a pale, tightly folded heart."""
    for k in range(11):
        length = 14.8 - 0.86 * k
        green = (0.191 + k * 0.051, 0.465 + k * 0.036, 0.23 + k * 0.015)
        leaf(img, x, y, a + k * 2.4, length, length * 0.531, green)
    img[np.hypot(X - x, Y - y) < 2] = (0.842, 0.881, 0.428)


def tomato(img, x, y, a, colour):
    """The little dark green star on a ripe fruit is the calyx."""
    dx, dy = local(x, y, a)
    r = np.hypot(dx, dy)
    img[r < 6.3] = colour
    r = np.hypot(dx + 1.8, dy)
    img[r < 1.91 + 1.46 * np.cos(5 * np.arctan2(dy, dx + 1.8))] = (0.289, 0.43, 0.122)


def vegetables(v):
    """Alternate heads of lettuce with clusters of red and gold tomatoes."""
    img = earth(v)
    rng = np.random.default_rng(4900 + v)
    for y in (16, 48):
        for x in (16, 48):
            a = rng.uniform(0, 2 * np.pi)
            if (x == 16) != (v == 1):
                lettuce(img, x, y, a)
                continue
            for k in range(10):
                colour = (0.238, 0.508, 0.191) if k % 2 else (0.391, 0.628, 0.204)
                leaf(img, x, y, a + k * 2.4, rng.uniform(12.8, 14.9), 5.25, colour)
            for k in range(2):
                colour = (0.933, 0.225, 0.113) if k or v % 2 else (0.934, 0.57, 0.118)
                t = a + k * 2.52
                tomato(img, x + 6.8 * np.cos(t), y + 6.8 * np.sin(t), t, colour)
    return img


def beans(v):
    """Pairs of runners twine over a knotted diamond net, with curved yellow pods."""
    img = solid((0.092, 0.238, 0.21))
    plus, minus = (X + Y) % 32, (X - Y) % 32
    net = (plus < 3) | (minus < 3)
    img[net] = (0.491, 0.482, 0.337)
    img[(plus < 3) & (minus < 3)] = (0.79, 0.724, 0.461)
    rng = np.random.default_rng(4980 + v)
    for i in (16, 48):
        t = (Y + i) * np.pi / 32
        img[np.abs(X - i - 5 * np.sin(t)) < 1.6] = (0.412, 0.623, 0.19)
        for j in range(10, N, 14):
            cx = i + 5 * np.sin((j + i) * np.pi / 32)
            a = rng.uniform(-0.65, 0.65)
            leaf(img, cx, j, a, 10.3, 5.2, (0.301, 0.602, 0.209))
            leaf(img, cx, j, a + 2.5, 10, 4.5, (0.205, 0.508, 0.228))
        # Two pods share a stalk, curving in the same direction as they grow.
        j = rng.integers(18, 46)
        stem = i + 5 * np.sin((j + i) * np.pi / 32)
        sign = 1 if stem < i else -1
        for k in range(2):
            angle = np.pi / 2 - (k + 1) * 0.43
            u, w = local(stem, j, angle + (np.pi if sign < 0 else 0))
            u -= 7
            pod = np.abs(w - sign * (0.05 * u**2 - 2.5)) + 0.005 * np.abs(u)**3
            img[pod < 1.84] = (0.722 + 0.14 * k, 0.829, 0.223)
        flower(img, stem, j, (0.938, 0.641, 0.765), 3.4)
    return img


TEXTURES = {
    "wheel_grass": (1, 4, grass),
    "wheel_soil": (1, 4, soil),
    "wheel_vegetables": (1, 4, vegetables),
    "wheel_beans": (1, 4, beans),
    "wheel_fine": (1, 1, partial(panel, side=32, lip=1, count=0)),
    "wheel_plain": (1, 1, partial(panel, side=32, lip=2, count=1)),
    "wheel_coarse": (1, 1, partial(panel, side=64, lip=4, count=2)),
    "wheel_great": (2, 1, partial(panel, side=128, lip=7, count=3)),
    "wheel_hull": (1, 2, hull),
    "wheel_padding": (1, 2, padding),
    "wheel_planks": (1, 1, planks),
    "wheel_kitchen": (1, 2, kitchen),
    "wheel_lamp": (1, 1, lamp),
    "wheel_grate": (1, 1, grate),
    "wheel_hazard": (1, 1, hazard),
}
