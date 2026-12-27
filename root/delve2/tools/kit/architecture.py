"""Masonry and timber assemblies. Local x spans an opening, local +y passes
through it. Path builders rotate this convention onto each run. Separate
positive pieces keep mouldings, balusters and ribs out of the world BSP.
"""

from contextlib import contextmanager
import math

import numpy as np

from .core import X, Y, Z, BOTH, CLEAR, SKY, ring, unit


def profile(width, height, shape, count=10):
    """Convex opening from left sill across the crown to the right sill."""
    r = width / 2
    if shape == "flat":
        crown = [(-r, height), (r, height)]
    elif shape == "mine":
        crown = [(-r, height * 0.66), (-r * 0.78, height), (r * 0.78, height), (r, height * 0.66)]
    elif shape in ("round", "barrel", "pointed"):
        rise = min(r * (1.45 if shape == "pointed" else 1), height * 0.88)
        if shape == "pointed":
            # The two arcs meet at an angle at the key stone.
            radius = (rise**2 + r * r) / (2 * r)
            t = np.linspace(0, math.asin(rise / radius), max(2, count // 2) + 1)
            left = [
                (radius * (1 - math.cos(a)) - r, height - rise + radius * math.sin(a)) for a in t
            ]
            crown = left + [(-x, z) for x, z in reversed(left[:-1])]
        else:
            crown = [
                (-r * math.cos(t), height - rise + rise * math.sin(t))
                for t in np.linspace(0, math.pi, count + 1)
            ]
    else:
        raise ValueError(f"unknown tunnel section {shape!r}")
    return [(-r, 0), *crown, (r, 0)]


class Architecture:
    """Reusable construction methods built entirely from the public primitives."""

    @contextmanager
    def run(self, a, b):
        """Place the origin at a, with local +y toward b in plan."""
        dx, dy, dz = np.subtract(b, a)
        length = math.hypot(dx, dy)
        if length < 1e-6:
            raise ValueError(f"vertical or empty run from {a} to {b}")
        with self.at(a, math.degrees(math.atan2(-dx, dy))):
            yield length, dz

    def block(self, lo, hi, mat="trim", **kw):
        """A positive rectangular detail, reusing any enclosing piece."""
        self.box(lo, hi, mat, detail=True, **kw)

    def beam(self, a, b, width=0.16, depth=None, mat="beam", fit=False, **kw):
        """A square-ended strut of any inclination, grain along its length."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        m, d = (a + b) / 2, unit(b - a)
        length = np.linalg.norm(b - a)
        w = unit(np.cross(d, Z if abs(d[2]) < 0.99 else Y))
        axes = [(d, length), (w, width), (np.cross(w, d), depth or width)]
        planes = [(v * s, s * (v @ m) + size / 2) for v, size in axes for s in (-1, 1)]
        if fit:
            density = 128 * max(1, round(length / 2)) / length
            if density >= 128:
                raise ValueError("a fitted 128 texel beam must be longer than one metre")
            kw.update(density=(density, 64), offset=(-density * (d @ a), 0))
        self.solid(planes, m, mat, detail=True, along=d, **kw)

    def room(self, lo, hi, mat=None, skirting=0.18, cornice=0.25):
        """Hollow with proud mouldings around all four sides."""
        self.box(lo, hi, mat)
        x, y, z = lo
        u, v, w = hi
        for h, base, depth in ((skirting, z, 0.07), (cornice, w - cornice, 0.13)):
            if h:
                for a in (x, u - depth):
                    self.block((a, y, base), (a + depth, v, base + h))
                for b in (y, v - depth):
                    self.block((x + depth, b, base), (u - depth, b + depth, base + h))

    def section(self, outline, y0, y1, mat=None, rise=0, **kw):
        """Extrude a convex x,z profile with optional rise along its length."""
        p = np.array([(x, y0, z) for x, z in outline])
        d = np.array([0, y1 - y0, rise])
        if d[1] <= 0:
            raise ValueError("section needs y0 < y1")
        m = p.mean(axis=0) + d / 2
        planes = [(-Y, -y0), (Y, y1)]
        for a, b in zip(p, np.roll(p, -1, axis=0)):
            n = unit(np.cross(b - a, d))
            if n @ (m - a) > 0:
                n = -n
            if np.max((p - a) @ n) > 1e-7:
                raise ValueError(f"nonconvex cross-section near {a}")
            planes.append((n, n @ a))
        self.solid(planes, m, mat, **kw)

    def tunnel(self, path, width=3, height=3.5, shape="flat", mat=None, sets=0):
        """Connected flat, vaulted, pointed or shored runs, including slopes."""
        for i, (a, b) in enumerate(zip(path, path[1:])):
            with self.run(a, b) as (length, rise):
                lo = -0.18 if i else 0
                hi = length + 0.18 if i < len(path) - 2 else length
                outline = [(x, z + rise * lo / length) for x, z in profile(width, height, shape)]
                self.section(outline, lo, hi, mat, rise=rise * (hi - lo) / length)
                if sets or shape == "mine":
                    for y in np.arange(0.45, length, sets or 2.6):
                        self.timber_set((0, y, rise * y / length), width, height)

    corridor = tunnel

    def shaft(self, at, radius, bottom, top, sides=10, mat=None):
        """A vertical hollow shared by any number of storeys."""
        self.prism(ring(at, radius, sides), bottom, top, mat)

    def arch(
        self,
        at,
        width,
        height,
        shape="round",
        thickness=0.24,
        depth=0.32,
        stones=9,
        mat="trim",
        key=None,
        legs=True,
    ):
        """Individual tapered stones with a slightly deeper central key."""
        with self.at(at):
            inner = profile(width, height, shape, stones)[1:-1]
            if shape == "flat":
                inner = [(x, height) for x in np.linspace(-width / 2, width / 2, stones + 1)]
                outer = [(x, height + thickness) for x, z in inner]
            else:
                spring = inner[0][1]
                outer = [
                    (
                        x * (1 + 2 * thickness / width),
                        z + (z - spring) * thickness / (height - spring),
                    )
                    for x, z in inner
                ]
            if legs:
                for x in (-width / 2 - thickness, width / 2):
                    self.block((x, -depth / 2, 0), (x + thickness, depth / 2, inner[0][1]), mat)
            for i in range(len(inner) - 1):
                main = key and i == (len(inner) - 1) // 2
                d = depth * (0.63 if main else 0.5)
                outline = [inner[i], inner[i + 1], outer[i + 1], outer[i]]
                self.section(outline, -d, d, key if main else mat, detail=True)

    def doorway(
        self,
        at,
        width=2.4,
        height=3.5,
        depth=1,
        name=None,
        door=-1,
        shape="flat",
        frame=True,
        portal=True,
        mat=None,
    ):
        """Carve through a wall, add a frame and close the throat with a portal. What is
        hung along that wall can ask self.openings where it has to stop."""
        with self.at(at):
            self.openings.append((self.world((0, 0, 0)), self.frame @ X, width, height, depth))
            outline = profile(width, height, shape)
            self.section(outline, -depth / 2, depth / 2, mat)
            if portal:
                self.portal([(x, 0, z) for x, z in outline], name, door)
            if frame:
                for y in (-depth / 2, depth / 2):
                    self.arch((0, y, 0), width, height, shape, stones=10, key="metal")

    def wall(self, at, length, height, openings=(), depth=0.5, mat="wall"):
        """Put back a solid wall, then cut (x, width, height, name) doorways."""
        with self.at(at):
            self.box((-length / 2, -depth / 2, 0), (length / 2, depth / 2, height), mat, op="add")
            for x, w, h, name in openings:
                self.doorway((x, 0, 0), w, h, depth, name)

    def niche(self, at, width, height, depth=0.45, shape="round", mat="wall"):
        """A blind recess extending into the wall toward local north."""
        with self.at(at):
            self.section(profile(width, height, shape), -0.04, depth, mat)
            self.arch((0, 0, 0), width, height, shape, thickness=0.14, stones=10)

    def arcade(self, at, count, spacing, width, height, **kw):
        """Repeat a row of blind arches starting at the first sill centre."""
        for i in range(count):
            self.niche(np.asarray(at) + X * spacing * i, width, height, **kw)

    def window(self, at, width, height, depth=0.4, mat="glass", sky=False):
        """Recess a glazed or sky-lit opening behind a stone mullion."""
        self.niche(at, width, height, depth, mat={"wall": mat, "floor": "trim", "ceiling": "trim"})
        with self.at(at):
            shape = profile(width, height, "round")
            self.poly([(x, depth - 0.01, z) for x, z in shape], mat, SKY if sky else BOTH)
            self.block((-0.04, 0.02, 0), (0.04, 0.12, height))

    def vault(self, at, width, length, height, cross=False, ribs=0, mat=None, lux=0.5):
        """A barrel or two intersecting barrels, with transverse or diagonal ribs."""
        with self.at(at):
            self.section(profile(width, height, "round"), 0, length, mat, lux=lux)
            if cross:
                with self.at((length / 2, length / 2, 0), 90):
                    self.section(
                        profile(length, height, "round"),
                        (length - width) / 2,
                        (length + width) / 2,
                        mat,
                        lux=lux,
                    )
            if ribs:
                for y in ([length / 2] if ribs == 1 else np.linspace(0.15, length - 0.15, ribs)):
                    self.arch(
                        (0, y, 0),
                        width - 0.34,
                        height - 0.18,
                        thickness=0.17,
                        legs=False,
                        stones=10,
                    )
            if cross:
                for sign in (-1, 1):
                    arc = [
                        (x * sign, length * (x / width + 0.5), z - 0.12)
                        for x, z in profile(width, height, "round")[1:-1]
                    ]
                    for a, b in zip(arc, arc[1:]):
                        self.beam(a, b, 0.16, mat="trim")

    def dome(self, at, radius, sides=12, bands=4, mat="ceiling"):
        """A faceted hemisphere described by tangent planes and a flat spring."""
        with self.at(at):
            planes = [(-Z, 0), (Z, radius)]
            for x, y in ring((0, 0), 1, sides):
                for t in np.arange(bands) * math.pi / (2 * bands):
                    planes.append(
                        (np.array([x * math.cos(t), y * math.cos(t), math.sin(t)]), radius)
                    )
            self.solid(planes, (0, 0, radius / 2), mat)

    def column(self, at, height, radius=0.34, sides=8, mat="shaft", trim="trim"):
        """Ringed stone shaft on a foot with a flared, square-topped capital."""
        with self.at(at), self.piece(origin=(0, 0, height / 2)):
            h = min(radius * 0.8, height * 0.18)
            for z, w in ((0, radius * 1.34), (height - h * 0.55, radius * 1.48)):
                self.block((-w, -w, z), (w, w, z + h * 0.55), trim)
            for lo, hi, scale, tex in (
                (h * 0.55, h, 1.15, trim),
                (h, height - h, 1, mat),
                (height - h, height - h * 0.55, 1.24, trim),
            ):
                self.prism(ring((0, 0), radius * scale, sides), lo, hi, tex)

    def row(self, a, b, count, height, **kw):
        """Distribute columns including both endpoints of the run."""
        for p in np.linspace(a, b, count):
            self.column(p, height, **kw)

    def pier(self, at, height, radius=0.48):
        """Cluster four slender shafts around a central ashlar core."""
        p = np.asarray(at)
        self.block(p - [radius, radius, 0], p + [radius, radius, height], "wall")
        for axis in (X, -X, Y, -Y):
            self.column(p + axis * radius, height, radius * 0.45, 6)

    def stairs(self, a, b, width=2.5, steps=None, mat="floor", ruined=0):
        """Walkable individual treads. Broken treads leave chips on the tread below."""
        with self.run(a, b) as (length, dz):
            count = steps or max(1, math.ceil(abs(dz) / 0.23))
            d = length / count
            for i in range(count):
                z = (i + (dz > 0)) * dz / count
                if ruined and self.rng.random() < ruined:
                    self.rubble((0, (i + 0.5) * d, z - abs(dz / count)), 3, 0.22, mat)
                    continue
                self.block(
                    (-width / 2, i * d, z - max(0.15, abs(dz / count))),
                    (width / 2, (i + 1) * d, z),
                    mat,
                    along=Y,
                )

    def winding(self, at, inner, width, rise, turns=1, steps=None, mat="floor"):
        """Annular treads around a well, turning counter-clockwise as they rise."""
        n = steps or max(math.ceil(abs(rise) / 0.22), math.ceil(abs(turns) * 16))
        with self.at(at):
            for i in range(n):
                a, b = np.array([i, i + 1]) * turns * math.tau / n
                z = (i + 1) * rise / n
                self.prism(
                    [
                        (r * math.cos(t), r * math.sin(t))
                        for r, t in ((inner, a), (inner + width, a), (inner + width, b), (inner, b))
                    ],
                    z - max(0.18, abs(rise / n)),
                    z,
                    mat,
                    detail=True,
                )

    def stairwell(self, at, inner, width, rise, turns=1):
        """Cut a round stairwell with enough headroom over the last tread."""
        z = at[2]
        self.shaft(at, inner + width + 0.25, z + min(0, rise) - 0.3, z + max(0, rise) + 2.4, 16)
        self.winding(at, inner, width, rise, turns)

    def ramp(self, a, b, width=3, mat="floor", thickness=0.3):
        """A tilted slab with the top joining the two endpoints."""
        with self.run(a, b) as (length, dz):
            w = width / 2
            self.section(
                [(-w, -thickness), (-w, 0), (w, 0), (w, -thickness)],
                0,
                length,
                mat,
                rise=dz,
                detail=True,
                along=(0, length, dz),
            )

    def railing(self, a, b, spacing=1.25, height=1, mat="beam"):
        """Balusters under a continuous handrail along a level or sloped edge."""
        n = math.ceil(np.linalg.norm(np.subtract(a, b)) / spacing)
        for p in np.linspace(a, b, n + 1):
            self.beam(p, p + Z * height, 0.1, mat=mat)
        self.beam(a + Z * height, b + Z * height, 0.14, mat=mat)

    def bridge(self, a, b, width=3, mat="floor", rails=True):
        """Deck suspended on two long stringers."""
        self.ramp(a, b, width, mat)
        with self.run(a, b) as (length, dz):
            for x in (-width / 2 + 0.1, width / 2 - 0.1):
                self.beam((x, 0, -0.4), (x, length, dz - 0.4), 0.24)
                if rails:
                    self.railing(np.array([x, 0, 0]), np.array([x, length, dz]))

    def balcony(self, lo, hi, mat="floor"):
        """Gallery slab with a central viewing rail on the south side."""
        self.block(lo, hi, mat)
        x, y, _ = lo
        u, _, z = hi
        self.railing((x, y, z), (u, y, z))

    def gallery(self, lo, hi, ground, count=4):
        """Balcony carried by an open colonnade."""
        self.balcony(lo, hi)
        self.row(
            (lo[0] + 0.5, lo[1] + 0.5, ground),
            (hi[0] - 0.5, lo[1] + 0.5, ground),
            count,
            lo[2] - ground,
            radius=0.24,
            sides=6,
        )

    def buttress(self, at, height, depth=1.5, width=0.7):
        """Taper a pier back toward the wall above its broad foot."""
        with self.at(at, 90):
            self.section(
                [(0, 0), (0, height), (-0.4, height), (-depth, height * 0.25), (-depth, 0)],
                -width / 2,
                width / 2,
                "wall",
                detail=True,
            )

    def truss(self, at, width, rise, mat="beam"):
        """King-post roof truss with diagonal braces."""
        with self.at(at):
            self.beam((-width / 2, 0, 0), (width / 2, 0, 0), 0.24, mat=mat)
            self.beam((0, 0, 0), (0, 0, rise), 0.18, mat=mat)
            for s in (-1, 1):
                self.beam((s * width / 2, 0, 0), (0, 0, rise), 0.22, mat=mat)
                self.beam((0, 0, 0), (s * width * 0.25, 0, rise * 0.5), 0.14, mat=mat)

    def patterned_floor(self, lo, hi, mats=("floor_chequer", "floor_mosaic"), size=2):
        """Alternate flush, collision-free inlays one unit above the floor."""
        x0, y0, z = lo
        with self.piece(origin=lo):
            for i, x in enumerate(np.arange(x0, hi[0], size)):
                for j, y in enumerate(np.arange(y0, hi[1], size)):
                    u, v = min(x + size, hi[0]), min(y + size, hi[1])
                    self.poly(
                        [(a, b, z + 1 / 256) for a, b in ((x, y), (x, v), (u, v), (u, y))],
                        mats[(i + j) % len(mats)],
                    )

    def pool(self, lo, hi, steps=3, mat="water"):
        """Carve a rectangular pool with submerged steps around all four sides."""
        self.box(lo, hi, {"floor": mat, "wall": "wall", "ceiling": "floor"}, op="water")
        x, y, z = lo
        u, v, w = hi
        for i in range(steps):
            d = i * 0.38
            h = w - 0.22 * (i + 1)
            if h <= z or min(u - x, v - y) <= 2 * (d + 0.38):
                break
            for a in (x + d, u - d - 0.38):
                self.block((a, y + d, z), (a + 0.38, v - d, h))
            for b in (y + d, v - d - 0.38):
                self.block((x + d + 0.38, b, z), (u - d - 0.38, b + 0.38, h))
