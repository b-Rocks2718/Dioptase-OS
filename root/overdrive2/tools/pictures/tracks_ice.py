"""Inside a glacier: walls through which daylight comes, deep ice, a run polished by runners with red lines on it, crystals,
a cloth of northern light, a mouth of blue."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .tracks_noon import K, drawn, scaled


def glacier(name, colours, seed, least, crack):
    """Twelve metres of ice in layers, with cracks that catch the light."""
    b = Brush(seed)
    y = Y + b.n(4) * 5 + b.n(11) * 2
    layer = .5 + .28 * np.sin(y * TAU / 64) + .16 * np.sin(y * TAU / 25.6 + b.n(3)) + b.n(9, 30) * .07
    col = ramp(colours, np.clip(layer, 0, 1))
    line = (abs(b.n(6) + .45 * b.n(15)) < .045) | (abs(b.n(5) - .4 * b.n(13)) < .035)
    col[line] = crack
    bubble = b.n(40) > 2.4
    col[bubble] = mix(col, crack, .6)[bubble]
    return tile(name, tone(col, b.n() * 3), np.where(line, min(least + 4, 20), least))


def run():
    """Four metres of the run: pale ice, scratches along it, a thin red line at one side and a blue one at the other."""
    b = Brush(103)
    col = ramp('5a98c4 78b8da 9cd4ea', .5 + b.n(3, 14) * .22 + b.n(40, 4) * .1)
    col[b.n(80, 3) > 1.7] = [246, 252, 255]
    col[b.n(90, 2) < -1.9] = [110, 160, 196]
    x = X
    col[(x > 3) & (x < 7)] = [226, 64, 72]
    col[(x > 120) & (x < 124)] = [40, 110, 190]
    return tile('ice_run', tone(col, b.n() * 3), 8)


def crystals(d, rng):
    """A cluster of crystals, six points of light blue."""
    for x, lean, high, wide in ((30, -16, 62, 11), (98, 18, 58, 11), (46, -8, 92, 14), (82, 9, 88, 14), (64, 1, 118, 17), (64, 0, 50, 12)):
        t = (x + lean, 128 - high)
        k = high / 118
        d.polygon(scaled([(x - wide, 128), (t[0] - wide * .55, t[1] + 16), t, (x, 128)]), (int(90 + 60 * k), int(190 + 30 * k), 240, 255))
        d.polygon(scaled([(x + wide, 128), (t[0] + wide * .55, t[1] + 16), t, (x, 128)]), (int(170 + 60 * k), 236, 255, 255))
        d.line(scaled([(x, 128), t]), (240, 252, 255, 255), K)


def aurora():
    """A curtain of northern light: folds that hang down and fade."""
    b = Brush(104)
    fold = X + 9 * np.sin(Y / 21) + b.n(4, 2) * 7
    ray = .5 + .5 * np.sin(fold * TAU / 32) * np.cos(fold * TAU / 128 + 1)
    low = 96 + 12 * np.sin(X * TAU / 128) + 6 * np.sin(X * TAU / 42.7)
    fade = np.clip((low - Y) / 90, 0, 1)
    strong = np.where(Y > low, 0, (1 - fade) ** .8 * (.35 + .65 * ray))
    col = mix([70, 250, 170], [150, 90, 240], np.clip(fade * 1.5 - .15, 0, 1))
    grain = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])[Y % 4, X % 4] / 16
    return tile('aurora', col * (.45 + .55 * strong[..., None]), 24, strong < .16 + grain * .62)


def paintings():
    """In this order for good."""
    yield glacier('ice_day', '3f9ed6 7ccdf0 bfeefa f2ffff', 101, 16, [255, 255, 255])
    yield glacier('ice_deep', '0c2a5e 164a8c 2270b4 4aa6da', 102, 8, [170, 232, 255])
    yield run()
    yield drawn('crystal', crystals, 105, 2, 16)
    yield aurora()
