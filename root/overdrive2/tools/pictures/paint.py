"""Materials are painted in linear byte RGB on a torus. Keep pigments, cut-outs
and the least light separate until the final reduction to the machine palette.
All fields wrap, even when used to warp a second field across the join.
"""
import numpy as np
from PIL import Image

Y, X = np.mgrid[:128, :128]
TAU = np.pi * 2


# A string of hex swatches forms a continuous ramp in linear colour.
def ramp(colours, field):
    stops = np.array([list(bytes.fromhex(c)) for c in colours.split()])
    return np.stack([np.interp(field, np.linspace(0, 1, len(ch)), ch)
                     for ch in stops.T], axis=-1)


# A scalar or field can mix two paintings without changing their dimensions.
def mix(a, b, amount):
    f = np.clip(amount, 0, 1)[..., None]
    return a * (1-f) + b * f


# Fold signed coordinates into the nearest copy of a motif.
def wrap(x, period=128):
    return (x + period/2) % period - period/2


# Grey speckle shared by all channels leaves the material hue intact.
def tone(a, value):
    return a + np.asarray(value)[..., None]


# Give every seeded painting its own brush noise, independent of build order.
class Brush:
    # Keep a single random stream per painting.
    def __init__(self, seed):
        self.rng = np.random.default_rng(seed)

    # Interpolate the middle tile only, with enough surrounding samples for cubic taps.
    def n(self, nx=128, ny=None):
        ny = ny or nx
        grain = self.rng.standard_normal((ny, nx)).astype('f')
        if nx == ny == 128:
            return grain
        pad = Image.fromarray(np.pad(grain, 2, mode='wrap'))
        return np.asarray(pad.resize((128, 128), Image.Resampling.BICUBIC,
                                     box=(2, 2, nx+2, ny+2)))

    # Worley field with one jittered nucleus per grid square. The distance gap
    # between two nearest nuclei approximates the width of each fissure.
    def stone(self, nx, ny, x=X, y=Y, jitter=.88):
        u, v = x*nx/128, y*ny/128
        ix, iy = np.floor(u).astype(int), np.floor(v).astype(int)
        seeds = self.rng.uniform(-.5, .5, (ny, nx, 3))
        d1 = d2 = 10
        tint = dx = dy = 0
        for i in (-1, 0, 1):
            for j in (-1, 0, 1):
                a, b = ix+i, iy+j
                sx, sy, c = seeds[b % ny, a % nx].transpose(2, 0, 1)
                p, q = u-a-.5-sx*jitter, v-b-.5-sy*jitter
                d = p*p + q*q
                closer = d < d1
                d2 = np.minimum(d2, np.maximum(d1, d))
                d1 = np.minimum(d, d1)
                tint, dx, dy = (np.where(closer, new, old)
                                for new, old in ((c, tint), (p, dx), (q, dy)))
        return tint, np.sqrt(d2)-np.sqrt(d1), dx, dy

    # Rounded and chipped courses. Offsets and widths vary once per brick,
    # so opposite sides of the tile always agree about the mortar.
    def blocks(self, cols, rows, wear=1):
        w, h = 128/cols, 128/rows
        u = X + wear*(self.n(15)*.75+self.n()*.29)
        v = Y + wear*(self.n(9)*.62+self.n()*.25)
        j = np.floor(v/h).astype(int) % rows
        u += j%2*w*.5
        i = np.floor(u/w).astype(int) % cols
        offsets = self.rng.uniform(-.11, .11, (rows, cols))*w
        l, r = u%w-offsets[j, i], w-u%w+offsets[j, (i+1)%cols]
        i = (i + (r < 0) - (l < 0)) % cols
        a, b = np.minimum(abs(l), abs(r)), abs(wrap(v, h))
        edge = np.minimum(np.minimum(a, b), (a+b-2*wear)*.72)
        return self.rng.uniform(-1, 1, (rows, cols))[j, i], edge


# Supply one tuple format for opaque, luminous and pierced surfaces.
def tile(name, rgb, glow=0, holes=False):
    a = np.clip(np.rint(rgb), 0, 255).astype('B')
    return name, a, np.broadcast_to(glow, a.shape[:2]), np.broadcast_to(holes, a.shape[:2])
