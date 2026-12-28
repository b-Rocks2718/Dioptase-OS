"""Shared builders for SKYFORGE 2's village and harbour structures ("things of the people").

Figures built here:
  mill        stone windmill base (18 m tall); joint tag `axle` at (4.2, 0, 14.5) for mill_wheel
  mill_wheel  four-sail windmill wheel, joint at origin (0, 0, 0), rotates around +x, radius 12 m
  waterwheel  eight-paddle wooden waterwheel, joint at origin (0, 0, 0), rotates around +y, radius 8 m
  flag        32 m tall checkpoint pole + 6-pose waving cloth (paintable colour)
  gate_l      left harbour gate leaf (60 m high, 26 m wide along -y), hinge at (0, 0, 0)
  gate_r      right harbour gate leaf (60 m high, 26 m wide along +y), hinge at (0, 0, 0)
  crane       25 m wooden jib crane with rope & hook
  bell        14 m timber belfry frame with swinging cast-bronze bell
  lantern     12 m curved lamp post with swaying warm lantern
  kite        small diamond kite (6.5 m span) with long streaming tail (paintable colour)
  arch        race gate of two 44 m feathers and a sagging line of fluttering pennants
  raft        12 m lashed driftwood raft with steering oar and bow lamp
  bridge      40 m rope-and-plank suspension bridge span (x = -20 to +20 m)
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_HEAD, LAMP_CABIN,
    loft, revolve, rod, box, wedge, slab, cloth_grid, quad_strip,
    fbm3, smoothstep,
)

MAT_STONE = 1
MAT_WOOD = 2
MAT_DARK_WOOD = 3
MAT_ROPE = 4
MAT_CLOTH_PAINT = 5
MAT_CLOTH_A = 6
MAT_CLOTH_B = 7
MAT_CLOTH_C = 8
MAT_BRONZE = 9
MAT_IRON = 10
MAT_LAMP = 11
MAT_FEATHER_SHAFT = 12
MAT_FEATHER_TIP = 13


def _add_lamp_cage(m, pos, bone="root", lamp="lamp", size=0.75):
  """Add an octahedral glowing lamp housing bound to `bone` and `lamp`."""
  cx, cy, cz = pos
  lm = Mesh()
  vt = lm.add_vert((cx, cy, cz + size), bone=bone)
  vb = lm.add_vert((cx, cy, cz - size), bone=bone)
  ring = [
      lm.add_vert((cx + size * 0.78, cy, cz), bone=bone),
      lm.add_vert((cx, cy + size * 0.78, cz), bone=bone),
      lm.add_vert((cx - size * 0.78, cy, cz), bone=bone),
      lm.add_vert((cx, cy - size * 0.78, cz), bone=bone),
  ]
  for k in range(4):
    k2 = (k + 1) % 4
    lm.add_tri(ring[k], vt, ring[k2], part=MAT_LAMP, importance=1.0, lamp=lamp)
    lm.add_tri(ring[k2], vb, ring[k], part=MAT_LAMP, importance=1.0, lamp=lamp)
  m.merge(lm)


def _paint_things(P, N, part, hidden):
  """Dioptase Colony architectural shader (pearl white, stealth grey, colony orange, cyan glow)."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)
  is_paint = np.zeros(n, dtype=bool)

  g = fbm3(P, scale=0.14, octaves=3, seed=23)
  fine = fbm3(P, scale=0.65, octaves=2, seed=47)

  # Pearl-white prefabricated colony composite walls with horizontal panel seams & orange trim band.
  m_st = part == MAT_STONE
  if np.any(m_st):
    ps = P[m_st]
    seam = smoothstep(0.88, 0.98, np.abs(np.sin(ps[:, 2] * 0.9)))
    band = (1.0 - smoothstep(0.4, 1.2, np.abs(ps[:, 2] - 11.5)))
    c0 = np.array([0.82, 0.85, 0.89])
    c1 = np.array([0.93, 0.94, 0.96])
    col = c0[None, :] * (1.0 - 0.5 * g[m_st, None]) + c1[None, :] * (0.5 * g[m_st, None])
    col *= (1.0 - seam[:, None] * 0.18)
    col = col * (1.0 - band[:, None] * 0.90) + np.array([0.94, 0.42, 0.08])[None, :] * (band[:, None] * 0.90)
    rgb[m_st] = col * (1.0 - hidden[m_st, None] * 0.28)

  # Structural titanium-grey framing, struts, masts, and booms.
  m_wd = part == MAT_WOOD
  if np.any(m_wd):
    rgb[m_wd] = np.array([0.52, 0.56, 0.62])[None, :] * (0.86 + 0.22 * fine[m_wd, None]) * (1.0 - hidden[m_wd, None] * 0.28)

  # Dark graphite-steel blast gates, roofs, and armoured ribs with subtle orange warning stripe.
  m_dwd = part == MAT_DARK_WOOD
  if np.any(m_dwd):
    ps = P[m_dwd]
    rib = smoothstep(0.84, 0.96, np.abs(np.sin(ps[:, 1] * 0.65 + ps[:, 2] * 0.15)))
    c0 = np.array([0.16, 0.19, 0.24])
    c1 = np.array([0.28, 0.32, 0.38])
    col = c0[None, :] * (1.0 - rib[:, None] * 0.65) + c1[None, :] * (rib[:, None] * 0.65)
    rgb[m_dwd] = col * (1.0 - hidden[m_dwd, None] * 0.32)

  # High-tensile silver-grey steel cables.
  m_rp = part == MAT_ROPE
  if np.any(m_rp):
    rgb[m_rp] = np.array([0.66, 0.70, 0.76])[None, :] * (0.88 + 0.18 * fine[m_rp, None])

  # Paintable colony-orange banner/flag fabric (shine=0 so paint palette packs cleanly!).
  m_cp = part == MAT_CLOTH_PAINT
  if np.any(m_cp):
    rgb[m_cp] = np.array([0.94, 0.42, 0.08])[None, :] * (0.90 + 0.14 * fine[m_cp, None])
    is_paint[m_cp] = True

  # Colony white sail/turbine panels.
  m_ca = part == MAT_CLOTH_A
  if np.any(m_ca):
    rgb[m_ca] = np.array([0.92, 0.94, 0.96])[None, :] * (0.90 + 0.12 * fine[m_ca, None])

  # Colony aerospace cyan-blue pennant/accent panels.
  m_cb = part == MAT_CLOTH_B
  if np.any(m_cb):
    rgb[m_cb] = np.array([0.14, 0.56, 0.86])[None, :] * (0.90 + 0.14 * fine[m_cb, None])

  # Colony safety-orange accent panels.
  m_cc = part == MAT_CLOTH_C
  if np.any(m_cc):
    rgb[m_cc] = np.array([0.94, 0.44, 0.08])[None, :] * (0.90 + 0.14 * fine[m_cc, None])

  # Brushed alloy colony beacon/bell housing.
  m_br = part == MAT_BRONZE
  if np.any(m_br):
    c0 = np.array([0.74, 0.36, 0.10])
    c1 = np.array([0.96, 0.56, 0.18])
    k = np.clip(0.35 + 0.45 * g[m_br] + 0.20 * np.clip(N[m_br, 2], 0.0, 1.0), 0.0, 1.0)
    rgb[m_br] = (c0[None, :] * (1.0 - k[:, None]) + c1[None, :] * k[:, None]) * (1.0 - hidden[m_br, None] * 0.24)

  m_ir = part == MAT_IRON
  if np.any(m_ir):
    rgb[m_ir] = np.array([0.22, 0.26, 0.32])[None, :] * (0.88 + 0.20 * fine[m_ir, None])

  # Bright warm-cyan colony floodlight / navigation beacon.
  m_lp = part == MAT_LAMP
  if np.any(m_lp):
    rgb[m_lp] = np.array([0.82, 0.96, 1.00])
    shine[m_lp] = 30

  # Sky League race gate pylons: crisp pearl-white composite with safety-orange tip bands!
  m_fs = part == MAT_FEATHER_SHAFT
  if np.any(m_fs):
    pf = P[m_fs]
    stripe = smoothstep(0.75, 0.92, np.abs(np.sin(pf[:, 2] * 0.35)))
    c_w = np.array([0.92, 0.94, 0.96])
    c_o = np.array([0.94, 0.42, 0.08])
    rgb[m_fs] = c_w[None, :] * (1.0 - stripe[:, None] * 0.78) + c_o[None, :] * (stripe[:, None] * 0.78)

  m_ft = part == MAT_FEATHER_TIP
  if np.any(m_ft):
    rgb[m_ft] = np.array([0.16, 0.20, 0.26])[None, :] * (0.88 + 0.18 * fine[m_ft, None])

  return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint


def build_flag():
  """Build `flag`: 32 m tall checkpoint pole with paintable cloth waving in 6 poses."""
  sk = Skeleton()
  m = Mesh()

  # Tall tapered pole rising from z = 0 to 32 m with stone base plinth and bronze finial.
  m.merge(revolve([(1.6, 0.0), (1.3, 1.6), (0.6, 2.0)], sides=6, part=MAT_STONE, importance=0.8))
  m.merge(rod((0.0, 0.0, 1.4), (0.0, 0.0, 31.8), r0=0.45, r1=0.22, sides=6,
              part=MAT_WOOD, importance=0.9))
  lamp_pos = (0.0, 0.0, 32.3)
  _add_lamp_cage(m, lamp_pos, lamp="lamp", size=0.82)

  # Streaming cloth banner attached at x = 0, z = 23.0 .. 31.0, flying back along -x (14 m long).
  nrows, ncols = 4, 6
  grid = []
  for r in range(nrows):
    v = r / (nrows - 1)
    z = 30.8 - v * 7.4
    row = []
    for c in range(ncols):
      u = c / (ncols - 1)
      # Gently swallow-tailed / tapered pennant towards trailing edge.
      x = -0.35 - u * 14.0
      z_taper = z + (v - 0.5) * u * 1.6
      row.append((x, 0.0, z_taper))
    grid.append(row)
  v_start = len(m.verts)
  m.merge(cloth_grid(grid, both_sides=True, part=MAT_CLOTH_PAINT, importance=2.5))
  cloth_ids = list(range(v_start, v_start + nrows * ncols))

  def wave_deform(verts, pose):
    phase = pose.get("wave_phase")
    out = verts.copy()
    g = out[cloth_ids].reshape(nrows, ncols, 3)
    if phase is None:
      # Still pose: cloth droops calmly down alongside the pole.
      for c in range(1, ncols):
        u = c / (ncols - 1)
        g[:, c, 0] = -0.5 - u * 3.8
        g[:, c, 1] = 0.25 * math.sin(u * math.pi)
        g[:, c, 2] -= u * 8.5
    else:
      for r in range(nrows):
        v = r / (nrows - 1)
        for c in range(1, ncols):
          u = c / (ncols - 1)
          # Traveling wind wave along the flag with growing amplitude towards the fly end.
          ang = phase - u * 2.0 * math.pi * 1.15 + v * 0.45
          amp = (u ** 1.15) * 2.1
          g[r, c, 1] += math.sin(ang) * amp
          g[r, c, 2] += math.cos(ang * 0.85) * amp * 0.28 - u * 0.75
          g[r, c, 0] += (1.0 - math.cos(ang)) * amp * 0.14
    out[cloth_ids] = g.reshape(-1, 3)
    return out

  wave_poses = [
      {"wave_phase": 2.0 * math.pi * k / 6.0, "deform": wave_deform}
      for k in range(6)
  ]
  anims = [
      AnimDef("wave", wave_poses, ticks=6, loop=True),
      AnimDef("still", [{"wave_phase": None, "deform": wave_deform}], ticks=12, loop=True),
  ]
  tags = [
      TagDef("lamp", "root", lamp_pos, (0.0, 0.0, 1.0)),
      TagDef("top", "root", (0.0, 0.0, 32.0), (0.0, 0.0, 1.0)),
  ]
  lamps = [LampDef("lamp", (1.0, 0.88, 0.44), size_m=2.4, kind=LAMP_HEAD, mirrors=True)]
  return Figure("flag", m, sk, _paint_things, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=14.5, height=33.0)


def _build_gate_leaf(name, side_sign):
  """Build one 60 m tall dark-wood harbour gate leaf hinged at (0, 0, 0).

  Joint: origin (0, 0, 0) is the bottom of the hinge stile on the ground; rotate around +z to swing.
  Length: leaf width is 26.0 m along (side_sign * y), height is 60.0 m along +z, thickness 3.2 m.
  """
  sk = Skeleton()
  m = Mesh()

  w = 26.0
  h = 60.0
  yc = side_sign * (w * 0.5)

  # Main monumental dark timber slab (slightly tapered at top with notched crown).
  m.merge(wedge((0.0, yc, h * 0.5), (3.0, w, h), top_scale=(0.88, 0.98),
                part=MAT_DARK_WOOD, importance=2.0))
  # Heavy vertical hinge post at y = 0 rising slightly taller (63 m).
  m.merge(box((0.0, side_sign * 1.1, 31.5), (4.4, 2.4, 63.0), part=MAT_WOOD, importance=0.9))
  # Three stout horizontal cross-bars + iron strap bands bracing the dark planks.
  for bz in (10.0, 29.0, 48.0):
    m.merge(box((0.0, yc, bz), (4.0, w * 0.96, 3.2), part=MAT_WOOD, importance=0.8))
    m.merge(box((0.0, side_sign * 5.0, bz), (4.3, 10.0, 1.2), part=MAT_IRON, importance=0.5))
  # Bold diagonal timber brace across the lower half.
  m.merge(slab((0.0, side_sign * 2.0, 11.0), (0.0, side_sign * 24.0, 47.0),
               w0=3.9, t0=2.6, up_hint=(1, 0, 0), part=MAT_WOOD, importance=0.8))

  lamp_pos = (0.0, side_sign * (w - 1.5), h + 1.8)
  _add_lamp_cage(m, lamp_pos, lamp="lamp", size=1.45)

  tags = [
      TagDef("lamp", "root", lamp_pos, (0.0, 0.0, 1.0)),
      TagDef("hinge", "root", (0.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
      TagDef("tip", "root", (0.0, side_sign * w, h * 0.5), (0.0, side_sign, 0.0)),
  ]
  lamps = [LampDef("lamp", (1.0, 0.78, 0.30), size_m=3.8, kind=LAMP_HEAD, mirrors=True)]
  return Figure(name, m, sk, _paint_things, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, lamps=lamps, skin_size=64, radius=26.5, height=63.0)


def build_gate_l():
  """Build `gate_l`: left 60 m dark-wood gate leaf (hinge at origin, extends 26 m along -y)."""
  return _build_gate_leaf("gate_l", -1.0)


def build_gate_r():
  """Build `gate_r`: right 60 m dark-wood gate leaf (hinge at origin, extends 26 m along +y)."""
  return _build_gate_leaf("gate_r", 1.0)


def build_crane():
  """Build `crane`: 25 m harbour timber jib crane with counterweight, rope, hook, and boom lamp."""
  sk = Skeleton()
  sk.add("jib", "root", (0.0, 0.0, 0.0))
  sk.add("hook", "jib", (16.5, 0.0, 24.5))
  m = Mesh()

  # Stone base plinth + stout timber mast + side A-frame braces.
  m.merge(revolve([(3.8, 0.0), (3.2, 2.2)], sides=6, part=MAT_STONE, importance=1.0))
  m.merge(rod((0.0, 0.0, 1.8), (0.0, 0.0, 21.0), r0=0.85, r1=0.58, sides=6,
              bone="jib", part=MAT_DARK_WOOD, importance=1.0))
  for sy in (-2.4, 2.4):
    m.merge(rod((0.0, sy, 1.8), (0.0, 0.0, 15.0), r0=0.45, r1=0.34, sides=4,
                bone="jib", part=MAT_WOOD, importance=0.6))
  # Long angled boom reaching forward (+x) + counterweight timber beam & stone basket behind.
  m.merge(rod((-5.5, 0.0, 14.5), (16.8, 0.0, 24.8), r0=0.62, r1=0.38, sides=5,
              bone="jib", part=MAT_WOOD, importance=1.1))
  m.merge(rod((0.0, 0.0, 20.6), (16.2, 0.0, 24.6), r0=0.18, r1=0.18, sides=4,
              bone="jib", part=MAT_ROPE, importance=0.5))
  m.merge(box((-5.8, 0.0, 12.2), (3.4, 3.2, 3.6), bone="jib", part=MAT_STONE, importance=0.9))

  # Hanging hoist rope + dark iron hook/crate carrier under the jib tip.
  m.merge(rod((16.5, 0.0, 24.5), (16.5, 0.0, 11.8), r0=0.16, r1=0.16, sides=4,
              bone="hook", part=MAT_ROPE, importance=0.6))
  m.merge(box((16.5, 0.0, 10.6), (2.2, 2.2, 2.2), bone="hook", part=MAT_IRON, importance=0.9))

  lamp_pos = (16.8, 0.0, 25.8)
  _add_lamp_cage(m, lamp_pos, bone="jib", lamp="lamp", size=0.82)

  lift_poses = [
      {"hook.pos": (0.0, 0.0, 0.0), "hook": (3.0, 0.0, 0.0)},
      {"hook.pos": (0.0, 0.0, 2.2), "hook": (-2.0, 2.0, 0.0)},
      {"hook.pos": (0.0, 0.0, 3.8), "hook": (-3.0, 0.0, 0.0)},
      {"hook.pos": (0.0, 0.0, 1.6), "hook": (2.0, -2.0, 0.0)},
  ]
  anims = [
      AnimDef("idle", [{}], ticks=12, loop=True),
      AnimDef("lift", lift_poses, ticks=10, loop=True),
  ]
  tags = [
      TagDef("lamp", "jib", lamp_pos, (1.0, 0.0, 0.0)),
      TagDef("hook", "hook", (16.5, 0.0, 10.6), (0.0, 0.0, -1.0)),
  ]
  lamps = [LampDef("lamp", (1.0, 0.80, 0.32), size_m=2.6, kind=LAMP_HEAD, mirrors=True)]
  return Figure("crane", m, sk, _paint_things, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=17.5, height=26.5)


def build_raft():
  """Build `raft`: 12 m lashed driftwood log raft with steering oar, cargo, and bow lantern."""
  sk = Skeleton()
  sk.add("hull", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Five chunky lashed driftwood logs (12 m long, 7.6 m total width).
  for i in range(5):
    ly = -3.0 + i * 1.5
    l_len = 12.0 - abs(i - 2) * 0.7
    m.merge(rod((-l_len * 0.5, ly, 0.65), (l_len * 0.5, ly, 0.65),
                r0=0.68, r1=0.64, sides=5, bone="hull", part=MAT_WOOD, importance=1.1))
  # Two cross-poles + lashings.
  for bx in (-3.6, 3.6):
    m.merge(rod((bx, -3.7, 1.32), (bx, 3.7, 1.32), r0=0.30, r1=0.30, sides=4,
                bone="hull", part=MAT_ROPE, importance=0.6))
  # Small cargo crate/bundle & steering oar at stern.
  m.merge(box((-0.6, 0.6, 2.25), (3.4, 3.0, 1.9), bone="hull", part=MAT_CLOTH_A, importance=1.0))
  m.merge(rod((-3.8, -1.6, 1.7), (-8.2, -2.2, 0.6), r0=0.16, r1=0.22, sides=4,
              bone="hull", part=MAT_DARK_WOOD, importance=0.6))
  # Short bow lantern pole.
  m.merge(rod((4.8, 0.0, 1.1), (5.2, 0.0, 3.9), r0=0.14, r1=0.11, sides=4, bone="hull", part=MAT_DARK_WOOD))
  lamp_pos = (5.2, 0.0, 4.3)
  _add_lamp_cage(m, lamp_pos, bone="hull", lamp="lamp", size=0.62)

  anims = [
      AnimDef("float", [{"hull": (2.5, -1.5, 0.0)}, {"hull": (-2.5, 1.5, 0.0)}], ticks=14, loop=True),
      AnimDef("dry", [{"hull": (9.0, -3.0, 0.0), "ground_z": 0.0}], ticks=12, loop=False),
  ]
  tags = [
      TagDef("lamp", "hull", lamp_pos, (1.0, 0.0, 0.0)),
      TagDef("center", "hull", (0.0, 0.0, 1.3), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("lamp", (1.0, 0.80, 0.34), size_m=2.0, kind=LAMP_HEAD, mirrors=True)]
  return Figure("raft", m, sk, _paint_things, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=6.8, height=4.8)


def build_bridge():
  """Build `bridge`: 40 m suspension span of timber planks, twin ropes, and end lamps.

  Joint / span: centered at origin (0, 0, 0), stretching from end_a (-20, 0, 0) to end_b (+20, 0, 0).
  Width: 7.0 m across the deck.
  """
  sk = Skeleton()
  m = Mesh()

  span = 40.0
  half = span * 0.5
  hw = 3.5

  # Four stout wooden end posts at x = +/- 20 m, y = +/- 3.6 m.
  for sx in (-half, half):
    for sy in (-hw, hw):
      m.merge(rod((sx, sy, -0.4), (sx, sy, 6.4), r0=0.58, r1=0.45, sides=4,
                  part=MAT_DARK_WOOD, smooth=True))

  # 11 chunky weathered timber deck planks with slight catenary dip in the middle.
  n_planks = 11
  for i in range(n_planks):
    t = i / (n_planks - 1)
    x = -half + 1.5 + t * (span - 3.0)
    sag = -1.6 * (4.0 * t * (1.0 - t))
    m.merge(box((x, 0.0, sag), (2.75, hw * 1.92, 0.55), part=MAT_WOOD, smooth=True, importance=0.9))

  # Twin sweeping handrail ropes & lower support ropes + vertical rope hangers on both sides.
  n_seg = 6
  for sy in (-hw, hw):
    top_pts = []
    bot_pts = []
    for i in range(n_seg + 1):
      t = i / n_seg
      x = -half + t * span
      sag_top = 6.0 - 3.6 * (4.0 * t * (1.0 - t))
      sag_bot = -1.6 * (4.0 * t * (1.0 - t))
      top_pts.append((x, sy, sag_top))
      bot_pts.append((x, sy, sag_bot))
    # Continuous lofted rope ribbons (super lean: 2 quads per segment!).
    top_lo = [(p[0], p[1], p[2] - 0.34) for p in top_pts]
    bot_lo = [(p[0], p[1], p[2] - 0.38) for p in bot_pts]
    m.merge(quad_strip(top_pts, top_lo, part=MAT_ROPE, flags=TRI_BOTH, importance=0.7))
    m.merge(quad_strip(bot_pts, bot_lo, part=MAT_ROPE, flags=TRI_BOTH, importance=0.7))
    for i in range(1, n_seg):
      p0, p1 = bot_pts[i], top_pts[i]
      m.merge(quad_strip(
          [(p0[0] - 0.14, p0[1], p0[2]), (p1[0] - 0.14, p1[1], p1[2])],
          [(p0[0] + 0.14, p0[1], p0[2]), (p1[0] + 0.14, p1[1], p1[2])],
          part=MAT_ROPE, flags=TRI_BOTH, importance=0.5,
      ))

  lamp_a = (-half, hw, 6.9)
  lamp_b = (half, -hw, 6.9)
  _add_lamp_cage(m, lamp_a, lamp="lamp_a", size=0.78)
  _add_lamp_cage(m, lamp_b, lamp="lamp_b", size=0.78)

  def sway_deform(verts, pose):
    amp = float(pose.get("sway", 0.0))
    if abs(amp) < 1e-6:
      return verts
    out = verts.copy()
    w_mid = np.clip(1.0 - (out[:, 0] / half) ** 2, 0.0, 1.0)
    out[:, 1] += w_mid * amp
    return out

  sway_poses = [
      {"sway": 0.95 * math.sin(2.0 * math.pi * k / 4.0), "deform": sway_deform}
      for k in range(4)
  ]
  anims = [
      AnimDef("still", [{}], ticks=12, loop=True),
      AnimDef("sway", sway_poses, ticks=10, loop=True),
  ]
  tags = [
      TagDef("lamp_a", "root", lamp_a, (0.0, 0.0, 1.0)),
      TagDef("lamp_b", "root", lamp_b, (0.0, 0.0, 1.0)),
      TagDef("end_a", "root", (-half, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("end_b", "root", (half, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("lamp_a", (1.0, 0.78, 0.30), size_m=2.6, kind=LAMP_HEAD, mirrors=True),
      LampDef("lamp_b", (1.0, 0.78, 0.30), size_m=2.6, kind=LAMP_HEAD, mirrors=True),
  ]
  return Figure("bridge", m, sk, _paint_things, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=20.5, height=8.5)
