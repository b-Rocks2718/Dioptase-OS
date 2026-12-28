"""Sculpt `vault` (`FIG_VAULT`): crystal cavern roof bay for Mission 15 (96-116 triangles).

Dimensions & tiling:
  - 52.0 m along x (-26..+26 m); front and back arch cross-sections match identically so
    bays placed every 48 m overlap seamlessly along the 1400 m gorge.
  - 96.0 m wide in y (-48..+48 m); origin at springing line z = 0, arch apex at z = +26.0 m.
  - Translucent deep dioptase-emerald faceted arch (`TRI_GLASS | TRI_BOTH`) with brighter
    crystal seams and 5 hanging stalactite crystals (8..22 m long).
  - Part `broken` (default off): jagged cracks of blazing white-green light across the roof.
  - Two poses (`bay_a`, `bay_b`): shifts the hanging crystal cluster to vary alternate bays.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    loft, quad_strip,
    fbm3, smoothstep,
)

MAT_EMERALD_ROOF = 1
MAT_CRYSTAL = 2
MAT_CRACK = 3


def _paint_vault(P, N, part, hidden):
  """3D shader for deep translucent dioptase emerald roof facets, bright seams, and cracks."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.055, octaves=2, seed=41)

  # Deep translucent dioptase emerald roof with crisp brighter cyan-emerald facet ribs.
  m_rf = part == MAT_EMERALD_ROOF
  if np.any(m_rf):
    pr = P[m_rf]
    seam_x = smoothstep(0.86, 0.97, np.abs(np.cos(pr[:, 0] * (math.pi / 26.0))))
    seam_y = smoothstep(0.86, 0.97, np.abs(np.sin(pr[:, 1] * (math.pi / 16.0))))
    seam = np.clip(np.maximum(seam_x, seam_y), 0.0, 1.0)
    c_deep = np.array([0.04, 0.34, 0.28]) * (0.86 + 0.26 * g[m_rf, None])
    c_seam = np.array([0.28, 0.94, 0.76])
    rgb[m_rf] = c_deep * (1.0 - seam[:, None] * 0.82) + c_seam[None, :] * (seam[:, None] * 0.82)
    shine[m_rf] = np.where(seam > 0.45, 24, 12).astype(np.uint8)

  # Hanging crystal prisms: luminous emerald body brightening sharply toward pointed tips.
  m_cr = part == MAT_CRYSTAL
  if np.any(m_cr):
    pc = P[m_cr]
    tip_glow = 1.0 - smoothstep(4.0, 22.0, pc[:, 2])
    c_base = np.array([0.06, 0.46, 0.38])
    c_tip = np.array([0.52, 1.00, 0.86])
    rgb[m_cr] = c_base[None, :] * (1.0 - tip_glow[:, None] * 0.78) + c_tip[None, :] * (tip_glow[:, None] * 0.78)
    shine[m_cr] = (14.0 + tip_glow * 14.0).astype(np.uint8)

  # `broken` part: jagged cracks of blinding white-green light splitting the emerald roof.
  m_bk = part == MAT_CRACK
  if np.any(m_bk):
    rgb[m_bk] = np.array([0.84, 1.00, 0.92])
    shine[m_bk] = 31

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def _add_crystal_spike(m, x0, y0, z_top, length, rad, bone="crys"):
  """Add one 3-sided sharp hanging crystal prism (6 tris) pointing downward (-z)."""
  cm = Mesh()
  v_tip = cm.add_vert((x0, y0, z_top - length), bone=bone)
  base = []
  for k in range(3):
    ang = 2.0 * math.pi * k / 3.0 + (x0 * 0.13)
    base.append(cm.add_vert((x0 + math.cos(ang) * rad, y0 + math.sin(ang) * rad, z_top + 1.5), bone=bone))
  for k in range(3):
    k2 = (k + 1) % 3
    cm.add_tri(base[k], base[k2], v_tip, part=MAT_CRYSTAL, flags=TRI_GLASS | TRI_BOTH | TRI_SHINY, importance=1.6)
  m.merge(cm)


def build():
  """Construct `vault` (`FIG_VAULT`): 52x96x26 m faceted emerald cavern arch + 5 crystals."""
  sk = Skeleton()
  sk.add("roof", "root", (0.0, 0.0, 0.0))
  sk.add("crys_a", "roof", (0.0, 0.0, 20.0))
  sk.add("crys_b", "roof", (0.0, 0.0, 20.0))

  m = Mesh()

  # 1. Faceted emerald arch shell: 3 x-stations (-26, 0, +26 m) x 7 arch profile stations
  #    spanning y = -48..+48 m, springing at z = 0 and peaking at z = +26.0 m (24 quads = 48 tris).
  #    Matching -26 and +26 cross-sections tile cleanly at 48 m spacing; slight ridge at x = 0.
  arch_pts = [
      (-48.0,  0.0),
      (-38.0, 12.5),
      (-22.0, 22.0),
      (  0.0, 26.0),
      ( 22.0, 22.0),
      ( 38.0, 12.5),
      ( 48.0,  0.0),
  ]
  rings = []
  for x, dz in ((-26.0, 0.0), (0.0, 1.4), (26.0, 0.0)):
    rings.append([(x, y, z + (dz if abs(y) < 40.0 else 0.0)) for (y, z) in arch_pts])
  m.merge(loft(rings, closed_u=False, cap_start=False, cap_end=False, bone="roof",
               part=MAT_EMERALD_ROOF, flags=TRI_GLASS | TRI_BOTH | TRI_SHINY, smooth=False, importance=2.4))

  # 2. Five hanging emerald crystals (8 to 22 m long; 5 x 3 = 15 tris total!).
  #    Split across two bones (`crys_a`, `crys_b`) so pose 1 shifts them effortlessly!
  _add_crystal_spike(m, -12.0, -24.0, 21.0, 19.0, 4.2, bone="crys_a")
  _add_crystal_spike(m,   8.0,  26.0, 20.5, 22.0, 4.8, bone="crys_a")
  _add_crystal_spike(m,  -2.0,   4.0, 26.5, 14.0, 3.6, bone="crys_b")
  _add_crystal_spike(m,  15.0, -14.0, 23.5, 11.0, 3.2, bone="crys_b")
  _add_crystal_spike(m, -16.0,  16.0, 23.0,  8.5, 2.8, bone="crys_b")

  # 3. `broken` part (default off): 3 jagged ribbons of blazing white-green light cracks (18 tris).
  crack_paths = [
      ([(-24.0, -20.0, 22.0), (-6.0, -8.0, 25.5), (10.0, 6.0, 25.2), (24.0, 18.0, 22.4)], 2.2),
      ([(-18.0,  28.0, 18.2), ( 0.0, 14.0, 24.4), (18.0, -4.0, 25.6)], 1.8),
      ([(-10.0, -34.0, 14.6), ( 8.0, -22.0, 21.6), (22.0, -10.0, 24.2)], 1.6),
  ]
  for pts, w in crack_paths:
    pts_a = [(x, y - w * 0.5, z - 0.6) for (x, y, z) in pts]
    pts_b = [(x, y + w * 0.5, z - 0.6) for (x, y, z) in pts]
    m.merge(quad_strip(pts_a, pts_b, bone="roof", part=MAT_CRACK,
                       flags=TRI_BOTH | TRI_SHINY, importance=1.2, vis="broken"))

  anims = [
      AnimDef("bay_a", [{}], ticks=12, loop=True),
      AnimDef("bay_b", [{"crys_a.pos": (6.0, 12.0, -1.0), "crys_a": (0.0, 0.0, 180.0),
                         "crys_b.pos": (-5.0, -10.0, 0.0), "crys_b": (0.0, 0.0, 145.0)}],
              ticks=12, loop=True),
  ]
  tags = [
      TagDef("center", "roof", (0.0, 0.0, 26.0), (0.0, 0.0, -1.0)),
      TagDef("front", "roof", (24.0, 0.0, 26.0), (1.0, 0.0, 0.0)),
      TagDef("back", "roof", (-24.0, 0.0, 26.0), (-1.0, 0.0, 0.0)),
  ]
  parts = [PartDef("broken", default_on=False)]
  return Figure("vault", m, sk, _paint_vault, anims, tags=tags, parts=parts,
                skin_size=64, radius=56.0, height=48.0)
