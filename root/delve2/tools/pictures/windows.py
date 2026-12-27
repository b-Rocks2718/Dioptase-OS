"""The two windows of the House again, with the same leading: behind one of them it is the colour
of deep water, and behind the other nobody has lit a lamp yet. Only ever append here.
"""
import numpy as np
from .paint import Brush, X, Y, mix, ramp, tile, wrap
from .workings import wood


# Sash, lead and unevenness are those of window_warm, stroke for stroke.
def window(name, colours, shine, sash):
    b = Brush(82)
    u, v = abs(wrap(X, 64)), abs(wrap(Y, 64))
    glass = np.minimum(u, v) > 4
    lead = (abs(wrap(X+Y, 32)) < 1.5) | (abs(wrap(X-Y, 32)) < 1.5)
    f = .5+.11*b.n(5)+.045*b.n(22)+.085*((X//64+Y//64) % 2)
    a = mix(wood(2)*sash, ramp(colours, f), glass & ~lead)
    return tile(name, a, np.where(glass & ~lead, shine, 0))


def paintings():
    """Yield the glowing sea-window and unlit dark-window facade textures."""
    yield window('window_sea', '1d7f86 46c9bd b4fbe0', 20, .58)
    yield window('window_dark', '55617a 6b7892 8f9ab0', 0, .8)
