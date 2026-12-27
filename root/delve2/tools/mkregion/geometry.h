/* Convex clipping in metres. The working epsilon is well below one stored
 * unit. We round only on export, so two halves share the same intersection. */
#pragma once
#include "../../region.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <vector>
using namespace std;

constexpr double eps = 1e-7, pi = 3.141592653589793;
constexpr double worldLimit = REGION_REACH / double(UNITS_PER_M);
constexpr double q14 = 1 << 14;
int warnings;
string file;
// Stop before writing a partial or unrepresentable region.
[[noreturn]] void fail(string msg) { throw runtime_error(file + ": " + msg); }
// Keep the source location even for diagnostics discovered during carving.
void warn(int line, string msg) {
  cerr << file << ":" << line << ": warning: " << msg << "\n";
  ++warnings;
}
// A triple in world space, or a linear RGB colour.
struct V {
  double x = 0, y = 0, z = 0;
  // Components in file order.
  double operator[](int i) const { return i == 0 ? x : i == 1 ? y : z; }
  // Translate a point or accumulate light.
  V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
  // Displacement from b.
  V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
  // Scale all components together.
  V operator*(double s) const { return {x * s, y * s, z * s}; }
  // Dot product, also used for texture coordinates.
  double dot(V b) const { return x * b.x + y * b.y + z * b.z; }
  // Right-handed normal.
  V cross(V b) const {
    return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
  }
  // Euclidean length.
  double len() const { return sqrt(dot(*this)); }
  // Zero stays zero so degenerate input can be diagnosed by its caller.
  V unit() const {
    double s = len();
    return s > 1e-12 ? *this * (1 / s) : V{};
  }
};
const V axes[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
using Loop = vector<V>;
// The average lies inside any nonempty convex loop.
V center(const Loop &p) {
  V c;
  for (V v : p)
    c = c + v;
  return c * (1. / p.size());
}
// Twice the oriented area, pointing towards the viewer for clockwise loops.
V area(const Loop &p) {
  V a;
  for (size_t i = 2; i < p.size(); i++)
    a = a + (p[i] - p[0]).cross(p[i - 1] - p[0]);
  return a;
}
// Axis-aligned bounds, initially empty.
struct Box {
  V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
  // Include one more point.
  void grow(V p) {
    lo = {min(lo.x, p.x), min(lo.y, p.y), min(lo.z, p.z)};
    hi = {max(hi.x, p.x), max(hi.y, p.y), max(hi.z, p.z)};
  }
  // Include all corners.
  void add(const Loop &p) {
    for (auto v : p)
      grow(v);
  }
  // Inclusive to keep coplanar neighbours.
  bool meets(Box b, double margin = eps) const {
    for (int i = 0; i < 3; i++)
      if (lo[i] > b.hi[i] + margin || hi[i] < b.lo[i] - margin)
        return false;
    return true;
  }
  // Test the expanded box, including its boundary.
  bool contains(V v, double m = eps) const {
    Box b{v, v};
    return meets(b, m);
  }
};
// Oriented half-space with the interior on the negative side.
struct Cut {
  V n;
  double d = 0;
  // Positive distances point out of a body.
  double dist(V v) const { return n.dot(v) - d; }
  // The same plane looking the other way.
  Cut flip() const { return {n * (-1), -d}; }
};
// Bits 1 and 2 denote vertices strictly in front and behind respectively.
int classify(const Loop &p, Cut c) {
  int s = 0;
  for (V v : p) {
    double d = c.dist(v);
    s |= d > eps ? 1 : d < -eps ? 2 : 0;
    if (s == 3)
      break;
  }
  return s;
}
// Keep the back half. Include the boundary in both halves without duplicates.
Loop clip(const Loop &p, Cut c) {
  Loop out;
  if (p.empty())
    return out;
  V a = p.back();
  double x = c.dist(a);
  for (V b : p) {
    double y = c.dist(b);
    if ((x > eps && y < -eps) || (x < -eps && y > eps))
      out.push_back(a + (b - a) * (x / (x - y)));
    if (y <= eps)
      out.push_back(b);
    a = b;
    x = y;
  }
  if (out.size() < 3 || area(out).len() < eps * eps)
    out.clear();
  return out;
}
// In-plane half-spaces of a clockwise polygon.
vector<Cut> edges(const Loop &p, V n) {
  vector<Cut> out;
  V a = p.back();
  for (V b : p) {
    V v = n.cross(b - a).unit();
    if (v.len() > 0)
      out.push_back({v, v.dot(a)});
    a = b;
  }
  return out;
}
// Planar monotone chain. Adjacent faces approach an intersection from
// different directions. Sort into fine bins before removing duplicate corners
// so roundoff cannot interleave the ends of a nearly vertical edge.
Loop hull(Loop p, V n) {
  V u = (abs(n.x) < .8 ? axes[0] : axes[1]).cross(n).unit(), v = u.cross(n);
  // Stable lexicographic order in a frame whose positive winding faces n.
  // Keep the original coordinates for clipping.
  auto key = [&](V x) {
    return make_pair(llround(x.dot(u) / eps), llround(x.dot(v) / eps));
  };
  // Order projected points by column and then row.
  sort(p.begin(), p.end(), [&](V a, V b) { return key(a) < key(b); });
  // Collapse numerical copies before the orientation tests.
  p.erase(unique(p.begin(), p.end(),
                 [&](V a, V b) { return (a - b).len() <= eps; }),
          p.end());
  Loop h;
  for (int pass = 0; pass < 2; pass++) {
    size_t base = h.size();
    for (V a : p) {
      while (h.size() >= base + 2) {
        V b = h.back(), e = b - h[h.size() - 2];
        if ((a - b).cross(e).dot(n) > eps * e.len())
          break;
        h.pop_back();
      }
      h.push_back(a);
    }
    if (!h.empty())
      h.pop_back();
    reverse(p.begin(), p.end());
  }
  if (h.size() < 3)
    h.clear();
  return h;
}
// A side carries its drawing attributes through every split.
struct Panel {
  Cut c;
  Loop p;
  int tex = -1, flags = 0, shift = 5;
  bool glass = false;
  double riseFrom = -worldLimit; // Local lighting floor in world metres at rest.
  V u, v;
  double u0 = 0, v0 = 0;
  int front = LEAF_OPEN, back = LEAF_SOLID;
  // Reorient winding and half-spaces together.
  void turn() {
    c = c.flip();
    reverse(p.begin(), p.end());
    swap(front, back);
  }
};
using Cell = vector<Panel>;
// All corners of a convex volume, repeated once per adjacent side.
Loop corners(const Cell &b) {
  Loop p;
  for (auto &f : b)
    p.insert(p.end(), f.p.begin(), f.p.end());
  return p;
}
// Make a finite support polygon large enough for the region cube.
Loop sheet(Cut c) {
  V x = c.n * c.d,
    u = (abs(c.n.x) < .8 ? axes[0] : axes[1]).cross(c.n).unit() *
        (worldLimit * 3),
    v = u.cross(c.n);
  return {x - u - v, x + u - v, x + u + v, x - u + v};
}
// Intersect each supporting plane with every other half-space.
Cell body(Cell sides) {
  Cell out;
  for (size_t i = 0; i < sides.size(); i++) {
    Panel f = sides[i];
    f.p = sheet(f.c);
    for (size_t j = 0; j < sides.size() && !f.p.empty(); j++)
      if (i != j) {
        if (classify(f.p, sides[j].c) == 0 && i > j) {
          f.p.clear();
          break;
        }
        f.p = clip(f.p, sides[j].c);
      }
    if (!f.p.empty())
      out.push_back(move(f));
  }
  return out;
}
// Bound the initial solid world at the limits of the format.
Cell universe() {
  Cell b;
  for (V v : axes)
    for (int s : {-1, 1}) {
      Panel f;
      f.c = {v * s, worldLimit};
      b.push_back(f);
    }
  return body(b);
}
// Split a convex cell, returning its common boundary as well.
Loop bisect(const Cell &b, Cut c, Cell (&halves)[2]) {
  Loop cap;
  for (auto &f : b) {
    int s = classify(f.p, c);
    for (int k = 0; k < 2; k++)
      if (s & (1 << k)) {
        Panel g = f;
        if (s == 3)
          g.p = clip(f.p, k ? c : c.flip());
        if (!k)
          for (V v : g.p)
            if (abs(c.dist(v)) <= eps * 2)
              cap.push_back(v);
        if (!g.p.empty())
          halves[k].push_back(move(g));
      }
  }
  cap = hull(cap, c.n);
  if (!cap.empty()) {
    Panel f;
    f.c = c;
    f.p = cap;
    halves[1].push_back(f);
    f.turn();
    halves[0].push_back(f);
  }
  return cap;
}
