"""An offline movement graph over possible foot positions. A directed edge
preserves the difference between walking off a cliff and walking back up it.
The graph deliberately excludes digging, placing blocks and running jumps.
"""
from dataclasses import dataclass
from itertools import permutations, product
import numpy as np
from blocks import BLOCKS
from .canvas import HEIGHT, SIZE, SHAPE, Y, block
from .terrain import SOLID, SIDE, shift
from .water import WATER, FALL

RUN_LIMIT = 7
JUMP = 4
CLIMB = np.array(["climb" in b.flags for b in BLOCKS])
CLEAR = np.array(["clear" in b.flags for b in BLOCKS])
LOOSE = np.array(["loose" in b.flags for b in BLOCKS])
DIG = np.array([b.dig for b in BLOCKS])


def _flood(n, src, dst, start):
    """Breadth-first traversal of compressed rows, one whole frontier per pass."""
    seen = np.zeros(n, bool)
    if start < 0:
        return seen
    order = src.argsort(kind="stable")
    neighbours = dst[order]
    offsets = np.r_[0, np.bincount(src, minlength=n).cumsum()]
    front = np.array([start])
    seen[start] = True
    while front.size:
        starts = offsets[front]
        lengths = offsets[front+1]-starts
        ends = lengths.cumsum()
        idx = np.repeat(starts-ends+lengths, lengths)+np.arange(ends[-1])
        candidates = neighbours[idx]
        front = np.unique(candidates[~seen[candidates]])
        seen[front] = True
    return seen


@dataclass
class Routes:
    """All standable sites with masks for outbound and return journeys."""
    positions: np.ndarray
    floor: np.ndarray
    reachable: np.ndarray
    returns: np.ndarray
    index: np.ndarray

    def at(self, x, y, z):
        """Test the actual foot cell, avoiding proximity through a thin wall."""
        i = self.index[int(x), int(z), int(y)]
        return bool(i >= 0 and self.reachable[i])


def _crossed(dx, dz):
    """Sweep a 0.6-wide footprint between block centres. A column intersects
    while its centre is within half a block plus half the player's width on
    both horizontal axes at the same time. Include corner neighbours.
    """
    for a, b in product(range(abs(dx)+1), range(abs(dz)+1)):
        begin = max((a-.8)/abs(dx), (b-.8)/abs(dz))
        end = min((a+.8)/abs(dx), (b+.8)/abs(dz))
        if begin < end:
            yield a if dx > 0 else -a, b if dz > 0 else -b


def routes(w):
    """Build edges in batches from sparse floor, swimming and climbing sites.
    A centred 0.6-wide player fits one column. A step needs clearance at both
    elevations. Landings use a downward scan, with -1 denoting the deep.
    """
    solid = SOLID[w.type]
    swim = (w.type == WATER) | (w.type == FALL)
    climb = CLIMB[w.type]
    hold = np.zeros_like(climb)
    for axis, step in SIDE:
        hold |= shift(climb, axis, step)
    hold |= shift(hold, 2, -1)
    # A slag canal throws the player back. It cannot be used as a drop
    # landing or as clearance for walking through its bed.
    blocked = solid | (w.type == block("lava"))
    free = ~blocked & ~shift(blocked, 2, -1)
    free[:, :, -1] = False
    floor = shift(solid, 2, 1)
    sites = free & (floor | swim | hold | shift(swim, 2, 1))
    sites[:, :, 0] = False
    index = np.full(SHAPE, -1, np.int32)
    x, z, y = (a.astype(np.int32) for a in np.nonzero(sites))
    ids = np.arange(len(x), dtype=np.int32)
    index[x, z, y] = ids
    drop = np.maximum.accumulate(np.where(sites, Y.astype(np.int16), np.int16(-1)), axis=2)
    edges = []

    def connect(src, dst, ok):
        """Ignore absent targets, including voids beneath a jump."""
        keep = ok & (dst >= 0)
        edges.append((src[keep], dst[keep]))

    # A vertical move needs a handhold or water on one end.
    mobile = hold | swim
    for step in (-1, 1):
        connect(ids, index[x, z, y+step], mobile[x, z, y] | mobile[x, z, y+step])
    for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        u, v = x+dx, z+dz
        src = ids[(u >= 0) & (u < SIZE) & (v >= 0) & (v < SIZE)]
        u, v, h = u[src], v[src], y[src]
        landing = drop[u, v, h]
        connect(src, index[u, v, landing], free[u, v, h] & (landing >= 0))
        connect(src, index[u, v, h+1], free[x[src], z[src], h+1] & solid[u, v, h])
        # Jump over gaps, requiring room for the 1.25 m apex plus 1.8 m body.
        # Intermediate cells may have a sill at takeoff height but no head wall.
        can = (h+3 < HEIGHT) & floor[x[src], z[src], h]
        src = src[can]
        src = src[free[x[src], z[src], y[src]+1]]
        for step in range(1, JUMP+1):
            u, v = x[src]+dx*step, z[src]+dz*step
            ok = (u >= 0) & (u < SIZE) & (v >= 0) & (v < SIZE)
            u, v, src = u[ok], v[ok], src[ok]
            h = y[src]
            ok = free[u, v, h+1]
            if step > 1:
                landing = drop[u, v, h+1]
                connect(src, index[u, v, landing], ok & (landing >= 0))
            src = src[ok & ~solid[u, v, h+3]]
    # On uninterrupted floors these edges duplicate ordinary walking. Limit
    # diagonal takeoffs to lips near a drop, then sweep the entire body box.
    lips = np.zeros(len(x), bool)
    for dx, dz in product((-1, 0, 1), repeat=2):
        u, v = (x+dx).clip(0, SIZE-1), (z+dz).clip(0, SIZE-1)
        lips |= free[u, v, y] & ~floor[u, v, y]
    launch = ids[lips & floor[x, z, y] & (y+3 < HEIGHT)]
    for dx, dz in product(range(-JUMP, JUMP+1), repeat=2):
        if not dx or not dz or dx*dx+dz*dz > JUMP*JUMP:
            continue
        u, v = x[launch]+dx, z[launch]+dz
        src = launch[(u >= 0) & (u < SIZE) & (v >= 0) & (v < SIZE)]
        for a, b in _crossed(dx, dz):
            u, v, h = x[src]+a, z[src]+b, y[src]
            src = src[free[u, v, h+1] & ~solid[u, v, h+3]]
        u, v = x[src]+dx, z[src]+dz
        landing = drop[u, v, y[src]+1]
        connect(src, index[u, v, landing], landing >= 0)
    src, dst = (np.concatenate(items) for items in zip(*edges))
    start = next((index[int(m.x), int(m.z), int(m.y)] for m in w.marks if m.kind == "start"), -1)
    return Routes(np.column_stack((x, y, z)), floor[x, z, y], _flood(len(ids), src, dst, start),
                  _flood(len(ids), dst, src, start), index)


def _excavation(w, reachable, point):
    """Estimate the cost of a two-high route. Try axis orders from
    nearby reachable sites. A vertical shaft or unsupported step needs building.
    """
    if not len(reachable):
        return "no reachable starting point"
    cost = np.abs(reachable-point).sum(axis=1)
    near = reachable[np.argpartition(cost, min(7, len(cost)-1))[:8]]
    best = None
    for start in near:
        for axes in permutations(range(3)):
            p = start.copy()
            pieces = []
            for i in axes:
                delta = point[i]-p[i]
                if delta:
                    span = np.tile(p, (abs(delta), 1))
                    span[:, i] += np.arange(1, abs(delta)+1)*np.sign(delta)
                    pieces.append(span)
                    p[i] = point[i]
            if not pieces:
                continue
            x, y, z = np.vstack(pieces).T
            if max(y) >= HEIGHT-1:
                continue
            offset = np.ravel_multi_index((x, z, y), SHAPE)
            ids = w.type.ravel()[np.unique(np.r_[offset, offset+1])]
            dig = DIG[ids[SOLID[ids]]]
            if np.isin(dig, ("shell", "none")).any():
                continue
            soft = np.isin(dig, ("soft", "wood")).sum()
            stone = (dig == "stone").sum()
            tough = len(dig)-soft-stone
            build = np.count_nonzero(~SOLID[w.type[x, z, np.maximum(y-1, 0)]])
            candidate = (len(dig)+build, soft, stone, tough, build)
            if best is None or candidate < best:
                best = candidate
    if best is None:
        return "no direct dig route (shell or boundary)"
    _, soft, stone, tough, build = best
    return f"route estimate {soft} soft, {stone} stone, {tough} old/hard, {build} unsupported steps"


def _locations(mask, limit=4):
    """Print sample coordinates in builder order, including issue counts."""
    points = np.flatnonzero(mask)
    coords = np.unravel_index(points[:limit], mask.shape)
    if mask.ndim == 3:
        coords = coords[0], coords[2], coords[1]
    return f"{len(points)} at " + ", ".join(str(tuple(map(int, p))) for p in zip(*coords))


def check(w):
    """Print the survey and return the route graph for scripted assertions."""
    graph = routes(w)
    reachable = graph.positions[graph.reachable]
    starts = sum(m.kind == "start" for m in w.marks)
    if starts != 1:
        print(f"expected exactly one start, found {starts}")
    solid = SOLID[w.type]
    lamps = []
    for m in w.marks:
        x, y, z = int(m.x), int(m.y), int(m.z)
        status = "reachable"
        if not graph.at(x, y, z):
            buried = solid[x, z, y:min(y+2, HEIGHT)].any()
            status = "buried" if buried else "needs digging/building or movement outside check"
            status += ", " + _excavation(w, reachable, np.array((x, y, z)))
        print(f"{m.label} {(x,y,z)}  {status}")
        if m.kind == "lamp":
            lamps.append(m)
    by_number = {m.params[0]: m for m in lamps}
    if len(by_number) < len(lamps):
        print("duplicate lamp numbers", [(m.params[0], m.x, m.y, m.z) for m in lamps])
    for m in lamps:
        for n in m.params[1:]:
            if not n:
                continue
            dest = by_number.get(n)
            if dest:
                distance = np.linalg.norm(np.subtract((m.x,m.y,m.z), (dest.x,dest.y,dest.z)))
                print(f"{m.label} -> {n}  {distance:.1f} m")
            else:
                print(f"{m.label} at {(m.x,m.y,m.z)} points to missing lamp {n}")
    trap = graph.positions[graph.reachable & ~graph.returns]
    if len(trap):
        print(f"no return to start from {len(trap)} sites, e.g. {trap[:5].tolist()}")
    total = graph.floor.sum()
    count = (graph.floor & graph.reachable).sum()
    print(f"walkable floor reached {count}/{total} ({count/max(1,total):.1%})")
    runs = (solid & ~shift(solid, 2, 1)).sum(axis=2)
    if runs.max() > RUN_LIMIT:
        print(f"over {RUN_LIMIT} solid runs in {(runs > RUN_LIMIT).sum()} columns, worst {runs.max()} runs " +
              _locations(runs == runs.max()))
    # world_column has separate lists for opaque and see-through runs.
    # The latter are clipped on overflow, even when collision runs fit.
    clear = CLEAR[w.type] & (w.type != 0)
    for label, mask in (("opaque", ~clear & (w.type != 0)), ("see-through", clear)):
        drawn = (mask & ~shift(mask, 2, 1)).sum(axis=2)
        if drawn.max() > RUN_LIMIT and not np.array_equal(drawn, runs):
            print(f"worst {label} columns have {drawn.max()} runs " + _locations(drawn == drawn.max()))
    loose = LOOSE[w.type] & ~shift(solid, 2, 1)
    if loose.any():
        print("unsupported loose blocks", _locations(loose))
    water = w.type == WATER
    if water.any():
        air = w.type == 0
        # Standing water does not fall. Only flag exposed horizontal
        # edges, which can leak when opened. Springs are simulated in play.
        leaks = np.zeros_like(water)
        for axis, step in SIDE:
            leaks |= water & shift(air, axis, step)
        if leaks.any():
            print("standing water beside air (check banks)", _locations(leaks))
    if w.name == "island":
        if w.region.any():
            print("island columns outside region 0", _locations(w.region != 0))
    else:
        for region in (1, 2, 3):
            if not (w.region == region).any():
                print(f"missing region {region}")
        if (w.region == 0).any():
            label = "region 0" if any(m.kind == "heart" for m in w.marks) else "region 0 without heart"
            print(label, _locations(w.region == 0))
    counts = np.bincount(w.type.ravel(), minlength=len(BLOCKS))
    print("blocks  " + "  ".join(f"{b.name}={n}" for b, n in zip(BLOCKS, counts) if n))
    return graph
