"""A family of old buildings with projecting stone courses, recessed openings
and bronze accents. Endpoints and origins are occupied blocks unless noted.
"""
from contextlib import contextmanager
import numpy as np
from .canvas import block, SIZE, HEIGHT
from .shapes import box, cylinder, cone, ellipsoid, tube, warp
from .fields import noise
from .terrain import ALL, SOLID, shift


def brick(w, a, b, material="old_brick"):
    """Fill an inclusive cuboid, clipping before taking a fast array slice."""
    w.type[box(a, b).bounds] = block(material)


def stamp(w, origin, layers, key, turn=0, mirror=False):
    """Stack text layers bottom first. Spaces preserve the underlying world,
    and each clockwise quarter turn is about the footprint before placement.
    """
    x, y, z = origin
    a = np.array([[list(row) for row in layer] for layer in layers]).transpose(2, 1, 0)
    a = np.rot90(a[::-1] if mirror else a, turn, axes=(0, 1))
    for symbol in np.unique(a):
        if symbol != " ":
            dx, dz, dy = np.nonzero(a == symbol)
            xx, zz, yy = dx+x, dz+z, dy+y
            ok = (xx >= 0) & (xx < SIZE) & (zz >= 0) & (zz < SIZE) & (yy >= 0) & (yy < HEIGHT)
            w.type[xx[ok], zz[ok], yy[ok]] = block(key[symbol])


def rubble(w, pos, count=12, radius=4, material="old_brick"):
    """Drop broken masonry onto the first support below a sampled position."""
    x, y, z = pos
    for dx, dz in np.rint(w.rng.normal(0, radius/2, (count, 2))).astype(int):
        _drop(w, x+dx, y, z+dz, block(material))


def _drop(w, x, y, z, value):
    """A piece that falls into a bottomless column is lost."""
    if 0 <= x < SIZE and 0 <= z < SIZE:
        col = w.type[x, z, :min(y+1, HEIGHT)]
        supports = np.flatnonzero(SOLID[col])
        if len(supports) and supports[-1]+1 < len(col):
            col[supports[-1]+1] = value


def collapse(w, a, b, mask=None):
    """Drop unsupported masonry in an inclusive building box. The lowest
    course and any pre-existing solid outside the selected pieces are anchors.
    Reachability through face contacts preserves real arches and cantilevers.
    """
    from blocks import BLOCKS
    bounds = box(a, b).bounds
    view = w.type[bounds]
    if not view.size:
        return 0
    if mask is None:
        mask = np.array([b.name.startswith("old_") for b in BLOCKS])[view]
    solid = SOLID[view]
    supported = solid & ~mask
    supported[:, :, 0] = solid[:, :, 0]
    front = supported
    while front.any():
        next_layer = np.zeros_like(front)
        for axis, step in ALL:
            next_layer |= shift(front, axis, step)
        front = next_layer & solid & ~supported
        supported |= front
    idx = np.nonzero(solid & ~supported)
    pieces = view[idx]
    view[idx] = 0
    x, z, y = (v+s.start for v, s in zip(idx, bounds))
    for n in y.argsort():
        _drop(w, x[n], y[n], z[n], pieces[n])
    return len(pieces)


@contextmanager
def ruins(w, a, b, ruin):
    """Weather only newly laid blocks. Remove coherent patches, then settle
    their stones from low to high near the original column.
    """
    if not 0 <= ruin <= 1:
        raise ValueError(f"ruin must be in [0,1], got {ruin}")
    if not ruin:
        yield
        return
    bounds = box(a, b).bounds
    view = w.type[bounds]
    before = view.copy()
    yield
    i, j, k = np.nonzero((view != before) & SOLID[view])
    x, z, y = (v+s.start for v, s in zip((i, j, k), bounds))
    damage = noise(x, y, z, scale=6, seed=int(w.rng.integers(1 << 30)))
    broken = damage + k/max(1, view.shape[2])*.45 > 1.05-ruin*1.6
    idx = i[broken], j[broken], k[broken]
    pieces = view[idx]
    view[idx] = before[idx]
    x, y, z = x[broken], y[broken], z[broken]
    offsets = w.rng.integers(-2, 3, (len(x), 2))
    for n in y.argsort():
        _drop(w, x[n]+offsets[n, 0], y[n], z[n]+offsets[n, 1], pieces[n])
    collapse(w, a, b, mask=(view != before))


def pillar(w, foot, height=8, radius=1, material="old_pillar", ruin=0):
    """A narrower shaft sits between square plinth and projecting capital."""
    x, y, z = foot
    r = radius
    with ruins(w, (x-r, y, z-r), (x+r, y+height-1, z+r), ruin):
        w.fill(cylinder(foot, (x, y+height-1, z), max(.4, r-.35)), material)
        for h in (y, y+height-1):
            brick(w, (x-r, h, z-r), (x+r, h, z+r), "old_carved")


def _line(a, b):
    """Rasterize a straight horizontal run in either direction."""
    n = max(abs(a[0]-b[0]), abs(a[2]-b[2]))
    return np.rint(np.linspace(a, b, n+1)).astype(int)


def arch(w, a, b, height=10, width=3, ruin=0):
    """Spring a corbelled arch between two equal-height feet."""
    line = _line(a, b)
    r = width//2
    with ruins(w, np.minimum(a, b)-[r, 0, r], np.maximum(a, b)+[r, height, r], ruin):
        for i, (x, y, z) in enumerate(line):
            t = 2*i/max(len(line)-1, 1)-1
            rise = round((height-2)*np.sqrt(max(0, 1-t*t)))
            bottom = y if not rise else y+rise-1
            brick(w, (x-r, bottom, z-r), (x+r, y+height-1, z+r))
        brick(w, np.minimum(a, b)+[-r, height, -r], np.maximum(a, b)+[r, height, r], "old_slab")


def bridge(w, a, b, width=5, sag=3, material="planks"):
    """Deck endpoints are the top walking blocks. Handrails trace the sag."""
    line = _line(a, b)
    along_x = abs(a[0]-b[0]) >= abs(a[2]-b[2])
    for i, (x, y, z) in enumerate(line):
        t = i/max(1, len(line)-1)
        h = y-round(4*sag*t*(1-t))
        for j in range(width):
            off = j-width//2
            u, v = (x, z+off) if along_x else (x+off, z)
            edge = j in (0, width-1)
            brick(w, (u, h, v), (u, h, v), "beam" if edge else material)
            if edge:
                brick(w, (u, h+1, v), (u, h+1+(i%5 == 0), v), "ropework")


def stairs(w, points, width=2, material="old_slab"):
    """Connect axis-aligned landings. Each tread rises by at most one block."""
    for a, b in zip(points, points[1:]):
        line = _line(a, b)
        if (a[0] != b[0] and a[2] != b[2]) or abs(b[1]-a[1]) >= len(line):
            raise ValueError(f"stairs {a} to {b} need a straight run at least as long as the rise")
        for x, y, z in line:
            dx, dz = (width-1, 0) if a[0] == b[0] else (0, width-1)
            brick(w, (x, y-1, z), (x+dx, y, z+dz), material)


def ladder(w, foot, height, material="ropework"):
    """A climbable strip with air required alongside it."""
    from blocks import BLOCKS
    if "climb" not in BLOCKS[block(material)].flags:
        raise ValueError(f"ladder at {foot} requires a climbable block, got {material}")
    brick(w, foot, np.add(foot, (0, height-1, 0)), material)


def wall(w, a, b, height=6, ruin=0):
    """A capped wall with buttresses at regular intervals."""
    with ruins(w, np.minimum(a,b)-[1,0,1], np.maximum(a,b)+[1,height,1], ruin):
        for i, (x, y, z) in enumerate(_line(a, b)):
            brick(w, (x, y, z), (x, y+height-1, z))
            brick(w, (x, y+height, z), (x, y+height, z), "old_carved")
            if i%7 == 0:
                pillar(w, (x, y, z), height+1)


def colonnade(w, a, b, height=8, spacing=6, ruin=0):
    """Set a continuous lintel on evenly spaced free-standing columns."""
    line = _line(a, b)
    with ruins(w, np.minimum(a,b)-[1,0,1], np.maximum(a,b)+[1,height,1], ruin):
        for p in np.rint(np.linspace(a, b, max(2, round(len(line)/spacing)+1))).astype(int):
            pillar(w, p, height)
        for x, y, z in line:
            brick(w, (x, y+height, z), (x, y+height, z), "old_slab")


def gateway(w, a, b, height=10, ruin=0):
    """A high arched opening crowned by an illuminated keystone."""
    arch(w, a, b, height, ruin=ruin)
    x, y, z = (np.add(a, b)//2).astype(int)
    brick(w, (x-1, y+height+1, z-1), (x+1, y+height+1, z+1), "old_carved")
    brick(w, (x, y+height+2, z), (x, y+height+2, z), "old_window")


def house(w, origin, size=(11, 7, 10), ruin=0, south=True):
    """Build a plastered house with a tiled floor, recessed door and stepped roof."""
    x, y, z = origin
    dx, h, dz = size
    u, v = x+dx-1, z+dz-1
    with ruins(w, (x-1, y, z-1), (u+1, y+h+dx//2+1, v+1), ruin):
        brick(w, origin, (u, y+h-1, v), "old_plaster")
        brick(w, (x+1, y+1, z+1), (u-1, y+h-1, v-1), "air")
        brick(w, origin, (u, y, v), "old_tile")
        for i in (x, u):
            for j in (z, v):
                pillar(w, (i, y, j), h, 0)
        for j in (z, v):
            for i in (x+2, u-2):
                brick(w, (i, y+2, j), (i, y+3, j), "old_window")
        door = v if south else z
        brick(w, (x+dx//2-1, y+1, door), (x+dx//2+1, y+4, door), "air")
        for k in range(dx//2+2):
            brick(w, (x-1+k, y+h+k, z-1), (u+1-k, y+h+k, v+1), "old_roof")


def tower(w, center, height=22, radius=6, ruin=0):
    """A hollow watchtower with a south door and continuous inside ladder.
    Its roof hatch is wide enough to step off from the climbable face.
    """
    x, y, z = center
    r, top = radius, y+height
    with ruins(w, (x-r-1, y, z-r-1), (x+r+1, top+3, z+r+1), ruin):
        w.fill(cylinder(center, (x, top, z), r), "old_brick")
        w.carve(cylinder((x, y+1, z), (x, top-1, z), r-1))
        brick(w, (x-1, y+1, z+r-2), (x+1, y+5, z+r), "air")
        for h in range(y+7, top-1, 6):
            for j in (-r, r):
                brick(w, (x+j-1, h, z), (x+j+1, h+2, z), "air")
                brick(w, (x, h, z+j), (x, h+2, z+j), "old_window")
        w.fill(cylinder((x, top-1, z), (x, top, z), r+1), "old_slab")
        for i in range(12):
            angle = i*np.pi/6
            u, v = x+round(r*np.cos(angle)), z+round(r*np.sin(angle))
            brick(w, (u, top+1, v), (u, top+2, v), "old_carved")
        brick(w, (x-1, top-1, z-r+1), (x+1, top, z-r+3), "air")
        ladder(w, (x, y+1, z-r+1), height+1)


def root(w, points, r0=3, r1=.6, material="oldroot", branches=3):
    """Taper a woody spline and fork it at interior knots."""
    w.fill(tube(points, r0, r1), material)
    for i in range(branches):
        a = np.float32(points[1+i%max(1, len(points)-2)])
        offset = w.rng.uniform(-7, 7, 3)
        offset[1] = -abs(offset[1])
        w.fill(tube([a, a+offset, a+offset*1.6+[0, -3, 0]], max(1, r0*.5), .7), material)


def tree(w, foot, height=12, foliage="leaves"):
    """Fork a slightly wind-bent trunk beneath three overlapping crowns."""
    x, y, z = foot
    w.fill(cone(foot, (x+1, y+height, z), max(1, height/8), .7), "log")
    for dx, dy, dz in ((-3, -2, 1), (3, -1, -2), (1, 1, 1)):
        tip = (x+dx, y+height+dy, z+dz)
        w.fill(tube([(x, y+height//2, z), tip], 1.3, .7), "log")
        w.fill(ellipsoid(tip, (height*.31, height*.26, height*.31)), foliage)


def mushroom(w, foot, kind="red", height=14):
    """A fluted base and bent stem under a broad, abruptly cut gill plane."""
    x, y, z = foot
    r = height*{"red": .46, "blue": .59, "pale": .35}[kind]
    dx, dz = w.rng.integers(-2, 3, 2)
    h = y+round(.77*height)
    w.fill(cone(foot, (x, y+height*.34, z), max(1, height*.19), height*.08), "stem")
    w.fill(tube([foot, (x, y+height*.35, z), (x+dx, h, z+dz)], max(1, height*.09)), "stem")
    cap = ellipsoid((x+dx, h, z+dz), (r, max(1, y+height-h), r))
    from .shapes import intersect, slab
    w.fill(intersect(cap, slab(h, y+height)), "cap_"+kind)


def vein(w, a, b, material, host="stone", tilt=(.25, -.2), thickness=2):
    """Expose a warped mineral seam only where the host rock remains."""
    bounds = box(a, b).bounds
    view = w.type[bounds]
    x, z, y = (np.arange(s.start, s.stop) for s in bounds)
    x, z = x[:, None], z[None, :]
    mid = (a[1]+b[1])/2 + (x-a[0])*tilt[0] + (z-a[2])*tilt[1]
    mid += noise(x, z, scale=11, seed=w.seed)*4
    view[(view == block(host)) & (abs(y-mid[..., None]) <= thickness/2)] = block(material)


def boulder(w, center, radii, material="mossrock"):
    """Round a weathered outcrop with two scales of surface displacement."""
    w.fill(warp(ellipsoid(center, radii), lambda x, y, z: noise(x, y, z, scale=7, seed=w.seed, octaves=2), 1.4), material)
