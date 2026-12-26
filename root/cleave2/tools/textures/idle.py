"""IDLE's place: ceramic, basalt, steel and light, a little older than it was."""
import numpy as np
from .draw import N, solid, smooth_noise, cloud, grain, bevel, hexes, crack

WHITE = (0.90, 0.905, 0.895)


def tiles(v, side, n=N, base=WHITE, seed=100, lip=1):
    """Square tiles, `side` texels each: the stone that takes clefts. Whoever
    looks at it has to see at once how large they are."""
    img = solid(base, n)
    img *= (1 + 0.016 * smooth_noise(4, seed + v, n) + grain(0.007, seed + 100 + v, n))[..., None]
    r = np.random.default_rng(seed + 200 + v)
    for y in range(0, n, side):
        for x in range(0, n, side):
            part = img[y:y + side, x:x + side]
            part *= 1 + r.uniform(-0.022, 0.012)
            part *= 1 + np.linspace(-0.012, 0.012, side)[:, None, None]
            bevel(img, x, y, x + side, y + side)
            for k in range(1, lip):
                part[side - 2 - k, 1 + k:side - 1 - k] *= 1.03
                part[1 + k, 1 + k:side - 1 - k] *= 0.93
                part[k, k:side - k] *= 0.88
                part[side - 1 - k, k:side - k] *= 0.92
                part[k:side - k, k] *= 0.93
                part[k:side - k, side - 1 - k] *= 0.90
    return img


def fine(v):
    img = tiles(v, 32, seed=1100)
    if v == 3:
        crack(img, 40, 30, 1.9, 16, 5)
    return img


def plain(v):
    img = tiles(v, 32, seed=1200)
    if v == 1:
        crack(img, 34, 40, 0.9, 20, 1)
    if v == 3:
        for y in (6, 25):
            for x in (38, 57):
                img[y - 1:y + 2, x - 1:x + 2] *= 0.82
                img[y, x] *= 0.78
    return img


def coarse(v):
    img = tiles(v, 64, seed=1300, lip=2)
    img *= (1 + 0.02 * cloud(3, 1350 + v))[..., None]
    a, b = 7, 56
    img[a, a:b + 1] *= 0.93
    img[b, a:b + 1] *= 1.03
    img[a:b + 1, a] *= 0.96
    img[a:b + 1, b] *= 0.95
    if v == 2:
        crack(img, 60, 14, 2.4, 30, 3)
    return img


def great(v):
    n = 128
    img = tiles(0, 128, n, seed=1400, lip=3)
    img *= (1 + 0.03 * cloud(4, 1450, n))[..., None]
    for a, b in ((10, 117), (13, 114)):
        img[a, a:b + 1] *= 0.90
        img[b, a:b + 1] *= 1.03
        img[a:b + 1, a] *= 0.94
        img[a:b + 1, b] *= 0.93
    crack(img, 96, 20, 1.8, 44, 9)
    crack(img, 30, 108, -0.4, 26, 11)
    return img


def floor(v):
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


def lamp(v, rgb=(0.99, 0.995, 1.0)):
    img = solid(rgb)
    for a in (0, 1, 62, 63):
        img[a] *= 0.72
        img[:, a] *= 0.72
    img[31:33] *= 0.90
    img[:, 31:33] *= 0.90
    return img


def amber(v):
    return lamp(v, (1.0, 0.80, 0.46))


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
            # Bright enough to be seen from the edge of a pit, or people walk in.
            level = r.uniform(0.16, 0.75) ** 1.3 if r.random() < 0.9 else 1.15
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
    prof = np.where(x < 13, np.sin(np.minimum(x + 0.5, 12.5) / 13 * np.pi) ** 0.7, 0.1)
    img = solid((0.42, 0.40, 0.37)) * (0.25 + 0.75 * prof)[None, :, None]
    for y in ((9 + 16 * v) % 64, (41 + 16 * v) % 64):
        img[y:y + 4] *= 1.25
        img[y] *= 0.6
    img *= (1 + grain(0.03, 950 + v))[..., None]
    return img


def ivy(v):
    """Long stems follow two cracks in the basalt. They meet the next picture
    at fixed points even when the engine chooses a different variant there.
    """
    img = basalt(v) * .87
    rng = np.random.default_rng(1500 + v)
    y, x = np.mgrid[0:N, 0:N] + .5
    for k, root in enumerate((15, 47)):
        bend = rng.uniform(-8, 8)
        wave = root + bend*np.sin(y*2*np.pi/N) + 2*np.sin(y*4*np.pi/N)
        img[np.abs(x-wave) < 1.7] = (.13, .21, .105)
        img[np.abs(x-wave) < .8] = (.42, .52, .21)
        for j in range(10):
            cy = (j*6 + 4 + rng.integers(-2, 3)) % N
            sign = (-1)**(j+k+v)
            stem = wave[cy, 0]
            length = rng.uniform(10.5, 16)
            dx = ((x-stem+32) % N - 32)*sign
            dy = (y-cy+32) % N - 32
            a = rng.uniform(.34, .97)
            u = (dx*np.cos(a) - dy*np.sin(a))/length
            w = (dy*np.cos(a) + dx*np.sin(a))/length
            # Two lobes and a long pointed tip, with a lighter half and vein.
            edge = np.minimum(.22 + .8*u, .78*(1-u))
            edge += .18*np.maximum(0, 1 - 8*np.abs(u-.23))
            leaf = (u > 0) & (np.abs(w) < edge)
            tint = rng.choice(((.34,.61,.20), (.19,.51,.28), (.43,.66,.26), (.12,.39,.22)))
            img[leaf] = tint * rng.uniform(.72, 1.05)
            img[leaf & (w < 0)] *= .71
            img[leaf & (np.abs(w)*length < .57)] *= (1.4, 1.26, 1.06)
    return img


def mended(v):
    """One-metre white ceramic with a resin seam and copper butterfly keys.
    Keep the grout and the extent of the original tile unmistakable.
    """
    img = tiles(v, 32, seed=1600) * (.97, .96, .90)
    rng = np.random.default_rng(1610 + v)
    for i in range(2):
        if i and v in (0, 3):
            continue
        x, y = 32*((v+i) % 2), 32*((v//2+i) % 2)
        tile = img[y+1:y+31, x+1:x+31]
        if (i+v) % 2:
            tile = tile.transpose(1, 0, 2)
        if v in (0, 1):
            tile = tile[::-1]
        points = np.array([5, 10, 9, 16, 14, 20, 25]) + rng.integers(-3, 4, 7)
        seam = np.interp(np.arange(30), np.linspace(0, 29, 7), points).round().astype(int)
        tile[np.arange(30), seam-1] *= (.84, .78, .68)
        tile[np.arange(30), seam] = (.47, .36, .24)
        for row in (8, 22):
            col = seam[row]
            tile[row-1:row+1, col-4:col+5] = (.54, .31, .16)
            tile[row, col-4:col+5] = (.87, .62, .28)
            for end in (col-3, col+3):
                tile[row-2:row+2, end-1:end+2] = (.66, .41, .19)
                tile[row+1, end-1:end+2] = (.91, .70, .36)
                tile[row, end] = (.25, .19, .14)
    return img


TEXTURES = {
    "none": (1, 1, lambda v: solid((0.5, 0.0, 0.5))),
    "fine": (1, 4, fine), "plain": (1, 4, plain), "coarse": (1, 4, coarse), "great": (2, 1, great),
    "floor": (1, 4, floor), "basalt": (1, 4, basalt), "steel": (1, 4, steel),
    "lamp": (1, 1, lamp), "amber": (1, 1, amber), "crystal": (1, 4, crystal), "void": (1, 4, void),
    "hazard": (1, 1, hazard), "grate": (1, 1, grate), "pipes": (1, 4, pipes), "ivy": (1, 4, ivy),
    "idle_mended": (1, 4, mended),
}
