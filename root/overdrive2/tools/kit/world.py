"""Regions: roads that hang together, and faces, lamps and things that stand along them; written
as raw text for the compiler (tools/mkroad).

    w = World("coast", horizon="sea", dusk=(285, 6), dawn=(75, 4))
    a = w.road("Corniche", [(0, 0, 40), (0, 400, 44, 160), (300, 900, 52, 120), ...], width=12)
    b = w.road("Old road", [a.at(620).out(+9), (120, 700, 38, 60), ..., c.at(300).into(-4)], width=6)

A road is a Line with a width; `a.at(s)` is a place on it, `a.end` its end. `.out(x)`: a new road
begins there, x metres right of the middle, in the direction of travel; `.into(x)`: a road ends
there and goes on on this one. The road is cut and widened there by itself. `.back` turns the
direction of travel round: a.at(620).back.out(+9) leaves those who come the other way.
"""
import os
import numpy as np
from .path import Line, heading, joined, level_line, loop_line, unit, tilted, roll_line, ramp_line, ease

GROUND = dict(nothing=0, asphalt=1, wet=2, concrete=3, cobbles=4, gravel=5, sand=6, salt=7, snow=8, ice=9,
              steel=10, water=11, wood=12, grass=13)
SIDE = dict(wall=0, rail=1, drop=2, soft=3, water=4)
ROOM = dict(open=0, street=1, tunnel=2, hall=3, sea=4)
CLEAR, BOTH, GLOW, WET, ROAD, FILM, OLD, WINDOWS = 1, 2, 4, 8, 16, 32, 64, 128
CLOSED, SECRET, OLD_ROAD, WIDE, PIPE = 1, 2, 4, 8, 16
CURL_ONE = 16384
NEAR, ALWAYS, FAR = 0, 1, 2
BLOCK = dict(hard=0, breaks=1, mesh=2, light=3)
LAMP_BLINKS, LAMP_ANSWERS, LAMP_ROW = 1, 2, 4
PIECE = 48.0                         # metres of road that make a chunk
LEAD = 24.0                          # a road that begins or ends at another one keeps its direction so long


class Port:
    """A place on a road where another one may begin or end."""

    def __init__(self, road, s, turned=False):
        self.road, self.s, self.turned = road, float(s), turned

    @property
    def back(self):
        return Port(self.road, self.s, not self.turned)

    def frame(self, x=0.0):
        p, ahead, up, right = self.road.line.at(self.s)
        if self.turned:
            ahead, right = -ahead, -right
        return p + right * x, ahead, up, right

    def out(self, x=0.0):
        return Joint(self, x, True)

    def into(self, x=0.0):
        return Joint(self, x, False)


class Joint:
    """The beginning (out) or the end of a road at a port, `x` metres right of its middle."""

    def __init__(self, port, x, out):
        self.port, self.x, self.out = port, float(x), out


class Road:
    """One road with everything that changes along it. All places along it are metres from its
    beginning; `None` for an end of a stretch means the road's own."""

    def __init__(self, world, name, line, width, lanes, ground, sides, flags, room):
        self.world, self.name, self.line = world, name, line
        self.half = width / 2
        self.width, self.lanes, self.flags = width, lanes, flags
        self.length = line.length
        self.grounds = [(0, self.length, ground)]
        self.sides = {-1: [(0, self.length, sides[0])], 1: [(0, self.length, sides[1])]}
        self.rooms = [(0, self.length, room)]
        self.curls = []
        self.pipes = []
        self.wider = []              # (side, s0, s1, extra metres, metres until it is there, from which end)
        self.free = []               # stretches the land does not follow: bridges, tunnels
        self.cuts = {0.0, self.length}
        self.joints = []             # (joint, end of the other road, that road)
        self.number = None           # of its first edge
        self.surface = True          # whether finish() lays asphalt on it

    # --- places ---
    def at(self, s):
        """A port at `s` metres (negative: from the end)."""
        s = float(s) if s >= 0 else self.length + s
        return Port(self, min(max(s, 0.0), self.length))

    @property
    def begin(self):
        return self.at(0).back

    @property
    def end(self):
        return Port(self, self.length)

    def bank(self, s0, s1, degrees, soft=32.0):
        """Add up to a quarter turn to the road's bank. Ease back to the
        previous frame at both ends of the stretch, including on a slope.
        """
        a,b = self.stretch(s0,s1)
        if abs(degrees)>90 or soft<=0 or a>=b:
            raise ValueError(f"{self.name}: bank requires +/-90 degrees or less and a positive transition")
        t = np.minimum(self.line.d-a,b-self.line.d)/min(soft,(b-a)/2)
        self.line = tilted(self.line,degrees*ease(t))
        return self

    def lip(self, at, gap, high, ramp=44.0):
        """A jump: the road rises `high` metres over the last `ramp` metres before `at`, has no
        surface for `gap` metres and goes on at its old height. Whoever is fast flies over it.
        Call it before other roads join this one behind the gap.
        """
        d, p = self.line.d, self.line.p.copy()
        up = np.clip((d-at+ramp)/ramp,0,1)**2
        down = np.clip((d-at)/gap,0,1)
        p[:,2] += high*np.where(d<=at,up,1-down)
        old = self.length
        self.line = Line(p,self.line.up)
        self.length = self.line.length
        # The slopes make the line a little longer: its end is where the last cut was.
        self.cuts = {c if c<old-1e-6 else self.length for c in self.cuts}
        for name in ("grounds","rooms"):
            setattr(self,name,[(a,self.length if b>=old-1e-6 else b,what) for a,b,what in getattr(self,name)])
        self.sides = {k: [(a,self.length if b>=old-1e-6 else b,what) for a,b,what in v] for k,v in self.sides.items()}
        self.ground("nothing",at,at+gap)
        return self

    def curl(self, s0, s1, radius, soft=24.0):
        """Bend the cross-section upwards for positive radius. Ease in and
        out over soft metres inside the stretch. Zero soft gives a full arc.
        """
        a,b = self.stretch(s0,s1)
        if not radius or soft < 0 or b<=a:
            raise ValueError(f"{self.name}: curl requires a radius and positive length")
        code = round(CURL_ONE/radius)
        if not -32768 <= code <= 32767 or not code:
            raise ValueError(f"{self.name}: radius {radius} cannot be encoded")
        self.curls.append((a,b,code/CURL_ONE,min(soft,(b-a)/2)))
        return self

    def curvature(self, s):
        """Match the stored inverse radius at each sample, including signs."""
        s = np.asarray(s,float)
        result = np.zeros_like(s)
        for a,b,k,soft in self.curls:
            t = np.clip(np.minimum(s-a,b-s)/soft,0,1) if soft else (s>=a)&(s<=b)
            result = np.where((s>=a)&(s<=b),k*t*t*(3-2*t),result)
        return np.rint(result*CURL_ONE)/CURL_ONE

    def frame(self, s, x=0.0):
        """Surface frame after walking x metres along the transverse arc."""
        p, ahead, up, right = self.line.at(s)
        x = np.asarray(x,float)[...,None]
        if not self.curls:
            return p+right*x, ahead, up, right
        angle = self.curvature(s)[...,None]*x
        sin,cos = np.sin(angle),np.cos(angle)
        span = x*np.sinc(angle/np.pi)
        lift = x*.5*angle*np.sinc(angle/(2*np.pi))**2
        return p+right*span+up*lift, ahead, up*cos-right*sin, right*cos+up*sin

    def place(self, s, x=0.0, h=0.0):
        """Position above the local surface, even at the top of a pipe."""
        p, _, up, _ = self.frame(s,x)
        return p+up*np.asarray(h,float)[...,None]

    def stretch(self, s0, s1):
        s0 = 0.0 if s0 is None else (s0 if s0 >= 0 else self.length + s0)
        s1 = self.length if s1 is None else (s1 if s1 >= 0 else self.length + s1)
        return max(s0, 0.0), min(s1, self.length)

    # --- what changes along it ---
    def ground(self, what, s0=None, s1=None):
        self.grounds.append((*self.stretch(s0, s1), what))
        return self

    def side(self, side, what, s0=None, s1=None):
        for k in ((-1, 1) if side == 0 else (side,)):
            self.sides[k].append((*self.stretch(s0, s1), what))
        return self

    def room(self, what, s0=None, s1=None):
        self.rooms.append((*self.stretch(s0, s1), what))
        return self

    def widen(self, side, s0, s1, extra, soft=40.0):
        """`extra` metres more to one side from s0 to s1, growing and going over `soft` metres."""
        s0, s1 = self.stretch(s0, s1)
        self.wider.append((side, s0, s1, extra, soft, 0))
        return self

    @staticmethod
    def of(stretches, s):
        """What holds at s: the last that was said."""
        for a, b, what in reversed(stretches):
            if a - 1e-6 <= s <= b + 1e-6:
                return what

    def halves(self, s, edge=None):
        """How far one can drive to the left and to the right at s (arrays). `edge`: seen from the
        stretch (s0, s1), because a road is wider only up to a cut, not beyond it."""
        s = np.asarray(s, float)
        left, right = np.full(s.shape, self.half), np.full(s.shape, self.half)
        for side, a, b, extra, soft, end in self.wider:
            if edge and (b <= edge[0] + 1e-6 or a >= edge[1] - 1e-6):
                continue
            up = np.clip((s - a) / soft, 0, 1) if end != -1 else np.ones(s.shape)
            down = np.clip((b - s) / soft, 0, 1) if end != 1 else np.ones(s.shape)
            k = np.minimum(up, down)
            k = k * k * (3 - 2 * k) * ((s >= a - 1e-6) & (s <= b + 1e-6))
            if side < 0:
                left = np.maximum(left, self.half + extra * k)
            else:
                right = np.maximum(right, self.half + extra * k)
        return left, right

    def edges(self):
        c = sorted(self.cuts)
        out = [c[0]]
        for s in c[1:]:
            if s - out[-1] >= 8.0 or (s == self.length and len(out) == 1):
                out.append(s)
            elif s != self.length:
                raise ValueError(f"{self.name}: two junctions closer than 8 m at {s:.0f}")
        out[-1] = self.length
        return list(zip(out[:-1], out[1:]))

    def edge_of(self, s):
        """The number of the edge that holds s, and metres along it."""
        for k, (a, b) in enumerate(self.edges()):
            if a - 1e-6 <= s <= b + 1e-6:
                return self.number + k, s - a
        raise ValueError(f"{self.name} has no place at {s}")


class World:
    """A region: roads, faces, lamps, blocks, things."""

    # Visibility limits scenery, rich limits the near mesh. Both are metres.
    def __init__(self, name, horizon="sea", dusk=(290, 6), dawn=(80, 4), seed=1,
                 *, visibility=None, rich=180):
        self.name, self.horizon, self.dusk, self.dawn = name, horizon, dusk, dawn
        self.roads, self.tex, self.faces, self.lights = [], {}, {}, {}
        self.blocks, self.things, self.links = [], [], []
        self.random = np.random.default_rng(seed)
        self.forecourts = []
        self.land = None
        self.visibility, self.rich = visibility, rich
        self.style = 0
        self.group = None

    # --- roads ---
    def road(self, name, points, width=12.0, lanes=3, ground="asphalt", sides=("rail", "rail"), bank=None,
             flags=0, room="open", soft=9.0):
        """A road through `points`: (x, y, z, radius, bank), a Joint at either end, or a finished
        Line; ("loop", radius, aside) between two points on a straight."""
        if isinstance(points, Line):
            line, first, last = points, None, None
        else:
            points = list(points)
            first = points[0] if isinstance(points[0], Joint) else None
            last = points[-1] if isinstance(points[-1], Joint) else None
            if first:
                p, ahead, up, _ = first.port.frame(first.x)
                points[0:1] = [tuple(p), tuple(p + ahead * LEAD)]
                self.level(name, ahead, up)
            if last:
                p, ahead, up, _ = last.port.frame(last.x)
                points[-1:] = [tuple(p - ahead * LEAD), tuple(p)]
                self.level(name, ahead, up)
            line = self.build(points, bank, soft, first, last)
        r = Road(self, name, line, width, lanes, ground, sides, flags, room)
        self.roads.append(r)
        for joint, end in ((first, 0), (last, 1)):
            if joint:
                self.tie(joint, r, end)
        return r

    @staticmethod
    def level(name, ahead, up):
        if up[2] < 0.7:
            raise ValueError(f"{name}: an ordinary road can only join one that lies on the ground")

    def build(self, points, bank, soft, first, last):
        """Carry each roll through subsequent bends until another one unwinds it."""
        parts, run = [], []
        rolled = 0
        for p in points:
            if isinstance(p[0], str):
                if len(run)<2:
                    raise ValueError(f"{p[0]} needs a straight approach")
                line = level_line(run,bank,soft)
                if rolled:
                    line = tilted(line,rolled)
                parts.append(line)
                place,ahead,up,_ = line.at(line.length)
                if p[0]=="loop":
                    parts.append(loop_line(place,ahead,up,p[1],p[2]))
                elif p[0]=="roll":
                    parts.append(roll_line(place,ahead,up,p[1],p[2]))
                    rolled += p[1]
                else:
                    raise ValueError(f"no such piece of road: {p[0]}")
                place,ahead,up,_ = parts[-1].at(parts[-1].length)
                run = [tuple(place),tuple(place+ahead*LEAD)]
            else:
                run.append(tuple(p))
        tail = level_line(run,bank,soft)
        parts.append(tilted(tail,rolled) if rolled else tail)
        line = joined(parts) if len(parts)>1 else parts[0]
        # Where it joins others it takes over their slant.
        for joint, end in ((first, 0), (last, 1)):
            if joint:
                place, ahead, up, _ = joint.port.frame(joint.x)
                t = line.d if end == 0 else line.length - line.d
                k = np.clip(1 - t / LEAD, 0, 1)[:, None]
                # The last metres are exactly the other road's straight line.
                q = np.clip((LEAD - t) / (LEAD - 7), 0, 1)[:, None]
                q = q * q * (3 - 2 * q)
                straight = place + np.outer(t if end == 0 else -t, ahead)
                line = Line(line.p * (1 - q) + straight * q, line.up * (1 - k) + up * k)
        return line

    def under(self, road, s0, s1, drop, *, ramp=0, side=1, name=None):
        """Copy a deck upside down. Optional turning ramps leave and rejoin
        the top road at offsets just beyond its edge. Lay steel surfaces on
        the result and its .ramps after all joints have been made.
        """
        a,b = road.stretch(s0,s1)
        if b-a<8 or drop<=0 or ramp<0 or a<ramp or b+ramp>road.length:
            raise ValueError(f"{road.name}: leave room for the underside and both {ramp} m ramps")
        name = name or road.name+"_under"
        s = np.linspace(a,b,max(2,round((b-a)*2))+1)
        p,_,up,_ = road.line.at(s)
        below = self.road(name,Line(p-[0,0,drop],-up),width=road.width,
                          lanes=road.lanes,ground="steel",sides=("rail","rail"))
        below.free.append((0,below.length,"under"))
        below.ramps = []
        if ramp:
            if drop<road.half+3 or side not in (-1,1):
                raise ValueError(f"{name}: allow half a road width plus 3 m under the deck and choose side +/-1")
            for end in (0,1):
                upper = road.at(b+ramp if end else a-ramp)
                lower = below.at(below.length if end else 0)
                off = side*road.width
                start,finish = (lower.out(),upper.into(off)) if end else (upper.out(off),lower.into())
                path = ramp_line(start.port.frame(start.x),finish.port.frame(finish.x),side*(180 if end else -180))
                r = self.road(name+("_out" if end else "_in"),path,width=road.width,lanes=road.lanes,ground="steel")
                r.free.append((0,r.length,"ramp"))
                self.tie(start,r,0)
                self.tie(finish,r,1)
                below.ramps.append(r)
        return below

    def tie(self, joint, road, end):
        """Join the beginning (end 0) or the end of a road to a port: cut and widen there."""
        port, other = joint.port, joint.port.road
        other.cuts.add(port.s)
        other.joints.append((joint, end, road))
        # The other road's edge that one comes from (out) or goes on along (into).
        before = joint.out != port.turned
        reach = abs(joint.x) + road.half - other.half
        side = (1 if joint.x > 0 else -1) * (-1 if port.turned else 1)
        if reach > 0.01:
            soft = 50.0
            if before:
                other.wider.append((side, max(port.s - soft * 1.6, 0), port.s, reach, soft, 1))
            else:
                other.wider.append((side, port.s, min(port.s + soft * 1.6, other.length), reach, soft, -1))

    # --- faces ---
    def picture(self, name):
        if name not in self.tex:
            self.tex[name] = len(self.tex)
        return self.tex[name]

    def face(self, corners, uv, tex, flags=0, layer=ALWAYS, tag=None, style=None):
        """Three or four corners, clockwise as one looks at the front, with texels (u, v)."""
        key = (self.group,) if self.group else (tag or self.tag(corners), self.style if style is None else style)
        uv = np.asarray(uv, float)
        if not flags & FILM:  # A film frame has a clamped, absolute vertical coordinate.
            uv = uv - np.floor(uv.min(0) / 128) * 128
        self.faces.setdefault(key, []).append((self.picture(tex), flags, layer, np.asarray(corners, float), uv))

    @staticmethod
    def tag(corners):
        c = np.mean(np.asarray(corners, float), axis=0)
        return ("at", int(c[0] // 64), int(c[1] // 64), int(c[2] // 48))

    def lamp(self, place, colour, size=0.3, flags=0, reach=16.0, power=6.0, tag=None, style=None, glow=True):
        """A lamp that is seen (glow) and lights what is near."""
        place = np.asarray(place, float)
        key = (self.group,) if self.group else (tag or self.tag([place]), self.style if style is None else style)
        self.lights.setdefault(key, []).append((place, colour, size, flags, reach, power, glow))

    def block(self, road, s, half, x, wide, low=0.0, high=2.0, kind="hard", thing=None):
        """Something solid on or beside a road."""
        self.blocks.append((road, s, half, x, wide, low, high, BLOCK[kind], thing))

    def thing(self, kind, road=None, s=0.0, x=0.0, h=0.0, name=None, target=None, place=None, yaw=0.0, p=()):
        """Something the game knows (tools/kit/kinds.py)."""
        self.things.append((kind, road, s, x, h, name, target, place, yaw, tuple(p) + (0,) * (8 - len(p))))

    # --- writing ---
    def illuminated_faces(self):
        """Give paving under each station its lamp switch, regardless of
        construction order. A face can have only one baked light style.
        Keep the author's original faces intact for repeated exports.
        """
        faces = self.faces.copy()
        reach = 20  # Outer tubes at ±8 m cast 12 m along the road from 6 m up.
        for r,s,style in self.forecourts:
            p,f,_,_ = r.frame(s)
            for key,group in list(faces.items()):
                tag = key[0]
                if (len(key)!=2 or key[1]!=0 or not isinstance(tag,tuple) or
                        len(tag)!=3 or tag[:2]!=("road",r.name) or not s-reach-PIECE<=tag[2]<=s+reach):
                    continue
                inside,outside = [],[]
                for face in group:
                    if face[1]&ROAD and abs((face[3].mean(0)-p)@f)<reach:
                        inside.append(face)
                    else:
                        outside.append(face)
                if inside:
                    faces[tag,style] = faces.get((tag,style),[])+inside
                    if outside:
                        faces[key] = outside
                    else:
                        del faces[key]
        return faces

    def write(self, path):
        """Write the complete raw file, or return it for a composite fixture."""
        from .kinds import KINDS
        from .atlas import records
        out = []
        say = out.append
        n = 0
        for r in self.roads:
            r.number = n
            n += len(r.edges())
        say(f"region {self.name} {self.horizon}")
        for field, metres in (("visibility", self.visibility), ("rich", self.rich)):
            if metres is None:
                continue
            if isinstance(metres, bool) or not isinstance(metres, (int, np.integer)) or not 1 <= metres <= 1200:
                raise ValueError(f"{self.name}: {field} needs whole metres in 1..1200, got {metres!r}")
            say(f"{field} {int(metres)}")
        say("sun %g %g %g %g" % (*self.dusk, *self.dawn))
        for t in self.tex:
            say(f"tex {t}")
        total = 0.0
        for r in self.roads:
            for k, (a, b) in enumerate(r.edges()):
                count = max(int(round((b - a) / 4)), 1) + 1
                s = np.linspace(a, b, count)
                p, ahead, up, _ = r.line.at(s)
                left, right = r.halves(s, (a, b))
                flags = r.flags
                if max(left.max(),right.max()) >= 128:
                    flags |= WIDE
                if any(lo<=a and hi>=b for lo,hi in r.pipes):
                    flags |= PIPE
                curl = r.curvature(s)
                say(f"edge {r.name.replace(' ', '_')}{'' if len(r.edges()) == 1 else '.' + str(k)} {flags} {count}")
                total += b - a
                for i in range(count):
                    at = min(max(s[i], a + 0.01), b - 0.01)
                    say("s %.3f %.3f %.3f  %.5f %.5f %.5f  %.5f %.5f %.5f  %.2f %.2f  %d %d %d %d %d" % (
                        *p[i], *ahead[i], *up[i], left[i], right[i], GROUND[r.of(r.grounds, at)],
                        SIDE[r.of(r.sides[-1], at)], SIDE[r.of(r.sides[1], at)], r.lanes, ROOM[r.of(r.rooms, at)]) + (f" {curl[i]:.10g}" if curl[i] else ""))
        for l in self.junctions():
            say("link %d %d %d %d %.2f %.2f %.2f" % l)
        names = {t[5] for t in self.things if t[5]}
        faces = self.illuminated_faces()
        for key in sorted(faces.keys() | self.lights.keys(), key=str):
            if len(key) == 1:
                if key[0] not in names:
                    raise ValueError(f"faces belong to {key[0]}, but no thing has that name")
                say(f"group {key[0]}")
            else:
                say(f"chunk {key[1]} # {key[0]!r}")
            for tex, flags, layer, c, uv in faces.get(key, ()):
                say("f %d %d %d %d " % (tex, flags, layer, len(c)) + " ".join("%.3f %.3f %.3f %.1f %.1f" % (*q, *t) for q, t in zip(c, uv)))
            for place, colour, size, flags, reach, power, glow in self.lights.get(key, ()):
                if glow:
                    say("lamp %.2f %.2f %.2f  %d %d %d  %.2f %d  %.1f %.2f" % (*place, *colour, size, flags, reach, power))
                else:
                    say("light %.2f %.2f %.2f  %d %d %d  %.1f %.2f" % (*place, *colour, reach, power))
        for road, s, half, x, wide, low, high, kind, thing in self.blocks:
            e, along = road.edge_of(s)
            say("block %d %d %.2f %.2f %.2f %.2f %.2f %.2f %s" % (e, kind, along, half, x, wide, low, high, thing or "-"))
        for kind, road, s, x, h, name, target, place, yaw, p in self.things:
            if road:
                e, along = road.edge_of(s)
                at = road.place(s, x, h)
                ahead = road.line.at(s)[1]
                yaw = yaw + np.degrees(np.arctan2(ahead[1], ahead[0]))
            else:
                e, along, at = -1, 0, place
            say("thing %d %s %s  %d %.2f %.2f %.2f  %.2f %.2f %.2f %.1f  %s" % (
                KINDS[kind], name or "-", target or "-", e, along, x, h, *at, yaw % 360, " ".join(str(int(v)) for v in p)))
        out.extend(records(self))
        if path is None:
            return "\n".join(out)+"\n"
        os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
        with open(path, "w") as f:
            f.write("\n".join(out) + "\n")
        print(f"{self.name}: {total / 1000:.1f} km of road in {n} edges, {sum(map(len, self.faces.values()))} faces, "
              f"{sum(map(len, self.lights.values()))} lamps, {len(self.things)} things")

    def junctions(self):
        """All links, special ones before the straight way on, so that they are found first."""
        special, plain = [], []
        for r in self.roads:
            e = r.edges()
            for k in range(len(e) - 1):
                l, rr = r.halves(np.array([e[k][1]]), e[k])
                plain.append((r.number + k, 1, r.number + k + 1, 0, -l[0], rr[0], 0.0))
                l, rr = r.halves(np.array([e[k][1]]), e[k + 1])
                plain.append((r.number + k + 1, 0, r.number + k, 1, -l[0], rr[0], 0.0))
            for joint, end, road in r.joints:
                port = joint.port
                before = joint.out != port.turned
                ks = [k for k, (a, b) in enumerate(e) if abs((b if before else a) - port.s) < 1e-6]
                if not ks:
                    raise ValueError(f"{road.name}: {r.name} does not go on where it is joined")
                mine, my_end = r.number + ks[0], 1 if before else 0
                its = road.number + (0 if end == 0 else len(road.edges()) - 1)
                x = -joint.x if port.turned else joint.x        # in the other road's own sense of right
                # Along the other road's right, the new road covers x - half .. x + half.
                special.append((mine, my_end, its, end, x - road.half, x + road.half, -x))
                # Back: from the new road's end, everything, x metres farther right (mirrored if turned).
                turned = end == my_end
                special.append((its, end, mine, my_end, -road.half, road.half, -x if turned else x))
        return special + plain
