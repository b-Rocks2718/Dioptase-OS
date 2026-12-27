"""What the House needs beyond wallpaper: turned balusters cut out of one sheet, so that
a gallery costs a face or two, more doors told by the same voice, and a window behind
which there is nothing but a cold light.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, mix, ramp, tile, tone, wrap
from .house import CREAM, OAK
from .workings import wood


# Three turned posts between two rails. They stay 9 to 17 texels wide, which survives
# two halvings of the picture.
def balusters():
    b = Brush(61)
    x = abs(wrap(X - 21, 128 / 3))
    y = Y
    half = 4.6 + 3.4 * np.exp(-((y - 88) / 13.) ** 2) + 2.4 * np.exp(-((y - 38) / 9.) ** 2)
    half = np.where((abs(y - 62) < 3) | (abs(y - 22) < 2.5) | (abs(y - 110) < 3), 7.5, half)
    rail = (y < 14) | (y > 118)
    post = x < half
    a = ramp(CREAM, .74 + .05 * b.n(9) - .3 * (x / 9) ** 2 + b.n() * .03)
    a = mix(a, np.array([88, 66, 60]), post & (x > half - 1.3))
    a = mix(a, wood(14, 0, OAK).transpose(1, 0, 2) * 1.15, rail)
    a = mix(a, np.array([66, 35, 38]), (y == 13) | (y == 119))
    return tile('balusters', a, holes=~(rail | post))


# The outline of the child's door with other pigments and other panels.
def door(name, frame, leaf, panel, seed, kind):
    b = Brush(seed)
    mask = Image.new('L', (128, 128))
    d = ImageDraw.Draw(mask)
    d.polygon([(10, 127), (16, 7), (113, 10), (116, 127)], fill=2, outline=1, width=4)
    if kind == 'cross':
        for box in ((26, 20, 60, 56), (70, 21, 104, 57), (25, 70, 60, 116), (70, 71, 105, 117)):
            d.rectangle(box, fill=3, outline=1, width=3)
    elif kind == 'round':
        d.ellipse((38, 20, 92, 66), fill=3, outline=1, width=3)
        d.rectangle((26, 80, 103, 116), fill=3, outline=1, width=3)
    elif kind == 'planks':
        for x in (35, 55, 75, 95):
            d.line([(x, 10), (x - 3, 126)], 1, width=2)
        for y in (30, 98):
            d.polygon([(16, y), (112, y + 3), (112, y + 13), (15, y + 11)], fill=3, outline=1, width=2)
    else:
        d.polygon([(27, 20), (101, 23), (102, 116), (24, 114)], fill=3, outline=1, width=3)
    d.ellipse((92, 62, 105, 75), fill=4, outline=1, width=2)
    m = np.asarray(mask)
    a = wood(seed, 5, frame)
    a = mix(a, ramp(leaf, .58 + .12 * b.n(11) + .05 * b.n()), m == 2)
    a = mix(a, ramp(panel, .55 + .1 * b.n(9) + .05 * b.n()), m == 3)
    a = mix(a, np.array([52, 30, 36]), m == 1)
    return tile(name, mix(a, np.array([232, 176, 70]), m == 4))


# Four panes of still cold light; it shines a little by itself, but shows nothing.
def nothing():
    b = Brush(77)
    frame = (abs(X - 63.5) < 5) | (abs(Y - 60) < 4.5) | (np.minimum(X, 127 - X) < 6) | (np.minimum(Y, 127 - Y) < 6)
    a = ramp('5c80a8 86a9c9 b4d0de d8e8e8', .46 + .16 * b.n(3) + .05 * b.n(24) - .0022 * (Y - 40))
    a = mix(a, wood(9, 4, '3a3038 5e4a50 8a7270 b59c90'), frame)
    a = mix(a, np.array([40, 30, 40]), (abs(abs(X - 63.5) - 5) < 1) | (abs(abs(Y - 60) - 4.5) < 1))
    return tile('window_nothing', a, np.where(frame, 0, 20))


# Only ever append here.
def paintings():
    yield balusters()
    yield door('door_red', OAK, '7a1f22 b42c28 d9443a f08064', '9c2826 c83a30 e2604a', 35, 'cross')
    yield door('door_green', OAK, '3c5148 5f7d68 8aa283 b8c6a0', '8c8262 b8ac84 dcd0a8', 36, 'round')
    yield door('door_plank', '4a3436 6e4c48 94685a b98a72', '6a4a44 906858 b58a70 d2ac8c', '7c6a66 a08e84 c4b2a2', 37, 'planks')
    yield door('door_cream', OAK, '8f7c62 b8a27e d6c49c eee0be', '7c93a0 9fb4ba c4d2ce', 38, 'one')
    yield nothing()
