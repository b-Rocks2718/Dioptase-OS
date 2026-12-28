"""Futuristic Sky League Racers & Player Hangar Planes (8 original jets, 14-18 m) for SKYFORGE 2.

Same 8 figure IDs (`FIG_RACE_PAPER` .. `FIG_RACE_MOUSE`), completely resculpted as futuristic
Dioptase Sky League starfighters (`theme.md` + `hangar.c`), ALL paintable (`is_paint=True`) and
ALL sharing `FIG_BIRD`'s EXACT animation order (`glide=0, bank_l=1, bank_r=2, nose_up=3,
nose_down=4, roll=5, breath=6`), exact lamp indices (`breath_l=0, breath_r=1, pip_l1..r7=2..15`),
and exact structural/war tags (`ribbon`, `tip_l`, `tip_r`, `belly`, `nose`, `ring`, `muzzle_l`,
`muzzle_r`, `engine`, `center`) so both `hangar.c` and `race.c` work seamlessly:

  `race_match`   (`FIG_RACE_MATCH`)   BASTION (heavy): twin-hull armoured assault starfighter
  `race_feather` (`FIG_RACE_FEATHER`) SOVEREIGN (final prize): pearl/gold royal tri-wing flagship
  `race_paper`   (`FIG_RACE_PAPER`)   COMET: razor crimson-and-white supersonic delta dart
  `race_bee`     (`FIG_RACE_BEE`)     VOLT: all-wing electric-yellow flying-wing boomerang
  `race_seed`    (`FIG_RACE_SEED`)    PRISM: crystal-vane experimental cyan/magenta interceptor
  `race_peg`     (`FIG_RACE_PEG`)     APEX (rival): twin-boom forked needle racer in hot-magenta
  `race_spoon`   (`FIG_RACE_SPOON`)   QUICKSILVER (rival): chrome-and-turquoise crescent hydro-jet
  `race_mouse`   (`FIG_RACE_MOUSE`)   HALO (rival): shrouded ring-wing solar-orange turbo racer
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_CABIN, LAMP_TAIL,
    loft, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_PAINT = 1        # repaintable loud primary livery colour (is_paint=True)
MAT_BODY = 2         # secondary aerospace white / chrome / dark composite
MAT_DARK = 3         # dark stealth graphite struts, belly, nozzle rings
MAT_ACCENT = 4       # crisp contrast racing trim
MAT_CANOPY = 5       # dark reflective cockpit canopy
MAT_NOZZLE = 6       # permanent glowing plasma nozzle core
MAT_CRYSTAL = 7      # translucent glowing crystal vane (`TRI_GLASS`, Prism/Sovereign)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _chine_ring(x, ry, rz_up, rz_dn, zc=0.0):
  """Return an 8-point faceted futuristic fighter hull ring."""
  return [
      (x,  ry,        zc),
      (x,  ry * 0.62, zc + rz_up * 0.78),
      (x,  ry * 0.22, zc + rz_up),
      (x, -ry * 0.22, zc + rz_up),
      (x, -ry * 0.62, zc + rz_up * 0.78),
      (x, -ry,        zc),
      (x, -ry * 0.58, zc - rz_dn),
      (x,  ry * 0.58, zc - rz_dn),
  ]


def _make_racer_shader(paint_rgb, body_rgb, accent_rgb, nozzle_rgb, crystal_rgb=(0.32, 0.96, 0.88)):
  """Create a sharp aerospace hard-panel shader for a Sky League jet with paintable primary livery."""
  p_hi = np.array(paint_rgb, dtype=np.float64)
  p_lo = p_hi * 0.62
  b_hi = np.array(body_rgb, dtype=np.float64)
  b_lo = b_hi * 0.60
  a_c = np.array(accent_rgb, dtype=np.float64)
  n_c = np.array(nozzle_rgb, dtype=np.float64)
  cr_c = np.array(crystal_rgb, dtype=np.float64)

  def _paint(P, N, part, hidden):
    n = len(P)
    rgb = np.zeros((n, 3), dtype=np.float64)
    shine = np.zeros(n, dtype=np.uint8)
    opaque = np.ones(n, dtype=bool)
    is_paint = np.zeros(n, dtype=bool)

    up_k = smoothstep(-0.35, 0.70, N[:, 2])
    panel = _falloff(0.05, 0.14, np.abs(np.sin(P[:, 0] * 1.2))) * 0.14

    m_p = part == MAT_PAINT
    if np.any(m_p):
      rgb[m_p] = (p_lo[None, :] * (1.0 - up_k[m_p, None]) + p_hi[None, :] * up_k[m_p, None]) * (1.0 - panel[m_p, None]) * (1.0 - hidden[m_p, None] * 0.20)
      is_paint[m_p] = True

    m_b = part == MAT_BODY
    if np.any(m_b):
      rgb[m_b] = (b_lo[None, :] * (1.0 - up_k[m_b, None]) + b_hi[None, :] * up_k[m_b, None]) * (1.0 - panel[m_b, None]) * (1.0 - hidden[m_b, None] * 0.22)

    m_d = part == MAT_DARK
    if np.any(m_d):
      rgb[m_d] = np.array([0.11, 0.13, 0.17])[None, :] * (0.85 + 0.28 * up_k[m_d, None])

    m_a = part == MAT_ACCENT
    if np.any(m_a):
      rgb[m_a] = a_c[None, :] * (0.88 + 0.16 * up_k[m_a, None])

    m_c = part == MAT_CANOPY
    if np.any(m_c):
      crown = smoothstep(0.35, 0.90, N[m_c, 2])
      rgb[m_c] = np.array([0.04, 0.07, 0.14])[None, :] * (1.0 - crown[:, None]) + np.array([0.20, 0.42, 0.64])[None, :] * crown[:, None]
      shine[m_c] = (crown * 10.0).astype(np.uint8)

    m_n = part == MAT_NOZZLE
    if np.any(m_n):
      rgb[m_n] = n_c
      shine[m_n] = 31

    m_cr = part == MAT_CRYSTAL
    if np.any(m_cr):
      rgb[m_cr] = cr_c
      shine[m_cr] = 24

    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return _paint


def _add_canopy(m, x_f, x_pk, x_b, w, zb, zt):
  """Add a sleek faceted dark cockpit canopy."""
  rings = []
  for x, ww, z0, z1 in ((x_f, 0.10, zb + 0.05, zb + 0.14), (x_pk, w, zb, zt),
                        (0.4 * x_pk + 0.6 * x_b, w * 0.68, zb + 0.06, zt * 0.84), (x_b, 0.12, zb + 0.12, zb + 0.22)):
    rings.append([(x, ww, z0), (x, ww * 0.65, z0 + (z1 - z0) * 0.78), (x, 0.0, z1),
                  (x, -ww * 0.65, z0 + (z1 - z0) * 0.78), (x, -ww, z0)])
  m.merge(loft(rings, cap_start=False, cap_end=False, bone="body",
               part=MAT_CANOPY, flags=TRI_SHINY, smooth=True, importance=2.4))


def _add_open_nozzles(m, x_rear, ys, z_off, r_out, r_in, length):
  """Add open dark titanium nozzle rings with permanent glowing cores at each y in `ys`."""
  for cy in ys:
    m.merge(revolve([(r_out, x_rear), (r_out * 1.06, x_rear + length)], sides=6, axis="x",
                    center=(0.0, cy, z_off), cap_start=False, cap_end=False,
                    bone="body", part=MAT_DARK, flags=TRI_SHINY, smooth=True))
    rim_o = [(x_rear, cy + math.cos(2.0 * math.pi * k / 6) * r_out, z_off + math.sin(2.0 * math.pi * k / 6) * r_out) for k in range(6)]
    rim_i = [(x_rear + 0.02, cy + math.cos(2.0 * math.pi * k / 6) * r_in, z_off + math.sin(2.0 * math.pi * k / 6) * r_in) for k in range(6)]
    m.merge(loft([rim_o, rim_i], cap_start=False, cap_end=False, bone="body",
                 part=MAT_DARK, flags=TRI_BOTH | TRI_SHINY, smooth=True))
    nm = Mesh()
    c0 = nm.add_vert((x_rear + 0.02, cy, z_off), bone="body")
    ri = [nm.add_vert((x_rear + 0.04, cy + math.cos(2.0 * math.pi * k / 6) * r_in,
                       z_off + math.sin(2.0 * math.pi * k / 6) * r_in), bone="body") for k in range(6)]
    for k in range(6):
      nm.add_tri(c0, ri[(k + 1) % 6], ri[k], part=MAT_NOZZLE, flags=TRI_BOTH)
    m.merge(nm)


def _hangar_anims(bank_deg=28.0):
  """Exact `FIG_BIRD` animation order (0 glide, 1 bank_l, 2 bank_r, 3 nose_up, 4 nose_down, 5 roll, 6 breath)."""
  return [
      AnimDef("glide", [{}], ticks=12, loop=True),
      AnimDef("bank_l", [{"body": (-bank_deg, 0.0, 0.0), "ctrl_l": (0.0, -22.0, 0.0), "ctrl_r": (0.0, 22.0, 0.0)}], ticks=12, loop=False),
      AnimDef("bank_r", [{"body": (bank_deg, 0.0, 0.0), "ctrl_l": (0.0, 22.0, 0.0), "ctrl_r": (0.0, -22.0, 0.0)}], ticks=12, loop=False),
      AnimDef("nose_up", [{"body": (0.0, -14.0, 0.0), "ctrl_l": (0.0, -22.0, 0.0), "ctrl_r": (0.0, -22.0, 0.0)}], ticks=12, loop=False),
      AnimDef("nose_down", [{"body": (0.0, 16.0, 0.0), "ctrl_l": (0.0, 22.0, 0.0), "ctrl_r": (0.0, 22.0, 0.0)}], ticks=12, loop=False),
      AnimDef("roll", [{"body": (k * 45.0, 0.0, 0.0)} for k in range(8)], ticks=4, loop=True),
      AnimDef("breath", [
          {"body": (0.0, -2.5, 0.0), "ctrl_l": (0.0, -8.0, 0.0), "ctrl_r": (0.0, -8.0, 0.0)},
          {"body": (0.0, -4.0, 0.0), "ctrl_l": (0.0, -12.0, 0.0), "ctrl_r": (0.0, -12.0, 0.0)},
      ], ticks=8, loop=True),
  ]


def _hangar_tags_lamps(nozzle_x, nozzle_y, tip_x, half_span, tip_z, nose_x, tail_x, lamp_rgb=(0.56, 0.88, 1.0)):
  """Exact `FIG_BIRD` lamp (0..15) and tag (0..25) layout for hangar.c + race.c."""
  tags = [
      TagDef("breath_l", "body", (nozzle_x,  nozzle_y, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("breath_r", "body", (nozzle_x, -nozzle_y, 0.0), (-1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("breath_l", lamp_rgb, size_m=1.45, kind=LAMP_TAIL, mirrors=True),
      LampDef("breath_r", lamp_rgb, size_m=1.45, kind=LAMP_TAIL, mirrors=True),
  ]
  for side, sgn in (("l", 1.0), ("r", -1.0)):
    for k in range(7):
      tname = f"pip_{side}{k + 1}"
      tags.append(TagDef(tname, "body", (-0.8 - k * 0.72, sgn * max(0.8, nozzle_y), 0.88), (0.0, sgn * 0.2, 0.98)))
      lamps.append(LampDef(tname, lamp_rgb, size_m=0.22, kind=LAMP_CABIN, mirrors=False))
  tags.extend([
      TagDef("ribbon", "body", (tail_x, 0.0, 0.1), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "body", (tip_x,  half_span, tip_z), (0.0,  1.0, 0.0)),
      TagDef("tip_r", "body", (tip_x, -half_span, tip_z), (0.0, -1.0, 0.0)),
      TagDef("belly", "body", (0.4, 0.0, -0.85), (0.0, 0.0, -1.0)),
      TagDef("nose", "body", (nose_x, 0.0, -0.1), (1.0, 0.0, 0.0)),
      TagDef("ring", "body", (-1.5, 0.0, 0.95), (0.0, 0.0, 1.0)),
      TagDef("muzzle_l", "body", (nose_x * 0.45, 2.0, -0.1), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "body", (nose_x * 0.45, -2.0, -0.1), (1.0, 0.0, 0.0)),
      TagDef("engine", "body", (nozzle_x, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ])
  return tags, lamps


def _base_skel(ctrl_x=-4.8, ctrl_y=4.5):
  """3-bone jet skeleton with moving left/right elevons."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("ctrl_l", "body", (ctrl_x,  ctrl_y, 0.0))
  sk.add("ctrl_r", "body", (ctrl_x, -ctrl_y, 0.0))
  return sk


# ---- 1. FIG_RACE_PAPER -> COMET (razor crimson-and-white supersonic delta dart) ----

def build_race_paper():
  """Build `race_paper` (COMET): ultra-fast crimson & white needle supersonic delta dart."""
  sk = _base_skel(-5.6, 4.2)
  m = Mesh()

  hull = loft([_chine_ring(*s) for s in [
      (-7.8, 1.9, 0.65, 0.52, 0.0), (-2.0, 2.1, 0.85, 0.65, 0.02),
      ( 3.5, 1.3, 0.65, 0.50, -0.02), (8.2, 0.48, 0.30, 0.25, -0.12), (10.8, 0.04, 0.04, 0.04, -0.18),
  ]], cap_start=True, cap_end=True, bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True, importance=2.4)
  for ti, (a, b, c) in enumerate(hull.tris):
    mid = (hull.verts[a] + hull.verts[b] + hull.verts[c]) / 3.0
    if mid[2] < -0.30:
      hull.parts[ti] = MAT_DARK
    elif abs(mid[1]) < 0.72 and mid[0] < 4.0:
      hull.parts[ti] = MAT_BODY
  m.merge(hull)
  _add_canopy(m, 6.2, 3.6, 0.4, 0.82, 0.62, 1.48)

  for sgn, cb in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    wm = quad_strip([(4.6, sgn * 1.4, 0.0), (-6.4, sgn * 1.9, 0.0)],
                    [(-3.4, sgn * 7.6, 0.35), (-6.8, sgn * 7.6, 0.25)],
                    bone="body", part=MAT_BODY, flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.ensure_outward_from((-2.0, sgn * 4.5, -25.0))
    m.merge(wm)
    # Razor crimson leading slash & tall swept central + twin canted dart fins!
    om = quad_strip([(4.6, sgn * 1.4, 0.04), (-3.4, sgn * 7.6, 0.38)],
                    [(2.4, sgn * 1.5, 0.04), (-4.6, sgn * 7.6, 0.34)],
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH)
    om.ensure_outward_from((0.0, sgn * 4.5, -25.0))
    m.merge(om)
    am = quad_strip([(-6.4, sgn * 2.2, 0.05), (-6.7, sgn * 6.4, 0.22)],
                    [(-7.5, sgn * 2.2, 0.03), (-7.6, sgn * 6.4, 0.20)],
                    bone=cb, part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-7.0, sgn * 4.2, -25.0))
    m.merge(am)
    m.merge(quad_strip([(-3.8, sgn * 1.6, 0.55), (-7.8, sgn * 1.6, 0.45)],
                       [(-6.0, sgn * 2.4, 3.1), (-8.5, sgn * 2.3, 2.8)],
                       bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH))
  _add_open_nozzles(m, -8.5, (0.95, -0.95), 0.0, 0.88, 0.64, 1.4)

  tags, lamps = _hangar_tags_lamps(-8.5, 0.95, -5.0, 7.6, 0.3, 10.8, -8.0, (0.48, 0.88, 1.0))
  return Figure("race_paper", m, sk,
                _make_racer_shader((0.96, 0.16, 0.18), (0.96, 0.97, 0.99), (1.0, 0.86, 0.18), (0.58, 0.92, 1.0)),
                _hangar_anims(32.0), tags=tags, lamps=lamps, skin_size=128, radius=10.5, height=4.0)


# ---- 2. FIG_RACE_BEE -> VOLT (all-wing electric-yellow flying-wing boomerang) ----

def build_race_bee():
  """Build `race_bee` (VOLT): 'ALL WING, NO PATIENCE' electric-yellow & graphite flying-wing boomerang."""
  sk = _base_skel(-4.6, 5.2)
  m = Mesh()

  # Blended flying-wing center lift body (zero tail boom — pure razor flying wing, 16.4 m span!).
  hull = loft([_chine_ring(*s) for s in [
      (-5.2, 2.8, 0.68, 0.55, 0.0), (-0.8, 3.4, 0.95, 0.68, 0.04),
      ( 3.6, 2.2, 0.78, 0.52, 0.0), ( 6.8, 0.5, 0.25, 0.20, -0.06),
  ]], cap_start=True, cap_end=True, bone="body", part=MAT_DARK, flags=TRI_SHINY, smooth=True, importance=2.4)
  m.merge(hull)
  _add_canopy(m, 5.4, 2.6, -0.6, 1.05, 0.70, 1.56)

  for sgn, cb in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    # Broad swept electric-yellow flying-wing blades + bold upturned cyan-edged wingtip fins!
    wm = Mesh()
    v0 = wm.add_vert(( 4.8, sgn * 1.6, 0.04), bone="body")
    v1 = wm.add_vert((-4.8, sgn * 2.4, 0.02), bone="body")
    v2 = wm.add_vert(( 0.4, sgn * 5.4, 0.16), bone="body")
    v3 = wm.add_vert((-5.0, sgn * 5.4, 0.12), bone="body")
    v4 = wm.add_vert((-2.8, sgn * 8.2, 0.28), bone="body")
    v5 = wm.add_vert((-5.6, sgn * 8.2, 0.22), bone="body")
    wm.add_quad(v0, v2, v3, v1, part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=2.6)
    wm.add_quad(v2, v4, v5, v3, part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=2.6)
    wm.ensure_outward_from((-1.5, sgn * 5.0, -25.0))
    m.merge(wm)
    # Tall swept vertical tip fins at the very wingtips (zero center tail -> pure flying wing!).
    tf = quad_strip([(-2.8, sgn * 8.2, 0.28), (-5.6, sgn * 8.2, 0.22)],
                    [(-4.6, sgn * 8.5, 2.45), (-6.4, sgn * 8.4, 2.20)],
                    bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH, importance=1.8)
    tf.ensure_outward_from((-4.5, 0.0, 1.0))
    m.merge(tf)
    am = quad_strip([(-4.9, sgn * 2.8, 0.06), (-5.3, sgn * 7.2, 0.18)],
                    [(-6.1, sgn * 2.8, 0.04), (-6.3, sgn * 7.2, 0.16)],
                    bone=cb, part=MAT_ACCENT, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-5.6, sgn * 5.0, -25.0))
    m.merge(am)
  _add_open_nozzles(m, -5.8, (1.45, -1.45), 0.05, 0.96, 0.72, 1.3)

  tags, lamps = _hangar_tags_lamps(-5.8, 1.45, -4.2, 8.2, 0.25, 6.8, -5.4, (0.98, 0.92, 0.22))
  return Figure("race_bee", m, sk,
                _make_racer_shader((1.00, 0.86, 0.10), (0.16, 0.18, 0.24), (0.24, 0.94, 1.00), (1.0, 0.94, 0.42)),
                _hangar_anims(34.0), tags=tags, lamps=lamps, skin_size=128, radius=9.2, height=3.8)


# ---- 3. FIG_RACE_MATCH -> BASTION (heavy armoured twin-hull gunship) ----

def build_race_match():
  """Build `race_match` (BASTION): 'FLIES LIKE A HOUSE. STANDS LIKE ONE.' heavy armoured twin-hull gunship."""
  sk = _base_skel(-5.2, 4.6)
  m = Mesh()

  # Heavy broad armoured central command block + twin thick side armoured engine sponsons!
  m.merge(wedge((0.8, 0.0, 0.1), (13.6, 3.8, 2.4), top_scale=(0.76, 0.78),
                bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=2.4))
  _add_canopy(m, 6.6, 4.2, 1.2, 1.15, 1.10, 2.05)

  for sgn, cb in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    # Massive armoured side hull booms (y = +/-2.8 m, x = -6.8..+5.4 m)!
    m.merge(wedge((-0.6, sgn * 2.8, -0.1), (12.2, 2.2, 2.2), top_scale=(0.86, 0.86),
                  bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True, importance=2.4))
    # Thick armored cropped-delta wings (15.6 m span) + heavy twin upright blocky tail fins!
    m.merge(box((-1.6, sgn * 5.6, -0.1), (5.8, 4.4, 0.65), bone="body", part=MAT_BODY,
                flags=TRI_SHINY, smooth=True, importance=2.2))
    m.merge(box((-1.6, sgn * 7.8, -0.1), (5.0, 0.8, 1.4), bone="body", part=MAT_ACCENT,
                flags=TRI_SHINY, smooth=True))
    m.merge(quad_strip([(-2.8, sgn * 2.8, 1.0), (-6.8, sgn * 2.8, 0.9)],
                       [(-4.6, sgn * 3.1, 3.6), (-7.2, sgn * 3.1, 3.4)],
                       bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH, importance=1.8))
    am = quad_strip([(-4.6, sgn * 3.8, -0.1), (-4.6, sgn * 7.2, -0.1)],
                    [(-5.8, sgn * 3.8, -0.1), (-5.8, sgn * 7.2, -0.1)],
                    bone=cb, part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-5.2, sgn * 5.5, -25.0))
    m.merge(am)
  # Twin huge oversized gunship nozzles on the heavy sponsons + center core!
  _add_open_nozzles(m, -7.2, (2.8, -2.8), -0.1, 1.25, 0.92, 1.6)
  _add_open_nozzles(m, -6.4, (0.0,), 0.0, 1.05, 0.76, 1.2)

  tags, lamps = _hangar_tags_lamps(-7.2, 2.8, -1.6, 8.0, -0.1, 7.6, -6.8, (1.0, 0.68, 0.24))
  return Figure("race_match", m, sk,
                _make_racer_shader((0.92, 0.56, 0.14), (0.34, 0.40, 0.48), (1.0, 0.86, 0.22), (1.0, 0.78, 0.34)),
                _hangar_anims(22.0), tags=tags, lamps=lamps, skin_size=128, radius=9.5, height=4.8)


# ---- 4. FIG_RACE_FEATHER -> SOVEREIGN (final prize royal tri-wing flagship) ----

def build_race_feather():
  """Build `race_feather` (SOVEREIGN): 'THERE WAS ONLY EVER ONE.' pearl-white & gold royal flagship."""
  sk = _base_skel(-5.0, 5.0)
  m = Mesh()

  hull = loft([_chine_ring(*s) for s in [
      (-8.2, 2.2, 0.74, 0.60, 0.02), (-3.0, 2.5, 0.96, 0.74, 0.04),
      ( 2.6, 1.8, 0.88, 0.64, 0.02), ( 7.2, 0.85, 0.48, 0.38, -0.06), (11.2, 0.04, 0.04, 0.04, -0.16),
  ]], cap_start=True, cap_end=True, bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=2.6)
  for ti, (a, b, c) in enumerate(hull.tris):
    mid = (hull.verts[a] + hull.verts[b] + hull.verts[c]) / 3.0
    if mid[2] < -0.32 or (mid[0] < 0.0 and abs(mid[1]) < 0.85):
      hull.parts[ti] = MAT_DARK
    elif 5.8 <= mid[0] <= 8.4 and mid[2] > -0.1:
      hull.parts[ti] = MAT_PAINT
  m.merge(hull)
  _add_canopy(m, 6.8, 4.0, 0.8, 0.92, 0.72, 1.72)

  for sgn, cb in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    # Regal split-blade soaring upper + lower scissor wings (17.8 m span) with golden-paint outer tips!
    uw = quad_strip([(2.4, sgn * 1.9, 0.25), (-4.6, sgn * 2.0, 0.15)],
                    [(-1.2, sgn * 8.9, 1.85), (-5.0, sgn * 8.8, 1.55)],
                    bone="body", part=MAT_BODY, flags=TRI_SHINY | TRI_BOTH, importance=2.6)
    uw.ensure_outward_from((-1.5, sgn * 5.2, -25.0))
    m.merge(uw)
    lw = quad_strip([(1.0, sgn * 2.0, -0.20), (-4.2, sgn * 2.1, -0.20)],
                    [(-2.4, sgn * 6.8, -1.25), (-5.4, sgn * 6.6, -1.15)],
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=2.2)
    lw.ensure_outward_from((-1.5, sgn * 4.4, -25.0))
    m.merge(lw)
    # Glowing crystal energy halo vane between upper & lower wing blades!
    cw = quad_strip([(-0.4, sgn * 5.4, 0.95), (-4.6, sgn * 5.4, 0.80)],
                    [(-1.4, sgn * 5.4, -0.80), (-4.8, sgn * 5.4, -0.75)],
                    bone="body", part=MAT_CRYSTAL, flags=TRI_GLASS | TRI_BOTH)
    m.merge(cw)
    # Forward gold canards + soaring canted royal twin fins!
    cm = quad_strip([(5.8, sgn * 1.0, 0.18), (3.4, sgn * 1.2, 0.16)],
                    [(4.0, sgn * 3.4, 0.42), (2.6, sgn * 3.2, 0.36)],
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH)
    cm.ensure_outward_from((4.0, sgn * 2.2, -25.0))
    m.merge(cm)
    m.merge(quad_strip([(-3.6, sgn * 1.8, 0.72), (-8.0, sgn * 1.8, 0.60)],
                       [(-6.4, sgn * 3.4, 3.85), (-9.0, sgn * 3.3, 3.55)],
                       bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH, importance=2.0))
    am = quad_strip([(-4.6, sgn * 2.6, 0.35), (-4.9, sgn * 7.4, 1.35)],
                    [(-5.8, sgn * 2.6, 0.30), (-6.0, sgn * 7.4, 1.30)],
                    bone=cb, part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-5.2, sgn * 5.0, -25.0))
    m.merge(am)
  _add_open_nozzles(m, -8.8, (1.28, -1.28), 0.04, 1.04, 0.78, 1.7)

  tags, lamps = _hangar_tags_lamps(-8.8, 1.28, -3.2, 8.9, 1.7, 11.2, -8.4, (0.44, 0.96, 1.0))
  return Figure("race_feather", m, sk,
                _make_racer_shader((0.96, 0.76, 0.22), (0.97, 0.97, 0.99), (0.36, 0.92, 1.0), (0.64, 0.94, 1.0), (0.32, 0.96, 0.92)),
                _hangar_anims(30.0), tags=tags, lamps=lamps, skin_size=128, radius=11.5, height=5.4)


# ---- 5. FIG_RACE_SEED -> PRISM (experimental crystal-vane Dioptase prototype) ----

def build_race_seed():
  """Build `race_seed` (PRISM): 'THEY SAY IT IS NOT ALLOWED.' translucent crystal-vane diamond jet."""
  sk = _base_skel(-4.2, 4.4)
  m = Mesh()

  # Faceted crystalline diamond fuselage (x = -7.0..+9.6 m).
  hull = loft([_chine_ring(*s) for s in [
      (-7.0, 1.8, 0.75, 0.65, 0.0), (-1.5, 2.3, 1.02, 0.85, 0.02),
      ( 3.5, 1.6, 0.82, 0.62, 0.0), ( 7.2, 0.7, 0.40, 0.32, -0.06), (9.6, 0.04, 0.04, 0.04, -0.10),
  ]], cap_start=True, cap_end=True, bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=2.4)
  m.merge(hull)
  _add_canopy(m, 6.0, 3.2, 0.0, 0.95, 0.74, 1.65)

  for sgn, cb in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    # Diamond-joined closed-box/rhomboid wing: front swept back + rear swept forward meeting at crystal tip!
    fw = quad_strip([(4.0, sgn * 1.5, 0.25), (1.4, sgn * 1.7, 0.20)],
                    [(-0.6, sgn * 7.8, 0.05), (-2.8, sgn * 7.8, 0.02)],
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    fw.ensure_outward_from((1.0, sgn * 4.5, -25.0))
    m.merge(fw)
    rw = quad_strip([(-4.6, sgn * 1.6, 0.75), (-6.8, sgn * 1.6, 0.65)],
                    [(-0.8, sgn * 7.8, 0.15), (-3.0, sgn * 7.8, 0.10)],
                    bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH, importance=2.0)
    rw.ensure_outward_from((-3.5, sgn * 4.5, -25.0))
    m.merge(rw)
    # Floating glowing emerald-cyan crystal prism inside each diamond wing loop!
    cr = quad_strip([(1.0, sgn * 2.4, 0.35), (-4.0, sgn * 2.4, 0.50)],
                    [(-0.8, sgn * 6.8, 0.15), (-2.6, sgn * 6.8, 0.15)],
                    bone="body", part=MAT_CRYSTAL, flags=TRI_GLASS | TRI_BOTH, importance=1.8)
    cr.ensure_outward_from((-1.5, sgn * 4.5, -25.0))
    m.merge(cr)
    am = quad_strip([(-5.2, sgn * 2.0, 0.65), (-3.0, sgn * 6.6, 0.18)],
                    [(-6.4, sgn * 2.0, 0.60), (-4.0, sgn * 6.6, 0.15)],
                    bone=cb, part=MAT_ACCENT, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-4.8, sgn * 4.2, -25.0))
    m.merge(am)
  _add_open_nozzles(m, -7.6, (1.05, -1.05), 0.0, 0.92, 0.68, 1.5)

  tags, lamps = _hangar_tags_lamps(-7.6, 1.05, -1.8, 7.8, 0.10, 9.6, -7.2, (0.26, 1.00, 0.78))
  return Figure("race_seed", m, sk,
                _make_racer_shader((0.12, 0.86, 0.88), (0.94, 0.97, 0.99), (0.96, 0.24, 0.82), (0.34, 1.00, 0.86), (0.24, 1.00, 0.68)),
                _hangar_anims(32.0), tags=tags, lamps=lamps, skin_size=128, radius=10.0, height=3.8)


# ---- 6. FIG_RACE_PEG -> APEX (rival: hot-magenta twin-boom forked racer) ----

def build_race_peg():
  """Build `race_peg` (APEX rival): hot-magenta & white twin-boom forked needle racer."""
  sk = _base_skel(-5.2, 4.4)
  m = Mesh()

  # Central cockpit pod + twin long forward-projecting forked racing booms!
  m.merge(loft([_chine_ring(*s) for s in [
      (-5.6, 1.3, 0.68, 0.56, 0.0), (0.6, 1.5, 0.86, 0.68, 0.04), (5.2, 0.65, 0.42, 0.35, -0.02), (7.6, 0.05, 0.05, 0.05, -0.06),
  ]], cap_start=True, cap_end=True, bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=2.2))
  _add_canopy(m, 5.0, 2.4, -0.6, 0.84, 0.68, 1.58)
  for sgn, cb in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    m.merge(revolve([(0.55, -7.8), (0.92, -2.0), (0.86, 4.5), (0.12, 9.8)], sides=6, axis="x",
                    center=(0.0, sgn * 2.6, 0.0), bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True, importance=2.2))
    wm = quad_strip([(2.4, sgn * 2.6, 0.05), (-4.6, sgn * 2.6, 0.0)],
                    [(-1.2, sgn * 7.8, 0.35), (-5.2, sgn * 7.8, 0.28)],
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=2.2)
    wm.ensure_outward_from((-1.5, sgn * 5.2, -25.0))
    m.merge(wm)
    m.merge(quad_strip([(-4.0, sgn * 2.6, 0.7), (-7.8, sgn * 2.6, 0.6)],
                       [(-6.2, sgn * 3.0, 3.2), (-8.4, sgn * 3.0, 2.9)],
                       bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH))
    am = quad_strip([(-4.6, sgn * 3.0, 0.05), (-5.0, sgn * 6.8, 0.25)],
                    [(-5.8, sgn * 3.0, 0.03), (-6.0, sgn * 6.8, 0.22)],
                    bone=cb, part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-5.4, sgn * 5.0, -25.0))
    m.merge(am)
  _add_open_nozzles(m, -8.2, (2.6, -2.6), 0.0, 0.82, 0.60, 1.4)

  tags, lamps = _hangar_tags_lamps(-8.2, 2.6, -3.2, 7.8, 0.3, 9.8, -7.8, (1.0, 0.36, 0.84))
  return Figure("race_peg", m, sk,
                _make_racer_shader((0.96, 0.16, 0.62), (0.96, 0.96, 0.98), (0.24, 0.92, 1.0), (1.0, 0.54, 0.90)),
                _hangar_anims(30.0), tags=tags, lamps=lamps, skin_size=128, radius=10.2, height=4.2)


# ---- 7. FIG_RACE_SPOON -> QUICKSILVER (rival: chrome & turquoise crescent hydro-jet) ----

def build_race_spoon():
  """Build `race_spoon` (QUICKSILVER rival): chrome & neon-turquoise crescent racer."""
  sk = _base_skel(-5.2, 4.4)
  m = Mesh()

  m.merge(loft([_chine_ring(*s) for s in [
      (-8.2, 1.6, 0.62, 0.50, 0.0), (-2.0, 2.1, 0.88, 0.66, 0.02),
      ( 3.8, 1.8, 0.78, 0.56, 0.0), ( 8.4, 0.55, 0.32, 0.24, -0.06), (9.8, 0.05, 0.05, 0.05, -0.10),
  ]], cap_start=True, cap_end=True, bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=2.4))
  _add_canopy(m, 6.2, 3.6, 0.2, 0.90, 0.68, 1.54)
  for sgn, cb in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    wm = quad_strip([(4.2, sgn * 1.6, 0.0), (-3.8, sgn * 1.8, 0.0)],
                    [(-1.0, sgn * 8.2, 0.85), (-4.6, sgn * 8.0, 0.75)],
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.ensure_outward_from((-0.5, sgn * 5.0, -25.0))
    m.merge(wm)
    am = quad_strip([(-3.8, sgn * 2.2, 0.05), (-4.5, sgn * 6.8, 0.65)],
                    [(-5.0, sgn * 2.2, 0.02), (-5.5, sgn * 6.8, 0.60)],
                    bone=cb, part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-4.8, sgn * 4.5, -25.0))
    m.merge(am)
  # Single tall swept dorsal turquoise shark tail fin!
  m.merge(quad_strip([(-3.0, 0.0, 0.68), (-8.2, 0.0, 0.55)],
                     [(-6.2, 0.0, 3.45), (-9.2, 0.0, 3.10)],
                     bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=1.8))
  _add_open_nozzles(m, -8.6, (0.92, -0.92), 0.0, 0.86, 0.64, 1.4)

  tags, lamps = _hangar_tags_lamps(-8.6, 0.92, -2.8, 8.2, 0.8, 9.8, -8.4, (0.22, 0.98, 0.92))
  return Figure("race_spoon", m, sk,
                _make_racer_shader((0.08, 0.86, 0.82), (0.86, 0.90, 0.96), (1.0, 0.84, 0.16), (0.34, 1.0, 0.96)),
                _hangar_anims(32.0), tags=tags, lamps=lamps, skin_size=128, radius=10.2, height=4.4)


# ---- 8. FIG_RACE_MOUSE -> HALO (rival: solar-orange & navy shrouded ring-wing racer) ----

def build_race_mouse():
  """Build `race_mouse` (HALO rival): blazing solar-orange & navy shrouded ring-wing turbo racer."""
  sk = _base_skel(-4.6, 4.0)
  m = Mesh()

  m.merge(loft([_chine_ring(*s) for s in [
      (-6.8, 1.5, 0.72, 0.60, 0.0), (-1.2, 1.8, 0.90, 0.72, 0.04),
      ( 3.6, 1.4, 0.72, 0.56, 0.0), ( 8.0, 0.45, 0.28, 0.24, -0.08), (9.4, 0.04, 0.04, 0.04, -0.12),
  ]], cap_start=True, cap_end=True, bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=2.2))
  _add_canopy(m, 5.8, 3.2, 0.2, 0.88, 0.72, 1.62)

  # Iconic wide-span solar-orange RING-WING halo wrapping cleanly around the rear fuselage!
  ring_f, ring_b = [], []
  for k in range(10):
    th = 2.0 * math.pi * k / 10
    ry, rz = 5.4, 2.8
    ring_f.append((-1.4, math.cos(th) * ry, 0.2 + math.sin(th) * rz))
    ring_b.append((-5.0, math.cos(th) * ry, 0.2 + math.sin(th) * rz))
  m.merge(loft([ring_f, ring_b], cap_start=False, cap_end=False, bone="body",
               part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, smooth=True, importance=2.6))
  for sgn, cb in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    wm = quad_strip([(-1.2, sgn * 5.3, 0.2), (-5.0, sgn * 5.3, 0.2)],
                    [(-2.4, sgn * 7.8, 0.5), (-5.2, sgn * 7.8, 0.4)],
                    bone=cb, part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=1.8)
    wm.ensure_outward_from((-3.2, sgn * 6.5, -25.0))
    m.merge(wm)
  _add_open_nozzles(m, -7.4, (0.95, -0.95), 0.0, 0.90, 0.68, 1.4)

  tags, lamps = _hangar_tags_lamps(-7.4, 0.95, -3.8, 7.8, 0.45, 9.4, -7.0, (1.0, 0.56, 0.16))
  return Figure("race_mouse", m, sk,
                _make_racer_shader((1.00, 0.44, 0.08), (0.14, 0.22, 0.44), (0.96, 0.96, 0.98), (1.0, 0.72, 0.28)),
                _hangar_anims(32.0), tags=tags, lamps=lamps, skin_size=128, radius=9.8, height=6.2)
