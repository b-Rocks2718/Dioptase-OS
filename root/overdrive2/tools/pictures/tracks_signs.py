"""The signs of the Grand Prix, the same on every track: a green arrow of lamps where a way leaves the road, a red cross of
lamps where it is shut, and the chevrons on the last metres before a leap. Black and yellow stripes always mean a wall."""
import numpy as np
from .paint import Brush, X, Y, tile, tone


def bulbs(shape, x, y, pitch=8.0, radius=2.9):
    """Lamps in rows, where the shape is: 1 in the middle of one, falling off to its rim, 0 elsewhere."""
    u, v = (x / pitch) % 1 - .5, (y / pitch) % 1 - .5
    r = np.hypot(u, v) * pitch
    return np.clip(1.35 - r / radius, 0, 1) * shape


def plate(seed, rim):
    """A dark board with round corners and a bright rim, and the holes round it."""
    b = Brush(seed)
    dx, dy = np.maximum(abs(X - 63.5) - 48, 0), np.maximum(abs(Y - 63.5) - 48, 0)
    r = np.hypot(dx, dy)
    col = tone(np.array([18., 22, 34]), b.n() * 3)
    edge = (r > 9.5) & (r <= 14)
    col[edge] = rim
    return col, edge, r > 14


def board(name, seed, shape, rim, dark, bright, x, y):
    col, edge, hole = plate(seed, rim)
    halo = shape & ~hole
    col[halo] = dark
    lamp = bulbs(halo, x, y)
    on = lamp > 0
    k = lamp[on][:, None]
    col[on] = np.array(bright) * (1 - k * .55) + np.array([255., 255, 246]) * k * .55
    return tile(name, col, (halo | edge) * 31, hole)


# An arrow to the upper right; for a way to the left the board is turned round.
def way():
    u, v = (X - 63.5 + 63.5 - Y) / np.sqrt(2), (X - 63.5 - 63.5 + Y) / np.sqrt(2)     # along the arrow, and across it
    shape = ((abs(v) < 9.5) & (u > -44) & (u < 14)) | ((u >= 6) & (u < 44) & (abs(v) < (44 - u) * .82))
    return board('sign_way', 801, shape, [70, 240, 130], [6, 92, 46], [64, 255, 130], u + 4, v + 4)


def shut():
    u, v = (X + Y - 127) / np.sqrt(2), (X - Y) / np.sqrt(2)
    shape = ((abs(u) < 8.5) & (abs(v) < 49)) | ((abs(v) < 8.5) & (abs(u) < 49))
    return board('sign_shut', 802, shape, [255, 70, 56], [104, 10, 14], [255, 62, 50], u + 4, v + 4)


# Four metres by four: pale blue chevrons that point ahead.
def lip():
    b = Brush(803)
    band = ((Y + abs(X % 64 - 31.5) * .9) % 32) < 16
    col = np.where(band[..., None], [226, 246, 255], [30, 104, 190]).astype(float)
    return tile('leap_lip', tone(col, b.n() * 4))


def paintings():
    yield way()
    yield shut()
    yield lip()
