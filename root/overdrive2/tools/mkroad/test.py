"""Write the small test circuit on stdout. Two half-width roads split off the
straight. One climbs a vertical loop, moving sideways to clear its own entry.
The other runs under a roof before both roads meet again.
"""
from math import cos, sin, pi, sqrt


def stroke(*values):
    """Keep the fixture compact while retaining submillimetre precision."""
    print(*(f'{v:.6f}'.rstrip('0').rstrip('.') if isinstance(v, float) else v for v in values))


def shifted(length, delta, steps):
    """A smooth sideways traverse with the given arc length and lateral offset."""
    # Integrate forward speed, leaving the other component for sideways travel.
    y = 0
    for i in range(steps + 1):
        t = i / steps
        dx = delta * (1 - cos(2*pi*t)) / length
        if i:
            q = (i - .5) / steps
            y += length / steps * sqrt(1 - (delta*(1-cos(2*pi*q))/length)**2)
        yield delta*(t - sin(2*pi*t)/(2*pi)), y, dx, sqrt(1 - dx*dx)


def circuit():
    """Two semicircles and a hill, closing the long route between the forks."""
    r = 192/pi
    for i in range(48):
        a = pi*i/48
        yield (r*(cos(a)-1), 160+r*sin(a), 0), (-sin(a), cos(a), 0), (0, 0, 1)
    # Scale the hill's pitch to use 228 m of road in 224 m of plan.
    low, high = 0, .5
    for _ in range(40):
        a = (low+high)/2
        if sum(4*cos(a*sin(2*pi*(i+.5)/57)) for i in range(57)) > 224:
            low = a
        else:
            high = a
    y, z = 160, 0
    for i in range(57):
        b = a*sin(2*pi*i/57)
        yield (-2*r, y, z), (0, -cos(b), sin(b)), (0, sin(b), cos(b))
        b = a*sin(2*pi*(i+.5)/57)
        y -= 4*cos(b)
        z += 4*sin(b)
    for i in range(48):
        a = pi*i/48
        yield (-r*(1+cos(a)), -64-r*sin(a), 0), (sin(a), -cos(a), 0), (0, 0, 1)
    for i in range(17):
        yield (0, -64+4*i, 0), (0, 1, 0), (0, 0, 1)


def loop():
    """The advance around the loop consumes the arc left after sideways motion."""
    path = list(shifted(84, -delta, 21))
    for i in range(20):
        yield (4, 4*i, 0), (0, 1, 0), (0, 0, 1)
    turn = list(shifted(160, delta, 40))
    r = turn[-1][1]/(2*pi)
    for x, arc, dx, speed in turn[:-1]:
        a = arc/r
        yield (4+x, 80+r*sin(a), r*(1-cos(a))), (dx, speed*cos(a), speed*sin(a)), (0, -sin(a), cos(a))
    for x, y, dx, dy in path:
        yield (4+delta+x, 80+y, 0), (dx, dy, 0), (0, 0, 1)


def point(s, across, over=0):
    """Use the game's ahead cross up basis for every corner."""
    p, a, u = s
    return tuple(p[i]+across*(a[i-2]*u[i-1]-a[i-1]*u[i-2])+over*u[i] for i in range(3))


def quad(tex, flags, p, q, r, s, width=128, layer=1):
    """Attach a single four-metre tile along a strip."""
    stroke('f', tex, flags, layer, 4, *p, 0, 128, *q, 0, 0, *r, width, 0, *s, width, 128)


def road(name, samples, w):
    """Draw from left to right across the deck and up both parapets."""
    stroke('edge', name, 0, len(samples))
    for i, (p, a, u) in enumerate(samples):
        stroke('s', *p, *a, *u, w, w, 10 if name == 'loop' else 2, 1, 1, w//4,
               2 if name == 'tunnel' and 6 <= i <= 34 else 0)
    for i, (a, b) in enumerate(zip(samples, samples[1:])):
        if i % 12 == 0:
            stroke('chunk', 0)
        # Preserve the outer edges at every sample when changing detail.
        quad(0, 26, point(a,-w), point(b,-w), point(b,w), point(a,w), w*64, layer=2)
        for x in range(-w, w, 4):
            quad(3 if x+4 == w else 0, 26, point(a,x), point(b,x), point(b,x+4), point(a,x+4), layer=0)
        roof = name == 'tunnel' and 6 <= i < 34
        h = 6 if roof else .8
        for side in (-w,w):
            if name != 'main' and side == (w if name == 'tunnel' else -w) and (i < 3 or i >= len(samples)-4):
                continue
            if name == 'loop' and side < 0 and i < 20:
                continue  # The tunnel's wall already occupies this plane.
            l, r = (a,b) if side > 0 else (b,a)
            quad(1, 2, point(l,side), point(r,side), point(r,side,h), point(l,side,h), h*16, layer=int(roof))
        if roof:
            quad(1, 2, point(a,w,h), point(b,w,h), point(b,-w,h), point(a,-w,h))
        if i % (6 if roof else 12) == 2:
            stroke('lamp', *point(a,w-1,5), 255, 160, 80, .55, 0, 26, 22)
            stroke('light', *point(a,-w+1,4), 60, 155, 255, 20, 13)


def box(x, y, h):
    """Put four walls and a roof on a freestanding roadside box."""
    p = [(x+dx,y+dy,0) for dx,dy in [(-4,-4),(-4,4),(4,4),(4,-4)]]
    q = [(a,b,h) for a,b,_ in p]
    for i in range(4):
        quad(2, 0, p[i], q[i], q[i-1], p[i-1])
    quad(1, 0, *q)


stroke('region', 'test', 0)
stroke('sun', 195, 15, 15, 12)
for tex in ('wet_lane', 'asphalt_plain', 'wet_plain', 'wet_edge'):
    stroke('tex', tex)
low, high = 0, 24
for _ in range(40):
    delta = (low+high)/2
    if list(shifted(84, delta, 21))[-1][1] > 80:
        low = delta
    else:
        high = delta
road('main', list(circuit()), 8)
road('tunnel', [((-4,4*i,0),(0,1,0),(0,0,1)) for i in range(41)], 4)
road('loop', list(loop()), 4)
for end in (0,1):
    for edge, x in [('tunnel',-4), ('loop',4)]:
        stroke('link', 'main', end, edge, 1-end, x-4, x+4, -x)
        stroke('link', edge, 1-end, 'main', end, -4, 4, x)
for y in range(-60,181,60):
    stroke('chunk', 0)
    for i in range(3):
        box(-30-i*14,y,12+((i*7+y)%23))
# A start on the approach to the fork, facing north.
stroke('thing', 1, 'start', '-', 'main', 612, -2, 0, -2, -64, 0, 90, *([0]*8))


def add_practice():
    """Append a kit world while preserving the original three edge numbers."""
    import sys
    from pathlib import Path
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
    from kit.practice import practice
    for line in practice().write(None).splitlines():
        fields = line.split()
        if fields[0] in ('region','sun'):
            continue
        if fields[0]=='f':
            fields[1]=str(int(fields[1])+4)
        if fields[0]=='link':
            for k in (1,3):
                fields[k]=str(int(fields[k])+3)
        print(*fields)


add_practice()
