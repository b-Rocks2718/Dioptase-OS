"""The lit window of the lane twice more, with the same sash and leading: somebody stands behind it
and looks out, and then the curtain is drawn. Only ever append here.
"""
import numpy as np
from .paint import Brush, X, Y, mix, ramp, tile, wrap
from .workings import wood


# What lies behind the panes, between sash and lead that are those of window_warm.
def window(name, behind, shine):
    b = Brush(82)
    u, v = abs(wrap(X, 64)), abs(wrap(Y, 64))
    glass = np.minimum(u, v) > 4
    lead = (abs(wrap(X+Y, 32)) < 1.5) | (abs(wrap(X-Y, 32)) < 1.5)
    f = .5+.11*b.n(5)+.045*b.n(22)+.085*((X//64+Y//64) % 2)
    a = mix(wood(2)*.58, behind(b, f), glass & ~lead)
    return tile(name, a, np.where(glass & ~lead, shine(b), 0))


# A head and a pair of shoulders, a little to one side, as one stands who does not want to be seen.
def shape():
    head = ((X-84)/12.5)**2+((Y-47)/15.5)**2 < 1
    neck = (abs(X-85) < 6) & (Y > 55) & (Y < 78)
    back = ((X-88)/29)**2+((Y-112)/42)**2 < 1
    return head | neck | back


def paintings():
    """Yield the painted neighbour-window textures (watched and drawn curtain) for Home."""
    warm = lambda f: ramp('a4522b e39845 ffda81', f)
    yield window('window_watched', lambda b, f: mix(warm(f+.04), ramp('2a1712 43241a', f), shape()),
                 lambda b: np.where(shape(), 0, 20))
    folds = lambda b: .5+.3*np.sin(X/4.1+1.3*np.sin(X/17.))+.07*b.n(9)
    yield window('window_drawn', lambda b, f: ramp('8c3a2a b8593a dd8a50', folds(b)), lambda b: 16)
