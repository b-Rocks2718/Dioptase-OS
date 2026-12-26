"""A contiguous vertical column is the unit shared by sculpting and GEO2.
Public points always use x,y,z. Only arrays and array slices use x,z,y.
"""
from pathlib import Path
import struct

import numpy as np
from blocks import BLOCKS, BY_NAME
from .marks import make_mark, MARKS_MAX

SIZE, HEIGHT = 240, 128
SHAPE = (SIZE, SIZE, HEIGHT)
X, Z, Y = np.ogrid[:SIZE, :SIZE, :HEIGHT]
MAGIC, VERSION = 0x324F4547, 1


def block(name):
    """Look up a material once, outside any voxel loop."""
    if isinstance(name, str):
        if name not in BY_NAME:
            raise ValueError(f"unknown block {name!r}, see tools/blocks.py")
        return BY_NAME[name].number
    if not isinstance(name, (int, np.integer)) or not 0 <= name < len(BLOCKS):
        raise ValueError(f"expected block name or ID below {len(BLOCKS)}, got {name!r}")
    return int(name)


def runs(rows):
    """Force a run boundary at every row start, even across identical bytes."""
    change = np.ones(rows.shape, bool)
    change[:, 1:] = rows[:, 1:] != rows[:, :-1]
    starts = np.flatnonzero(change)
    pairs = np.empty((len(starts), 2), np.uint8)
    pairs[:, 0] = rows.ravel()[starts]
    pairs[:, 1] = np.diff(starts, append=rows.size)
    return pairs.tobytes()


class World:
    """Own one editable world and its deterministic sequence of random choices."""

    def __init__(self, name, seed=1):
        """Begin with air in region zero, the last region to light."""
        self.name, self.seed = name, seed
        self.rng = np.random.default_rng(seed)
        self.type = np.zeros(SHAPE, np.uint8)
        self.region = np.zeros(SHAPE[:2], np.uint8)
        self.marks = []

    def mark(self, tag, x, y, z, yaw=0, **p):
        """Return the index so another mark can refer to this one."""
        self.marks.append(make_mark(tag, x, y, z, yaw, **p))
        return len(self.marks)-1

    def fill(self, shape, material):
        """Evaluate a bounded field or broadcast a mask. A material function sees
        the three vectors of selected block indices, in public point order.
        """
        bounds = getattr(shape, "bounds", np.s_[:, :, :])
        view = self.type[bounds]
        if not view.size:
            return
        field = shape.grid() if hasattr(shape, "grid") else np.asarray(shape)
        mask = np.broadcast_to(field if field.dtype == bool else field <= 0, view.shape)
        if callable(material):
            x, z, y = (a + (s.start or 0) for a, s in zip(np.nonzero(mask), bounds))
            values = np.asarray(material(x, y, z))
            if values.dtype.kind not in "iu" or np.any(values < 0) or np.any(values >= len(BLOCKS)):
                raise ValueError(f"{self.name} material must yield integer IDs in [0,{len(BLOCKS)})")
            view[mask] = values
        else:
            view[mask] = block(material)

    def carve(self, shape):
        """Cut out an airway or void."""
        self.fill(shape, "air")

    def write(self, path):
        """Serialize z-major rows without alignment gaps before marks."""
        if len(self.marks) > MARKS_MAX:
            raise ValueError(f"{self.name} has {len(self.marks)} marks, geo.h accepts at most {MARKS_MAX}")
        for a, limit, label in ((self.type, len(BLOCKS), "block"), (self.region, 4, "region")):
            if a.max() >= limit:
                i = np.unravel_index(a.argmax(), a.shape)
                raise ValueError(f"{self.name} {label} at array index {i} is {a[i]}, expected < {limit}")
        cols = runs(self.type.transpose(1, 0, 2).reshape(-1, HEIGHT))
        regions = runs(self.region.T)
        head = struct.pack("<5I44x", MAGIC, VERSION, len(self.marks), len(cols), len(regions))
        Path(path).write_bytes(head + cols + regions + b"".join(m.pack() for m in self.marks))

    def maps(self, directory, sections=None, waterline=None):
        """Render a survey sheet with optional pairs of x,z section endpoints."""
        from .maps import maps
        return maps(self, directory, sections, waterline)

    def check(self):
        """Survey reachability and report structural issues to the builder."""
        from .checks import check
        return check(self)
