/* Flood a stack of walkable heights at each horizontal grid position.
 * A swept, upright box is intersected with the exported bevelled solids.
 * Moving and hidden parts are absent from the fixed grid, so a closed
 * door never permanently disconnects the two halves of a room. */
#pragma once
#include "collision.h"
#include <deque>
namespace walk {
constexpr double step = .6, width = .6, height = 1.8, crouch = 1.1;
constexpr double spacing = double(NAV_UNITS) / UNITS_PER_M;
bool player = false;
constexpr double clearance = .008, drop = 4, jump = 1.5, gap = 2.5;
// Cached support heights. Map nodes remain stable while the queue grows.
struct Place {
  V at;
  int x, y, zone, flags;
  int index = NONE;
};
map<pair<int, int>, vector<Place>> columns;
deque<Place *> todo;
// Use the same half-spaces, including SIDE_BACK, as the runtime.
Cut side(int index) {
  int bits = sides[index];
  auto &p = planes[bits & ~SIDE_BACK];
  Cut c{V{double(p.nx), double(p.ny), double(p.nz)} * (1 / q14),
        p.d / (UNITS_PER_M * q14)};
  return bits & SIDE_BACK ? c.flip() : c;
}
// Iterate only collision cells touched by the swept footprint.
template <class F> bool any(V a, V b, F test) {
  Box box;
  box.grow(a);
  box.grow(b);
  int lo[2], hi[2];
  int org[] = {header.grid_x, header.grid_y};
  for (int k = 0; k < 2; k++) {
    lo[k] = max(0, int(floor(((box.lo[k] - width * .5) * UNITS_PER_M - org[k]) /
                             GRID_UNITS)));
    hi[k] = int(
        floor(((box.hi[k] + width * .5) * UNITS_PER_M - org[k]) / GRID_UNITS));
  }
  for (int y = lo[1]; y <= min(hi[1], header.grid_ny - 1); y++)
    for (int x = lo[0]; x <= min(hi[0], header.grid_nx - 1); x++) {
      int k = y * header.grid_nx + x;
      for (int j = cells[k]; j < cells[k + 1]; j++) {
        auto &s = solids[grid[j]];
        if (s.lo[0] > (box.hi.x + width * .5) * UNITS_PER_M ||
            s.hi[0] < (box.lo.x - width * .5) * UNITS_PER_M ||
            s.lo[1] > (box.hi.y + width * .5) * UNITS_PER_M ||
            s.hi[1] < (box.lo.y - width * .5) * UNITS_PER_M)
          continue;
        if (test(s))
          return true;
      }
    }
  return false;
}
// The foot may overlap the supporting slope by the height of its front edge.
bool blocked(V a, V b, double tall) {
  // Intersect the time interval of the sweep with each expanded half-space.
  return any(a, b, [&](const Solid &s) {
    if (s.hi[2] <= min(a.z, b.z) * UNITS_PER_M ||
        s.lo[2] >= (max(a.z, b.z) + tall) * UNITS_PER_M)
      return false;
    double enter = 0, leave = 1;
    for (int j = s.side; j < s.side + s.nside; j++) {
      Cut c = side(j);
      double expand = (abs(c.n.x) + abs(c.n.y)) * width * .5;
      if (c.n.z > .68)
        expand = 0;
      c.d += expand + max(0., -c.n.z * tall) - clearance;
      double x = c.dist(a), y = c.dist(b);
      if (x > 0 && y > 0)
        return false;
      if (x > 0)
        enter = max(enter, x / (x - y));
      else if (y > 0)
        leave = min(leave, x / (x - y));
      if (enter > leave)
        return false;
    }
    return true;
  });
}
// Only mark a door where a body actually overlaps its opening.
bool doorway(V p) {
  for (auto &g : gates)
    if (g.door >= 0) {
      auto &f = g.f;
      V m = p + V{0, 0, .55};
      if (abs(f.c.dist(m)) > spacing * .72)
        continue;
      bool in = true;
      for (auto &e : edges(f.p, f.c.n))
        in &= e.dist(m) <= width * .5;
      if (in)
        return true;
    }
  return false;
}
// Intersect a vertical line with each convex solid, then check headroom.
vector<Place> &column(int x, int y) {
  auto [it, fresh] = columns.try_emplace(make_pair(x, y));
  auto &out = it->second;
  if (!fresh)
    return out;
  V p{x * spacing, y * spacing, 0};
  if (p.x * UNITS_PER_M < header.lo[0] || p.x * UNITS_PER_M > header.hi[0] ||
      p.y * UNITS_PER_M < header.lo[1] || p.y * UNITS_PER_M > header.hi[1])
    return out;
  vector<double> centerFloors, footprint;
  // A solid's upper limit is the minimum of all upward-facing planes.
  any(p, p, [&](const Solid &s) {
    double z = worldLimit, bottom = -worldLimit, nz = 0;
    bool centerInside = true;
    for (int j = s.side; j < s.side + s.nside; j++) {
      Cut c = side(j);
      double d = -c.dist(p);
      if (c.n.z > 0) {
        if (d / c.n.z < z) {
          z = d / c.n.z;
          nz = c.n.z;
        }
      } else if (c.n.z < 0)
        bottom = max(bottom, d / c.n.z);
      else if (d < -eps) {
        centerInside = false;
        if (d < -(abs(c.n.x) + abs(c.n.y)) * width * .5 + clearance)
          return false;
      }
    }
    if (z < bottom - eps || nz < .68 || z * UNITS_PER_M > header.hi[2])
      return false;
    if (centerInside)
      centerFloors.push_back(z);
    footprint.push_back(z);
    return false;
  });
  // On stairs and rails, a foot may rest on a higher tread touching only
  // the front edge. Require central support within a step to avoid hovering.
  sort(footprint.begin(), footprint.end());
  for (double z : footprint) {
    bool supported = false;
    for (double c : centerFloors)
      if (z >= c - eps && z - c <= step)
        supported = true;
    if (!supported || (!out.empty() && z - out.back().at.z < clearance))
      continue;
    V a = p + V{0, 0, z};
    auto &cell = tree[locate(a + V{0, 0, .05})];
    if (cell.zone < 0 || blocked(a, a, crouch))
      continue;
    int flags = blocked(a, a, height) ? NAV_LOW : 0;
    if (cell.type == LEAF_WATER)
      flags |= NAV_WATER;
    if (doorway(a))
      flags |= NAV_DOOR;
    out.push_back({a, x, y, cell.zone, flags});
  }
  return out;
}
// Assign indices on first reach, leaving unreachable storeys out of the file.
short visit(Place &p) {
  if (p.index == NONE) {
    Nav n{};
    n.x = narrow(p.at.x * UNITS_PER_M);
    n.y = narrow(p.at.y * UNITS_PER_M);
    n.z = narrow(p.at.z * UNITS_PER_M);
    n.zone = p.zone;
    n.flags = p.flags;
    p.index = narrow(nav.size(), "navigation count");
    nav.push_back(n);
    todo.push_back(&p);
  }
  return p.index;
}
// Rise vertically, traverse above the higher edge, and check the landing.
int route(const Place &a, const Place &b, bool distant) {
  double dz = b.at.z - a.at.z;
  if (dz < -(player ? 2 * worldLimit : drop) || dz > (player ? 1.2 : jump))
    return NONE;
  int how = distant || dz > step ? LINK_LEAP
            : dz < -step         ? LINK_DROP
                                 : LINK_WALK;
  double h = (a.flags | b.flags) & NAV_LOW ? crouch : height;
  V x = a.at, y = b.at;
  // Sills, rails and stair noses can lie entirely between samples.
  // Test the vertical clearance as well as the horizontal crossing.
  for (double lift : {0., .2, .4, step}) {
    double top = max(a.at.z, b.at.z) + max(lift, how == LINK_LEAP ? .15 : 0.);
    x.z = y.z = top;
    if (!blocked(a.at, x, h) && !blocked(x, y, h) && !blocked(y, b.at, h))
      return how;
  }
  return NONE;
}
// Seed the nearest stand below each marker, then try eight directions.
void generate() {
  for (auto [p, line] : seeds) {
    int x = lround(p.x / spacing), y = lround(p.y / spacing);
    Place *best = nullptr;
    double cost = 1e30;
    for (int dx = -1; dx <= 1; dx++)
      for (int dy = -1; dy <= 1; dy++)
        for (auto &q : column(x + dx, y + dy)) {
          double d = (q.at - p).len();
          if (q.at.z <= p.z + step && d < cost) {
            best = &q;
            cost = d;
          }
        }
    if (best)
      visit(*best);
    else
      warn(line, "no navigation support near " + where(p));
  }
  while (!todo.empty()) {
    auto &a = *todo.front();
    todo.pop_front();
    int first = links.size();
    for (int dx = -1; dx <= 1; dx++)
      for (int dy = -1; dy <= 1; dy++)
        if (dx || dy) {
          double stride = hypot(dx, dy) * spacing;
          for (int k = 1; k * stride <= (player ? 4 : gap); k++) {
            bool ground = false;
            for (auto &b : column(a.x + k * dx, a.y + k * dy)) {
              int how = route(a, b, k > 1);
              if (how == NONE)
                continue;
              links.push_back({visit(b), short(how)});
              ground |= how != LINK_DROP;
            }
            if (k == 1 && !ground && (!dx || !dy))
              nav[a.index].flags |= NAV_EDGE;
            if (ground)
              break;
          }
        }
    nav[a.index].link = first;
    nav[a.index].nlink = links.size() - first;
  }
}
// Build a separate graph for the kit, preserving the creature graph on disk.
// Player jumps cross four metres and may fall farther than a creature would.
void report(const string &path) {
  player = true;
  nav.clear();
  links.clear();
  columns.clear();
  generate();
  ofstream out(path);
  for (auto &n : nav) {
    out << n.x << " " << n.y << " " << n.z << " " << n.zone << " " << n.flags;
    for (int j = 0; j < n.nlink; j++)
      out << " " << links[n.link + j].to;
    out << "\n";
  }
  if (!out)
    fail("cannot write reachability report " + path);
}
} // namespace walk
