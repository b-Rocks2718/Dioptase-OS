"""Sculpt and animate SKYFORGE 2's surf, dune, and rock-pool wildlife (9 figures).

Figures, joints, and exact measures:
  runner_body   Surf shorebird body (~72 m body + 60 m slender needle bill; white belly,
                grey back). Origin at body center (0, 0, 0). Joint tags: `hip_l (0, +10, -10)`,
                `hip_r (0, -10, -10)`, `bill (106, 0, 12)`. Poses: `run`, `stab`.
  runner_leg_a  Long thin upper stilt leg: hip at (0, 0, 0), length 60.0 m along -z to `knee`.
  runner_leg_b  Long thin lower stilt leg + three-toed foot: knee at (0, 0, 0), length 60.0 m
                along -z to `foot (0, 0, -60.0)`. (Combined stilt leg length = 120.0 m.)
  hopper        15 m arched coastal hopper (z = 0). Poses: `sit`, `leap`, `land`.
  carrier       6 m glossy black carrier holding a pale crumb. Poses: `walk` (4 steps).
  star          120 m five-armed rock-pool sea star (r = 60 m). Poses: `creep` (3 poses).
  flower        40 m across rock-pool flower. Poses: `open`, `half`, `shut`.
  glassling     40 m transparent darting pool creature (`TRI_GLASS`). Poses: `dart`, `hover`.
  moon          60 m diameter glass sphere (`TRI_GLASS`) with an iridescent rainbow rim.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    loft, loft_path, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_RUNNER_BODY = 1
MAT_RUNNER_DARK = 2
MAT_HOPPER = 3
MAT_BLACK = 4
MAT_CRUMB = 5
MAT_STAR = 6
MAT_FLOWER_STEM = 7
MAT_FLOWER_PETAL = 8
MAT_FLOWER_CORE = 9
MAT_GLASS_BODY = 10
MAT_GLASS_SPINE = 11
MAT_MOON = 12


def _paint_wildlife(P, N, part, hidden):
  """3D surface shader for runners, hoppers, carriers, stars, flowers, glasslings, and moons."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.06, octaves=3, seed=51)
  fine = fbm3(P, scale=0.25, octaves=2, seed=89)

  # Runner plumage: crisp bright white belly transitioning cleanly to cool grey back & wings.
  m_rb = part == MAT_RUNNER_BODY
  if np.any(m_rb):
    up = smoothstep(-0.15, 0.35, N[m_rb, 2])
    c_wht = np.array([0.94, 0.94, 0.92])
    c_gry = np.array([0.48, 0.52, 0.57])
    rgb[m_rb] = (c_wht[None, :] * (1.0 - up[:, None]) + c_gry[None, :] * up[:, None]) * (0.92 + 0.12 * g[m_rb, None]) * (1.0 - hidden[m_rb, None] * 0.25)

  m_rd = part == MAT_RUNNER_DARK
  if np.any(m_rd):
    rgb[m_rd] = np.array([0.14, 0.15, 0.17])[None, :] * (0.88 + 0.20 * fine[m_rd, None])

  # Hopper glossy olive-amber curved carapace.
  m_hp = part == MAT_HOPPER
  if np.any(m_hp):
    seg = 0.5 + 0.5 * np.sin(P[m_hp, 0] * 1.4)
    c0 = np.array([0.36, 0.32, 0.18])
    c1 = np.array([0.66, 0.56, 0.30])
    rgb[m_hp] = (c0[None, :] * (1.0 - seg[:, None] * 0.65) + c1[None, :] * (seg[:, None] * 0.65)) * (1.0 - hidden[m_hp, None] * 0.30)

  m_blk = part == MAT_BLACK
  if np.any(m_blk):
    rgb[m_blk] = np.array([0.07, 0.07, 0.09])[None, :] * (0.88 + 0.20 * fine[m_blk, None])

  m_cr = part == MAT_CRUMB
  if np.any(m_cr):
    rgb[m_cr] = np.array([0.95, 0.84, 0.52])[None, :] * (0.88 + 0.20 * fine[m_cr, None])

  # Sea star: vivid coral-vermilion with cream-speckled dorsal tubercles.
  m_st = part == MAT_STAR
  if np.any(m_st):
    bump = smoothstep(0.62, 0.84, fine[m_st]) * smoothstep(0.2, 0.8, N[m_st, 2])
    c_cor = np.array([0.84, 0.28, 0.16])
    c_org = np.array([0.92, 0.50, 0.20])
    c_dot = np.array([0.96, 0.88, 0.72])
    base = c_cor[None, :] * (1.0 - g[m_st, None] * 0.55) + c_org[None, :] * (g[m_st, None] * 0.55)
    rgb[m_st] = (base * (1.0 - bump[:, None] * 0.72) + c_dot[None, :] * (bump[:, None] * 0.72)) * (1.0 - hidden[m_st, None] * 0.32)

  m_fs = part == MAT_FLOWER_STEM
  if np.any(m_fs):
    rgb[m_fs] = np.array([0.44, 0.12, 0.18])[None, :] * (0.86 + 0.22 * g[m_fs, None])

  m_fp = part == MAT_FLOWER_PETAL
  if np.any(m_fp):
    pf = P[m_fp]
    rad = np.clip(np.hypot(pf[:, 0], pf[:, 1]) / 20.0, 0.0, 1.0)
    c_in = np.array([0.84, 0.22, 0.42])
    c_tip = np.array([0.98, 0.78, 0.34])
    rgb[m_fp] = c_in[None, :] * (1.0 - rad[:, None] * 0.75) + c_tip[None, :] * (rad[:, None] * 0.75)

  m_fc = part == MAT_FLOWER_CORE
  if np.any(m_fc):
    rgb[m_fc] = np.array([0.98, 0.86, 0.30])
    shine[m_fc] = 16

  m_gb = part == MAT_GLASS_BODY
  if np.any(m_gb):
    rgb[m_gb] = np.array([0.62, 0.90, 0.96])[None, :] * (0.90 + 0.16 * g[m_gb, None])
    shine[m_gb] = 16

  m_gs = part == MAT_GLASS_SPINE
  if np.any(m_gs):
    rgb[m_gs] = np.array([0.88, 0.96, 0.98])
    shine[m_gs] = 20

  # Glass moon: luminous soap-bubble iridescent rainbow spectrum wrapped around the sphere.
  m_mn = part == MAT_MOON
  if np.any(m_mn):
    pm = P[m_mn]
    nm = N[m_mn]
    # Iridescent phase driven by polar angle + azimuth so every viewing angle catches a rainbow band!
    ang = nm[:, 2] * 3.8 + np.arctan2(nm[:, 1], nm[:, 0]) * 1.0 + g[m_mn] * 1.4
    r_c = 0.56 + 0.42 * np.sin(ang)
    g_c = 0.56 + 0.42 * np.sin(ang + 2.094)
    b_c = 0.58 + 0.40 * np.sin(ang + 4.188)
    rgb[m_mn] = np.stack([r_c, g_c, b_c], axis=-1)
    shine[m_mn] = 20

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build_runner_body():
  """Build `runner_body`: surf shorebird body (white belly, grey back) + 60 m needle bill."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("neck", "body", (26.0, 0.0, 8.0))
  m = Mesh()

  # Plump aerodynamic shorebird body (-38 to +32 m), white belly & cool grey back.
  body_path = [
      (-38.0, 0.0,  2.0),
      (-24.0, 0.0,  1.0),
      ( -8.0, 0.0,  0.0),
      ( 10.0, 0.0,  1.5),
      ( 25.0, 0.0,  6.0),
      ( 33.0, 0.0, 11.0),
  ]
  body_profs = [
      ( 2.0,  1.2, 8),
      (11.0,  8.5, 8),
      (17.5, 14.5, 8),
      (16.5, 14.0, 8),
      (11.0, 10.5, 8),
      ( 6.0,  6.0, 8),
  ]
  m.merge(loft_path(body_path, body_profs, bone="body", part=MAT_RUNNER_BODY,
                    smooth=True, importance=2.2))

  # Dark wingtip tail-flight accent & folded wing shoulder ledges.
  m.merge(wedge((-31.0, 0.0, 3.2), (18.0, 10.0, 2.8), top_scale=(0.55, 0.45),
                bone="body", part=MAT_RUNNER_DARK, smooth=True))

  # Alert neck, rounded head, dark glossy eyes, and 60.0 m slender dark needle bill!
  neck_path = [
      (26.0, 0.0,  8.0),
      (34.0, 0.0, 16.0),
      (43.0, 0.0, 22.0),
      (48.0, 0.0, 21.5),
  ]
  neck_profs = [(6.5, 6.5, 8), (6.0, 6.0, 8), (8.2, 8.0, 8), (4.5, 4.5, 8)]
  m.merge(loft_path(neck_path, neck_profs, bone="neck", part=MAT_RUNNER_BODY,
                    smooth=True, importance=1.6))
  for sgn in (1.0, -1.0):
    m.merge(box((44.5, sgn * 7.2, 23.2), (3.4, 2.4, 3.4), bone="neck",
                part=MAT_RUNNER_DARK, flags=TRI_SHINY, smooth=True))

  # 60.0 m long slender dark needle bill extending from face (47, 0, 20) to tip (106, 0, 12).
  m.merge(rod((47.0, 0.0, 20.0), (106.0, 0.0, 12.0), r0=2.8, r1=0.35, sides=6,
              bone="neck", part=MAT_RUNNER_DARK, flags=TRI_SHINY, smooth=True, importance=1.8))

  p_run = {"body": (0.0, 4.0, 0.0), "neck": (0.0, 6.0, 0.0)}
  # Stabbing straight down into the wet sand with the 60 m needle bill!
  p_stab = {"body": (0.0, 24.0, 0.0), "neck": (0.0, 56.0, 0.0)}

  anims = [
      AnimDef("run", [p_run], ticks=12, loop=True),
      AnimDef("stab", [p_stab], ticks=8, loop=False),
  ]
  tags = [
      TagDef("hip_l", "body", (0.0, 10.0, -10.0), (0.0, 0.0, -1.0)),
      TagDef("hip_r", "body", (0.0, -10.0, -10.0), (0.0, 0.0, -1.0)),
      TagDef("bill", "neck", (106.0, 0.0, 12.0), (0.99, 0.0, -0.13)),
  ]
  return Figure("runner_body", m, sk, _paint_wildlife, anims, tags=tags,
                skin_size=128, radius=108.0, height=50.0)


def build_hopper():
  """Build `hopper`: 15 m arched coastal beach-hopper (poses: sit, leap, land)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 3.8))
  sk.add("tail", "body", (-3.5, 0.0, 3.6))
  sk.add("leg_l", "body", (-1.5, 2.2, 2.6))
  sk.add("leg_r", "body", (-1.5, -2.2, 2.6))
  m = Mesh()

  # Curved segmented amphipod/hopper arch (~15 m long including antennae & tail).
  body_path = [
      (-3.5, 0.0, 3.6),
      (-0.5, 0.0, 5.2),
      ( 3.0, 0.0, 5.0),
      ( 5.4, 0.0, 3.4),
      ( 6.4, 0.0, 2.0),
  ]
  body_profs = [(2.4, 2.2, 6), (2.8, 2.5, 6), (2.7, 2.4, 6), (2.2, 2.0, 6), (1.2, 1.1, 6)]
  m.merge(loft_path(body_path, body_profs, bone="body", part=MAT_HOPPER,
                    flags=TRI_SHINY, smooth=True, importance=2.0))

  # Curled hind tail segments.
  tail_path = [(-3.5, 0.0, 3.6), (-6.2, 0.0, 2.4), (-7.6, 0.0, 0.8)]
  tail_profs = [(2.2, 2.0, 6), (1.6, 1.4, 6), (0.5, 0.4, 6)]
  m.merge(loft_path(tail_path, tail_profs, bone="tail", part=MAT_HOPPER,
                    flags=TRI_SHINY, smooth=True, importance=1.4))

  # Big dark eyes & long sweeping antennae.
  for sgn in (1.0, -1.0):
    m.merge(box((5.6, sgn * 1.8, 3.6), (1.5, 1.2, 1.5), bone="body",
                part=MAT_BLACK, flags=TRI_SHINY, smooth=True))
    m.merge(rod((6.0, sgn * 1.0, 3.4), (9.8, sgn * 3.6, 6.2), r0=0.35, r1=0.12, sides=3,
                bone="body", part=MAT_HOPPER, smooth=True))
    # Forelegs.
    m.merge(rod((3.2, sgn * 2.1, 2.6), (4.6, sgn * 3.0, 0.0), r0=0.50, r1=0.25, sides=4,
                bone="body", part=MAT_HOPPER, smooth=True))

  # Powerful coiled jumping hind legs.
  for sgn, lbone in ((1.0, "leg_l"), (-1.0, "leg_r")):
    m.merge(rod((-1.5, sgn * 2.2, 2.6), (-4.2, sgn * 3.6, 4.6), r0=0.95, r1=0.65, sides=4,
                bone=lbone, part=MAT_HOPPER, flags=TRI_SHINY, smooth=True))
    m.merge(rod((-4.2, sgn * 3.6, 4.6), (-0.8, sgn * 3.4, 0.0), r0=0.60, r1=0.25, sides=4,
                bone=lbone, part=MAT_HOPPER, smooth=True))

  p_sit = {"ground_z": 0.0}
  p_leap = {
      "body.pos": (0.0, 0.0, 2.2),
      "body": (0.0, -24.0, 0.0),
      "tail": (0.0, -28.0, 0.0),
      "leg_l": (0.0, -56.0, 0.0),
      "leg_r": (0.0, -56.0, 0.0),
  }
  p_land = {
      "body": (0.0, 18.0, 0.0),
      "tail": (0.0, 22.0, 0.0),
      "leg_l": (0.0, 18.0, 0.0),
      "leg_r": (0.0, 18.0, 0.0),
      "ground_z": 0.0,
  }
  anims = [
      AnimDef("sit", [p_sit], ticks=12, loop=True),
      AnimDef("leap", [p_leap], ticks=12, loop=False),
      AnimDef("land", [p_land], ticks=10, loop=False),
  ]
  tags = [
      TagDef("head", "body", (6.2, 0.0, 3.0), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 3.8), (1.0, 0.0, 0.0)),
  ]
  return Figure("hopper", m, sk, _paint_wildlife, anims, tags=tags,
                skin_size=64, radius=8.5, height=7.0)


def build_carrier():
  """Build `carrier`: 6 m glossy black ant-carrier holding a pale crumb (4-step walk)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 1.4))
  sk.add("tripod_a", "body", (0.0, 0.0, 1.2))
  sk.add("tripod_b", "body", (0.0, 0.0, 1.2))
  m = Mesh()

  # Glossy black three-segment body (6 m long): gaster (-2.2), thorax (0.0), head (+1.9).
  m.merge(revolve([(0.1, -3.1), (1.15, -2.2), (1.15, -1.2), (0.35, -0.6)],
                  sides=6, axis="x", center=(0.0, 0.0, 1.5), bone="body",
                  part=MAT_BLACK, flags=TRI_SHINY, smooth=True, importance=1.4))
  m.merge(revolve([(0.35, -0.6), (0.78, 0.1), (0.72, 0.9), (0.35, 1.2)],
                  sides=6, axis="x", center=(0.0, 0.0, 1.4), bone="body",
                  part=MAT_BLACK, flags=TRI_SHINY, smooth=True, importance=1.0))
  m.merge(revolve([(0.35, 1.2), (0.95, 1.8), (0.85, 2.4), (0.20, 2.7)],
                  sides=6, axis="x", center=(0.0, 0.0, 1.5), bone="body",
                  part=MAT_BLACK, flags=TRI_SHINY, smooth=True, importance=1.2))

  # Bright golden-cream crumb held high in its jaws (reads crisply in a caravan!).
  m.merge(wedge((3.2, 0.0, 2.2), (2.0, 2.2, 1.9), top_scale=(0.76, 0.78),
                rot=(12.0, -8.0, 18.0), bone="body", part=MAT_CRUMB, smooth=False, importance=2.2))

  # Six brisk walking legs split into alternating tripod groups A and B.
  leg_specs = [
      ( 1.0,  1.0, "tripod_a"),
      ( 0.0, -1.0, "tripod_a"),
      (-1.0,  1.0, "tripod_a"),
      ( 1.0, -1.0, "tripod_b"),
      ( 0.0,  1.0, "tripod_b"),
      (-1.0, -1.0, "tripod_b"),
  ]
  for lx, sgn, bname in leg_specs:
    m.merge(rod((lx, sgn * 0.6, 1.3), (lx + 0.3, sgn * 2.1, 0.0),
                r0=0.22, r1=0.12, sides=3, bone=bname, part=MAT_BLACK, smooth=True))

  walk_poses = []
  for k in range(4):
    ph = 2.0 * math.pi * k / 4.0
    sw = math.sin(ph)
    walk_poses.append({
        "body.pos": (0.0, 0.0, 0.14 * abs(math.cos(ph))),
        "body": (3.0 * sw, 0.0, 0.0),
        "tripod_a": (0.0, 16.0 * sw, 18.0 * sw),
        "tripod_b": (0.0, -16.0 * sw, -18.0 * sw),
    })

  tags = [
      TagDef("crumb", "body", (3.2, 0.0, 2.2), (1.0, 0.0, 0.0)),
      TagDef("head", "body", (2.2, 0.0, 1.5), (1.0, 0.0, 0.0)),
  ]
  return Figure("carrier", m, sk, _paint_wildlife, [AnimDef("walk", walk_poses, ticks=5, loop=True)],
                tags=tags, skin_size=64, radius=4.2, height=3.4)


def build_star():
  """Build `star`: 120 m five-armed rock-pool sea star (radius 60 m, 3 poses of creeping)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  for k in range(5):
    ang = 2.0 * math.pi * k / 5.0
    sk.add(f"arm_{k}", "body", (math.cos(ang) * 16.0, math.sin(ang) * 16.0, 3.0))
  m = Mesh()

  # Central domed disc (radius 18 m, height 11 m).
  m.merge(revolve([(20.0, 0.0), (19.0, 4.5), (12.0, 9.5), (0.2, 11.2)],
                  sides=10, bone="body", part=MAT_STAR, flags=TRI_SHINY, smooth=True, importance=1.6))

  # Five tapering coral-vermilion arms reaching out to r = 60.0 m (120 m across).
  for k in range(5):
    ang = 2.0 * math.pi * k / 5.0
    ca, sa = math.cos(ang), math.sin(ang)
    path = [
        (ca * 14.0, sa * 14.0, 4.2),
        (ca * 28.0, sa * 28.0, 3.6),
        (ca * 44.0, sa * 44.0, 2.6),
        (ca * 55.0, sa * 55.0, 1.8),
        (ca * 60.0, sa * 60.0, 1.2),
    ]
    profs = [(9.5, 4.5, 6), (7.6, 3.8, 6), (5.2, 2.8, 6), (2.8, 1.8, 6), (0.5, 0.5, 6)]
    m.merge(loft_path(path, profs, bone=f"arm_{k}", part=MAT_STAR,
                      flags=TRI_SHINY, smooth=True, importance=1.6))

  # Three poses of slow organic creeping (alternating arms curl/reach/lift).
  creep_poses = []
  for f in range(3):
    p = {"body.pos": (0.0, 0.0, 0.4 * math.sin(2.0 * math.pi * f / 3.0))}
    for k in range(5):
      ph = 2.0 * math.pi * (f / 3.0 + k / 5.0)
      p[f"arm_{k}"] = (0.0, -7.0 * math.sin(ph), 10.0 * math.cos(ph))
    creep_poses.append(p)

  tags = [
      TagDef("center", "body", (0.0, 0.0, 11.0), (0.0, 0.0, 1.0)),
      TagDef("arm_0", "arm_0", (60.0, 0.0, 1.2), (1.0, 0.0, 0.0)),
  ]
  return Figure("star", m, sk, _paint_wildlife, [AnimDef("creep", creep_poses, ticks=16, loop=True)],
                tags=tags, skin_size=128, radius=60.0, height=14.0)


def build_flower():
  """Build `flower`: 40 m across rock-pool flower (poses: open, half, shut)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  n_pet = 10
  for k in range(n_pet):
    ang = 2.0 * math.pi * k / n_pet
    sk.add(f"pet_{k}", "body", (math.cos(ang) * 5.2, math.sin(ang) * 5.2, 6.2))
  m = Mesh()

  # Stout crimson stem base (z = 0..6.5 m) & glowing golden center disc.
  m.merge(revolve([(7.2, 0.0), (6.4, 3.2), (5.8, 6.4)], sides=8,
                  bone="body", part=MAT_FLOWER_STEM, smooth=True, importance=1.2))
  m.merge(revolve([(5.6, 6.2), (4.2, 7.6), (0.2, 8.2)], sides=8,
                  bone="body", part=MAT_FLOWER_CORE, smooth=True, importance=1.4))

  # Ten lush curling petals hinged around the crown rim (reaching r = 20.0 m -> 40 m across!).
  for k in range(n_pet):
    ang = 2.0 * math.pi * k / n_pet
    ca, sa = math.cos(ang), math.sin(ang)
    ta, tb = -sa, ca
    w0, w1, w2 = 2.4, 3.6, 0.8
    r0, r1, r2 = 5.2, 13.5, 20.0
    z0, z1, z2 = 6.2, 7.6, 5.8
    m.merge(quad_strip(
        [(ca * r0 + ta * w0, sa * r0 + tb * w0, z0),
         (ca * r1 + ta * w1, sa * r1 + tb * w1, z1),
         (ca * r2 + ta * w2, sa * r2 + tb * w2, z2)],
        [(ca * r0 - ta * w0, sa * r0 - tb * w0, z0),
         (ca * r1 - ta * w1, sa * r1 - tb * w1, z1),
         (ca * r2 - ta * w2, sa * r2 - tb * w2, z2)],
        bone=f"pet_{k}", part=MAT_FLOWER_PETAL, flags=TRI_BOTH, importance=1.6,
    ))

  def make_bloom(curl_deg):
    p = {}
    for k in range(n_pet):
      ang = 2.0 * math.pi * k / n_pet
      # Rotate each petal upward around its local tangent axis (-sin(ang), cos(ang), 0).
      # Approximated cleanly via (rx, ry) = (sin(ang)*curl, -cos(ang)*curl).
      p[f"pet_{k}"] = (math.sin(ang) * curl_deg, -math.cos(ang) * curl_deg, 0.0)
    return p

  anims = [
      AnimDef("open", [make_bloom(0.0)], ticks=12, loop=True),
      AnimDef("half", [make_bloom(42.0)], ticks=12, loop=True),
      AnimDef("shut", [make_bloom(84.0)], ticks=12, loop=True),
  ]
  tags = [TagDef("center", "body", (0.0, 0.0, 8.2), (0.0, 0.0, 1.0))]
  return Figure("flower", m, sk, _paint_wildlife, anims, tags=tags,
                skin_size=64, radius=20.0, height=18.0)


def build_glassling():
  """Build `glassling`: 40 m transparent darting pool creature (`TRI_GLASS`, poses: dart, hover)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("tail_1", "body", (-6.0, 0.0, 0.0))
  sk.add("tail_2", "tail_1", (-15.0, 0.0, 0.0))
  m = Mesh()

  # Sleek translucent crystalline body (40 m long: x = -22 to +18 m).
  path = [(-22.0, 0.0, 0.0), (-14.0, 0.0, 0.0), (-4.0, 0.0, 0.2),
          (6.0, 0.0, 0.4), (14.0, 0.0, 0.2), (18.0, 0.0, 0.0)]
  profs = [(0.6, 1.6, 6), (2.2, 3.0, 6), (4.2, 4.6, 6),
           (4.8, 5.2, 6), (3.0, 3.2, 6), (0.5, 0.5, 6)]
  bones = ["tail_2", "tail_1", "body", "body", "body", "body"]
  m.merge(loft_path(path, profs, ring_bones=bones, part=MAT_GLASS_BODY,
                    flags=TRI_GLASS | TRI_BOTH | TRI_SHINY, smooth=True, importance=2.0))

  # Solid faint luminous inner spine & twin dark eyes visible inside the transparent body!
  m.merge(rod((-16.0, 0.0, 0.0), (12.0, 0.0, 0.2), r0=0.45, r1=0.85, sides=4,
              bone="body", part=MAT_GLASS_SPINE, smooth=True))
  for sgn in (1.0, -1.0):
    m.merge(box((13.5, sgn * 2.2, 0.8), (1.8, 1.4, 1.8), bone="body",
                part=MAT_BLACK, flags=TRI_SHINY, smooth=True))
    # Sweeping translucent side fins.
    m.merge(quad_strip(
        [(8.0, sgn * 4.2, 0.0), (1.0, sgn * 4.0, -0.5)],
        [(2.0, sgn * 12.5, -1.2), (-6.0, sgn * 11.0, -1.8)],
        bone="body", part=MAT_GLASS_BODY, flags=TRI_GLASS | TRI_BOTH, importance=1.2,
    ))

  # Broad translucent tail fan snapping side-to-side.
  m.merge(quad_strip(
      [(-20.0, 0.0,  1.2), (-28.0, 0.0,  7.5)],
      [(-20.0, 0.0, -1.2), (-28.0, 0.0, -7.5)],
      bone="tail_2", part=MAT_GLASS_BODY, flags=TRI_GLASS | TRI_BOTH, importance=1.4,
  ))

  dart_poses = []
  for k in range(4):
    ph = 2.0 * math.pi * k / 4.0
    dart_poses.append({
        "body": (0.0, 0.0, 8.0 * math.sin(ph)),
        "tail_1": (0.0, 0.0, -24.0 * math.sin(ph)),
        "tail_2": (0.0, 0.0, 32.0 * math.cos(ph)),
    })

  anims = [
      AnimDef("dart", dart_poses, ticks=4, loop=True),
      AnimDef("hover", [{}], ticks=12, loop=True),
  ]
  tags = [
      TagDef("head", "body", (18.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("tail", "tail_2", (-26.0, 0.0, 0.0), (-1.0, 0.0, 0.0)),
  ]
  return Figure("glassling", m, sk, _paint_wildlife, anims, tags=tags,
                skin_size=64, radius=24.0, height=16.0)
