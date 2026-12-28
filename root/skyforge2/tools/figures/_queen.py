"""Alien Hive Queen (`queen`), Thorn Drones (`striped`), Crystal Lens (`lens`), and Hive Nest (`nest`).

Resculpted to THE THORN (`theme.md`) while keeping 100% identical IDs, dimensions, tags, and poses:
  `striped` (`FIG_STRIPED` — HIVE DRONE): 18 m curved obsidian floating crescent-petal drone (Lead's
                                          Design C petals!) with pulsing violet core & plasma sting.
                                          Poses: `fly`, `dive`, `stuck`, `crawl`.
  `queen`   (`FIG_QUEEN`   — HIVE QUEEN): 50 m regal glossy-black sovereign alien empress with
                                          luminous violet crown filaments, floating obsidian wing
                                          petals, pulsing magenta core. Tag `carry` at (6.1, 0, -11.1).
                                          Poses: `fly`, `drink`, `hurt`, `hang`.
  `lens`    (`FIG_LENS`):                 24 m glowing emerald-violet focusing crystal prism ring
                                          (`TRI_GLASS`), tag `grip (0, 0, 12.5)`.
  `nest`    (`FIG_NEST`):                 60 m hanging ribbed black obsidian hive pod with glowing
                                          violet fissures (`hang`, `fall`), `top`/`bottom` tags.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    loft, loft_path, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_SHELL = 1        # glossy near-black obsidian carapace
MAT_VIOLET = 2       # searing violet-magenta energy core, crown filaments, stripes
MAT_CORE_W = 3       # white-hot violet focal eyes & sting lance
MAT_WING = 4         # translucent dark-violet energy membrane (`TRI_GLASS`)
MAT_LENS_RING = 5    # obsidian crystal lens frame
MAT_LENS_GLASS = 6   # emerald-violet focusing lens glass (`TRI_GLASS`)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _paint_hive(P, N, part, hidden):
  """Alien Hive shader: glossy jet-black obsidian shells, violet seams, glowing crystal lens."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.14, octaves=3, seed=43)
  up_k = smoothstep(-0.25, 0.72, N[:, 2])
  spec = smoothstep(0.54, 0.94, up_k)
  vein = _falloff(0.05, 0.14, np.abs(np.sin(P[:, 0] * 0.32 + P[:, 2] * 0.32 + g * 2.0)))

  m_sh = part == MAT_SHELL
  if np.any(m_sh):
    col = np.array([0.02, 0.02, 0.04])[None, :] * (1.0 - spec[m_sh, None] * 0.85) + np.array([0.18, 0.17, 0.25])[None, :] * (spec[m_sh, None] * 0.85)
    vk = vein[m_sh] * 0.45
    rgb[m_sh] = (col * (1.0 - vk[:, None]) + np.array([0.82, 0.24, 0.98])[None, :] * vk[:, None]) * (1.0 - hidden[m_sh, None] * 0.22)
    shine[m_sh] = (vk * 24.0).astype(np.uint8)

  m_v = part == MAT_VIOLET
  if np.any(m_v):
    rgb[m_v] = np.array([0.94, 0.26, 1.00]) * (0.88 + 0.12 * g[m_v, None])
    shine[m_v] = 28

  m_cw = part == MAT_CORE_W
  if np.any(m_cw):
    rgb[m_cw] = np.array([0.98, 0.88, 1.00])
    shine[m_cw] = 31

  m_w = part == MAT_WING
  if np.any(m_w):
    rgb[m_w] = np.array([0.76, 0.34, 0.98])
    shine[m_w] = 20

  m_lr = part == MAT_LENS_RING
  if np.any(m_lr):
    rgb[m_lr] = np.array([0.10, 0.08, 0.16])[None, :] * (0.85 + 0.30 * up_k[m_lr, None])

  m_lg = part == MAT_LENS_GLASS
  if np.any(m_lg):
    rgb[m_lg] = np.array([0.52, 0.96, 0.84])
    shine[m_lg] = 24

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def _build_hive_unit(scale_m, is_queen=False):
  """Construct either `striped` (18 m floating crescent-petal Drone) or `queen` (50 m Hive Queen)."""
  s = scale_m / 18.0
  ab_extra = 1.18 if is_queen else 1.0

  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("head", "body", (5.4 * s, 0.0, 0.6 * s))
  sk.add("abdomen", "body", (-1.4 * s, 0.0, -0.2 * s))
  sk.add("sting", "abdomen", (-8.8 * s * ab_extra, 0.0, -2.0 * s))
  sk.add("wing_l", "body", (1.6 * s, 1.6 * s, 1.6 * s))
  sk.add("wing_r", "body", (1.6 * s, -1.6 * s, 1.6 * s))
  sk.add("leg_l", "body", (1.2 * s, 1.5 * s, -1.4 * s))
  sk.add("leg_r", "body", (1.2 * s, -1.5 * s, -1.4 * s))
  m = Mesh()

  # Glossy obsidian carapace thorax + glaring alien head visor!
  m.merge(revolve([(0.9 * s, -2.0 * s), (2.2 * s, 1.2 * s), (2.1 * s, 3.8 * s), (1.0 * s, 5.4 * s)],
                  sides=6, axis="x", center=(0.0, 0.0, 0.4 * s), bone="body",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=1.8))
  m.merge(revolve([(1.2 * s, 4.8 * s), (2.1 * s, 6.4 * s), (0.6 * s, 8.2 * s)],
                  sides=6, axis="x", center=(0.0, 0.0, 0.4 * s), bone="head",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=1.6))
  m.merge(box((7.5 * s, 0.0, 0.5 * s), (1.2 * s, 2.4 * s, 1.2 * s), bone="head", part=MAT_CORE_W, smooth=True))

  # Queen's towering luminous violet sensory crown filaments!
  if is_queen:
    for deg in (-36.0, -18.0, 0.0, 18.0, 36.0):
      rad = math.radians(deg)
      m.merge(rod((6.2 * s, math.sin(rad) * 1.4 * s, 1.8 * s),
                  (4.4 * s, math.sin(rad) * 3.8 * s, 5.6 * s),
                  r0=0.42 * s, r1=0.14 * s, sides=4, bone="head", part=MAT_VIOLET, smooth=True))

  # Segmented obsidian & glowing violet abdomen + retractable plasma sting!
  ab_path = [(-1.4 * s, 0.0, -0.2 * s), (-4.0 * s * ab_extra, 0.0, -0.4 * s),
             (-7.0 * s * ab_extra, 0.0, -1.2 * s), (-9.4 * s * ab_extra, 0.0, -2.2 * s)]
  ab_profs = [(1.1 * s, 1.1 * s, 6), (2.6 * s, 2.4 * s, 6), (2.0 * s, 1.9 * s, 6), (0.5 * s, 0.5 * s, 6)]
  m.merge(loft_path(ab_path, ab_profs, bone="abdomen", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  for frac in (0.35, 0.65):
    ax = (-1.4 - 8.0 * frac) * s * ab_extra
    az = (-0.2 - 1.8 * frac) * s
    m.merge(revolve([(2.5 * s * (1.0 - 0.35 * frac), ax - 0.5 * s), (2.5 * s * (1.0 - 0.35 * frac), ax + 0.5 * s)],
                    sides=6, axis="x", center=(0.0, 0.0, az), bone="abdomen", part=MAT_VIOLET, smooth=True))
  m.merge(rod((-8.8 * s * ab_extra, 0.0, -2.0 * s), (-11.4 * s * ab_extra, 0.0, -2.8 * s),
              r0=0.45 * s, r1=0.06 * s, sides=4, bone="sting", part=MAT_CORE_W, smooth=True))

  # Floating detached curved obsidian crescent wing-petals (Design C aesthetic!) + violet energy membrane!
  for sgn, wbone, lbone in ((1.0, "wing_l", "leg_l"), (-1.0, "wing_r", "leg_r")):
    p1 = quad_strip(
        [(3.2 * s, sgn * 2.4 * s, 1.4 * s), (-3.0 * s, sgn * 2.4 * s, 1.1 * s)],
        [(1.8 * s, sgn * 5.4 * s, 2.2 * s), (-3.8 * s, sgn * 5.2 * s, 1.7 * s)],
        bone=wbone, part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=2.2,
    )
    p1.ensure_outward_from((0.0, sgn * 3.8 * s, -20.0 * s))
    m.merge(p1)
    p2 = quad_strip(
        [(2.4 * s, sgn * 6.0 * s, 2.0 * s), (-2.8 * s, sgn * 6.0 * s, 1.5 * s)],
        [(5.2 * s, sgn * 9.0 * s, 0.4 * s), ( 0.8 * s, sgn * 8.6 * s, 0.2 * s)],
        bone=wbone, part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=2.2,
    )
    p2.ensure_outward_from((1.0 * s, sgn * 7.5 * s, -20.0 * s))
    m.merge(p2)
    # Translucent violet energy gap membrane!
    gm = quad_strip(
        [(2.0 * s, sgn * 1.5 * s, 1.3 * s), (-2.4 * s, sgn * 1.5 * s, 1.0 * s)],
        [(2.0 * s, sgn * 2.4 * s, 1.4 * s), (-2.4 * s, sgn * 2.4 * s, 1.1 * s)],
        bone=wbone, part=MAT_WING, flags=TRI_GLASS | TRI_BOTH,
    )
    gm.ensure_outward_from((0.0, sgn * 2.0 * s, -20.0 * s))
    m.merge(gm)
    # Two curved gripping claws below thorax!
    for lx in (2.2 * s, -0.6 * s):
      m.merge(rod((lx, sgn * 1.5 * s, -1.2 * s), (lx + 1.0 * s, sgn * 2.2 * s, -3.6 * s),
                  r0=0.35 * s, r1=0.14 * s, sides=4, bone=lbone, part=MAT_SHELL, smooth=True))

  return sk, m, s, ab_extra


def build_striped():
  """Build `striped` (`FIG_STRIPED` — HIVE DRONE): 18 m floating crescent-petal Thorn drone."""
  sk, m, s, _ = _build_hive_unit(18.0, is_queen=False)
  fly_poses = [
      {"wing_l": (22.0 * math.sin(2.0 * math.pi * k / 4.0), 0.0, 0.0),
       "wing_r": (-22.0 * math.sin(2.0 * math.pi * k / 4.0), 0.0, 0.0)}
      for k in range(4)
  ]
  dive_poses = [
      {"body": (0.0, 14.0, 0.0), "abdomen": (0.0, -24.0, 0.0), "sting.pos": (-1.4, 0.0, -0.4),
       "wing_l": (20.0, 0.0, -18.0), "wing_r": (-20.0, 0.0, 18.0)},
      {"body": (0.0, 18.0, 0.0), "abdomen": (0.0, -30.0, 0.0), "sting.pos": (-2.0, 0.0, -0.6),
       "wing_l": (-10.0, 0.0, -18.0), "wing_r": (10.0, 0.0, 18.0)},
  ]
  stuck_poses = [
      {"body": (14.0, -8.0, 0.0), "wing_l": (34.0, 0.0, 0.0), "wing_r": (-12.0, 0.0, 0.0)},
      {"body": (-14.0, -4.0, 0.0), "wing_l": (-12.0, 0.0, 0.0), "wing_r": (34.0, 0.0, 0.0)},
  ]
  crawl_poses = [
      {"leg_l": (0.0, 14.0, 0.0), "leg_r": (0.0, -14.0, 0.0), "wing_l": (6.0, 0.0, -32.0), "wing_r": (-6.0, 0.0, 32.0)},
      {"leg_l": (0.0, -14.0, 0.0), "leg_r": (0.0, 14.0, 0.0), "wing_l": (6.0, 0.0, -32.0), "wing_r": (-6.0, 0.0, 32.0)},
  ]
  anims = [
      AnimDef("fly", fly_poses, ticks=4, loop=True),
      AnimDef("dive", dive_poses, ticks=5, loop=True),
      AnimDef("stuck", stuck_poses, ticks=5, loop=True),
      AnimDef("crawl", crawl_poses, ticks=8, loop=True),
  ]
  tags = [
      TagDef("head", "head", (8.0, 0.0, 0.5), (1.0, 0.0, 0.0)),
      TagDef("sting", "sting", (-10.6, 0.0, -2.6), (-1.0, 0.0, 0.0)),
      TagDef("belly", "body", (1.0, 0.0, -2.0), (0.0, 0.0, -1.0)),
  ]
  return Figure("striped", m, sk, _paint_hive, anims, tags=tags, skin_size=128, radius=10.5, height=8.0)


def build_queen():
  """Build `queen` (`FIG_QUEEN` — THE HIVE QUEEN): 50 m sovereign alien empress with violet crown."""
  sk, m, s, ab_extra = _build_hive_unit(50.0, is_queen=True)
  fly_poses = [
      {"body.pos": (0.0, 0.0, -1.4 * math.sin(2.0 * math.pi * k / 4.0)),
       "wing_l": (24.0 * math.sin(2.0 * math.pi * k / 4.0), 0.0, 0.0),
       "wing_r": (-24.0 * math.sin(2.0 * math.pi * k / 4.0), 0.0, 0.0),
       "abdomen": (0.0, 6.0 + 4.0 * math.cos(2.0 * math.pi * k / 4.0), 0.0)}
      for k in range(4)
  ]
  drink_poses = [
      {"body": (0.0, 22.0, 0.0), "head": (0.0, 24.0, 0.0), "abdomen": (0.0, -16.0, 0.0),
       "wing_l": (8.0, 0.0, -34.0), "wing_r": (-8.0, 0.0, 34.0)},
      {"body": (0.0, 24.0, 0.0), "head": (0.0, 28.0, 0.0), "abdomen": (0.0, -22.0, 0.0),
       "wing_l": (12.0, 0.0, -30.0), "wing_r": (-12.0, 0.0, 30.0)},
  ]
  hurt_poses = [
      {"body": (16.0, -24.0, 0.0), "abdomen": (0.0, -32.0, 14.0), "wing_l": (35.0, 0.0, -18.0), "wing_r": (10.0, 0.0, 22.0)},
      {"body": (-14.0, -18.0, 0.0), "abdomen": (0.0, -26.0, -12.0), "wing_l": (-10.0, 0.0, -22.0), "wing_r": (-35.0, 0.0, 18.0)},
  ]
  hang_poses = [
      {"body": (0.0, -14.0, 0.0), "abdomen": (0.0, 22.0, 0.0), "wing_l": (18.0, 0.0, 0.0), "wing_r": (-18.0, 0.0, 0.0),
       "leg_l": (0.0, 18.0, 0.0), "leg_r": (0.0, 18.0, 0.0)},
      {"body": (0.0, -14.0, 0.0), "abdomen": (0.0, 20.0, 0.0), "wing_l": (-16.0, 0.0, 0.0), "wing_r": (16.0, 0.0, 0.0),
       "leg_l": (0.0, 18.0, 0.0), "leg_r": (0.0, 18.0, 0.0)},
  ]
  anims = [
      AnimDef("fly", fly_poses, ticks=5, loop=True),
      AnimDef("drink", drink_poses, ticks=12, loop=True),
      AnimDef("hurt", hurt_poses, ticks=7, loop=False),
      AnimDef("hang", hang_poses, ticks=4, loop=True),
  ]
  tags = [
      TagDef("head", "head", (8.0 * s, 0.0, 0.5 * s), (1.0, 0.0, 0.0)),
      TagDef("sting", "sting", (-10.6 * s * ab_extra, 0.0, -2.6 * s), (-1.0, 0.0, 0.0)),
      TagDef("carry", "body", (2.2 * s, 0.0, -4.0 * s), (0.0, 0.0, -1.0)),
  ]
  return Figure("queen", m, sk, _paint_hive, anims, tags=tags, skin_size=128, radius=30.0, height=22.0)


def build_lens():
  """Build `lens` (`FIG_LENS`): 24 m alien crystal focusing prism in an obsidian ring (`TRI_GLASS`)."""
  sk = Skeleton()
  m = Mesh()
  r_in, r_out, n = 9.8, 12.0, 12
  rf_o = [(1.2, math.cos(2.0 * math.pi * k / n) * r_out, math.sin(2.0 * math.pi * k / n) * r_out) for k in range(n)]
  rf_i = [(1.2, math.cos(2.0 * math.pi * k / n) * r_in,  math.sin(2.0 * math.pi * k / n) * r_in)  for k in range(n)]
  rb_o = [(-1.2, y, z) for (_, y, z) in rf_o]
  rb_i = [(-1.2, y, z) for (_, y, z) in rf_i]
  m.merge(loft([rf_o, rb_o, rb_i, rf_i, rf_o], cap_start=False, cap_end=False,
               part=MAT_LENS_RING, flags=TRI_SHINY, smooth=True, importance=1.6))
  m.merge(box((0.0, 0.0, 12.8), (2.2, 3.6, 2.8), part=MAT_VIOLET, smooth=True))
  lm = Mesh()
  c0 = lm.add_vert((0.8, 0.0, 0.0))
  rim = [lm.add_vert((0.0, math.cos(2.0 * math.pi * k / n) * r_in, math.sin(2.0 * math.pi * k / n) * r_in)) for k in range(n)]
  for k in range(n):
    lm.add_tri(c0, rim[(k + 1) % n], rim[k], part=MAT_LENS_GLASS, flags=TRI_GLASS | TRI_BOTH, importance=2.2)
  m.merge(lm)
  tags = [TagDef("center", "root", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)), TagDef("grip", "root", (0.0, 0.0, 12.5), (0.0, 0.0, 1.0))]
  return Figure("lens", m, sk, _paint_hive, [AnimDef("stand", [{}], ticks=12)], tags=tags, skin_size=64, radius=12.5, height=25.0)


def build_nest():
  """Build `nest` (`FIG_NEST`): 60 m hanging ribbed black obsidian alien hive pod w/ violet glow."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 60.0))
  m = Mesh()
  profile = [
      (7.5, 0.0), (14.0, 5.0), (12.5, 10.0), (19.5, 16.0), (17.5, 22.0),
      (23.5, 30.0), (20.5, 39.0), (15.0, 50.0), (8.5, 57.0), (4.5, 60.0),
  ]
  m.merge(revolve(profile, sides=10, cap_start=False, cap_end=True, bone="body",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.4))
  m.merge(revolve([(7.2, 0.2), (5.2, 4.5), (0.2, 6.0)], sides=8, cap_start=False, cap_end=True,
                  bone="body", part=MAT_VIOLET, flags=TRI_BOTH, smooth=False))
  anims = [
      AnimDef("hang", [{"body": (2.5, 0.0, 0.0)}, {"body": (-2.5, 0.0, 0.0)}], ticks=16, loop=True),
      AnimDef("fall", [{"body": (38.0, 12.0, 0.0), "ground_z": 0.0}], ticks=12, loop=False),
  ]
  tags = [TagDef("top", "body", (0.0, 0.0, 60.0), (0.0, 0.0, 1.0)), TagDef("bottom", "body", (0.0, 0.0, 0.0), (0.0, 0.0, -1.0))]
  return Figure("nest", m, sk, _paint_hive, anims, tags=tags, skin_size=128, radius=24.0, height=60.0)
