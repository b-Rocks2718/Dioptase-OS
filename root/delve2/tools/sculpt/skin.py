"""Automatic chart UV packing, 3D spatial painting, palette quantization, and mipmaps.

Clusters mesh triangles by part and surface normal into distortion-free planar charts,
packs them into a 128x128 or 64x64 atlas with 2-texel seam dilation, evaluates a user
paint(P, N, part, hidden) function in 3D space, quantizes into a 255-colour 5-bit
palette with per-entry shine floors, and lays out the exact page-aligned skin format
from pictures-brief.md.
"""

import math
import numpy as np
from .math3d import normalize


def compute_cavity(verts, tris, n_rays=16, max_dist=0.6, seed=13):
  """Estimate per-vertex cavity/occlusion in [0, 1] (0 open, 1 deep crevice).

  Uses Fibonacci hemisphere rays around each vertex normal tested against mesh triangles
  (fast enough for <= 1200 tris and produces natural dirt/mortar darkening in joints).
  """
  v = np.asarray(verts, dtype=np.float64)
  t = np.asarray(tris, dtype=np.int32)
  nv = len(v)
  nt = len(t)
  if nv == 0 or nt == 0:
    return np.zeros(nv, dtype=np.float64)

  # Vertex normals (clockwise outward => (c-a) x (b-a)).
  a = v[t[:, 0]]
  b = v[t[:, 1]]
  c = v[t[:, 2]]
  fn = np.cross(c - a, b - a)
  vn = np.zeros_like(v)
  np.add.at(vn, t[:, 0], fn)
  np.add.at(vn, t[:, 1], fn)
  np.add.at(vn, t[:, 2], fn)
  vn = normalize(vn)

  # Triangle edges and AABBs for fast ray-triangle pruning.
  e1 = b - a
  e2 = c - a
  tri_min = np.minimum(np.minimum(a, b), c)
  tri_max = np.maximum(np.maximum(a, b), c)

  # Golden-angle hemisphere sample directions in local tangent space (z > 0).
  ga = math.pi * (3.0 - math.sqrt(5.0))
  hemi = np.zeros((n_rays, 3), dtype=np.float64)
  for i in range(n_rays):
    z = (i + 0.5) / n_rays
    r = math.sqrt(max(0.0, 1.0 - z * z))
    th = ga * i + seed
    hemi[i] = [math.cos(th) * r, math.sin(th) * r, z]

  # Build per-vertex tangent frame.
  up_alt = np.where(np.abs(vn[:, 2:3]) < 0.9, np.array([0.0, 0.0, 1.0]), np.array([1.0, 0.0, 0.0]))
  tx = normalize(np.cross(up_alt, vn))
  ty = np.cross(vn, tx)

  # Evaluate rays in chunks of vertices to keep memory tiny (<20 MB).
  hits = np.zeros(nv, dtype=np.float64)
  eps = 1e-4
  chunk = 64
  for start in range(0, nv, chunk):
    end = min(start + chunk, nv)
    m = end - start
    orig = v[start:end] + vn[start:end] * 0.008  # (m, 3)
    # Ray dirs (m, n_rays, 3).
    dirs = (
        hemi[None, :, 0:1] * tx[start:end, None, :]
        + hemi[None, :, 1:2] * ty[start:end, None, :]
        + hemi[None, :, 2:3] * vn[start:end, None, :]
    )
    # Flatten to (R, 3).
    R = m * n_rays
    ro = np.repeat(orig, n_rays, axis=0)
    rd = dirs.reshape(R, 3)

    # Broad-phase: check against vertex chunk bounding box expanded by max_dist.
    bmin = orig.min(axis=0) - max_dist
    bmax = orig.max(axis=0) + max_dist
    cand = np.where(np.all(tri_max >= bmin, axis=1) & np.all(tri_min <= bmax, axis=1))[0]
    if len(cand) == 0:
      continue

    ca = a[cand]
    ce1 = e1[cand]
    ce2 = e2[cand]
    hit_any = np.zeros(R, dtype=bool)

    # Moller-Trumbore over candidate triangles in sub-batches.
    t_step = 128
    for ts in range(0, len(cand), t_step):
      te = min(ts + t_step, len(cand))
      # Shapes: rd (R, 1, 3), e2 (1, K, 3)
      e1_b = ce1[ts:te][None, :, :]
      e2_b = ce2[ts:te][None, :, :]
      a_b = ca[ts:te][None, :, :]

      h = np.cross(rd[:, None, :], e2_b)
      det = np.sum(e1_b * h, axis=-1)
      valid = np.abs(det) > 1e-8
      inv_det = np.where(valid, 1.0 / np.where(valid, det, 1.0), 0.0)
      s = ro[:, None, :] - a_b
      u = np.sum(s * h, axis=-1) * inv_det
      q = np.cross(s, e1_b)
      vv = np.sum(rd[:, None, :] * q, axis=-1) * inv_det
      tt = np.sum(e2_b * q, axis=-1) * inv_det

      ok = valid & (u >= 0.0) & (vv >= 0.0) & (u + vv <= 1.0) & (tt > eps) & (tt < max_dist)
      hit_any |= np.any(ok, axis=1)

    hits[start:end] = hit_any.reshape(m, n_rays).mean(axis=1)

  return hits


def _project_chart(verts, tris, tri_ids, chart_n):
  """Project a group of triangles onto chart_n's tangent plane, returning 2D coords per tri."""
  up_alt = np.array([0.0, 0.0, 1.0]) if abs(chart_n[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
  u_axis = normalize(np.cross(up_alt, chart_n))
  v_axis = normalize(np.cross(chart_n, u_axis))
  # Verify projected triangles have consistent positive 2D area.
  p2 = {}
  for ti in tri_ids:
    a, b, c = tris[ti]
    va, vb, vc = verts[a], verts[b], verts[c]
    ua = np.array([np.dot(va, u_axis), np.dot(va, v_axis)])
    ub = np.array([np.dot(vb, u_axis), np.dot(vb, v_axis)])
    uc = np.array([np.dot(vc, u_axis), np.dot(vc, v_axis)])
    p2[ti] = (ua, ub, uc)
  return p2, u_axis, v_axis


def _segments_intersect_2d(p1, p2, q1, q2, eps=1e-7):
  """True if two 2D segments strictly cross in their interiors."""
  def cross2(a, b):
    """Return the 2D scalar cross product of vectors `a` and `b`."""
    return a[0] * b[1] - a[1] * b[0]
  r = p2 - p1
  s = q2 - q1
  denom = cross2(r, s)
  if abs(denom) < eps:
    return False
  qp = q1 - p1
  t = cross2(qp, s) / denom
  u = cross2(qp, r) / denom
  return (eps < t < 1.0 - eps) and (eps < u < 1.0 - eps)


def _tris_overlap_2d(t1, t2, eps=1e-6):
  """Conservative 2D triangle interior overlap check for chart packing safety."""
  # Quick AABB reject.
  x1 = [t1[0][0], t1[1][0], t1[2][0]]
  y1 = [t1[0][1], t1[1][1], t1[2][1]]
  x2 = [t2[0][0], t2[1][0], t2[2][0]]
  y2 = [t2[0][1], t2[1][1], t2[2][1]]
  if max(x1) <= min(x2) + eps or max(x2) <= min(x1) + eps:
    return False
  if max(y1) <= min(y2) + eps or max(y2) <= min(y1) + eps:
    return False

  # Edge intersection check.
  for i in range(3):
    a1, a2 = t1[i], t1[(i + 1) % 3]
    for j in range(3):
      b1, b2 = t2[j], t2[(j + 1) % 3]
      if _segments_intersect_2d(a1, a2, b1, b2):
        return True

  # Centroid containment check.
  def pt_in_tri(p, tri):
    a, b, c = tri
    v0, v1, v2 = c - a, b - a, p - a
    d00, d01, d02 = np.dot(v0, v0), np.dot(v0, v1), np.dot(v0, v2)
    d11, d12 = np.dot(v1, v1), np.dot(v1, v2)
    denom = d00 * d11 - d01 * d01
    if abs(denom) < 1e-12:
      return False
    inv = 1.0 / denom
    u = (d11 * d02 - d01 * d12) * inv
    v = (d00 * d12 - d01 * d02) * inv
    return (u > eps) and (v > eps) and (u + v < 1.0 - eps)

  c1 = (t1[0] + t1[1] + t1[2]) / 3.0
  c2 = (t2[0] + t2[1] + t2[2]) / 3.0
  return pt_in_tri(c1, t2) or pt_in_tri(c2, t1)


def build_charts(verts, tris, parts, importance, flags):
  """Cluster connected triangles of the same part and similar normal into flat UV charts."""
  nt = len(tris)
  if nt == 0:
    return []

  a = verts[tris[:, 0]]
  b = verts[tris[:, 1]]
  c = verts[tris[:, 2]]
  raw_n = np.cross(c - a, b - a)
  areas = 0.5 * np.linalg.norm(raw_n, axis=-1)
  fn = np.where(areas[:, None] > 1e-12, raw_n / np.maximum(2.0 * areas[:, None], 1e-12),
                np.array([0.0, 0.0, 1.0]))

  # Build triangle adjacency by shared undirected vertex-position edge (handles split verts).
  # Quantize positions to 1e-4 m so faceted rock faces on the same plane stay distinct
  # while coplanar quads share an edge.
  def qpos(p):
    return (int(round(p[0] * 10000)), int(round(p[1] * 10000)), int(round(p[2] * 10000)))

  edge_map = {}
  adj = [[] for _ in range(nt)]
  for ti in range(nt):
    v0, v1, v2 = tris[ti]
    q = (qpos(verts[v0]), qpos(verts[v1]), qpos(verts[v2]))
    for k in range(3):
      p_a, p_b = q[k], q[(k + 1) % 3]
      ek = (p_a, p_b) if p_a < p_b else (p_b, p_a)
      if ek in edge_map:
        for other in edge_map[ek]:
          adj[ti].append(other)
          adj[other].append(ti)
        edge_map[ek].append(ti)
      else:
        edge_map[ek] = [ti]

  visited = np.zeros(nt, dtype=bool)
  order = np.argsort(-areas)
  charts = []

  for seed in order:
    if visited[seed]:
      continue
    visited[seed] = True
    seed_part = int(parts[seed])
    seed_imp = float(importance[seed])
    seed_fl = int(flags[seed])
    chart_tris = [int(seed)]
    norm_sum = fn[seed] * max(areas[seed], 1e-6)
    chart_n = normalize(norm_sum)
    p2_map, u_ax, v_ax = _project_chart(verts, tris, chart_tris, chart_n)

    queue = list(adj[seed])
    while queue:
      cand = queue.pop(0)
      if visited[cand]:
        continue
      if int(parts[cand]) != seed_part or int(flags[cand]) != seed_fl:
        continue
      if abs(float(importance[cand]) - seed_imp) > 0.15:
        continue
      # Keep chart flat enough for low distortion (< ~48 degrees from chart normal).
      if float(np.dot(fn[cand], chart_n)) < 0.66:
        continue
      # Project candidate onto current chart plane and verify no foldover or overlap.
      va, vb, vc = verts[tris[cand, 0]], verts[tris[cand, 1]], verts[tris[cand, 2]]
      cand_2d = (
          np.array([np.dot(va, u_ax), np.dot(va, v_ax)]),
          np.array([np.dot(vb, u_ax), np.dot(vb, v_ax)]),
          np.array([np.dot(vc, u_ax), np.dot(vc, v_ax)]),
      )
      area2d = abs((cand_2d[1][0] - cand_2d[0][0]) * (cand_2d[2][1] - cand_2d[0][1])
                   - (cand_2d[2][0] - cand_2d[0][0]) * (cand_2d[1][1] - cand_2d[0][1]))
      if area2d < 1e-9:
        continue
      overlaps = False
      for existing in p2_map.values():
        if _tris_overlap_2d(cand_2d, existing):
          overlaps = True
          break
      if overlaps:
        continue

      visited[cand] = True
      chart_tris.append(int(cand))
      p2_map[int(cand)] = cand_2d
      norm_sum = norm_sum + fn[cand] * max(areas[cand], 1e-6)
      for nb in adj[cand]:
        if not visited[nb]:
          queue.append(nb)

    # Rotate chart 2D coords to minimize bounding-box area (try 8 angles).
    all_2d = np.array([pt for tri in p2_map.values() for pt in tri], dtype=np.float64)
    best_ang = 0.0
    best_box = 1e18
    for k in range(8):
      ang = k * (math.pi / 16.0)
      ca, sa = math.cos(ang), math.sin(ang)
      rx = all_2d[:, 0] * ca - all_2d[:, 1] * sa
      ry = all_2d[:, 0] * sa + all_2d[:, 1] * ca
      w = float(rx.max() - rx.min())
      h = float(ry.max() - ry.min())
      if w * h < best_box:
        best_box = w * h
        best_ang = ang
    ca, sa = math.cos(best_ang), math.sin(best_ang)
    rot_map = {}
    xs, ys = [], []
    for ti, (pa, pb, pc) in p2_map.items():
      def r2(p):
        """Rotate 2D UV point `p` by the candidate packing angle (ca, sa)."""
        return np.array([p[0] * ca - p[1] * sa, p[0] * sa + p[1] * ca])
      ra, rb, rc = r2(pa), r2(pb), r2(pc)
      rot_map[ti] = (ra, rb, rc)
      xs.extend([ra[0], rb[0], rc[0]])
      ys.extend([ra[1], rb[1], rc[1]])
    min_x, max_x = min(xs), max(xs)
    min_y, max_y = min(ys), max(ys)
    # Shift to origin and scale by sqrt(importance).
    imp_scale = math.sqrt(max(seed_imp, 0.2))
    w = max((max_x - min_x) * imp_scale, 1e-5)
    h = max((max_y - min_y) * imp_scale, 1e-5)
    norm_map = {}
    for ti, (ra, rb, rc) in rot_map.items():
      norm_map[ti] = (
          np.array([(ra[0] - min_x) * imp_scale, (ra[1] - min_y) * imp_scale]),
          np.array([(rb[0] - min_x) * imp_scale, (rb[1] - min_y) * imp_scale]),
          np.array([(rc[0] - min_x) * imp_scale, (rc[1] - min_y) * imp_scale]),
      )
    charts.append({
        "tris": chart_tris,
        "uv2d": norm_map,
        "w": w,
        "h": h,
        "part": seed_part,
        "flags": seed_fl,
    })

  return charts


def _try_pack_shelves(charts, scale, tex_size, pad=2):
  """Try shelf-packing charts scaled by `scale` into tex_size x tex_size with gutter `pad`."""
  # Sort tallest first for tight shelves.
  items = []
  for idx, ch in enumerate(charts):
    pw = max(2, int(math.ceil(ch["w"] * scale)))
    ph = max(2, int(math.ceil(ch["h"] * scale)))
    # Orient wider-than-tall if helpful, keeping track of rotation.
    rot = False
    if ph > pw:
      pw, ph = ph, pw
      rot = True
    if pw + 2 * pad > tex_size or ph + 2 * pad > tex_size:
      return None
    items.append((ph, pw, idx, rot))
  items.sort(key=lambda x: (-x[0], -x[1]))

  placements = {}
  x = pad
  y = pad
  shelf_h = 0
  for ph, pw, idx, rot in items:
    if x + pw + pad > tex_size:
      x = pad
      y += shelf_h + pad
      shelf_h = 0
    if y + ph + pad > tex_size:
      return None
    placements[idx] = (x, y, pw, ph, rot)
    x += pw + pad
    if ph > shelf_h:
      shelf_h = ph
  return placements


def pack_uvs(verts, tris, parts, importance, flags, tex_size=128):
  """Generate non-overlapping integer texel UVs (ntri, 3, 2) for all triangles."""
  charts = build_charts(verts, tris, parts, importance, flags)
  if not charts:
    return np.zeros((0, 3, 2), dtype=np.uint8), []

  # Binary search maximum uniform texel scale that fits in tex_size x tex_size.
  total_area = sum(ch["w"] * ch["h"] for ch in charts)
  hi = math.sqrt((tex_size * tex_size * 1.4) / max(total_area, 1e-9))
  lo = 0.01
  best_scale = lo
  best_pack = None
  for _ in range(28):
    mid = 0.5 * (lo + hi)
    pack = _try_pack_shelves(charts, mid, tex_size, pad=2)
    if pack is not None:
      best_scale = mid
      best_pack = pack
      lo = mid
    else:
      hi = mid

  # Fallback with pad=1 if extremely high triangle count (e.g. 900-tri boss).
  if best_pack is None:
    lo, hi = 0.01, math.sqrt((tex_size * tex_size) / max(total_area, 1e-9))
    for _ in range(28):
      mid = 0.5 * (lo + hi)
      pack = _try_pack_shelves(charts, mid, tex_size, pad=1)
      if pack is not None:
        best_scale = mid
        best_pack = pack
        lo = mid
      else:
        hi = mid

  assert best_pack is not None, "Failed to pack figure UVs into skin atlas"

  uvs = np.zeros((len(tris), 3, 2), dtype=np.float64)
  for idx, ch in enumerate(charts):
    ox, oy, pw, ph, rot = best_pack[idx]
    for ti, (pa, pb, pc) in ch["uv2d"].items():
      for k, p in enumerate((pa, pb, pc)):
        if rot:
          u = ox + p[1] * best_scale
          v = oy + p[0] * best_scale
        else:
          u = ox + p[0] * best_scale
          v = oy + p[1] * best_scale
        uvs[ti, k, 0] = np.clip(u, 0.0, tex_size - 1.0)
        uvs[ti, k, 1] = np.clip(v, 0.0, tex_size - 1.0)

  # Round UVs to integer texels as required by FigTri (unsigned char ua, va, ...).
  uvs_u8 = np.clip(np.rint(uvs), 0, tex_size - 1).astype(np.uint8)
  return uvs_u8, charts


def paint_skin(verts, tris, parts, uvs, paint_fn, tex_size=128, cavity=None):
  """Rasterize 3D surface geometry into the UV atlas and evaluate paint_fn in 3D space.

  paint_fn(P, N, part, hidden) receives:
    P: (K, 3) float64 world resting position in metres
    N: (K, 3) float64 unit surface normal
    part: (K,) uint8 body part ID
    hidden: (K,) float64 cavity score in [0, 1]
  and returns:
    rgb: (K, 3) float64 in [0, 1]
    shine: (K,) uint8 in {0, 8, 12, 14, 15}
    (or optional 3rd return alpha (K,) bool where False marks colour-0 holes).
  """
  if cavity is None:
    cavity = compute_cavity(verts, tris)

  # Compute per-triangle flat normal and per-vertex smooth normal.
  a = verts[tris[:, 0]]
  b = verts[tris[:, 1]]
  c = verts[tris[:, 2]]
  fn = normalize(np.cross(c - a, b - a))

  pos_buf = np.zeros((tex_size, tex_size, 3), dtype=np.float64)
  nrm_buf = np.zeros((tex_size, tex_size, 3), dtype=np.float64)
  part_buf = np.zeros((tex_size, tex_size), dtype=np.uint8)
  hid_buf = np.zeros((tex_size, tex_size), dtype=np.float64)
  valid = np.zeros((tex_size, tex_size), dtype=bool)

  # Rasterize each triangle into texel centers (u + 0.5, v + 0.5) using exact integer UVs.
  for ti in range(len(tris)):
    u0, v0 = float(uvs[ti, 0, 0]), float(uvs[ti, 0, 1])
    u1, v1 = float(uvs[ti, 1, 0]), float(uvs[ti, 1, 1])
    u2, v2 = float(uvs[ti, 2, 0]), float(uvs[ti, 2, 1])

    x0 = max(0, int(math.floor(min(u0, u1, u2))) - 1)
    x1 = min(tex_size - 1, int(math.ceil(max(u0, u1, u2))) + 1)
    y0 = max(0, int(math.floor(min(v0, v1, v2))) - 1)
    y1 = min(tex_size - 1, int(math.ceil(max(v0, v1, v2))) + 1)

    xs = np.arange(x0, x1 + 1, dtype=np.float64)
    ys = np.arange(y0, y1 + 1, dtype=np.float64)
    gx, gy = np.meshgrid(xs, ys)

    denom = (v1 - v2) * (u0 - u2) + (u2 - u1) * (v0 - v2)
    if abs(denom) < 1e-6:
      # Degenerate tiny triangle: paint its rounded vertex texels directly.
      for k in range(3):
        ux, vy = int(uvs[ti, k, 0]), int(uvs[ti, k, 1])
        pos_buf[vy, ux] = verts[tris[ti, k]]
        nrm_buf[vy, ux] = fn[ti]
        part_buf[vy, ux] = parts[ti]
        hid_buf[vy, ux] = cavity[tris[ti, k]]
        valid[vy, ux] = True
      continue

    w0 = ((v1 - v2) * (gx - u2) + (u2 - u1) * (gy - v2)) / denom
    w1 = ((v2 - v0) * (gx - u2) + (u0 - u2) * (gy - v2)) / denom
    w2 = 1.0 - w0 - w1

    # Slight 0.5-texel tolerance so shared edges and triangle corners are always covered.
    tol = -0.35 / max(math.sqrt(abs(denom)), 1.0)
    mask = (w0 >= tol) & (w1 >= tol) & (w2 >= tol)
    if not np.any(mask):
      # Ensure at least the centroid texel is painted.
      cx = int(np.clip(round((u0 + u1 + u2) / 3.0), 0, tex_size - 1))
      cy = int(np.clip(round((v0 + v1 + v2) / 3.0), 0, tex_size - 1))
      pos_buf[cy, cx] = (a[ti] + b[ti] + c[ti]) / 3.0
      nrm_buf[cy, cx] = fn[ti]
      part_buf[cy, cx] = parts[ti]
      hid_buf[cy, cx] = float(cavity[tris[ti]].mean())
      valid[cy, cx] = True
      continue

    # Clamp barycentrics to [0, 1] for margin pixels so 3D positions stay on the triangle.
    cw0 = np.clip(w0[mask], 0.0, 1.0)
    cw1 = np.clip(w1[mask], 0.0, 1.0)
    cw2 = np.clip(w2[mask], 0.0, 1.0)
    csum = np.maximum(cw0 + cw1 + cw2, 1e-12)
    cw0 /= csum
    cw1 /= csum
    cw2 /= csum

    yy, xx = np.where(mask)
    yy = yy + y0
    xx = xx + x0
    pos_buf[yy, xx] = cw0[:, None] * a[ti] + cw1[:, None] * b[ti] + cw2[:, None] * c[ti]
    nrm_buf[yy, xx] = fn[ti]
    part_buf[yy, xx] = parts[ti]
    hid_buf[yy, xx] = (
        cw0 * cavity[tris[ti, 0]] + cw1 * cavity[tris[ti, 1]] + cw2 * cavity[tris[ti, 2]]
    )
    valid[yy, xx] = True

  # Evaluate paint_fn on all valid texels in one vectorized batch.
  rgb = np.zeros((tex_size, tex_size, 3), dtype=np.float64)
  shine = np.zeros((tex_size, tex_size), dtype=np.uint8)
  opaque = np.zeros((tex_size, tex_size), dtype=bool)

  vy, vx = np.where(valid)
  if len(vy) > 0:
    res = paint_fn(pos_buf[vy, vx], nrm_buf[vy, vx], part_buf[vy, vx], hid_buf[vy, vx])
    if len(res) == 3:
      c_rgb, c_sh, c_op = res
    else:
      c_rgb, c_sh = res
      c_op = np.ones(len(vy), dtype=bool)
    rgb[vy, vx] = np.clip(c_rgb, 0.0, 1.0)
    shine[vy, vx] = _snap_shine(c_sh)
    opaque[vy, vx] = c_op.astype(bool)

  # Carry seam colors outward by 2 texels into gutter pixels so nothing bleeds through.
  filled = valid.copy()
  for _ in range(2):
    new_rgb = rgb.copy()
    new_sh = shine.copy()
    new_op = opaque.copy()
    new_filled = filled.copy()
    ey, ex = np.where(~filled)
    for y, x in zip(ey, ex):
      acc = np.zeros(3, dtype=np.float64)
      cnt = 0
      best_sh = 0
      op_cnt = 0
      for dy in (-1, 0, 1):
        ny = y + dy
        if ny < 0 or ny >= tex_size:
          continue
        for dx in (-1, 0, 1):
          nx = x + dx
          if nx < 0 or nx >= tex_size or (dx == 0 and dy == 0):
            continue
          if filled[ny, nx]:
            acc += rgb[ny, nx]
            cnt += 1
            if shine[ny, nx] > best_sh:
              best_sh = int(shine[ny, nx])
            if opaque[ny, nx]:
              op_cnt += 1
      if cnt > 0:
        new_rgb[y, x] = acc / cnt
        new_sh[y, x] = best_sh
        new_op[y, x] = op_cnt * 2 >= cnt
        new_filled[y, x] = True
    rgb, shine, opaque, filled = new_rgb, new_sh, new_op, new_filled

  return rgb, shine, opaque


def _snap_shine(sh):
  """Snap arbitrary shine levels to the allowed 5-bit set {0, 16, 20, 24, 28, 31}."""
  arr = np.asarray(sh, dtype=np.int32)
  out = np.zeros_like(arr, dtype=np.uint8)
  out[arr >= 8] = 16
  out[arr >= 18] = 20
  out[arr >= 22] = 24
  out[arr >= 26] = 28
  out[arr >= 30] = 31
  return out


def _median_cut(colors, max_colors):
  """Quantize (K, 3) float colors in [0, 1] into at most max_colors palette centers."""
  if len(colors) == 0 or max_colors <= 0:
    return np.zeros((0, 3), dtype=np.float64)
  # Deduplicate at 5-bit resolution first.
  q5 = np.clip(np.rint(colors * 31.0), 0, 31).astype(np.int32)
  uniq = np.unique(q5, axis=0)
  if len(uniq) <= max_colors:
    return uniq.astype(np.float64) / 31.0

  boxes = [colors]
  while len(boxes) < max_colors:
    # Split the box with largest weighted color range.
    best_i = -1
    best_score = -1.0
    for i, b in enumerate(boxes):
      if len(b) < 2:
        continue
      rng = b.max(axis=0) - b.min(axis=0)
      score = float(rng.max()) * math.sqrt(len(b))
      if score > best_score:
        best_score = score
        best_i = i
    if best_i < 0 or best_score < 1e-5:
      break
    b = boxes.pop(best_i)
    axis = int(np.argmax(b.max(axis=0) - b.min(axis=0)))
    order = np.argsort(b[:, axis])
    mid = len(order) // 2
    boxes.append(b[order[:mid]])
    boxes.append(b[order[mid:]])

  centers = np.array([b.mean(axis=0) for b in boxes], dtype=np.float64)
  return centers


def quantize_and_build_skin(rgb, shine, opaque):
  """Build 256-entry palette, indexed image, and 64/32/16 mipmaps in exact page format.

  Palette word layout (pictures-brief.md + 32-step light update):
    red (0..31) in bits 1..5, green in 11..15, blue in 21..25,
    least light (0, 16, 20, 24, 28, 31) in all three of bits 6..10, 16..20, 26..30.
    Bits 0 and 31 are 0. Entry 0 is 0 (transparent hole).
  """
  tex_size = rgb.shape[0]
  assert tex_size in (64, 128), f"Skin size must be 64 or 128, got {tex_size}"

  # Partition opaque pixels by shine level and budget the 255 palette entries.
  levels = [0, 16, 20, 24, 28, 31]
  present = {}
  for lv in levels:
    mask = opaque & (shine == lv)
    if np.any(mask):
      present[lv] = rgb[mask]

  budgets = {}
  remaining = 255
  # Give every glowing level at least a guaranteed slice so crystals/eyes stay vivid.
  glow_levels = [lv for lv in present if lv > 0]
  for lv in glow_levels:
    n_px = len(present[lv])
    share = max(8, min(32, int(round(255 * n_px / max(int(opaque.sum()), 1)))))
    budgets[lv] = share
    remaining -= share
  if 0 in present:
    budgets[0] = max(1, remaining)
  elif glow_levels:
    budgets[glow_levels[0]] += remaining

  pal_rgb = np.zeros((256, 3), dtype=np.float64)
  pal_shine = np.zeros(256, dtype=np.uint8)
  pal_words = np.zeros(256, dtype=np.uint32)
  cursor = 1

  level_ranges = {}
  for lv in levels:
    if lv not in present:
      continue
    centers = _median_cut(present[lv], min(budgets[lv], 256 - cursor))
    start = cursor
    for c in centers:
      if cursor >= 256:
        break
      r5 = int(np.clip(round(c[0] * 31.0), 0, 31))
      g5 = int(np.clip(round(c[1] * 31.0), 0, 31))
      b5 = int(np.clip(round(c[2] * 31.0), 0, 31))
      pal_rgb[cursor] = [r5 / 31.0, g5 / 31.0, b5 / 31.0]
      pal_shine[cursor] = lv
      s = int(lv) & 31
      pal_words[cursor] = (
          (r5 << 1) | (g5 << 11) | (b5 << 21)
          | (s << 6) | (s << 16) | (s << 26)
      )
      cursor += 1
    level_ranges[lv] = (start, cursor)

  def map_to_palette(img_rgb, img_shine, img_op):
    """Quantize each opaque texel to the nearest palette entry within its own least-light band."""
    h, w = img_op.shape
    idx = np.zeros((h, w), dtype=np.uint8)
    for lv, (st, en) in level_ranges.items():
      if en <= st:
        continue
      mask = img_op & (img_shine == lv)
      if not np.any(mask):
        continue
      pts = img_rgb[mask]
      cand = pal_rgb[st:en]
      # Perceptual RGB distance (3, 4, 2 weights matching geode2/assets.c).
      diff = pts[:, None, :] - cand[None, :, :]
      dist = diff[..., 0] ** 2 * 3.0 + diff[..., 1] ** 2 * 4.0 + diff[..., 2] ** 2 * 2.0
      idx[mask] = (st + np.argmin(dist, axis=1)).astype(np.uint8)
    return idx

  def downsample_2x(img_rgb, img_sh, img_op):
    """Box-filter a mipmap level by 2x in linear light over opaque subtexels, preserving peak shine."""
    h, w = img_op.shape
    nh, nw = h // 2, w // 2
    r4 = img_rgb.reshape(nh, 2, nw, 2, 3)
    s4 = img_sh.reshape(nh, 2, nw, 2)
    o4 = img_op.reshape(nh, 2, nw, 2)
    # Linear average of opaque subtexels (approximate gamma 2.0).
    lin = (r4 * r4) * o4[..., None]
    ocnt = o4.sum(axis=(1, 3))
    out_op = ocnt >= 2
    mean_lin = lin.sum(axis=(1, 3)) / np.maximum(ocnt[..., None], 1)
    out_rgb = np.sqrt(np.clip(mean_lin, 0.0, 1.0))
    # Gentle sharpening pass so stone seams survive downsampling.
    if nh >= 16:
      blur = (
          np.roll(out_rgb, 1, axis=0) + np.roll(out_rgb, -1, axis=0)
          + np.roll(out_rgb, 1, axis=1) + np.roll(out_rgb, -1, axis=1)
      ) * 0.25
      out_rgb = np.clip(out_rgb + 0.15 * (out_rgb - blur), 0.0, 1.0)
    # If >= 2 subtexels shine, keep their highest shine level; otherwise 0.
    sh_cnt = (s4 > 0).sum(axis=(1, 3))
    max_sh = s4.max(axis=(1, 3))
    out_sh = np.where(sh_cnt >= 2, max_sh, 0).astype(np.uint8)
    # Snap out_sh to an available level in level_ranges.
    for y_sh in np.unique(out_sh):
      if y_sh not in level_ranges:
        best_lv = min(level_ranges.keys(), key=lambda lv: abs(int(lv) - int(y_sh)))
        out_sh[out_sh == y_sh] = best_lv
    return out_rgb, out_sh, out_op

  mips = {}
  cur_rgb, cur_sh, cur_op = rgb, shine, opaque
  size = tex_size
  while size >= 16:
    mips[size] = map_to_palette(cur_rgb, cur_sh, cur_op)
    if size > 16:
      cur_rgb, cur_sh, cur_op = downsample_2x(cur_rgb, cur_sh, cur_op)
    size //= 2

  # Pack exact page layout from pictures-brief.md.
  page0 = bytearray(4096)
  page0[0:1024] = pal_words.astype("<u4").tobytes()
  page0[1024:1280] = mips[16].tobytes()
  page0[1280:2304] = mips[32].tobytes()
  page1 = mips[64].tobytes()
  assert len(page1) == 4096
  if tex_size == 128:
    pages25 = mips[128].tobytes()
    assert len(pages25) == 16384
    skin_bytes = bytes(page0) + page1 + pages25
  else:
    skin_bytes = bytes(page0) + page1

  return skin_bytes, pal_words, mips[tex_size]
