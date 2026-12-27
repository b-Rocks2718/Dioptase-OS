/* One pass over the builder's text. Keep source lines for bad geometry and
 * diagnostics that depend on the finished partition. */
#pragma once
#include "geometry.h"

// An ordered operation, or a convex component of a piece.
struct Brush {
  Cell sides;
  int type = LEAF_SOLID, flags = 0, line = 0;
  Box box;
};
// A collection with a common transform, possibly just a painted sheet.
struct Part {
  Piece out{};
  vector<Brush> bodies;
  Cell panels;
  double riseFrom = -worldLimit;
  bool nearFirst = false;
  V eye;
  V origin;
  int line;
};
// An authored opening; the two owners are discovered after flooding.
struct Gate {
  Panel f;
  int name, door, line;
};
// Photometry stays in linear floating point until packing the light maps.
struct Lamp {
  V at, rgb;
  double radius, size = .16;
  int style, name, line;
  V dir;
  double inner = -1, outer = -1;
};
// A texture's diffuse reflectance and optional emission.
struct Paint {
  V color, glow;
};
vector<Brush> brushes;
vector<Part> parts;
vector<Gate> gates;
vector<Lamp> lamps;
vector<Paint> paints;
vector<pair<V, int>> seeds;
vector<pair<V, int>> labels;
vector<char> names;
vector<int> textures;
vector<Thing> things;
vector<Light> lights;
V ambient{.1, .1, .1}, sky, sun, sunColor;
int regionName = NONE;
// String offsets are relative to the beginning of the names lump.
int name(string s) {
  if (s == "-")
    return NONE;
  int i = names.size();
  names.insert(names.end(), s.begin(), s.end());
  names.push_back(0);
  return i;
}
// Refuse wraparound in the compact representation.
short narrow(double n, string what = "coordinate") {
  if (!isfinite(n) || n < -32768.49 || n > 32767.49)
    fail(what + " exceeds signed half word: " + to_string(n));
  return lround(n);
}
// Encode the three coordinates in file order.
void point(short *p, V a) {
  for (int i = 0; i < 3; i++)
    p[i] = narrow(a[i] * UNITS_PER_M);
}
// Location for geometric warnings.
string where(V p) {
  ostringstream o;
  o << "(" << p.x << ", " << p.y << ", " << p.z << ")";
  return o.str();
}
// Token reader restricted to one record; no silent defaulting on malformed
// fields.
struct Line {
  istringstream in;
  int line;
  // Attach the complete offending record.
  [[noreturn]] void bad(string s) {
    fail(to_string(line) + ": " + s + " in '" + in.str() + "'");
  }
  // Check for optional fields without consuming them.
  bool more() { return !!(in >> ws) && !in.eof(); }
  // Read one whitespace-delimited field.
  string word() {
    string s;
    if (!(in >> s))
      bad("expected another field");
    return s;
  }
  // Validate the entire number, including its suffix.
  double num() {
    string s = word();
    char *e;
    double n = strtod(s.c_str(), &e);
    if (*e || !isfinite(n) || abs(n) > 1e8)
      bad("expected finite number, got " + s);
    return n;
  }
  // Integer fields cannot silently lose their fractional part.
  int integer() {
    double n = num();
    if (n != int(n))
      bad("expected integer");
    return int(n);
  }
  // A vector in x,y,z or r,g,b order.
  V vec() { return {num(), num(), num()}; }
  // Polygon length precedes its clockwise vertices.
  Loop loop() {
    int n = integer();
    if (n < 3 || n > 4096)
      bad("expected 3..4096 corners");
    Loop p;
    while (n--)
      p.push_back(vec());
    return p;
  }
  // Both kinds of face encode the same affine map.
  void mapping(Panel &f) {
    f.u = vec();
    f.u0 = num();
    f.v = vec();
    f.v0 = num();
  }
  // Convert spacing in metres to the closest supported texel spacing.
  void attrs(Panel &f) {
    if (f.tex < -1 || f.tex >= int(paints.size()))
      bad("expected declared texture or -1");
    f.flags = integer();
    double step = num();
    if (f.flags < 0 || f.flags >= FACE_PORTAL || step <= 0)
      bad("expected material flags 0..127 and positive spacing");
    if (f.tex == NONE)
      return;
    if (!f.u.len() || !f.v.len())
      bad("expected nonzero texture axes on visible face");
    f.shift = clamp(int(round(log2(step * max(f.u.len(), f.v.len())))), 3, 6);
  }
};
// Reject open or collapsed bodies before they can partition the world.
bool finish(Brush &b) {
  b.sides = body(move(b.sides));
  Loop v = corners(b.sides);
  b.box.add(v);
  if (b.sides.size() < 4 || v.empty())
    return false;
  V p = center(v);
  for (auto &f : b.sides)
    if (f.c.dist(p) >= -eps)
      return false;
  V a;
  for (auto &f : b.sides)
    a = a + area(f.p);
  for (int k = 0; k < 3; k++)
    if (b.box.lo[k] < -worldLimit - eps || b.box.hi[k] > worldLimit + eps)
      return false;
  return a.len() < 1e-5;
}
// Read the input grammar in the brief plus optional 'zone NAME x y z' labels.
void readScene() {
  ifstream input(file);
  if (!input)
    fail("cannot open input");
  string text;
  int line = 0;
  bool piece = false, solid = false, invalid = false;
  Brush brush;
  for (; getline(input, text);) {
    Line r{istringstream(text.substr(0, text.find('#'))), ++line};
    if (!r.more())
      continue;
    string op = r.word();
    if (op == "end") {
      if (solid) {
        solid = false;
        if (invalid || !finish(brush))
          warn(brush.line,
               "omitted empty, unbounded, degenerate or out-of-range solid");
        else
          (piece ? parts.back().bodies : brushes).push_back(move(brush));
      } else if (piece)
        piece = false;
      else
        r.bad("unmatched end");
    } else if (solid) {
      if (op != "f")
        r.bad("expected f or end");
      Panel f;
      V n = r.vec();
      double d = r.num();
      if (n.len() < eps)
        invalid = true;
      else
        f.c = {n.unit(), d / n.len()};
      f.tex = r.integer();
      r.mapping(f);
      r.attrs(f);
      f.glass = brush.flags & (SOLID_GLASS | SOLID_BODIES);
      brush.sides.push_back(f);
    } else if (op == "solid") {
      solid = true;
      invalid = false;
      brush = {};
      brush.line = line;
      string kind = r.word();
      if (piece && kind != "add")
        r.bad("expected add inside a piece");
      if (kind == "sub")
        brush.type = LEAF_OPEN;
      else if (kind == "water")
        brush.type = LEAF_WATER;
      else if (kind != "add")
        r.bad("expected sub, water or add");
      while (r.more()) {
        string a = r.word();
        if (a == "glass")
          brush.flags |= SOLID_GLASS;
        else if (a == "shots")
          brush.flags |= SOLID_SHOTS;
        else if (a == "bodies")
          brush.flags |= SOLID_BODIES;
        else
          r.bad("unknown collision flag " + a);
      }
    } else if (op == "piece" && !piece) {
      piece = true;
      Part a{};
      a.line = line;
      a.out.name = name(r.word());
      a.origin = r.vec();
      point(a.out.org, a.origin);
      while (r.more()) {
        string s = r.word();
        if (s == "moves")
          a.out.flags |= PIECE_MOVES;
        else if (s == "hidden")
          a.out.flags |= PIECE_HIDDEN;
        else if (s == "near_first") {
          a.nearFirst = true;
          a.eye = r.vec();
        } else if (s == "rise_from") {
          a.riseFrom = r.num();
          if (abs(a.riseFrom) >= worldLimit)
            r.bad("rise_from floor outside region bounds");
        } else
          r.bad("unknown piece flag " + s);
      }
      if (a.riseFrom > -worldLimit && !(a.out.flags & PIECE_MOVES))
        r.bad("rise_from needs a moving piece");
      parts.push_back(a);
    } else if (op == "portal" || op == "poly") {
      Panel f;
      int id = NONE, door = NONE;
      if (op == "portal") {
        id = name(r.word());
        door = narrow(r.integer(), "door");
      } else {
        if (!piece)
          r.bad("expected poly inside piece");
        f.tex = r.integer();
        string attrs = r.word() + " ";
        attrs += r.word();
        r.mapping(f);
        Line a{istringstream(attrs), line};
        a.attrs(f);
      }
      f.p = r.loop();
      f.c.n = area(f.p).unit();
      f.c.d = f.c.n.dot(f.p[0]);
      bool good = f.c.n.len() > .9;
      for (auto v : f.p)
        if (abs(f.c.dist(v)) > eps * 10)
          good = false;
      for (auto e : edges(f.p, f.c.n))
        if (classify(f.p, e) & 1)
          good = false;
      if (!good)
        warn(line, "omitted nonplanar or nonconvex " + op);
      else if (op == "portal")
        gates.push_back({f, id, door, line});
      else
        parts.back().panels.push_back(f);
    } else if (op == "region")
      regionName = name(r.word());
    else if (op == "tex") {
      textures.push_back(name(r.word()));
      if (textures.size() > TEXTURES_MAX)
        r.bad("region exceeds TEXTURES_MAX from region.h");
      paints.push_back({r.vec(), {}});
    } else if (op == "glow") {
      int i = r.integer();
      if (i < 0 || i >= int(paints.size()))
        r.bad("expected declared texture");
      paints[i].glow = r.vec();
    } else if (op == "ambient")
      ambient = r.vec();
    else if (op == "sky")
      sky = r.vec();
    else if (op == "sun") {
      sun = r.vec().unit();
      sunColor = r.vec();
    } else if (op == "zone") {
      int id = name(r.word());
      labels.push_back({r.vec(), id});
    } else if (op == "nav")
      seeds.push_back({r.vec(), line});
    else if (op == "thing") {
      Thing t{};
      t.kind = narrow(r.integer(), "thing kind");
      V p = r.vec();
      seeds.push_back({p, line});
      t.x = narrow(p.x * UNITS_PER_M);
      t.y = narrow(p.y * UNITS_PER_M);
      t.z = narrow(p.z * UNITS_PER_M);
      t.yaw = lround(r.num() * 4096 / 360) & 4095;
      for (auto &x : t.p)
        x = narrow(r.integer(), "thing parameter");
      t.name = name(r.word());
      t.target = name(r.word());
      things.push_back(t);
    } else if (op == "light") {
      Lamp l;
      l.line = line;
      l.name = name(r.word());
      l.at = r.vec();
      l.rgb = r.vec();
      l.radius = r.num();
      string s = r.word();
      if (s == "own")
        l.style = NONE;
      else {
        Line a{istringstream(s), line};
        l.style = a.integer();
        if (l.style < 0 || l.style >= STYLE_MAX)
          r.bad("style out of range");
      }
      if (l.radius <= 0)
        r.bad("expected positive radius");
      if (r.more()) {
        string tag = r.word();
        if (tag != "spot") {
          Line a{istringstream(tag), line};
          l.size = a.num();
          tag = r.more() ? r.word() : "";
        }
        if (tag == "spot") {
          l.dir = r.vec().unit();
          l.inner = cos(r.num() * pi / 180);
          l.outer = cos(r.num() * pi / 180);
          if (l.inner <= l.outer)
            r.bad("expected inner < outer spot angle");
        } else if (tag != "")
          r.bad("expected spot");
      }
      lamps.push_back(l);
    } else
      r.bad("unknown or misplaced directive");
    if (r.more())
      r.bad("unexpected trailing fields");
  }
  if (solid || piece)
    fail("expected end before EOF");
  bool used[STYLE_MAX] = {};
  for (auto &l : lamps)
    if (l.style >= 0)
      used[l.style] = true;
  for (auto &l : lamps)
    if (l.style != STYLE_STEADY) {
      if (l.style == NONE) {
        int i = STYLE_FIRST;
        while (i < STYLE_MAX && used[i])
          ++i;
        if (i == STYLE_MAX)
          fail("too many independent lamp styles");
        l.style = i;
        used[i] = true;
      }
      Light a{};
      a.name = l.name;
      a.style = l.style;
      a.x = narrow(l.at.x * UNITS_PER_M);
      a.y = narrow(l.at.y * UNITS_PER_M);
      a.z = narrow(l.at.z * UNITS_PER_M);
      a.radius = narrow(l.radius * UNITS_PER_M);
      a.r = clamp(l.rgb.x * 128, 0., 255.);
      a.g = clamp(l.rgb.y * 128, 0., 255.);
      a.b = clamp(l.rgb.z * 128, 0., 255.);
      lights.push_back(a);
    }
}
