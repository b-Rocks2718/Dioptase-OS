"""A lighthouse in a storm, for the Grand Prix: its walls in two colours, the glass round its lamp, a sea that breaks on a
mole, in two moments."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone


# Sixteen metres by eleven of the tower, whitewashed or red: courses of large stones, streaks of rain and rust, two small
# windows with somebody at home.
def wall(name, dark, mid, light, seed):
    b = Brush(seed)
    row = np.floor(Y / 16)
    x = X + (row % 2) * 10.67
    stone = np.sin(np.floor(x / 21.33) * 12.9898 + row * 78.233) * 43758.5453 % 1
    col = ramp(f'{dark} {mid} {light}', .5 + (stone - .5) * .28 + b.n(5) * .12 + b.n(40) * .04)
    col[((Y % 16) < 1.1) | ((x % 21.33) < 1.1)] *= .78
    streak = (b.n(40, 3) > .55) & (Y > 20)
    col[streak] = mix(col, np.array([84, 74, 78.]), .32)[streak]
    lit = np.zeros(X.shape, bool)
    for cx, cy in ((32, 44), (96, 76)):
        frame = (abs(X - cx) < 8) & (abs(Y - cy) < 14) | (np.hypot(X - cx, Y - cy + 14) < 8)
        pane = (abs(X - cx) < 5.4) & (abs(Y - cy) < 12) | (np.hypot(X - cx, Y - cy + 13) < 5.4)
        col[frame] = [120, 108, 112]
        col[pane] = [255, 214, 120]
        col[pane & ((abs(X - cx) < .9) | (abs(Y - cy) < .9))] = [96, 74, 70]
        lit |= pane & ~((abs(X - cx) < .9) | (abs(Y - cy) < .9))
    return tile(name, tone(col, b.n() * 3), lit * 28)


# The lantern: eight metres by eight of prisms behind bars.
def lantern():
    b = Brush(777)
    ring = abs((Y % 16) - 8) / 8
    col = ramp('d89a40 ffd878 fffbe6', np.clip(1.25 - abs(Y - 64) / 70 - ring * .35 + b.n(9) * .06, 0, 1))
    bar = ((X % 32) < 3) | (Y < 5) | (Y > 122)
    col[bar] = [70, 58, 66]
    return tile('lantern', col, ~bar * 31)


# Fourteen metres by fourteen: the sea goes up a wall and stands over it, and the same a moment later, when it comes down.
def crash(state):
    b = Brush(781 + state)
    u = (X - 63.5) / 64
    if state == 0:
        top = 20 + 60 * u * u + 11 * np.sin(X * TAU / 32 + 1) + b.n(9) * 13 + b.n(24) * 6
        body = Y > top
        loose = (b.n(34) > .62) & (Y > top - 26) & (abs(u) < .9)
    else:
        top = 52 + 34 * u * u + 9 * np.sin(X * TAU / 43 + 2) + b.n(8) * 14 + b.n(22) * 8
        body = (Y > top) & (b.n(15) + b.n(31) * .5 > -.62 + (Y < 80) * .3)
        loose = (b.n(30) > .5) & (Y > 14) & (Y < 100) & (abs(u) < .95)
    fibre = b.n(26, 5) * .5 + b.n(50, 9) * .3
    col = ramp('2c6470 5fa3a8 b4dcd8 f4fffa', np.clip(.86 - (Y - top) / 150 + fibre * .34, 0, 1))
    col[loose & ~body] = [226, 248, 244]
    edge = body & (Y < top + 7)
    col[edge] = [250, 255, 252]
    solid = (body | loose) & (abs(u) < .985)
    return tile(f'crash_{"ab"[state]}', tone(col, b.n() * 4), solid * 12, ~solid)


def paintings():
    yield wall('light_white', '9a9aa0', 'd8d4cc', 'f8f2e4', 771)
    yield wall('light_red', '6a1c20', 'b4302c', 'dc4e3e', 772)
    yield lantern()
    yield crash(0)
    yield crash(1)
