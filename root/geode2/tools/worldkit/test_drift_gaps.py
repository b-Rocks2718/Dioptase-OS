"""Verify that walkable gaps over deep drops in the Drift have visible edge
markers (standing posts, rails, or lanterns on both edges, plus contrasting
kerbs or a step change in height) so no gap blends into a flat floor.
"""
import unittest
from pathlib import Path
import numpy as np
import worldkit as k
from worldkit.terrain import SOLID

# Walkable floor surfaces (paths, decks, and natural island tops).
WALKABLE = {
    k.block(name) for name in (
        "old_slab", "planks", "palewood", "old_tile", "windgrass", "cloudstone", "brink",
    )
}
# Upright architectural markers that frame a gap edge from eye height.
MARKER = {
    k.block(name) for name in (
        "palewood", "lantern", "ropework", "old_pillar", "old_carved", "beam",
        "cloth_red", "cloth_yellow", "cloth_white", "cloth_blue", "cloth_orange",
        "sailcloth", "bone", "crystal_white",
    )
}
# Contrasting kerbs that break up a flat run of identical stone or timber slabs.
KERB = {
    k.block(name) for name in (
        "palewood", "basalt", "beam", "old_carved", "old_brick", "brink",
    )
}


def _in_body_box(w, x, y, z):
    """Return True if (x, y, z) lies inside a MARK_BODY extraction box."""
    for m in w.marks:
        if m.kind != "body":
            continue
        bw, bh, bd = m.params[0], m.params[1], m.params[2]
        x0 = int(round(m.x - bw / 2.0))
        y0 = int(round(m.y - bh / 2.0))
        z0 = int(round(m.z - bd / 2.0))
        if x0 - 1 <= x <= x0 + bw and y0 - 1 <= y <= y0 + bh and z0 - 1 <= z <= z0 + bd:
            return True
    return False


def _is_walk_surface(floors, x, z, y):
    """Return True if (x, y, z) is a walkable floor that is part of a 2+ wide
    or 2+ long walkable surface (filtering out isolated 1x1 pole tops/rubble).
    """
    if not floors[x, z, y]:
        return False
    nbrs = 0
    for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        nx, nz = x + dx, z + dz
        if 0 <= nx < k.SIZE and 0 <= nz < k.SIZE and floors[nx, nz, y]:
            nbrs += 1
    return nbrs >= 2


def _column_drops(types, x, z, y):
    """Return True when column (x, z) has no solid block within 4 blocks below y."""
    lo = max(0, y - 4)
    return not SOLID[types[x, z, lo:y + 1]].any()


def _edge_has_marker(types, x, z, y, axis):
    """Return True when an upright marker (post, lantern, rag, rail) stands at
    y+1..y+2 within 2 blocks laterally along the gap edge (or within 1 step back).
    """
    perp = (0, 1) if axis == 0 else (1, 0)
    for lat in range(-2, 3):
        mx = x + perp[0] * lat
        mz = z + perp[1] * lat
        if not (0 <= mx < k.SIZE and 0 <= mz < k.SIZE):
            continue
        for dy in (1, 2):
            if y + dy < k.HEIGHT and int(types[mx, mz, y + dy]) in MARKER:
                return True
    return False


def find_unmarked_gaps(w):
    """Walk floor surfaces in world w looking for drops > 4 blocks between two
    floor cells at the same height (or within 1 block) within 4 blocks of each
    other along X or Z, returning any crossing that lacks standing edge markers
    on both sides or a contrasting kerb/height step.
    """
    types = w.type
    walk_arr = np.isin(types, list(WALKABLE))
    air_above = np.zeros_like(walk_arr)
    air_above[:, :, :-2] = (~SOLID[types[:, :, 1:-1]]) & (~SOLID[types[:, :, 2:]])
    floors = walk_arr & air_above

    # Only inspect crossings where at least one side is a built way (paved/deck)
    # so random natural cliff edges of unrelated spires are ignored.
    paved = {k.block(n) for n in ("old_slab", "planks", "palewood", "old_tile", "brink")}

    issues = []
    seen = set()

    xs, zs, ys = np.nonzero(floors)
    for x, z, y in zip(xs.tolist(), zs.tolist(), ys.tolist()):
        if y < 10 or _in_body_box(w, x, y, z):
            continue
        if not _is_walk_surface(floors, x, z, y):
            continue
        for axis, (dx, dz) in enumerate(((1, 0), (0, 1))):
            nx, nz = x + dx, z + dz
            if not (0 <= nx < k.SIZE and 0 <= nz < k.SIZE):
                continue
            if not _column_drops(types, nx, nz, y):
                continue
            # Require at least one block of clear air above the gap so we don't flag solid walls.
            if SOLID[types[nx, nz, y + 1]]:
                continue
            for gap in range(1, 5):
                fx, fz = x + dx * (gap + 1), z + dz * (gap + 1)
                if not (0 <= fx < k.SIZE and 0 <= fz < k.SIZE):
                    break
                if gap > 1 and not _column_drops(types, x + dx * gap, z + dz * gap, y):
                    break
                for fy in (y, y - 1, y + 1):
                    if not _is_walk_surface(floors, fx, fz, fy):
                        continue
                    if _in_body_box(w, fx, fy, fz):
                        continue
                    if int(types[x, z, y]) not in paved and int(types[fx, fz, fy]) not in paved:
                        continue
                    # Collapse parallel lanes of the same crossing into one group.
                    key = (axis, x if axis == 0 else z, fx if axis == 0 else fz, y, fy,
                           (z if axis == 0 else x) // 6)
                    if key in seen:
                        continue
                    near_ok = _edge_has_marker(types, x, z, y, axis)
                    far_ok = _edge_has_marker(types, fx, fz, fy, axis)
                    # Same-height gaps must have contrasting kerbs on both edges.
                    kerb_ok = (fy != y) or (
                        int(types[x, z, y]) in KERB and int(types[fx, fz, fy]) in KERB
                    )
                    if not near_ok or not far_ok or not kerb_ok:
                        seen.add(key)
                        issues.append((
                            "X" if axis == 0 else "Z",
                            (x, y, z), (fx, fy, fz),
                            near_ok, far_ok, kerb_ok,
                        ))
                    break
                else:
                    continue
                break
    return issues


class DriftGapTests(unittest.TestCase):
    """Every walkable gap over a deep drop in the Drift must be visibly framed."""

    def test_drift_gaps_are_marked(self):
        import worlds.drift as drift
        w = drift.build()
        issues = find_unmarked_gaps(w)
        if issues:
            lines = [
                f"  axis={ax} near={p1} far={p2} near_post={n} far_post={f} kerb_or_step={ks}"
                for ax, p1, p2, n, f, ks in issues
            ]
            self.fail(f"Found {len(issues)} unmarked Drift floor gap(s):\n" + "\n".join(lines))


if __name__ == "__main__":
    unittest.main()
