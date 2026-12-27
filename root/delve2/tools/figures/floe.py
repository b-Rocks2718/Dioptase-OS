"""Figure `floe`: floating sheet of broken blue-white ice made by a sign.

Round and broken at the edge, radius 1.3 m, 0.27 m thick, flat upper side at z = 0.27 m,
foot at z = 0, pale blue-white ice with a dark crystalline crack across the top (~40 tris).
"""

import math
import numpy as np
from sculpt import Mesh, Skeleton, AnimDef, Figure, revolve, fbm3, smoothstep


def _paint_floe(P, N, part, hidden):
  """Blue-white glacier ice with a fractured dark-blue crack and crisp frosted rim."""
  k = len(P)
  rgb = np.zeros((k, 3), dtype=np.float64)
  shine = np.zeros(k, dtype=np.uint8)

  n1 = fbm3(P, scale=2.2, octaves=3, seed=41)
  n2 = fbm3(P, scale=9.5, octaves=2, seed=97)
  r = np.hypot(P[:, 0], P[:, 1])
  is_top = N[:, 2] > 0.65

  # Base ice: pale frost-white on top, deeper cold glacial blue on the broken edge.
  top_col = np.array([0.82, 0.91, 0.98]) + (n1[:, None] - 0.5) * 0.14
  rim_col = np.array([0.46, 0.72, 0.92]) + (n2[:, None] - 0.5) * 0.14
  rgb[:] = np.where(is_top[:, None], top_col, rim_col)

  # Frosty bright rim lip along the broken outer edge of the top face.
  rim_band = smoothstep(0.92, 1.24, r) * is_top
  rgb += rim_band[:, None] * np.array([0.10, 0.07, 0.04])

  # Primary jagged fracture crack running across the flat upper face + small side branch.
  x, y = P[:, 0], P[:, 1]
  crack_y = 0.16 * np.sin(2.9 * x + 0.4) + 0.10 * x - 0.05
  d_main = np.abs(y - crack_y)
  branch_x = 0.22 + 0.55 * y
  d_branch = np.where(y > crack_y, np.abs(x - branch_x), 9.0)
  d_crack = np.minimum(d_main, d_branch)

  crack_mask = is_top & (d_crack < 0.055) & (r < 1.26)
  crack_edge = is_top & (d_crack >= 0.055) & (d_crack < 0.115) & (r < 1.26)
  rgb[crack_mask] = np.array([0.18, 0.42, 0.68])
  rgb[crack_edge] = np.clip(rgb[crack_edge] + np.array([0.12, 0.10, 0.06]), 0.0, 1.0)

  # Subtle crystalline sheen on frost rim & crack edges (32-step shine scale; 16 = as painted).
  shine[crack_edge] = 20
  rgb *= (1.0 - 0.16 * hidden[:, None])
  return np.clip(rgb, 0.0, 1.0), shine


def build():
  """Build the floating broken ice floe (1 pose, foot at z = 0, ~40 tris)."""
  sk = Skeleton()
  m = revolve([(1.14, 0.0), (1.30, 0.27)], sides=10, cap_start=True, cap_end=True,
              part=1, importance=1.6, smooth=False)

  # Jagged broken-ice radial modulation per azimuth angle while keeping top & bottom flat.
  radii_mod = [1.05, 0.96, 1.04, 0.88, 1.06, 0.98, 0.92, 1.05, 0.94, 1.02]

  def _break_edge(p, _):
    """Jaggedly fracture the perimeter of the ice disc while keeping its top flat."""
    x, y, z = p
    r = math.hypot(x, y)
    if r < 1e-4:
      return (x, y, z)
    ang = math.atan2(y, x)
    idx = int(round(ang / (2.0 * math.pi) * 10)) % 10
    s = radii_mod[idx]
    # Keep foot at z = 0.0 and upper surface flat at z = 0.27.
    return (x * s, y * s, z)

  m.deform(_break_edge)
  return Figure(
      "floe", m, sk, _paint_floe,
      [AnimDef("rest", [{}], ticks=30, loop=True)],
      skin_size=64, radius=1.35, height=0.27,
  )
