"""Separate authored standing water from replenished spring flow. Lakes are
six-connected basin fills. Flow is recomputed top down after source changes.
"""
import numpy as np
from .canvas import SIZE, HEIGHT, SHAPE, block
from .terrain import SIDE, shift
from .shapes import spline

WATER, FALL, SPRING = map(block, ("water", "fall", "spring"))
SPREAD = 7


def lake(w, seed, level, bounds=None):
    """Flood through air at or below level, from a submerged x,y,z point.
    Return the first escape coordinate without changing the world on a leak.
    Optional x,z escape limits catch an opening into another hollow.
    """
    x, y, z = seed
    if not (0 <= x < SIZE and 0 <= z < SIZE and 0 <= y <= level < HEIGHT):
        raise ValueError(f"lake seed {seed} must be inside the world at or below level {level}")
    if bounds is None:
        bounds = (0, 0, SIZE-1, SIZE-1)
    lo, near, hi, far = bounds
    # A false halo means the linear offsets can visit every edge without wrapping.
    inside = np.pad((w.type == 0) | (w.type == WATER), 1)
    inside[:, :, level+2:] = False
    if not inside[x+1, z+1, y+1]:
        raise ValueError(f"lake seed {seed} is block {w.type[x,z,y]}, expected air or water")
    wet = np.zeros_like(inside)
    frontier = np.array([np.ravel_multi_index((x+1, z+1, y+1), inside.shape)])
    steps = np.array([s*d for s in inside.strides for d in (-1, 1)])
    while frontier.size:
        i, j, k = (v-1 for v in np.unravel_index(frontier, inside.shape))
        escape = (i <= lo) | (i >= hi) | (j <= near) | (j >= far) | (k == 0)
        if escape.any():
            n = escape.argmax()
            return int(i[n]), int(k[n]), int(j[n])
        wet.ravel()[frontier] = True
        candidates = (frontier[:, None]+steps).ravel()
        frontier = np.unique(candidates[inside.ravel()[candidates] & ~wet.ravel()[candidates]])
    w.type[wet[1:-1, 1:-1, 1:-1]] = WATER
    return None


def river(w, points, width=5, depth=2, headroom=5, bed="slate"):
    """Cut a descending channel. Knot heights are water blocks, not bank tops.
    Monotone interpolation avoids spline overshoot in the water surface.
    """
    p = np.asarray(points)
    if np.any(np.diff(p[:, 1]) > 0):
        raise ValueError(f"river must run downhill, got levels {p[:,1]}")
    line = spline(p[:, (0, 2)])
    levels = np.interp(np.linspace(0, len(p)-1, len(line)), np.arange(len(p)), p[:, 1])
    radius = width/2
    x, z = np.ogrid[:SIZE, :SIZE]
    h = np.full((SIZE, SIZE), HEIGHT, np.int16)
    for a, b, u, v in zip(line, line[1:], levels, levels[1:]):
        d = b-a
        t = np.clip(((x-a[0])*d[0]+(z-a[1])*d[1])/max(1e-6, d@d), 0, 1)
        dist = np.hypot(x-a[0]-d[0]*t, z-a[1]-d[1]*t)
        use = dist <= radius
        h[use] = np.minimum(h[use], np.rint(u+(v-u)*t[use]))
    i, j = np.nonzero(h < HEIGHT)
    y = h[i, j]
    if y.min() < depth or y.max()+headroom >= HEIGHT:
        raise ValueError(f"river levels {p[:,1]} leave insufficient depth or headroom")
    # A step in the channel exposes a vertical sheet. Distinguish that lip
    # from still water so the level checker can flag genuinely missing banks.
    lower = np.zeros_like(h, bool)
    for axis, step in SIDE:
        adjacent = shift(h, axis, step)
        lower |= (adjacent > 0) & (adjacent < h)
    w.type[i, j, y-depth] = block(bed)
    for offset in range(1-depth, headroom+1):
        w.type[i, j, y+offset] = WATER if offset <= 0 else 0
    lip = lower[i, j]
    w.type[i[lip], j[lip], y[lip]] = FALL


def waterfall(w, lip, bottom, width=3, axis="x"):
    """Pour a curtain from a horizontal lip into a pool at bottom."""
    x, top, z = lip
    if not 0 <= bottom < top < HEIGHT:
        raise ValueError(f"waterfall lip {lip} must stand above pool at {bottom}")
    for off in range(width):
        dx, dz = (off-width//2, 0) if axis == "x" else (0, off-width//2)
        if 0 <= x+dx < SIZE and 0 <= z+dz < SIZE:
            w.type[x+dx, z+dz, bottom+1:top+1] = FALL


def _rain(w):
    """Compact loose water within each vertical air gap. A column open to the
    deep loses its water. Solid blocks and authored fall curtains stop a drop.
    """
    pool = w.type == WATER
    barrier = (w.type != 0) & ~pool
    if not pool.any():
        return
    # Stable column order lets us count earlier drops in the same gap without
    # iterating over either blocks or the depth of a tall shaft.
    x, z, y = np.nonzero(pool)
    floor = np.maximum.accumulate(np.where(barrier, np.arange(HEIGHT, dtype=np.int16), -1), axis=2)[x,z,y]
    gap = (x*SIZE+z)*HEIGHT+floor
    seq = np.arange(len(gap))
    rank = seq-np.maximum.accumulate(np.where(np.r_[True, np.diff(gap) != 0], seq, 0))
    kept = floor >= 0
    w.type[pool] = 0
    w.type[x[kept], z[kept], (floor+1+rank)[kept]] = WATER


def settle(w):
    """Drop unsupported water, then rebuild live flow around authored pools.
    A spring emits to air below it first. Supported streams can run seven
    cells per landing. No water generated by this call becomes a new source.
    """
    if hasattr(w, "_flow"):
        w.type[w._flow & ((w.type == FALL) | (w.type == WATER))] = 0
    _rain(w)
    w._flow = np.zeros(SHAPE, bool)
    arriving = np.zeros((SIZE, SIZE), bool)
    for y in reversed(range(HEIGHT)):
        layer = w.type[:, :, y]
        sources = (layer == SPRING) | (layer == WATER)
        if not arriving.any() and not sources.any():
            continue
        support = w.type[:, :, y-1] != 0 if y else np.zeros_like(arriving)
        wet = arriving & (layer == 0)
        active = (wet | sources) & support
        for _ in range(SPREAD):
            if not active.any():
                break
            spread = np.zeros_like(active)
            for axis, step in SIDE:
                spread |= shift(active, axis, step)
            fresh = spread & (layer == 0) & ~wet
            wet |= fresh
            active = fresh & support
        layer[wet & support] = WATER
        layer[wet & ~support] = FALL
        w._flow[:, :, y] = wet
        arriving = (sources | wet) & ~support
    return int(w._flow.sum())
