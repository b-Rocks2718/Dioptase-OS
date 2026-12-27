/* Convex collision covers the entire rock. Only faces which share a complete
 * boundary can disappear without introducing a concavity. The broad phase
 * indexes fixed bodies only; moving and hidden ranges belong to their pieces.
 */
#pragma once
#include "output.h"
// Join through one plane when both sets of remaining constraints still hold.
bool combine(Cell &a, const Cell &b, int x, int y) {
  Loop pa = corners(a), pb = corners(b);
  for (int i = 0; i < int(a.size()); i++)
    if (i != x && (classify(pb, a[i].c) & 1))
      return false;
  for (int i = 0; i < int(b.size()); i++)
    if (i != y && (classify(pa, b[i].c) & 1))
      return false;
  a.erase(a.begin() + x);
  for (int i = 0; i < int(b.size()); i++)
    if (i != y) {
      bool joined = false;
      for (auto &f : a)
        if (join(f, b[i])) {
          joined = true;
          break;
        }
      if (!joined)
        a.push_back(b[i]);
    }
  return true;
}
// Index potential partners by coincident face centres, not all pairs of cells.
void fuse() {
  bool changed;
  do {
    changed = false;
    map<array<int, 3>, vector<pair<int, int>>> index;
    for (int i = 0; i < int(tree.size()); i++) {
      auto &n = tree[i];
      if (n.rock.empty())
        continue;
      int flags = n.owner < 0 ? 0 : brushes[n.owner].flags;
      for (int j = 0; j < int(n.rock.size()); j++) {
        auto &f = n.rock[j];
        V m = center(f.p) * 1e5;
        auto &v = index[{int(round(m.x)), int(round(m.y)), int(round(m.z))}];
        for (auto [k, l] : v) {
          auto &t = tree[k];
          if (l >= int(t.rock.size()) ||
              (t.owner < 0 ? 0 : brushes[t.owner].flags) != flags)
            continue;
          auto &g = t.rock[l];
          if ((g.c.n + f.c.n).len() > eps || abs(g.c.d + f.c.d) > eps)
            continue;
          if (combine(t.rock, n.rock, l, j)) {
            n.rock.clear();
            changed = true;
            break;
          }
        }
        if (n.rock.empty())
          break;
        v.push_back({i, j});
      }
    }
  } while (changed);
}
// Axial and edge-cross-axis supports bound the Minkowski sum with a box.
void collider(const Cell &b, int flags) {
  if (solids.size() >= 65536)
    fail("too many collision solids");
  Solid s{};
  s.flags = flags;
  s.side = sides.size();
  Loop p = corners(b);
  Box bounds;
  bounds.add(p);
  point(s.lo, bounds.lo);
  point(s.hi, bounds.hi);
  vector<Cut> cuts;
  for (auto &f : b)
    cuts.push_back(f.c);
  // Keep a bevel only if all vertices are on its inner side.
  auto support = [&](V n, double d) {
    for (auto c : cuts)
      if (c.n.dot(n) > 1 - 1e-8)
        return;
    Cut c{n, d};
    if (!(classify(p, c) & 1))
      cuts.push_back(c);
  };
  for (int k = 0; k < 3; k++) {
    support(axes[k], ceil(bounds.hi[k] * UNITS_PER_M) / UNITS_PER_M);
    support(axes[k] * -1, ceil(-bounds.lo[k] * UNITS_PER_M) / UNITS_PER_M);
  }
  for (auto &f : b) {
    V a = f.p.back();
    for (V e : f.p) {
      // A partition seam or obtuse edge does not need a bevel. Keep
      // edge supports where incident normals differ by at least 60 degrees.
      bool sharp = false;
      for (auto &g : b)
        if (f.c.n.dot(g.c.n) < .5 && abs(g.c.dist(a)) < eps &&
            abs(g.c.dist(e)) < eps) {
          sharp = true;
          break;
        }
      if (sharp)
        for (V axis : axes) {
          V n = (e - a).cross(axis).unit();
          if (n.len() < .5)
            continue;
          support(n, n.dot(a));
          support(n * -1, -n.dot(a));
        }
      a = e;
    }
  }
  for (auto c : cuts)
    sides.push_back(plane(c));
  s.nside = narrow(sides.size() - s.side, "solid sides");
  solids.push_back(s);
}
// Include both cells when a solid just touches their common edge.
void collision() {
  fuse();
  for (auto &n : tree)
    if (!n.rock.empty())
      collider(n.rock, n.owner < 0 ? 0 : brushes[n.owner].flags);
  for (auto &r : rooms)
    for (int i : r.parts)
      if (!parts[i].out.flags)
        for (auto &b : parts[i].bodies)
          collider(b.sides, b.flags);
  auto &h = header;
  h.grid_x = h.lo[0] - GRID_UNITS;
  h.grid_y = h.lo[1] - GRID_UNITS;
  h.grid_nx = (h.hi[0] - h.grid_x) / GRID_UNITS + 2;
  h.grid_ny = (h.hi[1] - h.grid_y) / GRID_UNITS + 2;
  vector<vector<unsigned short>> lists(h.grid_nx * h.grid_ny);
  for (int i = 0; i < int(solids.size()); i++) {
    auto &s = solids[i];
    for (int y = max(0, (s.lo[1] - h.grid_y - 1) / GRID_UNITS);
         y <= min(h.grid_ny - 1, (s.hi[1] - h.grid_y) / GRID_UNITS); y++)
      for (int x = max(0, (s.lo[0] - h.grid_x - 1) / GRID_UNITS);
           x <= min(h.grid_nx - 1, (s.hi[0] - h.grid_x) / GRID_UNITS); x++)
        lists[y * h.grid_nx + x].push_back(i);
  }
  for (auto &v : lists) {
    cells.push_back(grid.size());
    grid.insert(grid.end(), v.begin(), v.end());
  }
  cells.push_back(grid.size());
  int j = 0;
  for (auto &r : rooms)
    for (int i : r.parts) {
      auto &p = pieces[j++];
      p.solid = solids.size();
      if (p.flags)
        for (auto &b : parts[i].bodies)
          collider(b.sides, b.flags);
      p.nsolid = int(solids.size()) - p.solid;
    }
}
