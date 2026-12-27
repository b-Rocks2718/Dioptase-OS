"""Low-poly sculptural mesh primitives and composition helpers for OVERDRIVE 2.

Every triangle is stored with clockwise vertex winding as seen from outside (in the
right-handed +x forward, +y left, +z up frame), so (c - a) x (b - a) points outward.
Primitives separate sculpt material ID (`part` for 3D painting and UV chart grouping)
from runtime visibility group (`vis`, packed into FigTri.part) and runtime lamp lens
binding (`lamp`, packed into FigTri.lamp).
"""

import math
import numpy as np
from .math3d import vec3, normalize, euler_xyz, basis_from_dir

TRI_BOTH = 1
TRI_CLEAR = 2
TRI_GLASS = 4
TRI_SHINY = 8


class Mesh:
  """Triangle soup with per-vertex bone weights and per-triangle material/visibility/lamp metadata."""

  def __init__(self):
    """Initialize an empty mesh."""
    self.verts = []       # list of (x, y, z) float64
    self.weights = []     # list of list of (bone_name, weight)
    self.tris = []        # list of (a, b, c) int
    self.flags = []       # list of int (TRI_*)
    self.parts = []       # list of int (0..255) sculpt material ID for paint_fn/UV charts
    self.importance = []  # list of float (UV area weight)
    self.vis_groups = []  # list of (0 or str/int) runtime visibility group
    self.lamp_names = []  # list of (None or str/int) runtime lamp lens tag

  def add_vert(self, pos, bone="root", weight=None):
    """Append a vertex bound to a bone name or a list of (bone, weight) pairs."""
    idx = len(self.verts)
    self.verts.append(np.asarray(pos, dtype=np.float64).reshape(3))
    if weight is not None:
      w = list(weight)
    elif isinstance(bone, str):
      w = [(bone, 1.0)]
    else:
      w = list(bone)
    total = sum(v for _, v in w)
    if total > 1e-12:
      w = [(b, v / total) for b, v in w if v > 1e-6]
    else:
      w = [("root", 1.0)]
    self.weights.append(w[:3])
    return idx

  def add_tri(self, a, b, c, part=0, flags=0, importance=1.0, vis=0, lamp=None):
    """Append one clockwise-outward triangle."""
    if a == b or b == c or c == a:
      return
    self.tris.append((int(a), int(b), int(c)))
    self.flags.append(int(flags))
    self.parts.append(int(part) & 255)
    self.importance.append(float(importance))
    self.vis_groups.append(vis)
    self.lamp_names.append(lamp)

  def add_quad(self, a, b, c, d, part=0, flags=0, importance=1.0, vis=0, lamp=None):
    """Append a clockwise-outward quad (a->b->c->d) split along its shorter diagonal."""
    pa, pb, pc, pd = self.verts[a], self.verts[b], self.verts[c], self.verts[d]
    if np.linalg.norm(pa - pc) <= np.linalg.norm(pb - pd):
      self.add_tri(a, b, c, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
      self.add_tri(a, c, d, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
    else:
      self.add_tri(a, b, d, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
      self.add_tri(b, c, d, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)

  def add_polygon_cw(self, indices, part=0, flags=0, importance=1.0, vis=0, lamp=None):
    """Fan-triangulate a convex clockwise-outward polygon."""
    if len(indices) < 3:
      return
    a = indices[0]
    for i in range(1, len(indices) - 1):
      self.add_tri(a, indices[i], indices[i + 1], part=part, flags=flags,
                   importance=importance, vis=vis, lamp=lamp)

  def copy(self):
    """Return a deep copy of this mesh."""
    m = Mesh()
    m.verts = [v.copy() for v in self.verts]
    m.weights = [list(w) for w in self.weights]
    m.tris = list(self.tris)
    m.flags = list(self.flags)
    m.parts = list(self.parts)
    m.importance = list(self.importance)
    m.vis_groups = list(self.vis_groups)
    m.lamp_names = list(self.lamp_names)
    return m

  def merge(self, other):
    """Append another Mesh's geometry into this one in place."""
    off = len(self.verts)
    for v, w in zip(other.verts, other.weights):
      self.verts.append(v.copy())
      self.weights.append(list(w))
    for (a, b, c), fl, pt, imp, vg, ln in zip(
        other.tris, other.flags, other.parts, other.importance,
        other.vis_groups, other.lamp_names
    ):
      self.tris.append((a + off, b + off, c + off))
      self.flags.append(fl)
      self.parts.append(pt)
      self.importance.append(imp)
      self.vis_groups.append(vg)
      self.lamp_names.append(ln)
    return self

  def transform(self, mat=None, offset=None, scale=None):
    """Apply scale, 3x3 rotation/linear matrix, and translation to all vertices."""
    for i in range(len(self.verts)):
      v = self.verts[i]
      if scale is not None:
        v = v * np.asarray(scale, dtype=np.float64)
      if mat is not None:
        v = mat @ v
      if offset is not None:
        v = v + np.asarray(offset, dtype=np.float64)
      self.verts[i] = v
    return self

  def deform(self, fn):
    """Shift every vertex with fn(pos_vec3, index) -> new_pos_vec3."""
    for i in range(len(self.verts)):
      self.verts[i] = np.asarray(fn(self.verts[i].copy(), i), dtype=np.float64).reshape(3)
    return self

  def set_bone(self, bone):
    """Rebind every vertex in this mesh to a single bone or weight list."""
    for i in range(len(self.weights)):
      if isinstance(bone, str):
        self.weights[i] = [(bone, 1.0)]
      else:
        w = list(bone)
        tot = sum(val for _, val in w)
        self.weights[i] = [(b, val / tot) for b, val in w[:3]]
    return self

  def set_vis(self, vis):
    """Assign a runtime visibility group to every triangle in this mesh."""
    self.vis_groups = [vis] * len(self.tris)
    return self

  def set_flags(self, flags, mask=None):
    """Set or OR draw flags onto every triangle in this mesh."""
    if mask is None:
      self.flags = [int(flags)] * len(self.tris)
    else:
      self.flags = [(f & ~int(mask)) | int(flags) for f in self.flags]
    return self

  def set_lamp(self, lamp):
    """Bind every triangle in this mesh to a runtime lamp tag name."""
    self.lamp_names = [lamp] * len(self.tris)
    return self

  def reweight(self, fn):
    """Set per-vertex bone weights from fn(pos_vec3) -> [(bone, w), ...]."""
    for i, v in enumerate(self.verts):
      w = list(fn(v))
      tot = sum(val for _, val in w)
      if tot > 1e-12:
        self.weights[i] = [(b, val / tot) for b, val in w if val > 1e-6][:3]
    return self

  def mirror_y(self, bone_map=None, part_map=None, vis_map=None, lamp_map=None):
    """Return a mirrored copy across y = 0, flipping winding and swapping _l/_r names."""
    m = Mesh()
    for v, w in zip(self.verts, self.weights):
      m.verts.append(np.array([v[0], -v[1], v[2]], dtype=np.float64))
      if bone_map:
        nw = [(bone_map.get(b, _swap_lr(b)), val) for b, val in w]
      else:
        nw = [(_swap_lr(b), val) for b, val in w]
      m.weights.append(nw)
    for (a, b, c), fl, pt, imp, vg, ln in zip(
        self.tris, self.flags, self.parts, self.importance,
        self.vis_groups, self.lamp_names
    ):
      m.tris.append((a, c, b))
      m.flags.append(fl)
      m.parts.append(part_map.get(pt, pt) if part_map else pt)
      m.importance.append(imp)
      if vis_map and vg in vis_map:
        m.vis_groups.append(vis_map[vg])
      else:
        m.vis_groups.append(vg)
      if lamp_map and ln in lamp_map:
        m.lamp_names.append(lamp_map[ln])
      elif isinstance(ln, str):
        m.lamp_names.append(_swap_lr(ln))
      else:
        m.lamp_names.append(ln)
    return m

  def flip_winding(self):
    """Reverse winding of every triangle in place."""
    self.tris = [(a, c, b) for (a, b, c) in self.tris]
    return self

  def ensure_outward_from(self, center):
    """Orient all triangles so their outward clockwise normal faces away from center."""
    c0 = vec3(center)
    new_tris = []
    for a, b, c in self.tris:
      va, vb, vc = self.verts[a], self.verts[b], self.verts[c]
      n = np.cross(vc - va, vb - va)
      mid = (va + vb + vc) / 3.0
      if np.dot(n, mid - c0) < 0.0:
        new_tris.append((a, c, b))
      else:
        new_tris.append((a, b, c))
    self.tris = new_tris
    return self

  def to_arrays(self):
    """Return numpy arrays (verts[V,3], tris[T,3], flags[T], parts[T], importance[T])."""
    v = np.array(self.verts, dtype=np.float64) if self.verts else np.zeros((0, 3))
    t = np.array(self.tris, dtype=np.int32) if self.tris else np.zeros((0, 3), dtype=np.int32)
    fl = np.array(self.flags, dtype=np.int16)
    pt = np.array(self.parts, dtype=np.uint8)
    imp = np.array(self.importance, dtype=np.float64)
    return v, t, fl, pt, imp

  def stats(self):
    """Return (nvert, ntri) counts."""
    return len(self.verts), len(self.tris)


def _swap_lr(name):
  """Swap _l / _r, _fl / _fr, or _rl / _rr suffix on a bone or lamp tag name."""
  if not isinstance(name, str):
    return name
  swaps = [
      ("_fl", "_fr"), ("_fr", "_fl"),
      ("_rl", "_rr"), ("_rr", "_rl"),
      ("_l", "_r"), ("_r", "_l"),
  ]
  for s0, s1 in swaps:
    if name.endswith(s0):
      return name[:-len(s0)] + s1
  if "_l_" in name:
    return name.replace("_l_", "_r_")
  if "_r_" in name:
    return name.replace("_r_", "_l_")
  return name


def compute_vertex_normals(verts, tris):
  """Compute area-weighted outward vertex normals for clockwise-outward triangles."""
  v = np.asarray(verts, dtype=np.float64)
  t = np.asarray(tris, dtype=np.int32)
  out = np.zeros_like(v)
  if len(t) == 0:
    return out
  a = v[t[:, 0]]
  b = v[t[:, 1]]
  c = v[t[:, 2]]
  fn = np.cross(c - a, b - a)
  np.add.at(out, t[:, 0], fn)
  np.add.at(out, t[:, 1], fn)
  np.add.at(out, t[:, 2], fn)
  lens = np.linalg.norm(out, axis=-1, keepdims=True)
  return np.where(lens > 1e-12, out / np.maximum(lens, 1e-12), np.array([0.0, 0.0, 1.0]))


def _convex_hull_faces(pts):
  """Compute outward-clockwise triangular faces of the 3D convex hull of pts (N, 3)."""
  pts = np.asarray(pts, dtype=np.float64)
  n = len(pts)
  if n < 4:
    return []

  i0 = int(np.argmin(pts[:, 0]))
  i1 = int(np.argmax(np.linalg.norm(pts - pts[i0], axis=1)))
  d01 = pts[i1] - pts[i0]
  if np.linalg.norm(d01) < 1e-9:
    return []
  cross_l = np.linalg.norm(np.cross(pts - pts[i0], d01), axis=1)
  i2 = int(np.argmax(cross_l))
  if cross_l[i2] < 1e-9:
    return []
  n012 = np.cross(pts[i1] - pts[i0], pts[i2] - pts[i0])
  n012 /= max(np.linalg.norm(n012), 1e-12)
  dists = np.abs((pts - pts[i0]) @ n012)
  i3 = int(np.argmax(dists))
  if dists[i3] < 1e-9:
    return []

  center = (pts[i0] + pts[i1] + pts[i2] + pts[i3]) * 0.25

  def orient_cw(a, b, c):
    fn = np.cross(pts[c] - pts[a], pts[b] - pts[a])
    if np.dot(fn, pts[a] - center) < 0.0:
      return (a, c, b)
    return (a, b, c)

  faces = [
      orient_cw(i0, i1, i2),
      orient_cw(i0, i1, i3),
      orient_cw(i0, i2, i3),
      orient_cw(i1, i2, i3),
  ]

  eps = 1e-8
  for idx in range(n):
    if idx in (i0, i1, i2, i3):
      continue
    p = pts[idx]
    visible = []
    hidden = []
    for f in faces:
      a, b, c = f
      fn = np.cross(pts[c] - pts[a], pts[b] - pts[a])
      if np.dot(fn, p - pts[a]) > eps:
        visible.append(f)
      else:
        hidden.append(f)
    if not visible:
      continue
    vis_edges = set()
    for a, b, c in visible:
      vis_edges.add((a, b))
      vis_edges.add((b, c))
      vis_edges.add((c, a))
    horizon = [(u, v) for (u, v) in vis_edges if (v, u) not in vis_edges]
    faces = hidden
    for u, v in horizon:
      faces.append((u, v, idx))

  return faces


def hull_mesh(points, bone="root", part=0, flags=0, importance=1.0,
              smooth=False, vis=0, lamp=None):
  """Create a convex hull Mesh from 3D points."""
  pts = np.asarray(points, dtype=np.float64)
  faces = _convex_hull_faces(pts)
  m = Mesh()
  if not faces:
    return m
  if smooth:
    used = {}
    for a, b, c in faces:
      tri = []
      for k in (a, b, c):
        if k not in used:
          used[k] = m.add_vert(pts[k], bone=bone)
        tri.append(used[k])
      m.add_tri(tri[0], tri[1], tri[2], part=part, flags=flags,
                importance=importance, vis=vis, lamp=lamp)
  else:
    for a, b, c in faces:
      ia = m.add_vert(pts[a], bone=bone)
      ib = m.add_vert(pts[b], bone=bone)
      ic = m.add_vert(pts[c], bone=bone)
      m.add_tri(ia, ib, ic, part=part, flags=flags,
                importance=importance, vis=vis, lamp=lamp)
  return m


def stone(center=(0, 0, 0), radii=(0.3, 0.25, 0.22), seed=1, npts=14,
          jitter=0.22, flatten_bottom=0.0, rot=None, bone="root", part=0,
          importance=1.0, smooth=False, vis=0):
  """Sculpt a faceted boulder or irregular clump as the convex hull of jittered points."""
  rng = np.random.default_rng(seed)
  pts = []
  ga = math.pi * (3.0 - math.sqrt(5.0))
  for i in range(npts):
    z = 1.0 - 2.0 * (i + 0.5) / npts
    r = math.sqrt(max(0.0, 1.0 - z * z))
    th = ga * i + rng.uniform(-0.35, 0.35)
    scale = 1.0 + rng.uniform(-jitter, jitter)
    px = math.cos(th) * r * scale * radii[0]
    py = math.sin(th) * r * scale * radii[1]
    pz = z * scale * radii[2]
    if flatten_bottom > 0.0 and pz < -radii[2] * (1.0 - flatten_bottom):
      pz = -radii[2] * (1.0 - flatten_bottom)
    pts.append([px, py, pz])
  pts = np.array(pts, dtype=np.float64)
  if rot is not None:
    pts = (euler_xyz(*rot) @ pts.T).T
  pts += vec3(center)
  return hull_mesh(pts, bone=bone, part=part, importance=importance, smooth=smooth, vis=vis)


def box(center=(0, 0, 0), size=(0.4, 0.4, 0.4), rot=None, bone="root",
        part=0, flags=0, importance=1.0, smooth=False, vis=0, lamp=None):
  """Create an axis-aligned or rotated box with 12 triangles."""
  hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
  corners = np.array([
      [-hx, -hy, -hz], [hx, -hy, -hz], [hx, hy, -hz], [-hx, hy, -hz],
      [-hx, -hy, hz], [hx, -hy, hz], [hx, hy, hz], [-hx, hy, hz],
  ], dtype=np.float64)
  if rot is not None:
    corners = (euler_xyz(*rot) @ corners.T).T
  corners += vec3(center)
  quads = [
      (1, 5, 6, 2),  # +x front
      (0, 3, 7, 4),  # -x back
      (2, 6, 7, 3),  # +y left
      (0, 4, 5, 1),  # -y right
      (4, 7, 6, 5),  # +z top
      (0, 1, 2, 3),  # -z bottom
  ]
  m = Mesh()
  if smooth:
    ids = [m.add_vert(c, bone=bone) for c in corners]
    for a, b, c, d in quads:
      m.add_quad(ids[a], ids[b], ids[c], ids[d], part=part, flags=flags,
                 importance=importance, vis=vis, lamp=lamp)
  else:
    for a, b, c, d in quads:
      ia = m.add_vert(corners[a], bone=bone)
      ib = m.add_vert(corners[b], bone=bone)
      ic = m.add_vert(corners[c], bone=bone)
      id_ = m.add_vert(corners[d], bone=bone)
      m.add_quad(ia, ib, ic, id_, part=part, flags=flags,
                 importance=importance, vis=vis, lamp=lamp)
  return m


def chamfer_box(center=(0, 0, 0), size=(0.4, 0.4, 0.4), bevel=0.16,
                top_scale=(1.0, 1.0), top_shift=(0.0, 0.0), rot=None,
                bone="root", part=0, flags=0, importance=1.0, smooth=False, vis=0, lamp=None):
  """Create a beveled block or tapered wedge using a 4-ring loft."""
  sx, sy, sz = size
  b = min(bevel, 0.35)
  k = 0.5
  c = 0.5 * (1.0 - b * 1.4)
  oct_xy = [
      (k, -c), (k, c), (c, k), (-c, k),
      (-k, c), (-k, -c), (-c, -k), (c, -k),
  ]
  bz = sz * b * 0.65
  rings = []
  z_specs = [
      (-sz * 0.5, 1.0 - b * 0.7, 0.0),
      (-sz * 0.5 + bz, 1.0, 0.0),
      (sz * 0.5 - bz, 1.0, 1.0),
      (sz * 0.5, 1.0 - b * 0.7, 1.0),
  ]
  R = euler_xyz(*rot) if rot is not None else np.eye(3)
  ctr = vec3(center)
  for z, inset, t_top in z_specs:
    tx = 1.0 + (top_scale[0] - 1.0) * t_top
    ty = 1.0 + (top_scale[1] - 1.0) * t_top
    ox = top_shift[0] * t_top
    oy = top_shift[1] * t_top
    ring = []
    for ux, uy in oct_xy:
      p = np.array([ux * sx * inset * tx + ox, uy * sy * inset * ty + oy, z])
      ring.append(R @ p + ctr)
    rings.append(ring)
  return loft(rings, cap_start=True, cap_end=True, bone=bone, part=part, flags=flags,
              importance=importance, smooth=smooth, vis=vis, lamp=lamp)


def wedge(center=(0, 0, 0), size=(0.4, 0.3, 0.3), top_scale=(0.6, 0.6),
          top_shift=(0.0, 0.0), rot=None, bone="root", part=0, flags=0,
          importance=1.0, smooth=False, vis=0, lamp=None):
  """Create a 12-triangle tapered prism or wedge."""
  hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
  tx, ty = hx * top_scale[0], hy * top_scale[1]
  ox, oy = top_shift
  corners = np.array([
      [-hx, -hy, -hz], [hx, -hy, -hz], [hx, hy, -hz], [-hx, hy, -hz],
      [-tx + ox, -ty + oy, hz], [tx + ox, -ty + oy, hz],
      [tx + ox, ty + oy, hz], [-tx + ox, ty + oy, hz],
  ], dtype=np.float64)
  if rot is not None:
    corners = (euler_xyz(*rot) @ corners.T).T
  corners += vec3(center)
  quads = [
      (1, 5, 6, 2), (0, 3, 7, 4), (2, 6, 7, 3),
      (0, 4, 5, 1), (4, 7, 6, 5), (0, 1, 2, 3),
  ]
  m = Mesh()
  if smooth:
    ids = [m.add_vert(c, bone=bone) for c in corners]
    for a, b, c, d in quads:
      m.add_quad(ids[a], ids[b], ids[c], ids[d], part=part, flags=flags,
                 importance=importance, vis=vis, lamp=lamp)
  else:
    for a, b, c, d in quads:
      ia = m.add_vert(corners[a], bone=bone)
      ib = m.add_vert(corners[b], bone=bone)
      ic = m.add_vert(corners[c], bone=bone)
      id_ = m.add_vert(corners[d], bone=bone)
      m.add_quad(ia, ib, ic, id_, part=part, flags=flags,
                 importance=importance, vis=vis, lamp=lamp)
  return m


def slab(p0, p1, w0=0.12, t0=0.05, w1=None, t1=None, up_hint=(0, 1, 0),
         bone="root", part=0, flags=0, importance=1.0, smooth=False, vis=0, lamp=None):
  """Create a rectangular strut, pillar, or bumper bar from p0 to p1 with optional taper."""
  if w1 is None:
    w1 = w0
  if t1 is None:
    t1 = t0
  a, b = vec3(p0), vec3(p1)
  d = b - a
  if np.linalg.norm(d) < 1e-8:
    return Mesh()
  fwd, left, up = basis_from_dir(d, up_hint=up_hint)
  r0 = [
      a - left * (w0 * 0.5) - up * (t0 * 0.5),
      a + left * (w0 * 0.5) - up * (t0 * 0.5),
      a + left * (w0 * 0.5) + up * (t0 * 0.5),
      a - left * (w0 * 0.5) + up * (t0 * 0.5),
  ]
  r1 = [
      b - left * (w1 * 0.5) - up * (t1 * 0.5),
      b + left * (w1 * 0.5) - up * (t1 * 0.5),
      b + left * (w1 * 0.5) + up * (t1 * 0.5),
      b - left * (w1 * 0.5) + up * (t1 * 0.5),
  ]
  return loft([r0, r1], cap_start=True, cap_end=True, bone=bone, part=part,
              flags=flags, importance=importance, smooth=smooth, vis=vis, lamp=lamp)


def rod(p0, p1, r0=0.04, r1=None, sides=6, cap_start=True, cap_end=True,
        bone="root", part=0, flags=0, importance=1.0, smooth=False, vis=0, lamp=None):
  """Create a tapered polygonal cylinder or pipe from p0 to p1."""
  if r1 is None:
    r1 = r0
  a, b = vec3(p0), vec3(p1)
  d = b - a
  if np.linalg.norm(d) < 1e-8:
    return Mesh()
  fwd, left, up = basis_from_dir(d)
  rings = []
  for pos, rad in ((a, r0), (b, r1)):
    if rad <= 1e-6:
      rings.append([pos.copy() for _ in range(sides)])
    else:
      ring = []
      for i in range(sides):
        ang = 2.0 * math.pi * i / sides
        ring.append(pos + left * (math.cos(ang) * rad) + up * (math.sin(ang) * rad))
      rings.append(ring)
  return loft(rings, cap_start=cap_start and r0 > 1e-6, cap_end=cap_end and r1 > 1e-6,
              bone=bone, part=part, flags=flags, importance=importance,
              smooth=smooth, vis=vis, lamp=lamp)


def loft(rings, closed_u=True, cap_start=True, cap_end=True, bone="root",
         ring_bones=None, part=0, flags=0, importance=1.0, smooth=True,
         vis=0, lamp=None):
  """Build a tube, car hull, or faceted solid from equal-length 3D vertex rings."""
  nr = len(rings)
  if nr < 2:
    return Mesh()
  ns = len(rings[0])
  pts = [[vec3(p) for p in r] for r in rings]

  mid_r = nr // 2
  c0 = sum(pts[mid_r - 1]) / ns
  c1 = sum(pts[mid_r]) / ns
  cent = 0.5 * (c0 + c1)
  dot_sum = 0.0
  for i in range(ns if closed_u else ns - 1):
    j = (i + 1) % ns
    a, b, d = pts[mid_r - 1][i], pts[mid_r - 1][j], pts[mid_r][i]
    n = np.cross(d - a, b - a)
    dot_sum += float(np.dot(n, 0.5 * (a + b) - cent))
  if dot_sum < 0.0:
    pts = [list(reversed(r)) for r in pts]

  def b_for(rk):
    if ring_bones is not None:
      return ring_bones[rk]
    return bone

  m = Mesh()
  if smooth:
    grid = []
    for rk in range(nr):
      row = [m.add_vert(pts[rk][i], bone=b_for(rk)) for i in range(ns)]
      grid.append(row)
    nu = ns if closed_u else ns - 1
    for rk in range(nr - 1):
      for i in range(nu):
        j = (i + 1) % ns
        a, b = grid[rk][i], grid[rk][j]
        c, d = grid[rk + 1][j], grid[rk + 1][i]
        ab_same = np.linalg.norm(pts[rk][i] - pts[rk][j]) < 1e-6
        cd_same = np.linalg.norm(pts[rk + 1][i] - pts[rk + 1][j]) < 1e-6
        if ab_same and cd_same:
          continue
        if ab_same:
          m.add_tri(a, c, d, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
        elif cd_same:
          m.add_tri(a, b, c, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
        else:
          m.add_quad(a, b, c, d, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
    if cap_start and closed_u:
      # Duplicate cap vertices so sharp end caps do not bend side specular normals.
      cap0 = [m.add_vert(p, bone=b_for(0)) for p in reversed(pts[0])]
      m.add_polygon_cw(cap0, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
    if cap_end and closed_u:
      cap1 = [m.add_vert(p, bone=b_for(nr - 1)) for p in pts[-1]]
      m.add_polygon_cw(cap1, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
  else:
    nu = ns if closed_u else ns - 1
    for rk in range(nr - 1):
      b0, b1 = b_for(rk), b_for(rk + 1)
      for i in range(nu):
        j = (i + 1) % ns
        pa, pb = pts[rk][i], pts[rk][j]
        pc, pd = pts[rk + 1][j], pts[rk + 1][i]
        ab_same = np.linalg.norm(pa - pb) < 1e-6
        cd_same = np.linalg.norm(pc - pd) < 1e-6
        if ab_same and cd_same:
          continue
        if ab_same:
          ia = m.add_vert(pa, bone=b0)
          ic = m.add_vert(pc, bone=b1)
          id_ = m.add_vert(pd, bone=b1)
          m.add_tri(ia, ic, id_, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
        elif cd_same:
          ia = m.add_vert(pa, bone=b0)
          ib = m.add_vert(pb, bone=b0)
          ic = m.add_vert(pc, bone=b1)
          m.add_tri(ia, ib, ic, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
        else:
          ia = m.add_vert(pa, bone=b0)
          ib = m.add_vert(pb, bone=b0)
          ic = m.add_vert(pc, bone=b1)
          id_ = m.add_vert(pd, bone=b1)
          m.add_quad(ia, ib, ic, id_, part=part, flags=flags,
                     importance=importance, vis=vis, lamp=lamp)
    if cap_start and closed_u:
      cap0 = [m.add_vert(p, bone=b_for(0)) for p in reversed(pts[0])]
      m.add_polygon_cw(cap0, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
    if cap_end and closed_u:
      cap1 = [m.add_vert(p, bone=b_for(nr - 1)) for p in pts[-1]]
      m.add_polygon_cw(cap1, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)
  return m


def loft_path(path_pts, profiles, up_hint=(0, 0, 1), cap_start=True, cap_end=True,
              bone="root", ring_bones=None, part=0, flags=0, importance=1.0,
              smooth=True, vis=0, lamp=None):
  """Sweep 2D cross-sections along a 3D spine path."""
  n = len(path_pts)
  pts = [vec3(p) for p in path_pts]
  rings = []
  prev_left = None
  for i in range(n):
    if i == 0:
      tang = pts[1] - pts[0]
    elif i == n - 1:
      tang = pts[-1] - pts[-2]
    else:
      tang = pts[i + 1] - pts[i - 1]
    fwd, left, up = basis_from_dir(tang, up_hint=up_hint)
    if prev_left is not None and np.dot(left, prev_left) < 0.0:
      left = -left
      up = -up
    prev_left = left

    prof = profiles[i]
    if isinstance(prof, tuple) and len(prof) == 3 and isinstance(prof[2], int):
      rx, ry, sides = prof
      ring = []
      for k in range(sides):
        ang = 2.0 * math.pi * k / sides
        ring.append(pts[i] + left * (math.cos(ang) * rx) + up * (math.sin(ang) * ry))
    else:
      ring = [pts[i] + left * u + up * v for (u, v) in prof]
    rings.append(ring)
  return loft(rings, cap_start=cap_start, cap_end=cap_end, bone=bone,
              ring_bones=ring_bones, part=part, flags=flags,
              importance=importance, smooth=smooth, vis=vis, lamp=lamp)


def revolve(profile_rz, sides=8, center=(0, 0, 0), axis="z", phase=0.0,
            cap_start=True, cap_end=True, bone="root", ring_bones=None,
            part=0, flags=0, importance=1.0, smooth=False, vis=0, lamp=None):
  """Revolve a list of (radius, height) pairs around the z, x, or y axis."""
  ctr = vec3(center)
  rings = []
  for r, h in profile_rz:
    ring = []
    for k in range(sides):
      ang = phase + 2.0 * math.pi * k / sides
      c, s = math.cos(ang) * r, math.sin(ang) * r
      if axis == "z":
        p = np.array([c, s, h])
      elif axis == "x":
        p = np.array([h, c, s])
      else:
        p = np.array([s, h, c])
      ring.append(p + ctr)
    rings.append(ring)
  cap0 = cap_start and profile_rz[0][0] > 1e-6
  cap1 = cap_end and profile_rz[-1][0] > 1e-6
  return loft(rings, cap_start=cap0, cap_end=cap1, bone=bone,
              ring_bones=ring_bones, part=part, flags=flags,
              importance=importance, smooth=smooth, vis=vis, lamp=lamp)


def cloth_grid(grid_pts, grid_bones=None, closed_u=False, both_sides=True,
               part=0, flags=0, importance=1.0, vis=0):
  """Build a draped cloth sheet or scarf from a 2D grid [row][col] of 3D points."""
  nrows = len(grid_pts)
  ncols = len(grid_pts[0])
  m = Mesh()
  ids = []
  for r in range(nrows):
    row = []
    for c in range(ncols):
      b = grid_bones[r][c] if grid_bones is not None else "root"
      row.append(m.add_vert(grid_pts[r][c], bone=b))
    ids.append(row)
  fl = (flags | TRI_BOTH) if both_sides else flags
  nu = ncols if closed_u else ncols - 1
  for r in range(nrows - 1):
    for c in range(nu):
      c2 = (c + 1) % ncols
      m.add_quad(ids[r][c], ids[r][c2], ids[r + 1][c2], ids[r + 1][c],
                 part=part, flags=fl, importance=importance, vis=vis)
  return m


def quad_strip(pts_a, pts_b, bone="root", part=0, flags=0, importance=1.0,
               smooth=True, flip=False, vis=0, lamp=None):
  """Build a ribbon of quads between two equal-length 3D polylines (glass, trim, spoilers)."""
  n = len(pts_a)
  assert len(pts_b) == n and n >= 2
  m = Mesh()
  if smooth:
    ia = [m.add_vert(p, bone=bone) for p in pts_a]
    ib = [m.add_vert(p, bone=bone) for p in pts_b]
    for i in range(n - 1):
      if flip:
        m.add_quad(ia[i], ib[i], ib[i + 1], ia[i + 1], part=part, flags=flags,
                   importance=importance, vis=vis, lamp=lamp)
      else:
        m.add_quad(ia[i], ia[i + 1], ib[i + 1], ib[i], part=part, flags=flags,
                   importance=importance, vis=vis, lamp=lamp)
  else:
    for i in range(n - 1):
      a0 = m.add_vert(pts_a[i], bone=bone)
      a1 = m.add_vert(pts_a[i + 1], bone=bone)
      b1 = m.add_vert(pts_b[i + 1], bone=bone)
      b0 = m.add_vert(pts_b[i], bone=bone)
      if flip:
        m.add_quad(a0, b0, b1, a1, part=part, flags=flags,
                   importance=importance, vis=vis, lamp=lamp)
      else:
        m.add_quad(a0, a1, b1, b0, part=part, flags=flags,
                   importance=importance, vis=vis, lamp=lamp)
  return m


def wheel_mesh(center, radius, width, side_sign=1.0, bone="root",
               part_tire=10, part_rim=11, part_rim_spin=None,
               vis_still=0, vis_spin=None, part_magnet=None, vis_magnet=None,
               sides=8, rim_ratio=0.66, dish=0.035, importance=1.2):
  """Build a lean low-poly car wheel centered at `center` (axis along y).

  Uses `sides` (default 8) octagon tyre tread + outer sidewall + flat recessed outer rim
  disc (~28 tris per wheel, ~112 tris for all four), keeping total car budgets crisp.
  `side_sign` is +1.0 for left (+y) wheels and -1.0 for right (-y) wheels.
  """
  cx, cy, cz = float(center[0]), float(center[1]), float(center[2])
  hw = width * 0.5
  y_out = cy + side_sign * hw
  y_in = cy - side_sign * hw
  y_hub = y_out - side_sign * dish
  r_rim = radius * rim_ratio

  m = Mesh()

  ang_step = 2.0 * math.pi / sides
  t_out = []
  t_in = []
  for k in range(sides):
    a = k * ang_step + 0.5 * ang_step
    px = cx + math.cos(a) * radius
    pz = cz + math.sin(a) * radius
    t_out.append(m.add_vert((px, y_out, pz), bone=bone))
    t_in.append(m.add_vert((px, y_in, pz), bone=bone))
  for k in range(sides):
    k2 = (k + 1) % sides
    if side_sign > 0:
      m.add_quad(t_out[k], t_in[k], t_in[k2], t_out[k2], part=part_tire,
                 importance=importance * 0.6)
    else:
      m.add_quad(t_out[k], t_out[k2], t_in[k2], t_in[k], part=part_tire,
                 importance=importance * 0.6)

  # Outer face: single flat octagon tyre sidewall + recessed rim disc (saves 16 tris/wheel!).
  def add_disc(y_face, rad, part_id, vis_id, fl, imp):
    pts = []
    for k in range(sides):
      a = k * ang_step + 0.5 * ang_step
      pts.append(m.add_vert((cx + math.cos(a) * rad, y_face, cz + math.sin(a) * rad), bone=bone))
    # (cos(a), sin(a)) in (x, z) has outward clockwise normal +y unreversed, -y reversed.
    if side_sign > 0:
      m.add_polygon_cw(pts, part=part_id, flags=fl, importance=imp, vis=vis_id)
    else:
      m.add_polygon_cw(list(reversed(pts)), part=part_id, flags=fl, importance=imp, vis=vis_id)

  # Outer tyre sidewall + rim painted together on one crisp outer wheel cap (only 6 tris/wheel!).
  add_disc(y_out, radius, part_rim, vis_still, TRI_SHINY, importance * 1.6)

  # Optional motion-blurred spinning outer wheel face (swapped in via visibility group at speed).
  if part_rim_spin is not None and vis_spin is not None:
    add_disc(y_out, radius, part_rim_spin, vis_spin, TRI_SHINY, importance * 1.4)

  # Optional magnet wheel luminous rim ring (proud of the wheel face by 1.4 cm, 6-sided = 12 tris/wheel).
  if part_magnet is not None and vis_magnet is not None:
    m_sides = 6
    m_step = 2.0 * math.pi / m_sides
    r_m0 = r_rim * 0.76
    r_m1 = r_rim * 1.08
    ym = y_out + side_sign * 0.015
    rm0, rm1 = [], []
    for k in range(m_sides):
      a = k * m_step + 0.5 * m_step
      ca, sa = math.cos(a), math.sin(a)
      rm0.append(m.add_vert((cx + ca * r_m0, ym, cz + sa * r_m0), bone=bone))
      rm1.append(m.add_vert((cx + ca * r_m1, ym, cz + sa * r_m1), bone=bone))
    for k in range(m_sides):
      k2 = (k + 1) % m_sides
      if side_sign > 0:
        m.add_quad(rm1[k], rm1[k2], rm0[k2], rm0[k], part=part_magnet,
                   importance=importance, vis=vis_magnet)
      else:
        m.add_quad(rm1[k], rm0[k], rm0[k2], rm1[k2], part=part_magnet,
                   importance=importance, vis=vis_magnet)

  return m
