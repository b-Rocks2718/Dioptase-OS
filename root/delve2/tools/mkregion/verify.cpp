/* Read the exported file independently of the compiler's construction tree.
 * Compare occupancy to the source half-spaces, faces to leaf transitions and
 * portals to their twins. A tolerance of one stored unit covers vertex
 * rounding. */
#include "input.h"
#include <random>
#include <set>

RegionHeader h;
vector<char> bytes;
// A bounded view into the binary, with explicit alignment for every lump.
template <class T> const T *readAt(int pos, int count) {
  if (pos < 0 || count < 0 || pos % 4 || pos + count * sizeof(T) > bytes.size())
    fail("bad lump at " + to_string(pos));
  return reinterpret_cast<const T *>(bytes.data() + pos);
}
const Plane *planes;
const Node *nodes;
const Face *faces;
const Zone *zones;
const Portal *portals;
const Vert *verts;
const unsigned short *indices;
const Solid *solids;
const int *cells;
const unsigned short *grid, *sides;
constexpr double unit = 1. / UNITS_PER_M;
int errors;
// Bound the diagnostic stream for a damaged scene.
void check(bool ok, string why) {
  if (!ok && ++errors <= 15)
    cerr << why << "\n";
}
// Convert stored planes to world-space signed distance functions.
Cut cut(int id) {
  auto &p = planes[id & ~SIDE_BACK];
  Cut c{V{double(p.nx), double(p.ny), double(p.nz)} * (1 / q14),
        p.d * unit / q14};
  return id & SIDE_BACK ? c.flip() : c;
}
// Decode the exact exported winding.
Loop loop(const Face &f) {
  Loop p;
  for (int j = 0; j < f.count; j++) {
    auto v = verts[indices[f.first + j]];
    p.push_back(V{double(v.x), double(v.y), double(v.z)} * unit);
  }
  return p;
}
// Query the game tree with positive distances taking child zero.
int leaf(int root, V p) {
  while (root >= 0) {
    auto &n = nodes[root];
    root = n.child[cut(n.plane).dist(p) < 0];
  }
  return -1 - root;
}
// Test collision through the grid, never through the moving piece range.
bool collision(V p) {
  int x = floor((p.x * UNITS_PER_M - h.grid_x) / GRID_UNITS),
      y = floor((p.y * UNITS_PER_M - h.grid_y) / GRID_UNITS);
  int k = y * h.grid_nx + x;
  for (int j = cells[k]; j < cells[k + 1]; j++) {
    auto &s = solids[grid[j]];
    bool in = true;
    for (int i = 0; i < s.nside; i++)
      if (cut(sides[s.side + i]).dist(p) > 0) {
        in = false;
        break;
      }
    if (in)
      return true;
  }
  return false;
}
// Cross a convex volume against the original authored planes.
double distanceTo(const Brush &b, V p) {
  double d = -1e30;
  for (auto &f : b.sides)
    d = max(d, f.c.dist(p));
  return d;
}
// All visible boundaries of a zone, including openings, close it as a volume.
struct Wall {
  Cut c;
  vector<Cut> edges;
  int face;
};
// Check the file records and collect candidate faces for a brute-force ray
// test.
void collect(int id, int zone, vector<Wall> &out, V &sum, double &perimeter) {
  if (id < 0)
    return;
  auto &node = nodes[id];
  for (int j = node.face; j < node.face + node.nface; j++) {
    auto &f = faces[j];
    auto p = loop(f);
    Cut c = cut(f.plane | (f.back ? SIDE_BACK : 0));
    check(f.plane == node.plane && f.count >= 3 && f.count <= FACE_CORNERS,
          "invalid face " + to_string(j));
    if (f.flags & FACE_PORTAL) {
      auto &z = zones[zone];
      check(f.tex >= z.portal && f.tex < z.portal + z.nportal &&
                f.map == NONE && f.lux == NONE && !f.w && !f.h,
            "portal not in owner's list");
    } else
      check(f.w >= 2 && f.h >= 2 && f.w <= 33 && f.h <= 33 &&
                f.style[0] == STYLE_STEADY && f.lux >= 0 &&
                f.lux + f.w * f.h <= h.nluxel,
            "invalid light map");
    if (f.flags & FACE_WATER)
      continue;
    V a = area(p);
    check(a.dot(c.n) >= -unit * unit, "reversed face " + to_string(j));
    sum = sum + a;
    V prev = p.back();
    for (V v : p) {
      perimeter += (v - prev).len();
      prev = v;
    }
    out.push_back({c, edges(p, c.n), j});
  }
  for (int k : node.child)
    collect(k, zone, out, sum, perimeter);
}
// Walk disjoint intervals, independently finding the first solid leaf.
double transition(int node, V p, V v, double a, double b) {
  if (node < 0)
    return node == -1 - LEAF_SOLID ? a : 1e9;
  auto &n = nodes[node];
  Cut c = cut(n.plane);
  double x = c.dist(p + v * a), y = c.dist(p + v * b);
  if ((x < 0) == (y < 0))
    return transition(n.child[x < 0], p, v, a, b);
  double m = a + (b - a) * x / (x - y);
  double d = transition(n.child[x < 0], p, v, a, m);
  return d < 1e9 ? d : transition(n.child[y < 0], p, v, m, b);
}
// A rounded edge may move by a unit. An uncertain hit is accepted only if
// a front-facing polygon actually covers the transition within that bound.
void ray(int z, V p, V v, const vector<Wall> &ws) {
  double d = transition(zones[z].root, p, v, 0, 500), first = 1e9;
  bool covered = false;
  for (auto &w : ws) {
    double den = w.c.n.dot(v);
    if (den >= -1e-9)
      continue;
    double t = -w.c.dist(p) / den;
    if (t < 0 || t > d + unit)
      continue;
    V hit = p + v * t;
    double border = -1e9;
    for (auto &e : w.edges)
      border = max(border, e.dist(hit));
    if (border < -unit)
      first = min(first, t);
    if (border <= unit && abs(t - d) < unit)
      covered = true;
  }
  if (!covered || first < d - unit || d >= 500)
    check(false, "zone " + to_string(z) + " ray " + where(p) + " -> " +
                     where(v) + " solid at " + to_string(d) + " face at " +
                     to_string(first));
}
// The renderer deliberately omits collinear T corners. A rounded T can
// stand a fraction of a unit off its long edge. Reinsert only such points
// for the area integral, never changing the exported data. This measures
// the same boundary discretization on both sides of a shared edge.
V seamCorrection(const vector<Wall> &walls) {
  map<pair<int, int>, int> unmatched;
  for (auto &w : walls) {
    auto &f = faces[w.face];
    int a = indices[f.first + f.count - 1];
    for (int j = 0; j < f.count; j++) {
      int b = indices[f.first + j];
      auto other = unmatched.find({b, a});
      if (other == unmatched.end())
        ++unmatched[{a, b}];
      else if (!--other->second)
        unmatched.erase(other);
      a = b;
    }
  }
  map<int, V> pts;
  for (auto &[edge, count] : unmatched) {
    auto &v = verts[edge.first];
    pts[edge.first] = V{double(v.x), double(v.y), double(v.z)} * unit;
  }
  V delta;
  for (auto &[edge, count] : unmatched) {
    V a = pts.at(edge.first), b = pts.at(edge.second);
    V dir = (b - a).unit();
    double len = (b - a).len();
    map<double, V> middle;
    for (auto &[id, p] : pts) {
      double d = dir.dot(p - a);
      if (d > unit * .5 && d < len - unit * .5 &&
          (p - a - dir * d).len() <= unit)
        middle[d] = p;
    }
    if (!middle.empty()) {
      Loop chain{a};
      for (auto &[d, p] : middle)
        chain.push_back(p);
      chain.push_back(b);
      delta = delta + area(chain) * count;
    }
  }
  return delta;
}
// Deterministic point and ray samples across all storeys.
void verify() {
  vector<vector<Wall>> walls(h.nzone);
  for (int z = 0; z < h.nzone; z++) {
    V sum;
    double length = 0;
    collect(zones[z].root, z, walls[z], sum, length);
    cout << "zone " << z << " closure residual " << sum.len() / 2 << " m2 over "
         << length << " m of edges\n";
    V corrected = sum + seamCorrection(walls[z]);
    cout << "after measuring T corners " << corrected.len() / 2 << " m2\n";
    check(corrected.len() < max(1e-8, length * unit * .01),
          "zone boundary is not closed");
  }
  for (int i = 0; i < h.nportal; i++) {
    auto &a = portals[i];
    auto &b = portals[a.twin];
    check(b.twin == i && a.plane == b.plane && a.back != b.back,
          "portal winding or twin mismatch");
  }
  mt19937 rng(17);
  uniform_real_distribution<double> r(0, 1);
  int nray = 0, npoint = 0;
  for (int j = 0; j < 30000; j++) {
    V p;
    for (int i = 0; i < 3; i++)
      p = p + axes[i] *
                  ((h.lo[i] - 128 + (h.hi[i] - h.lo[i] + 256) * r(rng)) * unit);
    int expected = LEAF_SOLID;
    bool near = false;
    for (auto &b : brushes)
      if (b.box.contains(p, unit)) {
        double d = distanceTo(b, p);
        near |= abs(d) < unit;
        if (d <= 0)
          expected = b.type;
      }
    bool hit = expected == LEAF_SOLID;
    for (auto &a : parts)
      if (!a.out.flags)
        for (auto &b : a.bodies)
          if (b.box.contains(p, unit)) {
            double d = distanceTo(b, p);
            near |= abs(d) < unit;
            hit |= d <= 0;
          }
    if (near)
      continue;
    int seen = LEAF_SOLID, z = NONE;
    for (int k = 0; k < h.nzone; k++) {
      int t = leaf(zones[k].root, p);
      if (t != LEAF_SOLID) {
        check(z < 0, "overlapping zones at " + where(p));
        seen = t;
        z = k;
      }
    }
    if (seen != expected)
      check(false, "wrong leaf at " + where(p) + " expected " +
                       to_string(expected) + " got " + to_string(seen));
    if (collision(p) != hit)
      check(false, "wrong grid at " + where(p));
    if (z >= 0 && nray < 2000) {
      ray(z, p, V{r(rng) - .5, r(rng) - .5, r(rng) - .5}.unit(), walls[z]);
      nray++;
    }
    npoint++;
  }
  cout << npoint << " points, " << nray << " rays, " << errors << " errors\n";
  check(nray > 0, "no open samples");
}
// Load each lump via its header offset to catch mistakes in serialization.
int main(int argc, char **argv) {
  try {
    if (argc != 3)
      fail("expected input text and output region");
    file = argv[1];
    readScene();
    ifstream input(argv[2], ios::binary);
    bytes.assign(istreambuf_iterator<char>(input), {});
    h = *readAt<RegionHeader>(0, 1);
    if (h.magic != REGION_MAGIC || h.version != REGION_VERSION ||
        int(bytes.size()) != h.bytes)
      fail("invalid region header");
    planes = readAt<Plane>(h.at_planes, h.nplane);
    nodes = readAt<Node>(h.at_nodes, h.nnode);
    zones = readAt<Zone>(h.at_zones, h.nzone);
    portals = readAt<Portal>(h.at_portals, h.nportal);
    faces = readAt<Face>(h.at_faces, h.nface);
    verts = readAt<Vert>(h.at_verts, h.nvert);
    indices = readAt<unsigned short>(h.at_index, h.nindex);
    solids = readAt<Solid>(h.at_solids, h.nsolid);
    sides = readAt<unsigned short>(h.at_sides, h.nside);
    cells = readAt<int>(h.at_cells, h.grid_nx * h.grid_ny + 1);
    grid = readAt<unsigned short>(h.at_grid, h.ngrid);
    auto nav = readAt<Nav>(h.at_nav, h.nnav);
    auto links = readAt<NavLink>(h.at_links, h.nlink);
    set<int> reached;
    int flags = 0;
    for (int i = 0; i < h.nnav; i++) {
      auto &n = nav[i];
      reached.insert(n.zone);
      flags |= n.flags;
      check(n.zone >= 0 && n.zone < h.nzone && n.link >= 0 &&
                n.link + n.nlink <= h.nlink,
            "invalid navigation span");
      for (int j = n.link; j < n.link + n.nlink; j++) {
        auto &l = links[j];
        check(l.to >= 0 && l.to < h.nnav && l.how >= LINK_WALK &&
                  l.how <= LINK_LEAP,
              "invalid navigation link");
        int rise = nav[l.to].z - n.z;
        check(rise >= -4 * UNITS_PER_M && rise <= 1.5 * UNITS_PER_M,
              "excessive step or drop");
        if (l.how == LINK_WALK)
          check(abs(rise) <= 154, "walk through an unclimbable step");
      }
    }
    if (regionName >= 0 && string(names.data() + regionName) == "test_a") {
      check(reached.size() == 3 && (flags & NAV_WATER) && (flags & NAV_DOOR),
            "navigation should cross doors and enter the pool");
    }
    verify();
    return errors ? 1 : 0;
  } catch (exception &e) {
    cerr << e.what() << "\n";
    return 1;
  }
}
