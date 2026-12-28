"""What a closed track of the Grand Prix needs besides its roads: which edges make the lap, the line, and what
lies on the road for whoever races: pads, bulbs, cassettes, ramps, short cuts.

    lap(w, (main, None, None), (home, None, None))      # after the last joint, in driving order
    grid(w, main, 120)
    pad(w, main, 300, x=-4)
    bulbs(w, main, 340, x=-3, to=3)
    tapes(w, main, 420)
    hump(w, main, 520, high=2.2)                        # before surface(): the road rises and falls again
    leap(w, main, 700, gap=24, high=2.6)                # the same, and nothing where it falls
    cut(w, main, 610, lane, often=40, push=True)

Metres; x to the right of the road's middle.
"""

__all__ = ["lap", "grid", "pad", "bulbs", "tapes", "hump", "leap", "cut"]


def _number(w):
    """Number the edges of all roads as World.write will do."""
    n = 0
    for r in w.roads:
        r.number = n
        n += len(r.edges())


def lap(w, *legs):
    """The lap in driving order: each leg is a road with its first and last metres (None: the road's end). Every edge
    gets a thing of the kind `follow` with its place in the lap; a leg may run against its road."""
    _number(w)
    order = 0
    for r, a, b in legs:
        a = 0.0 if a is None else a if a >= 0 else r.length + a
        b = r.length if b is None else b if b >= 0 else r.length + b
        lo, hi = min(a, b), max(a, b)
        inside = [e for e in r.edges() if min(e[1], hi) - max(e[0], lo) > 1]
        for e in inside if b > a else inside[::-1]:
            order += 1
            w.thing("follow", r, (e[0] + e[1]) / 2, name=f"lap_{order}", p=(order, int(b < a)))


def grid(w, r, s, back=False):
    """The line. Behind it the road should be straight for eighty metres: twelve cars stand there."""
    w.thing("grid", r, s, name="line", p=(int(back),))


def pad(w, r, s, x=0.0, long=9.0, wide=4.0):
    """Arrows on the road that push; the game draws them."""
    w.thing("pad", r, s, x, p=(round(long * 50), round(wide * 50)))


def bulbs(w, r, s, x=0.0, to=None, many=5, step=5.0):
    """A string of small lamps from x to `to` metres right of the middle."""
    w.thing("bulbs", r, s, x, h=0.7, p=(many, round(step * 100), round(((x if to is None else to) - x) * 100)))


def tapes(w, r, s, x=0.0, many=4, step=3.0):
    """Cassettes that hang in a row across the road."""
    w.thing("tapes", r, s, x, h=1.0, p=(many, round(step * 100)))


def hump(w, r, s, high=2.0, down=26.0, ramp=40.0):
    """A ramp over which one jumps, with the road going on under it."""
    r.lip(s, down, high, ramp)
    r.ground("asphalt" if r.grounds[0][2] == "asphalt" else r.grounds[0][2], s, s + down)
    w.thing("ramp", r, s, p=(1,))


def leap(w, r, s, gap=22.0, high=2.4, ramp=44.0):
    """The same, and there is no road where one comes down too early."""
    r.lip(s, gap, high, ramp)
    r.free.append((s - 1, s + gap + 1, "gap"))
    w.thing("ramp", r, s, p=(2,))


def cut(w, r, s, way, often=30, push=False):
    """A road that leaves the lap at `s` metres of r (made with r.at(s).out(x)) and comes back to it farther on.
    `push`: only somebody with a push in hand is faster on it. After the last joint."""
    _number(w)
    w.thing("cut", r, s - 2, name=f"cut_{way.name}", p=(way.number + 1, often, int(push)))
