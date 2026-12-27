"""Vector, matrix, rotation, easing, and procedural 3D noise helpers for DELVE 2 figures.

All figure geometry lives in right-handed metres during sculpting (+x forward, +y left,
+z up, standing on z = 0) and is converted to engine units (256 per metre) when packed.
"""

import math
import numpy as np


def vec3(x, y=None, z=None):
  """Create a float64 3-vector from three numbers or an iterable."""
  if y is None:
    return np.asarray(x, dtype=np.float64).reshape(3)
  return np.array([float(x), float(y), float(z)], dtype=np.float64)


def normalize(v, eps=1e-12):
  """Return unit vector(s) along the last axis; zero vectors remain zero."""
  arr = np.asarray(v, dtype=np.float64)
  n = np.linalg.norm(arr, axis=-1, keepdims=True)
  return np.where(n > eps, arr / np.maximum(n, eps), 0.0)


def rot_x(deg):
  """3x3 rotation matrix around +x by degrees."""
  r = math.radians(deg)
  c, s = math.cos(r), math.sin(r)
  return np.array([[1.0, 0.0, 0.0], [0.0, c, -s], [0.0, s, c]], dtype=np.float64)


def rot_y(deg):
  """3x3 rotation matrix around +y by degrees."""
  r = math.radians(deg)
  c, s = math.cos(r), math.sin(r)
  return np.array([[c, 0.0, s], [0.0, 1.0, 0.0], [-s, 0.0, c]], dtype=np.float64)


def rot_z(deg):
  """3x3 rotation matrix around +z by degrees."""
  r = math.radians(deg)
  c, s = math.cos(r), math.sin(r)
  return np.array([[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]], dtype=np.float64)


def euler_xyz(rx, ry, rz):
  """Compose intrinsic Z*Y*X rotation matrix from Euler angles in degrees."""
  return rot_z(rz) @ rot_y(ry) @ rot_x(rx)


def rot_axis(axis, deg):
  """Rodrigues 3x3 rotation matrix about an arbitrary axis in degrees."""
  a = normalize(vec3(axis))
  if np.dot(a, a) < 1e-12:
    return np.eye(3, dtype=np.float64)
  r = math.radians(deg)
  c, s = math.cos(r), math.sin(r)
  x, y, z = a
  k = np.array([[0.0, -z, y], [z, 0.0, -x], [-y, x, 0.0]], dtype=np.float64)
  return np.eye(3) * c + s * k + (1.0 - c) * np.outer(a, a)


def basis_from_dir(forward, up_hint=(0.0, 0.0, 1.0)):
  """Build an orthonormal (right, left, up) or (fwd, left, up) frame aligned to forward."""
  f = normalize(vec3(forward))
  u = vec3(up_hint)
  if abs(np.dot(f, normalize(u))) > 0.98:
    u = vec3(1.0, 0.0, 0.0)
  left = normalize(np.cross(u, f))
  up = normalize(np.cross(f, left))
  return f, left, up


def smoothstep(edge0, edge1, x):
  """Hermite smoothstep clamped to [0, 1]."""
  t = np.clip((x - edge0) / np.maximum(edge1 - edge0, 1e-12), 0.0, 1.0)
  return t * t * (3.0 - 2.0 * t)


def ease(t, kind="smooth"):
  """Map t in [0, 1] through a named animation timing curve."""
  t = float(np.clip(t, 0.0, 1.0))
  if kind == "linear":
    return t
  if kind == "smooth":
    return t * t * (3.0 - 2.0 * t)
  if kind == "smoother":
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)
  if kind == "ease_in":
    return t * t
  if kind == "ease_in3":
    return t * t * t
  if kind == "ease_out":
    u = 1.0 - t
    return 1.0 - u * u
  if kind == "ease_out3":
    u = 1.0 - t
    return 1.0 - u * u * u
  if kind == "snap":
    return 1.0 - (1.0 - t) ** 4
  if kind == "anticipate":
    c1 = 1.70158
    return (c1 + 1.0) * t * t * t - c1 * t * t
  if kind == "overshoot":
    c1 = 1.70158
    u = t - 1.0
    return 1.0 + (c1 + 1.0) * u * u * u + c1 * u * u
  return t


def _hash3(ix, iy, iz, seed):
  """Deterministic integer hash returning float in [0, 1) for integer lattice points."""
  h = (
      ix.astype(np.int64) * 374761393
      + iy.astype(np.int64) * 668265263
      + iz.astype(np.int64) * 2147483647
      + np.int64(seed) * 1274126177
  )
  h = (h ^ (h >> 13)) * 1274126177
  h = h ^ (h >> 16)
  return ((h & 0xFFFFFF).astype(np.float64)) / float(0x1000000)


def value_noise3(pts, scale=1.0, seed=0):
  """Smooth 3D value noise in [0, 1] evaluated at an array of points (..., 3)."""
  p = np.asarray(pts, dtype=np.float64) * scale
  i0 = np.floor(p).astype(np.int64)
  f = p - i0
  u = f * f * (3.0 - 2.0 * f)
  ix, iy, iz = i0[..., 0], i0[..., 1], i0[..., 2]
  ux, uy, uz = u[..., 0], u[..., 1], u[..., 2]

  c000 = _hash3(ix, iy, iz, seed)
  c100 = _hash3(ix + 1, iy, iz, seed)
  c010 = _hash3(ix, iy + 1, iz, seed)
  c110 = _hash3(ix + 1, iy + 1, iz, seed)
  c001 = _hash3(ix, iy, iz + 1, seed)
  c101 = _hash3(ix + 1, iy, iz + 1, seed)
  c011 = _hash3(ix, iy + 1, iz + 1, seed)
  c111 = _hash3(ix + 1, iy + 1, iz + 1, seed)

  c00 = c000 + (c100 - c000) * ux
  c10 = c010 + (c110 - c010) * ux
  c01 = c001 + (c101 - c001) * ux
  c11 = c011 + (c111 - c011) * ux
  c0 = c00 + (c10 - c00) * uy
  c1 = c01 + (c11 - c01) * uy
  return c0 + (c1 - c0) * uz


def fbm3(pts, scale=1.0, octaves=3, seed=0):
  """Multi-octave 3D fractal Brownian motion normalized to [0, 1]."""
  total = np.zeros(pts.shape[:-1], dtype=np.float64)
  amp = 0.5
  norm = 0.0
  freq = scale
  for o in range(octaves):
    total += amp * value_noise3(pts, scale=freq, seed=seed + o * 97)
    norm += amp
    amp *= 0.5
    freq *= 2.03
  return total / max(norm, 1e-12)


def voronoi3(pts, scale=1.0, seed=0):
  """3D Worley/Voronoi cellular distances (d1, edge_dist, cell_id) for stone blocks and cracks.

  edge_dist = d2 - d1 is near zero along cell borders (useful for river-stone seams and
  mineral cracks); cell_id is a stable hash in [0, 1) per cell.
  """
  p = np.asarray(pts, dtype=np.float64) * scale
  i0 = np.floor(p).astype(np.int64)
  shape = p.shape[:-1]
  d1 = np.full(shape, 1e9, dtype=np.float64)
  d2 = np.full(shape, 1e9, dtype=np.float64)
  cid = np.zeros(shape, dtype=np.float64)

  for dx in (-1, 0, 1):
    for dy in (-1, 0, 1):
      for dz in (-1, 0, 1):
        cx = i0[..., 0] + dx
        cy = i0[..., 1] + dy
        cz = i0[..., 2] + dz
        jx = _hash3(cx, cy, cz, seed + 11)
        jy = _hash3(cx, cy, cz, seed + 23)
        jz = _hash3(cx, cy, cz, seed + 37)
        fx = cx + jx - p[..., 0]
        fy = cy + jy - p[..., 1]
        fz = cz + jz - p[..., 2]
        dist = np.sqrt(fx * fx + fy * fy + fz * fz)
        closer1 = dist < d1
        closer2 = (~closer1) & (dist < d2)
        d2 = np.where(closer1, d1, np.where(closer2, dist, d2))
        d1 = np.where(closer1, dist, d1)
        cid = np.where(closer1, _hash3(cx, cy, cz, seed + 53), cid)
  return d1, d2 - d1, cid
