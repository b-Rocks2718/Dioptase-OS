"""What stands beside a track of the Grand Prix by daylight: people, flags, strings of pennants, parasols, palms, houses in
colours, the arches of a viaduct. A race passes something every half second, so everything here is cheap: one or two faces
each near by, and most of it nothing at all from afar.

Every call takes the road, the side (-1 left, 1 right) and metres along it, as the kit's other pieces do.
"""
import re
import numpy as np
from .build import cross, pieces, steps, strip, surface, PIECE
from .path import unit
from .street import _panel, _verge
from .world import ALWAYS, BOTH, CLEAR, FAR, GLOW, NEAR, WINDOWS

__all__ = ["bright", "banners", "people", "pennants", "palms", "parasols", "cottage", "village", "arched", "stand", "free_of", "vines", "edge", "curb", "plants", "paved", "turning", "between", "zone", "way", "bend_boards", "shut_mouth", "way_sign", "lip_marks", "end_face", "seam"]

HOUSES = ("house_rose", "house_lemon", "house_chalk", "house_azure")
UP = np.array([0, 0, 1.0])
SUNNY = GLOW                          # cloth, leaves and people have the sun on them from every side; a track in the dark sets this to 0


def bright(yes=None):
    """The flag of what has the sun on it; bright(False) for tracks in the dark, before anything is placed."""
    global SUNNY
    if yes is not None:
        SUNNY = GLOW if yes else 0
    return SUNNY


def _tag(r, s):
    return ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))


def _level(r, s, x):
    """A place beside the road and the level directions along and across it: what is built stands upright."""
    p, f, _, _ = r.frame(s, x)
    f = unit(f * [1, 1, 0])
    return p, f, np.cross(f, UP)


def banners(w, r, side, s0, s1, every=15.0, off=1.5, size=(1.9, 5.6), tex=("feather_red", "feather_gold")):
    """1 / 0 each. Tall flags on bent poles; at cruising speed one passes every quarter of a second."""
    a, b = r.stretch(s0, s1)
    for k, s in enumerate(np.arange(a, b + .01, every)):
        p, f, d = _level(r, s, side * (_verge(r, s, side) + off + size[0] / 2))
        d = unit(d * side - f * .35)                             # they lean out of the wind of the cars
        _panel(w, p + UP * (size[1] / 2 - .4), d, UP, *size, tex[k % len(tex)], _tag(r, s), BOTH | CLEAR | bright(), NEAR)


def people(w, r, side, s0, s1, off=1.8, high=3.4, every=16.0, tex="crowd_day", seed=3, gaps=.25, up=0.0):
    """1 / 1 per 16 m. A crowd behind the rail, standing on a bank."""
    rng = np.random.default_rng(seed)
    a, b = r.stretch(s0, s1)
    n = max(1, round((b - a) / every))
    at = np.linspace(a, b, n + 1)
    for u, v in zip(at, at[1:]):
        if rng.random() < gaps:
            continue
        e = side * off
        q0, _, d0 = _level(r, u, side * _verge(r, u, side) + e)
        q1, _, d1 = _level(r, v, side * _verge(r, v, side) + e)
        q0, q1 = q0 + UP * up, q1 + UP * up
        k = rng.integers(0, 4) * 32
        t = 128 * round((v - u) / 8)
        if side > 0:
            c = [q0 - UP * .3, q0 + UP * high + d0 * .8, q1 + UP * high + d1 * .8, q1 - UP * .3]
        else:
            c = [q1 - UP * .3, q1 + UP * high - d1 * .8, q0 + UP * high - d0 * .8, q0 - UP * .3]
        w.face(c, [(k, 128), (k, 0), (k + t, 0), (k + t, 128)], tex, BOTH | CLEAR | bright(), ALWAYS, _tag(r, u))


def pennants(w, r, s, high=6.4, tall=2.6, over=1.6, tex="bunting", poles=True):
    """3 / 1. A string of flags across the road."""
    left, right = _verge(r, s, -1) + over, _verge(r, s, 1) + over
    p, f, d = _level(r, s, (right - left) / 2)
    wide = left + right
    _panel(w, p + UP * high, d, UP, wide, tall, tex, _tag(r, s), BOTH | CLEAR | bright(), ALWAYS, (128 * max(1, round(wide / 9)), 128))
    if poles:
        for k in (-1, 1):
            _panel(w, p + d * k * wide / 2 + UP * (high + tall / 2 - .5) / 2, d, UP, .22, high + tall / 2 + .5, "post", _tag(r, s), BOTH, NEAR, (8, 32 * 7))


def palms(w, r, side, s0, s1, every=22.0, off=3.0, size=(7.5, 9.5), tex="palm", seed=4):
    """2 / 1 each."""
    rng = np.random.default_rng(seed)
    a, b = r.stretch(s0, s1)
    for s in np.arange(a, b + .01, every):
        k = rng.uniform(.85, 1.2)
        p, f, d = _level(r, s, side * (_verge(r, s, side) + off))
        foot = p - UP * .4
        turn = rng.uniform(0, 90)
        cross(w, foot, size[0] * k, size[1] * k, tex, _tag(r, s), NEAR, turn, bright())
        a_ = np.arctan2(d[1], d[0])
        _panel(w, foot + UP * size[1] * k / 2, np.array([np.cos(a_), np.sin(a_), 0]), UP, size[0] * k, size[1] * k, tex, _tag(r, s), BOTH | CLEAR | bright(), FAR)


def parasols(w, r, side, s0, s1, every=7.0, off=4.0, rows=1, seed=5, tex=("parasol_red", "parasol_blue"), size=3.3, down=0.0):
    """2 / 0 each. In rows on a terrace or a beach."""
    rng = np.random.default_rng(seed)
    a, b = r.stretch(s0, s1)
    for j in range(rows):
        for s in np.arange(a + (j % 2) * every / 2, b, every):
            if rng.random() < .15:
                continue
            p, f, d = _level(r, s + rng.uniform(-1, 1), side * (_verge(r, s, side) + off + j * 4.5))
            cross(w, p - UP * (.15 + down), size, size * .95, tex[int(rng.integers(len(tex)))], _tag(r, s), NEAR, float(rng.uniform(0, 90)), bright())


def cottage(w, middle, size, yaw, tex, floors=3, base=-3.0, pitch=.3, tag=None, front=None, storey=3.0, soil=None, back=True, ends=(True, True)):
    """7..11 / 5..8. A plastered house with a tiled roof; `front`: the picture of its ground floor on the side that looks along
    its own right (yaw - 90). Light is baked at corners, so the walls begin just over the ground and have a plinth only
    where the ground (`soil`, a height by x, y) falls away, and the roof does not stand out over them. `back`, `ends`:
    walls that nobody will ever see can be left out."""
    x, y, z = middle
    l, b = size
    h = floors * storey
    a = np.radians(yaw)
    d, e = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
    o = np.array([x, y, z])
    P = lambda i, j, k: o + d * i * l / 2 + e * j * b / 2 + UP * k
    v = 128 / storey
    seen = (True, ends[1], back, ends[0])
    for n, (p, q, wide) in enumerate((((-1, -1), (1, -1), l), ((1, -1), (1, 1), b), ((1, 1), (-1, 1), l), ((-1, 1), (-1, -1), b))):
        if not seen[n]:
            continue
        u = max(round(wide / 4.0), 1) * 128
        lo = .3
        deep = min(float(soil(*c[:2])) - z for c in (P(*p, 0), P(*q, 0))) if soil else base
        deep = max(deep - 1.2, base) if deep < .1 else 0
        if deep:
            w.face([P(*p, deep), P(*p, lo), P(*q, lo), P(*q, deep)], [(0, 14), (0, 0), (8, 0), (8, 14)], tex, 0, NEAR, tag)
        whole = [P(*p, lo), P(*p, h), P(*q, h), P(*q, lo)]
        if n == 0 and front:
            k = 128 * max(1, round(wide / 8))
            w.face([P(*p, lo), P(*p, storey * 1.25), P(*q, storey * 1.25), P(*q, lo)], [(0, 128), (0, 0), (k, 0), (k, 128)], front, 0, NEAR, tag)
            w.face([P(*p, storey * 1.25), P(*p, h), P(*q, h), P(*q, storey * 1.25)], [(0, -1.25 * 128), (0, -h * v), (u, -h * v), (u, -1.25 * 128)], tex, WINDOWS, NEAR, tag)
        else:
            w.face(whole, [(0, -lo * v), (0, -h * v), (u, -h * v), (u, -lo * v)], tex, WINDOWS, NEAR, tag)
        whole[0], whole[3] = P(*p, deep or lo), P(*q, deep or lo)
        if pitch and n % 2:                                      # from afar the end walls are a little higher instead of having gables
            whole[1], whole[2] = P(*p, h + b * pitch * .5), P(*q, h + b * pitch * .5)
        w.face(whole, [(0, -lo * v), (0, -h * v), (u, -h * v), (u, -lo * v)], tex, WINDOWS, FAR, tag)
    if pitch:
        t = b * pitch
        r0, r1 = o - d * l / 2 + UP * (h + t), o + d * l / 2 + UP * (h + t)
        s = np.hypot(b / 2, t) * 32
        for n, c in ((0, [P(-1, -1, h), r0, r1, P(1, -1, h)]), (2, [P(1, 1, h), r1, r0, P(-1, 1, h)])):
            if seen[n]:
                w.face(c, [(0, s), (0, 0), (l * 32, 0), (l * 32, s)], "roof_tile", 0, ALWAYS, tag)
        for k, i, (p, q) in ((3, -1, ((-1, 1), (-1, -1))), (1, 1, ((1, -1), (1, 1)))):
            w.face([P(*p, h), o + d * i * l / 2 + UP * (h + t), P(*q, h)], [(0, 14), (4, 0), (8, 14)], tex, 0, NEAR, tag)
    else:
        w.face([P(-1, -1, h), P(-1, 1, h), P(1, 1, h), P(1, -1, h)], [(0, 0), (0, b * 16), (l * 16, b * 16), (l * 16, 0)], "roof_tile", 0, ALWAYS, tag)


def free_of(w, x, y, reach, but=()):
    """Whether a place is farther than `reach` from the edge of every road."""
    for r in w.roads:
        if r in but:
            continue
        s = np.arange(0, r.length, 4.0)
        q = r.line.at(s)[0]
        if (np.hypot(q[:, 0] - x, q[:, 1] - y) - np.maximum(*r.halves(s))).min() < reach:
            return False
    return True


def village(w, land, r, side, s0, s1, off=2.5, wide=(9, 15), deep=(7, 9), floors=(2, 4), gap=(0, 1.5), rows=1, front="cafe", fronts=.5, seed=6,
         tex=HOUSES, pitched=.7, taken=None, base=-4.0, back=True):
    """Houses side by side along a road, their fronts to it, each in another colour; none stands in the way of another road.
    `taken`: a list of (x, y, radius) that several calls share."""
    rng = np.random.default_rng(seed)
    taken = [] if taken is None else taken
    a, b = r.stretch(s0, s1)
    last = -1
    n = 0
    for j in range(rows):
        s = a
        while s < b - 6:
            long, dp, fl = rng.uniform(*wide), rng.uniform(*deep), int(rng.integers(floors[0], floors[1] + 1)) + j
            m = s + long / 2
            s += long + rng.uniform(*gap)
            if m > b:
                break
            x = side * (_verge(r, m, side) + off + dp / 2 + j * (deep[1] + 3))
            p, f, d = _level(r, m, x)
            half = np.hypot(long, dp) / 2 * .86
            if not free_of(w, p[0], p[1], half + (.2 if off < 2 else 1), but=(r,)) or any(np.hypot(p[0] - u, p[1] - v) < half * .72 + t * .72 for u, v, t in taken):
                continue
            taken.append((p[0], p[1], half))
            k = int(rng.integers(len(tex)))
            k = (k + 1) % len(tex) if k == last else k
            last = k
            z = min(float(land.height(p[0], p[1])), r.line.at(m)[0][2] + .2) if j == 0 else float(land.height(p[0], p[1]))
            # Its front is the side that looks to the road.
            yaw = float(np.degrees(np.arctan2(f[1], f[0]))) + (180 if side > 0 else 0)
            cottage(w, (p[0], p[1], z), (long, dp), yaw, tex[k], fl, base, .3 if rng.random() < pitched else 0,
                    ("village", r.name, side, int(m // 36), j), front if j == 0 and front and rng.random() < fronts else None, soil=land.height, back=back)
            n += 1
    return n


def arched(w, r, s0, s1, foot=-6.0, wide=.7, bay=24.0, tex="arches", thick=0.0, sides=(-1, 1)):
    """2 / 2 per 24 m. The two faces of a viaduct, from the road's edge down to the height `foot`."""
    a, b = r.stretch(s0, s1)
    n = max(1, round((b - a) / bay))
    at = np.linspace(a, b, n + 1)
    for side in sides:
        for u, v in zip(at, at[1:]):
            p = r.place(u, side * (_verge(r, u, side) + wide), -thick)
            q = r.place(v, side * (_verge(r, v, side) + wide), -thick)
            lo = lambda c: np.array([c[0], c[1], foot])
            c = [lo(p), p, q, lo(q)]
            w.face(c if side > 0 else c[::-1], [(0, 128), (0, 0), (128, 0), (128, 128)] if side > 0 else [(128, 128), (128, 0), (0, 0), (0, 128)],
                   tex, BOTH | CLEAR, ALWAYS, ("arched", r.name, int(u // 96), side))


def stand(w, r, s, side, long=24.0, off=5.0, rows=3, roof="awning", tag=None, tex="crowd_day"):
    """5 / 5. A stand of planks with rows of people on it, one behind and above the other, and a striped roof."""
    p, f, d = _level(r, s, side * (_verge(r, s, side) + off))
    d = d * side
    tag = tag or ("stand", r.name, round(s), side)
    way = 1 if side > 0 else -1
    u = 128 * round(long / 8)
    for j in range(rows):
        foot = p + d * j * 2.6 + UP * (j * 1.7 - .3)
        c = [foot - f * long / 2 * way, foot - f * long / 2 * way + UP * 3.2 + d * .3, foot + f * long / 2 * way + UP * 3.2 + d * .3, foot + f * long / 2 * way]
        w.face(c, [(j * 32, 100), (j * 32, 0), (j * 32 + u, 0), (j * 32 + u, 100)], tex, BOTH | CLEAR | bright(), ALWAYS, tag)
        c = [foot - f * long / 2 * way - UP * (1.6 if j else .8), foot - f * long / 2 * way + UP * .7, foot + f * long / 2 * way + UP * .7, foot + f * long / 2 * way - UP * (1.6 if j else .8)]
        c = [q - d * .25 for q in c]
        w.face(c, [(0, 64), (0, 0), (u, 0), (u, 64)], ("board_ads_a", "wood_deck", "wood_deck")[j] if side > 0 else "wood_deck", BOTH, ALWAYS, tag)
    top = p + UP * (rows * 1.7 + 4.4)
    k = d * (rows * 2.6 + 1.5)
    w.face([top - f * long / 2 * way - d * .8, top - f * long / 2 * way + k - UP * .6, top + f * long / 2 * way + k - UP * .6, top + f * long / 2 * way - d * .8],
           [(0, 128), (0, 0), (u, 0), (u, 128)], roof, BOTH | bright(), ALWAYS, tag)


def vines(w, land, r, side, s0, s1, rows=5, off=7.0, apart=5.0, high=1.7, tex="hedge", step=16.0):
    """1 / 0 per row and 16 m. Rows of a vineyard that follow the road up its bank. After land.lay(). From afar every
    second row is enough."""
    a, b = r.stretch(s0, s1)
    at = np.linspace(a, b, max(2, int((b - a) / step) + 1))
    for j in range(rows):
        for m, (u, v) in enumerate(zip(at, at[1:])):
            c = []
            for s in (u, v):
                q = r.place(s, side * (_verge(r, s, side) + off + j * apart))
                g = land.ground.at(q[0], q[1])
                c.append(None if g is None else np.array([q[0], q[1], g - .2]))
            if any(q is None for q in c) or not free_of(w, *(c[0] + c[1])[:2] / 2, 3.0):
                continue
            p, q = c
            t = 32 * round((v - u))
            w.face([p, p + UP * high, q + UP * high, q], [(j * 40, 120), (j * 40, 0), (j * 40 + t, 0), (j * 40 + t, 120)], tex, BOTH | CLEAR | bright(), ALWAYS if (j + m) % 3 == 0 else NEAR, ("vines", r.name, side, int(u // 64)))


def edge(w, r, side, s0=None, s1=None, rail_=True, verge=1.6):
    """2 / 0 per 16 m, more in bends. The rail and the strip of grass under it, as plain as a race needs them."""
    from .street import kerb
    for a, b in pieces(r, s0, s1):
        tag = ("road", r.name, round(a, 1))
        e = next((q for q in r.edges() if q[0] - 1e-6 <= (a + b) / 2 <= q[1]), (0, r.length))
        bend = turning(r, a, b)
        for layer, long in ((NEAR, min(16.0, np.sqrt(8 * bend * .3))), (FAR, min(48.0, np.sqrt(8 * bend * 1.8)))):
            s = steps(a, b, long)
            n = len(s)
            x = np.array(r.halves(s, e)[int(side > 0)])
            q = lambda dx, h: np.c_[side * (x + dx), np.full(n, h)]
            if layer == NEAR and verge:
                strip(w, r, s, *((q(0, 0), q(verge, -.3)) if side > 0 else (q(verge, -.3), q(0, 0))), "verge", 0, layer, tag, size=(4.0, 4.0))
            if rail_ and layer == NEAR:                          # from eighty metres on it is less than a pixel high
                lo, hi = r.place(s, side * (x + .25), np.full(n, .43)), r.place(s, side * (x + .25), np.full(n, .78))
                for i in range(n - 1):
                    u0, u1 = s[i] * 32 % 128, s[i] * 32 % 128 + (s[i + 1] - s[i]) * 32
                    w.face([lo[i], hi[i], hi[i + 1], lo[i + 1]], [(u0, 64), (u0, 0), (u1, 0), (u1, 64)], "rail", BOTH, layer, tag)
        if rail_:
            for k in np.arange(np.ceil(a / 16) * 16, b, 16.0):
                p, f, d = _level(r, k, side * (float(r.halves(np.array([k]), e)[int(side > 0)][0]) + .3))
                _panel(w, p + UP * .35, d, UP, .14, .8, "post", tag, BOTH, NEAR, (5, 26))
    if rail_:
        r.side(side, "rail", s0, s1)


def curb(w, r, side, s0, s1, wide=1.0, step=7.0):
    """1 / 1 per 7 / 21 m. Red and white inside a bend, a little raised."""
    for a, b in pieces(r, s0, s1):
        tag = ("road", r.name, round(a, 1))
        for layer, long in ((NEAR, step), (FAR, 21.0)):
            s = steps(a, b, long)
            x = np.array(r.halves(s)[int(side > 0)])
            u, v = np.c_[side * (x - .05), np.full(len(s), .03)], np.c_[side * (x + wide), np.full(len(s), .16)]
            strip(w, r, s, *((u, v) if side > 0 else (v, u)), "kerb", 0, layer, tag, size=(1.0, 1.0))


def plants(w, land, tex, size, where, density=6, near=50, seed=1, far=3, cell=64):
    """2 / 1 each, and from afar only every `far`th (0: none). As scatter, for trees that are only a background."""
    rng = np.random.default_rng(seed)
    pts = np.vstack([np.c_[r.line.at(np.arange(0, r.length, 4.0))[0][:, :2], np.maximum(*r.halves(np.arange(0, r.length, 4.0)))] for r in w.roads])
    lo, hi = pts[:, :2].min(0) - near, pts[:, :2].max(0) + near
    n = 0
    for x, y in rng.uniform(lo, hi, (int(density * np.prod(hi - lo) / 10000), 2)):
        gap = (np.hypot(pts[:, 0] - x, pts[:, 1] - y) - pts[:, 2]).min()
        if not size[0] / 2 + 1.5 < gap < near:
            continue
        z = land.ground.at(x, y)
        if z is None or not where(x, y, z):
            continue
        n += 1
        k = rng.uniform(.8, 1.2)
        tag = ("plants", tex, int(x // cell), int(y // cell))
        foot, turn = np.array([x, y, z - .3]), rng.uniform(0, 180)
        cross(w, foot, size[0] * k, size[1] * k, tex, tag, NEAR, turn, bright())
        if far and n % far == 0:
            t = np.radians(turn)
            _panel(w, foot + UP * size[1] * k / 2, np.array([np.cos(t), np.sin(t), 0]), UP, size[0] * k, size[1] * k, tex, tag, BOTH | CLEAR | bright(), FAR)
    return n


def turning(r, a, b):
    """The smallest radius between two places of a road, up and down and to the sides, metres (at most 4000)."""
    s = np.linspace(a, b, max(3, int((b - a) / 3)))
    f = r.line.at(s)[1]
    k = np.linalg.norm(np.diff(f, axis=0), axis=1).max() / (s[1] - s[0])
    return min(4000.0, 1 / max(k, 1e-9))


def paved(w, r, s0=None, s1=None, kind="noon", lanes=None, near=.16, far=1.3, most=16.0):
    """surface() with faces as long as the bends allow: nowhere more than `near` metres beside the true line close by, and
    `far` from afar. On a straight that is a third of the faces."""
    for a, b in pieces(r, s0, s1):
        radius = turning(r, a, b)
        surface(w, r, a, b, kind=kind, step=min(most, np.sqrt(8 * radius * near)), far=min(48.0, np.sqrt(8 * radius * far)), lanes=lanes)


def between(w, r, s0, s1, side, other, tex, deep=1.1, step=14.0, reach=40.0):
    """1 / 1 per 14 m. Ground between two roads that run beside each other, a little under both: where their banks meet,
    slivers may stay open, and one would see the sky through them."""
    at = np.arange(s0, s1 + .01, step)
    o = np.arange(0, other.length, 1.0)
    q = other.line.at(o)[0]
    left, right = other.halves(o)
    rows = []
    for s in at:
        p = r.place(s, side * (_verge(r, s, side) - .5), -deep)
        k = int(np.argmin(np.hypot(q[:, 0] - p[0], q[:, 1] - p[1])))
        d = other.line.at(o[k])[3]
        way = 1 if (p - q[k]) @ d > 0 else -1
        e = other.place(o[k], way * ((right if way > 0 else left)[k] - .5), -deep)
        rows.append((p, e) if np.hypot(*(p - e)[:2]) < reach else None)
    for a, b in zip(rows, rows[1:]):
        if a and b:
            c = [a[0], b[0], b[1], a[1]] if side > 0 else [a[1], b[1], b[0], a[0]]
            w.face(c, [(v[0] * 10.7, -v[1] * 10.7) for v in c], tex, 0, ALWAYS, ("between", r.name, int(a[0][0] // 64), int(a[0][1] // 64)))


class zone:
    """Faces that are drawn only from some places of the lap (gp_zone.c): `with zone(w, "arches", hide=[(980, 1300)]): ...`
    Metres along the lap from its first leg, at most two stretches, of which one may lead over the end of the lap;
    `show`: only between them. On a short cut they are always drawn, but between the metres `cut`. `most`: corners in one group; fewer where lamps stand near by, as the
    compiler cuts lit walls and paving into tiles of five metres."""

    def __init__(self, w, name, hide=(), show=(), most=240, cut=(0, 0)):
        self.w, self.name, self.most = w, "zone_" + name, most
        spans = [list(map(int, s)) for s in (show or hide)]
        if not 1 <= len(spans) <= 2:
            raise ValueError(f"{self.name}: one or two stretches")
        self.p = (int(cut[0]), 0, int(bool(show)), int(cut[1]), *spans[0], *(spans[1] if len(spans) > 1 else (0, 0)))

    def __enter__(self):
        self.before, self.w.group = self.w.group, self.name

    def __exit__(self, *_):
        self.w.group = self.before
        faces, lights = self.w.faces.pop((self.name,), []), self.w.lights.pop((self.name,), [])
        parts, room = [[]], self.most                                  # a group has room for 255 corners
        for f in faces:
            if room < len(f[3]):
                parts.append([])
                room = self.most
            parts[-1].append(f)
            room -= len(f[3])
        for k, part in enumerate(parts):
            if part:
                name = self.name + (f"_{k}" if k else "")
                self.w.faces[(name,)] = part
                if lights and not k:
                    self.w.lights[(name,)] = lights
                self.w.thing("gate", place=tuple(np.mean([f[3].mean(0) for f in part], 0)), name=name, p=self.p)


def way(w, name, points, **more):
    """w.road(), but a bend for which there is no room gets as large a radius as there is room for."""
    points = list(points)
    while True:
        try:
            return w.road(name, points, **more)
        except ValueError as e:
            m = re.search(r"at \(np.float64\(([-\d.]+)\), np.float64\(([-\d.]+)\)\).*at most a radius of (\d+) m", str(e))
            if not m or int(m[3]) < 12:
                raise
            x, y, r = float(m[1]), float(m[2]), int(m[3])
            k = min((k for k, p in enumerate(points) if isinstance(p, tuple)), key=lambda k: np.hypot(points[k][0] - x, points[k][1] - y))
            points[k] = (*points[k][:3], r - 1, *points[k][4:])


def bend_boards(w, r, s0, s1, side, off=3.0, every=12.0, size=4.2, bottom=.6, tex="bend_arrow", tag=None):
    """1 / 1 each. Boards with arrows round the outside of a bend, turned to whoever comes; `side`: where they stand. They
    point to the other side."""
    for k, s in enumerate(np.arange(s0, s1 + .01, every)):
        p, f, d = _level(r, s, side * (_verge(r, s, side) + off))
        n = unit(d * side * -.55 - f)                            # looks back along the road and a little across it
        rt = np.cross(-n, UP)
        left = side > 0
        c = [p - rt * size / 2 + UP * bottom, p - rt * size / 2 + UP * (bottom + size), p + rt * size / 2 + UP * (bottom + size), p + rt * size / 2 + UP * bottom]
        w.face(c, [(0, 128), (0, 0), (128, 0), (128, 128)] if left else [(128, 128), (128, 0), (0, 0), (0, 128)], tex, bright(), ALWAYS, tag or ("boards", r.name, int(s // 60), side))


def shut_mouth(w, r, s, side, name, tex="hazard", high=1.5, before=80.0):
    """9 / 9 and a block. Shuts the place where a short cut leaves a road at `s`, until the gate `name` is told to open: a row
    of boards where the road's edge would be if it did not widen there, and nothing of the mouth can be driven on. Call
    it while w.group is that gate's, or its faces stay."""
    old, w.group = w.group, name
    n = 8
    at = np.linspace(s - before * .82, s + 14, n + 1)
    for a, b in zip(at, at[1:]):
        p, q = r.place(a, side * (r.half + .35), -.1), r.place(b, side * (r.half + .35), -.1)
        k = 128 * max(1, round((b - a) / 4))
        c = [p, p + UP * high, q + UP * high, q]
        w.face(c if side < 0 else c[::-1], [(0, 128), (0, 0), (k, 0), (k, 128)] if side < 0 else [(k, 128), (k, 0), (0, 0), (0, 128)], tex, BOTH, ALWAYS)
    w.group = old
    w.block(r, s - before / 2, before / 2, side * (r.half + 6.3), 6.0, high=5, thing=name)


def way_sign(w, r, s, lane, gate=None, size=None, high=4.3, warn=92.0):
    """2 / 2 each. The sign that means the same on every track: a green arrow of lamps over the mouth of a way (`lane`, which
    leaves the road at `s`), and a smaller one beside the road `warn` metres before it (0: none). With the name of a `gate`
    there is one large sign, over whose arrow hangs a red cross of lamps until the gate is told to open. After the gate's
    faces, before the race's things. Black and yellow stripes are only for what is shut or a wall."""
    middle, _, _, right = r.frame(s, 0)
    side = 1 if (lane.place(4.0, 0, 0) - middle) @ right > 0 else -1
    size = size or (5.4 if gate else 4.4)
    tag = ("sign", r.name, round(s))

    def board(c, d, tex, wide, turned):
        t = [(128, 128), (128, 0), (0, 0), (0, 128)] if turned else [(0, 128), (0, 0), (128, 0), (128, 128)]
        x, z = d * wide / 2, UP * wide / 2
        w.face([c - x - z, c - x + z, c + x + z, c + x - z], t, tex, BOTH | CLEAR | GLOW, ALWAYS, tag)

    p, f, d = _level(lane, 6.0, 0)
    c = p + UP * (high + size / 2)
    outer = side * max(size / 2 + .3, float(lane.halves(np.array([6.0]))[int(side > 0)][0]) + .5)
    board(c, d, "sign_way", size, side < 0)
    _panel(w, p + d * outer + UP * (high + size * .5) / 2, d, UP, .3, high + size * .5 + 1, "post", tag, BOTH, NEAR, (8, 224))
    _panel(w, c + d * (outer + side * size / 2) / 2, d, UP, abs(outer) - size / 2 + .3, .3, "post", tag, BOTH, NEAR, (8, 32))
    if gate:
        old, w.group = w.group, gate
        board(c - f * .15, d, "sign_shut", size * 1.03, False)
        w.lamp(c - f * .4, (255, 60, 44), 2.2, 0, 40, 0)
        w.group = old
    else:
        w.lamp(c - f * .4, (70, 255, 140), 1.8, 0, 40, 0, tag)
        if warn:
            p, f, d = _level(r, s - warn, side * (_verge(r, s - warn, side) + 2.4))
            board(p + UP * 4.4, d, "sign_way", 3.2, side < 0)
            _panel(w, p + UP * 1.2, d, UP, .24, 3.4, "post", tag, BOTH, NEAR, (8, 109))


def lip_marks(w, r, s, half=7.5, deep=2.4):
    """1 / 1. Chevrons on the last metres before a leap: go."""
    q = np.array([s - deep, s])
    strip(w, r, q, np.c_[np.full(2, -half), np.full(2, .04)], np.c_[np.full(2, half), np.full(2, .04)], "leap_lip", GLOW, ALWAYS, ("lip", r.name, int(s)), size=(2.4, 2.4))


def end_face(w, r, s, deep, tex="concrete", flags=0, wide=.5):
    """1 / 1. Where a deck or a dam breaks off: what one sees when one looks at its end."""
    left, right = (float(q[0]) for q in r.halves(np.array([s])))
    p, _, d = _level(r, s, 0)
    a, b = r.place(s, -left - wide, -.06), r.place(s, right + wide, -.06)
    k = 16 * (left + right + 2 * wide)
    w.face([a - UP * deep, a, b, b - UP * deep], [(0, deep * 16), (0, 0), (k, 0), (k, deep * 16)], tex, BOTH | flags, ALWAYS, ("end", r.name, int(s)))


def seam(w, land, r, s, tex, reach=70.0, tile=12.0, before=True, floor=None, flags=0):
    """60 / 60. After land.lay(). Where a road leaves its bridge the land begins to belong to it, and a step runs across
    the country at that place, dark on its steep side: ground of the picture `tex` over it, level with both, up to the edges of
    the road. `before`: the bridge, or the gap, lies before `s`; `floor`: a height where there is no land at all."""
    way = 1 if before else -1
    rows = np.array([0, 7.8, 15.8, 26, 38, 50, reach - 8.2])
    cols = (-12.0, -.3, 3.0, 7.0, 13.0, 22.0)
    s0, last = s, len(cols) - 1

    def spot(k, j, side):
        at = s0 + way * cols[k]
        x = side * (float(r.halves(np.array([at]))[int(side > 0)][0]) + .2 + rows[j])
        q = r.place(at, x, 0)
        _, f, _ = _level(r, at, 0)
        g = [land.ground.at(*(q + f * way * t)[:2]) for t in ((-1, 0, 1) if k in (0, last) else (-1, 0, 1, 4))]
        g = [v for v in g if v is not None]
        z = max(g) if g else floor if floor is not None else q[2] - 1
        if j == 0 and k:
            z = max(q[2] - .1, z + .1)
        else:
            z += .05 if k in (0, last) or j == len(rows) - 1 else .25   # not under the ground: its corners would lie in the dark
        return np.array([q[0], q[1], z])

    for side in (-1, 1):
        for k in range(last):
            for j in range(len(rows) - 1):
                c = [spot(k, j, side), spot(k, j + 1, side), spot(k + 1, j + 1, side), spot(k + 1, j, side)]
                if side * way > 0:
                    c = c[::-1]
                w.face(c, [(q[0] * 128 / tile, -q[1] * 128 / tile) for q in c], tex, BOTH | flags, ALWAYS, ("seam", r.name, int(s), side))
    # and before the road's own beginning, where there is a gap
    left, right = (float(q[0]) for q in r.halves(np.array([s0])))
    a, b, c, d = spot(0, 0, -1), r.place(s0 - .3, -left - .2, -.04), r.place(s0 - .3, right + .2, -.04), spot(0, 0, 1)
    if before:
        w.face([a, b, c, d], [(q[0] * 128 / tile, -q[1] * 128 / tile) for q in (a, b, c, d)], tex, BOTH | flags, ALWAYS, ("seam", r.name, int(s), 0))
