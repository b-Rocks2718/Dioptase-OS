"""The line a road follows, in space.

A road is given the way one would draw it on a map: points, and at each point the radius of the
bend there. Between the bends it is straight. The corners are then rounded into arcs, the whole
line is smoothed so that one steers into a bend instead of being thrown into it, and heights are
laid along it in one smooth curve. Special pieces (a loop, a twist) stand between two points.

A Line is a list of places every STEP metres with the direction `up` out of the road at each.
"""
import numpy as np

STEP = 0.5


def unit(v):
    """Vectors brought to length 1 (along the last axis)."""
    v = np.asarray(v, float)
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.where(n < 1e-12, 1, n)


def heading(degrees):
    """The level direction of a compass where 0 is east and 90 north."""
    a = np.radians(degrees)
    return np.array([np.cos(a), np.sin(a), 0.0])


def smooth(x, sigma):
    """A running mean with soft edges over `sigma` metres; the ends stay where they are and keep
    their direction, because beyond them the line is taken to go on straight."""
    n = int(3 * sigma / STEP)
    if n < 1 or len(x) < 4:
        return x
    k = np.exp(-0.5 * (np.arange(-n, n + 1) * STEP / sigma) ** 2)
    k /= k.sum()
    lead = x[0] + (x[0] - x[1]) * np.arange(n, 0, -1)[:, None]
    tail = x[-1] + (x[-1] - x[-2]) * np.arange(1, n + 1)[:, None]
    full = np.vstack([lead, x, tail])
    return np.stack([np.convolve(full[:, i], k, "valid") for i in range(x.shape[1])], 1)


def every(points, step=STEP):
    """The same line with places at equal distances."""
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))]
    n = max(int(round(d[-1] / step)), 1)
    at = np.linspace(0, d[-1], n + 1)
    return np.stack([np.interp(at, d, points[:, i]) for i in range(points.shape[1])], 1)


LARGEST = 150.0                      # metres: the radius of a bend for which none is given, if there is room


def rounded(corners, radii):
    """A line through corner points (x, y) with an arc of the given radius at each inner one; None:
    as large as there is room for, up to LARGEST."""
    out = [np.array(corners[0], float)]
    for i in range(1, len(corners) - 1):
        a, b, c = (np.array(corners[k], float) for k in (i - 1, i, i + 1))
        u, v = unit(b - a), unit(c - b)
        turn = np.arccos(np.clip(u @ v, -1, 1))
        if turn < 1e-3:
            out.append(b)
            continue
        room = 0.5 * min(np.linalg.norm(b - a) * (2 if i == 1 else 1), np.linalg.norm(c - b) * (2 if i == len(corners) - 2 else 1))
        radius = radii[i] or min(room * 0.98 / np.tan(turn / 2), LARGEST)
        cut = radius * np.tan(turn / 2)
        if cut > room * 0.999:
            raise ValueError(f"the bend at {tuple(np.round(b, 1))} needs {cut:.0f} m of its straights for a radius of "
                             f"{radius:.0f} m, and has {room:.0f}: at most a radius of {room / np.tan(turn / 2):.0f} m")
        p, q = b - u * cut, b + v * cut
        side = np.sign(u[0] * v[1] - u[1] * v[0])
        centre = p + side * radius * np.array([-u[1], u[0]])
        a0 = np.arctan2(*(p - centre)[::-1])
        for t in np.linspace(0, 1, max(int(turn * radius / STEP), 2)):
            ang = a0 + side * turn * t
            out.append(centre + radius * np.array([np.cos(ang), np.sin(ang)]))
        out.append(q)
    out.append(np.array(corners[-1], float))
    keep = [out[0]]
    for p in out[1:]:
        if np.linalg.norm(p - keep[-1]) > 1e-6:
            keep.append(p)
    return np.array(keep)


def heights(at, z, where):
    """A smooth curve through heights `z` at distances `at` that does not swing over them."""
    at, z = np.asarray(at, float), np.asarray(z, float)
    if len(at) == 2:
        t = (where - at[0]) / (at[1] - at[0])
        return z[0] + (z[1] - z[0]) * t
    h, d = np.diff(at), np.diff(z) / np.diff(at)
    m = np.zeros(len(at))
    m[0], m[-1] = d[0], d[-1]
    for i in range(1, len(at) - 1):
        if d[i - 1] * d[i] > 0:
            w1, w2 = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]
            m[i] = (w1 + w2) / (w1 / d[i - 1] + w2 / d[i])
    i = np.clip(np.searchsorted(at, where, "right") - 1, 0, len(h) - 1)
    t = (where - at[i]) / h[i]
    return ((1 + 2 * t) * (1 - t) ** 2 * z[i] + t * (1 - t) ** 2 * h[i] * m[i]
            + t * t * (3 - 2 * t) * z[i + 1] + t * t * (t - 1) * h[i] * m[i + 1])


class Line:
    """Places every STEP metres and the direction up out of the road at each of them."""

    def __init__(self, points, up):
        self.p = np.asarray(points, float)
        self.up = np.asarray(up, float)
        d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(self.p, axis=0), axis=1))]
        self.d, self.length = d, d[-1]
        self.tangent = np.gradient(self.p, self.d, axis=0)

    def at(self, s):
        """Place, direction ahead, up and right at `s` metres (a number or an array)."""
        s = np.asarray(s, float)
        get = lambda x: np.stack([np.interp(s, self.d, x[:, i]) for i in range(3)], -1)
        ahead = unit(get(self.tangent))
        up = get(self.up)
        up = unit(up - ahead * (up * ahead).sum(-1, keepdims=True))
        return get(self.p), ahead, up, np.cross(ahead, up)


def level_line(points, bank=None, soft=9.0):
    """The Line of an ordinary road. `points`: (x, y, z) or (x, y, z, radius) or (x, y, z, radius,
    bank in degrees, to the right positive); without a bank the road leans into its bends."""
    pts = [tuple(p) + (0,) * (4 - len(p)) if len(p) < 5 else tuple(p) for p in points]
    xy = rounded([p[:2] for p in pts], [p[3] or None for p in pts])
    xy = every(smooth(every(xy), soft))
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(xy, axis=0), axis=1))]
    # Where along the line each point is passed, for its height.
    near, last = [0.0], 0
    for p in pts[1:-1]:
        i = last + int(np.argmin(((xy[last:] - np.array(p[:2])) ** 2).sum(1)))
        near.append(d[i])
        last = i
    near.append(d[-1])
    z = heights(near, [p[2] for p in pts], d)
    z = smooth(z[:, None], 12.0)[:, 0]
    p3 = np.c_[xy, z]
    t = np.gradient(xy, axis=0)
    ang = np.unwrap(np.arctan2(t[:, 1], t[:, 0]))
    bend = smooth(np.gradient(ang, d)[:, None], 12.0)[:, 0]          # to the left positive, 1/m
    lean = np.clip(np.degrees(bend) * 14, -9, 9)                    # the outside is higher
    if any(len(p) > 4 for p in pts):
        given = [(near[i], p[4]) for i, p in enumerate(pts) if len(p) > 4]
        lean = -np.interp(d, [g[0] for g in given], [g[1] for g in given])
        lean = smooth(lean[:, None], 14.0)[:, 0]
    if bank is not None:
        lean = np.full(len(d), -float(bank))
    ahead = unit(np.gradient(p3, axis=0))
    right = unit(np.cross(ahead, [0, 0, 1.0]))
    up0 = np.cross(right, ahead)
    a = np.radians(lean)[:, None]
    # Leaning to the left (a positive bend) lifts the right side.
    up = up0 * np.cos(a) - right * np.sin(a)
    return Line(p3, up)


def loop_line(place, ahead, up, radius, aside, turns=1.0):
    """A loop: it leaves `place` along `ahead`, goes up and over and comes back `aside` metres
    farther right."""
    ahead, up = unit(ahead), unit(up)
    right = np.cross(ahead, up)
    n = int(2 * np.pi * radius * abs(turns) / STEP)
    a = np.linspace(0, 2 * np.pi * turns, n + 1)
    s = np.linspace(0, 1, n + 1)
    ease = s * s * (3 - 2 * s)
    # Drop-shaped: tighter at the top, so that one is pressed in everywhere alike.
    r = radius * (1 - 0.25 * (1 - np.cos(a)) / 2)
    x = np.cumsum(np.r_[0, np.diff(a) * (r[:-1] + r[1:]) / 2 * np.cos((a[:-1] + a[1:]) / 2)])
    z = np.cumsum(np.r_[0, np.diff(a) * (r[:-1] + r[1:]) / 2 * np.sin((a[:-1] + a[1:]) / 2)])
    x -= x[-1] * s
    p = np.asarray(place, float) + np.outer(x, ahead) + np.outer(z, up) + np.outer(ease * aside, right)
    u = np.outer(np.cos(a), up) - np.outer(np.sin(a), ahead)
    return Line(p, u)


def joined(lines):
    """Several Lines one after the other as one."""
    p = [lines[0].p]
    u = [lines[0].up]
    for l in lines[1:]:
        p.append(l.p[1:])
        u.append(l.up[1:])
    return Line(np.vstack(p), np.vstack(u))


def tilted(line, degrees):
    """Rotate each frame about its tangent. Positive bank lowers the right edge."""
    p, _, up, right = line.at(line.d)
    a = np.radians(degrees)[...,None]
    return Line(p, up*np.cos(a)+right*np.sin(a))


def ease(t):
    """A cubic ease with stationary ends, clipped outside the interval."""
    t = np.clip(t,0,1)
    return t*t*(3-2*t)


def roll_line(place, ahead, up, degrees, length):
    """Turn around a straight centre line. Keep sample-to-sample roll below
    a quarter turn so interpolation can never pass through a zero normal.
    """
    if length < 4 or abs(degrees)*6/length > 80:
        raise ValueError(f"roll of {degrees} degrees needs a longer straight than {length} m")
    s = np.linspace(0,length,max(2,round(length/STEP))+1)
    line = Line(place+np.outer(s,ahead),np.tile(up,(len(s),1)))
    return tilted(line,degrees*ease(s/length))


def ramp_line(start, end, turn):
    """Cubic centre line with exact straight leads and an eased half roll.
    Transport each end frame onto its tangent before interpolating residual bank.
    """
    a,f,u,_ = start
    b,g,v,_ = end
    length = np.linalg.norm(b-a)
    if length<48:
        raise ValueError("a turning ramp needs at least 48 m between its ends")
    t = np.linspace(0,1,round(length/STEP)+1)[:,None]
    p = a+(b-a)*ease(t)+length*t*(1-t)*((1-t)*f-t*g)
    # The first and last four metres supply an exact tangent at each joint.
    for tail,origin,direction in ((t,a,f),(1-t,b,-g)):
        weight = ease((tail*length-4)/9)
        p = weight*p+(1-weight)*(origin+tail*length*direction)
    p = every(p)
    ahead = unit(np.gradient(p,axis=0))
    s = np.linspace(0,1,len(p))[:,None]
    base = (1-s)*u-s*v
    normal = unit(base-ahead*(ahead*base).sum(1,keepdims=True))
    return tilted(Line(p,normal),turn*ease((s[:,0]-.1)/.8))
