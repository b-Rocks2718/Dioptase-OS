"""The Green Hall: a half-buried 280 x 75 m vault of green glass with a jagged open mouth
in the west and a narrow glass neck in the east.

The vault is built from double-sided translucent glass triangles (TRI_GLASS | TRI_BOTH |
TRI_SHINY) so it reads both from across the black forest and from inside while flying along
its floor. Two optional opaque sand-drift wedges (`drift_1`, `drift_2`) lie over the
southeastern end of the floor until the player sweeps them away.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    fbm3, smoothstep,
)

MAT_GLASS = 1
MAT_EDGE = 2
MAT_LIP = 3
MAT_SAND = 4

# Overall vault dimensions in metres, centered at (0, 0, 0) on the floor plane.
HALL_LENGTH = 280.0
HALL_HALF_W = 37.5
HALL_HEIGHT = 48.0
NECK_HALF_W = 13.5
NECK_HEIGHT = 17.0
SKIRT_DEPTH = -2.5

# Longitudinal stations from open broken west mouth (-140) to east neck lip (+140).
_STATIONS = [
    (-140.0, 37.5, 48.0, True),
    (-122.0, 37.5, 48.0, False),
    (-100.0, 37.5, 48.0, False),
    (-78.0,  37.5, 48.0, False),
    (-56.0,  37.5, 48.0, False),
    (-34.0,  37.5, 48.0, False),
    (-12.0,  37.5, 48.0, False),
    (10.0,   37.5, 48.0, False),
    (32.0,   37.5, 48.0, False),
    (54.0,   37.5, 48.0, False),
    (74.0,   37.5, 48.0, False),
    (92.0,   37.5, 48.0, False),
    (102.0,  34.0, 43.0, False),
    (110.0,  26.5, 33.5, False),
    (117.0,  18.5, 23.0, False),
    (123.0,  14.2, 17.8, False),
    (129.0,  13.5, 17.0, False),
    (134.0,  13.5, 17.0, False),
    (137.0,  15.2, 19.0, False),
    (140.0,  14.4, 18.0, False),
]

# Jagged fracture offsets (metres along +x) around the broken western rim.
_BREAK_JAG = [
    2.5, -4.5, 3.0, 6.0, -2.5, 4.5, -5.0, 1.5, 5.5, -3.5, 2.0, -4.0, 3.5, -1.5, 2.0
]


def _arch_point(x, rw, rh, k, n_arc, broken):
  """Compute one (x, y, z) point along the fuller bottle-vault arch at index k of 0..n_arc."""
  t = k / float(n_arc)
  ang = math.pi * t
  y = -rw * math.cos(ang)
  # Slightly fuller upper shoulders keep the trailing camera cleanly inside even near side walls.
  z = rh * (math.sin(ang) ** 0.78)
  if k == 0 or k == n_arc:
    z = SKIRT_DEPTH
  dx = _BREAK_JAG[k % len(_BREAK_JAG)] if broken else 0.0
  return (x + dx, y, z)


def _add_vault(m, n_arc=14):
  """Loft the emerald glass vault, fractured western rim lip, and thickened eastern collar."""
  rings = []
  for x, rw, rh, broken in _STATIONS:
    ring = [m.add_vert(_arch_point(x, rw, rh, k, n_arc, broken)) for k in range(n_arc + 1)]
    rings.append(ring)

  glass_flags = TRI_GLASS | TRI_BOTH | TRI_SHINY
  for s in range(len(rings) - 1):
    mat = MAT_LIP if s >= len(rings) - 3 else MAT_GLASS
    r0, r1 = rings[s], rings[s + 1]
    for k in range(n_arc):
      # Clockwise as viewed from outside the cylinder arch.
      m.add_quad(r0[k], r0[k + 1], r1[k + 1], r1[k],
                 part=mat, flags=glass_flags, importance=1.2)

  # Bright fractured glass thickness band along the jagged western opening.
  x0, rw0, rh0, _ = _STATIONS[0]
  inner_rim = []
  for k in range(n_arc + 1):
    px, py, pz = _arch_point(x0, rw0 - 1.4, rh0 - 1.4, k, n_arc, True)
    inner_rim.append(m.add_vert((px + 0.6, py, pz)))
  r_out = rings[0]
  for k in range(n_arc):
    m.add_quad(r_out[k], inner_rim[k], inner_rim[k + 1], r_out[k + 1],
               part=MAT_EDGE, flags=TRI_BOTH | TRI_SHINY, importance=1.4)

  # Thick green glass ring closing the neck mouth in the east.
  x_end, rw_end, rh_end, _ = _STATIONS[-1]
  neck_inner = [m.add_vert(_arch_point(x_end, rw_end * 0.52, rh_end * 0.52, k, n_arc, False))
                for k in range(n_arc + 1)]
  r_last = rings[-1]
  for k in range(n_arc):
    m.add_quad(r_last[k], r_last[k + 1], neck_inner[k + 1], neck_inner[k],
               part=MAT_LIP, flags=glass_flags, importance=1.0)


def _add_sand_drift(m, vis_name, x0, x1, y_south, y_north, peak_h, nx=6, ny=4, seed=1):
  """Add an opaque wind-blown sand drift resting on the hall floor under a visibility part."""
  grid = []
  for ix in range(nx + 1):
    tx = ix / float(nx)
    x = x0 + (x1 - x0) * tx
    # Taper height cleanly to zero at the east/west ends of the drift.
    end_fade = math.sin(math.pi * tx) ** 0.55
    row = []
    for iy in range(ny + 1):
      ty = iy / float(ny)
      # Scalloped northern tongue so the drift reads like real blown sand across the paper.
      scallop = 2.8 * math.sin(tx * 7.2 + seed * 1.9) + 1.4 * math.cos(tx * 13.5 + seed)
      yn = y_north + scallop * math.sin(math.pi * tx)
      y = y_south + (yn - y_south) * ty
      # Deepest near the southern glass wall (ty = 0), tapering onto the floor at ty = 1.
      if ty >= 0.999 or tx <= 0.001 or tx >= 0.999:
        z = 0.08
      else:
        slope = (1.0 - ty) ** 1.25
        ripple = 0.35 * math.sin(x * 0.24 + y * 0.12 + seed)
        z = max(0.35, peak_h * end_fade * slope + ripple * end_fade * (1.0 - ty))
      row.append(m.add_vert((x, y, z)))
    grid.append(row)

  for ix in range(nx):
    for iy in range(ny):
      a = grid[ix][iy]
      b = grid[ix][iy + 1]
      c = grid[ix + 1][iy + 1]
      d = grid[ix + 1][iy]
      m.add_quad(a, b, c, d, part=MAT_SAND, flags=TRI_BOTH, importance=0.8, vis=vis_name)


def _paint_hall(P, N, part, hidden):
  """Shade translucent bottle-green glass, bright fractured rim shards, and pale blown sand."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  broad = fbm3(P, scale=0.022, octaves=3, seed=41)
  fine = fbm3(P, scale=0.11, octaves=2, seed=73)

  # Main emerald glass vault: deeper bottle-green near the buried base, luminous sea-green overhead.
  m_gl = part == MAT_GLASS
  if np.any(m_gl):
    pg = P[m_gl]
    height_frac = smoothstep(0.0, HALL_HEIGHT, pg[:, 2])
    rib = 0.5 + 0.5 * np.sin(pg[:, 0] * 0.16 + broad[m_gl] * 1.4)
    c_low = np.array([0.11, 0.42, 0.24])
    c_high = np.array([0.24, 0.72, 0.44])
    base = c_low[None, :] * (1.0 - height_frac[:, None]) + c_high[None, :] * height_frac[:, None]
    rgb[m_gl] = np.clip(base * (0.86 + 0.22 * broad[m_gl, None] + 0.10 * rib[:, None]), 0.0, 1.0)
    shine[m_gl] = 22

  # Fractured western rim: bright pale-emerald glass edge catching direct sunlight.
  m_ed = part == MAT_EDGE
  if np.any(m_ed):
    rgb[m_ed] = np.clip(np.array([0.52, 0.90, 0.66])[None, :] * (0.88 + 0.18 * fine[m_ed, None]), 0.0, 1.0)
    shine[m_ed] = 28

  # Thick glass collar and neck ring in the east: darker, richer sea-green.
  m_lp = part == MAT_LIP
  if np.any(m_lp):
    rgb[m_lp] = np.clip(np.array([0.14, 0.56, 0.34])[None, :] * (0.88 + 0.20 * broad[m_lp, None]), 0.0, 1.0)
    shine[m_lp] = 26

  # Blown-in pale coastal sand covering the southeastern floor until cleared.
  m_sd = part == MAT_SAND
  if np.any(m_sd):
    ps = P[m_sd]
    rip = 0.5 + 0.5 * np.sin(ps[:, 0] * 0.42 + ps[:, 1] * 0.18)
    c0 = np.array([0.82, 0.72, 0.54])
    c1 = np.array([0.94, 0.86, 0.69])
    k = np.clip(0.35 + 0.35 * rip + 0.30 * fine[m_sd], 0.0, 1.0)
    rgb[m_sd] = c0[None, :] * (1.0 - k[:, None]) + c1[None, :] * k[:, None]

  return rgb, shine, opaque


def build():
  """Construct the Green Hall figure with its glass vault and two clearable sand drifts."""
  m = Mesh()
  _add_vault(m, n_arc=14)
  # Drift 1 covers the middle-south end of line 6; Drift 2 piles deeper in the southeast corner.
  _add_sand_drift(m, "drift_1", -34.0, 30.0, -37.2, -16.5, peak_h=4.0, nx=6, ny=4, seed=1)
  _add_sand_drift(m, "drift_2",  16.0, 86.0, -37.2, -10.5, peak_h=6.4, nx=6, ny=4, seed=2)

  sk = Skeleton()
  anims = [AnimDef("stand", [{}], ticks=16, loop=False)]
  tags = [
      TagDef("mouth", "root", (-120.0, 0.0, 16.0), (-1.0, 0.0, 0.0)),
      TagDef("center", "root", (0.0, 0.0, 18.0), (1.0, 0.0, 0.0)),
      TagDef("neck", "root", (120.0, 0.0, 8.0), (1.0, 0.0, 0.0)),
  ]
  parts = [
      PartDef("drift_1", default_on=True),
      PartDef("drift_2", default_on=True),
  ]
  return Figure("green_hall", m, sk, _paint_hall, anims, tags=tags, parts=parts,
                skin_size=128, radius=145.0, height=50.0)
