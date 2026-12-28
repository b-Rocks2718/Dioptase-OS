"""Sculpt `mouth_ring`: one armoured neck segment of the Maw Thorn Worm.

Dimensions: 24.0 m across (outer radius 12.0 m), 18.0 m long along the +x axis (-9.0 to
+9.0 m, centered at origin). Overlapping glossy black obsidian carapace rings separated by
narrow deep-violet energy gaps, with four swept-back obsidian hooks/legs. Compact triangle
count (~180 tris) since six copies are stacked from the ash pit up to the head.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    TRI_SHINY,
    loft, rod,
    fbm3, smoothstep,
)

MAT_OBSIDIAN = 1
MAT_GAP_VIOLET = 2
MAT_HOOK = 3


def _paint_mouth_ring(P, N, part, hidden):
  """3D surface shader for overlapping glossy black worm plates and narrow deep-violet seams."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.14, octaves=3, seed=53)
  fine = fbm3(P, scale=0.40, octaves=2, seed=89)
  rim = smoothstep(0.45, 0.90, np.abs(N[:, 1]) * 0.50 + np.abs(N[:, 2]) * 0.50)

  m_ob = part == MAT_OBSIDIAN
  if np.any(m_ob):
    base = np.array([0.04, 0.04, 0.08])[None, :] * (0.84 + 0.28 * g[m_ob, None])
    edge = np.array([0.24, 0.22, 0.36])[None, :] * (rim[m_ob, None] * 0.56)
    rgb[m_ob] = (base + edge) * (1.0 - hidden[m_ob, None] * 0.28)

  # Narrow deep-violet inter-plate gap on the cylinder side walls; dark obsidian on end caps.
  m_gp = part == MAT_GAP_VIOLET
  if np.any(m_gp):
    pg = P[m_gp]
    ng = N[m_gp]
    side = 1.0 - smoothstep(0.20, 0.55, np.abs(ng[:, 0]))
    vein = smoothstep(0.74, 0.95, np.abs(np.sin(np.arctan2(pg[:, 2], pg[:, 1]) * 6.0)))
    c_cap = np.array([0.04, 0.04, 0.07])
    c_deep = np.array([0.38, 0.06, 0.48])
    c_vein = np.array([0.78, 0.28, 0.94])
    gap_c = c_deep[None, :] * (1.0 - vein[:, None] * 0.70) + c_vein[None, :] * (vein[:, None] * 0.70)
    rgb[m_gp] = c_cap[None, :] * (1.0 - side[:, None]) + gap_c * side[:, None]
    shine[m_gp] = np.where((side > 0.5) & (vein > 0.45), 20, np.where(side > 0.5, 12, 0)).astype(np.uint8)

  m_hk = part == MAT_HOOK
  if np.any(m_hk):
    base = np.array([0.06, 0.05, 0.10])[None, :] * (0.85 + 0.26 * fine[m_hk, None])
    edge = np.array([0.30, 0.26, 0.44])[None, :] * (rim[m_hk, None] * 0.58)
    rgb[m_hk] = (base + edge) * (1.0 - hidden[m_hk, None] * 0.24)

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build():
  """Construct `mouth_ring`: 24 m wide, 18 m long (+x axis) overlapping obsidian worm segment."""
  sk = Skeleton()
  m = Mesh()

  n_rad = 8

  # Recessed deep-violet inner core drum spanning the full 18 m (-9 to +9) with dark end caps.
  core_specs = [(-9.0, 9.6), (0.0, 10.2), (9.0, 9.6)]
  core_rings = [
      [(x, r * math.cos(2.0 * math.pi * k / n_rad), r * math.sin(2.0 * math.pi * k / n_rad))
       for k in range(n_rad)]
      for x, r in core_specs
  ]
  m.merge(loft(core_rings, cap_start=True, cap_end=True, part=MAT_GAP_VIOLET,
               flags=TRI_SHINY, smooth=True, importance=1.2))

  # Two overlapping stepped glossy-black obsidian armour collars leaving a narrow 1.4 m gap.
  for x0, x1 in ((-8.3, -0.7), (0.7, 8.3)):
    plate_specs = [
        (x0, 10.5),
        (x0 + 1.2, 12.0),  # flared trailing ridge
        (x1 - 0.8, 11.2),
        (x1, 10.4),
    ]
    prings = []
    for x, r in plate_specs:
      ring = []
      for k in range(n_rad):
        ang = 2.0 * math.pi * k / n_rad
        flute = 1.04 if (k % 2 == 0) else 0.96
        ring.append((x, r * flute * math.cos(ang), r * flute * math.sin(ang)))
      prings.append(ring)
    m.merge(loft(prings, cap_start=False, cap_end=False, part=MAT_OBSIDIAN,
                 flags=TRI_SHINY, smooth=True, importance=2.2))

  # Four swept-back obsidian hooks / short legs jutting out from the flanks.
  for k in range(4):
    ang = 2.0 * math.pi * k / 4.0 + math.pi / 4.0
    ca, sa = math.cos(ang), math.sin(ang)
    p0 = ( 3.0, ca * 11.0, sa * 11.0)
    p1 = (-1.5, ca * 15.2, sa * 15.2)
    p2 = (-7.0, ca * 13.8, sa * 13.8)
    m.merge(rod(p0, p1, r0=1.25, r1=0.82, sides=3, part=MAT_HOOK, flags=TRI_SHINY, smooth=True))
    m.merge(rod(p1, p2, r0=0.82, r1=0.16, sides=3, part=MAT_HOOK, flags=TRI_SHINY, smooth=True))

  tags = [
      TagDef("front", "root", (9.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("back", "root", (-9.0, 0.0, 0.0), (-1.0, 0.0, 0.0)),
  ]
  return Figure("mouth_ring", m, sk, _paint_mouth_ring, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=16.0, height=26.0)
