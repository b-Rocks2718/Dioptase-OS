/* Bake sparse layers in linear light. Each pass reads an immutable previous
 * generation and writes disjoint faces. The final shoulder is applied to
 * their sum, with each style retaining its fraction of the result. */
#pragma once
#include "pictures.h"
#include <atomic>
#include <thread>

bool fast = false;
int workers = 1;
using Layers = map<int, vector<V>>;
vector<Layers> baked;
vector<Loop> points;
constexpr int hemisphereRays = 64;
constexpr double bias = .01;
// Process each face exactly once. The sequentially consistent counter hands
// out work only; joining the threads publishes all results before the next
// pass.
template <class F> void parallel(F fun) {
  atomic<int> next{0};
  vector<thread> pool;
  // A worker owns every sample in its assigned face.
  auto run = [&]() {
    for (int i; (i = next++) < int(faces.size());)
      if (faces[i].w)
        fun(i);
  };
  for (int i = 1; i < workers; i++)
    pool.emplace_back(run);
  run();
  for (auto &t : pool)
    t.join();
}
// Keep steady illumination and the three strongest varying sources.
void selectLayers(Layers &layers) {
  vector<pair<double, int>> active;
  for (auto &[style, layer] : layers)
    if (style != STYLE_STEADY) {
      double power = 0;
      for (V x : layer)
        power = max(power, peak(x));
      active.push_back({power, style});
    }
  sort(active.rbegin(), active.rend());
  for (size_t i = 0; i < active.size(); i++)
    if (i >= 3 || active[i].first <= 3. / 256)
      layers.erase(active[i].second);
}
// Invert both map axes on the face and pull occluded fringe samples inward.
void positions(int i) {
  auto &s = surfaces[i];
  auto &f = faces[i];
  V n = s.c.n, m = sheets[i].middle;
  auto &out = points[i];
  double det = s.u.cross(s.v).dot(n);
  V du = s.v.cross(n) * (1 / det), dv = n.cross(s.u) * (1 / det);
  for (int y = 0; y < f.h; y++)
    for (int x = 0; x < f.w; x++) {
      V p = m + du * ((f.s0 + x) * (1 << f.lux_shift) - s.u0 - s.u.dot(m)) +
            dv * ((f.t0 + y) * (1 << f.lux_shift) - s.v0 - s.v.dot(m));
      V off = n * bias;
      if (!sheets[i].inside(p) && (tree[locate(p + off)].type == LEAF_SOLID ||
                                   blocked(m + off, p + off))) {
        p = nearest(i, p);
        p = p + (m - p).unit() * min(bias, (m - p).len() * .5);
      }
      // Buried rows borrow the light just above the floor. Move the
      // sample after the normal bias so it cannot fall back into rock.
      p = p + off;
      if (s.riseFrom > -worldLimit)
        p.z = max(p.z, s.riseFrom + bias);
      out.push_back(p);
    }
}
// A stable orthogonal direction for a disk or hemisphere.
V tangent(V n) { return (abs(n.x) < .8 ? axes[0] : axes[1]).cross(n).unit(); }
// A disk of shadow samples subtends the physical size of the lamp.
V direct(const Lamp &l, V p, V normal) {
  V d = l.at - p;
  double r = d.len();
  if (r >= l.radius)
    return {};
  V dir = d.unit();
  double dot = dir.dot(normal);
  double power = (1 + dot) * .5;
  if (l.inner > l.outer)
    power *= clamp((-l.dir.dot(dir) - l.outer) / (l.inner - l.outer), 0., 1.);
  if (power <= 0)
    return {};
  // The normalization gives 1.3 intensity at two metres for an eight-metre
  // lamp.
  double fall = 1 - r / l.radius;
  power *= 1.3 * fall * fall * (5. / (.75 * .75)) / (1 + r * r);
  int count = fast || l.size <= 0 ? 1 : 7, lit = 0;
  V u = tangent(dir), v = u.cross(dir);
  for (int k = 0; k < count; k++) {
    double t = 2 * pi * k / 6;
    V target = k ? l.at + (u * cos(t) + v * sin(t)) * (.75 * l.size) : l.at;
    if (!blocked(p, target))
      lit++;
  }
  return l.rgb * (power * lit / count);
}
// Lamp candidates are culled against the entire net, including overhang.
void illuminate(int i) {
  positions(i);
  auto &s = surfaces[i];
  auto &ls = baked[i];
  auto &ps = points[i];
  Box box;
  box.add(ps);
  auto &base = ls[STYLE_STEADY];
  base.assign(ps.size(), ambient);
  if (s.flags & FACE_GLOW) {
    base.assign(ps.size(), V{1, 1, 1});
    return;
  }
  if (s.flags & FACE_SKY) {
    base.assign(ps.size(), sky);
    return;
  }
  if (peak(sunColor) > 0 && s.c.n.dot(sun) > 0)
    for (size_t j = 0; j < ps.size(); j++) {
      Ray r(ps[j], sun, worldLimit * 4);
      trace(r);
      if (r.id >= 0 && (surfaces[r.id].flags & FACE_SKY))
        base[j] = base[j] + sunColor * s.c.n.dot(sun);
    }
  for (auto &l : lamps)
    if (box.contains(l.at, l.radius)) {
      for (size_t j = 0; j < ps.size(); j++) {
        V e = direct(l, ps[j], s.c.n);
        if (peak(e) <= 0)
          continue;
        auto &layer = ls[l.style];
        if (layer.empty())
          layer.resize(ps.size());
        layer[j] = layer[j] + e;
      }
    }
  selectLayers(ls);
}
// Cosine-weighted Fibonacci hemisphere. One pass transfers only the preceding
// order of reflection, so direct light and emission are counted exactly once.
void reflectLight(int i, const vector<Layers> &source, Layers &out,
                  bool first) {
  auto &s = surfaces[i];
  if (s.flags & (FACE_SKY | FACE_GLOW))
    return;
  V n = s.c.n, u = tangent(n), v = n.cross(u);
  auto &ps = points[i];
  for (int k = 0; k < hemisphereRays; k++) {
    double a = (k + .5) / hemisphereRays, t = k * pi * (3 - sqrt(5.));
    V dir = (u * cos(t) + v * sin(t)) * sqrt(a) + n * sqrt(1 - a);
    for (size_t j = 0; j < ps.size(); j++) {
      Ray ray(ps[j], dir, worldLimit * 4);
      trace(ray);
      if (ray.id < 0)
        continue;
      auto &h = surfaces[ray.id];
      auto &paint = paints[h.tex];
      // A style allocates a layer only on its first nonzero contribution.
      auto add = [&](int style, V value) {
        if (peak(value) <= 0)
          return;
        auto &layer = out[style];
        if (layer.empty())
          layer.resize(ps.size());
        layer[j] = layer[j] + value * (1. / hemisphereRays);
      };
      if (h.flags & FACE_SKY) {
        if (first)
          add(STYLE_STEADY, sky);
        continue;
      }
      if (first)
        add(STYLE_STEADY, paint.glow);
      for (auto &[style, layer] : source[ray.id])
        add(style, tint(paint.color, sample(ray.id, ray.hit(), layer)));
    }
  }
  selectLayers(out);
}
// Linear through 1.0, then approach the nine-bit ceiling with continuous slope.
double shoulder(double x) { return x <= 1 ? 1 : (2 - 1 / x) / x; }
// Store R,G,B with a guard bit before each channel.
int pack(V c) {
  // Round in the same units as the game's neutral light.
  auto channel = [](double x) { return clamp(int(round(x * 256)), 0, 511); };
  return (channel(c.x) << 1) | (channel(c.y) << 11) | (channel(c.z) << 21);
}
// Resolve two reflections, compress the dynamic range and serialize by face.
void bake() {
  prepareTrace();
  points.resize(faces.size());
  baked.resize(faces.size());
  for (auto &l : lamps)
    if (tree[locate(l.at)].type == LEAF_SOLID)
      warn(l.line, "lamp in rock at " + where(l.at));
  for (int i : order)
    if (abs(surfaces[i].u.cross(surfaces[i].v).dot(surfaces[i].c.n)) < eps)
      fail("singular texture mapping at " + where(sheets[i].middle));
  parallel(illuminate);
  if (!fast) {
    vector<Layers> previous;
    for (int pass = 0; pass < 2; pass++) {
      vector<Layers> next(faces.size());
      // No face can observe a partial update from another thread.
      parallel([&](int i) {
        reflectLight(i, pass ? previous : baked, next[i], !pass);
      });
      for (int i : order)
        for (auto &[style, layer] : next[i]) {
          auto &dest = baked[i][style];
          if (dest.empty())
            dest.resize(layer.size());
          for (size_t j = 0; j < layer.size(); j++)
            dest[j] = dest[j] + layer[j];
        }
      previous = move(next);
    }
  }
  for (int i = 0; i < int(faces.size()); i++) {
    auto &f = faces[i];
    if (!f.w)
      continue;
    auto &ls = baked[i];
    selectLayers(ls);
    f.lux = luxels.size();
    for (int j = 0; j < f.w * f.h; j++) {
      V sum;
      for (auto &[style, l] : ls)
        sum = sum + l[j];
      V scale{shoulder(sum.x), shoulder(sum.y), shoulder(sum.z)};
      for (auto &[style, l] : ls)
        l[j] = tint(l[j], scale);
    }
    int k = 0;
    for (auto &[style, l] : ls) {
      f.style[k++] = style;
      for (V c : l)
        luxels.push_back(pack(c));
    }
  }
}
// A reference pinhole camera. Yaw is counter-clockwise from east, pitch up.
struct View {
  V eye;
  double yaw, pitch;
  string path;
};
// Evaluate a reference pixel with all styles lit at full strength.
V pixel(V p, V dir, int depth = 0) {
  Ray ray(p, dir, worldLimit * 4, true);
  trace(ray);
  if (ray.id < 0)
    return sky;
  int i = ray.id;
  auto &f = surfaces[i];
  if (f.flags & FACE_SKY)
    return sky;
  V l;
  for (auto &[style, layer] : baked[i])
    l = l + sample(i, ray.hit(), layer);
  V albedo;
  if (!artwork::texel(f, ray.hit(), ray.t, l, albedo) && depth < 6)
    return pixel(ray.hit() + dir * .0001, dir, depth + 1);
  V color = tint(l, albedo);
  if (depth < 6 && (f.flags & (FACE_WATER | FACE_ADD))) {
    V behind = pixel(ray.hit() + dir * .0001, dir, depth + 1);
    return (f.flags & FACE_ADD) ? behind + color : behind * .55 + color * .45;
  }
  return color;
}
// Positive camera right is south when looking east.
void look(const View &v) {
  ofstream out(v.path, ios::binary);
  out << "P6\n320 240\n255\n";
  double yaw = v.yaw * pi / 180, pitch = v.pitch * pi / 180;
  V right{sin(yaw), -cos(yaw), 0},
      forward{cos(yaw) * cos(pitch), sin(yaw) * cos(pitch), sin(pitch)},
      up = right.cross(forward);
  for (int y = 0; y < 240; y++)
    for (int x = 0; x < 320; x++) {
      V c = pixel(
          v.eye,
          (forward * 190 + right * (x - 159.5) + up * (119.5 - y)).unit());
      for (int j = 0; j < 3; j++)
        out.put(char(clamp(int(round(255 * c[j])), 0, 255)));
    }
  if (!out)
    fail("cannot write view " + v.path);
}
