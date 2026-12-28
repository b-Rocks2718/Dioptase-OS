"""Futuristic colony wingman fighter jets (`wing_a` Magpie & `wing_b` Wren) for SKYFORGE 2.

Relatives of our hero twin-nacelle gull-wing interceptor (`FIG_BIRD`), both paintable for
hangar liveries (`is_paint=True`), with dark obsidian canopies, dark titanium nozzle rings
around glowing blue-white plasma cores, moving control surfaces, muzzle & engine lamps, and
optional `dmg` scorched damage parts:

  `wing_a` (`FIG_WING_A`) MAGPIE: 16.6 m cranked-arrow supersonic delta jet in stark obsidian-
                                  black and pearl-white with yellow wingtip flashes & twin
                                  stealth rectangular nozzles.
  `wing_b` (`FIG_WING_B`) WREN:   15.6 m forward-swept canard interceptor in gleaming metallic
                                  copper and deep colony sky-blue with twin canted V-tails.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_CABIN, LAMP_TAIL,
    loft, revolve, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_PAINT = 1        # repaintable primary hangar livery panels (Magpie: crisp white; Wren: copper)
MAT_DARK = 2         # Magpie: jet obsidian-black; Wren: deep colony sky-cobalt blue
MAT_TRIM = 3         # dark stealth graphite intakes, control surfaces, nozzle rings
MAT_ACCENT = 4       # crisp secondary accent (Magpie: warm yellow tips; Wren: bright pearl-white)
MAT_CANOPY = 5       # dark reflective cockpit glass
MAT_NOZZLE = 6       # permanent glowing blue-white plasma core inside dark nozzle rings
MAT_DMG = 7          # scorched damage patch (`dmg` part, default OFF)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _chine_ring(x, ry, rz_up, rz_dn, zc=0.0):
  """Return an 8-point faceted fighter fuselage cross-section with sharp lateral chines."""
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


def _add_canopy(m, x_f, x_peak, x_b, w_max, z_base, z_top):
  """Sculpt a dark reflective fighter bubble canopy."""
  rings = []
  for x, w, zb, zt in [
      (x_f,                         0.10, z_base + 0.05, z_base + 0.14),
      (x_f * 0.55 + x_peak * 0.45,  w_max * 0.82, z_base, z_top * 0.86),
      (x_peak,                      w_max,        z_base, z_top),
      (x_peak * 0.40 + x_b * 0.60,  w_max * 0.72, z_base + 0.06, z_top * 0.82),
      (x_b,                         0.12, z_base + 0.12, z_base + 0.24),
  ]:
    rings.append([
        (x,  w,        zb),
        (x,  w * 0.65, zb + (zt - zb) * 0.78),
        (x,  0.0,      zt),
        (x, -w * 0.65, zb + (zt - zb) * 0.78),
        (x, -w,        zb),
    ])
  m.merge(loft(rings, cap_start=False, cap_end=False, bone="body",
               part=MAT_CANOPY, flags=TRI_SHINY, smooth=True, importance=2.6))


def _make_jet_shader(scheme):
  """Return a paintable aerospace shader for Magpie (black & white) or Wren (copper & blue)."""
  if scheme == "magpie":
    p_hi, p_lo = np.array([0.96, 0.97, 0.99]), np.array([0.62, 0.68, 0.76])  # stark pearl white (paintable)
    d_hi, d_lo = np.array([0.16, 0.19, 0.25]), np.array([0.05, 0.06, 0.09])  # glossy obsidian black
    a_col = np.array([0.98, 0.84, 0.18])                                      # golden friendly wingtip flash
  else:
    p_hi, p_lo = np.array([0.92, 0.50, 0.22]), np.array([0.56, 0.24, 0.09])  # gleaming burnished copper (paintable)
    d_hi, d_lo = np.array([0.16, 0.48, 0.86]), np.array([0.07, 0.22, 0.48])  # deep colony cobalt blue
    a_col = np.array([0.95, 0.96, 0.98])                                      # crisp aerospace white trim

  def _paint(P, N, part, hidden):
    n = len(P)
    rgb = np.zeros((n, 3), dtype=np.float64)
    shine = np.zeros(n, dtype=np.uint8)
    opaque = np.ones(n, dtype=bool)
    is_paint = np.zeros(n, dtype=bool)

    g = fbm3(P, scale=0.32, octaves=2, seed=29 if scheme == "magpie" else 43)
    up_k = smoothstep(-0.35, 0.70, N[:, 2])
    panel = np.maximum(_falloff(0.05, 0.14, np.abs(np.sin(P[:, 0] * 1.25))),
                       _falloff(0.05, 0.14, np.abs(np.sin(P[:, 1] * 1.15)))) * 0.14

    m_p = part == MAT_PAINT
    if np.any(m_p):
      rgb[m_p] = (p_lo[None, :] * (1.0 - up_k[m_p, None]) + p_hi[None, :] * up_k[m_p, None]) * (1.0 - panel[m_p, None]) * (0.95 + 0.06 * g[m_p, None]) * (1.0 - hidden[m_p, None] * 0.24)
      is_paint[m_p] = True

    m_d = part == MAT_DARK
    if np.any(m_d):
      rgb[m_d] = (d_lo[None, :] * (1.0 - up_k[m_d, None]) + d_hi[None, :] * up_k[m_d, None]) * (1.0 - panel[m_d, None] * 0.7) * (0.94 + 0.08 * g[m_d, None]) * (1.0 - hidden[m_d, None] * 0.22)

    m_t = part == MAT_TRIM
    if np.any(m_t):
      rgb[m_t] = np.array([0.11, 0.13, 0.17])[None, :] * (0.86 + 0.24 * up_k[m_t, None])

    m_a = part == MAT_ACCENT
    if np.any(m_a):
      rgb[m_a] = a_col[None, :] * (0.88 + 0.16 * up_k[m_a, None])

    m_c = part == MAT_CANOPY
    if np.any(m_c):
      crown = smoothstep(0.35, 0.90, N[m_c, 2])
      rgb[m_c] = np.array([0.04, 0.07, 0.14])[None, :] * (1.0 - crown[:, None]) + np.array([0.18, 0.36, 0.56])[None, :] * crown[:, None]
      shine[m_c] = (crown * 10.0).astype(np.uint8)

    m_n = part == MAT_NOZZLE
    if np.any(m_n):
      rgb[m_n] = np.array([0.56, 0.88, 1.00])
      shine[m_n] = 31

    m_dm = part == MAT_DMG
    if np.any(m_dm):
      rgb[m_dm] = np.array([0.10, 0.08, 0.08])[None, :] * (0.80 + 0.32 * g[m_dm, None])

    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return _paint


def _wingman_anims():
  """Exact `FIG_BIRD` animation order (required by `hangar.c` for player-flown LANCER & SHRIKE)."""
  return [
      AnimDef("glide", [{}], ticks=12, loop=True),
      AnimDef("bank_l", [{"body": (-28.0, 0.0, 0.0), "ctrl_l": (0.0, -22.0, 0.0), "ctrl_r": (0.0, 22.0, 0.0)}],
              ticks=12, loop=False),
      AnimDef("bank_r", [{"body": (28.0, 0.0, 0.0), "ctrl_l": (0.0, 22.0, 0.0), "ctrl_r": (0.0, -22.0, 0.0)}],
              ticks=12, loop=False),
      AnimDef("nose_up", [{"body": (0.0, -14.0, 0.0), "ctrl_l": (0.0, -22.0, 0.0), "ctrl_r": (0.0, -22.0, 0.0)}],
              ticks=12, loop=False),
      AnimDef("nose_down", [{"body": (0.0, 16.0, 0.0), "ctrl_l": (0.0, 22.0, 0.0), "ctrl_r": (0.0, 22.0, 0.0)}],
              ticks=12, loop=False),
      AnimDef("roll", [{"body": (k * 45.0, 0.0, 0.0)} for k in range(8)], ticks=4, loop=True),
      AnimDef("breath", [
          {"body": (0.0, -2.5, 0.0), "ctrl_l": (0.0, -8.0, 0.0), "ctrl_r": (0.0, -8.0, 0.0)},
          {"body": (0.0, -4.0, 0.0), "ctrl_l": (0.0, -12.0, 0.0), "ctrl_r": (0.0, -12.0, 0.0)},
      ], ticks=8, loop=True),
  ]


def _add_twin_nozzles(m, x_rear, y_off, z_off, r_out, r_in, length):
  """Add open dark titanium nozzle rings framing permanent glowing blue-white plasma cores."""
  for sgn in (1.0, -1.0):
    cy = sgn * y_off
    m.merge(revolve([(r_out, x_rear), (r_out * 1.08, x_rear + length)], sides=6, axis="x",
                    center=(0.0, cy, z_off), cap_start=False, cap_end=False,
                    bone="body", part=MAT_TRIM, flags=TRI_SHINY, smooth=True))
    rim_o = [(x_rear, cy + math.cos(2.0 * math.pi * k / 6) * r_out, z_off + math.sin(2.0 * math.pi * k / 6) * r_out) for k in range(6)]
    rim_i = [(x_rear + 0.02, cy + math.cos(2.0 * math.pi * k / 6) * r_in, z_off + math.sin(2.0 * math.pi * k / 6) * r_in) for k in range(6)]
    m.merge(loft([rim_o, rim_i], cap_start=False, cap_end=False, bone="body",
                 part=MAT_TRIM, flags=TRI_BOTH | TRI_SHINY, smooth=True))
    nm = Mesh()
    c_in = nm.add_vert((x_rear + 0.02, cy, z_off), bone="body")
    ri = [nm.add_vert((x_rear + 0.04, cy + math.cos(2.0 * math.pi * k / 6) * r_in,
                       z_off + math.sin(2.0 * math.pi * k / 6) * r_in), bone="body") for k in range(6)]
    for k in range(6):
      nm.add_tri(c_in, ri[(k + 1) % 6], ri[k], part=MAT_NOZZLE, flags=TRI_BOTH)
    m.merge(nm)


def _bird_compat_tags_lamps(nozzle_x, nozzle_y, tip_x, half_span, tip_z, nose_x, tail_x, msl_x, msl_y):
  """Exact `FIG_BIRD` tag & lamp indices (0..15 lamps, 16..25 tags) so `hangar.c` flies them identically."""
  tags = [
      TagDef("breath_l", "body", (nozzle_x,  nozzle_y, 0.02), (-1.0, 0.0, 0.0)),
      TagDef("breath_r", "body", (nozzle_x, -nozzle_y, 0.02), (-1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("breath_l", (0.56, 0.88, 1.00), size_m=1.45, kind=LAMP_TAIL, mirrors=True),
      LampDef("breath_r", (0.56, 0.88, 1.00), size_m=1.45, kind=LAMP_TAIL, mirrors=True),
  ]
  for side, sgn in (("l", 1.0), ("r", -1.0)):
    for k in range(7):
      tname = f"pip_{side}{k + 1}"
      tags.append(TagDef(tname, "body", (-1.0 - k * 0.78, sgn * nozzle_y, 0.90), (0.0, sgn * 0.2, 0.98)))
      lamps.append(LampDef(tname, (0.34, 0.92, 1.00), size_m=0.24, kind=LAMP_CABIN, mirrors=False))
  tags.extend([
      TagDef("ribbon", "body", (tail_x, 0.0, 0.10), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "body", (tip_x,  half_span, tip_z), (0.0,  1.0, 0.0)),
      TagDef("tip_r", "body", (tip_x, -half_span, tip_z), (0.0, -1.0, 0.0)),
      TagDef("belly", "body", (0.4, 0.0, -0.82), (0.0, 0.0, -1.0)),
      TagDef("nose", "body", (nose_x, 0.0, -0.16), (1.0, 0.0, 0.0)),
      TagDef("ring", "body", (-1.8, 0.0, 0.95), (0.0, 0.0, 1.0)),
      TagDef("muzzle_l", "body", (msl_x,  msl_y, -0.10), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "body", (msl_x, -msl_y, -0.10), (1.0, 0.0, 0.0)),
      TagDef("engine", "body", (nozzle_x, 0.0, 0.02), (-1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ])
  return tags, lamps


def build_wing_a():
  """Build `wing_a` (`FIG_WING_A` — MAGPIE): 16.6 m black-and-white cranked-arrow delta interceptor."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("ctrl_l", "body", (-5.4, 4.2, 0.02))
  sk.add("ctrl_r", "body", (-5.4, -4.2, 0.02))
  m = Mesh()

  # Sleek supersonic cranked-arrow fuselage (x = -8.0..+10.4 m): stark white nose/flanks, obsidian spine!
  hull_specs = [
      (-8.0, 2.50, 0.66, 0.56,  0.00),
      (-4.2, 2.80, 0.84, 0.68,  0.02),
      ( 0.4, 2.50, 0.92, 0.72,  0.04),
      ( 4.2, 1.52, 0.76, 0.58,  0.00),
      ( 7.6, 0.76, 0.44, 0.36, -0.08),
      (10.4, 0.04, 0.04, 0.04, -0.18),
  ]
  hull = loft([_chine_ring(*s) for s in hull_specs], cap_start=True, cap_end=True,
              bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True, importance=2.6)
  for ti, (a, b, c) in enumerate(hull.tris):
    mid = (hull.verts[a] + hull.verts[b] + hull.verts[c]) / 3.0
    if mid[2] < -0.30 or (mid[0] < 0.8 and abs(mid[1]) < 1.35):
      hull.parts[ti] = MAT_DARK
  m.merge(hull)
  _add_canopy(m, x_f=6.2, x_peak=3.9, x_b=0.8, w_max=0.86, z_base=0.68, z_top=1.52)

  # Cheek intakes + cranked-arrow wings (16.6 m span) + upturned wingtip fins + twin V-tails!
  for sgn, cbone in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    m.merge(wedge((1.6, sgn * 1.80, -0.26), (4.8, 1.05, 0.72), top_scale=(0.80, 0.82),
                  bone="body", part=MAT_DARK, flags=TRI_SHINY, smooth=True))
    wm = Mesh()
    r_le = wm.add_vert(( 3.8, sgn * 1.7,  0.00), bone="body")
    r_te = wm.add_vert((-5.6, sgn * 2.4,  0.00), bone="body")
    k_le = wm.add_vert((-0.4, sgn * 4.5,  0.04), bone="body")
    k_te = wm.add_vert((-5.8, sgn * 4.5,  0.02), bone="body")
    t_le = wm.add_vert((-3.2, sgn * 7.9,  0.12), bone="body")
    t_te = wm.add_vert((-5.8, sgn * 7.9,  0.10), bone="body")
    r_hi = wm.add_vert((-1.2, sgn * 2.2,  0.34), bone="body")
    k_hi = wm.add_vert((-2.8, sgn * 4.5,  0.24), bone="body")
    wm.add_quad(r_le, k_le, k_hi, r_hi, part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.add_quad(r_hi, k_hi, k_te, r_te, part=MAT_DARK,  flags=TRI_SHINY | TRI_BOTH, importance=2.2)
    wm.add_quad(k_le, t_le, t_te, k_te, part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.ensure_outward_from((-2.0, sgn * 4.5, -25.0))
    m.merge(wm)

    # Upturned golden-yellow Magpie wingtip winglets!
    wl = quad_strip([(-3.2, sgn * 7.9, 0.12), (-5.8, sgn * 7.9, 0.10)],
                    [(-4.6, sgn * 8.3, 1.35), (-6.3, sgn * 8.2, 1.15)],
                    bone="body", part=MAT_ACCENT, flags=TRI_SHINY | TRI_BOTH, importance=1.6)
    wl.ensure_outward_from((-4.8, 0.0, 0.4))
    m.merge(wl)

    # Articulated elevons + chin canards + canted twin V-tails!
    am = quad_strip([(-5.6, sgn * 2.6, 0.02), (-5.7, sgn * 6.4, 0.08)],
                    [(-6.8, sgn * 2.6, 0.00), (-6.7, sgn * 6.4, 0.06)],
                    bone=cbone, part=MAT_TRIM, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-6.2, sgn * 4.5, -25.0))
    m.merge(am)
    cm = quad_strip([(5.4, sgn * 1.10, 0.04), (3.8, sgn * 1.35, 0.02)],
                    [(4.2, sgn * 2.90, 0.12), (3.1, sgn * 2.80, 0.10)],
                    bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH)
    cm.ensure_outward_from((4.2, sgn * 2.0, -25.0))
    m.merge(cm)
    m.merge(quad_strip([(-4.2, sgn * 2.05, 0.55), (-7.9, sgn * 2.10, 0.45)],
                       [(-6.4, sgn * 4.45, 2.75), (-8.8, sgn * 4.30, 2.45)],
                       bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH, importance=2.0))

  _add_twin_nozzles(m, x_rear=-8.6, y_off=1.24, z_off=0.02, r_out=0.92, r_in=0.68, length=1.6)
  m.merge(box((-1.5, 4.5, 0.25), (2.4, 2.8, 0.8), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  tags, lamps = _bird_compat_tags_lamps(-8.6, 1.24, -4.5, 8.3, 0.5, 10.4, -8.2, 4.5, 1.8)
  return Figure("wing_a", m, sk, _make_jet_shader("magpie"), _wingman_anims(),
                tags=tags, lamps=lamps, parts=[PartDef("dmg", default_on=False)],
                skin_size=128, radius=10.0, height=4.2)


def build_wing_b():
  """Build `wing_b` (`FIG_WING_B` — WREN): 15.6 m copper-and-blue forward-swept canard interceptor."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("ctrl_l", "body", (-3.2, 4.6, 0.12))
  sk.add("ctrl_r", "body", (-3.2, -4.6, 0.12))
  m = Mesh()

  # Needle forward-swept fuselage (x = -7.6..+10.0 m): gleaming copper nose/wings, deep blue spine!
  hull_specs = [
      (-7.6, 2.35, 0.72, 0.62,  0.00),
      (-4.6, 2.55, 0.88, 0.72,  0.02),
      (-0.6, 2.50, 0.96, 0.78,  0.04),
      ( 3.2, 1.75, 0.86, 0.66,  0.02),
      ( 6.6, 0.96, 0.56, 0.44, -0.06),
      (10.0, 0.05, 0.05, 0.05, -0.16),
  ]
  hull = loft([_chine_ring(*s) for s in hull_specs], cap_start=True, cap_end=True,
              bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True, importance=2.6)
  for ti, (a, b, c) in enumerate(hull.tris):
    mid = (hull.verts[a] + hull.verts[b] + hull.verts[c]) / 3.0
    if mid[2] < -0.32 or (mid[0] < 0.8 and abs(mid[1]) < 1.05):
      hull.parts[ti] = MAT_DARK
    elif 5.4 <= mid[0] <= 7.0 and mid[2] > -0.1:
      hull.parts[ti] = MAT_ACCENT
  m.merge(hull)
  _add_canopy(m, x_f=5.9, x_peak=3.7, x_b=1.0, w_max=0.90, z_base=0.72, z_top=1.66)

  # Side intakes + forward-swept razor wings (15.6 m span) + swept canards + twin canted V-tails!
  for sgn, cbone in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    m.merge(wedge((0.8, sgn * 1.92, -0.22), (4.4, 1.12, 0.78), top_scale=(0.82, 0.85),
                  bone="body", part=MAT_DARK, flags=TRI_SHINY, smooth=True))
    wm = Mesh()
    r_le = wm.add_vert(( 0.8, sgn * 2.1,  0.02), bone="body")
    r_te = wm.add_vert((-5.2, sgn * 2.2,  0.00), bone="body")
    m_le = wm.add_vert(( 0.6, sgn * 4.6,  0.14), bone="body")
    m_te = wm.add_vert((-3.4, sgn * 4.6,  0.10), bone="body")
    o_le = wm.add_vert(( 1.3, sgn * 6.5,  0.20), bone="body")
    o_te = wm.add_vert((-1.7, sgn * 6.5,  0.17), bone="body")
    t_le = wm.add_vert(( 1.6, sgn * 7.8,  0.24), bone="body")
    t_te = wm.add_vert((-0.8, sgn * 7.8,  0.22), bone="body")
    r_hi = wm.add_vert((-1.8, sgn * 2.1,  0.34), bone="body")
    m_hi = wm.add_vert((-1.2, sgn * 4.6,  0.28), bone="body")
    wm.add_quad(r_le, m_le, m_hi, r_hi, part=MAT_DARK,   flags=TRI_SHINY | TRI_BOTH, importance=2.2)
    wm.add_quad(r_hi, m_hi, m_te, r_te, part=MAT_PAINT,  flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.add_quad(m_le, o_le, o_te, m_te, part=MAT_PAINT,  flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.add_quad(o_le, t_le, t_te, o_te, part=MAT_ACCENT, flags=TRI_SHINY | TRI_BOTH, importance=2.0)
    wm.ensure_outward_from((0.0, sgn * 4.5, -25.0))
    m.merge(wm)

    am = quad_strip([(-3.4, sgn * 2.6, 0.08), (-3.0, sgn * 6.0, 0.16)],
                    [(-4.6, sgn * 2.6, 0.06), (-4.0, sgn * 6.0, 0.14)],
                    bone=cbone, part=MAT_TRIM, flags=TRI_SHINY | TRI_BOTH)
    am.ensure_outward_from((-3.8, sgn * 4.2, -25.0))
    m.merge(am)

    cm = quad_strip([(4.6, sgn * 1.30, 0.10), (2.4, sgn * 1.45, 0.08)],
                    [(3.2, sgn * 3.50, 0.28), (1.9, sgn * 3.40, 0.24)],
                    bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH)
    cm.ensure_outward_from((3.2, sgn * 2.4, -25.0))
    m.merge(cm)

    m.merge(quad_strip([(-3.6, sgn * 1.75, 0.65), (-7.5, sgn * 1.85, 0.52)],
                       [(-5.8, sgn * 3.55, 3.05), (-8.2, sgn * 3.45, 2.75)],
                       bone="body", part=MAT_DARK, flags=TRI_SHINY | TRI_BOTH, importance=2.0))
    m.merge(quad_strip([(-5.8, sgn * 3.55, 3.05), (-8.2, sgn * 3.45, 2.75)],
                       [(-6.4, sgn * 3.95, 3.55), (-8.4, sgn * 3.85, 3.30)],
                       bone="body", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=1.4))

  _add_twin_nozzles(m, x_rear=-8.3, y_off=1.08, z_off=0.02, r_out=0.88, r_in=0.66, length=1.6)
  m.merge(box((0.2, -4.5, 0.25), (2.4, 2.8, 0.8), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  tags, lamps = _bird_compat_tags_lamps(-8.3, 1.08, 0.4, 7.8, 0.23, 10.0, -7.8, 4.2, 1.9)
  return Figure("wing_b", m, sk, _make_jet_shader("wren"), _wingman_anims(),
                tags=tags, lamps=lamps, parts=[PartDef("dmg", default_on=False)],
                skin_size=128, radius=9.5, height=4.4)
