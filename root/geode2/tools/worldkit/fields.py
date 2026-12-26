"""Vectorized, coordinate-stable fields. Hashing lattice coordinates instead
of drawing random arrays makes a small quarry agree with the whole map.
"""
from itertools import product
import numpy as np

# Odd multipliers mix the lattice dimensions before the final integer avalanche.
PRIMES = (0x9E3779B1, 0x85EBCA77, 0xC2B2AE3D)


@np.errstate(over="ignore")
def _hash(coords, seed):
    """Wrap signed lattice coordinates modulo 2**32, including west of zero."""
    h = np.array(seed & 0xffffffff, np.uint32)
    for c, p in zip(coords, PRIMES):
        h = h ^ (c.astype(np.uint32) * np.uint32(p))
    h ^= h >> 16
    h *= np.uint32(0x7feb352d)
    h ^= h >> 15
    h *= np.uint32(0x846ca68b)
    return h ^ (h >> 16)


def _lattice(coords, scale):
    """Keep sparse axes sparse until a corner needs all coordinates."""
    if len(coords) not in (2, 3) or np.any(np.asarray(scale) <= 0):
        raise ValueError("noise requires two or three coordinates and positive scale")
    q = [np.asarray(c, np.float32)/s for c, s in zip(coords, np.broadcast_to(np.float32(scale), len(coords)))]
    cells = [np.floor(a).astype(np.int32) for a in q]
    return cells, [a-c.astype(np.float32) for a, c in zip(q, cells)]


def _gradient(coords, scale, seed):
    """Interpolate random signed diagonal gradients with a quintic fade."""
    cells, f = _lattice(coords, scale)
    blend = [a*a*a*(a*(a*6-15)+10) for a in f]
    out = np.zeros(np.broadcast_shapes(*(a.shape for a in f)), np.float32)
    for corner in product((0, 1), repeat=len(coords)):
        h = _hash([a+b for a, b in zip(cells, corner)], seed)
        dot, weight = 0, 1
        for i, b in enumerate(corner):
            dot = dot + (f[i]-b)*(1-2*((h >> i) & 1).astype(np.float32))
            weight = weight * (blend[i] if b else 1-blend[i])
        out += dot*weight
    return out


def noise(*coords, scale=24, seed=1, octaves=1, ridged=False):
    """Sample 2D or 3D gradient noise, halving wavelength and weight per octave."""
    if octaves < 1:
        raise ValueError(f"expected at least one octave, got {octaves}")
    total = 0
    for i in range(octaves):
        n = _gradient(coords, np.float32(scale)/(2**i), seed+i)
        total = total + (1-np.abs(n) if ridged else n)/(2**i)
    return total/(2-2.**(1-octaves))


def worley(*coords, scale=24, seed=1):
    """Return distance in cell units and the nearest site's stable uint32 ID.
    Beyond the second ring no site can beat the containing cell's diagonal.
    """
    cells, f = _lattice(coords, scale)
    shape = np.broadcast_shapes(*(a.shape for a in f))
    best = np.full(shape, np.inf, np.float32)
    ids = np.zeros(shape, np.uint32)
    for delta in product(range(-2, 3), repeat=len(coords)):
        q = [a+b for a, b in zip(cells, delta)]
        h = _hash(q, seed)
        ds = 0
        for i, b in enumerate(delta):
            jitter = ((h >> (10*i)) & 1023).astype(np.float32)/1024
            ds = ds + (f[i]-b-jitter)**2
        np.copyto(ids, h, where=ds < best)
        np.minimum(best, ds, out=best)
    return np.sqrt(best), ids


def domain(*coords, strength=6, scale=32, seed=1):
    """Distort a sampling grid with independent displacements along each axis."""
    return tuple(c + strength*noise(*coords, scale=scale, seed=seed+i) for i, c in enumerate(coords))


def heightmap(base=32, relief=8, **options):
    """Generate a full x,z terrain map in blocks, ready for smooth_floor."""
    from .canvas import SIZE
    x, z = np.ogrid[:SIZE, :SIZE]
    return base + relief*noise(x, z, **options)


def strata(tilt=(0, 0), bands=(("stone", 5), ("slate", 2)), fault=0):
    """Make a dipping sequence of (material, thickness) bands. An optional
    x,z function offsets the layers across a fault or fold.
    """
    from .canvas import block
    palette = np.repeat([block(name) for name, _ in bands], [n for _, n in bands])

    def layers(x, y, z):
        """Use modulo for the layers below the reference plane as well."""
        shift = fault(x, z) if callable(fault) else fault
        return palette[np.floor(y-tilt[0]*x-tilt[1]*z-shift).astype(int) % len(palette)]
    return layers


def surface_material(height, skin="moss", earth="loam", rock="mudstone", depth=3, slope=1.5):
    """Bare steep faces expose the rock beneath a thin mantle of soil."""
    from .canvas import block
    steep = np.hypot(*np.gradient(np.asarray(height, float))) > slope

    def material(x, y, z):
        """Height denotes the top occupied voxel."""
        d = height[x, z]-y
        return np.where(steep[x, z] | (d >= depth), block(rock), np.where(d < 1, block(skin), block(earth)))
    return material
