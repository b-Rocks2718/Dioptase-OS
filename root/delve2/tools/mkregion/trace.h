/* A read-only bounding volume hierarchy for baking and reference views.
 * Leaves contain whole convex faces, preserving the very same texture frame
 * used by the game. Portals are always open to light. */
#pragma once
#include "collision.h"
// Componentwise product in linear RGB.
V tint(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
// Peak channel determines whether a style is perceptible.
double peak(V a) { return max({a.x, a.y, a.z}); }
// Intersection with a face, optionally limited to the distance of a lamp.
struct Ray {
  V p, v, inv;
  double t;
  int id = NONE;
  bool view;
  // Reciprocal directions allow the same slab test on every node.
  Ray(V p, V v, double t, bool view = false) : p(p), v(v), t(t), view(view) {
    inv = {1 / (v.x == 0 ? 1e-25 : v.x), 1 / (v.y == 0 ? 1e-25 : v.y),
           1 / (v.z == 0 ? 1e-25 : v.z)};
  }
  // World position of the nearest hit.
  V hit() const { return p + v * t; }
  // Return entry distance, or a sentinel if the ray misses the box.
  double enter(const Box &box) const {
    V a = tint(box.lo - p, inv), b = tint(box.hi - p, inv);
    double start = max({min(a.x, b.x), min(a.y, b.y), min(a.z, b.z), 0.});
    double end = min({max(a.x, b.x), max(a.y, b.y), max(a.z, b.z), t});
    return start <= end ? start : 1e30;
  }
};
// Half-space tests shared by the tracer and light-net position correction.
struct Sheet {
  Box box;
  vector<Cut> edge;
  V middle;
  bool shadow = true, visible = true;
  // All edges face out of the polygon.
  bool inside(V p) const {
    for (auto &c : edge)
      if (c.dist(p) > eps)
        return false;
    return true;
  }
};
vector<Sheet> sheets;
// Binary tree with contiguous runs of face numbers at leaves.
struct Cluster {
  Box box;
  int begin, end, left = NONE, right = NONE;
};
vector<Cluster> clusters;
vector<int> order;
// Median splits avoid pathological trees on a long corridor of lights.
int cluster(int begin, int end) {
  Cluster node{};
  node.begin = begin;
  node.end = end;
  int id = clusters.size();
  clusters.emplace_back();
  Box centers;
  for (int i = begin; i < end; i++) {
    auto &s = sheets[order[i]];
    node.box.grow(s.box.lo);
    node.box.grow(s.box.hi);
    centers.grow(s.middle);
  }
  V fuzz{eps, eps, eps};
  node.box.lo = node.box.lo - fuzz;
  node.box.hi = node.box.hi + fuzz;
  if (end - begin > 5) {
    V size = centers.hi - centers.lo;
    int k = size.x > size.y ? 0 : 1;
    if (size.z > size[k])
      k = 2;
    int m = (begin + end) / 2;
    // Sort by face centre on the widest axis.
    nth_element(order.begin() + begin, order.begin() + m, order.begin() + end,
                [k](int a, int b) {
                  return sheets[a].middle[k] < sheets[b].middle[k];
                });
    node.left = cluster(begin, m);
    node.right = cluster(m, end);
  }
  clusters[id] = node;
  return id;
}
// Moving pieces appear in views but cannot cast permanent shadows.
void prepareTrace() {
  sheets.resize(faces.size());
  for (int i = 0; i < int(faces.size()); i++) {
    auto &f = surfaces[i];
    if (f.flags & FACE_PORTAL)
      continue;
    auto &s = sheets[i];
    s.middle = center(f.p);
    s.box.add(f.p);
    s.edge = edges(f.p, f.c.n);
    s.shadow = !f.glass && !(f.flags & (FACE_WATER | FACE_ADD | FACE_CLEAR));
    order.push_back(i);
  }
  for (auto &p : pieces)
    for (int i = p.face; i < p.face + p.nface; i++) {
      if (p.flags)
        sheets[i].shadow = false;
      if (p.flags & PIECE_HIDDEN)
        sheets[i].visible = false;
    }
  cluster(0, order.size());
}
// Traverse the near child first so a hit shortens the test for the other child.
void trace(Ray &r, int id = 0) {
  auto &node = clusters[id];
  if (node.left != NONE) {
    int a = node.left, b = node.right;
    double x = r.enter(clusters[a].box), y = r.enter(clusters[b].box);
    if (x > y) {
      swap(x, y);
      swap(a, b);
    }
    if (x < r.t)
      trace(r, a);
    if (y < r.t)
      trace(r, b);
    return;
  }
  for (int k = node.begin; k < node.end; k++) {
    int i = order[k];
    auto &s = sheets[i];
    auto &f = surfaces[i];
    if (!(r.view ? s.visible : s.shadow))
      continue;
    double dot = f.c.n.dot(r.v);
    if (abs(dot) < 1e-10 || (r.view && dot >= 0 && !(f.flags & FACE_BOTH)))
      continue;
    double d = -f.c.dist(r.p) / dot;
    if (d > eps && d < r.t && s.inside(r.p + r.v * d)) {
      r.id = i;
      r.t = d;
    }
  }
}
// Test a finite segment, excluding the destination itself.
bool blocked(V p, V goal) {
  V d = goal - p;
  Ray ray(p, d.unit(), d.len() - eps);
  trace(ray);
  return ray.id >= 0;
}
// Closest point in a convex sheet to a coplanar sample.
V nearest(int i, V p) {
  if (sheets[i].inside(p))
    return p;
  auto &f = surfaces[i];
  V a = f.p.back(), best = a;
  double dist = 1e30;
  for (V b : f.p) {
    V e = b - a;
    V q = a + e * clamp(e.dot(p - a) / max(e.dot(e), 1e-20), 0., 1.);
    double d = (q - p).len();
    if (d < dist) {
      best = q;
      dist = d;
    }
    a = b;
  }
  return best;
}
// Interpolate between the four neighbours of a texture-space point.
V sample(int i, V p, const vector<V> &layer) {
  auto &f = faces[i];
  auto &s = surfaces[i];
  double step = 1 << f.lux_shift;
  double u = clamp((s.u.dot(p) + s.u0) / step - f.s0, 0., double(f.w - 1));
  double v = clamp((s.v.dot(p) + s.v0) / step - f.t0, 0., double(f.h - 1));
  int x = min(int(u), f.w - 2), y = min(int(v), f.h - 2), a = y * f.w + x;
  u -= x;
  v -= y;
  return (layer[a] * (1 - u) + layer[a + 1] * u) * (1 - v) +
         (layer[a + f.w] * (1 - u) + layer[a + f.w + 1] * u) * v;
}
