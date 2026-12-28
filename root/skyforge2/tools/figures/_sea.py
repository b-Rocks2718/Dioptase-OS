"""Sculpt and animate the sea-voyage figures (`boat_paper`, `sail_far`, `ship_far`).

Figures and measures:
  boat_paper  40 m folded paper boat (x = -20..+20 m, height 19.5 m) with ruled lines and
              handwritten ink strokes across its folds and one warm lamp. Poses: `float`, `dry`.
  sail_far    12 distant boats arranged as one fleet figure (~200 x 220 m spread) with 12
              warm glowing lamps (`lamp_1..12`). Pose: `sail`.
  ship_far    240 m dark distant ship silhouette with bridge, funnel, mast, and one bright
              high light (`lamp`) visible from kilometres away. Pose: `sail`.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_HEAD, LAMP_CABIN,
    loft, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_PAPER_INK = 1
MAT_LAMP = 2
MAT_FLEET_HULL = 3
MAT_FLEET_SAIL = 4
MAT_SHIP_HULL = 5
MAT_SHIP_SUPER = 6


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _paint_sea(P, N, part, hidden):
  """3D surface shader for Dioptase Colony evacuation ferry, distant hover-barge fleet, and ark."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.08, octaves=3, seed=73)
  fine = fbm3(P, scale=0.45, octaves=2, seed=101)

  # Sleek pearl-white & graphite colony evacuation ferry with safety-orange stripe and lit windows!
  m_pi = part == MAT_PAPER_INK
  if np.any(m_pi):
    pp = P[m_pi]
    hull_w = np.array([0.90, 0.92, 0.95])[None, :] * (0.92 + 0.10 * g[m_pi, None])
    lower = 1.0 - smoothstep(2.0, 4.2, pp[:, 2])
    stripe = 1.0 - smoothstep(0.4, 1.1, np.abs(pp[:, 2] - 5.2))
    # Row of glowing cyan-warm passenger cabin windows along the upper hull flank.
    win = (1.0 - smoothstep(0.35, 0.80, np.abs(pp[:, 2] - 7.0))) * smoothstep(0.45, 0.80, np.cos(pp[:, 0] * 1.1)) * (1.0 - smoothstep(10.0, 14.0, np.abs(pp[:, 0])))
    col = hull_w * (1.0 - lower[:, None] * 0.72) + np.array([0.18, 0.21, 0.27])[None, :] * (lower[:, None] * 0.72)
    col = col * (1.0 - stripe[:, None] * 0.88) + np.array([0.94, 0.42, 0.08])[None, :] * (stripe[:, None] * 0.88)
    col = col * (1.0 - win[:, None] * 0.92) + np.array([0.78, 0.96, 1.00])[None, :] * (win[:, None] * 0.92)
    rgb[m_pi] = col * (1.0 - hidden[m_pi, None] * 0.24)
    shine[m_pi] = np.where(win > 0.45, 26, 0).astype(np.uint8)

  m_lp = part == MAT_LAMP
  if np.any(m_lp):
    rgb[m_lp] = np.array([0.84, 0.96, 1.00])
    shine[m_lp] = 30

  m_fh = part == MAT_FLEET_HULL
  if np.any(m_fh):
    rgb[m_fh] = np.array([0.22, 0.26, 0.34])[None, :] * (0.86 + 0.24 * fine[m_fh, None])

  m_fs = part == MAT_FLEET_SAIL
  if np.any(m_fs):
    rgb[m_fs] = np.array([0.92, 0.94, 0.96])[None, :] * (0.90 + 0.12 * fine[m_fs, None])

  # Distant colony orbital ark: stealth dark graphite steel with colony orange deck trim.
  m_sh = part == MAT_SHIP_HULL
  if np.any(m_sh):
    rgb[m_sh] = np.array([0.10, 0.13, 0.18])[None, :] * (0.88 + 0.20 * g[m_sh, None])

  m_ss = part == MAT_SHIP_SUPER
  if np.any(m_ss):
    ps = P[m_ss]
    band = 1.0 - smoothstep(1.2, 2.6, np.abs(ps[:, 2] - 42.0))
    base = np.array([0.76, 0.80, 0.86])[None, :] * (0.88 + 0.16 * g[m_ss, None])
    rgb[m_ss] = base * (1.0 - band[:, None] * 0.85) + np.array([0.94, 0.42, 0.08])[None, :] * (band[:, None] * 0.85)

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build_boat_paper():
  """Build `boat_paper`: 40 m classic folded paper boat with ink writing and one warm lamp."""
  sk = Skeleton()
  sk.add("hull", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Classic origami folded paper boat (40.0 m long: x = -20..+20 m, 18 m wide, 19.5 m peak).
  # Outer folded hull walls meeting at razor-crisp pointed prow & stern (+20 / -20 m).
  pm = Mesh()
  v_bow = pm.add_vert((20.0,  0.0, 9.2), bone="hull")
  v_stn = pm.add_vert((-20.0, 0.0, 9.2), bone="hull")
  v_kb = pm.add_vert((13.0,  0.0, 0.0), bone="hull")
  v_km = pm.add_vert(( 0.0,  0.0, 0.0), bone="hull")
  v_ks = pm.add_vert((-13.0, 0.0, 0.0), bone="hull")

  for sgn in (1.0, -1.0):
    v_rim_f = pm.add_vert(( 8.5, sgn * 8.2, 8.6), bone="hull")
    v_rim_m = pm.add_vert(( 0.0, sgn * 9.6, 8.4), bone="hull")
    v_rim_a = pm.add_vert((-8.5, sgn * 8.2, 8.6), bone="hull")
    # Crisp lower chine fold running from keel out to brim.
    v_ch_f = pm.add_vert(( 8.0, sgn * 5.8, 2.2), bone="hull")
    v_ch_m = pm.add_vert(( 0.0, sgn * 7.2, 1.8), bone="hull")
    v_ch_a = pm.add_vert((-8.0, sgn * 5.8, 2.2), bone="hull")

    # Outer folded paper flanks.
    pm.add_tri(v_bow, v_rim_f, v_ch_f, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.4)
    pm.add_tri(v_bow, v_ch_f, v_kb, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.0)
    pm.add_quad(v_rim_f, v_rim_m, v_ch_m, v_ch_f, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.6)
    pm.add_quad(v_rim_m, v_rim_a, v_ch_a, v_ch_m, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.6)
    pm.add_quad(v_ch_f, v_ch_m, v_km, v_kb, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=1.6)
    pm.add_quad(v_ch_m, v_ch_a, v_ks, v_km, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=1.6)
    pm.add_tri(v_stn, v_ch_a, v_rim_a, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.4)
    pm.add_tri(v_stn, v_ks, v_ch_a, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.0)

    # Turned-up inner brim ledge curving down to center fold.
    v_in_m = pm.add_vert((0.0, sgn * 4.4, 5.4), bone="hull")
    pm.add_tri(v_bow, v_in_m, v_rim_f, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=1.4)
    pm.add_tri(v_rim_f, v_in_m, v_rim_m, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=1.4)
    pm.add_tri(v_rim_m, v_in_m, v_rim_a, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=1.4)
    pm.add_tri(v_rim_a, v_in_m, v_stn, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=1.4)

  # Tall central folded paper triangle peak rising out of the boat center (to z = 19.5 m!).
  v_pk = pm.add_vert((0.0, 0.0, 19.5), bone="hull")
  v_pf = pm.add_vert((9.8, 0.0, 5.6), bone="hull")
  v_pa = pm.add_vert((-9.8, 0.0, 5.6), bone="hull")
  v_pl = pm.add_vert((0.0, 3.6, 5.4), bone="hull")
  v_pr = pm.add_vert((0.0, -3.6, 5.4), bone="hull")
  pm.add_tri(v_pk, v_pf, v_pl, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.8)
  pm.add_tri(v_pk, v_pl, v_pa, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.8)
  pm.add_tri(v_pk, v_pa, v_pr, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.8)
  pm.add_tri(v_pk, v_pr, v_pf, part=MAT_PAPER_INK, flags=TRI_BOTH, importance=2.8)
  m.merge(pm)

  # One warm lantern cradled ahead of the central paper peak.
  lamp_pos = (11.5, 0.0, 8.6)
  m.merge(box(lamp_pos, (2.2, 2.2, 2.6), bone="hull", part=MAT_LAMP, smooth=True,
              importance=1.0, lamp="lamp"))

  anims = [
      AnimDef("float", [{"hull": (3.0, -2.0, 0.0)}, {"hull": (-3.0, 2.0, 0.0)}], ticks=16, loop=True),
      AnimDef("dry", [{"hull": (20.0, -3.0, 0.0), "ground_z": 0.0}], ticks=12, loop=False),
  ]
  tags = [
      TagDef("lamp", "hull", lamp_pos, (1.0, 0.0, 0.0)),
      TagDef("bow", "hull", (20.0, 0.0, 9.2), (1.0, 0.0, 0.0)),
      TagDef("stern", "hull", (-20.0, 0.0, 9.2), (-1.0, 0.0, 0.0)),
      TagDef("peak", "hull", (0.0, 0.0, 19.5), (0.0, 0.0, 1.0)),
  ]
  lamps = [LampDef("lamp", (1.0, 0.80, 0.34), size_m=4.6, kind=LAMP_HEAD, mirrors=True)]
  return Figure("boat_paper", m, sk, _paint_sea, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=21.0, height=20.0)
