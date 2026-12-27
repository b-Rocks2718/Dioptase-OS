"""Figure `pillar`: living-rock stump grown out of the floor by a sign.

2.5 m high, radius 0.6 m at the flat top and wider at the foot, sides folded like cloth
pulled straight upwards with a glimmer of sky blue tucked in the folds (~60 tris).
"""

import math
import numpy as np
from sculpt import Mesh, Skeleton, AnimDef, Figure, revolve, fbm3, smoothstep


def _paint_living_stone(P, N, part, hidden, z_max=2.5, r_top=0.60, r_bot=0.84, fold_amp=0.10):
  """Warm slate living rock with a luminous sky-blue glimmer tucked inside vertical folds."""
  k = len(P)
  rgb = np.zeros((k, 3), dtype=np.float64)
  shine = np.zeros(k, dtype=np.uint8)

  n1 = fbm3(P, scale=2.6, octaves=3, seed=53)
  n2 = fbm3(P, scale=10.5, octaves=2, seed=109)
  x, y, z = P[:, 0], P[:, 1], P[:, 2]
  r = np.hypot(x, y)
  t = np.clip(z / max(z_max, 1e-4), 0.0, 1.0)
  is_top = N[:, 2] > 0.72
  is_bot = N[:, 2] < -0.72
  is_side = ~(is_top | is_bot)

  # Base living rock: cool slate-grey stone, slightly lighter on the flat top.
  stone_col = np.array([0.46, 0.48, 0.52]) + (n1[:, None] - 0.5) * 0.14 + (n2[:, None] - 0.5) * 0.06
  top_col = np.array([0.56, 0.58, 0.61]) + (n1[:, None] - 0.5) * 0.10
  rgb[:] = np.where(is_top[:, None], top_col, stone_col)

  # Detect only the deepest tucked crease line of each fold for a delicate sky-blue glimmer.
  r_mid = r_bot * (1.0 - t) + r_top * t
  fold_depth = np.clip((r_mid - r) / max(fold_amp, 1e-4), 0.0, 1.5)
  # Darken the outer flanks of the crease slightly so the folds read like pulled cloth.
  crease_shadow = smoothstep(0.05, 0.70, fold_depth) * is_side
  rgb *= (1.0 - 0.26 * crease_shadow[:, None])

  # Thin sky-blue glimmer deep inside the vertical fold valley (not a wide neon band!).
  glimmer = smoothstep(0.62, 1.02, fold_depth) * is_side * smoothstep(0.05, 0.20, t) * (1.0 - smoothstep(0.84, 0.96, t))
  sky_blue = np.array([0.42, 0.76, 0.96])
  rgb = rgb * (1.0 - 0.62 * glimmer[:, None]) + sky_blue * (0.62 * glimmer[:, None])

  # Subtle self-illumination (shine = 16..20 on 32-step scale) strictly in the narrowest seam.
  shine[is_side & (glimmer > 0.35)] = 16
  shine[is_side & (glimmer > 0.72)] = 20

  non_glow = shine == 0
  rgb[non_glow] *= (1.0 - 0.22 * hidden[non_glow, None])
  return np.clip(rgb, 0.0, 1.0), shine


def build():
  """Build the living-rock floor pillar (1 pose, foot at z = 0, flat top at z = 2.5 m, ~60 tris)."""
  sk = Skeleton()
  m = revolve([(0.86, 0.0), (0.71, 1.22), (0.60, 2.50)], sides=10,
              cap_start=True, cap_end=True, part=1, importance=1.6, smooth=False)

  def _fold_upward(p, _):
    """Pull vertical cloth-like ridges upward along the stone pillar while preserving its flat top."""
    x, y, z = p
    r = math.hypot(x, y)
    if r < 1e-4:
      return (x, y, z)
    t = max(0.0, min(1.0, z / 2.50))
    ang = math.atan2(y, x)
    # 5 pulled-cloth folds (alternating ridges and recessed valleys on the 10-sided ring).
    idx = int(round(ang / (2.0 * math.pi) * 10)) % 10
    sgn = 1.0 if (idx % 2 == 0) else -1.0
    amp = 0.135 * (1.0 - 0.50 * t)
    new_r = r + sgn * amp
    twist = 0.14 * t
    na = ang + twist
    return (math.cos(na) * new_r, math.sin(na) * new_r, z)

  m.deform(_fold_upward)
  return Figure(
      "pillar", m, sk,
      lambda P, N, part, hidden: _paint_living_stone(P, N, part, hidden, 2.50, 0.60, 0.86, 0.12),
      [AnimDef("rest", [{}], ticks=30, loop=True)],
      skin_size=64, radius=0.95, height=2.50,
  )
