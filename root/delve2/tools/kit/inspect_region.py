"""Review the actual exported tree and player-size reachability graph.
Storey cuts and vertical sections are sampled from the packed planes, so
the drawings include accidental openings as well as intended ones.
"""

from collections import Counter
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

# region_format.h expresses lengths in units and normals in signed 2.14.
UNITS = 256
SOLID, WATER = 1, 2
SIDE_BACK = 0x8000


def warning(text):
    """Keep nonfatal construction diagnostics visible alongside compiler output."""
    print("builder warning -", text, file=sys.stderr)


def flood(edges, start):
    """Return all vertices reachable along directed links."""
    seen, stack = {start}, [start]
    while stack:
        for i in edges[stack.pop()]:
            if i not in seen:
                stack.append(i)
                seen.add(i)
    return seen


class Review:
    """Packed tree, fixed collision and a separately generated player graph."""

    def __init__(self, region, binary, report):
        """Decode the header and offsets shared with the game's region loader."""
        self.r = region
        data = binary.read_bytes()
        h = struct.unpack_from("<60i", data)
        if h[:3] != (0x32564C44, 1, len(data)):
            raise ValueError(f"unexpected region header in {binary}")
        self.bounds = np.array(h[42:48]).reshape(2, 3) / UNITS

        # Header counts start at word 3. Lumps run from 22 through 41.
        def lump(fmt, offset, count):
            """Decode word-aligned records at their declared offsets."""
            size = struct.calcsize("<" + fmt)
            return list(struct.iter_unpack("<" + fmt, data[offset : offset + size * count]))

        self.planes = np.asarray(lump("4hi", h[22], h[3]), dtype=float)
        self.nodes = lump("4h2i6h", h[27], h[8])
        self.zones = lump("6i6h2i", h[28], h[9])
        self.names = [
            data[h[40] + z[5] :].split(b"\0", 1)[0].decode() if z[5] >= 0 else f"zone {i}"
            for i, z in enumerate(self.zones)
        ]
        sides = np.frombuffer(data, dtype="<u2", count=h[14], offset=h[33])
        fixed = np.unique(np.frombuffer(data, dtype="<u2", count=h[15], offset=h[35]))
        solids = lump("i8h", h[32], h[13])
        self.bodies = []
        for i in fixed:
            first, n, flags, *limits = solids[i]
            ids = sides[first : first + n]
            planes = self.planes[ids & (SIDE_BACK - 1)].copy()
            planes[ids >= SIDE_BACK] *= -1
            self.bodies.append((np.reshape(limits, (2, 3)) / UNITS, planes))
        rows = [list(map(int, s.split())) for s in report.read_text().splitlines()]
        self.points = np.array([row[:3] for row in rows], float).reshape(-1, 3) / UNITS
        self.tags = [row[3] for row in rows]
        self.graph = [row[5:] for row in rows]
        self.reached, self.trapped = set(), set()

    def zone(self, p):
        """Return the containing zone or -1 in rock."""
        for i, zone in enumerate(self.zones):
            node = zone[0]
            while node >= 0:
                plane, _, a, b, *rest = self.nodes[node]
                n = self.planes[plane]
                node = a if n[:3] @ p * UNITS >= n[4] else b
            if -1 - node != SOLID:
                return i
        return -1

    def solid(self, p):
        """Point containment includes fixed details such as a raised platform."""
        if self.zone(p) < 0:
            return True
        for (lo, hi), planes in self.bodies:
            if (
                np.all(p >= lo)
                and np.all(p <= hi)
                and np.all(planes[:, :3] @ p * UNITS <= planes[:, 4])
            ):
                return True
        return False

    def nearest(self, p):
        """Closest reachable-net candidate on any storey."""
        return int(np.argmin(np.sum((self.points - p) ** 2, axis=1)))

    def check(self):
        """Warn about isolated objects, one-way drops and unlit spaces."""
        if self.r.starts and len(self.points):
            start = self.nearest(self.r.starts[0])
            reverse = [[] for _ in self.graph]
            for i, row in enumerate(self.graph):
                for j in row:
                    reverse[j].append(i)
            self.reached = flood(self.graph, start)
            self.trapped = self.reached - flood(reverse, start)
            print(
                f"player can reach {len(self.reached)}/{len(self.points)} sampled stands in "
                f"{len(set(self.tags[i] for i in self.reached))} zones"
            )
            if self.trapped:
                warning(
                    f"{len(self.trapped)} stands with no return path, e.g. {self.points[min(self.trapped)]}"
                )
        else:
            warning("no navigable start. Add a start thing or r.nav on a walkable floor")
        for kind, name, p in self.r.markers:
            description = f"{name or kind} at {p}"
            if self.solid(p + [0, 0, 0.04]):
                warning(f"{description} is inside solid geometry")
            # Signals, lamps, wall art, flying creatures and moving parts
            # can hang in space. Only ground placements need a floor here.
            elif kind in ("start", "bed", "dog", "loose", "chest", "way") and not self.solid(
                p - [0, 0, 0.16]
            ):
                warning(f"{description} has no support within 16 cm")
            if self.reached and self.nearest(p) not in self.reached:
                warning(f"{description} has no path from the start")
        lit = set()
        for name, p, radius in self.r.lights:
            z = self.zone(p)
            lit.add(z)
            if z >= 0 and self.solid(p):
                warning(f"lamp {name or '-'} at {p} is inside fixed geometry")
        for i, name in enumerate(self.names):
            if i not in lit:
                warning(f"{name} contains no lamp. Check borrowed light or sky")
        for label, p in self.r.labels:
            if self.reached and self.zone(p) not in {self.tags[j] for j in self.reached}:
                warning(f"{label} has no sampled route from the start")

    def draw(self, path, name, axis, level):
        """Rasterize one exact tree section, then overlay objects and walkability."""
        u, v = [(1, 2), (0, 2), (0, 1)][axis]
        lo, hi = self.bounds
        scale = min(28, 1400 / max(hi[u] - lo[u], hi[v] - lo[v]))
        width, height = int((hi[u] - lo[u]) * scale) + 1, int((hi[v] - lo[v]) * scale) + 1
        row, col = np.indices((height, width))
        p = np.empty((height, width, 3))
        p[:, :, axis] = level
        p[:, :, u] = lo[u] + col / scale
        p[:, :, v] = hi[v] - row / scale
        pixels = np.zeros((height, width, 3), np.uint8)
        pixels[:] = (20, 24, 32)
        flat = p.reshape(-1, 3)
        rgb = pixels.reshape(-1, 3)
        for zone, z in enumerate(self.zones):
            colour = [(71, 84, 100), (79, 99, 104), (91, 86, 111), (93, 91, 84)][zone % 4]
            stack = [(z[0], np.arange(len(flat)))]
            while stack:
                node, ids = stack.pop()
                if not len(ids):
                    continue
                if node < 0:
                    if -1 - node != SOLID:
                        rgb[ids] = (37, 112, 143) if -1 - node == WATER else colour
                    continue
                plane, _, a, b, *rest = self.nodes[node]
                n = self.planes[plane]
                mask = flat[ids] @ n[:3] * UNITS >= n[4]
                stack.extend([(a, ids[mask]), (b, ids[~mask])])
        # Mask fixed pieces by their convex volumes, clipped to screen bounds.
        for (a, b), planes in self.bodies:
            if not a[axis] <= level <= b[axis]:
                continue
            x0, x1 = max(0, int((a[u] - lo[u]) * scale)), min(
                width, int((b[u] - lo[u]) * scale) + 1
            )
            y0, y1 = max(0, int((hi[v] - b[v]) * scale)), min(
                height, int((hi[v] - a[v]) * scale) + 1
            )
            if x1 <= x0 or y1 <= y0:
                continue
            region = p[y0:y1, x0:x1]
            inside = np.ones(region.shape[:2], bool)
            for n in planes:
                inside &= region @ n[:3] * UNITS <= n[4]
            pixels[y0:y1, x0:x1][inside] = (20, 24, 32)
        image = Image.new("RGB", (max(width + 64, 400), height + 96), (20, 24, 32))
        image.paste(Image.fromarray(pixels), (32, 52))
        pen = ImageDraw.Draw(image)

        def xy(q):
            """Project a 3D label into this slice."""
            return int(32 + (q[u] - lo[u]) * scale), int(52 + (hi[v] - q[v]) * scale)

        def mark(q, color, radius=2):
            """Keep symbols legible at both building and regional scales."""
            x, y = xy(q)
            pen.ellipse((x - radius, y - radius, x + radius, y + radius), fill=color)

        def label(q, text, color):
            """Outline names so they stay legible across rock and openings."""
            x, y = xy(q)
            pen.text((x + 4, y - 5), text, fill=color, stroke_width=2, stroke_fill="#141820")

        for i, q in enumerate(self.points):
            if abs(q[axis] - level) < (1.55 if axis == 2 else 0.43):
                mark(
                    q,
                    (
                        "#ff775e"
                        if i in self.trapped
                        else "#87d4b2" if i in self.reached else "#808aa4"
                    ),
                    1,
                )
        for title, q in self.r.labels:
            if abs(q[axis] - level) < (4 if axis == 2 else 3):
                label(q, title, "#ffffff")
        for title, q, _ in self.r.lights:
            if abs(q[axis] - level) < 4:
                mark(q, "#ffce73", 3)
                if title:
                    label(q, title, "#ffce73")
        for kind, title, q in self.r.markers:
            if abs(q[axis] - level) < 2:
                mark(q, "#fdabd9", 3)
                label(q, title or kind, "#fdabd9")
        pen.text(
            (26, 15), f"{self.r.name}  /  {name}    {'xyz'[axis]} = {level:g} m", fill="#fcf4dd"
        )
        pen.text(
            (26, height + 65),
            "mint  reachable     red  no return     gold  lamp     pink  thing",
            fill="#cee3e7",
        )
        image.save(path)

    def maps(self, directory):
        """Write all requested cuts, deriving occupied storeys if none are named."""
        directory.mkdir(parents=True, exist_ok=True)
        levels = dict(self.r.storeys)
        if not levels:
            for z, n in Counter(round(q[2]) for q in self.points).most_common():
                if n >= max(1, len(self.points) * 0.05) and all(
                    abs(z + 1 - h) > 2 for h in levels.values()
                ):
                    levels[f"floor_{z}"] = z + 1
            if not levels:
                levels["plan"] = self.bounds[:, 2].mean()
        for name, z in levels.items():
            self.draw(directory / (name + ".png"), name, 2, z)
        for name, (axis, level) in self.r.sections.items():
            self.draw(directory / (name + ".png"), name, "xyz".index(axis), level)
