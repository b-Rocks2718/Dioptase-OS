"""Build a hollow from a continuous deformed wall, then work inward from its
faces. Exposure tests only look at real neighbours, never across a map seam.
"""
from itertools import product
import numpy as np
from blocks import BLOCKS
from .canvas import SIZE, SHAPE, X, Z, Y, block
from .fields import noise, domain
from .shapes import box, cylinder, cone, ellipsoid, spline, tube

SOLID = np.array(["solid" in b.flags for b in BLOCKS])
SIDE = ((0, 1), (0, -1), (1, 1), (1, -1))
ALL = SIDE + ((2, 1), (2, -1))
RIND = 3


def shift(a, axis, step):
    """Translate by a whole number of blocks, padding with zero."""
    out = np.zeros_like(a)
    if step == 0:
        return a.copy()
    src = slice(None, -step) if step > 0 else slice(-step, None)
    dst = slice(step, None) if step > 0 else slice(None, step)
    out.swapaxes(0, axis)[dst] = a.swapaxes(0, axis)[src]
    return out


def _faces(w, directions):
    """Mask the solid side of a boundary with air or liquid."""
    solid = SOLID[w.type]
    exposed = np.zeros_like(solid)
    for axis, step in directions:
        exposed |= shift(~solid, axis, -step)
    return solid & exposed


def top_faces(w):
    """Find floors, including submerged beds."""
    return _faces(w, ((2, 1),))


def ceiling_faces(w):
    """Find undersides of rock and overhangs."""
    return _faces(w, ((2, -1),))


def wall_faces(w):
    """Find cliff faces in all four compass directions."""
    return _faces(w, SIDE)


def paint(w, faces, material, depth=1):
    """Propagate from the selected faces into contiguous solid, never over air."""
    mask = np.array(faces, bool)
    for _ in range(depth-1):
        adjacent = np.zeros_like(mask)
        for axis, step in ALL:
            adjacent |= shift(mask, axis, step)
        mask |= adjacent & SOLID[w.type]
    w.fill(mask, material)


def scatter(w, faces, density, min_distance, fn):
    """Thin randomly ordered candidates with a spatial hash in three dimensions.
    The callback sees the solid face block, not the adjacent air.
    """
    if not 0 <= density <= 1 or min_distance <= 0:
        raise ValueError(f"invalid scatter density {density} or spacing {min_distance}")
    indices = np.flatnonzero(faces)
    picks = w.rng.choice(indices, int(round(len(indices)*density)), replace=False)
    buckets = {}
    accepted = []
    for x, z, y in zip(*np.unravel_index(picks, SHAPE)):
        p = (int(x), int(y), int(z))
        i, j, k = (int(v//min_distance) for v in p)
        if any(sum((a-b)**2 for a, b in zip(p, q)) < min_distance**2
               for u, v, t in product((-1, 0, 1), repeat=3)
               for q in buckets.get((i+u, j+v, k+t), ())):
            continue
        buckets.setdefault((i, j, k), []).append(p)
        accepted.append(p)
        fn(*p)
    return accepted


def smooth_floor(height):
    """Lower ridges to the highest integer surface with cardinal steps <= 1.
    Two separable min-plus sweeps give the exact Manhattan distance envelope.
    """
    out = np.rint(height).astype(np.int32)
    for a in (out, out.T):
        for order in (a, a[::-1]):
            for i in range(1, len(order)):
                np.minimum(order[i], order[i-1]+1, out=order[i])
    return out


def erode(w, mask, passes=1, exposure=3):
    """Chip away exposed corners in simultaneous passes inside a chosen mask."""
    for _ in range(passes):
        solid = SOLID[w.type]
        count = np.zeros_like(w.type)
        for axis, step in ALL:
            count += shift(~solid, axis, step)
        w.carve(mask & solid & (count >= exposure))


def seal(w, hue="black", bottom=True):
    """Reapply the minimum unbreakable boundary after carving close to an edge."""
    a = w.type
    stone = block("rind_"+hue)
    a[:RIND] = a[-RIND:] = a[:, :RIND] = a[:, -RIND:] = stone
    a[:, :, -RIND:] = stone
    if bottom:
        a[:, :, :RIND] = stone


def cavern(w, hue="green", floor=32, material="mudstone", bottom=True,
           bands=None, center=(120, 65, 120), radii=(112, 54, 111)):
    """Open one great chamber. Use a 2D floor height or None for a deep world.
    Bands run from the inside out, with the final colour filling the exterior.
    """
    x, z = np.ogrid[:SIZE, :SIZE]
    u, v = domain(x, z, strength=15, scale=54, seed=w.seed)
    cx, cy, cz = center
    rx, ry, rz = radii
    # Ripple the cross-section slowly with height so the strata turn together.
    radial = np.float32(((u-cx)/rx)**2+((v-cz)/rz)**2)
    rise = noise(x, z, scale=38, seed=w.seed+4, octaves=2)*9
    dy = (Y.astype(np.float32)-cy-rise[:, :, None])/ry
    d = (np.sqrt(radial[:, :, None]+dy**2)-1)*min(radii)
    d += 1.4*np.sin(.18*Y + .036*X - .025*Z)
    if bands is None:
        bands = [(hue, 3), ("opal", 1), (hue, 6), ("black", 6)]
    w.type.fill(block("rind_"+bands[-1][0]))
    start = 0
    for colour, thickness in bands:
        w.fill((d >= start) & (d < start+thickness), "rind_"+colour)
        start += thickness
    w.carve(d < 0)
    if floor is not None:
        w.fill((d < 0) & (Y <= np.asarray(floor)[..., None]), material)
    if not bottom:
        w.carve((d < 0).any(axis=2)[..., None] & (Y < cy) & ((Y < RIND) | (d >= 0)))
    seal(w, bands[-1][0], bottom)


def cluster(w, foot, hue="green", height=12, count=5, down=False):
    """Grow a sheaf of splayed prisms with shorter satellites around a spear."""
    x, y, z = foot
    sign = -1 if down else 1
    phase = w.rng.uniform(0, 2*np.pi)
    for i in range(count):
        angle = phase + 2*np.pi*i/max(1, count-1)
        length = height*(w.rng.uniform(.38, .84) if i else 1)
        lean = length*(.55 if i else .08)
        tip = np.array([x+np.cos(angle)*lean, y+sign*length, z+np.sin(angle)*lean])
        neck = .24*np.array(foot)+.76*tip
        r = max(1, length*.12)
        w.fill(cylinder(foot, neck, r), "crystal_"+hue)
        w.fill(cone(neck, tip, r, .55), "crystal_"+hue)


def dripstone(w, foot, roof, radius=5, material="stone", gap=8):
    """Align a slender pendant with the blunter mound its drips have built."""
    x, y, z = foot
    mid = y+(roof-y-gap)*.4
    w.fill(cone(foot, (x, mid, z), radius, .8), material)
    w.fill(cone((x, roof, z), (x, mid+gap, z), radius*.83, .5), material)


def terrace(w, height, step=5, material="cliff", base=3, mask=True):
    """Raise flat benches within a footprint, returning the quantized top."""
    h = np.floor(np.asarray(height)/step)*step
    w.fill(np.asarray(mask)[..., None] & (Y >= base) & (Y <= h[..., None]), material)
    return h


def ledge(w, points, width=6, depth=3, material="stone"):
    """A level shelf with a rounded lip tracing a horizontal spline."""
    y = points[0][1]
    w.fill(tube(points, width/2).mask() & (Y <= y) & (Y > y-depth), material)


def gallery(w, points, width=5, height=6):
    """Cut a flat-footed passage with rounded vault, including slope changes.
    Densely sampled centres give a connected 3 by 4 minimum walking envelope.
    """
    knots = spline(points)
    last = None
    for a, b in zip(knots, knots[1:]):
        for p in np.linspace(a, b, int(np.ceil(np.abs(b-a).sum()*2))+2):
            x, y, z = map(int, np.rint(p))
            if last == (x, y, z):
                continue
            last = x, y, z
            r = max(1, (width-1)//2)
            h = max(4, height)
            w.carve(box((x-r, y, z-r), (x+r, y+h-2, z+r)))
            w.carve(box((x-max(1,r-1), y+h-1, z-max(1,r-1)),
                        (x+max(1,r-1), y+h-1, z+max(1,r-1))))


def chimney(w, foot, top, radius=3):
    """Bore a vertical shaft to the requested level."""
    w.carve(cylinder(foot, (foot[0], top, foot[2]), radius))


def rooms(w, centers, radii=(9, 6, 9), passages=None):
    """Hollow linked chambers. Centres are at foot level on the route."""
    for x, y, z in centers:
        room = ellipsoid((x, y+2, z), radii)
        w.carve(room.mask() & (Y >= y))
    for path in (passages if passages is not None else zip(centers, centers[1:])):
        gallery(w, path)
