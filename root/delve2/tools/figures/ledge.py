"""Figure `ledge`: living-rock wall shelf grown by a sign.

Same living stone as `pillar`, radius 0.6 m, 0.3 m thick, centered at the origin,
foot at z = 0, flat top at z = 0.30 m, folded edge with sky-blue glimmer (~40 tris).
"""

import math
from sculpt import Skeleton, AnimDef, Figure, revolve
from pillar import _paint_living_stone


def build():
  """Build the living-rock shelf ledge (1 pose, foot at z = 0, flat top at z = 0.30 m, ~40 tris)."""
  sk = Skeleton()
  m = revolve([(0.44, 0.0), (0.60, 0.30)], sides=10,
              cap_start=True, cap_end=True, part=1, importance=1.6, smooth=False)

  def _fold_shelf(p, _):
    """Fold the underside and rim of the stone shelf like drawn rock while keeping its top flat."""
    x, y, z = p
    r = math.hypot(x, y)
    if r < 1e-4:
      return (x, y, z)
    t = max(0.0, min(1.0, z / 0.30))
    ang = math.atan2(y, x)
    # 5 alternating folded pleats around the rim & underside, matching `pillar`.
    idx = int(round(ang / (2.0 * math.pi) * 10)) % 10
    sgn = 1.0 if (idx % 2 == 0) else -1.0
    amp = 0.068 * (1.0 - 0.45 * t)
    new_r = r + sgn * amp
    return (math.cos(ang) * new_r, math.sin(ang) * new_r, z)

  m.deform(_fold_shelf)
  return Figure(
      "ledge", m, sk,
      lambda P, N, part, hidden: _paint_living_stone(P, N, part, hidden, 0.30, 0.60, 0.44, 0.06),
      [AnimDef("rest", [{}], ticks=30, loop=True)],
      skin_size=64, radius=0.65, height=0.30,
  )
