"""What stands along roads: asphalt, verges, rails, walls, land, tunnels, bridges, lamps, houses.

Everything here only makes faces, lamps and blocks for a World. Pictures are named after what they
show; `design/pictures.md` lists them with the size that a picture covers.
"""
import numpy as np
from .path import unit
from .world import (ALWAYS, BOTH, CLEAR, FAR, GLOW, LAMP_ROW, NEAR, PIECE, ROAD, WET, CURL_ONE, WINDOWS, Road, World)

LAMP_EVERY = 30.0                    # metres: at sixty metres a second they pass on the beat


def pieces(r, s0, s1, long=PIECE):
    """A stretch of a road cut where chunks end, so that every chunk is one piece of it."""
    s0, s1 = r.stretch(s0, s1)
    at = [s0]
    for s in np.arange(np.floor(s0 / long) + 1, np.ceil(s1 / long) + 1) * long:
        if s < s1 - 0.5:
            at.append(float(s))
    at.append(s1)
    # The road can change width discontinuously where a branch begins.
    at = sorted(set(at) | {s for s in r.cuts if s0 < s < s1})
    return list(zip(at[:-1], at[1:]))


def strip(w, r, s, left, right, tex, flags=0, layer=ALWAYS, tag=None, size=(4.0, 4.0), texels=128, v0=0.0):
    """A ribbon along a road: at each s from the point `left` to the point `right` (each an array of
    (x, h) in the road's coordinates), seen from above. The picture covers size[0] metres across
    (None: just the whole width) and size[1] along."""
    s = np.asarray(s, float)
    a = r.place(s, left[:, 0], left[:, 1])
    b = r.place(s, right[:, 0], right[:, 1])
    across = np.linalg.norm(b - a, axis=1)
    k = texels / size[1]
    for i in range(len(s) - 1):
        if across[i] < 0.02 and across[i + 1] < 0.02:
            continue
        u = (texels, texels) if size[0] is None else (across[i] * texels / size[0], across[i + 1] * texels / size[0])
        va = -((s[i] * k) % texels) + v0
        vb = va - (s[i + 1] - s[i]) * k
        c = [a[i], a[i + 1], b[i + 1], b[i]]
        t = [(0, va), (0, vb), (u[1], vb), (u[0], va)]
        w.face(c, t, tex, flags, layer, tag)


def steps(a, b, step):
    """Retain both end stations while bounding the span of each face."""
    n = max(int(np.ceil((b - a) / step - 1e-6)), 1)
    return np.linspace(a, b, n + 1)


def surface(w, r, s0=None, s1=None, kind="asphalt", wet=False, step=4.0, far=16.0, lanes=None):
    """The road itself: a picture for each lane, the outer lines, and for far away one picture for
    all of it. `kind`_lane has a broken line at its right edge, `kind`_edge a whole one, `kind`_plain
    none, `kind`_far all three lanes."""
    lanes = lanes or r.lanes or 1
    flags = ROAD | (WET if wet else 0)
    plain = kind in ("steel_deck","wood_deck","ice","cobbles","tram_rail")
    for a,b in pieces(r,s0,s1):
        # Keep the angular grid across each curved stretch, including
        # transition pieces. Straight stretches need no transverse splits.
        rate = max((abs(k) for lo,hi,k,_ in r.curls if lo<=b and hi>=a),default=0)
        tag = ("road",r.name,round(a,1))
        edge = next(e for e in r.edges() if e[0]-1e-6 <= (a+b)/2 <= e[1]+1e-6)
        for layer,long in ((NEAR,step),(FAR,far)):
            s = steps(a,b,long)
            left,right = r.halves(s,edge)
            n = len(s)
            count = lanes if layer==NEAR else 1
            width = r.width/count
            for k in range(count):
                x0 = -r.half+width*k
                outer = k==count-1 or (k==0 and count>1)
                tex = kind if plain else kind+("_far" if layer==FAR else "_edge" if outer else "_lane")
                strips = max(1,int(np.ceil(rate*width/np.radians(20)-1e-6)))
                # The first inner lane has a line at its left as well: its left half is its right one, turned.
                both = layer==NEAR and k==1 and count>2 and not plain
                if both:
                    strips = max(2,2*((strips+1)//2))
                for j in range(strips):
                    x = x0+width*j/strips
                    L,R = np.full(n,x),np.full(n,x+width/strips)
                    if layer==FAR and strips==1:
                        L,R = -left,right
                    u = 128/strips
                    k0 = j*u
                    mirror = layer==NEAR and k==0 and count>1 and not plain
                    p,q = r.place(s,L),r.place(s,R)
                    for i in range(n-1):
                        v0 = -(s[i]*(32 if layer==NEAR or plain else 8) % 128)
                        v1 = v0-(s[i+1]-s[i])*(32 if layer==NEAR or plain else 8)
                        lo,hi = (128-k0,128-k0-u) if mirror or (both and j<strips//2) else (k0,k0+u)
                        if plain:
                            lo,hi = x*32,(x+width/strips)*32
                        w.face([p[i],p[i+1],q[i+1],q[i]],[(lo,v0),(lo,v1),(hi,v1),(hi,v0)],tex,flags,layer,tag)
            if layer==NEAR or strips>1:
                for side,have in ((-1,left),(1,right)):
                    if (have>r.half+.05).any():
                        inner,outer = np.full(n,side*r.half),side*have
                        x0,x1 = (outer,inner) if side<0 else (inner,outer)
                        strip(w,r,s,np.c_[x0,np.zeros(n)],np.c_[x1,np.zeros(n)],
                              kind if plain else kind+"_plain",flags,layer,tag)


def pipe(w, r, s0=None, s1=None, radius=None, every=24.0, tex="steel_deck", rib="steel_deck",
         colour=(110,205,255), soft=24.0):
    """18+ faces per section per mesh, 18 per near rib. Build before surface().
    The caller lays the surface outside this interval. The open ends ease
    into the circular section on the adjoining road.
    """
    a,b = r.stretch(s0,s1)
    radius = radius or r.half/np.pi
    if radius<=0 or abs(np.pi*radius-r.half)>.05:
        raise ValueError(f"{r.name}: pipe width must be 2*pi*radius")
    if not 1 <= round(CURL_ONE/radius) <= 32767:
        raise ValueError(f"{r.name}: pipe radius {radius} cannot be encoded")
    radius = CURL_ONE/round(CURL_ONE/radius)
    if abs(radius*np.pi-r.half)>.05:
        raise ValueError(f"{r.name}: use a width of {2*np.pi*radius:.4f} m for the stored radius")
    r.cuts.update((a,b))
    r.pipes.append((a,b))
    r.free.append((a,b,"pipe"))
    r.ground("steel",a,b).room("tunnel",a,b)
    if soft:
        # The full circle below takes precedence over each inward half.
        for at,length in ((a,min(a,soft)),(b,min(r.length-b,soft))):
            if length>0:
                r.curl(max(0,at-length),min(r.length,at+length),radius,length)
    r.curl(a,b,radius,0)
    surface(w,r,a,b,kind=tex,step=6,far=18,lanes=1)
    if every:
        for s in np.arange(a+every/2,b,every):
            tag = ("rib",r.name,float(s))
            x = np.linspace(-r.half,r.half,19)
            p,q = r.place(s-.16,x,.06),r.place(s+.16,x,.06)
            for i in range(18):
                w.face([p[i],q[i],q[i+1],p[i+1]],[(0,16),(0,0),(128,0),(128,16)],rib,GLOW,NEAR,tag)
            w.lamp(r.place(s,0,radius),colour,reach=radius+every,power=radius**2,glow=False)
            for side in (-1,1):
                w.lamp(r.place(s,side*r.half*.52,.32),colour,.32,LAMP_ROW,18,16,tag)
    return r


def beside(w, r, side, profile, s0=None, s1=None, step=4.0, far=16.0, flags=0, rough=None):
    """What goes on beside a road: `profile` is a list of (picture, dx, dh, width that the picture
    covers), from the road's edge outwards, each going on where the one before ended. `rough`: a
    function (s, number of the point) -> (dx, dh) added to the outer points, for rock."""
    for a, b in pieces(r, s0, s1):
        tag = ("road", r.name, round(a, 1))
        edge = next((e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1]), (0, r.length))
        for layer, long in ((NEAR, step), (FAR, far)):
            s = steps(a, b, long)
            left, right = r.halves(s, edge)
            x = (left if side < 0 else right).copy()
            h = np.zeros(len(s))
            v = 0.0
            for i, (tex, dx, dh, cover) in enumerate(profile):
                x1, h1 = x + dx, h + dh
                if rough:
                    d = np.array([rough(q, i) for q in s])
                    x1, h1 = x1 + d[:, 0], h1 + d[:, 1]
                if tex and not (layer == FAR and abs(dx) + abs(dh) < 0.5):
                    P, Q = np.c_[side * x, h], np.c_[side * x1, h1]
                    if side < 0:
                        P, Q = Q, P
                    strip(w, r, s, P, Q, tex, flags, layer, tag, size=(cover, cover))
                x, h = x1, h1


def shut(w, r, s, row, foot, ahead, tex="rock", tag=None, high=12.0, texels=128, cover=12.0):
    """A wall across the end of a bank: from the points `row` (metres to the right, up) down to the height `foot`.
    It is seen by whoever looks from ahead (1) or from behind (-1). Without it one would look in under the bank."""
    way = r.line.at(s)[1] * ahead
    for (x0, h0), (x1, h1) in zip(row, row[1:]):
        n = max(1, int(np.ceil((max(h0, h1) - foot) / high)))
        for k in range(n):
            hi, lo = k / n, (k + 1) / n
            c = [(x0, h0 + (foot - h0) * hi), (x1, h1 + (foot - h1) * hi), (x1, h1 + (foot - h1) * lo), (x0, h0 + (foot - h0) * lo)]
            c = [a for i, a in enumerate(c) if np.hypot(a[0] - c[i - 1][0], a[1] - c[i - 1][1]) > .01]
            if len(c) < 3:
                continue
            p = np.array([r.place(s, x, h) for x, h in c])
            if np.cross(p[2] - p[0], p[-1] - p[1]) @ way > 0:
                p, c = p[::-1], c[::-1]
            w.face(p, [(x * texels / cover, -h * texels / cover) for x, h in c], tex, 0, ALWAYS, tag or ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1)))


def _post(w, centre, length, width, axes, tex, tag):
    """Two crossing strips keep slim posts visible from end-on and across
    the road. Each axis spans the post width, length follows its shaft.
    """
    h = length/2
    u,v = width*32,np.linalg.norm(length)*32
    for axis in axes:
        d = axis*width/2
        w.face([centre-d-h,centre-d+h,centre+d+h,centre+d-h],
               [(0,v),(0,0),(u,0),(u,v)],tex,BOTH,NEAR,tag)


def rail(w, r, side, s0=None, s1=None, height=0.75, tex="rail", posts="post", off=0.25, step=4.0, spacing=8.0, crossed=True):
    """One face per span. Cross the near supports when they are also seen from the side."""
    for a, b in pieces(r, s0, s1):
        tag = ("road", r.name, round(a, 1))
        edge = next((e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1]), (0, r.length))
        for layer, long in ((NEAR, step), (FAR, 16.0)):
            s = steps(a, b, long)
            left, right = r.halves(s, edge)
            x = side * ((left if side < 0 else right) + off)
            lo, hi = r.place(s, x, np.full(len(s), height - 0.32)), r.place(s, x, np.full(len(s), height))
            for i in range(len(s) - 1):
                u0, u1 = s[i] * 32 % 128, s[i] * 32 % 128 + (s[i + 1] - s[i]) * 32
                c = [lo[i], hi[i], hi[i + 1], lo[i + 1]]
                t = [(u0, 64), (u0, 0), (u1, 0), (u1, 64)]
                w.face(c, t, tex, BOTH, layer, tag)
        for q in np.arange(np.ceil(a / spacing) * spacing, b, spacing):
            x = side * (float((r.halves(np.array([q]), edge)[0 if side < 0 else 1])[0]) + off + 0.06)
            p,ahead,up,d = r.frame(q,x)
            _post(w,p+up*height/2,up*height,.12,(ahead,d) if crossed else (d,),posts,tag)
    return r.side(side, "rail", s0, s1)


def box(w, middle, size, ahead=(1, 0, 0), tex="concrete", tag=None, layer=ALWAYS, flags=0, up=(0, 0, 1), metre=32.0, bottom=True, top=True):
    """A box: size along `ahead`, across, up. `tex`: one picture, or (sides, top)."""
    middle, ahead, up = np.asarray(middle, float), unit(ahead), unit(up)
    right = unit(np.cross(ahead, up))
    ahead = np.cross(up, right)
    l, b, h = (np.asarray(size, float) / 2)
    side, cap = (tex, tex) if isinstance(tex, str) else tex
    P = lambda x, y, z: middle + ahead * x * l + right * y * b + up * z * h
    def quad(c, wide, high, t):
        w.face(c, [(0, high * metre), (0, 0), (wide * metre, 0), (wide * metre, high * metre)], t, flags, layer, tag)
    quad([P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1)], 2 * b, 2 * h, side)
    quad([P(1, 1, -1), P(1, 1, 1), P(1, -1, 1), P(1, -1, -1)], 2 * b, 2 * h, side)
    quad([P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), P(-1, -1, -1)], 2 * l, 2 * h, side)
    quad([P(-1, 1, -1), P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1)], 2 * l, 2 * h, side)
    if top:
        quad([P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1)], 2 * b, 2 * l, cap)
    if bottom:
        quad([P(1, -1, -1), P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1)], 2 * b, 2 * l, cap)


def cross(w, foot, wide, high, tex, tag=None, layer=ALWAYS, turn=0.0, flags=0):
    """Two pictures standing crosswise: a tree, a bush. The picture is a whole one."""
    foot = np.asarray(foot, float)
    for a in (turn, turn + 90):
        d = np.array([np.cos(np.radians(a)), np.sin(np.radians(a)), 0]) * wide / 2
        z = np.array([0, 0, high])
        w.face([foot - d, foot - d + z, foot + d + z, foot + d], [(0, 128), (0, 0), (128, 0), (128, 128)], tex, CLEAR | BOTH | flags, layer, tag)


def lamps(w, r, side=1, every=LAMP_EVERY, s0=None, s1=None, height=8.5, off=1.1, arm=3.0, colour=(255, 190, 110), size=1.2,
          reach=30.0, power=80.0, start=0.0, post="lamp_post", both=False):
    """4 / 0 per lamp. The bulb remains visible beyond the near posts."""
    s0, s1 = r.stretch(s0, s1)
    n = 0
    for s in np.arange(np.ceil((s0 - start) / every) * every + start, s1 + 0.01, every):
        for k in ((-1, 1) if both else (side if side else (1 if n % 2 else -1),)):
            left, right = r.halves(np.array([s]))
            x = k * (float((left if k < 0 else right)[0]) + off)
            tag = ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))
            p,ahead,up,d = r.frame(s,x)
            _post(w,p+up*height/2,up*height,.2,(ahead,d),post,tag)
            if arm:
                _post(w,p+up*height-k*d*arm/2,d*arm,.16,(ahead,up),post,tag)
            w.lamp(r.place(s, x - k * arm, height - 0.45), colour, size, LAMP_ROW, reach, power, tag)
            w.block(r, s, 0.15, x, 0.2, 0, height)
        n += 1


def tunnel(w, r, s0, s1, wall="tunnel_wall", roof="tunnel_roof", high=6.0, rise=2.0, every=LAMP_EVERY, colour=(255, 170, 80),
           face="rock", mouth=(14.0, 10.0), lit=True, side_kind="wall", power=20.0):
    """A tube over the road: straight walls, a flat arch, a row of lamps under the roof, and at each
    end a face of `face` round the opening (metres to each side, metres over it), None for none."""
    s0, s1 = r.stretch(s0, s1)
    r.side(0, side_kind, s0, s1).room("tunnel", s0, s1)
    r.free.append((s0, s1, "tunnel"))
    ring = [(0.0, 0.0), (0.0, high * 0.68), (0.18, high * 0.9), (0.5, high)]
    for a, b in pieces(r, s0, s1):
        tag = ("road", r.name, round(a, 1))
        edge = next((e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1]), (0, r.length))
        for layer, long in ((NEAR, 4.0), (FAR, 16.0)):
            s = steps(a, b, long)
            left, right = r.halves(s, edge)
            wide = left + right
            n = len(s)
            pts = [np.c_[-left + wide * k, np.full(n, h)] for k, h in ring] + [np.c_[right - wide * k, np.full(n, h)] for k, h in ring[-2::-1]]
            for i in range(len(pts) - 1):
                tex = wall if i in (0, len(pts) - 2) else roof
                strip(w, r, s, pts[i + 1], pts[i], tex, 0, layer, tag, size=(4.0, 4.0))
    if every and lit:
        for s in np.arange(np.ceil(s0 / every) * every, s1 + 0.01, every):
            w.lamp(r.place(s, 0, high - 0.25), colour, 0.35, LAMP_ROW, 22.0, power, ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1)))
    if face:
        for s, back in ((s0, False), (s1, True)):
            if s < 1 or s > r.length - 1:
                continue
            left, right = (float(q[0]) for q in r.halves(np.array([s])))
            # Allow for bank, grade and the chord of a curved lane.
            clear = [(-left + (left+right)*k, h) for k,h in ring]
            clear += [(right - (left+right)*k, h) for k,h in ring[-2::-1]]
            left += .55
            right += .55
            wide = left + right
            inner = [(-left + wide * k, h) for k, h in ring] + [(right - wide * k, h) for k, h in ring[-2::-1]]
            inner[3] = (inner[3][0], high+.55)
            W, H = mouth
            outer = [(-left - W, -2.0), (-left - W, high * 0.7), (-left - W * 0.5, high + H * 0.8), (-left + wide / 2, high + H),
                     (right + W * 0.5, high + H * 0.8), (right + W, high * 0.7), (right + W, -2.0)]
            tag = ("road", r.name, round(np.floor(min(s, r.length - 1) / PIECE) * PIECE, 1))
            for i in range(len(inner) - 1):
                # Close the allowance with a concrete lining. Otherwise
                # daylight shows through between the arch and the wall.
                for low,high_ring,picture in ((inner,outer,face),(clear,inner,"concrete")):
                    rim = [low[i],high_ring[i],high_ring[i+1],low[i+1]]
                    if back:
                        rim.reverse()
                    w.face([r.place(s,x,h) for x,h in rim],
                           [(x*24,-h*24) for x,h in rim],picture,0,ALWAYS,tag)


def bridge(w, r, s0, s1, thick=1.6, side="concrete", under="concrete", piers=40.0, ground=None, wide=0.6, pier=(2.4, 5.0), rails=True, span=8.0):
    """The road on a deck of its own, with piers down to `ground` (a height or a function of x, y)."""
    s0, s1 = r.stretch(s0, s1)
    r.free.append((s0, s1, "bridge"))
    for a, b in pieces(r, s0, s1):
        tag = ("road", r.name, round(a, 1))
        edge = next((e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1]), (0, r.length))
        for layer, long in ((NEAR, span), (FAR, 24.0)):
            s = steps(a, b, long)
            left, right = r.halves(s, edge)
            n = len(s)
            A, B = np.c_[-left - wide, np.zeros(n)], np.c_[right + wide, np.zeros(n)]
            A2, B2 = A - [0, thick], B - [0, thick]
            strip(w, r, s, A2, A, side, 0, layer, tag)
            strip(w, r, s, B, B2, side, 0, layer, tag)
            strip(w, r, s, B2, A2, under, 0, layer, tag)
            if layer == NEAR:
                strip(w, r, s, A, np.c_[-left, np.zeros(n)], side, 0, layer, tag)
                strip(w, r, s, np.c_[right, np.zeros(n)], B, side, 0, layer, tag)
    if piers:
        for s in np.arange(s0 + piers / 2, s1, piers):
            foot = r.place(s, 0, -thick)
            g = ground(foot[0], foot[1]) if callable(ground) else (ground if ground is not None else 0.0)
            if foot[2] - g > 2:
                box(w, (foot[0], foot[1], (foot[2] + g) / 2 - 0.5), (*pier, foot[2] - g + 1), r.line.at(s)[1] * [1, 1, 0], side,
                    ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1)), top=False, bottom=False)
    if rails:
        rail(w, r, -1, s0, s1)
        rail(w, r, 1, s0, s1)


class Land:
    """The ground everywhere: a height for each place, that comes up or down to meet the roads.

    `base(x, y)` is how high it would be without them (arrays). `near`: so far from a road's edge it
    is as high as the road; until `far` it goes over into its own height. Pictures by slope and
    height: `paint(x, y, z, steep)` gives the name (steep: 0 flat, 1 upright)."""

    def __init__(self, world, base, near=3.0, far=45.0, below=0.35):
        self.world, self.base, self.near, self.far, self.below = world, base, near, far, below
        self.roads = None
        self.ground = None  # Actual triangles become available after lay().

    def gather(self):
        """Middle points of all roads the land follows, every four metres, in cells of 64 m."""
        pts, owner, station = [], [], []
        for r in self.world.roads:
            s = steps(0, r.length, 4.0)
            keep = np.ones(len(s), bool)
            for a, b, _ in r.free:
                keep &= ~((s > a) & (s < b))
            s = s[keep]
            if not len(s):
                continue
            p, ahead, up, right = r.line.at(s)
            left, rr = r.halves(s)
            owner.extend([r]*len(s))
            station.extend(s)
            pts.append(np.c_[p, right[:, :2], left, rr, right[:, 2]])
        self.owner, self.station = np.array(owner,object), np.array(station)
        self.roads = np.vstack(pts) if pts else np.zeros((0, 8))
        self.cells = {}
        for i, (cx, cy) in enumerate((self.roads[:, :2] // 64).astype(int)):
            self.cells.setdefault((cx, cy), []).append(i)

    def height(self, x, y):
        """How high the land is at places (arrays or numbers)."""
        if self.roads is None:
            self.gather()
        x, y = np.asarray(x, float), np.asarray(y, float)
        flat_x, flat_y = np.atleast_1d(x).ravel(), np.atleast_1d(y).ravel()
        out = np.asarray(self.base(flat_x, flat_y), float) * np.ones(len(flat_x))
        key = np.c_[flat_x // 64, flat_y // 64].astype(int)
        order = np.lexsort((key[:, 1], key[:, 0]))
        start = 0
        while start < len(order):
            k = tuple(key[order[start]])
            end = start
            while end < len(order) and tuple(key[order[end]]) == k:
                end += 1
            here = order[start:end]
            start = end
            near = [i for dx in (-1, 0, 1) for dy in (-1, 0, 1) for i in self.cells.get((k[0] + dx, k[1] + dy), ())]
            if not near:
                continue
            q = self.roads[near]
            dx, dy = flat_x[here][:, None] - q[:, 0], flat_y[here][:, None] - q[:, 1]
            across = dx * q[:, 3] + dy * q[:, 4]
            far2 = dx * dx + dy * dy
            best = far2.argmin(1)
            n = np.arange(len(here))
            half = np.where(across[n, best] < 0, q[best, 5], q[best, 6])
            off = np.sqrt(far2[n, best]) - half
            k2 = np.clip((off - self.near) / (self.far - self.near), 0, 1)
            k2 = k2 * k2 * (3 - 2 * k2)
            lie = q[best, 2] + np.clip(across[n, best], -half - 6, half + 6) * q[best, 7] - self.below * (1 + np.clip(-off, 0, 1))
            out[here] = lie * (1 - k2) + out[here] * k2
        return out.reshape(np.shape(x)) if np.shape(x) else float(out[0])

    def lay(self, paint, reach=40.0, cell=12.0, mid_reach=160.0, far_cell=48.0, far_reach=900.0, texels=128, cover=12.0, skip=None, closed=False):
        """Lay after paving. A callable cell(road, start, end) can tighten the bank mesh on bends. `closed`: for land
        with roads far above one another; no hillside is left out between two banks, and where land breaks off above
        lower land a rock face hangs down."""
        from .terrain import lay
        lay(self, paint, cell, reach, mid_reach, far_cell, far_reach, texels, cover, skip, closed)
        self.world.land = self


def sea(w, z, x0, y0, x1, y1, cell=96.0, tex="sea", cover=16.0, skip=None):
    """A level sheet of water, in tiles; `skip(x, y)`: no water in the tile there."""
    for x in np.arange(x0, x1, cell):
        for y in np.arange(y0, y1, cell):
            if skip and skip(x + cell / 2, y + cell / 2):
                continue
            k = 128 / cover
            c = [(x, y, z), (x, y + cell, z), (x + cell, y + cell, z), (x + cell, y, z)]
            w.face(c, [(0, 0), (0, -cell * k), (cell * k, -cell * k), (cell * k, 0)], tex, 0, ALWAYS, ("sea", int(x // cell), int(y // cell)))


def house(w, middle, size, yaw=0.0, wall="wall_white", roof="roof_tile", windows="windows", floors=2, base=None, tag=None, flags=0,
          pitch=0.35, storey=3.0, door=None):
    """8 / 8 pitched, 5 / 5 flat. A house with walls showing a picture of one storey and two windows for every storey x 4 m, a pitched
    roof (pitch 0: a flat one). `middle`: on the ground."""
    x, y, z = middle
    l, b = size
    h = floors * storey
    a = np.radians(yaw)
    d, e = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
    o = np.array([x, y, z])
    P = lambda i, j, k: o + d * i * l / 2 + e * j * b / 2 + np.array([0, 0, k])
    lo = -2.0 if base is None else base
    for c, wide in (([P(-1, -1, lo), P(-1, -1, h), P(1, -1, h), P(1, -1, lo)], l), ([P(1, -1, lo), P(1, -1, h), P(1, 1, h), P(1, 1, lo)], b),
                    ([P(1, 1, lo), P(1, 1, h), P(-1, 1, h), P(-1, 1, lo)], l), ([P(-1, 1, lo), P(-1, 1, h), P(-1, -1, h), P(-1, -1, lo)], b)):
        n = max(round(wide / 4.0), 1) * 128
        w.face(c, [(0, -lo * 128 / storey), (0, -floors * 128), (n, -floors * 128), (n, -lo * 128 / storey)], windows, WINDOWS | flags, ALWAYS, tag)
    if pitch:
        t = b / 2 * pitch * 2
        r0, r1 = o + d * -l / 2 + [0, 0, h + t], o + d * l / 2 + [0, 0, h + t]
        s = np.hypot(b / 2, t) * 32
        w.face([P(-1, -1, h), r0, r1, P(1, -1, h)], [(0, s), (0, 0), (l * 32, 0), (l * 32, s)], roof, 0, ALWAYS, tag)
        w.face([P(1, 1, h), r1, r0, P(-1, 1, h)], [(0, s), (0, 0), (l * 32, 0), (l * 32, s)], roof, 0, ALWAYS, tag)
        w.face([P(-1, 1, h), r0, P(-1, -1, h)], [(0, t * 32), (b * 16, 0), (b * 32, t * 32)], wall, 0, ALWAYS, tag)
        w.face([P(1, -1, h), r1, P(1, 1, h)], [(0, t * 32), (b * 16, 0), (b * 32, t * 32)], wall, 0, ALWAYS, tag)
    else:
        w.face([P(-1, -1, h), P(-1, 1, h), P(1, 1, h), P(1, -1, h)], [(0, 0), (0, b * 16), (l * 16, b * 16), (l * 16, 0)], roof, 0, ALWAYS, tag)


def noise(seed=0, size=80.0, octaves=3):
    """A smooth random field: f(x, y) from about -1 to 1, bumps `size` metres apart."""
    rng = np.random.default_rng(seed)
    tables = [rng.uniform(-1, 1, (64, 64)) for _ in range(octaves)]

    def f(x, y):
        x, y = np.asarray(x, float), np.asarray(y, float)
        total, k, s = 0.0, 1.0, size
        for t in tables:
            u, v = x / s, y / s
            i, j = np.floor(u).astype(int), np.floor(v).astype(int)
            a, b = u - i, v - j
            a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
            q = lambda di, dj: t[(i + di) % 64, (j + dj) % 64]
            total = total + k * ((q(0, 0) * (1 - a) + q(1, 0) * a) * (1 - b) + (q(0, 1) * (1 - a) + q(1, 1) * a) * b)
            k, s = k * 0.5, s * 0.5
        return total
    return f
