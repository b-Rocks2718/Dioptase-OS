"""Paving that already has on it what else would be laid over it: a picture with holes over the road costs the road twice."""
import numpy as np
from .paint import Brush, X, Y, mix, tile
from .road import paving


def net():
    """Eight metres of wet asphalt under the yellow net of a crossing."""
    b = Brush(8)
    line = (((X + Y) % 32 < 5) | ((X - Y) % 32 < 5)) & (b.n(30) < 1.35)
    return tile('wet_net', mix(paving(True), [246, 196, 46], line), line * 12)


def track():
    """Four metres of wet asphalt with the two rails of a tram."""
    t = np.minimum(abs(X - 28), abs(X - 100))
    col = paving(True)
    col[t < 6] = [34, 32, 46]
    col[t < 3] = [206, 212, 232]
    return tile('wet_track', col, np.where(t < 3, 8, 0))


def paintings():
    """In this order for good."""
    yield net()
    yield track()
