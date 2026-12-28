"""A works at night that is all pipes: their insides of rolled steel, their outsides in bands of tin, a wall of small ones
with lamps between them, a cloud of steam, the face of a pressure gauge as large as a house, and the name over the gate."""
import numpy as np
from PIL import ImageDraw
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone
from .tracks_noon import K, drawn, scaled
from .tracks_neon import AMBER, BLACK, Sheet, WHITE


def inside(name, colours, weld, seed):
    """Eight metres of a pipe from within: plates with a weld round them, rivets, long scratches from wheels."""
    b = Brush(seed)
    col = ramp(colours, np.clip(.5 + b.n(3, 12) * .2 + b.n(50, 3) * .1 + b.n(6) * .1, 0, 1))
    plate = ((Y // 64) + (X // 64)) % 2
    col = col * (.93 + .12 * plate)[..., None]
    y, x = Y % 64, X % 64
    col[(y < 3) | (x < 2)] = weld
    col[(y == 3) | (x == 2)] = np.array(weld) * 1.9
    rivet = ((x - 8) % 16 < 3) & ((y > 5) & (y < 9) | (y > 58) & (y < 62))
    col[rivet] = mix(col, [250, 240, 214], .55)[rivet]
    col[b.n(70, 2) < -2.1] = np.array(weld) * 1.2
    run = np.clip(b.n(26, 1) - 1.1, 0, 1) * np.clip(1 - y / 46, 0, 1)
    col = mix(col, [120, 58, 26], run)
    return tile(name, tone(col, b.n() * 3), 8)


def shell():
    """Eight metres of a pipe from without: tin round it in bands with a light line where they lap, stains under each."""
    b = Brush(204)
    y = Y % 32
    col = ramp('5a646e 8a949c b6bec2', np.clip(.45 + b.n(4, 9) * .16 + .1 * (Y // 32 % 2), 0, 1))
    col = mix(col, [96, 62, 40], np.clip(b.n(22, 2) - .8, 0, 1) * .8)
    col[y < 3] = [46, 50, 56]
    col[(y >= 3) & (y < 5)] = [206, 212, 214]
    col[(y == 9) & (X % 16 < 3)] = [226, 226, 220]
    return tile('pipe_shell', tone(col, b.n() * 3), 8)


def tangle(d, rng):
    """Twenty-four metres of works: a hundred pipes over and beside each other, landings, lamps in cages."""
    d.rectangle(scaled([(0, 0), (128, 128)]), (22, 26, 34, 255))
    paints = ((96, 104, 112), (138, 84, 48), (66, 92, 92), (150, 128, 70), (78, 70, 84))
    for k in range(15):
        c = paints[int(rng.integers(5))]
        t = int(rng.integers(3, 9))
        p = int(rng.integers(0, 128))
        for q in (p - 128, p):
            box = [(q, -2), (q + t, 130)] if k % 2 else [(-2, q), (130, q + t)]
            d.rectangle(scaled(box), (*c, 255))
            hi = [(q + 1, -2), (q + 1 + max(1, t // 4), 130)] if k % 2 else [(-2, q + 1), (130, q + 1 + max(1, t // 4))]
            d.rectangle(scaled(hi), tuple(min(255, int(v * 1.6)) for v in c) + (255,))
    for y in (30, 74, 118):                                      # landings with a rail
        d.rectangle(scaled([(0, y), (128, y + 3)]), (150, 146, 130, 255))
        for x in range(0, 128, 12):
            d.line(scaled([(x, y), (x, y - 8)]), (150, 146, 130, 255), K)
        d.line(scaled([(0, y - 8), (128, y - 8)]), (190, 180, 150, 255), K)
    for x, y in ((14, 20), (52, 62), (96, 20), (116, 64), (34, 106), (78, 104)):
        d.ellipse(scaled([(x - 7, y - 7), (x + 7, y + 7)]), (150, 92, 34, 255))
        d.ellipse(scaled([(x - 4, y - 4), (x + 4, y + 4)]), (255, 214, 130, 255))


def steam():
    """A white cloud that goes up and thins out."""
    b = Brush(206)
    k = Y / 128
    middle = 64 + 10 * np.sin(Y / 17)
    wide = 19 + 40 * (1 - k) ** .8
    lump = b.n(7) * .3 + b.n(14) * .16
    body = 1 - np.abs(X - middle) / wide + lump
    body = np.where(k < .22, body - (.22 - k) * 5, body)
    col = mix([120, 132, 150], [244, 248, 250], np.clip(body * 1.1, 0, 1))
    grain = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])[Y % 4, X % 4] / 16
    return tile('steam', col, 16, body < .12 + grain * .4)


def gauge(d, rng):
    """A dial: green, yellow, red over three quarters of a circle. Its needle is the track's own (gp_pipes.c)."""
    d.ellipse(scaled([(1, 1), (127, 127)]), (120, 78, 30, 255))
    d.ellipse(scaled([(6, 6), (122, 122)]), (236, 226, 196, 255))
    for a, b, c in ((135, 270, (60, 150, 90)), (270, 345, (236, 176, 50)), (345, 405, (222, 50, 40))):
        d.arc(scaled([(14, 14), (114, 114)]), a, b, (*c, 255), 12 * K)
    for i in range(11):
        a = np.radians(135 + 27 * i)
        d.line(scaled([(64 + 50 * np.cos(a), 64 + 50 * np.sin(a)), (64 + 36 * np.cos(a), 64 + 36 * np.sin(a))]), (30, 26, 28, 255), 3 * K)
    d.ellipse(scaled([(56, 56), (72, 72)]), (30, 26, 28, 255))
    d.rectangle(scaled([(44, 92), (84, 102)]), (30, 26, 28, 255))


def gate():
    """The name over the gate."""
    s = Sheet(BLACK)
    s.words('PIPE', (8, 10, 120, 58), AMBER, 9)
    s.words('WORKS', (8, 70, 120, 118), WHITE, 9)
    return s.done('sign_pipes', {})


def paintings():
    """In this order for good."""
    yield inside('pipe_warm', 'a8763c cfa05a e8c888', [84, 52, 26], 201)
    yield inside('pipe_cold', '3f7f86 66a9aa 9ed2c8', [28, 60, 70], 202)
    yield shell()
    name, col, _, holes = drawn('works', tangle, 205, 1, 12)
    yield name, col, np.where((col[..., 0] > 225) & (col[..., 1] > 170), 31, 12), holes
    yield steam()
    yield drawn('gauge', gauge, 207, 1, 20)
    yield gate()
