/* Build the game trees from merged boundaries, separate from the carving
 * partition. A missing child inherits the medium on that side of its wall. */
#pragma once
#include "carve.h"
RegionHeader header{};
vector<Plane> planes;
vector<Vert> verts;
vector<unsigned short> indices, sides, grid;
vector<int> cells, luxels;
vector<TexMap> maps;
vector<Face> faces;
vector<Panel> surfaces;
vector<Node> nodes;
vector<Zone> zones;
vector<Portal> portals;
vector<Piece> pieces;
vector<Solid> solids;
vector<Nav> nav;
vector<NavLink> links;
map<array<int, 4>, int> planeIds;
map<array<short, 3>, int> vertIds;
map<array<int, 8>, int> mapIds;
// Canonicalize opposite half-spaces, preferring positive axial normals.
int plane(Cut c) {
  V n = c.n * q14;
  int a = lround(n.x), b = lround(n.y), z = lround(n.z),
      d = lround(c.d * UNITS_PER_M * q14);
  bool back = (a ? a : b ? b : z) < 0;
  if (back) {
    a = -a;
    b = -b;
    z = -z;
    d = -d;
  }
  auto [it, added] = planeIds.emplace(array<int, 4>{a, b, z, d}, planes.size());
  if (added) {
    if (planes.size() >= SIDE_BACK)
      fail("too many distinct planes");
    planes.push_back({short(a), short(b), short(z),
                      short(b == 0 && z == 0   ? 0
                            : a == 0 && z == 0 ? 1
                            : a == 0 && b == 0 ? 2
                                               : 3),
                      d});
  }
  return it->second | (back ? SIDE_BACK : 0);
}
// De-duplicate rounded neighbours, including the closing edge.
int polygon(const Loop &original, V normal) {
  // Quantization can invert a very thin triangle or indent an edge.
  // Recompute the winding on the integer lattice, keeping shared points.
  Loop rounded;
  for (V v : original)
    rounded.push_back({round(v.x * UNITS_PER_M), round(v.y * UNITS_PER_M),
                       round(v.z * UNITS_PER_M)});
  Loop p = hull(move(rounded), normal);
  for (V &v : p)
    v = v * (1. / UNITS_PER_M);

  size_t start = indices.size();
  for (V v : p) {
    array<short, 3> key;
    point(key.data(), v);
    auto [it, added] = vertIds.emplace(key, verts.size());
    if (added) {
      if (verts.size() >= 65536)
        fail("too many distinct corners");
      verts.push_back({key[0], key[1], key[2], 0});
    }
    if (indices.size() == start || indices.back() != it->second)
      indices.push_back(it->second);
  }
  if (indices.size() > start + 1 && indices[start] == indices.back())
    indices.pop_back();
  if (indices.size() < start + 3) {
    indices.resize(start);
    return 0;
  }
  return indices.size() - start;
}
// Share maps by their exact representation in the file.
int mapping(Panel &f) {
  array<int, 8> k{};
  for (int i = 0; i < 3; i++) {
    k[i] = narrow(f.u[i] * q14 / 64, "texture u");
    k[i + 3] = narrow(f.v[i] * q14 / 64, "texture v");
  }
  if (max(abs(f.u0), abs(f.v0)) > 8e6)
    fail("texture offset out of range");
  k[6] = lround(f.u0 * 256);
  k[7] = lround(f.v0 * 256);
  auto [it, added] = mapIds.emplace(k, maps.size());
  if (added)
    maps.push_back({short(k[0]), short(k[1]), short(k[2]), short(k[3]),
                    short(k[4]), short(k[5]), k[6], k[7]});
  f.u = V{double(k[0]), double(k[1]), double(k[2])} * (64 / q14);
  f.v = V{double(k[3]), double(k[4]), double(k[5])} * (64 / q14);
  f.u0 = k[6] / 256.;
  f.v0 = k[7] / 256.;
  return it->second;
}
// Split only where a stored corner count, reach or light net would overflow.
void emit(Panel f) {
  if (f.tex < 0 || f.p.size() < 3)
    return;
  Face a{};
  a.tex = narrow(f.tex, "texture");
  a.flags = f.flags;
  a.lux = a.map = NONE;
  fill(begin(a.style), end(a.style), STYLE_NONE);
  Box b;
  b.add(f.p);
  V m = (b.lo + b.hi) * .5, span = b.hi - b.lo;
  double radius = 0;
  for (V v : f.p)
    radius = max(radius, (v - m).len());
  if (f.p.size() > FACE_CORNERS || radius > 127) {
    int k = span.x > span.y ? 0 : 1;
    if (span.z > span[k])
      k = 2;
    Cut c{axes[k], m[k]};
    Panel g = f;
    g.p = clip(f.p, c);
    f.p = clip(f.p, c.flip());
    emit(move(f));
    emit(move(g));
    return;
  }
  if (!(f.flags & FACE_PORTAL)) {
    a.map = narrow(mapping(f), "texture map");
    a.lux_shift = f.shift;
    for (int i = 0; i < 2; i++) {
      V axis = i ? f.v : f.u;
      double off = i ? f.v0 : f.u0, lo = 1e30, hi = -1e30;
      for (V v : f.p) {
        double t = (axis.dot(v) + off) / (1 << f.shift);
        lo = min(lo, t);
        hi = max(hi, t);
      }
      int start = floor(lo + eps), stop = ceil(hi - eps);
      // The renderer touches every sample on a visible face.
      constexpr int maxNet = 33;
      stop = max(start + 1, stop);
      if (stop - start >= maxNet) {
        Cut c{axis.unit(),
              ((floor((start + stop) * .5) * (1 << f.shift)) - off) /
                  axis.len()};
        Panel g = f;
        g.p = clip(f.p, c);
        f.p = clip(f.p, c.flip());
        emit(move(f));
        emit(move(g));
        return;
      }
      if (i) {
        a.t0 = narrow(start, "light t");
        a.h = stop - start + 1;
      } else {
        a.s0 = narrow(start, "light s");
        a.w = stop - start + 1;
      }
    }
  }
  a.first = indices.size();
  a.count = polygon(f.p, f.c.n);
  if (!a.count)
    return;
  int id = plane(f.c);
  a.plane = id & ~SIDE_BACK;
  a.back = !!(id & SIDE_BACK);
  a.cx = narrow(m.x * UNITS_PER_M);
  a.cy = narrow(m.y * UNITS_PER_M);
  a.cz = narrow(m.z * UNITS_PER_M);
  a.reach = narrow(ceil(radius * UNITS_PER_M) + 2, "face reach");
  faces.push_back(a);
  surfaces.push_back(move(f));
}
// Rebuild after merging. Opposite plane encoding swaps the children, not the
// faces.
int buildTree(Cell fs, int depth = 0) {
  if (depth > 512 || nodes.size() >= 32768)
    fail("zone BSP too large; put detail in pieces");
  Box b;
  for (auto &f : fs)
    b.add(f.p);
  Cut c = choose(fs);
  Cell sub[2], on;
  partition(fs, c, sub, on);
  if (on.empty())
    fail("no supporting face for zone cut");
  int id = nodes.size();
  nodes.emplace_back();
  Node n{};
  int key = plane(c);
  n.plane = key & ~SIDE_BACK;
  point(n.lo, b.lo);
  point(n.hi, b.hi);
  n.face = faces.size();
  Panel &first = on[0];
  int front = first.front, back = first.back;
  for (auto &f : on)
    emit(move(f));
  n.nface = int(faces.size()) - n.face;
  for (int j = 0; j < 2; j++)
    n.child[j ^ !!(key & SIDE_BACK)] = sub[j].empty()
                                           ? -1 - (j ? back : front)
                                           : buildTree(move(sub[j]), depth + 1);
  nodes[id] = n;
  return id;
}
// Lay out consecutive groups, reserving all portal numbers before emitting
// twins.
void drawGeometry() {
  int base = 0;
  for (auto &r : rooms) {
    r.out.portal = base;
    r.out.nportal = r.doors.size();
    base += r.out.nportal;
  }
  Box world;
  for (auto &r : rooms) {
    auto &z = r.out;
    for (auto &d : r.doors) {
      auto &g = gates[d.gate];
      auto &f = d.f;
      Portal a{};
      a.zone = d.other;
      a.twin = rooms[d.other].out.portal + d.twin;
      a.first = indices.size();
      a.count = polygon(f.p, f.c.n);
      if (!a.count)
        fail("portal smaller than a stored unit at " + where(center(f.p)));
      int key = plane(f.c);
      a.plane = key & ~SIDE_BACK;
      a.back = !!(key & SIDE_BACK);
      a.door = g.door;
      a.name = g.name;
      Box b;
      b.add(f.p);
      point(a.lo, b.lo);
      point(a.hi, b.hi);
      f.tex = portals.size();
      portals.push_back(a);
      r.skin.push_back(f);
    }
    mergePanels(r.skin);
    // The aperture faces close the zone. The internal water interface
    // contributes twice with opposite signs. Check before vertex rounding.
    V residual;
    for (auto &f : r.skin)
      if (f.back == LEAF_SOLID)
        residual = residual + area(f.p);
    if (residual.len() > 1e-5)
      warn(0, "unclosed zone " + to_string(zones.size()) +
                  " before rounding, area residual " +
                  to_string(residual.len() / 2) + " m2");
    if (r.skin.empty())
      fail("zone without a closed surface");
    Box b;
    for (auto &f : r.skin)
      b.add(f.p);
    point(z.lo, b.lo);
    point(z.hi, b.hi);
    world.grow(b.lo);
    world.grow(b.hi);
    int first = faces.size();
    z.root = buildTree(move(r.skin));
    int count = int(faces.size()) - first;
    z.piece = pieces.size();
    z.npiece = r.parts.size();
    for (int i : r.parts) {
      auto &a = parts[i];
      a.out.face = faces.size();
      for (auto &f : a.panels)
        emit(move(f));
      a.out.nface = int(faces.size()) - a.out.face;
      pieces.push_back(a.out);
    }
    cout << "zone " << zones.size() << " "
         << (z.name == NONE ? "-" : names.data() + z.name) << " " << count
         << " faces, " << faces.size() - first - count << " piece faces\n";
    zones.push_back(z);
  }
  for (int i = 0; i < 3; i++) {
    header.lo[i] = lround(world.lo[i] * UNITS_PER_M);
    header.hi[i] = lround(world.hi[i] * UNITS_PER_M);
  }
}
// Append one lump with word alignment, even for byte and half-word arrays.
template <class T> int lump(vector<char> &data, const vector<T> &v) {
  int at = data.size();
  data.resize((data.size() + v.size() * sizeof(T) + 3) & ~size_t(3));
  if (!v.empty())
    memcpy(data.data() + at, v.data(), v.size() * sizeof(T));
  return at;
}
// The shared header is the layout contract; refuse incompatible development
// hosts.
void save(const string &path) {
  static_assert(sizeof(Plane) == 12 && sizeof(Face) == 36 &&
                sizeof(Vert) == 8 && sizeof(Node) == 28 && sizeof(Piece) == 52);
  int one = 1;
  if (*reinterpret_cast<char *>(&one) != 1)
    fail("requires a little endian development host");
  vector<char> data(sizeof(header));
  auto &h = header;
  h.magic = REGION_MAGIC;
  h.version = REGION_VERSION;
  h.nplane = planes.size();
  h.nvert = verts.size();
  h.nindex = indices.size();
  h.nmap = maps.size();
  h.nface = faces.size();
  h.nnode = nodes.size();
  h.nzone = zones.size();
  h.nportal = portals.size();
  h.npiece = pieces.size();
  h.nluxel = luxels.size();
  h.nsolid = solids.size();
  h.nside = sides.size();
  h.ngrid = grid.size();
  h.nlight = lights.size();
  h.nthing = things.size();
  h.nnav = nav.size();
  h.nlink = links.size();
  h.nname = names.size();
  h.ntex = textures.size();
  h.at_planes = lump(data, planes);
  h.at_verts = lump(data, verts);
  h.at_index = lump(data, indices);
  h.at_maps = lump(data, maps);
  h.at_faces = lump(data, faces);
  h.at_nodes = lump(data, nodes);
  h.at_zones = lump(data, zones);
  h.at_portals = lump(data, portals);
  h.at_pieces = lump(data, pieces);
  h.at_luxels = lump(data, luxels);
  h.at_solids = lump(data, solids);
  h.at_sides = lump(data, sides);
  h.at_cells = lump(data, cells);
  h.at_grid = lump(data, grid);
  h.at_lights = lump(data, lights);
  h.at_things = lump(data, things);
  h.at_nav = lump(data, nav);
  h.at_links = lump(data, links);
  h.at_names = lump(data, names);
  h.at_tex = lump(data, textures);
  h.bytes = data.size();
  memcpy(data.data(), &h, sizeof(h));
  ofstream out(path, ios::binary);
  out.write(data.data(), data.size());
  out.close();
  if (!out)
    fail("cannot write " + path);
}
