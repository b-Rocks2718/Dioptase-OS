"""Sculpt and animate `bird` (`FIG_BIRD`): the player's twin-nacelle gull-wing interceptor.

Original Dioptase colony starfighter (16.0 m wingspan, 19.0 m long, origin at middle (0, 0, 0),
nose +x, left +y, up +z). Features a needle nose, dark faceted canopy, swept forward canards,
two wide-set side turbine nacelles with dark titanium nozzle rings and permanent glowing
blue-white plasma cores, cranked gull-delta wings with bold upper-wing orange slashes, a dark
graphite dorsal deck with a crisp orange colony chevron emblem between the nacelles, moving
control surfaces across banking and pitch poses, cyan spine energy pips, a belly emerald
dioptase Skyforge crystal emitter, and toggleable underwing missiles (`msl_l`, `msl_r`).

Preserves all legacy `FIG_BIRD` animations, tags (`breath_l`/`breath_r` at twin nozzle centres,
`pip_l1..r7` along twin nacelle spines, `ribbon`, `tip_l`, `tip_r`, `belly`, `nose`, `ring`),
lamps, and optional part bit positions while adding war tags (`muzzle_l`, `muzzle_r`, `engine`,
`center`) and paintable accent panels (`is_paint=True`) for hangar liveries.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_CABIN, LAMP_TAIL,
    loft, revolve, rod, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_WHITE = 1        # pearl-white aerospace composite fuselage & wings
MAT_GRAPHITE = 2     # dark satin graphite dorsal deck, belly, nacelles, tail fins
MAT_ORANGE = 3       # paintable high-vis international orange markings & wing slashes (is_paint)
MAT_CANOPY = 4       # dark obsidian reflective cockpit glass
MAT_NOZZLE_IN = 5    # permanent self-luminous blue-white plasma core (visible even without boost)
MAT_NOZZLE_OUT = 6   # dark gunmetal titanium outer nozzle ring shrouds
MAT_PIP = 7          # cyan energy cells along twin nacelle spines
MAT_CORE = 8         # emerald dioptase Skyforge crystal emitter under belly
MAT_MSL = 9          # underwing interceptor missiles
MAT_FINS = 10        # translucent cyan energy vanes (`fins` / `glass` legacy parts)
MAT_DECK = 11        # dark graphite mid-deck between nacelles with panel seams & orange chevron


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


def _paint_bird(P, N, part, hidden):
  """Hard-panel aerospace shader: pearl white, graphite deck w/ chevron emblem, paintable orange, glowing nozzles."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)
  is_paint = np.zeros(n, dtype=bool)

  g = fbm3(P, scale=0.32, octaves=2, seed=19)
  up_k = smoothstep(-0.35, 0.70, N[:, 2])
  sx = _falloff(0.05, 0.14, np.abs(np.sin(P[:, 0] * 1.25)))
  sy = _falloff(0.05, 0.14, np.abs(np.sin(P[:, 1] * 1.15)))
  panel = np.maximum(sx, sy) * 0.15

  # 1. Aerospace pearl white.
  m_w = part == MAT_WHITE
  if np.any(m_w):
    w_hi = np.array([0.96, 0.97, 0.99])
    w_lo = np.array([0.56, 0.62, 0.72])
    col = w_lo[None, :] * (1.0 - up_k[m_w, None]) + w_hi[None, :] * up_k[m_w, None]
    rgb[m_w] = col * (1.0 - panel[m_w, None]) * (0.95 + 0.06 * g[m_w, None]) * (1.0 - hidden[m_w, None] * 0.24)

  # 2. Dark satin stealth graphite.
  m_g = part == MAT_GRAPHITE
  if np.any(m_g):
    g_hi = np.array([0.27, 0.30, 0.36])
    g_lo = np.array([0.10, 0.12, 0.16])
    col = g_lo[None, :] * (1.0 - up_k[m_g, None]) + g_hi[None, :] * up_k[m_g, None]
    rgb[m_g] = col * (1.0 - panel[m_g, None] * 0.65) * (0.94 + 0.08 * g[m_g, None]) * (1.0 - hidden[m_g, None] * 0.22)

  # 3. Paintable international safety orange (default livery accent; hangar repaints cleanly!).
  m_o = part == MAT_ORANGE
  if np.any(m_o):
    o_hi = np.array([1.00, 0.44, 0.08])
    o_lo = np.array([0.72, 0.24, 0.05])
    rgb[m_o] = (o_lo[None, :] * (1.0 - up_k[m_o, None]) + o_hi[None, :] * up_k[m_o, None]) * (1.0 - hidden[m_o, None] * 0.18)
    is_paint[m_o] = True

  # 4. Dark obsidian reflective canopy glass.
  m_c = part == MAT_CANOPY
  if np.any(m_c):
    crown = smoothstep(0.35, 0.90, N[m_c, 2])
    rgb[m_c] = np.array([0.04, 0.07, 0.14])[None, :] * (1.0 - crown[:, None]) + np.array([0.18, 0.36, 0.56])[None, :] * crown[:, None]
    shine[m_c] = (crown * 10.0).astype(np.uint8)

  # 5. Twin plasma nozzle cores: blazing bright blue-white even at cruise without boost!
  m_ni = part == MAT_NOZZLE_IN
  if np.any(m_ni):
    pni = P[m_ni]
    # Bright white-hot core center fading into vivid electric cyan-blue rim!
    rc = np.hypot(np.abs(pni[:, 1]) - 1.95, pni[:, 2] + 0.02) / 0.86
    hot = _falloff(0.35, 0.82, rc)
    rgb[m_ni] = np.array([0.36, 0.78, 1.00])[None, :] * (1.0 - hot[:, None]) + np.array([0.94, 0.98, 1.00])[None, :] * hot[:, None]
    shine[m_ni] = 31

  # 6. Bold dark titanium nozzle ring shrouds (high-contrast dark ring framing the glowing core).
  m_no = part == MAT_NOZZLE_OUT
  if np.any(m_no):
    rgb[m_no] = np.array([0.09, 0.11, 0.15])[None, :] * (0.86 + 0.24 * up_k[m_no, None])

  # 7. Glowing cyan energy pips.
  m_pp = part == MAT_PIP
  if np.any(m_pp):
    rgb[m_pp] = np.array([0.34, 0.92, 1.00])
    shine[m_pp] = 18

  # 8. Deep emerald dioptase Skyforge crystal emitter under belly.
  m_co = part == MAT_CORE
  if np.any(m_co):
    rgb[m_co] = np.array([0.16, 0.94, 0.56])
    shine[m_co] = 24

  # 9. Underwing missiles.
  m_ms = part == MAT_MSL
  if np.any(m_ms):
    is_nose = smoothstep(0.3, 0.9, P[m_ms, 0] + 1.4)
    rgb[m_ms] = np.array([0.92, 0.94, 0.96])[None, :] * (1.0 - is_nose[:, None]) + np.array([1.0, 0.42, 0.08])[None, :] * is_nose[:, None]

  # 10. Translucent cyan energy vanes (`fins` / `glass`).
  m_fn = part == MAT_FINS
  if np.any(m_fn):
    rgb[m_fn] = np.array([0.32, 0.92, 0.98])
    shine[m_fn] = 16

  # 11. Dark graphite dorsal deck between the nacelles with crisp light panel lines & colony chevron!
  m_dk = part == MAT_DECK
  if np.any(m_dk):
    pd = P[m_dk]
    base = np.array([0.20, 0.23, 0.30])[None, :] * (0.90 + 0.16 * up_k[m_dk, None])
    # Crisp light silver-white longitudinal & transverse dorsal spine panel lines!
    pline_y = _falloff(0.06, 0.14, np.abs(pd[:, 1]))
    pline_x = _falloff(0.10, 0.22, np.abs(pd[:, 0] + 3.8))
    pline = np.maximum(pline_y * 0.75, pline_x * 0.85)
    base = base * (1.0 - pline[:, None]) + np.array([0.62, 0.68, 0.76])[None, :] * pline[:, None]
    # Crisp forward-pointing orange colony chevron emblem centered at x = -2.2 m on the dorsal deck!
    chev_d = np.abs((pd[:, 0] + 2.2) + np.abs(pd[:, 1]) * 1.15)
    in_chev = _falloff(0.24, 0.38, chev_d) * _falloff(0.75, 0.95, np.abs(pd[:, 1])) * smoothstep(0.25, 0.55, N[m_dk, 2])
    rgb[m_dk] = base * (1.0 - in_chev[:, None]) + np.array([1.00, 0.46, 0.10])[None, :] * in_chev[:, None]
    is_paint[m_dk] = in_chev > 0.5

  return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint


def build():
  """Construct the hero `bird` (`FIG_BIRD`) twin-nacelle gull-wing interceptor."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("canard_l", "body", (4.0, 1.10, 0.25))
  sk.add("canard_r", "body", (4.0, -1.10, 0.25))
  sk.add("ctrl_l", "body", (-4.8, 5.0, 0.35))
  sk.add("ctrl_r", "body", (-4.8, -5.0, 0.35))
  m = Mesh()

  # Central needle fuselage pod (x = -6.6..+10.0 m): pearl-white nose, dark graphite belly,
  # and dark graphite dorsal spine deck (`MAT_DECK`) with panel seams & orange chevron between nacelles!
  hull_specs = [
      (-6.6, 1.28, 0.66, 0.56,  0.08),
      (-2.2, 1.52, 0.86, 0.72,  0.10),
      ( 2.4, 1.38, 0.84, 0.66,  0.06),
      ( 6.4, 0.82, 0.52, 0.42, -0.04),
      ( 9.0, 0.30, 0.22, 0.18, -0.14),
      (10.0, 0.04, 0.04, 0.04, -0.18),
  ]
  hull = loft([_chine_ring(*s) for s in hull_specs], cap_start=True, cap_end=True,
              bone="body", part=MAT_WHITE, flags=TRI_SHINY, smooth=True, importance=2.8)
  for ti, (a, b, c) in enumerate(hull.tris):
    mid = (hull.verts[a] + hull.verts[b] + hull.verts[c]) / 3.0
    if mid[2] < -0.35:
      hull.parts[ti] = MAT_GRAPHITE
    elif mid[0] < 0.8 and mid[2] >= -0.35:
      hull.parts[ti] = MAT_DECK         # darker graphite back deck + panel line + chevron emblem!
      hull.importance[ti] = 3.2
    elif 6.0 <= mid[0] <= 7.6 and mid[2] > -0.1:
      hull.parts[ti] = MAT_ORANGE       # bold nose collar accent
  m.merge(hull)

  # Dark faceted teardrop fighter canopy (+0.8..+5.8 m, 4 stations -> lean tris).
  can_rings = []
  for x, w, zb, zt in [
      (5.8, 0.10, 0.77, 0.86),
      (3.9, 0.90, 0.72, 1.72),
      (2.1, 0.68, 0.78, 1.50),
      (0.8, 0.12, 0.84, 0.96),
  ]:
    can_rings.append([
        (x,  w,        zb),
        (x,  w * 0.65, zb + (zt - zb) * 0.78),
        (x,  0.0,      zt),
        (x, -w * 0.65, zb + (zt - zb) * 0.78),
        (x, -w,        zb),
    ])
  m.merge(loft(can_rings, cap_start=False, cap_end=False, bone="body",
               part=MAT_CANOPY, flags=TRI_SHINY, smooth=True, importance=2.8))

  # Twin sculpted side turbine nacelles (y = +/-1.95 m, x = -7.4..+2.8 m) + cranked gull-delta wings!
  for sgn, cbone in ((1.0, "ctrl_l"), (-1.0, "ctrl_r")):
    nac_specs = [
        (-7.4, 0.98, 0.88, 0.80, -0.02),
        (-2.8, 1.14, 0.96, 0.84,  0.00),
        ( 1.2, 1.04, 0.84, 0.74, -0.02),
        ( 2.8, 0.86, 0.68, 0.62, -0.06),
    ]
    nac_rings = [[(px, py + sgn * 1.95, pz) for (px, py, pz) in _chine_ring(*s)] for s in nac_specs]
    nac = loft(nac_rings, cap_start=False, cap_end=True, bone="body",
               part=MAT_GRAPHITE, flags=TRI_SHINY, smooth=True, importance=2.4)
    for ti, (a, b, c) in enumerate(nac.tris):
      mid = (nac.verts[a] + nac.verts[b] + nac.verts[c]) / 3.0
      if 0.9 <= mid[0] <= 2.3 and mid[2] > -0.2:
        nac.parts[ti] = MAT_ORANGE
      elif mid[2] > 0.45 and -5.6 <= mid[0] < 0.9:
        nac.parts[ti] = MAT_WHITE
    m.merge(nac)

    # Cranked gull-delta wings (16.0 m span) with bold upper-wing orange racing slash!
    wm = Mesh()
    r_le = wm.add_vert(( 1.6, sgn * 2.6,  0.04), bone="body")
    r_te = wm.add_vert((-5.2, sgn * 2.6, -0.02), bone="body")
    e_le = wm.add_vert((-0.4, sgn * 4.8,  0.76), bone="body")
    e_te = wm.add_vert((-5.2, sgn * 4.8,  0.68), bone="body")
    o_le = wm.add_vert((-1.8, sgn * 6.5,  0.40), bone="body")
    o_te = wm.add_vert((-5.4, sgn * 6.5,  0.34), bone="body")
    t_le = wm.add_vert((-3.0, sgn * 8.0,  0.06), bone="body")
    t_te = wm.add_vert((-5.6, sgn * 8.0,  0.02), bone="body")
    r_hi = wm.add_vert((-1.6, sgn * 2.6,  0.34), bone="body")
    e_hi = wm.add_vert((-2.6, sgn * 4.8,  0.96), bone="body")
    # Prominent diagonal orange wing-leading panel on upper inner blade + bold orange outer tips!
    wm.add_quad(r_le, e_le, e_hi, r_hi, part=MAT_ORANGE, flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.add_quad(r_hi, e_hi, e_te, r_te, part=MAT_WHITE,  flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.add_quad(e_le, o_le, o_te, e_te, part=MAT_WHITE,  flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    wm.add_quad(o_le, t_le, t_te, o_te, part=MAT_ORANGE, flags=TRI_SHINY | TRI_BOTH, importance=2.2)
    wm.ensure_outward_from((-2.5, sgn * 5.2, -25.0))
    m.merge(wm)

    # Moving trailing-edge elevons.
    am = quad_strip(
        [(-5.2, sgn * 3.0, 0.22), (-5.4, sgn * 6.8, 0.34)],
        [(-6.4, sgn * 3.0, 0.20), (-6.4, sgn * 6.8, 0.32)],
        bone=cbone, part=MAT_GRAPHITE, flags=TRI_SHINY | TRI_BOTH, importance=1.2,
    )
    am.ensure_outward_from((-5.8, sgn * 5.0, -25.0))
    m.merge(am)

    # Swept forward canards.
    cb = "canard_l" if sgn > 0 else "canard_r"
    cm = quad_strip(
        [(5.0, sgn * 1.05, 0.24), (2.8, sgn * 1.20, 0.22)],
        [(3.2, sgn * 3.35, 0.44), (2.0, sgn * 3.25, 0.40)],
        bone=cb, part=MAT_WHITE, flags=TRI_SHINY | TRI_BOTH, importance=1.6,
    )
    cm.ensure_outward_from((3.2, sgn * 2.2, -25.0))
    m.merge(cm)

    # Tall canted twin tail fins rising directly off the nacelles with bold orange tips.
    m.merge(quad_strip(
        [(-3.2, sgn * 1.95, 0.86), (-7.4, sgn * 1.95, 0.78)],
        [(-5.6, sgn * 2.85, 3.45), (-8.2, sgn * 2.80, 3.15)],
        bone="body", part=MAT_GRAPHITE, flags=TRI_SHINY | TRI_BOTH, importance=2.2,
    ))
    m.merge(quad_strip(
        [(-5.6, sgn * 2.85, 3.45), (-8.2, sgn * 2.80, 3.15)],
        [(-6.1, sgn * 3.05, 3.92), (-8.4, sgn * 3.00, 3.68)],
        bone="body", part=MAT_ORANGE, flags=TRI_SHINY | TRI_BOTH, importance=1.6,
    ))

    # Wide-set circular nozzles: bold dark titanium outer lip ring + permanent glowing blue-white plasma core!
    cy = sgn * 1.95
    m.merge(revolve([(1.06, -8.46), (1.14, -7.25)], sides=6, axis="x",
                    center=(0.0, cy, -0.02), cap_start=False, cap_end=False, bone="body",
                    part=MAT_NOZZLE_OUT, flags=TRI_SHINY, smooth=True, importance=2.4))
    # Rear dark bevel face ring framing the glowing core so the dark ring reads sharply from behind at 40 m!
    rim_out = [(-8.46, cy + math.cos(2.0 * math.pi * k / 6) * 1.06, -0.02 + math.sin(2.0 * math.pi * k / 6) * 1.06) for k in range(6)]
    rim_in = [(-8.43, cy + math.cos(2.0 * math.pi * k / 6) * 0.72, -0.02 + math.sin(2.0 * math.pi * k / 6) * 0.72) for k in range(6)]
    m.merge(loft([rim_out, rim_in], cap_start=False, cap_end=False, bone="body",
                 part=MAT_NOZZLE_OUT, flags=TRI_BOTH | TRI_SHINY, smooth=True, importance=2.4))
    # Recessed permanent glowing blue-white core disc (glows vividly even at cruise without boost,
    # framed sharply by the dark titanium outer lip ring; boost lamp adds extra bloom on top!).
    nm = Mesh()
    c_in = nm.add_vert((-8.44, cy, -0.02), bone="body")
    ri = [nm.add_vert((-8.42, cy + math.cos(2.0 * math.pi * k / 6) * 0.73,
                       -0.02 + math.sin(2.0 * math.pi * k / 6) * 0.73), bone="body") for k in range(6)]
    for k in range(6):
      nm.add_tri(c_in, ri[(k + 1) % 6], ri[k], part=MAT_NOZZLE_IN,
                 flags=TRI_BOTH, importance=2.6)
    m.merge(nm)

  # Emerald dioptase Skyforge crystal emitter under belly + underwing missiles + lean legacy parts.
  m.merge(wedge((0.4, 0.0, -0.82), (3.4, 1.35, 0.42), top_scale=(0.55, 0.55),
                bone="body", part=MAT_CORE, flags=TRI_SHINY, smooth=True, importance=1.2))
  for sy, vis_name in ((4.4, "msl_l"), (-4.4, "msl_r")):
    m.merge(rod((-2.9, sy, 0.25), (0.1, sy, 0.25), r0=0.18, r1=0.06, sides=4,
                bone="body", part=MAT_MSL, flags=TRI_SHINY, smooth=True, vis=vis_name))
  for pname, sc in (("belly_1", 0.5), ("belly_2", 0.85), ("belly_3", 1.25)):
    m.merge(quad_strip(
        [(1.8, -0.7 * sc, -1.05 - 0.15 * sc), (-0.8, -0.7 * sc, -1.05 - 0.15 * sc)],
        [(1.8,  0.7 * sc, -1.05 - 0.15 * sc), (-0.8,  0.7 * sc, -1.05 - 0.15 * sc)],
        bone="body", part=MAT_CORE, flags=TRI_BOTH, vis=pname))
  for sgn in (1.0, -1.0):
    m.merge(quad_strip([(-2.8, sgn * 6.4, 0.2), (-4.6, sgn * 7.2, 0.1)],
                       [(-4.2, sgn * 7.4, 1.1), (-5.8, sgn * 7.6, 0.8)],
                       bone="body", part=MAT_FINS, flags=TRI_GLASS | TRI_BOTH, vis="fins"))
  m.merge(quad_strip([(6.2, -0.45, -0.82), (5.0, -0.45, -0.82)],
                     [(6.2,  0.45, -0.82), (5.0,  0.45, -0.82)],
                     bone="body", part=MAT_FINS, flags=TRI_GLASS | TRI_BOTH, vis="glass"))

  # 7 flush cyan spine energy pips on each nacelle top.
  pip_pts = [(-0.8 - k * 0.85, 1.95, 0.98 - k * 0.02) for k in range(7)]
  for side, sgn in (("l", 1.0), ("r", -1.0)):
    for k, (x, y, z) in enumerate(pip_pts, start=1):
      cy = sgn * y
      pm = Mesh()
      v0 = pm.add_vert((x + 0.20, cy, z), bone="body")
      v1 = pm.add_vert((x, cy + 0.14, z + 0.02), bone="body")
      v2 = pm.add_vert((x - 0.20, cy, z), bone="body")
      v3 = pm.add_vert((x, cy - 0.14, z + 0.02), bone="body")
      pm.add_quad(v0, v1, v2, v3, part=MAT_PIP, flags=TRI_SHINY, importance=0.4, lamp=f"pip_{side}{k}")
      pm.ensure_outward_from((x, cy, z - 2.0))
      m.merge(pm)

  # Exact `FIG_BIRD` animations with real moving ailerons/elevons and canards.
  anims = [
      AnimDef("glide", [{}], ticks=12, loop=True),
      AnimDef("bank_l", [{"body": (-26.0, 0.0, 0.0), "ctrl_l": (0.0, -24.0, 0.0), "ctrl_r": (0.0, 24.0, 0.0),
                          "canard_l": (0.0, 12.0, 0.0), "canard_r": (0.0, -12.0, 0.0)}], ticks=12, loop=False),
      AnimDef("bank_r", [{"body": (26.0, 0.0, 0.0), "ctrl_l": (0.0, 24.0, 0.0), "ctrl_r": (0.0, -24.0, 0.0),
                          "canard_l": (0.0, -12.0, 0.0), "canard_r": (0.0, 12.0, 0.0)}], ticks=12, loop=False),
      AnimDef("nose_up", [{"body": (0.0, -14.0, 0.0), "ctrl_l": (0.0, -22.0, 0.0), "ctrl_r": (0.0, -22.0, 0.0),
                           "canard_l": (0.0, 18.0, 0.0), "canard_r": (0.0, 18.0, 0.0)}], ticks=12, loop=False),
      AnimDef("nose_down", [{"body": (0.0, 16.0, 0.0), "ctrl_l": (0.0, 22.0, 0.0), "ctrl_r": (0.0, 22.0, 0.0),
                             "canard_l": (0.0, -18.0, 0.0), "canard_r": (0.0, -18.0, 0.0)}], ticks=12, loop=False),
      AnimDef("roll", [{"body": (k * 45.0, 0.0, 0.0)} for k in range(8)], ticks=4, loop=True),
      AnimDef("breath", [
          {"body": (0.0, -2.5, 0.0), "ctrl_l": (0.0, -8.0, 0.0), "ctrl_r": (0.0, -8.0, 0.0)},
          {"body": (0.0, -4.0, 0.0), "ctrl_l": (0.0, -12.0, 0.0), "ctrl_r": (0.0, -12.0, 0.0)},
      ], ticks=8, loop=True),
  ]

  # Lamps 0..15 & tags 0..21 preserve exact legacy `FIG_BIRD` indices; new war tags appended!
  tags = [
      TagDef("breath_l", "body", (-8.45,  1.95, -0.02), (-1.0, 0.0, 0.0)),
      TagDef("breath_r", "body", (-8.45, -1.95, -0.02), (-1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("breath_l", (0.56, 0.88, 1.00), size_m=1.55, kind=LAMP_TAIL, mirrors=True),
      LampDef("breath_r", (0.56, 0.88, 1.00), size_m=1.55, kind=LAMP_TAIL, mirrors=True),
  ]
  for side, sgn in (("l", 1.0), ("r", -1.0)):
    for k, (x, y, z) in enumerate(pip_pts, start=1):
      tname = f"pip_{side}{k}"
      tags.append(TagDef(tname, "body", (x, sgn * y, z + 0.05), (0.0, sgn * 0.2, 0.98)))
      lamps.append(LampDef(tname, (0.34, 0.92, 1.00), size_m=0.26, kind=LAMP_CABIN, mirrors=False))

  tags.extend([
      TagDef("ribbon", "body", (-7.0, 0.0, 0.10), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "body", (-4.3,  8.0, 0.04), (0.0,  1.0, 0.0)),
      TagDef("tip_r", "body", (-4.3, -8.0, 0.04), (0.0, -1.0, 0.0)),
      TagDef("belly", "body", (0.4, 0.0, -0.90), (0.0, 0.0, -1.0)),
      TagDef("nose", "body", (10.0, 0.0, -0.18), (1.0, 0.0, 0.0)),
      TagDef("ring", "body", (-2.2, 0.0, 0.95), (0.0, 0.0, 1.0)),
      TagDef("muzzle_l", "body", (3.6,  1.95, -0.06), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "body", (3.6, -1.95, -0.06), (1.0, 0.0, 0.0)),
      TagDef("engine", "body", (-8.45, 0.0, -0.02), (-1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ])
  parts = [
      PartDef("belly_1", default_on=False),
      PartDef("belly_2", default_on=False),
      PartDef("belly_3", default_on=False),
      PartDef("fins", default_on=False),
      PartDef("glass", default_on=False),
      PartDef("msl_l", default_on=True),
      PartDef("msl_r", default_on=True),
  ]

  return Figure("bird", m, sk, _paint_bird, anims, tags=tags, lamps=lamps,
                parts=parts, skin_size=128, radius=9.8, height=4.8)
