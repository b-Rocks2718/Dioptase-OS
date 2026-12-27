"""Irregular excavations, joinery and repeatable decorative details.

Random choices use a local generator. Natural shapes are small convex hulls,
and openwork such as chain or web uses a two-sided cutout picture.
"""

import math

import numpy as np

from .core import ADD, BOTH, CLEAR, GLOW, X, Y, Z, ring, unit


def scatter(lo, hi, count, minimum, seed=1):
    """Seeded rejection sampling. Fail explicitly when an area is too crowded."""
    rng = np.random.default_rng(seed)
    points = []
    for _ in range(200 * count):
        p = rng.uniform(lo, hi)
        if all(np.linalg.norm(q - p) >= minimum for q in points):
            points.append(p)
            if len(points) == count:
                return points
    if count:
        raise ValueError(f"only {len(points)} of {count} objects fit at separation {minimum}")
    return []


class Details:
    """Natural rock, props, light fixtures and mine construction."""

    def cave(
        self,
        path,
        radius=4,
        height=6,
        mat="wall",
        floor="floor",
        ledges=0,
        columns=0,
        sides=4,
        lux=1,
    ):
        """Overlapping jagged chambers along a path of points on the floor."""
        centers = [np.array(path[0], float)]
        for a, b in zip(path, path[1:]):
            steps = max(1, math.ceil(np.linalg.norm(np.subtract(a, b)) / radius))
            centers.extend(np.linspace(a, b, steps + 1)[1:])
        for p in centers:
            # Two irregular rings over the same flat base make a walkable core.
            angles = np.arange(sides) * math.tau / sides + self.rng.uniform(0, 0.5)
            xy = np.column_stack([np.cos(angles), np.sin(angles)]) * radius
            base = np.column_stack([xy * self.rng.uniform(0.82, 1.1, (sides, 1)), np.zeros(sides)])
            roof = np.column_stack(
                [
                    xy * self.rng.uniform(0.6, 1.25, (sides, 1)),
                    self.rng.uniform(0.55, 1, sides) * height,
                ]
            )
            self.hull(
                np.vstack([base, roof, [0, 0, height * 1.15]]) + p,
                {"wall": mat, "ceiling": mat, "floor": floor},
                lux=lux,
            )
        for i in range(ledges):
            p = centers[i % len(centers)]
            with self.at(p, self.rng.uniform(0, 360)):
                z = self.rng.uniform(0.45, height * 0.55)
                self.prism(ring((radius * 0.83, 0), radius * 0.36, 5), z - 0.5, z, mat, detail=True)
        for i in range(columns):
            p = centers[i % len(centers)]
            self.rock_column(
                p + X * radius * (0.52 if i % 2 else -0.52), height * 1.2, radius * 0.13, mat
            )

    def cavern(self, lo, hi, radius=4, **kw):
        """Fill an area with overlapping chambers at a common floor level."""
        x, y, z = lo
        for row in np.arange(y + radius, hi[1], radius * 1.2):
            self.cave([(x + radius, row, z), (hi[0] - radius, row, z)], radius, hi[2] - z, **kw)

    def rock_column(self, at, height, radius=0.65, mat="wall"):
        """Irregular rock with wider ends where it meets ceiling and floor."""
        with self.at(at), self.piece(origin=(0, 0, height / 2)):
            waist = [(*p, height * 0.48) for p in ring((0.1, 0), radius * 0.65, 5)]
            for z in (0, height):
                end = [(*p, z) for p in ring((0, 0), radius * 1.4, 6, self.rng.uniform(0, 60))]
                self.hull(waist + end, mat)

    def rubble(self, at, count=6, radius=0.45, mat="wall"):
        """Broken stones distributed along a short strip of floor."""
        with self.at(at), self.piece(origin=(0, 0, 0)):
            for _ in range(count):
                size = self.rng.uniform(0.055, 0.18)
                p = self.rng.uniform([-radius, -0.19, 0], [radius, 0.19, 0])
                base = [(*q, 0) for q in ring(p, size, 4, self.rng.uniform(0, 90))]
                self.hull(base + [p + [size * 0.3, 0, size]], mat)

    def rubble_along(self, a, b, count=4, mat="wall"):
        """Small piles against one side of a wall."""
        with self.run(a, b) as (length, rise):
            for t in self.rng.uniform(0.05, 0.95, count):
                with self.at((0.24, t * length, t * rise), 90):
                    self.rubble((0, 0, 0), mat=mat)

    def ruined(self, probability, at, build, *args, ground=0, mat="wall", **kw):
        """Build a complete assembly or replace it by fallen fragments below."""
        if self.rng.random() < probability:
            self.rubble((*at[:2], ground), 8, 0.65, mat)
        else:
            build(at, *args, **kw)

    def crystals(self, at, count=5, height=1, mat="crystal_green"):
        """A fan of pointed prisms rising out of a seam."""
        with self.at(at), self.piece(origin=(0, 0, height / 2)):
            for _ in range(count):
                size = self.rng.uniform(0.4, 1) * height
                p = self.rng.uniform([-0.3, -0.12, 0], [0.3, 0.12, 0])
                tip = p + [p[0] * size, p[1] * size, size]
                base = [(*v, 0) for v in ring(p, size * 0.115, 5)]
                self.hull(base + [q + (tip - p) * 0.72 for q in base] + [tip], mat, flags=GLOW)

    def roots(self, path, width=0.16, mat="root"):
        """Taper a crooked root toward its tip."""
        with self.piece(origin=path[0]):
            for i, (a, b) in enumerate(zip(path, path[1:])):
                self.beam(a, b, width * (1 - i / len(path)), mat=mat)

    def chain(self, at, length):
        """Crossed strips keep a hanging chain visible edge-on."""
        with self.at(at), self.piece(origin=(0, 0, -length / 2)):
            for d in (X, Y):
                left, right = -d * 0.075, d * 0.075
                self.poly(
                    [left, right, right - Z * length, left - Z * length], "chain", BOTH | CLEAR
                )

    def hanging_lamp(self, at, length=1, colour=(1.5, 0.8, 0.28), radius=8, **kw):
        """Hang a caged light with its luminous point just below the cage."""
        self.chain(at, length)
        with self.at(np.asarray(at) - Z * length), self.piece(origin=(0, 0, -0.2)):
            self.prism(ring((0, 0), 0.23, 6), -0.09, 0, "metal")
            self.prism(ring((0, 0), 0.14, 6), -0.38, -0.09, "glass", flags=GLOW, collision="glass")
            self.prism(ring((0, 0), 0.19, 6), -0.42, -0.38, "metal")
        self.lamp(np.asarray(at) - Z * (length + 0.52), colour, radius, **kw)

    def light_shaft(self, top, foot, width=1.3):
        """A translucent strip of dust in the shape of a beam of light."""
        axis = np.subtract(foot, top)
        side = unit(np.cross(axis, Y if abs(unit(axis)[1]) < 0.9 else X)) * width / 2
        self.poly(
            [top - side * 0.35, top + side * 0.35, foot + side, foot - side],
            "light_ray",
            ADD | BOTH | GLOW,
        )

    def web(self, at, size=1):
        """A two-sided cutout across the upper inside corner of two walls."""
        with self.at(at):
            self.poly(
                [(0, size, 0), (size, 0, 0), (size, 0, -size), (0, size, -size)],
                "web",
                CLEAR | BOTH,
            )

    def timber_set(self, at, width, height, mat="beam"):
        """Leaning pit props, cap and two knee braces."""
        with self.at(at), self.piece(origin=(0, 0, height / 2)):
            w = width / 2
            self.beam((-0.8 * w, 0, height - 0.14), (0.8 * w, 0, height - 0.14), 0.26, mat=mat)
            for s in (-1, 1):
                self.beam(((w - 0.18) * s, 0, 0), (0.72 * w * s, 0, height - 0.22), 0.21, mat=mat)
                self.beam(
                    (0.77 * w * s, 0, height - 0.96),
                    (0.38 * w * s, 0, height - 0.22),
                    0.15,
                    mat=mat,
                )

    def rails(self, path, gauge=1, spacing=0.72):
        """Twin iron rails on sleepers following a graded path."""
        for a, b in zip(path, path[1:]):
            with self.run(a, b) as (length, rise), self.piece(origin=(0, length / 2, rise / 2)):
                for y in np.arange(0.1, length, spacing):
                    z = y * rise / length + 0.045
                    self.beam((-0.8 * gauge, y, z), (0.8 * gauge, y, z), 0.17, 0.09)
                for x in (-gauge / 2, gauge / 2):
                    self.beam((x, 0, 0.135), (x, length, 0.135 + rise), 0.085, 0.11, "metal")

    def planks(self, a, b, width, pitch=0.32, ruined=0):
        """Lay individual boards across a span with occasional missing lengths."""
        with self.run(a, b) as (length, rise):
            for y in np.arange(pitch / 2, length, pitch):
                z = y * rise / length
                if ruined and self.rng.random() < ruined:
                    self.rubble((0, y, z - 0.4), 3, 0.18, "planks")
                else:
                    self.beam(
                        (-width / 2, y, z - 0.055),
                        (width / 2, y, z - 0.055),
                        pitch - 0.012,
                        0.11,
                        "planks",
                    )

    def throne(self, at, mat="beam"):
        """A carved high-backed seat with a separate crest and arm rests."""
        with self.at(at), self.piece(origin=(0, 0, 0.7)):
            self.block((-0.62, -0.5, 0), (0.62, 0.5, 0.53), mat)
            self.block((-0.62, 0.32, 0.53), (0.62, 0.5, 2.15), mat)
            self.block((-0.69, 0.28, 2.15), (0.69, 0.54, 2.27), "metal")
            for x in (-0.61, 0.44):
                self.block((x, -0.43, 0.53), (x + 0.17, 0.32, 0.94), mat)

    def pulpit(self, at, mat="beam"):
        """An octagonal speaking platform with an opening at its back."""
        with self.at(at), self.piece(origin=(0, 0, 1)):
            self.prism(ring((0, 0), 0.42), 0, 1, mat)
            p = ring((0, 0), 1, 8, 22.5)
            self.prism(p, 1, 1.18, mat)
            for a, b in zip(p, np.roll(p, -1, axis=0)):
                if min(a[1], b[1]) < 0.8:
                    self.beam((*a, 1.62), (*b, 1.62), 0.12, 0.88, mat)

    def stalls(self, at, count, mat="beam"):
        """A continuous choir bench divided into individual bays."""
        with self.at(at), self.piece(origin=(count * 0.5, 0, 0.6)):
            self.block((0, -0.3, 0.38), (count, 0.35, 0.49), mat)
            self.block((0, 0.35, 0), (count, 0.48, 1.44), mat)
            for x in range(count + 1):
                self.block((x - 0.05, -0.35, 0), (x + 0.05, 0.35, 0.81), mat)

    def shelves(self, at, width, height, mat="beam", contents="book_spines"):
        """Tall cases with recessed rows of bindings behind a projecting lip."""
        with self.at(at), self.piece(origin=(0, 0, height / 2)):
            for x in (-width / 2, width / 2 - 0.1):
                self.block((x, 0, 0), (x + 0.1, 0.43, height), mat)
            for z in np.linspace(0, height - 0.08, max(2, round(height / 0.52) + 1)):
                self.block((0.1 - width / 2, 0, z), (width / 2 - 0.1, 0.43, z + 0.08), mat)
            self.block(
                (0.1 - width / 2, 0.075, 0.08), (width / 2 - 0.1, 0.4, height - 0.08), contents
            )
