"""The breaks in the ways, which are to be leapt over, and how one sees them.

From eye height the front of the far side fills a gap of two or three blocks. While that was
of the same pale stone or wood as the way it looked like a step, and people walked into it. So
an edge that is seen from the other side is dark in front. Where the far side lies lower
nothing of the hole is seen at all; every gap has a mark, and the game lets dust rise there
with the wind that comes up through it (w_drift.c).
"""
import numpy as np
import worldkit as k
from worldkit.terrain import SOLID

PAVED = ("old_slab", "planks", "palewood", "old_tile")
GROUND = PAVED + ("windgrass", "cloudstone")
LIP = "brink"
WIDEST = 4                           # blocks from one side to the other
LEVELS = (0, -1, 1, -2, -3)          # how much higher the far side may lie


def crossings(w):
    """All pairs of cells to stand on opposite each other with a gap of two to WIDEST between
    them, at least one of them part of a way: (axis, near, far, lane, height of the near side,
    height of the far side)."""
    t = w.type
    ground = np.isin(t, [k.block(name) for name in GROUND])
    ground[:, :, :-2] &= ~SOLID[t[:, :, 1:-1]] & ~SOLID[t[:, :, 2:]]
    paved = ground & np.isin(t, [k.block(name) for name in PAVED])
    out = []
    for x, z, y in np.argwhere(ground).tolist():
        for axis, dx, dz in ((0, 1, 0), (1, 0, 1), (0, -1, 0), (1, 0, -1)):
            for far in range(1, WIDEST + 2):
                a, b = x + dx * far, z + dz * far
                if not (0 <= a < k.SIZE and 0 <= b < k.SIZE):
                    break
                there = [y + d for d in LEVELS if y + d >= 0 and ground[a, b, y + d]]
                if there and far > 2 and there[0] <= y and paved[x, z, y] and (paved[x, z, y] or paved[a, b, there[0]]):
                    out.append((axis, z if axis else x, b if axis else a, x if axis else z, y, there[0]))
                if there or SOLID[t[a, b, y - 1:y + 3]].any():
                    break
    return out


def build(w):
    """Darken the fronts that one sees, and mark each gap once over its whole width."""
    lanes = {}
    for axis, near, far, lane, y, other in crossings(w):
        for at, h, across in ((near, y, other), (far, other, y)):
            cell = (lane, at, h) if axis else (at, lane, h)
            if h >= across and w.type[cell] in [k.block(name) for name in PAVED]:
                w.type[cell] = k.block(LIP)
        lanes.setdefault((axis, min(near, far), max(near, far), max(y, other)), set()).add(lane)
    for (axis, low, high, y), at in lanes.items():
        for lane in sorted(at):
            if lane - 1 in at:
                continue
            end = lane
            while end + 1 in at:
                end += 1
            along, across = (low + high + 1) / 2, (lane + end + 1) / 2
            across_w, along_w = end - lane + 1, high - low - 1
            w.mark("gap", across if axis else along, y + 1, along if axis else across,
                   w=across_w if axis else along_w, d=along_w if axis else across_w)
