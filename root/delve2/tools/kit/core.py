"""Builder coordinates, convex shapes and records for the region compiler.

Commands keep their authoring order. A local frame affects the texture basis
as well as positions. A detail outside a piece creates its own fixed piece.
"""

from contextlib import contextmanager
import itertools
import json
import math
from pathlib import Path

import numpy as np

from .kinds import KINDS

SKY, GLOW, WATER, FLOW, BOTH, CLEAR, ADD = 1, 2, 4, 8, 16, 32, 64
X, Y, Z = np.eye(3)
PICTURES = json.loads((Path(__file__).parent.parent / "pictures/table.json").read_text())
# Columns follow the same material roles for every style.
STYLES = {
    key: dict(zip(("wall", "floor", "ceiling", "trim", "beam", "shaft", "metal"), row.split()))
    for key, row in {
        "town": "wall_town cobble sky_rain plaster_old timber wall_town iron_plate",
        "mine": "rock_brown gravel rock_brown_2 brick_old timber timber iron_rust",
        "halls": "lime_big floor_flags ceiling_star lime_trim wood_dark column_shaft gold_leaf",
        "sea": "wave_stone sand_marble wave_stone shell hull_planks lighthouse_white iron_plate",
        "wood": "bark_sleeve ground_silver ceiling_painted moss_violet root bark_sleeve slate_leaf",
        "house": "paper_rose boards ceiling_plaster wainscot boards_painted plaster_old gold_leaf",
        "small": "rock_rough rock_brown rock_rough rock_chalk timber rock_rough iron_rust",
    }.items()
}


def unit(v):
    """Normalize a nonzero direction, diagnosing a collapsed basis early."""
    d = np.linalg.norm(v)
    if d < 1e-9:
        raise ValueError(f"zero direction {v}")
    return np.asarray(v) / d


def ring(at, radius, sides=8, phase=0):
    """Regular horizontal polygon, counter-clockwise in plan."""
    t = np.arange(sides) * math.tau / sides + math.radians(phase)
    return np.column_stack((np.cos(t), np.sin(t))) * radius + np.asarray(at)[:2]


def supports(points):
    """Find supporting triples in batches, collapsing coplanar triangles."""
    p = np.unique(np.asarray(points, float), axis=0)
    if p.ndim != 2 or p.shape[1] != 3 or len(p) < 4 or len(p) > 96:
        raise ValueError("a hull needs 4..96 distinct 3D points")
    triples = itertools.combinations(range(len(p)), 3)
    planes = {}
    while batch := list(itertools.islice(triples, 2048)):
        a, b, c = p[batch].transpose(1, 0, 2)
        n = np.cross(b - a, c - a)
        n /= np.maximum(np.linalg.norm(n, axis=1)[:, None], 1e-20)
        d = np.sum(n * a, axis=1)
        test = n @ p.T - d[:, None]
        lo, hi = test.min(axis=1), test.max(axis=1)
        keep = (hi < 1e-8) & (lo < -1e-8)
        flip = (lo > -1e-8) & (hi > 1e-8)
        for i in np.flatnonzero(keep | flip):
            s = 1 if keep[i] else -1
            planes[tuple(np.round(n[i] * s, 8))] = (n[i] * s, d[i] * s)
    if len(planes) < 4:
        raise ValueError(f"hull has no volume near {p.mean(axis=0)}")
    return list(planes.values())


def numbers(*values):
    """Flatten records using enough digits to preserve coincident planes."""
    return " ".join(
        f"{v:.13g}" if isinstance(v, (float, np.floating)) else str(v)
        for arg in values
        for v in (np.asarray(arg).flat if isinstance(arg, (tuple, list, np.ndarray)) else [arg])
    )


def token(name):
    """A dash is the file's unnamed object. Names have no quoting syntax."""
    if name is None:
        return "-"
    if not name or "#" in name or any(c.isspace() for c in name):
        raise ValueError(f"invalid region name or label {name!r}")
    return name


class Scene:
    """Ordered region commands plus the plan annotations used by the checker."""

    def __init__(self, name, style="halls", ambient=(0.12, 0.13, 0.2), seed=1):
        """A fresh region starts filled with rock and has no implicit lights."""
        self.name, self.style = token(name), STYLES[style].copy()
        self.origin, self.frame = np.zeros(3), np.eye(3)
        self.lines, self.tex, self.labels, self.markers = [], {}, [], []
        self.lights, self.starts, self.storeys, self.sections = [], [], {}, {}
        self.openings = []
        self.pending, self.inside = None, False
        self.rng = np.random.default_rng(seed)
        self.emit("ambient", ambient)

    def emit(self, *fields):
        """Append a low-level directive in construction order."""
        self.lines.append(numbers(*fields))

    def text(self):
        """Emit declarations first so texture indices remain local and dense."""
        head = ["region " + self.name]
        for name in self.tex:
            head.append(numbers("tex", name, np.asarray(PICTURES[name]["mean"]) / 255))
        return "\n".join(head + self.lines) + "\n"

    def picture(self, material):
        """Resolve a role or explicit picture name to a region-local number."""
        if material is None:
            return -1
        name = self.style.get(material, material)
        if name not in PICTURES:
            raise ValueError(
                f"unknown picture {name!r} for {material!r}, see tools/pictures/table.json"
            )
        return self.tex.setdefault(name, len(self.tex))

    def world(self, p):
        """Transform a local position to region metres."""
        return self.origin + self.frame @ p

    @contextmanager
    def at(self, origin, yaw=0):
        """Move a local detail or an entire hall, turning it about the vertical."""
        a = math.radians(yaw)
        c, s = math.cos(a), math.sin(a)
        prev = self.origin, self.frame
        self.origin = self.world(origin)
        self.frame = self.frame @ [[c, -s, 0], [s, c, 0], [0, 0, 1]]
        try:
            yield self
        finally:
            self.origin, self.frame = prev

    @contextmanager
    def palette(self, style=None, **roles):
        """Temporarily replace the palette or just a few architectural roles."""
        old = self.style
        self.style = {**(STYLES[style] if style else old), **roles}
        try:
            yield self
        finally:
            self.style = old

    @contextmanager
    def zone(self, name, at=None):
        """Label a connected space at a point or at the next hollow's centre."""
        previous, self.pending = self.pending, token(name)
        if at is not None:
            self.label(at)
        try:
            yield self
            if self.pending:
                raise ValueError(f"zone {name} needs a hollow or an explicit point")
        finally:
            self.pending = previous

    def label(self, p):
        """Anchor the pending label for both compiled zones and maps."""
        self.labels.append((self.pending, self.world(p)))
        self.emit("zone", self.pending, self.world(p))
        self.pending = None

    @contextmanager
    def piece(
        self, name=None, origin=(0, 0, 0), moves=False, hidden=False, rise_from=None, near_first=None
    ):
        """Group shapes under a pivot without translating them.

        rise_from preserves buried faces. near_first gives a local viewing
        position for ordering the painted faces independently of collision.
        """
        if self.inside:
            raise ValueError("pieces cannot nest")
        options = []
        if rise_from is not None:
            options.extend(("rise_from", self.origin[2] + rise_from))
        if near_first is not None:
            options.extend(("near_first", self.world(near_first)))
        self.emit(
            "piece",
            token(name),
            self.world(origin),
            "moves" if moves else "",
            "hidden" if hidden else "",
            *options,
        )
        self.inside = True
        try:
            yield self
        finally:
            self.inside = False
            self.emit("end")

    def mapping(self, normal, density=64, offset=(0, 0), along=None):
        """Map walls upright. A preferred run goes along u when projected."""
        n = unit(normal)
        if along is not None:
            u = np.asarray(along) - n * np.dot(n, along)
        else:
            u = np.zeros(3)
        if np.linalg.norm(u) < 1e-7:
            u = np.cross(Z if abs(n[2]) < 0.9 else Y, n)
        u = unit(u)
        v = np.cross(u, n)
        du, dv = np.broadcast_to(density, (2,))
        u, v = self.frame @ u * du, self.frame @ v * dv
        if np.abs([u, v]).max() >= 128:
            raise ValueError("texture axis must fit a signed 2.14 vector, use density below 128")
        return numbers(u, offset[0] - u @ self.origin, v, offset[1] - v @ self.origin)

    def solid(
        self,
        planes,
        center,
        mat=None,
        *,
        op=None,
        flags=0,
        lux=0.5,
        collision="",
        detail=False,
        **mapping,
    ):
        """Apply outward half-spaces. Details inside a piece share its pivot."""
        if detail and not self.inside:
            with self.piece(origin=center):
                return self.solid(
                    planes,
                    center,
                    mat,
                    op="add",
                    flags=flags,
                    lux=lux,
                    collision=collision,
                    **mapping,
                )
        op = op or ("add" if self.inside else "sub")
        if self.inside and op != "add":
            raise ValueError("a piece holds positive bodies only")
        if op == "sub" and self.pending:
            self.label(center)
        self.emit("solid", op, collision)
        for n, d in planes:
            normal = self.frame @ n
            face = -n if op == "sub" else n
            role = "floor" if face[2] > 0.65 else "ceiling" if face[2] < -0.65 else "wall"
            material = mat.get(role, role) if isinstance(mat, dict) else mat or role
            self.emit(
                "f",
                normal,
                d + normal @ self.origin,
                self.picture(material),
                self.mapping(face, **mapping),
                flags,
                lux,
            )
        self.emit("end")

    def box(self, lo, hi, mat=None, **kw):
        """Axis-aligned hollow by default, or a positive body inside a piece."""
        a, b = np.asarray(lo, float), np.asarray(hi, float)
        if np.any(a >= b):
            raise ValueError(f"empty box {lo} .. {hi}")
        planes = [(n * s, n @ p * s) for n in (X, Y, Z) for s, p in ((-1, a), (1, b))]
        self.solid(planes, (a + b) / 2, mat, **kw)

    def prism(self, polygon, z0, z1, mat=None, **kw):
        """Extrude a convex plan in either winding, rejecting concave corners."""
        p = np.asarray(polygon, float)
        if z0 >= z1 or len(p) < 3:
            raise ValueError("a prism needs a convex plan and z0 < z1")
        m = p.mean(axis=0)
        planes = [(Z, z1), (-Z, -z0)]
        for a, b in zip(p, np.roll(p, -1, axis=0)):
            n = unit([b[1] - a[1], a[0] - b[0]])
            if n @ (m - a) > 0:
                n = -n
            if np.max((p - a) @ n) > 1e-8:
                raise ValueError(f"nonconvex prism near {a}")
            planes.append((np.r_[n, 0], n @ a))
        self.solid(planes, (*m, (z0 + z1) / 2), mat, **kw)

    def hull(self, points, mat=None, **kw):
        """Convex envelope of an irregular point cloud."""
        p = np.asarray(list(points), float)
        self.solid(supports(p), p.mean(axis=0), mat, **kw)

    def poly(self, points, mat, flags=0, lux=0.5, **mapping):
        """A clockwise painted face, with no collision."""
        p = np.asarray(points, float)
        if not self.inside:
            with self.piece(origin=p.mean(axis=0)):
                return self.poly(p, mat, flags, lux, **mapping)
        n = unit(np.cross(p[2] - p[0], p[1] - p[0]))
        self.emit(
            "poly",
            self.picture(mat),
            flags,
            lux,
            self.mapping(n, **mapping),
            len(p),
            [self.world(a) for a in p],
        )

    def portal(self, points, name=None, door=-1):
        """Mark a convex, flat opening. Either winding is accepted."""
        self.emit("portal", token(name), door, len(points), [self.world(a) for a in points])

    def lamp(self, at, colour, radius=8, style=0, name=None, size=0.16, spot=None):
        """Point or cone light. Spot contains direction and inner/outer degrees."""
        p = self.world(at)
        self.lights.append((name, p, radius))
        extra = () if spot is None else ("spot", self.frame @ unit(spot[0]), *spot[1:])
        self.emit("light", token(name), p, colour, radius, style, size, *extra)

    def glow(self, mat, colour):
        """Make this picture emit indirect illumination in a full bake."""
        self.emit("glow", self.picture(mat), colour)

    def sky(self, colour, sun=None):
        """Optional sun is a pair of direction toward the sun and radiance."""
        self.emit("sky", colour)
        if sun:
            self.emit("sun", self.frame @ unit(sun[0]), sun[1])

    def nav(self, at):
        """Seed the walkable net without creating a game object."""
        self.starts.append(self.world(at))
        self.emit("nav", self.world(at))

    def thing(self, kind, at, yaw=0, *params, name=None, target=None):
        """Place a named kind with six optional signed parameters."""
        if len(params) > 6 or any(int(x) != x or not -32768 <= x <= 32767 for x in params):
            raise ValueError(f"{kind} needs at most six signed half words")
        p = self.world(at)
        self.markers.append((kind, name, p))
        if kind == "start":
            # Return entries must not move the origin of the initial reachability test.
            if not params or params[0] == 0:
                self.starts.insert(0, p)
            else:
                self.starts.append(p)
        heading = math.degrees(math.atan2(self.frame[1, 0], self.frame[0, 0]))
        self.emit(
            "thing",
            KINDS[kind],
            p,
            heading + yaw,
            (*params, *([0] * (6 - len(params)))),
            token(name),
            token(target),
        )
