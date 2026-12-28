"""Sculpt `iris` (`FIG_IRIS`): one half of the Thorn's gorge shutter for Mission 15 (~92 tris).

Dimensions & mounting:
  - Upright glossy-black hooked obsidian blade standing from z = 0 to z = 96.0 m.
  - 44.0 m wide in y: wall root at y = 0, interlocking hooked closing edge at y = -44.0 m.
  - 6.0 m thick in x (-3.0..+3.0 m).
  - Bright violet energy light along the closing edge (`lamp="edge"`, tag `edge` at
    (0, -44, 48)). Drawn twice (second rotated 180 deg around z) and slid open/shut by O1.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_HEAD,
    loft, quad_strip, box,
    fbm3, smoothstep,
)

MAT_OBSIDIAN = 1
MAT_RIM_VEIN = 2
MAT_EDGE_GLOW = 3


def _paint_iris(P, N, part, hidden):
  """3D surface shader for glossy obsidian shutter blade with bright violet closing edge."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.05, octaves=2, seed=61)
  rim = smoothstep(0.45, 0.90, np.abs(N[:, 1]) * 0.65 + np.abs(N[:, 2]) * 0.35)

  # Glossy jet-black faceted obsidian blade with subtle deep-violet diagonal armour seams.
  m_ob = part == MAT_OBSIDIAN
  if np.any(m_ob):
    po = P[m_ob]
    base = np.array([0.04, 0.04, 0.07])[None, :] * (0.85 + 0.28 * g[m_ob, None])
    edge = np.array([0.24, 0.22, 0.36])[None, :] * (rim[m_ob, None] * 0.56)
    seam = smoothstep(0.90, 0.98, np.abs(np.sin((po[:, 2] + po[:, 1] * 0.45) * 0.14)))
    col = (base + edge) * (1.0 - seam[:, None] * 0.68) + np.array([0.48, 0.09, 0.58])[None, :] * (seam[:, None] * 0.68)
    rgb[m_ob] = col * (1.0 - hidden[m_ob, None] * 0.26)
    shine[m_ob] = np.where(seam > 0.55, 16, 0).astype(np.uint8)

  m_rv = part == MAT_RIM_VEIN
  if np.any(m_rv):
    rgb[m_rv] = np.array([0.46, 0.08, 0.58])[None, :] * (0.88 + 0.20 * g[m_rv, None])
    shine[m_rv] = 18

  # Pure bright violet-white light running down the closing edge (`lamp="edge"`).
  m_eg = part == MAT_EDGE_GLOW
  if np.any(m_eg):
    rgb[m_eg] = np.array([0.96, 0.64, 1.00])
    shine[m_eg] = 31

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build():
  """Construct `iris` (`FIG_IRIS`): 6 x 44 x 96 m hooked obsidian shutter half (~92 tris)."""
  sk = Skeleton()
  m = Mesh()

  # Upright hooked blade profile from z = 0..96 m: wall edge anchored at y = 0,
  # closing edge curves out to two fierce interlocking alien hooks at y = -44.0 m!
  z_levels = [0.0, 14.0, 32.0, 48.0, 64.0, 82.0, 96.0]
  y_close  = [-34.0, -44.0, -37.0, -44.0, -37.0, -44.0, -34.0]
  x_thick  = [  3.0,   2.8,   3.0,   2.9,   3.0,   2.8,   3.0]

  # Build clean faceted blade volume via lofted rectangular cross-sections stacked in Z:
  # Each station is a 4-point diamond/bevel cross-section (thick at y=0 wall, razor-beveled at y_close).
  rings = []
  for z, yc, xt in zip(z_levels, y_close, x_thick):
    ym = yc * 0.62
    rings.append([
        ( xt,       0.0, z),
        ( xt * 0.72, ym, z),
        ( 0.45,     yc,  z),
        (-xt * 0.72, ym, z),
        (-xt,       0.0, z),
    ])
  m.merge(loft(rings, cap_start=True, cap_end=True, part=MAT_OBSIDIAN,
               flags=TRI_SHINY, smooth=False, importance=2.4))

  # Bright glowing violet energy strip running the full height of the closing edge (y = -44 m)!
  # Bound to `lamp="edge"` so O1 can toggle or brighten the shutter seam!
  pts_f = [( 1.15, yc - 0.15, z) for z, yc in zip(z_levels, y_close)]
  pts_b = [(-1.15, yc - 0.15, z) for z, yc in zip(z_levels, y_close)]
  m.merge(quad_strip(pts_f, pts_b, part=MAT_EDGE_GLOW, flags=TRI_BOTH | TRI_SHINY,
                     importance=1.8, lamp="edge"))

  # Central bright emitter node right on the mid-closing tooth (0, -44, 48).
  m.merge(box((0.0, -43.5, 48.0), (3.4, 2.2, 6.0), part=MAT_EDGE_GLOW, flags=TRI_SHINY,
              smooth=False, lamp="edge"))

  tags = [
      TagDef("edge", "root", (0.0, -44.0, 48.0), (0.0, -1.0, 0.0)),
      TagDef("wall", "root", (0.0,   0.0, 48.0), (0.0,  1.0, 0.0)),
  ]
  lamps = [LampDef("edge", (0.94, 0.46, 1.00), size_m=10.0, kind=LAMP_HEAD, mirrors=False)]
  return Figure("iris", m, sk, _paint_iris, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, lamps=lamps, skin_size=64, radius=54.0, height=96.0)
