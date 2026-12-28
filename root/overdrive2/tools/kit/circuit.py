"""A whole lap as one closed road: its bends drawn on the map, its heights given at places along it.

    main = circuit(w, "Signal", [(0, -160), (0, 342, 70), (172, 342, 60), ...], [(0, 0, 10), (172, 506, 38), ...], width=16)
    s = near(main, 172, 506)              # metres along it, where it passes there; `after`: not before so many metres

The first point lies on a straight and is where the lap closes. Bends follow kit/path.py: (x, y, radius) or (x, y,
radius, bank). Between the heights (x, y, z) the road rises and falls in one smooth curve that never swings over them;
they are given in driving order. A loop or a roll cannot be drawn like this: join roads for that.
"""
import numpy as np
from .path import Line, heights as curve, level_line, smooth, unit

__all__ = ["circuit", "near"]


def near(road, x, y, after=0.0):
    """Metres along a road (or a Line) to where it comes nearest to a place, not before `after`."""
    line = getattr(road, "line", road)
    far = np.hypot(line.p[:, 0] - x, line.p[:, 1] - y) + np.where(line.d < after, 1e6, 0)
    return float(line.d[far.argmin()])


def circuit(w, name, points, heights, soft=9.0, steep=12.0, lean=1.0, **more):
    """The road, with its end joined to its beginning. `steep`: over how many metres the heights are smoothed; `lean`:
    how much the road leans into its bends, 1 as usual."""
    turns = [(*p[:2], 0.0, *(p[2:] if len(p) > 2 else ())) for p in points]
    first = turns[0]
    flat = level_line([first, *turns[1:], first[:3]], soft=soft)
    d, last, at, z = flat.d, 0, [], []
    for x, y, h in heights:
        far = np.hypot(flat.p[last:, 0] - x, flat.p[last:, 1] - y)
        first_ = int(np.argmax(far < far.min() + 3))             # where the way comes there for the first time, if it does so twice
        k = last + first_ + int(np.argmin(far[first_:first_ + 80]))
        if at and d[k] - at[-1] < 4:
            raise ValueError(f"{name}: the height at {x, y} lies on the one before it")
        at.append(float(d[k]))
        z.append(h)
        last = k
    # Round the closing point the curve goes on as it began.
    long = flat.length
    n = min(3, len(at))
    at = [a - long for a in at[-n:]] + at + [a + long for a in at[:n]]
    z = z[-n:] + z + z[:n]
    where = np.arange(-60, long + 60.25, .5)
    high = smooth(curve(at, z, where)[:, None], steep)[:, 0]
    p = flat.p.copy()
    p[:, 2] = np.interp(d, where, high)
    # The lean of the flat line, laid over the slopes.
    right = np.cross(flat.tangent, flat.up)
    angle = np.arcsin(np.clip(unit(right)[:, 2], -1, 1)) * lean
    ahead = unit(np.gradient(p, d, axis=0))
    side = unit(np.cross(ahead, [0, 0, 1.0]))
    up = np.cross(side, ahead)
    a = angle[:, None]
    up = up * np.cos(a) - side * np.sin(a)
    # The last metres are exactly the straight on which the lap begins.
    start = ahead[2] / np.linalg.norm(ahead[2])
    t = d - long
    if np.linalg.norm((p[-1] - p[0]) @ (np.eye(3) - np.outer(start, start))) > .5 or ahead[-3] @ start < .999:
        raise ValueError(f"{name}: the lap has to close on a straight, forty metres away from any bend")
    q = np.clip((t + 24) / 17, 0, 1)[:, None]
    q = q * q * (3 - 2 * q)
    p = p * (1 - q) + (p[0] + np.outer(t, start)) * q
    k = np.clip(1 + t / 24, 0, 1)[:, None]
    up = up * (1 - k) + up[0] * k
    line = Line(p, up)
    r = w.road(name, line, **more)
    w.tie(r.at(0).into(0), r, 1)
    return r
