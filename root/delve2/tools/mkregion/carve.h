/* Partition by the brush skins. Each separator is passed through both of
 * its subtrees, giving exact shared polygons even when one neighbour has
 * many more cuts than the other. Flood only interfaces that pass air. */
#pragma once
#include "input.h"

// Score a sample of real face planes, rewarding shared planes and penalizing
// cuts.
Cut choose(const Cell &p) {
  double best = 1e30;
  Cut result{};
  for (size_t i = 0; i < p.size(); i += 1 + p.size() / 48) {
    Cut c = p[i].c;
    int balance = 0, split = 0, same = 0;
    for (auto &f : p)
      switch (classify(f.p, c)) {
      case 0:
        ++same;
        break;
      case 1:
        ++balance;
        break;
      case 2:
        --balance;
        break;
      default:
        ++split;
      }
    double cost =
        abs(balance) + 5 * split - 2 * same - area(p[i].p).len() * .00001;
    if (cost < best) {
      best = cost;
      result = c;
    }
  }
  return result;
}
// Partition surfaces, keeping their material even when only a sliver remains.
void partition(Cell &in, Cut c, Cell (&sub)[2], Cell &on) {
  for (auto &f : in) {
    int k = classify(f.p, c);
    if (!k)
      on.push_back(move(f));
    else if (k != 3)
      sub[k - 1].push_back(move(f));
    else
      for (int j = 0; j < 2; j++) {
        Panel h = f;
        h.p = clip(f.p, j ? c : c.flip());
        if (!h.p.empty())
          sub[j].push_back(move(h));
      }
  }
}
// A construction node holds a cap, or a leaf with its last containing brush.
struct Space {
  Cut cut;
  Loop cap;
  int child[2]{}, owner = NONE, type = LEAF_SOLID, parent = NONE, zone = NONE;
  Cell rock;
};
vector<Space> tree;
// Find the last operation at a sample away from a cutting plane.
int owner(V p) {
  for (int i = int(brushes.size()) - 1; i >= 0; i--) {
    auto &b = brushes[i];
    if (!b.box.contains(p))
      continue;
    bool in = true;
    for (auto &f : b.sides)
      if (f.c.dist(p) > eps * .1) {
        in = false;
        break;
      }
    if (in)
      return i;
  }
  return NONE;
}
// Empty and full leaves can be collapsed later for collision, independently of
// paint.
int carve(Cell volume, Cell skin, int depth = 0) {
  if (depth > 512 || tree.size() > 300000)
    fail("too many spatial cuts; move detail into pieces");
  int id = tree.size();
  tree.emplace_back();
  Loop pts = corners(volume);
  if (pts.empty())
    fail("partition lost a cell near cut " + to_string(id));
  while (!skin.empty()) {
    Cut c = choose(skin);
    Cell halves[2], sub[2], on;
    partition(skin, c, sub, on);
    if (on.empty())
      fail("unstable partition near " + where(center(pts)));
    Loop cap = bisect(volume, c, halves);
    if (cap.empty() || classify(pts, c) != 3) {
      skin = move(sub[sub[1].size() > sub[0].size()]);
      continue;
    }
    tree[id].cut = c;
    tree[id].cap = move(cap);
    for (int j = 0; j < 2; j++) {
      int child = carve(move(halves[j]), move(sub[j]), depth + 1);
      tree[id].child[j] = child;
    }
    return id;
  }
  auto &n = tree[id];
  n.parent = id;
  n.owner = owner(center(pts));
  if (n.owner != NONE)
    n.type = brushes[n.owner].type;
  if (n.type == LEAF_SOLID)
    n.rock = move(volume);
  return id;
}
// Locate a point in the unrounded construction tree.
int locate(V p) {
  int i = 0;
  while (!tree[i].cap.empty())
    i = tree[i].child[tree[i].cut.dist(p) < 0];
  return i;
}
// Union-find for cells connected without crossing a gate.
int group(int i) {
  while (tree[i].parent != i) {
    tree[i].parent = tree[tree[i].parent].parent;
    i = tree[i].parent;
  }
  return i;
}
// A boundary panel as seen from the leaf on its front.
struct Boundary {
  int id, other, gate;
  Panel f;
};
vector<Boundary> walls;
// An opening must cover the whole contact, otherwise air can pass around it.
int gateAt(const Loop &p, Cut c) {
  for (int i = 0; i < int(gates.size()); i++) {
    auto &f = gates[i].f;
    if (abs(c.n.dot(f.c.n)) < 1 - eps || abs(f.c.dist(p[0])) > eps)
      continue;
    bool all = true;
    for (auto e : edges(f.p, f.c.n))
      if (classify(p, e) & 1) {
        all = false;
        break;
      }
    if (all)
      return i;
  }
  return NONE;
}
// Material comes from whichever of the two winning brushes was applied later.
void contact(int a, int b, Cut c, Loop p) {
  if (area(p).len() < eps * eps)
    return;
  if (tree[a].type == LEAF_SOLID ||
      (tree[a].type == LEAF_WATER && tree[b].type == LEAF_OPEN)) {
    swap(a, b);
    reverse(p.begin(), p.end());
    c = c.flip();
  }
  auto &x = tree[a];
  auto &y = tree[b];
  if (x.type == LEAF_SOLID)
    return;
  if (y.type != LEAF_SOLID) {
    int g = gateAt(p, c);
    if (g != NONE) {
      Panel f;
      f.c = c;
      f.p = move(p);
      f.front = x.type;
      f.flags = FACE_PORTAL;
      walls.push_back({a, b, g, move(f)});
      return;
    }
    tree[group(a)].parent = group(b);
    if (x.type == y.type)
      return;
  }
  int id = max(x.owner, y.owner);
  if (id < 0)
    fail("unassigned boundary near " + where(center(p)));
  auto &faces = brushes[id].sides;
  Panel f;
  double best = 1e30;
  V m = center(p);
  for (auto &h : faces) {
    double e = abs(h.c.dist(m)) + 1 - abs(h.c.n.dot(c.n));
    if (e < best) {
      f = h;
      best = e;
    }
  }
  f.c = c;
  f.p = move(p);
  f.front = x.type;
  f.back = y.type;
  if (y.type == LEAF_WATER)
    f.flags |= FACE_WATER | FACE_BOTH;
  walls.push_back({a, b, NONE, move(f)});
}
// Recursively overlay two subdivisions of the same separator.
void neighbours(int a, int b, Cut c, const Loop &p) {
  if (p.empty())
    return;
  bool second = tree[a].cap.empty();
  if (second && tree[b].cap.empty()) {
    contact(a, b, c, p);
    return;
  }
  auto &n = tree[second ? b : a];
  int side = classify(p, n.cut);
  for (int j = 0; j < 2; j++)
    if (side & (1 << j))
      neighbours(second ? a : n.child[j], second ? n.child[j] : b, c,
                 side == 3 ? clip(p, j ? n.cut : n.cut.flip()) : p);
}
// Coalesce fragments only when their convex hull adds no uncovered area.
bool join(Panel &a, const Panel &b) {
  if (a.glass != b.glass || a.tex != b.tex || a.flags != b.flags ||
      a.shift != b.shift || a.front != b.front || a.back != b.back ||
      (a.c.n - b.c.n).len() > eps || abs(a.c.d - b.c.d) > eps ||
      (a.u - b.u).len() > eps || (a.v - b.v).len() > eps || a.u0 != b.u0 ||
      a.v0 != b.v0)
    return false;
  Box x, y;
  x.add(a.p);
  y.add(b.p);
  if (!x.meets(y))
    return false;
  Loop p = a.p;
  p.insert(p.end(), b.p.begin(), b.p.end());
  p = hull(p, a.c.n);
  if (p.empty() || p.size() > FACE_CORNERS ||
      abs(area(p).len() - area(a.p).len() - area(b.p).len()) > eps * .1)
    return false;
  a.p = move(p);
  return true;
}
// Neighbours exposed by a merge may have been visited already.
void mergePanels(Cell &v) {
  for (size_t i = 0; i < v.size(); i++)
    for (size_t j = i + 1; j < v.size();) {
      if (join(v[i], v[j])) {
        v[j] = move(v.back());
        v.pop_back();
        j = i + 1;
      } else
        j++;
    }
}
// Clip loose pieces against rock without introducing cuts into world geometry.
void expose(int i, Panel f, Cell &out) {
  if (f.p.empty())
    return;
  auto &n = tree[i];
  if (n.cap.empty()) {
    if (n.type != LEAF_SOLID)
      out.push_back(move(f));
    return;
  }
  int s = classify(f.p, n.cut);
  if (!s)
    s = n.cut.n.dot(f.c.n) > 0 ? 1 : 2;
  if (s != 3) {
    expose(n.child[s - 1], move(f), out);
    return;
  }
  Panel g = f;
  g.p = clip(f.p, n.cut);
  f.p = clip(f.p, n.cut.flip());
  expose(n.child[0], move(f), out);
  expose(n.child[1], move(g), out);
}
// Each opening may have several fragments and appears once in each owner's
// list.
struct Opening {
  int gate, other, twin;
  Panel f;
};
// Connected hollow zone accumulated during BSP carving, holding its output Zone, faces, openings, and pieces.
struct Room {
  Zone out{};
  Cell skin;
  vector<Opening> doors;
  vector<int> parts;
};
vector<Room> rooms;
// A zone lookup at feet height is biased upward across an exact floor.
int zoneAt(V p) { return tree[locate(p + V{0, 0, .002})].zone; }
// Compute connected components, then materialize their outward connections.
void connect() {
  Cell skin;
  for (auto &b : brushes)
    skin.insert(skin.end(), b.sides.begin(), b.sides.end());
  for (auto &g : gates)
    skin.push_back(g.f);
  carve(universe(), move(skin));
  for (auto &n : tree)
    if (!n.cap.empty())
      neighbours(n.child[0], n.child[1], n.cut, n.cap);
  map<int, int> ids;
  for (int i = 0; i < int(tree.size()); i++)
    if (tree[i].cap.empty() && tree[i].type != LEAF_SOLID) {
      int root = group(i);
      if (!ids.count(root)) {
        ids[root] = rooms.size();
        rooms.emplace_back();
        rooms.back().out.name = NONE;
      }
      tree[i].zone = ids[root];
    }
  if (rooms.empty())
    fail("expected open space; no surviving hollow");
  for (auto [p, id] : labels) {
    int z = zoneAt(p);
    if (z >= 0)
      rooms[z].out.name = id;
    else
      warn(0, "zone label in rock at " + where(p));
  }
  for (auto &t : things)
    t.zone =
        zoneAt(V{double(t.x), double(t.y), double(t.z)} * (1. / UNITS_PER_M));
  vector<map<pair<int, int>, Cell>> openings(gates.size());
  for (auto &w : walls) {
    int a = tree[w.id].zone, b = tree[w.other].zone;
    if (w.gate == NONE)
      rooms[a].skin.push_back(move(w.f));
    else if (a != b) {
      if (a > b) {
        swap(a, b);
        w.f.turn();
      }
      w.f.front = LEAF_OPEN;
      w.f.back = LEAF_SOLID;
      openings[w.gate][{a, b}].push_back(move(w.f));
    }
  }
  for (size_t i = 0; i < gates.size(); i++) {
    if (openings[i].empty())
      warn(gates[i].line, "portal does not close an opening at " +
                              where(center(gates[i].f.p)) + "; omitted");
    for (auto &[pair, fs] : openings[i]) {
      auto [a, b] = pair;
      mergePanels(fs);
      for (auto f : fs) {
        int x = rooms[a].doors.size(), y = rooms[b].doors.size();
        rooms[a].doors.push_back({int(i), b, y, f});
        f.turn();
        f.front = LEAF_OPEN;
        f.back = LEAF_SOLID;
        rooms[b].doors.push_back({int(i), a, x, f});
      }
    }
  }
  for (int i = 0; i < int(parts.size()); i++) {
    auto &a = parts[i];
    Cell fs;
    Box bounds;
    // A rising piece can reveal faces buried at rest. Keep its complete
    // skin, retaining the same bounds, collision and zone assignment.
    auto addFace = [&](Panel &f) {
      bounds.add(f.p);
      if (a.riseFrom > -worldLimit) {
        f.riseFrom = a.riseFrom;
        fs.push_back(f);
      } else
        expose(0, f, fs);
    };
    for (auto &b : a.bodies)
      for (auto &f : b.sides)
        addFace(f);
    for (auto &f : a.panels)
      addFace(f);
    mergePanels(fs);
    // Sorting after clipping and joining keeps the artist's solid order
    // (and hence collision) intact. A nearby corner often blocks a large
    // distant surface even when the centre of its panel is far away.
    if (a.nearFirst) {
      // Blends draw in their own pass, in the original relative order.
      auto distance = [&](const Panel &f) {
        double best = 1e30;
        if (!(f.flags & (FACE_ADD | FACE_WATER)))
          for (V v : f.p) {
            V d = v - a.eye;
            best = min(best, d.dot(d));
          }
        return best;
      };
      stable_sort(fs.begin(), fs.end(), [&](const Panel &x, const Panel &y) {
        return distance(x) < distance(y);
      });
    }
    a.panels = move(fs);
    int z = zoneAt((bounds.lo + bounds.hi) * .5);
    if (z < 0)
      z = zoneAt(a.origin);
    if (z < 0 && !a.panels.empty()) {
      auto &f = a.panels.front();
      z = tree[locate(center(f.p) + f.c.n * .003)].zone;
    }
    if (z < 0 || bounds.lo.x > bounds.hi.x) {
      warn(a.line, "empty piece or piece inside rock at " + where(a.origin) +
                       "; omitted");
      continue;
    }
    point(a.out.lo, bounds.lo);
    point(a.out.hi, bounds.hi);
    a.out.zone = z;
    rooms[z].parts.push_back(i);
  }
}
