"""The race's own way over the lake of salt: swept and dry, with the tracks of many wheels, a painted edge, arrows that
one reads from two hundred metres."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone


# Nine and a half metres square, along the road: dry salt, cracks across, two bands where wheels have polished it brown.
def swept():
    b = Brush(612)
    plate, seam, _, _ = b.stone(5, 5, X + b.n(7) * 2, Y + b.n(7) * 2)
    col = ramp('d8ccc0 f0e8da fffaf0', .5 + plate * .28 + b.n(6) * .08)
    col[seam < .07] *= .86
    band = np.clip((13 - abs(abs(X - 63.5 + b.n(5, 2) * 1.5) - 30)) / 9, 0, 1)
    col = mix(col, tone([176, 150, 132.], b.n(40, 4) * 8), band * .55)
    return tile('salt_way', tone(col, b.n() * 4))


# Two metres wide, eight long: red and white blocks painted on the salt, chipped.
def border():
    b = Brush(613)
    red = Y < 64
    col = np.where(red[..., None], [226., 54, 44], [255., 252, 244])
    chip = b.n(30) + b.n(70) * .5 > 1.7
    col[chip] = [232, 220, 206]
    return tile('salt_border', tone(col, b.n() * 5))


# An arrow board, yellow on black, four by four: put side by side round the outside of a bend; mirrored for the left.
def arrow():
    b = Brush(614)
    col = np.full((128, 128, 3), [34., 28, 44])
    k = (X - abs(Y - 63.5) * .8) % 64
    ink = (k > 14) & (k < 44) & (Y > 8) & (Y < 120)
    col[ink] = [255, 206, 40]
    col[(Y < 5) | (Y > 122)] = [240, 238, 230]
    return tile('bend_arrow', tone(col, b.n() * 3), ink * 12)


def paintings():
    yield swept()
    yield border()
    yield arrow()
