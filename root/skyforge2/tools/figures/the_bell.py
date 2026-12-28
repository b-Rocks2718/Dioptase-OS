"""Sculpt and animate `the_bell`: the 200 m peaceful Dioptase blue-green light-whale.

Origin sits at the center of the dome's base rim plane (0, 0, 0). The translucent outer
dome (`TRI_GLASS`) spans 200 m across (radius 100 m, height 64 m) with a scalloped rim
fringe, four solid bioluminescent dioptase blue-green rings suspended inside it, and
trailing aqua ribbon arms reaching 120 m downward. Total triangles stay under 700.

Poses:
  pulse  8-step rhythmic contraction wave rippling across the dome, fringe, and 120 m arms
  dim    2-step flattened resting state when stranded in shallow water
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_CABIN,
    loft, quad_strip,
    fbm3, smoothstep,
)

MAT_DOME = 1
MAT_RING_EMERALD = 2
MAT_FRINGE = 3
MAT_ARM_CORE = 4
MAT_ARM_VEIL = 5

DOME_RADIUS = 100.0
DOME_HEIGHT = 64.0
ARM_LENGTH = 120.0

# Four interior bioluminescent ring centers arranged symmetrically inside the dome.
_RING_CENTERS = [
    ( 36.0,   0.0, 32.0),
    (-36.0,   0.0, 32.0),
    (  0.0,  36.0, 32.0),
    (  0.0, -36.0, 32.0),
]


def _add_emerald_ring(m, cx, cy, cz, r_maj=17.5, r_min=4.6, n_maj=8, n_min=3):
  """Add one solid smooth torus ring inside the translucent dome (48 tris)."""
  tm = Mesh()
  grid = []
  for i in range(n_maj):
    th = 2.0 * math.pi * i / n_maj
    ct, st = math.cos(th), math.sin(th)
    row = []
    for j in range(n_min):
      ph = 2.0 * math.pi * j / n_min
      r = r_maj + r_min * math.cos(ph)
      px = cx + r * ct
      py = cy + r * st
      pz = cz + r_min * math.sin(ph)
      row.append(tm.add_vert((px, py, pz)))
    grid.append(row)
  for i in range(n_maj):
    i2 = (i + 1) % n_maj
    for j in range(n_min):
      j2 = (j + 1) % n_min
      tm.add_quad(grid[i][j], grid[i2][j], grid[i2][j2], grid[i][j2],
                  part=MAT_RING_EMERALD, flags=TRI_SHINY, importance=2.0)
  fixed = []
  for a, b, c in tm.tris:
    va, vb, vc = tm.verts[a], tm.verts[b], tm.verts[c]
    mid = (va + vb + vc) / 3.0
    dx, dy = mid[0] - cx, mid[1] - cy
    dlen = max(math.hypot(dx, dy), 1e-6)
    tc = np.array([cx + dx / dlen * r_maj, cy + dy / dlen * r_maj, cz])
    fn = np.cross(vc - va, vb - va)
    fixed.append((a, c, b) if np.dot(fn, mid - tc) < 0.0 else (a, b, c))
  tm.tris = fixed
  m.merge(tm)


def _paint_bell(P, N, part, hidden):
  """3D surface shader for friendly Dioptase aqua glass dome, emerald rings, and ribbon arms."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.035, octaves=2, seed=29)

  # Outer crystal-aqua dome with luminous sea-green bioluminescent rim.
  m_dm = part == MAT_DOME
  if np.any(m_dm):
    pd = P[m_dm]
    rad = np.hypot(pd[:, 0], pd[:, 1]) / DOME_RADIUS
    rim = smoothstep(0.62, 1.0, rad)
    c_top = np.array([0.46, 0.88, 0.96])
    c_rim = np.array([0.14, 0.94, 0.72])
    rgb[m_dm] = c_top[None, :] * (1.0 - rim[:, None] * 0.68) + c_rim[None, :] * (rim[:, None] * 0.68)
    shine[m_dm] = 18

  # Four solid luminous dioptase blue-green interior rings (unmistakably friendly vs Thorn violet).
  m_re = part == MAT_RING_EMERALD
  if np.any(m_re):
    c0 = np.array([0.08, 0.72, 0.62])
    c1 = np.array([0.52, 1.00, 0.90])
    k = np.clip(0.35 + 0.50 * g[m_re] + 0.15 * np.clip(N[m_re, 2], 0.0, 1.0), 0.0, 1.0)
    rgb[m_re] = c0[None, :] * (1.0 - k[:, None]) + c1[None, :] * k[:, None]
    shine[m_re] = 24

  # Rim fringe curtains: translucent shimmering aqua-emerald.
  m_fr = part == MAT_FRINGE
  if np.any(m_fr):
    rgb[m_fr] = np.array([0.22, 0.88, 0.78])[None, :] * (0.88 + 0.20 * g[m_fr, None])
    shine[m_fr] = 18

  # Trailing ribbon arms: deep turquoise-blue fading to bright aqua-emerald near the dome.
  m_ac = part == MAT_ARM_CORE
  if np.any(m_ac):
    pa = P[m_ac]
    fade = smoothstep(-115.0, 10.0, pa[:, 2])
    c_tip = np.array([0.12, 0.56, 0.76])
    c_top = np.array([0.42, 0.96, 0.86])
    rgb[m_ac] = c_tip[None, :] * (1.0 - fade[:, None]) + c_top[None, :] * fade[:, None]
    shine[m_ac] = 20

  m_av = part == MAT_ARM_VEIL
  if np.any(m_av):
    rgb[m_av] = np.array([0.36, 0.92, 0.88])[None, :] * (0.88 + 0.18 * g[m_av, None])
    shine[m_av] = 18

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build():
  """Construct `the_bell` (200 m blue-green dome, 4 emerald rings, fringe, 120 m arms; <= 700 tris)."""
  sk = Skeleton()
  m = Mesh()

  n_rad = 12
  lat_specs = [
      (100.0,  0.0),
      ( 96.0, 18.0),
      ( 82.0, 38.0),
      ( 56.0, 54.0),
      ( 24.0, 62.5),
  ]
  dome_rings = []
  for r, z in lat_specs:
    ring = []
    for k in range(n_rad):
      ang = 2.0 * math.pi * k / n_rad
      scallop = 2.5 * math.cos(ang * 6.0) if z < 1.0 else 0.0
      ring.append((math.cos(ang) * r, math.sin(ang) * r, z + scallop))
    dome_rings.append(ring)

  dm = loft(dome_rings, cap_start=False, cap_end=False,
            part=MAT_DOME, flags=TRI_GLASS | TRI_BOTH, smooth=True, importance=2.0)
  top_ring_start = (len(lat_specs) - 1) * n_rad
  apex_i = dm.add_vert((0.0, 0.0, DOME_HEIGHT))
  for k in range(n_rad):
    k2 = (k + 1) % n_rad
    dm.add_tri(top_ring_start + k, top_ring_start + k2, apex_i,
               part=MAT_DOME, flags=TRI_GLASS | TRI_BOTH, importance=1.6)
  dm.ensure_outward_from((0.0, 0.0, -40.0))
  m.merge(dm)

  for cx, cy, cz in _RING_CENTERS:
    _add_emerald_ring(m, cx, cy, cz, r_maj=17.5, r_min=4.6, n_maj=8, n_min=3)
  ring_end = len(m.verts)

  fringe_start = len(m.verts)
  for k in range(n_rad):
    a0 = 2.0 * math.pi * k / n_rad
    a1 = 2.0 * math.pi * (k + 0.72) / n_rad
    r_top = DOME_RADIUS - 1.5
    r_mid = DOME_RADIUS - 6.0
    r_bot = DOME_RADIUS - 14.0
    m.merge(quad_strip(
        [(math.cos(a0) * r_top, math.sin(a0) * r_top,  1.0),
         (math.cos(a0) * r_mid, math.sin(a0) * r_mid, -12.0),
         (math.cos(a0) * r_bot, math.sin(a0) * r_bot, -24.0)],
        [(math.cos(a1) * r_top, math.sin(a1) * r_top,  1.0),
         (math.cos(a1) * r_mid, math.sin(a1) * r_mid, -12.0),
         (math.cos(a1) * r_bot, math.sin(a1) * r_bot, -24.0)],
        part=MAT_FRINGE, flags=TRI_GLASS | TRI_BOTH, importance=0.8,
    ))
  fringe_end = len(m.verts)

  arms_start = len(m.verts)
  for k in range(4):
    ang = k * (math.pi * 0.5) + math.pi * 0.25
    ca, sa = math.cos(ang), math.sin(ang)
    ta, tb = -sa, ca
    pts_a, pts_b = [], []
    for s in range(7):
      t = s / 6.0
      z = 10.0 - t * ARM_LENGTH
      r_off = 14.0 + 18.0 * math.sin(t * math.pi * 0.85)
      swirl = 12.0 * math.sin(t * math.pi * 1.6 + k)
      w = 13.0 * (1.0 - 0.72 * t)
      cx = ca * r_off + ta * swirl
      cy = sa * r_off + tb * swirl
      pts_a.append((cx + ta * w, cy + tb * w, z))
      pts_b.append((cx - ta * w, cy - tb * w, z))
    m.merge(quad_strip(pts_a, pts_b, part=MAT_ARM_CORE, flags=TRI_BOTH, importance=1.2))

  for k in range(4):
    ang = k * (math.pi * 0.5)
    ca, sa = math.cos(ang), math.sin(ang)
    ta, tb = -sa, ca
    pts_a, pts_b = [], []
    for s in range(6):
      t = s / 5.0
      z = 2.0 - t * 105.0
      r_off = 56.0 - 16.0 * t
      w = 5.5 * (1.0 - 0.65 * t)
      cx, cy = ca * r_off, sa * r_off
      pts_a.append((cx + ta * w, cy + tb * w, z))
      pts_b.append((cx - ta * w, cy - tb * w, z))
    m.merge(quad_strip(pts_a, pts_b, part=MAT_ARM_VEIL, flags=TRI_GLASS | TRI_BOTH, importance=0.7))
  arms_end = len(m.verts)

  def bell_deform(verts, pose):
    out = verts.copy()
    mode = pose.get("mode", "pulse")
    if mode == "pulse":
      ph = float(pose.get("phase", 0.0))
      c_wave = math.sin(ph)
      c_lag = math.sin(ph - 0.9)
      for idx in range(0, ring_end):
        x, y, z = out[idx]
        h_frac = np.clip(z / DOME_HEIGHT, 0.0, 1.0)
        r_scale = 1.0 - 0.16 * (1.0 - 0.55 * h_frac) * c_wave
        z_scale = 1.0 + 0.16 * c_wave
        out[idx, 0] = x * r_scale
        out[idx, 1] = y * r_scale
        out[idx, 2] = z * z_scale + 3.5 * c_lag
      for idx in range(fringe_start, fringe_end):
        x, y, z = out[idx]
        depth = np.clip(-z / 24.0, 0.0, 1.0)
        w = math.sin(ph - depth * 1.6)
        r_scale = 1.0 - 0.18 * w
        out[idx, 0] = x * r_scale
        out[idx, 1] = y * r_scale
        out[idx, 2] = z + 4.0 * c_lag
      for idx in range(arms_start, arms_end):
        x, y, z = out[idx]
        depth = np.clip((10.0 - z) / ARM_LENGTH, 0.0, 1.0)
        w = math.sin(ph - depth * 3.4)
        ang = math.atan2(y, x)
        rad = math.hypot(x, y)
        rad_new = max(2.0, rad + 11.0 * depth * w)
        ang_new = ang + 0.16 * depth * math.cos(ph - depth * 2.8)
        out[idx, 0] = math.cos(ang_new) * rad_new
        out[idx, 1] = math.sin(ang_new) * rad_new
        out[idx, 2] = z + 5.0 * c_lag * (1.0 - 0.4 * depth)
    else:
      sigh = float(pose.get("sigh", 0.0))
      for idx in range(0, ring_end):
        x, y, z = out[idx]
        out[idx, 0] = x * (1.10 + 0.03 * sigh)
        out[idx, 1] = y * (1.10 + 0.03 * sigh)
        out[idx, 2] = max(0.0, z * (0.34 - 0.03 * sigh))
      for idx in range(fringe_start, fringe_end):
        x, y, z = out[idx]
        depth = np.clip(-z / 24.0, 0.0, 1.0)
        out[idx, 0] = x * (1.10 + 0.16 * depth)
        out[idx, 1] = y * (1.10 + 0.16 * depth)
        out[idx, 2] = 0.8 * (1.0 - depth)
      for idx in range(arms_start, arms_end):
        x, y, z = out[idx]
        depth = np.clip((10.0 - z) / ARM_LENGTH, 0.0, 1.0)
        ang = math.atan2(y, x)
        rad = math.hypot(x, y) + depth * 82.0
        out[idx, 0] = math.cos(ang) * rad
        out[idx, 1] = math.sin(ang) * rad
        out[idx, 2] = 2.0 * (1.0 - depth) + 0.4 * sigh
    return out

  pulse_poses = [
      {"mode": "pulse", "phase": 2.0 * math.pi * k / 8.0, "deform": bell_deform}
      for k in range(8)
  ]
  dim_poses = [
      {"mode": "dim", "sigh": 0.0, "deform": bell_deform},
      {"mode": "dim", "sigh": 1.0, "deform": bell_deform},
  ]

  anims = [
      AnimDef("pulse", pulse_poses, ticks=8, loop=True),
      AnimDef("dim", dim_poses, ticks=18, loop=True),
  ]

  tags = []
  lamps = []
  for i, (cx, cy, cz) in enumerate(_RING_CENTERS, start=1):
    lname = f"ring_{i}"
    tags.append(TagDef(lname, "root", (cx, cy, cz), (0.0, 0.0, 1.0)))
    lamps.append(LampDef(lname, (0.20, 0.96, 0.82), size_m=22.0, kind=LAMP_CABIN, mirrors=True))
  tags.extend([
      TagDef("center", "root", (0.0, 0.0, 26.0), (0.0, 0.0, 1.0)),
      TagDef("top", "root", (0.0, 0.0, DOME_HEIGHT), (0.0, 0.0, 1.0)),
  ])

  return Figure("the_bell", m, sk, _paint_bell, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=115.0, height=180.0)
