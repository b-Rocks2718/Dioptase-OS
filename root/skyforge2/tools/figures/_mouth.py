"""Sculpt and animate the Maw Thorn Worm and its winged moth emergence (`mouth`,
`mouth_jaw_l`, `mouth_jaw_r`, `mouth_winged`).

Joints and measures:
  mouth         46 x 40 x 30 m Thorn Worm head (origin at cranium base, +x forward toward
                player). Glossy black obsidian shell collar with swept-back spikes, round
                toothed throat centered at (14.5, 0, 4.4) with deep-violet gullet and a
                white-hot core in the middle. Joint tags: `jaw_l` at (15.5, +6.2, 4.4),
                `jaw_r` at (15.5, -6.2, 4.4).
  mouth_jaw_l   Curved black obsidian half-beak mandible; hinge at (0, 0, 0), rotates up
                to +52 deg around +z. Shut (0 deg) seals the round throat completely with
                `mouth_jaw_r` as a hooked black beak; open reveals the toothed throat.
  mouth_jaw_r   Mirror right obsidian half-beak mandible; hinge at (0, 0, 0), rotates up
                to -52 deg around +z.
  mouth_winged  90 m wingspan black-and-violet alien moth with translucent glassy wings,
                dark obsidian borders, deep-violet eye-spots, and feathered antennae.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    loft, loft_path, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_OBSIDIAN = 1
MAT_SPIKE = 2
MAT_THROAT_FLESH = 3
MAT_THROAT_CORE = 4
MAT_TOOTH = 5
MAT_EYE = 6
MAT_JAW_SHELL = 7
MAT_MOTH_GLASS = 8
MAT_MOTH_VEIN = 9
MAT_MOTH_BODY = 10

THROAT_Z = 4.4


def _paint_mouth(P, N, part, hidden):
  """3D surface shader for glossy obsidian worm plates, deep-violet throat, white core, and moth."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.09, octaves=3, seed=31)
  fine = fbm3(P, scale=0.35, octaves=2, seed=67)
  rim = smoothstep(0.45, 0.92, np.abs(N[:, 1]) * 0.55 + np.abs(N[:, 2]) * 0.45)

  # Primary glossy jet-black obsidian armour with cool silver-slate edge glint & thin violet seams
  # only on the cylindrical side walls (never on flat rear caps!).
  m_ob = part == MAT_OBSIDIAN
  if np.any(m_ob):
    po = P[m_ob]
    no = N[m_ob]
    base = np.array([0.04, 0.04, 0.07])[None, :] * (0.84 + 0.30 * g[m_ob, None])
    edge = np.array([0.22, 0.21, 0.34])[None, :] * (rim[m_ob, None] * 0.55)
    side_mask = smoothstep(-0.65, -0.15, no[:, 0])
    seam = smoothstep(0.92, 0.985, np.abs(np.sin(po[:, 0] * 0.34))) * side_mask
    col = (base + edge) * (1.0 - seam[:, None] * 0.72) + np.array([0.48, 0.08, 0.58])[None, :] * (seam[:, None] * 0.72)
    rgb[m_ob] = col * (1.0 - hidden[m_ob, None] * 0.28)
    shine[m_ob] = np.where(seam > 0.55, 16, 0).astype(np.uint8)

  # Sharp swept-back obsidian collar spikes with pale silver-slate beveled edges.
  m_sp = part == MAT_SPIKE
  if np.any(m_sp):
    base = np.array([0.05, 0.05, 0.09])[None, :] * (0.85 + 0.28 * fine[m_sp, None])
    edge = np.array([0.30, 0.28, 0.44])[None, :] * (rim[m_sp, None] * 0.62)
    rgb[m_sp] = (base + edge) * (1.0 - hidden[m_sp, None] * 0.22)

  # Deep-violet alien throat gullet (0x8_1_9 family) with brighter radiating vein network.
  m_tf = part == MAT_THROAT_FLESH
  if np.any(m_tf):
    pt = P[m_tf]
    ang = np.arctan2(pt[:, 2] - THROAT_Z, pt[:, 1])
    vein = smoothstep(0.76, 0.95, np.abs(np.sin(ang * 8.0 + pt[:, 0] * 0.35 + g[m_tf] * 1.6)))
    c_deep = np.array([0.36, 0.06, 0.46])
    c_vein = np.array([0.78, 0.26, 0.92])
    rgb[m_tf] = (c_deep[None, :] * (1.0 - vein[:, None] * 0.78) + c_vein[None, :] * (vein[:, None] * 0.78)) * (0.88 + 0.20 * fine[m_tf, None])
    shine[m_tf] = np.where(vein > 0.45, 22, 12).astype(np.uint8)

  # White-hot violet core right in the very center of the throat (what the player shoots).
  m_tc = part == MAT_THROAT_CORE
  if np.any(m_tc):
    rgb[m_tc] = np.array([0.98, 0.86, 1.00])
    shine[m_tc] = 31

  # Gleaming pale ivory-lavender curved teeth & jaw serrations.
  m_th = part == MAT_TOOTH
  if np.any(m_th):
    rgb[m_th] = np.array([0.92, 0.88, 0.96])[None, :] * (0.88 + 0.16 * fine[m_th, None])
    shine[m_th] = 18

  # Pure bright violet-white eyes clustered along the temples.
  m_ey = part == MAT_EYE
  if np.any(m_ey):
    rgb[m_ey] = np.array([0.96, 0.44, 1.00])
    shine[m_ey] = 31

  # Glossy jet-black obsidian half-beak jaw shells with subtle dark-violet seam accents.
  m_jw = part == MAT_JAW_SHELL
  if np.any(m_jw):
    pj = P[m_jw]
    base = np.array([0.04, 0.04, 0.08])[None, :] * (0.84 + 0.28 * g[m_jw, None])
    edge = np.array([0.28, 0.26, 0.42])[None, :] * (rim[m_jw, None] * 0.60)
    rib = smoothstep(0.92, 0.985, np.abs(np.sin(pj[:, 0] * 0.42)))
    col = (base + edge) * (1.0 - rib[:, None] * 0.55) + np.array([0.46, 0.09, 0.56])[None, :] * (rib[:, None] * 0.55)
    rgb[m_jw] = col * (1.0 - hidden[m_jw, None] * 0.24)
    shine[m_jw] = np.where(rib > 0.70, 14, 0).astype(np.uint8)

  # Translucent dark smoky-black & deep-violet moth wings with dark veins and violet eye-spots.
  m_mg = part == MAT_MOTH_GLASS
  if np.any(m_mg):
    pw = P[m_mg]
    ay = np.abs(pw[:, 1])
    v1 = smoothstep(0.80, 0.95, np.abs(np.sin(ay * 0.36 + pw[:, 0] * 0.24)))
    v2 = smoothstep(0.84, 0.97, np.abs(np.sin(pw[:, 0] * 0.55 - ay * 0.12)))
    vein = np.clip(np.maximum(v1, v2), 0.0, 1.0)
    # Dark obsidian outer border + deep smoky-violet translucent wing field.
    outer = smoothstep(32.0, 42.0, ay)
    d_eye1 = np.hypot(pw[:, 0] - 5.0, ay - 27.0)
    d_eye2 = np.hypot(pw[:, 0] + 13.0, ay - 18.0)
    eye_ring = np.maximum(
        (1.0 - smoothstep(4.0, 6.2, d_eye1)) * smoothstep(1.8, 3.2, d_eye1),
        (1.0 - smoothstep(3.0, 4.6, d_eye2)) * smoothstep(1.4, 2.4, d_eye2),
    )
    eye_dot = np.maximum(1.0 - smoothstep(0.8, 2.0, d_eye1), 1.0 - smoothstep(0.6, 1.5, d_eye2))
    glass_c = np.array([0.14, 0.06, 0.24])
    dark_c = np.array([0.04, 0.03, 0.07])
    spot_c = np.array([0.56, 0.12, 0.72])
    core_c = np.array([0.94, 0.66, 1.00])
    col = glass_c[None, :] * (1.0 - outer[:, None] * 0.72) + dark_c[None, :] * (outer[:, None] * 0.72)
    col = col * (1.0 - vein[:, None] * 0.78) + dark_c[None, :] * (vein[:, None] * 0.78)
    col = col * (1.0 - eye_ring[:, None] * 0.88) + spot_c[None, :] * (eye_ring[:, None] * 0.88)
    col = col * (1.0 - eye_dot[:, None] * 0.92) + core_c[None, :] * (eye_dot[:, None] * 0.92)
    rgb[m_mg] = col
    shine[m_mg] = np.where(eye_dot > 0.45, 24, np.where(eye_ring > 0.45, 14, 0)).astype(np.uint8)

  m_mv = part == MAT_MOTH_VEIN
  if np.any(m_mv):
    rgb[m_mv] = np.array([0.05, 0.04, 0.09])[None, :] * (0.86 + 0.24 * fine[m_mv, None])

  # Glossy near-black alien moth thorax & abdomen with narrow deep-violet segment bands.
  m_mb = part == MAT_MOTH_BODY
  if np.any(m_mb):
    ps = P[m_mb]
    seg = smoothstep(0.80, 0.95, np.abs(np.sin(ps[:, 0] * 0.55)))
    c0 = np.array([0.05, 0.04, 0.09])
    c1 = np.array([0.48, 0.09, 0.60])
    rgb[m_mb] = c0[None, :] * (1.0 - seg[:, None] * 0.72) + c1[None, :] * (seg[:, None] * 0.72)
    shine[m_mb] = np.where(seg > 0.55, 16, 0).astype(np.uint8)

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build_mouth():
  """Build `mouth`: 46 x 40 x 30 m Thorn Worm head with swept-back spiked collar & toothed throat."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("head", "body", (4.0, 0.0, THROAT_Z))
  sk.add("shell_l", "body", (-6.0, 11.0, THROAT_Z))
  sk.add("shell_r", "body", (-6.0, -11.0, THROAT_Z))

  m = Mesh()

  # 1. Rear-to-front glossy black obsidian worm cranium (46 m long, 40 m wide, 30 m tall).
  n_rad = 12
  barrel_specs = [
      (-23.0, 11.0, 10.5),
      (-14.0, 14.0, 12.6),
      (-4.0,  16.8, 14.6),  # broad flared black shell collar
      ( 6.5,  15.0, 13.6),
      (15.0,  12.2, 11.8),  # front throat bezel lip
  ]
  outer_rings = []
  for x, ry, rz in barrel_specs:
    ring = []
    for k in range(n_rad):
      ang = 2.0 * math.pi * k / n_rad
      flute = 1.06 if (k % 2 == 0) else 0.96
      ring.append((x, ry * flute * math.cos(ang), THROAT_Z + rz * flute * math.sin(ang)))
    outer_rings.append(ring)
  m.merge(loft(outer_rings, cap_start=True, cap_end=False, bone="head",
               part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=True, importance=2.2))

  # 2. Recessed round open throat funneling inward from x=+15.0 (r=11.8) to x=+6.8 (r=5.2).
  throat_specs = [
      (15.0, 12.2, 11.8),
      (14.6, 10.6, 10.4),
      (11.0,  8.2,  8.0),
      ( 6.8,  5.2,  5.2),
  ]
  throat_rings = [
      [(x, ry * math.cos(2.0 * math.pi * k / n_rad), THROAT_Z + rz * math.sin(2.0 * math.pi * k / n_rad))
       for k in range(n_rad)]
      for x, ry, rz in throat_specs
  ]
  m.merge(loft(throat_rings, cap_start=False, cap_end=False, bone="head",
               part=MAT_THROAT_FLESH, flags=TRI_BOTH, smooth=True, importance=2.6))

  # Blinding white-hot violet core dome glowing right in the center of the round throat!
  core_m = Mesh()
  v_ctr = core_m.add_vert((10.4, 0.0, THROAT_Z), bone="head")
  c_ring = [core_m.add_vert((6.8, 5.4 * math.cos(2.0 * math.pi * k / 8),
                             THROAT_Z + 5.4 * math.sin(2.0 * math.pi * k / 8)), bone="head")
            for k in range(8)]
  for k in range(8):
    core_m.add_tri(v_ctr, c_ring[k], c_ring[(k + 1) % 8],
                   part=MAT_THROAT_CORE, flags=TRI_SHINY | TRI_BOTH, importance=1.8)
  m.merge(core_m)

  # 3. Concentric rows of curved pale fangs lining the round throat (10 outer + 6 inner).
  for k in range(10):
    ang = 2.0 * math.pi * k / 10.0 + 0.16
    ca, sa = math.cos(ang), math.sin(ang)
    p0 = (14.6, ca * 10.8, THROAT_Z + sa * 10.4)
    p1 = (16.4, ca * 6.0,  THROAT_Z + sa * 5.8)
    m.merge(rod(p0, p1, r0=1.12, r1=0.14, sides=3, bone="head",
                part=MAT_TOOTH, flags=TRI_SHINY, smooth=True, importance=0.9))
  for k in range(6):
    ang = 2.0 * math.pi * k / 6.0 + 0.45
    ca, sa = math.cos(ang), math.sin(ang)
    p0 = (11.2, ca * 8.2, THROAT_Z + sa * 8.0)
    p1 = (12.8, ca * 4.4, THROAT_Z + sa * 4.2)
    m.merge(rod(p0, p1, r0=0.82, r1=0.12, sides=3, bone="head",
                part=MAT_TOOTH, flags=TRI_SHINY, smooth=True, importance=0.7))

  # 4. Flared black obsidian shell collar with 8 fierce swept-back spikes (40 m wide, 30 m tall)!
  for k in range(8):
    ang = 2.0 * math.pi * k / 8.0 + math.pi / 8.0
    ca, sa = math.cos(ang), math.sin(ang)
    p_root = (-1.0,  ca * 14.5, THROAT_Z + sa * 13.0)
    p_mid  = (-13.5, ca * 19.6, THROAT_Z + sa * 15.0)
    p_tip  = (-30.0, ca * 20.4, THROAT_Z + sa * 15.4)
    sbone = "shell_l" if ca >= 0.0 else "shell_r"
    m.merge(rod(p_root, p_mid, r0=2.8, r1=1.9, sides=4, bone=sbone,
                part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=True, importance=1.2))
    m.merge(rod(p_mid, p_tip, r0=1.9, r1=0.22, sides=4, bone=sbone,
                part=MAT_SPIKE, flags=TRI_SHINY, smooth=True, importance=1.1))

  # 5. Clusters of bright violet-white eyes along upper left & right brows (visible from front).
  for sgn in (1.0, -1.0):
    for ex, ey, ez, sz in (
        (12.2, 10.6, THROAT_Z + 7.2, 2.2),
        ( 9.5, 12.6, THROAT_Z + 6.0, 1.8),
        ( 6.8, 13.8, THROAT_Z + 4.4, 1.5),
    ):
      m.merge(box((ex, sgn * ey, ez), (sz, sz, sz), bone="head",
                  part=MAT_EYE, flags=TRI_SHINY, smooth=True, importance=1.0))

  p_wait = {"head": (0.0, -4.0, 0.0)}
  fling_poses = [
      {"head": (0.0, 12.0, 0.0)},
      {"head": (0.0, -28.0, 0.0)},
      {"head": (0.0, -8.0, 0.0)},
  ]
  snap_poses = [
      {"body.pos": (-1.5, 0.0, 0.0), "head": (0.0, -8.0, 0.0)},
      {"body.pos": (3.2, 0.0, 0.0),  "head": (0.0, 4.0, 0.0)},
      {"body.pos": (0.5, 0.0, 0.0),  "head": (0.0, -4.0, 0.0)},
  ]
  choke_poses = [
      {"body": (10.0, -8.0, 0.0),  "head": (0.0, -14.0, 8.0)},
      {"body": (-12.0, -12.0, 0.0), "head": (0.0, -18.0, -10.0)},
      {"body": (6.0, -6.0, 0.0),   "head": (0.0, -10.0, 5.0)},
  ]
  climb_poses = [
      {"body": (4.0, -10.0, 0.0),  "head": (0.0, 6.0, 0.0)},
      {"body": (-5.0, -14.0, 0.0), "head": (0.0, 10.0, 4.0)},
      {"body": (5.0, -8.0, 0.0),   "head": (0.0, 4.0, -4.0)},
      {"body": (-3.0, -10.0, 0.0), "head": (0.0, 8.0, 0.0)},
  ]
  split_poses = [
      {"shell_l": (0.0, 0.0, 0.0),   "shell_r": (0.0, 0.0, 0.0)},
      {"shell_l": (14.0, 0.0, 6.0),  "shell_r": (-14.0, 0.0, -6.0)},
      {"shell_l": (28.0, 0.0, 12.0), "shell_r": (-28.0, 0.0, -12.0)},
      {"shell_l": (42.0, 0.0, 16.0), "shell_r": (-42.0, 0.0, -16.0)},
  ]

  anims = [
      AnimDef("wait", [p_wait], ticks=12, loop=True),
      AnimDef("fling", fling_poses, ticks=7, loop=False, events=[1]),
      AnimDef("snap", snap_poses, ticks=6, loop=False, events=[1]),
      AnimDef("choke", choke_poses, ticks=9, loop=True),
      AnimDef("climb", climb_poses, ticks=10, loop=True),
      AnimDef("split", split_poses, ticks=12, loop=False, events=[3]),
  ]

  tags = [
      TagDef("jaw_l", "head", (15.5, 6.2, THROAT_Z), (1.0, 0.0, 0.0)),
      TagDef("jaw_r", "head", (15.5, -6.2, THROAT_Z), (1.0, 0.0, 0.0)),
      TagDef("head", "head", (12.0, 0.0, THROAT_Z + 12.0), (1.0, 0.0, 0.0)),
      TagDef("back", "body", (-18.0, 0.0, THROAT_Z), (-1.0, 0.0, 0.0)),
  ]

  return Figure("mouth", m, sk, _paint_mouth, anims, tags=tags,
                skin_size=128, radius=30.0, height=30.0)


def _build_mouth_jaw(name, side_sign):
  """Build one hinged half of the Maw's black obsidian beak (`mouth_jaw_l` or `mouth_jaw_r`)."""
  sk = Skeleton()
  sk.add("jaw", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  y_mid = -side_sign * 6.2
  stations = [
      ( 0.0, 11.8, 11.6, 0.0),
      ( 5.0, 11.0, 10.4, 0.0),
      (11.8,  8.4,  7.8, 0.0),
      (17.8,  4.2,  3.8, 0.0),
      (22.5,  0.3,  0.4, 0.0),
  ]
  n_arc = 7
  rings = []
  for x, ry, rz, z0 in stations:
    pts = []
    for k in range(n_arc):
      u = k / (n_arc - 1)
      ang = (0.5 - u) * math.pi
      y = y_mid + side_sign * (ry * math.cos(ang))
      z = z0 + rz * math.sin(ang)
      pts.append((x, y, z))
    rings.append(pts)

  bm = loft(rings, closed_u=False, cap_start=False, cap_end=False,
            bone="jaw", part=MAT_JAW_SHELL, flags=TRI_SHINY | TRI_BOTH, smooth=True, importance=2.4)
  bm.ensure_outward_from((4.0, y_mid, 0.0))
  m.merge(bm)

  tooth_specs = [
      ( 5.5,  8.4, 1.05),
      (11.5,  6.2, 1.00),
      ( 5.5, -8.4, 1.05),
      (11.5, -6.2, 1.00),
  ]
  for tx, tz, r0 in tooth_specs:
    p0 = (tx, y_mid + side_sign * 1.4, tz)
    p1 = (tx + 1.2, y_mid - side_sign * 1.6, tz * 0.72)
    m.merge(rod(p0, p1, r0=r0, r1=0.12, sides=3, bone="jaw",
                part=MAT_TOOTH, flags=TRI_SHINY, smooth=True, importance=0.8))

  snap_poses = [
      {"jaw": (0.0, 0.0, side_sign * 48.0)},
      {"jaw": (0.0, 0.0, 0.0)},
      {"jaw": (0.0, 0.0, side_sign * 14.0)},
  ]
  anims = [
      AnimDef("stand", [{}], ticks=12, loop=True),
      AnimDef("snap", snap_poses, ticks=6, loop=False, events=[1]),
  ]
  tags = [
      TagDef("hinge", "jaw", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("tip", "jaw", (22.5, y_mid, 0.0), (1.0, 0.0, 0.0)),
  ]
  return Figure(name, m, sk, _paint_mouth, anims, tags=tags,
                skin_size=64, radius=25.0, height=24.0)


def build_mouth_jaw_l():
  """Build `mouth_jaw_l`: left black obsidian half-beak mandible (hinge at origin)."""
  return _build_mouth_jaw("mouth_jaw_l", 1.0)


def build_mouth_jaw_r():
  """Build `mouth_jaw_r`: right black obsidian half-beak mandible (hinge at origin)."""
  return _build_mouth_jaw("mouth_jaw_r", -1.0)


def _build_moth_wing(m, bone_in, bone_out, side_sign, is_fore):
  """Sculpt one broad black-and-violet glassy moth wing with dark veins and leading spar."""
  if is_fore:
    ys = [side_sign * r for r in (2.4, 15.0, 29.0, 40.0, 45.0)]
    x_les = [10.0, 14.5, 16.5, 13.5,  8.0]
    x_tes = [-4.0, -9.5, -10.0, -5.5,  1.5]
    zs = [1.4, 2.2, 3.0, 3.4, 3.2]
  else:
    ys = [side_sign * r for r in (2.2, 12.0, 22.0, 29.0, 32.0)]
    x_les = [-1.5, -2.5, -5.0, -9.0, -14.0]
    x_tes = [-16.0, -24.5, -26.0, -21.0, -17.5]
    zs = [0.6, 1.0, 1.3, 1.4, 1.2]

  bones = [bone_in, bone_in, [(bone_in, 0.45), (bone_out, 0.55)], bone_out, bone_out]

  wm = Mesh()
  grid = []
  for r, frac in enumerate((0.0, 0.48, 1.0)):
    row = []
    for c in range(len(ys)):
      x = x_les[c] * (1.0 - frac) + x_tes[c] * frac
      camber = 0.85 if r == 1 else 0.0
      row.append(wm.add_vert((x, ys[c], zs[c] + camber), bone=bones[c]))
    grid.append(row)
  for r in range(2):
    for c in range(len(ys) - 1):
      wm.add_quad(grid[r][c], grid[r][c + 1], grid[r + 1][c + 1], grid[r + 1][c],
                  part=MAT_MOTH_GLASS, flags=TRI_GLASS | TRI_BOTH, importance=2.4)
  wm.ensure_outward_from((0.0, side_sign * 20.0, -40.0))
  m.merge(wm)

  for c in range(len(ys) - 1):
    b = bone_in if c < 2 else bone_out
    m.merge(rod((x_les[c], ys[c], zs[c]), (x_les[c + 1], ys[c + 1], zs[c + 1]),
                r0=0.56 - c * 0.09, r1=0.45 - c * 0.08, sides=3,
                cap_start=False, cap_end=False, bone=b, part=MAT_MOTH_VEIN, smooth=True))
    xm0 = 0.5 * (x_les[c] + x_tes[c])
    xm1 = 0.5 * (x_les[c + 1] + x_tes[c + 1])
    m.merge(rod((xm0, ys[c], zs[c] + 0.8), (xm1, ys[c + 1], zs[c + 1] + 0.8),
                r0=0.34 - c * 0.05, r1=0.26 - c * 0.04, sides=3,
                cap_start=False, cap_end=False, bone=b, part=MAT_MOTH_VEIN, smooth=True))


def build_mouth_winged():
  """Build `mouth_winged`: 90 m wingspan black-and-violet alien moth with glassy wings."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("abdomen", "body", (-6.0, 0.0, -0.2))
  sk.add("wfl_in", "body", (7.5, 2.4, 1.4))
  sk.add("wfl_out", "wfl_in", (10.0, 24.0, 2.6))
  sk.add("wfr_in", "body", (7.5, -2.4, 1.4))
  sk.add("wfr_out", "wfr_in", (10.0, -24.0, 2.6))

  sk.add("whl_in", "body", (-2.0, 2.2, 0.6))
  sk.add("whl_out", "whl_in", (-8.0, 18.0, 1.2))
  sk.add("whr_in", "body", (-2.0, -2.2, 0.6))
  sk.add("whr_out", "whr_in", (-8.0, -18.0, 1.2))

  m = Mesh()

  body_path = [
      (-28.0, 0.0, -1.2),
      (-20.0, 0.0, -0.8),
      (-12.0, 0.0, -0.3),
      (-4.0,  0.0,  0.4),
      ( 4.0,  0.0,  1.2),
      (11.5,  0.0,  1.4),
      (16.5,  0.0,  1.0),
      (20.0,  0.0,  0.6),
  ]
  body_profs = [
      (0.55, 0.55, 6), (1.85, 1.75, 6), (2.75, 2.45, 6), (3.10, 2.80, 6),
      (3.60, 3.30, 6), (3.40, 3.10, 6), (2.30, 2.10, 6), (0.85, 0.85, 6),
  ]
  body_bones = ["abdomen", "abdomen", "abdomen", "body", "body", "body", "body", "body"]
  m.merge(loft_path(body_path, body_profs, ring_bones=body_bones,
                    part=MAT_MOTH_BODY, flags=TRI_SHINY, smooth=True, importance=1.8))

  for sgn in (1.0, -1.0):
    m.merge(box((18.0, sgn * 1.9, 1.1), (2.2, 1.8, 2.0), bone="body",
                part=MAT_EYE, flags=TRI_SHINY, smooth=True, importance=0.9))
    m.merge(quad_strip(
        [(18.5, sgn * 1.2, 1.6), (23.0, sgn * 5.2, 4.0), (26.5, sgn * 8.4, 5.4)],
        [(17.8, sgn * 0.8, 1.4), (21.5, sgn * 6.8, 3.4), (25.2, sgn * 9.2, 4.8)],
        bone="body", part=MAT_MOTH_VEIN, flags=TRI_BOTH, importance=0.8,
    ))

  _build_moth_wing(m, "wfl_in", "wfl_out",  1.0, is_fore=True)
  _build_moth_wing(m, "wfr_in", "wfr_out", -1.0, is_fore=True)
  _build_moth_wing(m, "whl_in", "whl_out",  1.0, is_fore=False)
  _build_moth_wing(m, "whr_in", "whr_out", -1.0, is_fore=False)

  fly_poses = []
  for k in range(6):
    ph_f = 2.0 * math.pi * k / 6.0
    ph_h = ph_f - 0.65
    flap_f = 30.0 * math.sin(ph_f) + 5.0
    flex_f = -15.0 * math.cos(ph_f)
    flap_h = 26.0 * math.sin(ph_h) + 3.0
    flex_h = -12.0 * math.cos(ph_h)
    bob = -1.8 * math.sin(ph_f)
    fly_poses.append({
        "body.pos": (0.0, 0.0, bob),
        "body": (0.0, -4.0 * math.cos(ph_f), 0.0),
        "abdomen": (0.0, 7.0 * math.sin(ph_f), 0.0),
        "wfl_in": (flap_f, 0.0, 0.0),
        "wfl_out": (flex_f, 0.0, 0.0),
        "wfr_in": (-flap_f, 0.0, 0.0),
        "wfr_out": (-flex_f, 0.0, 0.0),
        "whl_in": (flap_h, 0.0, 0.0),
        "whl_out": (flex_h, 0.0, 0.0),
        "whr_in": (-flap_h, 0.0, 0.0),
        "whr_out": (-flex_h, 0.0, 0.0),
    })

  p_glide = {
      "wfl_in": (10.0, 0.0, 0.0), "wfr_in": (-10.0, 0.0, 0.0),
      "whl_in": (6.0, 0.0, 0.0), "whr_in": (-6.0, 0.0, 0.0),
  }

  anims = [
      AnimDef("fly", fly_poses, ticks=5, loop=True),
      AnimDef("glide", [p_glide], ticks=12, loop=True),
  ]
  tags = [
      TagDef("head", "body", (20.0, 0.0, 0.6), (1.0, 0.0, 0.0)),
      TagDef("tail", "abdomen", (-28.0, 0.0, -1.2), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "wfl_out", (8.0, 45.0, 3.2), (0.0, 1.0, 0.0)),
      TagDef("tip_r", "wfr_out", (8.0, -45.0, 3.2), (0.0, -1.0, 0.0)),
  ]
  return Figure("mouth_winged", m, sk, _paint_mouth, anims, tags=tags,
                skin_size=128, radius=45.0, height=18.0)
