"""A town by night beside a race: streets like canyons, low walls with arrows of light, people behind them, signals.

    canyon(w, main, 1, 0, 300, seed=3)                  # houses wall to wall, shops below, signs over the road
    border(w, main, -1, 0, 300, "wall_pink")            # the low wall that one scrapes along
    crowd(w, main, 1, 40, 90)                           # people behind it
    signal(w, place, ahead, 6, (10, 11, 12))            # red, amber, green: each in a lamp style of its own
    lanterns(w, main, 100, colour)                      # a string of lamps from house to house
    tube(w, r, side, a, b, "cyan", h=.4)                # a line of light along a road
    overlay(w, main, 200, 216, "road_net", 8)           # painted over the paving

Signs are read by whoever races along the road, so houses show their front and the flank that comes first; `back` adds
the other flank for places that one sees from the far side, `roof` the top.
"""
import numpy as np
from .build import pieces, steps, strip
from .path import unit
from .street import _NEON, _panel
from .world import ALWAYS, BOTH, CLEAR, FAR, GLOW, LAMP_ROW, NEAR, PIECE, ROAD, WET, WINDOWS

__all__ = ["apart", "canyon", "border", "crowd", "signal", "lanterns", "tube", "overlay", "panel", "sign", "TUBES", "rolling", "arrows", "pave", "tower", "arch", "facing", "spots", "washes", "underpass", "seen_from"]

TUBES = dict(red=0, amber=1, green=2, cyan=3, pink=4, violet=5, white=6, orange=7)
UP = np.array([0.0, 0.0, 1.0])


BESIDE = 18


def apart(w):
    """From here on whatever is built stands beside the road: in pieces of their own, so that the renderer finds the
    road's pieces first and paints them first. Call it when the roads and the ground are there. A lamp lights only what has
    its own style: so each one is set twice, for the road and for what is beside it, and seen once."""
    if w.style == BESIDE:
        return
    w.style = BESIDE
    if getattr(w, "lamp_both", None):
        return
    single = w.lamp_both = w.lamp

    def lamp(place, colour, size=0.3, flags=0, reach=16.0, power=6.0, tag=None, style=None, glow=True):
        if style is None and w.style == BESIDE:
            single(place, colour, size, flags, reach, power, tag, 0, glow)
            if power:
                single(place, colour, size, flags, reach, power, tag, BESIDE, False)
        else:
            single(place, colour, size, flags, reach, power, tag, style, glow)
    w.lamp = lamp


def panel(w, middle, right, up, wide, high, tex, tag=None, flags=BOTH, layer=ALWAYS, uv=(128, 128), style=None):
    """A rectangle round its middle; letters read from left to right along `right`."""
    x, z, p = np.asarray(right, float) * wide / 2, np.asarray(up, float) * high / 2, np.asarray(middle, float)
    w.face([p - x - z, p - x + z, p + x + z, p + x - z], [(0, uv[1]), (0, 0), (uv[0], 0), uv], tex, flags, layer, tag, style)


def verge(r, s, side):
    """How far the road goes to a side."""
    return float(r.halves(np.array([float(s)]))[int(side > 0)][0])


def tag_of(r, s):
    """The chunk of the road's own faces there."""
    return "road", r.name, round(np.floor(s / PIECE) * PIECE, 1)


def canyon(w, r, side, a, b, kinds="abcdef", floors=(5, 6, 7, 8), depth=14.0, pitch=21.0, off=4.2, shops=True, signs=.6, seed=1,
           roof=False, back=False, base=-3.0, glow=True, low=.2):
    """Houses side by side. `signs`: how many of them carry one, as a share. 3 / 2 faces each, one more for a sign.
    `low`: how many are only a shop with the skyline over it, 1 / 1; that is where a street breathes, and what the sky
    fills costs next to nothing."""
    a, b = r.stretch(a, b)
    rng = np.random.default_rng(seed)
    n = max(1, round((b - a) / pitch))
    at = np.linspace(a, b, n + 1)
    storeys = [int(rng.choice(floors)) for _ in range(n)]
    # Never two next to each other, nor the first or the last: those are corners.
    for i in range(1, n - 1):
        if storeys[i - 1] and rng.random() < low / (1 - low):
            storeys[i] = 0
    faces = [str(rng.choice(list(kinds))) for _ in range(n)]
    foot = [r.place(s, side * (verge(r, s, side) + off)) for s in at]
    for i in range(n):
        p, q = foot[i].copy(), foot[i + 1].copy()
        low = min(p[2], q[2])
        p[2] = q[2] = low
        along = unit(q - p)
        wide = float(np.linalg.norm(q - p)) + .3
        into = side * np.cross(along, UP)
        high = storeys[i] * 3.0 + 4
        tag = ("town", r.name, side, i // 2, round(a))
        tex = "block_" + faces[i]
        middle = (p + q) / 2
        read = along * side                                  # to the right as one looks at the front
        k = 128 / 12
        shop = shops if isinstance(shops, bool) else rng.random() < shops
        if not storeys[i]:
            panel(w, middle + UP * (4.4 + base) / 2, -read, UP, wide, 4.4 - base, "shop_" + str(rng.choice(list("abcd"))), tag, 0, ALWAYS,
                  (128 * max(1, round(wide / 8)), 128 * (4.4 - base) / 4.2))
            continue
        for layer, lo in ((FAR, base), (NEAR, 4.4 if shop else base)):
            panel(w, middle + UP * (high + lo) / 2, -read, UP, wide, high - lo, tex, tag, WINDOWS, layer, (8 * wide, (high - lo) * k))
        if shop:
            panel(w, middle + UP * (4.4 + base) / 2, -read, UP, wide, 4.4 - base, "shop_" + str(rng.choice(list("abcd"))), tag, 0, NEAR,
                  (128 * max(1, round(wide / 8)), 128 * (4.4 - base) / 4.2))
        for end, face, near in ((p, into * side, 1), (q, into * -side, -1)):
            if near < 0 and not back and i + 1 < n and storeys[i + 1] >= storeys[i]:
                continue
            other = i - near
            lo = storeys[other] * 3.0 + 3 if 0 <= other < n else base
            if lo >= high - 1:
                continue
            panel(w, end + into * depth / 2 + UP * (high + lo) / 2, face, UP, depth, high - lo, tex, tag, WINDOWS, ALWAYS, (8 * depth, (high - lo) * k))
        if roof:
            panel(w, middle + into * depth / 2 + UP * high, along, into * -side, wide, depth, "block_roof", tag, 0, ALWAYS, (16 * wide, 16 * depth))
        if rng.random() < signs:
            sign(w, middle - into * .2 + UP * rng.uniform(5.2, 7.5), along, -into, str(rng.choice(list("abcdefghijkl"))), tag, glow)


def sign(w, foot, ahead, out, letter, tag=None, glow=True, large=1.0):
    """A sign that hangs out over the pavement from `foot`, with its light. 1 / 1."""
    wide, high = (7.6 * large, 4.4 * large) if letter in "abcdef" else (4.4 * large, 8.8 * large)
    right = np.cross(ahead, UP)
    middle = np.asarray(foot) + np.asarray(out) * wide / 2 + UP * high / 2
    panel(w, middle, right, UP, wide, high, "sign_" + letter, tag, CLEAR | BOTH | GLOW, ALWAYS)
    if glow:
        w.lamp(middle - np.asarray(ahead) * .5, _NEON[letter], .4, 0, 15, 0, tag)


def underpass(w, r, a, b, tex="tiles_under", roof="tunnel_roof", high=5.6, step=12.0, far=24.0, every=22.0, colour=(170, 220, 255), power=30.0):
    """A square tunnel, 3 / 3 per 12 / 24 m: walls whose picture is as high as they are, a level roof, light from under it.
    What stands in it and shines (`arch`) is up to the caller."""
    a, b = r.stretch(a, b)
    r.side(0, "wall", a, b).room("tunnel", a, b)
    r.free.append((a, b, "tunnel"))
    for side in (-1, 1):
        border(w, r, side, a, b, tex, high=high, step=step, far=far, cover=high, glow=False)
    for lo, hi in pieces(r, a, b):
        for layer, long in ((NEAR, step), (FAR, far)):
            s = steps(lo, hi, long)
            left, right = r.halves(s)
            n = np.full(len(s), high)
            strip(w, r, s, np.c_[right + .15, n], np.c_[-left - .15, n], roof, 0, layer, ("road", r.name, round(lo, 1)), size=(4.0, 4.0))
    for s in np.arange(a + every / 2, b, every):
        w.lamp(r.place(s, 0, high * .55), colour, 0, 0, every, power, tag_of(r, s), glow=False)


def border(w, r, side, a=None, b=None, tex="wall_pink", high=1.0, off=.12, step=12.0, far=24.0, cover=4.0, glow=True):
    """A low wall whose picture runs with the race: 1 per 12 / 24 m. One scrapes along it."""
    for lo, hi in pieces(r, a, b):
        tag = ("road", r.name, round(lo, 1))
        edge = next(e for e in r.edges() if e[0] - 1e-6 <= (lo + hi) / 2 <= e[1] + 1e-6)
        for layer, long in ((NEAR, step), (FAR, far)):
            s = steps(lo, hi, long)
            x = side * (r.halves(s, edge)[int(side > 0)] + off)
            p, q = r.place(s, x, np.full(len(s), -.15)), r.place(s, x, np.full(len(s), high))
            for i in range(len(s) - 1):
                u0 = s[i] % cover * 128 / cover
                u1 = u0 + (s[i + 1] - s[i]) * 128 / cover
                c, t = [p[i], q[i], q[i + 1], p[i + 1]], [(u0, 128), (u0, 0), (u1, 0), (u1, 128)]
                w.face(c[::-side], t[::-side], tex, BOTH | (GLOW if glow else 0), layer, tag)   # its front to the road, for the light
    return r.side(side, "wall", a, b)


def crowd(w, r, side, a, b, off=1.0, high=3.6, wide=8.0, pictures=("crowd_night_a", "crowd_night_b")):
    """People behind the wall, 1 / 1 per 8 m."""
    a, b = r.stretch(a, b)
    n = max(1, round((b - a) / wide))
    at = np.linspace(a, b, n + 1)
    p = [r.place(s, side * (verge(r, s, side) + off), -.1) for s in at]
    for i in range(n):
        u = (0, 128) if i % 3 else (128, 0)
        w.face([p[i], p[i] + UP * high, p[i + 1] + UP * high, p[i + 1]], [(u[0], 128), (u[0], 0), (u[1], 0), (u[1], 128)], pictures[i % len(pictures)],
               CLEAR | BOTH | GLOW, ALWAYS, ("crowd", r.name, side, round(at[i] // 32)))


def signal(w, place, ahead, high, styles, wide=None, tag=None, across=False, glow=1.0):
    """A traffic light `high` metres from top to bottom, its middle at a place, seen by whoever drives along `ahead`: red,
    amber, green, each in its style. `across`: the lights side by side."""
    d = unit(np.cross(ahead, UP))
    f = unit(np.cross(UP, d))
    one = high / 3
    p = np.asarray(place, float)
    way = d if across else -UP
    for k, (tex, colour) in enumerate((("lens_red", (255, 50, 40)), ("lens_amber", (255, 180, 40)), ("lens_green", (50, 255, 130)))):
        q = p + way * (k - 1) * one
        t = ("lens", k, *(tag or (round(p[0]), round(p[1]))))
        panel(w, q, d, UP, one, one, tex, t, GLOW, ALWAYS, style=styles[k])
        w.lamp(q - f * .3, colour, one * .3 * glow, 0, 6 + one * 3, 10 + 25 * one, t, style=styles[k])


def spots(w, r, a, b, colours, every=44.0, high=9.0, reach=17.0, power=90.0, side=3.0):
    """The light of a street, once in so many metres and from side to side: it colours the road under it and the houses
    beside it. A lamp nearer to a wall than eight metres would have the compiler cut the wall into tiles, and what lies
    in no light at all stays in large pieces: so there are few of them, in the middle and high up."""
    a, b = r.stretch(a, b)
    for k, s in enumerate(np.arange(a + every / 2, b, every)):
        p = r.place(s, side * (1 if k % 2 else -1))
        w.lamp(p + UP * high, colours[k % len(colours)], 0, 0, reach, power, tag_of(r, s), glow=False)


def washes(w, r, a, b, colours, every=26.0, high=23.0, power=420.0, side=3.0):
    """Coloured light on the fronts of the houses and on nothing else: it hangs just so high that it does not reach the
    road, and too far from the walls for the compiler to cut them up."""
    a, b = r.stretch(a, b)
    for k, s in enumerate(np.arange(a + every / 2, b, every)):
        for way in (-1, 1):
            p = r.place(s, side * way)
            w.lamp(p + UP * high, colours[(k + (way > 0)) % len(colours)], 0, 0, high - .5, power, tag_of(r, s), glow=False)


def lanterns(w, r, s, colours=((255, 170, 70),), many=5, high=7.5, wide=None, size=.34, hang=1.2):
    """Lamps on a rope across the road, that are only seen; what they light is a matter of `spots`."""
    p, f, u, d = r.frame(s)
    f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
    wide = wide or r.width + 6
    for k in range(many):
        x = (k + .5) / many * 2 - 1
        w.lamp(p + d * x * wide / 2 + UP * (high + hang * x * x), colours[k % len(colours)], size, LAMP_ROW, 13, 0, tag_of(r, s))


def tube(w, r, side, a, b, colour, h=.5, thick=.16, off=.05, step=8.0, far=24.0, x=None):
    """A line of light beside a road at a height, or at `x` metres right of its middle. 1 per 8 / 24 m."""
    v = TUBES[colour] * 16
    for lo, hi in pieces(r, a, b):
        tag = ("road", r.name, round(lo, 1))
        for layer, long in ((NEAR, step), (FAR, far)):
            s = steps(lo, hi, long)
            at = side * (r.halves(s)[int(side > 0)] + off) if x is None else np.full(len(s), float(x))
            p, q = r.place(s, at, np.full(len(s), h)), r.place(s, at, np.full(len(s), h + thick))
            for i in range(len(s) - 1):
                w.face([p[i], q[i], q[i + 1], p[i + 1]], [(8, v + 14), (8, v + 2), (120, v + 2), (120, v + 14)], "tubes", BOTH | GLOW, layer, tag)


def overlay(w, r, a, b, tex, size=4.0, x0=None, x1=None, step=8.0, lift=.03, flags=CLEAR, layer=NEAR, turn=False):
    """A picture laid over the paving from x0 to x1 metres right of the middle; it covers `size` metres. `turn`: its up
    runs across the road."""
    k = 128 / size
    for lo, hi in pieces(r, a, b):
        s = steps(lo, hi, step)
        left, right = r.halves(s)
        L = -left if x0 is None else np.full(len(s), float(x0))
        R = right if x1 is None else np.full(len(s), float(x1))
        p, q = r.place(s, L, np.full(len(s), lift)), r.place(s, R, np.full(len(s), lift))
        for i in range(len(s) - 1):
            v0, v1 = -(s[i] - a) * k, -(s[i + 1] - a) * k
            c = [(0, v0), (0, v1), ((R[i + 1] - L[i + 1]) * k, v1), ((R[i] - L[i]) * k, v0)]
            if turn:
                c = [(v, u) for u, v in c]
            w.face([p[i], p[i + 1], q[i + 1], q[i]], c, tex, flags | ROAD, layer, ("road", r.name, round(lo, 1)))


def arrows(w, r, s, side, wide=4.0, tex="chevron", many=3, gap=9.0, high=2.4, off=1.2, face=.5):
    """Boards on the outside of a bend that say to which side it goes: they stand on `side`, point to the other one."""
    for k in range(many):
        p, f, u, d = r.frame(s + (k - (many - 1) / 2) * gap, side * (verge(r, s, side) + off))
        look = unit(f * [1, 1, 0] * face + side * d * [1, 1, 0])
        right = np.cross(look, UP)
        panel(w, p + UP * (1.0 + high / 2), right if side < 0 else -right, UP, wide, high, tex, ("arrows", r.name, round(s)), BOTH | GLOW, ALWAYS, (256, 128))


def pave(w, corners, tex="concrete_plain", size=4.0, flags=0, tag=None, layer=ALWAYS):
    """A level piece of ground, clockwise from above."""
    c = np.asarray(corners, float)
    w.face(c, c[:, :2] * [128 / size, -128 / size], tex, flags, layer, tag)


def rolling(roads, skip=(), soft=22.0):
    """A height for every place that follows the roads and lies smoothly between them: `ground` for Land. `skip`:
    stretches (road, a, b) that it does not follow, because they lie above or below the town."""
    pts = []
    for r in roads:
        s = np.arange(0, r.length, 12.0)
        for other, a, b in skip:
            if other is r:
                s = s[(s < a) | (s > b)]
        pts.append(r.line.at(s)[0])
    pts = np.vstack(pts)

    def ground(x, y):
        x, y = np.asarray(x, float), np.asarray(y, float)
        fx, fy = np.atleast_1d(x).ravel(), np.atleast_1d(y).ravel()
        out = np.empty(len(fx))
        for i in range(0, len(fx), 512):
            d2 = (fx[i:i + 512, None] - pts[:, 0]) ** 2 + (fy[i:i + 512, None] - pts[:, 1]) ** 2
            k = 1 / (d2 + soft * soft) ** 2
            out[i:i + 512] = (k * pts[:, 2]).sum(1) / k.sum(1)
        return out.reshape(np.shape(x)) if np.shape(x) else float(out[0])
    return ground


def tower(w, x, y, z, wide, deep, high, tex="block_a", yaw=0.0, roof=False, crown=None):
    """A house that stands by itself, 4 / 4. `crown`: a line of light round its top, 4 more."""
    a = np.radians(yaw)
    e, n = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
    p = np.array([x, y, z + high / 2 - 1])
    tag = ("tower", round(x), round(y))
    for out, right, half, long in ((-n, e, deep, wide), (e, n, wide, deep), (n, -e, deep, wide), (-e, -n, wide, deep)):
        q = p + out * half / 2
        panel(w, q, right, UP, long, high + 2, tex, tag, WINDOWS, ALWAYS, (8 * long, (high + 2) * 128 / 12))
        if crown:
            v = TUBES[crown] * 16
            t = q + out * .1 + UP * high / 2
            w.face([t - right * long / 2 - UP * .4, t - right * long / 2 + UP * .4, t + right * long / 2 + UP * .4, t + right * long / 2 - UP * .4],
                   [(8, v + 14), (8, v + 2), (120, v + 2), (120, v + 14)], "tubes", GLOW, ALWAYS, tag)
    if roof:
        panel(w, p + UP * high / 2, e, n, wide, deep, "block_roof", tag, 0, ALWAYS, (16 * wide, 16 * deep))


def arch(w, r, s, colour, high=7.0, thick=.45, off=.7, slope=.0, style=None):
    """A gate of light over the road: two posts and a beam, 3 / 3. `slope`: how far its feet stand apart from its beam."""
    v = TUBES[colour] * 16
    left, right = -verge(r, s, -1) - off, verge(r, s, 1) + off
    P = lambda x, h: r.place(s, x, h)
    uv = [(8, v + 14), (8, v + 2), (120, v + 2), (120, v + 14)]
    tag = ("arch", r.name, round(s // 40), style)
    for x, way in ((left, 1), (right, -1)):
        w.face([P(x - thick / 2 - way * slope, -.2), P(x - thick / 2, high), P(x + thick / 2, high), P(x + thick / 2 - way * slope, -.2)], uv,
               "tubes", BOTH | GLOW, ALWAYS, tag, style)
    w.face([P(left, high - thick), P(left, high), P(right, high), P(right, high - thick)], uv, "tubes", BOTH | GLOW, ALWAYS, tag, style)


def facing(r, x, y, dx, dy, side, off=3.0, most=400.0):
    """Where whoever looks from (x, y) along (dx, dy) sees the houses at that side of the road: metres along it."""
    s = np.arange(0, r.length, 1.0)
    d = r.halves(s)[int(side > 0)] + off
    p = r.place(s, side * d)
    along = (p[:, 0] - x) * dx + (p[:, 1] - y) * dy
    beside = np.abs((p[:, 1] - y) * dx - (p[:, 0] - x) * dy)
    beside[(along < 20) | (along > most)] = 1e6
    k = int(beside.argmin())
    return float(s[k]), p[k]


class seen_from:
    """Leaves out the faces that turn their backs on whoever drives by: `with seen_from(w, towards_the_road): house(...)`.
    What shows both its sides stays."""

    def __init__(self, w, way, least=-.3):
        self.w, self.way, self.least = w, unit(np.asarray(way, float) * [1, 1, 0]), least

    def __enter__(self):
        self.put = self.w.face
        self.w.face = self.take

    def take(self, corners, uv, tex, flags=0, *more, **named):
        c = np.asarray(corners, float)
        n = np.cross(c[-1] - c[1], c[2 % len(c)] - c[0]) if len(c) > 3 else np.cross(c[2] - c[0], c[1] - c[0])
        if flags & BOTH or n @ self.way > self.least * np.linalg.norm(n):
            self.put(corners, uv, tex, flags, *more, **named)

    def __exit__(self, *_):
        del self.w.face
