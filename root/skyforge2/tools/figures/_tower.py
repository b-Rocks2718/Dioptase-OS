"""Sculpt and animate the Strider Thorn fortress-walker and all its jointed obsidian parts.

Figures, joints, and exact measures (all tower.c joints, tags, lamps, and poses preserved):
  tower           Tilted 110 m x 70 m faceted black obsidian Thorn fortress leaning 26 deg
                  back from its dark mouth at (0, 0, 8). Built with sharp faceted armour
                  flanks, narrow glowing violet window slits, two twin flank shield-emitter
                  pylons, perimeter spires with 5 violet beacon lamps, plasma banners, and
                  an upper emitter spire. Tag `front` at (8.0, 0.0, 14.0).
  tower_front     Armoured glossy-black alien carrier front (38 m wide) with glowing violet
                  sensor eyes and swept feeler blades. Joint tags: `claw_r/l`, `leg_l1..3`,
                  `leg_r1..3`.
  tower_claw_r    Colossal 60 m right obsidian siege claw with bright violet joint emitter.
  tower_claw_r_lo 30 m lower movable obsidian blade of the right claw.
  tower_claw_l    28 m left obsidian pincer claw.
  tower_leg_a     55 m angular crawler-style obsidian upper blade-leg (`hip` 0 -> `knee` 55)
                  with bright violet shield-joint emitter at the knee.
  tower_leg_b     60 m pointed crawler-style obsidian lower blade-leg (`knee` 0 -> `foot` 60).
  tower_soft      Exposed Strider without its fortress: glossy black front joined to a deep-
                  violet veined bioluminescent core tail with white-hot central spine.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_CABIN,
    loft, loft_path, rod, box, wedge, quad_strip,
    rot_y, fbm3, smoothstep,
)

MAT_OBSIDIAN_SHELL = 1
MAT_MOUTH_DARK = 2
MAT_FIN_DARK = 3
MAT_SPIRE_SHELL = 4
MAT_EMITTER_CORE = 5
MAT_BANNER_A = 6
MAT_BANNER_B = 7
MAT_BANNER_C = 8
MAT_LAMP = 9
MAT_CARRIER_BLK = 10
MAT_CARRIER_VEIN = 11
MAT_EYE_GLOW = 12
MAT_CLAW_TIP = 13
MAT_SOFT_CORE = 14


def _add_lamp_box(m, pos, bone="root", lamp="lamp_1", size=1.8):
  """Add a luminous violet alien beacon crystal bound to `lamp`."""
  m.merge(box(pos, (size, size, size), bone=bone, part=MAT_LAMP, smooth=True,
              importance=0.7, lamp=lamp))


def _paint_tower(P, N, part, hidden):
  """3D shader for faceted obsidian fortress armour, narrow violet window slits, and crawler legs."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.045, octaves=3, seed=59)
  fine = fbm3(P, scale=0.18, octaves=2, seed=83)
  rim = smoothstep(0.48, 0.92, np.abs(N[:, 0]) * 0.45 + np.abs(N[:, 1]) * 0.55)

  # Faceted glossy near-black obsidian fortress hull with sharp narrow glowing violet window slits
  # and subtle deep-violet armour panel seams (no blown-out magenta flanks!).
  m_sh = part == MAT_OBSIDIAN_SHELL
  if np.any(m_sh):
    pm = P[m_sh]
    nm = N[m_sh]
    base = np.array([0.04, 0.04, 0.07])[None, :] * (0.84 + 0.28 * g[m_sh, None])
    edge = np.array([0.24, 0.22, 0.36])[None, :] * (rim[m_sh, None] * 0.56)
    side = 1.0 - smoothstep(0.55, 0.85, np.abs(nm[:, 2]))
    # Crisp horizontal rows of narrow vertical fortress window slits along z=30, 56, 82 m!
    row_z = np.maximum.reduce([
        1.0 - smoothstep(1.2, 2.8, np.abs(pm[:, 2] - 32.0)),
        1.0 - smoothstep(1.2, 2.8, np.abs(pm[:, 2] - 58.0)),
        1.0 - smoothstep(1.2, 2.8, np.abs(pm[:, 2] - 84.0)),
    ])
    ang = np.arctan2(pm[:, 1], pm[:, 0])
    slit_col = smoothstep(0.82, 0.95, np.cos(ang * 12.0))
    slit = row_z * slit_col * side
    # Subtle deep-violet structural seam between rib tiers.
    seam = np.maximum(
        1.0 - smoothstep(0.6, 1.8, np.abs(pm[:, 2] - 44.0)),
        1.0 - smoothstep(0.6, 1.8, np.abs(pm[:, 2] - 72.0)),
    ) * side
    col = base + edge
    col = col * (1.0 - seam[:, None] * 0.65) + np.array([0.46, 0.08, 0.56])[None, :] * (seam[:, None] * 0.65)
    col = col * (1.0 - slit[:, None] * 0.92) + np.array([0.94, 0.56, 1.00])[None, :] * (slit[:, None] * 0.92)
    rgb[m_sh] = col * (1.0 - hidden[m_sh, None] * 0.28)
    shine[m_sh] = np.where(slit > 0.35, 30, np.where(seam > 0.45, 14, 0)).astype(np.uint8)

  m_md = part == MAT_MOUTH_DARK
  if np.any(m_md):
    rgb[m_md] = np.array([0.04, 0.02, 0.06])[None, :] * (0.85 + 0.25 * g[m_md, None])

  m_fn = part == MAT_FIN_DARK
  if np.any(m_fn):
    rgb[m_fn] = np.array([0.08, 0.07, 0.13])[None, :] * (0.85 + 0.26 * fine[m_fn, None]) + np.array([0.22, 0.20, 0.34])[None, :] * (rim[m_fn, None] * 0.45)

  m_sp = part == MAT_SPIRE_SHELL
  if np.any(m_sp):
    rgb[m_sp] = np.array([0.06, 0.06, 0.11])[None, :] * (0.85 + 0.24 * g[m_sp, None]) + np.array([0.24, 0.22, 0.38])[None, :] * (rim[m_sp, None] * 0.50)

  # Pure bright violet-white shield emitter cores & shootable joint emitters.
  m_ec = part == MAT_EMITTER_CORE
  if np.any(m_ec):
    c0 = np.array([0.62, 0.18, 0.88])
    c1 = np.array([0.98, 0.84, 1.00])
    k = np.clip(0.35 + 0.45 * fine[m_ec] + 0.20 * rim[m_ec], 0.0, 1.0)
    rgb[m_ec] = c0[None, :] * (1.0 - k[:, None]) + c1[None, :] * k[:, None]
    shine[m_ec] = 30

  for mat_f, fcol in ((MAT_BANNER_A, [0.56, 0.12, 0.72]),
                      (MAT_BANNER_B, [0.46, 0.16, 0.76]),
                      (MAT_BANNER_C, [0.68, 0.16, 0.64])):
    mf = part == mat_f
    if np.any(mf):
      rgb[mf] = np.array(fcol)[None, :] * (0.88 + 0.16 * fine[mf, None])
      shine[mf] = 18

  m_lp = part == MAT_LAMP
  if np.any(m_lp):
    rgb[m_lp] = np.array([0.98, 0.76, 1.00])
    shine[m_lp] = 31

  # Crawler-style glossy jet-black obsidian carapace & blade-legs with sharp silver-slate edges.
  m_cb = part == MAT_CARRIER_BLK
  if np.any(m_cb):
    up = smoothstep(-0.40, 0.40, N[m_cb, 2])
    base = np.array([0.04, 0.04, 0.08])[None, :] * (0.84 + 0.28 * g[m_cb, None])
    edge = np.array([0.26, 0.24, 0.42])[None, :] * (rim[m_cb, None] * 0.58)
    under = np.array([0.28, 0.06, 0.38])[None, :]
    col = under * (1.0 - up[:, None] * 0.86) + (base + edge) * (up[:, None] * 0.86)
    rgb[m_cb] = col * (1.0 - hidden[m_cb, None] * 0.26)
    shine[m_cb] = np.where(up < 0.10, 14, 0).astype(np.uint8)

  # Deep-violet energy vein trim along crawler legs & brow apron (0x8_1_9 family).
  m_cv = part == MAT_CARRIER_VEIN
  if np.any(m_cv):
    c0 = np.array([0.28, 0.06, 0.38])
    c1 = np.array([0.62, 0.16, 0.78])
    k = np.clip(0.35 + 0.45 * g[m_cv] + 0.20 * rim[m_cv], 0.0, 1.0)
    rgb[m_cv] = (c0[None, :] * (1.0 - k[:, None]) + c1[None, :] * k[:, None]) * (1.0 - hidden[m_cv, None] * 0.24)
    shine[m_cv] = 18

  m_ey = part == MAT_EYE_GLOW
  if np.any(m_ey):
    rgb[m_ey] = np.array([0.98, 0.80, 1.00])
    shine[m_ey] = 31

  # Dark obsidian razor claw & leg points with faint violet rim sheen.
  m_ct = part == MAT_CLAW_TIP
  if np.any(m_ct):
    rgb[m_ct] = np.array([0.14, 0.07, 0.22])[None, :] * (0.84 + 0.28 * fine[m_ct, None]) + np.array([0.28, 0.22, 0.42])[None, :] * (rim[m_ct, None] * 0.50)

  # Vulnerable exposed Strider core: deep violet (0x8_1_9) veined flesh + white-hot center spine!
  m_sc2 = part == MAT_SOFT_CORE
  if np.any(m_sc2):
    ps = P[m_sc2]
    vein = smoothstep(0.72, 0.94, np.abs(np.sin(ps[:, 0] * 0.36 + ps[:, 1] * 0.24)))
    spine = smoothstep(0.65, 0.94, N[m_sc2, 2]) * (1.0 - smoothstep(2.0, 6.0, np.abs(ps[:, 1] + 8.0)))
    c_deep = np.array([0.38, 0.06, 0.48])
    c_vein = np.array([0.78, 0.26, 0.94])
    c_hot = np.array([0.98, 0.86, 1.00])
    col = c_deep[None, :] * (1.0 - vein[:, None] * 0.72) + c_vein[None, :] * (vein[:, None] * 0.72)
    col = col * (1.0 - spine[:, None] * 0.85) + c_hot[None, :] * (spine[:, None] * 0.85)
    rgb[m_sc2] = col * (1.0 - hidden[m_sc2, None] * 0.20)
    shine[m_sc2] = np.where(spine > 0.35, 31, np.where(vein > 0.45, 22, 14)).astype(np.uint8)

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build_tower():
  """Build `tower`: 110 m x 70 m faceted black obsidian Thorn fortress with twin shield emitters."""
  sk = Skeleton()
  sk.add("flags", "root", (-30.0, 0.0, 96.0))
  m = Mesh()

  R_tilt = rot_y(-26.0)
  axis_origin = np.array([0.0, 0.0, 8.0], dtype=np.float64)

  def cyl_pt(h_along, ang_rad, rad):
    local = np.array([rad * math.cos(ang_rad), rad * math.sin(ang_rad), h_along], dtype=np.float64)
    return axis_origin + R_tilt @ local

  # Sharp 8-sided faceted obsidian fortress monolith (NO round barrel!), with angled bevel ribs.
  h_specs = [
      (0.0,   35.8),
      (4.0,   33.8),
      (22.0,  37.6),  # lower faceted armour bastion tier
      (28.0,  33.6),
      (52.0,  38.2),  # mid fortress ring
      (58.0,  33.6),
      (84.0,  36.8),  # upper citadel ring
      (90.0,  32.8),
      (108.0, 34.4),
      (112.0, 26.0),  # faceted crown bevel
  ]
  nsides = 8
  rings = []
  for h, r_base in h_specs:
    ring = []
    for k in range(nsides):
      ang = 2.0 * math.pi * k / nsides + math.pi / 8.0
      ring.append(cyl_pt(h, ang, r_base))
    rings.append(ring)

  m.merge(loft(rings, cap_start=False, cap_end=True, part=MAT_OBSIDIAN_SHELL,
               flags=TRI_SHINY, smooth=False, importance=2.4))

  inner_r0 = [cyl_pt(1.0, 2.0 * math.pi * k / nsides + math.pi / 8.0, 32.5) for k in range(nsides)]
  inner_r1 = [cyl_pt(16.0, 2.0 * math.pi * k / nsides + math.pi / 8.0, 29.5) for k in range(nsides)]
  m.merge(loft([inner_r0, inner_r1], cap_start=False, cap_end=True,
               part=MAT_MOUTH_DARK, flags=TRI_BOTH, smooth=False, importance=0.6))

  # Twin prominent sculpted shield-emitter pylons mounted symmetrically on the left & right
  # forward flanks (unmistakable glowing violet shield emitters!).
  for sgn in (1.0, -1.0):
    em_base = cyl_pt(52.0, sgn * 1.18, 35.5)
    em_out = cyl_pt(56.0, sgn * 1.18, 46.5)
    m.merge(rod(em_base, em_out, r0=4.2, r1=2.4, sides=5, part=MAT_FIN_DARK, flags=TRI_SHINY, smooth=False))
    m.merge(wedge(em_out, (9.0, 9.0, 14.0), top_scale=(0.35, 0.35),
                  part=MAT_EMITTER_CORE, flags=TRI_SHINY, smooth=False, importance=1.4))
    # Two curved obsidian claw-fins cradling each shield emitter core.
    for dz in (-7.5, 7.5):
      m.merge(rod(em_base + np.array([0, 0, dz * 0.6]), em_out + np.array([3.5, sgn * 2.5, dz]),
                  r0=1.6, r1=0.4, sides=4, part=MAT_SPIRE_SHELL, flags=TRI_SHINY, smooth=False))

  # Angular floating obsidian rib buttresses climbing the fortress shell.
  for i in range(6):
    t0 = i / 6.0
    t1 = (i + 1) / 6.0
    h0, h1 = 22.0 + t0 * 74.0, 22.0 + t1 * 74.0
    a0, a1 = -0.6 + t0 * 4.4, -0.6 + t1 * 4.4
    p_in0, p_out0 = cyl_pt(h0, a0, 34.5), cyl_pt(h0, a0, 41.5)
    p_in1, p_out1 = cyl_pt(h1, a1, 34.5), cyl_pt(h1, a1, 41.5)
    m.merge(quad_strip([p_in0, p_in1], [p_out0, p_out1], part=MAT_FIN_DARK, flags=TRI_SHINY | TRI_BOTH, importance=0.8))

  # Four obsidian citadel watch-spires with bright violet beacon crystals (lamps 1..4).
  spire_specs = [
      (34.0,  0.55, 11.5, 9.0, 11.5, "lamp_1"),
      (56.0,  1.85, 12.5, 9.5, 12.0, "lamp_2"),
      (78.0,  3.15, 11.0, 8.8, 11.5, "lamp_3"),
      (108.0, 0.20, 14.0, 11.0, 14.0, "lamp_4"),
  ]
  lamp_tags = []
  for h_a, ang, sx, sy, sz, lname in spire_specs:
    r_mount = 36.5 if h_a < 100.0 else 12.0
    base_p = cyl_pt(h_a, ang, r_mount)
    m.merge(wedge(base_p + np.array([0, 0, sz * 0.5]), (sx, sy, sz),
                  top_scale=(0.55, 0.55), part=MAT_SPIRE_SHELL, flags=TRI_SHINY, smooth=False, importance=1.2))
    m.merge(wedge(base_p + np.array([0, 0, sz + 3.4]), (sx * 0.65, sy * 0.65, 6.8),
                  top_scale=(0.10, 0.10), part=MAT_FIN_DARK, flags=TRI_SHINY, smooth=False, importance=1.0))
    lp = base_p + np.array([sx * 0.45, 0.0, sz * 0.60])
    _add_lamp_box(m, lp, lamp=lname, size=2.2)
    lamp_tags.append((lname, lp))

  # Summit obsidian energy-horn emitter (preserves `crane` & `lamp_5`).
  crane_base = cyl_pt(108.0, 1.45, 25.0)
  crane_tip = crane_base + np.array([18.0, 14.0, 18.0])
  m.merge(rod(crane_base, crane_base + np.array([0, 0, 14.0]), r0=1.6, r1=0.9, sides=4,
              part=MAT_FIN_DARK, flags=TRI_SHINY, smooth=False))
  m.merge(rod(crane_base + np.array([-4.0, -3.0, 8.0]), crane_tip, r0=1.2, r1=0.55, sides=4,
              part=MAT_SPIRE_SHELL, flags=TRI_SHINY, smooth=False))
  lamp5_pos = crane_tip + np.array([0, 0, 1.6])
  _add_lamp_box(m, lamp5_pos, lamp="lamp_5", size=2.4)
  lamp_tags.append(("lamp_5", lamp5_pos))

  # Three dark-violet alien pennants atop obsidian summit spikes.
  flag_specs = [
      (cyl_pt(109.0, -0.9, 23.0), MAT_BANNER_A),
      (cyl_pt(109.0,  2.6, 24.0), MAT_BANNER_B),
      (cyl_pt(64.0,  -0.4, 38.0), MAT_BANNER_C),
  ]
  for fp, fmat in flag_specs:
    m.merge(rod(fp, fp + np.array([0, 0, 14.0]), r0=0.45, r1=0.25, sides=3,
                part=MAT_FIN_DARK, smooth=True))
    fm = Mesh()
    v0 = fm.add_vert(fp + np.array([0.0, 0.0, 13.8]), bone="flags")
    v1 = fm.add_vert(fp + np.array([0.0, 0.0, 8.2]), bone="flags")
    v2 = fm.add_vert(fp + np.array([-11.5, 1.2, 10.6]), bone="flags")
    fm.add_tri(v0, v1, v2, part=fmat, flags=TRI_BOTH, importance=0.9)
    m.merge(fm)

  stand_poses = [
      {"flags": (0.0, 0.0, -6.0)},
      {"flags": (0.0, 0.0, 6.0)},
  ]
  tags = [TagDef(ln, "root", lp, (1.0, 0.0, 0.0)) for (ln, lp) in lamp_tags]
  lamps = [LampDef(ln, (0.86, 0.34, 1.00), size_m=5.8, kind=LAMP_CABIN, mirrors=True) for (ln, _) in lamp_tags]
  tags.extend([
      TagDef("front", "root", (8.0, 0.0, 14.0), (1.0, 0.0, 0.0)),
      TagDef("top", "root", cyl_pt(112.0, 0.0, 0.0), (-0.44, 0.0, 0.90)),
      TagDef("crane", "root", crane_tip, (0.0, 0.0, -1.0)),
  ])
  return Figure("tower", m, sk, _paint_tower, [AnimDef("stand", stand_poses, ticks=14, loop=True)],
                tags=tags, lamps=lamps, skin_size=128, radius=58.0, height=118.0)


def _add_carrier_front_geometry(m, body_bone="body", eye_l="eye_l", eye_r="eye_r",
                                feel_l="feel_l", feel_r="feel_r"):
  """Shared geometry for the glossy-black obsidian alien carrier front, sensor stalks, and whips."""
  m.merge(wedge((0.0, 0.0, 9.5), (26.0, 36.0, 18.0), top_scale=(0.76, 0.78),
                bone=body_bone, part=MAT_CARRIER_BLK, flags=TRI_SHINY, smooth=False, importance=2.0))
  m.merge(wedge((11.5, 0.0, 7.5), (9.5, 29.0, 14.0), top_scale=(0.72, 0.84),
                bone=body_bone, part=MAT_CARRIER_VEIN, flags=TRI_SHINY, smooth=False, importance=1.6))
  m.merge(wedge((10.0, 0.0, 17.5), (12.0, 26.0, 4.2), top_scale=(0.78, 0.72),
                bone=body_bone, part=MAT_CARRIER_BLK, flags=TRI_SHINY, smooth=False, importance=1.4))

  for sgn, ebone in ((1.0, eye_l), (-1.0, eye_r)):
    base = (12.5, sgn * 6.5, 16.0)
    top = (15.5, sgn * 8.2, 24.5)
    m.merge(rod(base, top, r0=1.7, r1=1.35, sides=5, bone=ebone,
                part=MAT_CARRIER_BLK, flags=TRI_SHINY, smooth=True, importance=0.9))
    m.merge(box(top, (3.8, 3.8, 3.8), bone=ebone, part=MAT_EYE_GLOW, flags=TRI_SHINY,
                smooth=True, importance=1.2))

  for sgn, fbone in ((1.0, feel_l), (-1.0, feel_r)):
    p0 = (14.5, sgn * 7.0, 12.0)
    p1 = (26.0, sgn * 16.5, 15.5)
    p2 = (38.0, sgn * 25.0, 11.5)
    m.merge(rod(p0, p1, r0=0.95, r1=0.55, sides=4, bone=fbone, part=MAT_CARRIER_BLK, flags=TRI_SHINY, smooth=True))
    m.merge(rod(p1, p2, r0=0.55, r1=0.18, sides=3, bone=fbone, part=MAT_CARRIER_VEIN, smooth=True))
    q0 = (15.0, sgn * 3.2, 10.5)
    q1 = (24.5, sgn * 5.8, 12.8)
    m.merge(rod(q0, q1, r0=0.65, r1=0.22, sides=3, bone=fbone, part=MAT_CARRIER_VEIN, smooth=True))


def _carrier_joint_tags(body_bone="body"):
  """Return standard attachment tags for claws and six walking legs on front / soft carrier."""
  return [
      TagDef("claw_r", body_bone, (12.0, -15.5, 4.5), (1.0, -0.2, 0.0)),
      TagDef("claw_l", body_bone, (12.0,  15.5, 4.5), (1.0,  0.2, 0.0)),
      TagDef("leg_l1", body_bone, ( 5.5,  17.5, 3.5), (0.3,  0.95, 0.0)),
      TagDef("leg_l2", body_bone, (-2.5,  18.0, 3.0), (0.0,  1.0,  0.0)),
      TagDef("leg_l3", body_bone, (-10.5, 16.5, 3.0), (-0.3, 0.95, 0.0)),
      TagDef("leg_r1", body_bone, ( 5.5, -17.5, 3.5), (0.3, -0.95, 0.0)),
      TagDef("leg_r2", body_bone, (-2.5, -18.0, 3.0), (0.0, -1.0,  0.0)),
      TagDef("leg_r3", body_bone, (-10.5,-16.5, 3.0), (-0.3,-0.95, 0.0)),
  ]


def build_tower_front():
  """Build `tower_front`: obsidian carrier front with glowing violet sensor stalks and sockets."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("eye_l", "body", (12.5, 6.5, 16.0))
  sk.add("eye_r", "body", (12.5, -6.5, 16.0))
  sk.add("feel_l", "body", (14.5, 7.0, 12.0))
  sk.add("feel_r", "body", (14.5, -7.0, 12.0))

  m = Mesh()
  _add_carrier_front_geometry(m)

  out_poses = [
      {"feel_l": (0.0, -4.0, 6.0), "feel_r": (0.0, 4.0, -6.0), "eye_l": (0.0, -3.0, 0.0), "eye_r": (0.0, 3.0, 0.0)},
      {"feel_l": (0.0, 5.0, -5.0), "feel_r": (0.0, -5.0, 5.0), "eye_l": (0.0, 3.0, 0.0), "eye_r": (0.0, -3.0, 0.0)},
  ]
  p_retract = {
      "body.pos": (-10.0, 0.0, 1.5),
      "body": (0.0, -14.0, 0.0),
      "eye_l": (0.0, 72.0, 0.0),
      "eye_r": (0.0, 72.0, 0.0),
      "feel_l": (0.0, 35.0, -58.0),
      "feel_r": (0.0, 35.0, 58.0),
  }
  p_threat = {
      "body.pos": (4.0, 0.0, 3.5),
      "body": (0.0, -18.0, 0.0),
      "eye_l": (0.0, -14.0, 0.0),
      "eye_r": (0.0, -14.0, 0.0),
      "feel_l": (0.0, -24.0, 18.0),
      "feel_r": (0.0, -24.0, -18.0),
  }

  anims = [
      AnimDef("out", out_poses, ticks=14, loop=True),
      AnimDef("retract", [p_retract], ticks=12, loop=False),
      AnimDef("threat", [p_threat], ticks=12, loop=False),
  ]
  return Figure("tower_front", m, sk, _paint_tower, anims, tags=_carrier_joint_tags("body"),
                skin_size=128, radius=36.0, height=28.0)


def build_tower_claw_r():
  """Build `tower_claw_r`: colossal 60 m obsidian right siege claw with glowing jaw emitter."""
  sk = Skeleton()
  sk.add("arm", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  path = [
      (0.0,   0.0,  0.0),
      (12.0, -5.0,  1.5),
      (24.0, -5.5,  2.5),
      (36.0, -1.5,  3.5),
      (48.0,  4.5,  2.8),
      (56.5,  8.5,  1.8),
      (60.0, 10.0,  1.0),
  ]
  profiles = [(6.5, 5.5, 6), (9.5, 8.5, 6), (13.5, 13.0, 6), (12.5, 11.5, 6), (7.2, 5.8, 6), (3.2, 2.8, 6), (0.4, 0.4, 6)]
  cm = loft_path(path, profiles, bone="arm", part=MAT_CARRIER_BLK, flags=TRI_SHINY,
                 smooth=False, importance=2.2)
  for ti, (a, b, c) in enumerate(cm.tris):
    mid = (cm.verts[a] + cm.verts[b] + cm.verts[c]) / 3.0
    if mid[0] > 50.0:
      cm.parts[ti] = MAT_CLAW_TIP
    elif mid[2] < -4.5 and 18.0 < mid[0] < 44.0:
      cm.parts[ti] = MAT_CARRIER_VEIN
  m.merge(cm)

  # Glowing violet weak-point emitter crystal right at the claw jaw joint (Stage 1 target!).
  m.merge(box((31.5, 3.8, -4.2), (6.5, 6.5, 6.5), bone="arm", part=MAT_EMITTER_CORE,
              flags=TRI_SHINY, smooth=False, importance=1.3))
  for bx, by, bz in ((39.0, 1.5, -3.5), (45.0, 4.4, -2.3), (50.8, 7.0, -1.0)):
    m.merge(box((bx, by, bz), (3.2, 2.6, 3.0), bone="arm", part=MAT_CARRIER_VEIN, smooth=True))

  anims = [
      AnimDef("open", [{}], ticks=12, loop=True),
      AnimDef("door", [{"arm": (18.0, -12.0, 56.0)}], ticks=12, loop=False),
      AnimDef("smash", [{"arm": (0.0, -32.0, 0.0)}, {"arm": (0.0, 26.0, 0.0)}], ticks=8, loop=False, events=[1]),
  ]
  tags = [
      TagDef("joint", "arm", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("jaw", "arm", (32.0, 4.0, -4.5), (1.0, 0.2, 0.0)),
      TagDef("tip", "arm", (60.0, 10.0, 1.0), (0.9, 0.4, 0.0)),
  ]
  return Figure("tower_claw_r", m, sk, _paint_tower, anims, tags=tags,
                skin_size=128, radius=60.0, height=28.0)


def build_tower_claw_r_lo():
  """Build `tower_claw_r_lo`: 30 m lower movable obsidian blade of the right claw."""
  sk = Skeleton()
  sk.add("jaw", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  path = [(0.0, 0.0, 0.0), (8.0, 1.2, -2.0), (17.5, 3.2, -1.2), (25.0, 4.8, 1.2), (29.5, 5.5, 3.5)]
  profiles = [(5.2, 4.6, 5), (4.8, 4.0, 5), (3.8, 3.2, 5), (2.1, 1.8, 5), (0.35, 0.35, 5)]
  jm = loft_path(path, profiles, bone="jaw", part=MAT_CARRIER_BLK, flags=TRI_SHINY,
                 smooth=False, importance=2.0)
  for ti, (a, b, c) in enumerate(jm.tris):
    mx = (jm.verts[a][0] + jm.verts[b][0] + jm.verts[c][0]) / 3.0
    if mx > 20.0:
      jm.parts[ti] = MAT_CLAW_TIP
  m.merge(jm)

  anims = [
      AnimDef("open", [{"jaw": (0.0, 26.0, 0.0)}], ticks=12, loop=True),
      AnimDef("shut", [{"jaw": (0.0, -4.0, 0.0)}], ticks=12, loop=True),
  ]
  tags = [
      TagDef("hinge", "jaw", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("tip", "jaw", (29.5, 5.5, 3.5), (0.9, 0.2, 0.3)),
  ]
  return Figure("tower_claw_r_lo", m, sk, _paint_tower, anims, tags=tags,
                skin_size=64, radius=30.0, height=12.0)


def build_tower_claw_l():
  """Build `tower_claw_l`: smaller 28 m left obsidian claw, joint at (0, 0, 0)."""
  sk = Skeleton()
  sk.add("arm", "root", (0.0, 0.0, 0.0))
  sk.add("thumb", "arm", (16.5, -1.5, -1.5))
  m = Mesh()

  path = [(0.0, 0.0, 0.0), (9.0, 2.8, 0.8), (18.0, 1.2, 1.2), (25.0, -2.0, 0.6), (28.0, -3.5, 0.2)]
  profiles = [(3.2, 2.8, 5), (4.2, 3.8, 5), (4.6, 4.2, 5), (2.2, 1.8, 5), (0.3, 0.3, 5)]
  cm = loft_path(path, profiles, bone="arm", part=MAT_CARRIER_BLK, flags=TRI_SHINY,
                 smooth=False, importance=1.8)
  for ti, (a, b, c) in enumerate(cm.tris):
    mx = (cm.verts[a][0] + cm.verts[b][0] + cm.verts[c][0]) / 3.0
    if mx > 22.0:
      cm.parts[ti] = MAT_CLAW_TIP
  m.merge(cm)

  m.merge(rod((16.5, -1.5, -1.5), (26.5, -3.8, -1.0), r0=2.0, r1=0.35, sides=4,
              bone="thumb", part=MAT_CARRIER_VEIN, flags=TRI_SHINY, smooth=False))

  anims = [
      AnimDef("open", [{"thumb": (0.0, 22.0, 0.0)}], ticks=12, loop=True),
      AnimDef("shut", [{"thumb": (0.0, -6.0, 0.0)}], ticks=12, loop=True),
      AnimDef("tuck", [{"arm": (-15.0, -10.0, -48.0), "thumb": (0.0, -6.0, 0.0)}], ticks=12, loop=False),
  ]
  tags = [
      TagDef("joint", "arm", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("tip", "arm", (28.0, -3.5, 0.2), (0.9, -0.3, 0.0)),
  ]
  return Figure("tower_claw_l", m, sk, _paint_tower, anims, tags=tags,
                skin_size=64, radius=28.0, height=12.0)


def build_tower_leg_a():
  """Build `tower_leg_a`: 55 m crawler-style obsidian upper blade-leg with knee shield emitter."""
  sk = Skeleton()
  m = Mesh()

  # Angular spider/crawler blade femur (4-sided diamond section + dorsal crest fin).
  path = [(0.0, 0.0, 0.0), (12.0, 0.0, 3.2), (28.0, 0.0, 4.4), (44.0, 0.0, 2.4), (55.0, 0.0, 0.0)]
  profiles = [(3.8, 4.6, 4), (4.8, 6.8, 4), (4.4, 6.2, 4), (3.8, 5.0, 4), (3.4, 4.0, 4)]
  m.merge(loft_path(path, profiles, part=MAT_CARRIER_BLK, flags=TRI_SHINY, smooth=False, importance=2.0))
  # Prominent glowing violet shield-joint emitter right at the knee (Stage 0 target spot!).
  m.merge(box((54.5, 0.0, 0.0), (6.0, 8.6, 8.8), part=MAT_EMITTER_CORE, flags=TRI_SHINY, smooth=False, importance=1.4))
  # Dorsal crawler armour fin ridge.
  m.merge(wedge((28.0, 0.0, 9.2), (22.0, 2.8, 4.6), top_scale=(0.55, 0.25),
                part=MAT_FIN_DARK, flags=TRI_SHINY, smooth=False))

  tags = [
      TagDef("hip", "root", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("knee", "root", (55.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("tower_leg_a", m, sk, _paint_tower, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=55.0, height=15.0)


def build_tower_leg_b():
  """Build `tower_leg_b`: 60 m crawler-style pointed obsidian lower blade-leg (knee 0 -> foot 60)."""
  sk = Skeleton()
  m = Mesh()

  # Sharp 4-sided scythe-like obsidian crawler tibia tapering to a needle point at (60, 0, 0).
  path = [(0.0, 0.0, 0.0), (16.0, 0.0, 2.8), (34.0, 0.0, 3.0), (49.0, 0.0, 1.5), (60.0, 0.0, 0.0)]
  profiles = [(3.4, 4.6, 4), (3.6, 5.2, 4), (2.6, 3.8, 4), (1.4, 2.1, 4), (0.20, 0.25, 4)]
  lm = loft_path(path, profiles, part=MAT_CARRIER_BLK, flags=TRI_SHINY, smooth=False, importance=2.0)
  for ti, (a, b, c) in enumerate(lm.tris):
    mx = (lm.verts[a][0] + lm.verts[b][0] + lm.verts[c][0]) / 3.0
    if mx > 44.0:
      lm.parts[ti] = MAT_CLAW_TIP
    elif mx < 10.0:
      lm.parts[ti] = MAT_CARRIER_VEIN
  m.merge(lm)

  tags = [
      TagDef("knee", "root", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("foot", "root", (60.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("tower_leg_b", m, sk, _paint_tower, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=60.0, height=12.0)


def build_tower_soft():
  """Build `tower_soft`: Strider emerged without its fortress — deep-violet veined core tail."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("eye_l", "body", (12.5, 6.5, 16.0))
  sk.add("eye_r", "body", (12.5, -6.5, 16.0))
  sk.add("feel_l", "body", (14.5, 7.0, 12.0))
  sk.add("feel_r", "body", (14.5, -7.0, 12.0))
  sk.add("tail_1", "body", (-11.0, 0.0, 9.0))
  sk.add("tail_2", "tail_1", (-32.0, -5.0, 8.5))

  m = Mesh()
  _add_carrier_front_geometry(m)

  tail_path = [
      (-10.0,  0.0,  9.5), (-20.0, -1.5, 10.5), (-31.0, -5.0,  9.2),
      (-40.0,-12.0,  7.2), (-43.0,-21.5,  5.6), (-37.0,-28.0,  4.8), (-29.0,-25.5,  4.5),
  ]
  tail_profs = [
      (12.5, 10.5, 8), (13.8, 11.8, 8), (12.5, 10.6, 8),
      (9.8,   8.4, 8), (7.2,   6.2, 8), (4.8,   4.2, 8), (2.2,   2.0, 8),
  ]
  tail_bones = ["body", "tail_1", [("tail_1", 0.5), ("tail_2", 0.5)], "tail_2", "tail_2", "tail_2", "tail_2"]
  m.merge(loft_path(tail_path, tail_profs, ring_bones=tail_bones,
                    part=MAT_SOFT_CORE, flags=TRI_SHINY, smooth=True, importance=2.4))

  crawl_poses = []
  for k in range(4):
    ph = 2.0 * math.pi * k / 4.0
    crawl_poses.append({
        "body": (4.0 * math.sin(ph), 3.0 * math.cos(ph), 0.0),
        "tail_1": (0.0, 4.0 * math.sin(ph), 6.0 * math.cos(ph)),
        "tail_2": (0.0, 6.0 * math.cos(ph), 10.0 * math.sin(ph)),
        "eye_l": (0.0, 12.0 + 4.0 * math.sin(ph), 0.0),
        "eye_r": (0.0, 12.0 - 4.0 * math.sin(ph), 0.0),
        "feel_l": (0.0, 8.0, -12.0 + 8.0 * math.sin(ph)),
        "feel_r": (0.0, 8.0, 12.0 - 8.0 * math.sin(ph)),
    })

  curl_poses = [
      {"body": (0.0, 10.0, 0.0), "tail_1": (0.0, -12.0, 22.0), "tail_2": (0.0, -16.0, 34.0),
       "eye_l": (0.0, 56.0, 0.0), "eye_r": (0.0, 56.0, 0.0), "feel_l": (0.0, 25.0, -45.0), "feel_r": (0.0, 25.0, 45.0)},
      {"body": (0.0, 12.0, 0.0), "tail_1": (0.0, -15.0, 26.0), "tail_2": (0.0, -20.0, 40.0),
       "eye_l": (0.0, 62.0, 0.0), "eye_r": (0.0, 62.0, 0.0), "feel_l": (0.0, 28.0, -48.0), "feel_r": (0.0, 28.0, 48.0)},
  ]
  recoil_poses = [
      {"body.pos": (-4.0, 0.0, 2.5), "body": (0.0, -14.0, 0.0), "tail_1": (0.0, 12.0, -10.0)},
      {"body.pos": (-2.0, 0.0, 0.5), "body": (0.0, -4.0, 0.0), "tail_1": (0.0, 4.0, -4.0)},
  ]

  anims = [
      AnimDef("crawl", crawl_poses, ticks=10, loop=True),
      AnimDef("curl", curl_poses, ticks=12, loop=True),
      AnimDef("recoil", recoil_poses, ticks=8, loop=False),
  ]
  tags = _carrier_joint_tags("body") + [
      TagDef("tail", "tail_2", (-37.0, -28.0, 4.8), (0.0, -1.0, 0.0)),
  ]
  return Figure("tower_soft", m, sk, _paint_tower, anims, tags=tags,
                skin_size=128, radius=46.0, height=28.0)
