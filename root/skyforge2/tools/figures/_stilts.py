"""Sculpt and animate Mission 11's native 200 m Stilt Walkers (`stilt_body`, `stilt_leg`,
`stilt_needle`) for Dioptase's turquoise Shallows and white salt flats.

Figures, measures, and triangle budgets (seven walkers in sight at once):
  stilt_body    Pale pearly ribbed drop-shell native walker body (~90 m long along +x,
                45 m wide, ~136 tris). Origin between hips (0, 0, 0). Cluster of glowing
                amber eyes at front below (`lamp="eye"`) and four hanging sensory feelers.
                Tags: `hip_l (0, +15, -4)`, `hip_r (0, -15, -4)`, `mouth (+36, 0, -8)`,
                `eye (+40, 0, -2)`. Movements: `run` (4 poses), `stab` (1 pose pitched down).
  stilt_leg     Single 100.0 m leg segment along -z (0 to -100 m; used for thigh and shin),
                7 m thick at top with thickened joint bulb, 4 m thick at bottom, dark coral
                with pale pearly rings (~30 tris). Tags: `top (0,0,0)`, `end (0,0,-100)`.
  stilt_needle  100.0 m stabbing lance along -z (0 to -100 m), 5 m thick at root, tapering
                razor-sharp; pearly white fluted outer facets with glowing amber core
                (~28 tris). Tags: `root (0,0,0)`, `tip (0,0,-100)`.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_HEAD,
    loft, rod, box,
    fbm3, smoothstep,
)

MAT_PEARL_SHELL = 1
MAT_CORAL_BELLY = 2
MAT_FEELER = 3
MAT_AMBER_EYE = 4
MAT_LEG_CORAL = 5
MAT_NEEDLE = 6


def _paint_stilts(P, N, part, hidden):
  """3D surface shader for Dioptase's pearly-shell, dark-coral, and amber-eyed native walkers."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.055, octaves=2, seed=47)
  fine = fbm3(P, scale=0.22, octaves=2, seed=89)

  # Iridescent pale mother-of-pearl ribbed drop-shell back (subtle aqua-pearl sheen, warm cream
  # crest, dark coral recessed rib grooves so the ribbed shell reads crisply over white salt!).
  m_sh = part == MAT_PEARL_SHELL
  if np.any(m_sh):
    ps = P[m_sh]
    up = smoothstep(-0.25, 0.72, N[m_sh, 2])
    rib = smoothstep(0.76, 0.95, np.abs(np.sin(ps[:, 0] * 0.24)))
    c_pearl = np.array([0.88, 0.93, 0.92]) * (0.92 + 0.10 * g[m_sh, None])
    c_nacre = np.array([0.66, 0.84, 0.84])
    c_groove = np.array([0.44, 0.28, 0.26])
    col = c_nacre[None, :] * (1.0 - up[:, None] * 0.72) + c_pearl * (up[:, None] * 0.72)
    col = col * (1.0 - rib[:, None] * 0.55) + c_groove[None, :] * (rib[:, None] * 0.55)
    rgb[m_sh] = col * (1.0 - hidden[m_sh, None] * 0.26)

  # Warm muted dark-coral underside around hip sockets and mouth cavity.
  m_cb = part == MAT_CORAL_BELLY
  if np.any(m_cb):
    c0 = np.array([0.46, 0.19, 0.18])
    c1 = np.array([0.68, 0.34, 0.28])
    k = np.clip(0.35 + 0.45 * g[m_cb], 0.0, 1.0)
    rgb[m_cb] = (c0[None, :] * (1.0 - k[:, None]) + c1[None, :] * k[:, None]) * (1.0 - hidden[m_cb, None] * 0.28)

  # Pale rose-pearl hanging sensory feelers.
  m_fl = part == MAT_FEELER
  if np.any(m_fl):
    pf = P[m_fl]
    tip = 1.0 - smoothstep(-28.0, -8.0, pf[:, 2])
    c0 = np.array([0.78, 0.62, 0.58])
    c1 = np.array([0.96, 0.72, 0.26])
    rgb[m_fl] = c0[None, :] * (1.0 - tip[:, None] * 0.75) + c1[None, :] * (tip[:, None] * 0.75)
    shine[m_fl] = (tip * 18.0).astype(np.uint8)

  # Glowing warm amber eye cluster (`lamp="eye"`).
  m_ey = part == MAT_AMBER_EYE
  if np.any(m_ey):
    rgb[m_ey] = np.array([1.00, 0.78, 0.18])
    shine[m_ey] = 31

  # Dark coral stilt leg with crisp pale pearly rings spaced down its 100 m shaft.
  m_lg = part == MAT_LEG_CORAL
  if np.any(m_lg):
    pl = P[m_lg]
    ring = smoothstep(0.84, 0.96, np.abs(np.cos(pl[:, 2] * (math.pi / 16.0))))
    joint_cap = smoothstep(-7.5, -1.5, pl[:, 2])
    c_coral = np.array([0.44, 0.16, 0.16]) * (0.86 + 0.24 * fine[m_lg, None])
    c_ring = np.array([0.92, 0.90, 0.84])
    c_joint = np.array([0.62, 0.28, 0.24])
    col = c_coral * (1.0 - joint_cap[:, None] * 0.55) + c_joint[None, :] * (joint_cap[:, None] * 0.55)
    col = col * (1.0 - ring[:, None] * 0.88) + c_ring[None, :] * (ring[:, None] * 0.88)
    rgb[m_lg] = col * (1.0 - hidden[m_lg, None] * 0.24)

  # Stabbing lance: crisp pearly-white blade facets framing a glowing amber core vein!
  m_nd = part == MAT_NEEDLE
  if np.any(m_nd):
    pn = P[m_nd]
    ang = np.arctan2(pn[:, 1], pn[:, 0])
    # Four glowing amber core channels running straight down the fluted white needle.
    core = smoothstep(0.70, 0.92, np.abs(np.cos(ang * 2.0)))
    tip_hot = 1.0 - smoothstep(-98.0, -76.0, pn[:, 2])
    glow = np.clip(np.maximum(core * 0.85, tip_hot), 0.0, 1.0)
    c_white = np.array([0.95, 0.96, 0.94])
    c_amber = np.array([1.00, 0.72, 0.16])
    rgb[m_nd] = c_white[None, :] * (1.0 - glow[:, None] * 0.88) + c_amber[None, :] * (glow[:, None] * 0.88)
    shine[m_nd] = np.where(glow > 0.40, 28, 8).astype(np.uint8)

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build_stilt_body():
  """Build `stilt_body` (`FIG_STILT_BODY`): 90x45 m pearly ribbed drop-shell native walker (~136t)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("feel", "body", (32.0, 0.0, -7.0))
  m = Mesh()

  # Flattened drop-shaped ribbed carapace (~90 m long: x = -46..+44 m, 45 m wide: y = +/-22.5 m).
  # Broad rounded prow around x = +16..+32 m, tapering smoothly into a streamlined drop tail at -46 m.
  # 6 stations x 8 radial sides -> 5*8*2 + 2*6 = 92 tris for the entire sculpted drop-shell!
  drop_specs = [
      # (x, ry, z_top, z_bot)
      (-46.0,  2.2,  3.5,  0.5),
      (-28.0, 11.5,  8.5, -2.5),
      ( -8.0, 19.5, 13.0, -5.5),
      ( 12.0, 22.5, 14.5, -7.5),   # widest point ahead of hips (flattened drop silhouette!)
      ( 30.0, 17.5, 11.5, -8.5),   # broad brow housing amber eyes below
      ( 44.0,  5.5,  4.0, -5.5),   # rounded prow lip
  ]
  nsides = 8
  rings = []
  for x, ry, zt, zb in drop_specs:
    zm = 0.5 * (zt + zb)
    rz = 0.5 * (zt - zb)
    ring = []
    for k in range(nsides):
      ang = 2.0 * math.pi * k / nsides
      # Slightly vaulted ribbed upper dome, flatter coral belly underneath.
      cy, sz = math.cos(ang), math.sin(ang)
      z = zm + (sz * rz * 1.08 if sz >= 0.0 else sz * rz * 0.92)
      ring.append((x, cy * ry, z))
    rings.append(ring)

  shell = loft(rings, cap_start=True, cap_end=True, bone="body",
               part=MAT_PEARL_SHELL, flags=TRI_SHINY, smooth=True, importance=2.6)
  for ti, (a, b, c) in enumerate(shell.tris):
    mid = (shell.verts[a] + shell.verts[b] + shell.verts[c]) / 3.0
    if mid[2] < -4.2:
      shell.parts[ti] = MAT_CORAL_BELLY
  m.merge(shell)

  # Cluster of 3 glowing amber eyes nestled at the front below (+x ~ 37..41, z ~ -2..-4; 3x12=36 tris?
  # Keep ultra-tight: use 3 four-sided diamond eye orbs = 3x6 = 18 tris total!).
  for ex, ey, ez, sz in (
      (40.5,  0.0, -2.0, 3.6),
      (37.5,  6.5, -3.5, 2.8),
      (37.5, -6.5, -3.5, 2.8),
  ):
    em = Mesh()
    v_f = em.add_vert((ex + sz, ey, ez), bone="body")
    v_b = em.add_vert((ex - sz * 0.5, ey, ez), bone="body")
    v_u = em.add_vert((ex, ey, ez + sz * 0.8), bone="body")
    v_d = em.add_vert((ex, ey, ez - sz * 0.8), bone="body")
    v_l = em.add_vert((ex, ey + sz * 0.8, ez), bone="body")
    v_r = em.add_vert((ex, ey - sz * 0.8, ez), bone="body")
    for p1, p2 in ((v_u, v_l), (v_l, v_d), (v_d, v_r), (v_r, v_u)):
      em.add_tri(v_f, p1, p2, part=MAT_AMBER_EYE, flags=TRI_SHINY, importance=1.4, lamp="eye")
    m.merge(em)

  # Four hanging pearly-coral sensory feelers dangling beneath the front chin (4 x 6 = 24 tris!).
  for fx, fy, fz, tip_x, tip_y, tip_z in (
      (34.0,  7.5, -7.0, 29.0, 11.5, -26.0),
      (34.0, -7.5, -7.0, 29.0,-11.5, -26.0),
      (26.0, 12.5, -6.5, 19.0, 17.0, -23.0),
      (26.0,-12.5, -6.5, 19.0,-17.0, -23.0),
  ):
    m.merge(rod((fx, fy, fz), (tip_x, tip_y, tip_z), r0=1.35, r1=0.22, sides=3,
                cap_start=False, cap_end=False, bone="feel", part=MAT_FEELER, smooth=True))

  # Movements: RUN (4 poses, gentle stride bob & feeler swing) and STAB (front pitched down!).
  run_poses = []
  for k in range(4):
    ph = 2.0 * math.pi * k / 4.0
    run_poses.append({
        "body.pos": (0.0, 0.0, 2.2 * math.sin(ph)),
        "body": (3.0 * math.cos(ph), 2.5 * math.sin(ph), 0.0),
        "feel": (0.0, 10.0 * math.sin(ph), 0.0),
    })
  stab_pose = {
      "body.pos": (4.0, 0.0, -3.5),
      "body": (0.0, 32.0, 0.0),   # nose/front bent far down toward the salt flats!
      "feel": (0.0, 24.0, 0.0),
  }

  anims = [
      AnimDef("run", run_poses, ticks=7, loop=True),
      AnimDef("stab", [stab_pose], ticks=10, loop=False),
  ]
  tags = [
      TagDef("hip_l", "body", (0.0,  15.0, -4.0), (0.0, 0.0, -1.0)),
      TagDef("hip_r", "body", (0.0, -15.0, -4.0), (0.0, 0.0, -1.0)),
      TagDef("mouth", "body", (36.0,  0.0, -8.0), (0.0, 0.0, -1.0)),
      TagDef("eye",   "body", (40.5,  0.0, -2.0), (1.0, 0.0,  0.0)),
  ]
  lamps = [LampDef("eye", (1.00, 0.72, 0.16), size_m=8.0, kind=LAMP_HEAD, mirrors=False)]
  return Figure("stilt_body", m, sk, _paint_stilts, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=48.0, height=34.0)


def build_stilt_leg():
  """Build `stilt_leg` (`FIG_STILT_LEG`): 100 m coral-and-ringed leg segment along -z (~30 tris)."""
  sk = Skeleton()
  m = Mesh()

  # Origin at (0,0,0), extends straight down along -z to (0,0,-100.0 m).
  # Thickened joint bulb at top (r = 4.6 m around z = 0..-4), tapering from 7 m thick (r = 3.5)
  # to 4 m thick (r = 2.0) at z = -100 m. 5-sided x 3 vertical bands = 30 tris (no hidden caps)!
  stations = [
      ( 3.0, 3.0),
      (-1.5, 4.6),   # thickened upper joint collar
      (-9.0, 3.5),   # 7.0 m thick upper shaft
      (-100.0, 2.0), # 4.0 m thick lower end
  ]
  nsides = 5
  rings = [
      [(math.cos(2.0 * math.pi * k / nsides) * r, math.sin(2.0 * math.pi * k / nsides) * r, z)
       for k in range(nsides)]
      for z, r in stations
  ]
  m.merge(loft(rings, cap_start=False, cap_end=False, part=MAT_LEG_CORAL,
               flags=TRI_SHINY, smooth=True, importance=2.2))

  tags = [
      TagDef("top", "root", (0.0, 0.0, 0.0), (0.0, 0.0, -1.0)),
      TagDef("end", "root", (0.0, 0.0, -100.0), (0.0, 0.0, -1.0)),
  ]
  return Figure("stilt_leg", m, sk, _paint_stilts, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=102.0, height=104.0)


def build_stilt_needle():
  """Build `stilt_needle` (`FIG_STILT_NEEDLE`): 100 m pearl-white & amber-core lance along -z (~24t)."""
  sk = Skeleton()
  m = Mesh()

  # 100.0 m from origin (0,0,0) straight down along -z to razor point (0,0,-100.0).
  # 5.0 m thick at root (r = 2.5 m), swelling slightly to a collared base and tapering razor-sharp!
  # 4-sided fluted diamond cross-section x 3 segments -> 24 tris!
  stations = [
      (  0.0, 2.5),
      (-12.0, 2.2),
      (-65.0, 1.15),
      (-100.0, 0.08),
  ]
  nsides = 4
  rings = [
      [(math.cos(2.0 * math.pi * k / nsides) * r, math.sin(2.0 * math.pi * k / nsides) * r, z)
       for k in range(nsides)]
      for z, r in stations
  ]
  m.merge(loft(rings, cap_start=False, cap_end=False, part=MAT_NEEDLE,
               flags=TRI_SHINY, smooth=False, importance=2.4))

  tags = [
      TagDef("root", "root", (0.0, 0.0, 0.0), (0.0, 0.0, -1.0)),
      TagDef("tip", "root", (0.0, 0.0, -100.0), (0.0, 0.0, -1.0)),
  ]
  return Figure("stilt_needle", m, sk, _paint_stilts, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=102.0, height=100.0)
