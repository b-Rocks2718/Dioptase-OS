"""Shared builders for Wave 2A rival vehicles: `bram`, `pim`, `po`, `veit`, and `sal`.

Each rival has a distinct silhouette, unmistakable night-time lamp signature at 200 m,
full driving/leaning poses, swappable wheel faces where applicable, and standard lamp/wheel tags.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_FOG, LAMP_TAIL, LAMP_BRAKE, LAMP_BLINK, LAMP_REVERSE, LAMP_BEACON,
    box, wedge, slab, rod, quad_strip, wheel_mesh,
    fbm3, smoothstep,
)
from _car_common import (
    MAT_BODY, MAT_TRIM, MAT_CHROME, MAT_GLASS, MAT_UNDER, MAT_TIRE, MAT_RIM_STILL, MAT_RIM_SPIN,
    MAT_LAMP_HEAD, MAT_LAMP_FOG, MAT_LAMP_TAIL, MAT_LAMP_BRAKE, MAT_LAMP_BLINK,
    MAT_LAMP_REV, MAT_LAMP_BLUE,
    make_car_skeleton, standard_car_anims, add_four_wheels,
    add_car_hull, add_car_greenhouse, add_lamp_quad,
    paint_wheel_materials, paint_standard_lamps_and_glass,
)

MAT_WHITE = 60
MAT_HULL = 61
MAT_RIDER = 62
MAT_HELMET = 63
MAT_ACCENT = 64


def _rear_lamp(m, rx, y_lo, y_hi, z_lo, z_hi, part_id, lname, imp=1.5):
  """Add a -x facing rear lamp lens quad at x = rx - 0.014."""
  add_lamp_quad(m, (rx - 0.014, y_hi, z_lo), (rx - 0.014, y_hi, z_hi),
                (rx - 0.014, y_lo, z_hi), (rx - 0.014, y_lo, z_lo),
                part=part_id, lamp=lname, importance=imp)


def build_bram():
  """Build `bram`: Sergeant Bram's heavy navy-and-white patrol cruiser with two blue roof lamps (~270 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.42, -1.36, 0.82, 0.355, 0.255
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.52)
  m = Mesh()

  slices = [
      (-2.28, 0.82, 0.25, 0.92, 0.75, 0.84, 0.83, False),
      (-1.46, 0.86, 0.23, 0.95, 0.77, 0.86, 0.84, False),
      (-1.04, 0.86, 0.22, 0.94, 0.77, 0.86, 0.83, True),
      (0.68,  0.86, 0.22, 0.94, 0.76, 0.86, 0.82, True),
      (1.56,  0.85, 0.23, 0.93, 0.74, 0.84, 0.79, False),
      (2.26,  0.79, 0.25, 0.86, 0.65, 0.78, 0.71, False),
  ]
  add_car_hull(m, slices, bone="body")
  add_car_greenhouse(m, 0.68, 0.20, -0.78, -1.16, 0.83, 1.38, 0.86, 0.70,
                     bone="body", c_pillar_w=0.18, has_b_pillar=True, glass=True, roof_part=MAT_WHITE)

  # Dark cabin interior floor & Sergeant Bram's shoulders/head/police cap visible through rear glass (12 tris).
  p0 = m.add_vert((-1.08, -0.78, 0.32), bone="body")
  p1 = m.add_vert((-1.08, 0.78, 0.32), bone="body")
  p2 = m.add_vert((0.58, 0.78, 0.32), bone="body")
  p3 = m.add_vert((0.58, -0.78, 0.32), bone="body")
  m.add_quad(p0, p1, p2, p3, part=MAT_UNDER, importance=0.3)
  _hb = [(-0.34, 0.14, 0.82), (0.04, 0.14, 0.82), (0.04, 0.52, 0.82), (-0.34, 0.52, 0.82), (-0.34, 0.14, 0.82)]
  _ht = [(-0.30, 0.18, 1.28), (0.00, 0.18, 1.28), (0.00, 0.48, 1.28), (-0.30, 0.48, 1.28), (-0.30, 0.18, 1.28)]
  m.merge(quad_strip(_hb, _ht, bone="body", part=MAT_RIDER, flags=TRI_BOTH, importance=1.2))
  v0, v1, v2, v3 = [m.add_vert(p, bone="body") for p in _ht[:4]]
  m.add_quad(v0, v1, v2, v3, part=MAT_HELMET, importance=1.2)

  # Heavy steel front push-bar / ram guard + rear bumper.
  rx, fx = slices[0][0], slices[-1][0]
  m.merge(box((fx + 0.10, 0.0, 0.44), (0.10, 0.94, 0.34), bone="body", part=MAT_TRIM, smooth=True, importance=0.8))
  m.merge(quad_strip([(rx - 0.07, 0.86, 0.26), (rx - 0.07, -0.86, 0.26)],
                     [(rx - 0.07, 0.86, 0.38), (rx - 0.07, -0.86, 0.38)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.5))

  # Roof patrol lightbar with TWO bold glowing electric-blue lamps (`beacon_l`, `beacon_r`)!
  m.merge(box((-0.24, 0.0, 1.44), (0.18, 1.18, 0.08), bone="body", part=MAT_TRIM, smooth=True, importance=0.6))
  for sgn, bname in ((1.0, "beacon_l"), (-1.0, "beacon_r")):
    m.merge(box((-0.24, sgn * 0.40, 1.52), (0.20, 0.34, 0.14), bone="body",
                part=MAT_LAMP_BLUE, lamp=bname, smooth=True, importance=1.5))

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww, sides=6)

  # Quad front headlights + amber corner blinkers.
  fz = 0.57
  for sgn, hl, fl, bl in ((1.0, "head_l", "fog_l", "blink_fl"), (-1.0, "head_r", "fog_r", "blink_fr")):
    y0, y1 = sgn * 0.62 - 0.10, sgn * 0.62 + 0.10
    add_lamp_quad(m, (fx + 0.015, y0, fz - 0.065), (fx + 0.015, y0, fz + 0.065),
                  (fx + 0.015, y1, fz + 0.065), (fx + 0.015, y1, fz - 0.065),
                  part=MAT_LAMP_HEAD, lamp=hl)
    y0, y1 = sgn * 0.36 - 0.08, sgn * 0.36 + 0.08
    add_lamp_quad(m, (fx + 0.016, y0, fz - 0.055), (fx + 0.016, y0, fz + 0.055),
                  (fx + 0.016, y1, fz + 0.055), (fx + 0.016, y1, fz - 0.055),
                  part=MAT_LAMP_FOG, lamp=fl)
    y0, y1 = sgn * 0.78 - 0.045, sgn * 0.78 + 0.045
    add_lamp_quad(m, (fx + 0.015, y0, fz - 0.065), (fx + 0.015, y0, fz + 0.055),
                  (fx + 0.015, y1, fz + 0.055), (fx + 0.015, y1, fz - 0.065),
                  part=MAT_LAMP_BLINK, lamp=bl)

  # Wide authoritative twin patrol tail bars + inner brake + outer blinkers + reverse.
  _rear_lamp(m, rx, 0.48, 0.84, 0.60, 0.72, MAT_LAMP_TAIL, "tail_l", imp=1.6)
  _rear_lamp(m, rx, -0.84, -0.48, 0.60, 0.72, MAT_LAMP_TAIL, "tail_r", imp=1.6)
  _rear_lamp(m, rx, 0.28, 0.46, 0.60, 0.72, MAT_LAMP_BRAKE, "brake_l")
  _rear_lamp(m, rx, -0.46, -0.28, 0.60, 0.72, MAT_LAMP_BRAKE, "brake_r")
  _rear_lamp(m, rx, 0.85, 0.91, 0.58, 0.72, MAT_LAMP_BLINK, "blink_rl")
  _rear_lamp(m, rx, -0.91, -0.85, 0.58, 0.72, MAT_LAMP_BLINK, "blink_rr")
  _rear_lamp(m, rx, -0.16, 0.16, 0.54, 0.62, MAT_LAMP_REV, "reverse")

  tags = [
      TagDef("head_l", "body", (fx + 0.04, 0.62, fz), (1, 0, 0)),
      TagDef("head_r", "body", (fx + 0.04, -0.62, fz), (1, 0, 0)),
      TagDef("fog_l", "body", (fx + 0.04, 0.36, fz), (1, 0, 0)),
      TagDef("fog_r", "body", (fx + 0.04, -0.36, fz), (1, 0, 0)),
      TagDef("beacon_l", "body", (-0.24, 0.40, 1.54), (0, 0, 1)),
      TagDef("beacon_r", "body", (-0.24, -0.40, 1.54), (0, 0, 1)),
      TagDef("tail_l", "body", (rx - 0.04, 0.66, 0.66), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -0.66, 0.66), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, 0.37, 0.66), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -0.37, 0.66), (-1, 0, 0)),
      TagDef("blink_fl", "body", (fx + 0.04, 0.78, fz), (1, 0.3, 0)),
      TagDef("blink_fr", "body", (fx + 0.04, -0.78, fz), (1, -0.3, 0)),
      TagDef("blink_rl", "body", (rx - 0.04, 0.88, 0.65), (-1, 0.2, 0)),
      TagDef("blink_rr", "body", (rx - 0.04, -0.88, 0.65), (-1, -0.2, 0)),
      TagDef("reverse", "body", (rx - 0.04, 0.0, 0.58), (-1, 0, 0)),
      TagDef("exhaust_l", "body", (rx - 0.08, 0.50, 0.24), (-1, 0, 0)),
      TagDef("exhaust_r", "body", (rx - 0.08, -0.50, 0.24), (-1, 0, 0)),
      TagDef("wheel_fl", "wheel_fl", (fx_w, tr, 0.04), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (fx_w, -tr, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "wheel_rl", (rx_w, tr, 0.04), (1, 0, 0)),
      TagDef("wheel_rr", "wheel_rr", (rx_w, -tr, 0.04), (1, 0, 0)),
  ]
  lamps = [
      LampDef("head_l", (1.0, 0.96, 0.88), 0.38, LAMP_HEAD),
      LampDef("head_r", (1.0, 0.96, 0.88), 0.38, LAMP_HEAD),
      LampDef("fog_l", (1.0, 0.94, 0.80), 0.32, LAMP_FOG),
      LampDef("fog_r", (1.0, 0.94, 0.80), 0.32, LAMP_FOG),
      LampDef("beacon_l", (0.18, 0.56, 1.0), 0.52, LAMP_BEACON, mirrors=True),
      LampDef("beacon_r", (0.18, 0.56, 1.0), 0.52, LAMP_BEACON, mirrors=True),
      LampDef("tail_l", (1.0, 0.14, 0.08), 0.36, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.14, 0.08), 0.36, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.16, 0.10), 0.34, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.16, 0.10), 0.34, LAMP_BRAKE),
      LampDef("blink_fl", (1.0, 0.62, 0.08), 0.24, LAMP_BLINK),
      LampDef("blink_fr", (1.0, 0.62, 0.08), 0.24, LAMP_BLINK),
      LampDef("blink_rl", (1.0, 0.62, 0.08), 0.24, LAMP_BLINK),
      LampDef("blink_rr", (1.0, 0.62, 0.08), 0.24, LAMP_BLINK),
      LampDef("reverse", (0.94, 0.96, 1.0), 0.22, LAMP_REVERSE),
  ]

  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Classic dark-navy patrol cruiser with crisp white doors, roof, and side patrol stripe!
    is_b = (part == MAT_BODY)
    on_door = (np.abs(N[is_b, 1]) > 0.45) & (P[is_b, 0] > -0.96) & (P[is_b, 0] < 0.64)
    stripe = (np.abs(N[is_b, 1]) > 0.45) & (np.abs(P[is_b, 2] - 0.56) < 0.045)
    navy = np.array([0.12, 0.17, 0.30])
    wht = np.array([0.92, 0.93, 0.94])
    rgb[is_b] = np.where((on_door | stripe)[:, None], wht, navy)
    is_paint[is_b] = ~(on_door | stripe)
    rgb[part == MAT_WHITE] = wht
    # Bram's uniform shoulders, warm face, and peaked police cap inside rear glass.
    is_r = (part == MAT_RIDER)
    if np.any(is_r):
      cap = P[is_r, 2] > 1.15
      skin = (P[is_r, 2] > 0.98) & (~cap)
      col = np.tile(np.array([0.14, 0.18, 0.30]), (int(is_r.sum()), 1))
      col[skin] = np.array([0.84, 0.64, 0.48])
      col[cap] = np.array([0.92, 0.94, 0.96])
      rgb[is_r] = col
    rgb[part == MAT_HELMET] = np.array([0.12, 0.16, 0.30])

    paint_wheel_materials(P, N, part, rgb, shine, wc, wr, rim_col=(0.24, 0.26, 0.30), spokes=6)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine)
    non_lamp = (part < 20) & (part != MAT_GLASS)
    rgb[non_lamp] *= (1.0 - 0.22 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("bram", m, sk, paint, standard_car_anims(), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=1.10, height=1.60)


def _build_moto(name, body_rgb, accent_rgb, stripe_side=1.0):
  """Build a twin night-flats motorcycle + crouched leaning rider (`pim` or `po`, ~215 tris)."""
  sk = Skeleton()
  # Lean bone on ground contact line z = 0 so whole bike + rider lean cleanly into turns!
  sk.add("lean", "root", (0.0, 0.0, 0.0))
  sk.add("body", "lean", (0.0, 0.0, 0.55))
  sk.add("fork", "body", (0.58, 0.0, 0.72))
  sk.add("rider", "body", (-0.12, 0.0, 0.88))

  m = Mesh()

  # Front & rear motorcycle wheels (narrow, large 0.36 m radius, 8-sided!).
  wr, ww = 0.36, 0.14
  for wx, bname in ((0.84, "fork"), (-0.78, "body")):
    # Left & right faces both visible on an exposed motorcycle wheel!
    m.merge(wheel_mesh((wx, 0.0, wr), wr, ww, side_sign=1.0, bone=bname,
                       part_tire=MAT_TIRE, part_rim=MAT_RIM_STILL, sides=8, rim_ratio=0.72))
    # Add opposite cap so wheel is solid from -y too.
    m.merge(wheel_mesh((wx, 0.0, wr), wr, ww * 0.96, side_sign=-1.0, bone=bname,
                       part_tire=MAT_TIRE, part_rim=MAT_RIM_STILL, sides=8, rim_ratio=0.72))

  # Sleek aerodynamic front fairing, fuel tank, engine block, and pointed tail cowl.
  m.merge(wedge((0.52, 0.0, 0.76), (0.62, 0.44, 0.48), top_scale=(0.68, 0.74),
                rot=(0.0, 18.0, 0.0), bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=1.6))
  m.merge(box((0.02, 0.0, 0.50), (0.72, 0.34, 0.36), bone="body", part=MAT_TRIM, smooth=True))
  m.merge(wedge((0.08, 0.0, 0.82), (0.54, 0.40, 0.26), top_scale=(0.76, 0.76),
                bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=1.4))
  m.merge(wedge((-0.66, 0.0, 0.82), (0.72, 0.32, 0.24), top_scale=(0.62, 0.66),
                rot=(0.0, -10.0, 0.0), bone="body", part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=1.4))
  # Tinted bubble windscreen on top of fairing.
  add_lamp_quad(m, (0.70, -0.17, 0.96), (0.42, -0.15, 1.18),
                (0.42, 0.15, 1.18), (0.70, 0.17, 0.96),
                bone="body", part=MAT_GLASS, flags=TRI_GLASS | TRI_BOTH)
  # Twin angled chrome exhaust cans + handlebars.
  for sgn in (1.0, -1.0):
    m.merge(rod((-0.24, sgn * 0.21, 0.34), (-0.90, sgn * 0.22, 0.56), r0=0.04, r1=0.05,
                sides=4, cap_start=False, bone="body", part=MAT_CHROME, smooth=True))
  m.merge(rod((0.46, -0.38, 0.94), (0.46, 0.38, 0.94), r0=0.025, r1=0.025, sides=4,
              bone="fork", part=MAT_TRIM, smooth=True))

  # Crouched rider in racing leathers & full-face helmet leaning over the tank!
  m.merge(wedge((-0.14, 0.0, 1.06), (0.58, 0.42, 0.34), top_scale=(0.82, 0.86),
                rot=(0.0, 42.0, 0.0), bone="rider", part=MAT_RIDER, smooth=True, importance=1.6))
  m.merge(wedge((0.18, 0.0, 1.26), (0.26, 0.24, 0.25), top_scale=(0.86, 0.86),
                bone="rider", part=MAT_HELMET, flags=TRI_SHINY, smooth=True, importance=1.8))

  # Single piercing central headlight + single sharp rear crimson tail/brake lamp!
  add_lamp_quad(m, (0.86, -0.10, 0.72), (0.86, -0.10, 0.88),
                (0.86, 0.10, 0.88), (0.86, 0.10, 0.72),
                part=MAT_LAMP_HEAD, lamp="head_l", importance=1.6)
  add_lamp_quad(m, (-1.04, 0.09, 0.80), (-1.04, 0.09, 0.92),
                (-1.04, -0.09, 0.92), (-1.04, -0.09, 0.80),
                part=MAT_LAMP_TAIL, lamp="tail_l", importance=1.6)

  tags = [
      TagDef("head_l", "body", (0.90, 0.0, 0.80), (1, 0, 0)),
      TagDef("tail_l", "body", (-1.06, 0.0, 0.86), (-1, 0, 0)),
      TagDef("exhaust_l", "body", (-0.94, 0.22, 0.56), (-1, 0, 0.1)),
      TagDef("exhaust_r", "body", (-0.94, -0.22, 0.56), (-1, 0, 0.1)),
      TagDef("wheel_fl", "fork", (0.84, 0.0, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "body", (-0.78, 0.0, 0.04), (1, 0, 0)),
      TagDef("hitch", "body", (-0.40, stripe_side * 0.22, 0.62), (0, stripe_side, 0)),
  ]
  lamps = [
      LampDef("head_l", (1.0, 0.96, 0.84), 0.36, LAMP_HEAD),
      LampDef("tail_l", (1.0, 0.12, 0.08), 0.34, LAMP_TAIL),
  ]

  wc = [(0.84, 0.0, wr), (-0.78, 0.0, wr)]
  bcol = np.asarray(body_rgb, dtype=np.float64)
  acol = np.asarray(accent_rgb, dtype=np.float64)

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    is_b = (part == MAT_BODY)
    stripe = np.abs(P[is_b, 2] - 0.78) < 0.05
    rgb[is_b] = np.where(stripe[:, None], acol, bcol)
    is_paint[is_b] = ~stripe

    rgb[part == MAT_RIDER] = np.array([0.16, 0.16, 0.19])
    # Bold rider jacket shoulder stripe in accent colour!
    rs = (part == MAT_RIDER) & (P[:, 2] > 1.05) & (np.abs(P[:, 1]) > 0.11)
    rgb[rs] = acol
    # Helmet with dark visor across front face.
    is_h = (part == MAT_HELMET)
    visor = (N[is_h, 0] > 0.45) & (P[is_h, 2] > 1.20) & (P[is_h, 2] < 1.32)
    rgb[is_h] = np.where(visor[:, None], np.array([0.10, 0.12, 0.16]), acol)

    paint_wheel_materials(P, N, part, rgb, shine, wc, wr, rim_col=(0.72, 0.72, 0.76), spokes=5)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine)
    non_lamp = (part < 20) & (part != MAT_GLASS)
    rgb[non_lamp] *= (1.0 - 0.20 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  # Motorcycle leans deeply INTO corners (rot_x negative = lean left, positive = lean right!).
  anims = [
      AnimDef("stand", [{}], ticks=8, loop=False),
      AnimDef("brake", [{"body": (0.0, 6.0, 0.0), "body.pos": (0.0, 0.0, -0.03)}], ticks=6),
      AnimDef("accel", [{"body": (0.0, -7.5, 0.0), "rider": (0.0, 10.0, 0.0)}], ticks=6),
      AnimDef("drift_l", [{"lean": (-32.0, 0.0, 0.0), "fork": (0.0, 0.0, -14.0), "rider": (-8.0, 0.0, 0.0)}], ticks=6),
      AnimDef("drift_r", [{"lean": (32.0, 0.0, 0.0), "fork": (0.0, 0.0, 14.0), "rider": (8.0, 0.0, 0.0)}], ticks=6),
      AnimDef("steer_l", [{"lean": (-22.0, 0.0, 0.0), "fork": (0.0, 0.0, 12.0)}], ticks=6),
      AnimDef("steer_r", [{"lean": (22.0, 0.0, 0.0), "fork": (0.0, 0.0, -12.0)}], ticks=6),
      AnimDef("land", [{"body.pos": (0.0, 0.0, -0.10)}], ticks=6),
  ]
  return Figure(name, m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=0.72, height=1.38)


def build_pim():
  """Build `pim`: cobalt-and-crimson twin night motorcycle with leaning rider."""
  return _build_moto("pim", (0.18, 0.34, 0.68), (0.94, 0.24, 0.22), stripe_side=-1.0)


def build_po():
  """Build `po`: slate-and-gold twin night motorcycle with leaning rider."""
  return _build_moto("po", (0.20, 0.24, 0.32), (0.98, 0.72, 0.16), stripe_side=1.0)


def build_veit():
  """Build `veit`: small, tall yellow alpine rally car with ONE big round lamp and snow chains (~245 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.08, -1.04, 0.74, 0.35, 0.22
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.54)
  m = Mesh()

  # Compact, stubby, tall-roofed alpine postal rally car (3.52 m x 1.66 m x 1.56 m)!
  slices = [
      (-1.72, 0.74, 0.32, 0.82, 0.84, 0.76, 0.90, True),
      (-0.96, 0.76, 0.30, 0.84, 0.84, 0.78, 0.90, True),
      (0.56,  0.76, 0.30, 0.84, 0.84, 0.78, 0.89, True),
      (1.24,  0.75, 0.31, 0.82, 0.80, 0.75, 0.85, False),
      (1.78,  0.70, 0.33, 0.76, 0.72, 0.68, 0.78, False),
  ]
  add_car_hull(m, slices, bone="body")
  add_car_greenhouse(m, 0.56, 0.26, -1.32, -1.66, 0.90, 1.56, 0.76, 0.64,
                     bone="body", c_pillar_w=0.14, has_b_pillar=True, glass=True)
  # Roof mail/luggage basket rack + strapped black spare rally tyre on top (unmistakable tall alpine profile!).
  m.merge(box((-0.52, 0.0, 1.62), (1.28, 1.12, 0.10), bone="body", part=MAT_TRIM, smooth=True, importance=0.7))
  m.merge(box((-0.78, -0.18, 1.76), (0.64, 0.64, 0.20), bone="body", part=MAT_ACCENT, smooth=True, importance=1.4))
  # Veit's white rally helmet & shoulders visible through the tall rear hatch window (10 tris).
  _vb = [(-0.46, 0.10, 0.92), (-0.08, 0.10, 0.92), (-0.08, 0.48, 0.92), (-0.46, 0.48, 0.92), (-0.46, 0.10, 0.92)]
  _vt = [(-0.42, 0.14, 1.42), (-0.12, 0.14, 1.42), (-0.12, 0.44, 1.42), (-0.42, 0.44, 1.42), (-0.42, 0.14, 1.42)]
  m.merge(quad_strip(_vb, _vt, bone="body", part=MAT_HELMET, flags=TRI_BOTH, importance=1.4))
  v0, v1, v2, v3 = [m.add_vert(p, bone="body") for p in _vt[:4]]
  m.add_quad(v0, v1, v2, v3, part=MAT_HELMET, importance=1.2)

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww, sides=6)
  rx, fx = slices[0][0], slices[-1][0]

  # ONE BIG ROUND CENTRAL RALLY LAMP on the nose (`head_l` — brief: "one round lamp")!
  m.merge(rod((fx - 0.02, 0.0, 0.62), (fx + 0.14, 0.0, 0.62), r0=0.16, r1=0.15, sides=6,
              cap_start=False, cap_end=False, bone="body", part=MAT_TRIM, smooth=True))
  # Bright front lens face of the single big round lamp!
  add_lamp_quad(m, (fx + 0.15, -0.14, 0.48), (fx + 0.15, -0.14, 0.76),
                (fx + 0.15, 0.14, 0.76), (fx + 0.15, 0.14, 0.48),
                part=MAT_LAMP_HEAD, lamp="head_l", importance=1.8)

  # High square rally tail lamps (close together on tall narrow rear!).
  _rear_lamp(m, rx, 0.52, 0.72, 0.70, 0.86, MAT_LAMP_TAIL, "tail_l", imp=1.6)
  _rear_lamp(m, rx, -0.72, -0.52, 0.70, 0.86, MAT_LAMP_TAIL, "tail_r", imp=1.6)
  _rear_lamp(m, rx, 0.52, 0.72, 0.56, 0.69, MAT_LAMP_BRAKE, "brake_l")
  _rear_lamp(m, rx, -0.72, -0.52, 0.56, 0.69, MAT_LAMP_BRAKE, "brake_r")
  _rear_lamp(m, rx, 0.73, 0.81, 0.64, 0.82, MAT_LAMP_BLINK, "blink_rl")
  _rear_lamp(m, rx, -0.81, -0.73, 0.64, 0.82, MAT_LAMP_BLINK, "blink_rr")
  _rear_lamp(m, rx, -0.12, 0.12, 0.50, 0.58, MAT_LAMP_REV, "reverse")

  tags = [
      TagDef("head_l", "body", (fx + 0.18, 0.0, 0.62), (1, 0, 0)),
      TagDef("tail_l", "body", (rx - 0.04, 0.62, 0.78), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -0.62, 0.78), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, 0.62, 0.62), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -0.62, 0.62), (-1, 0, 0)),
      TagDef("blink_rl", "body", (rx - 0.04, 0.77, 0.73), (-1, 0.2, 0)),
      TagDef("blink_rr", "body", (rx - 0.04, -0.77, 0.73), (-1, -0.2, 0)),
      TagDef("reverse", "body", (rx - 0.04, 0.0, 0.54), (-1, 0, 0)),
      TagDef("exhaust_l", "body", (rx - 0.06, 0.36, 0.26), (-1, 0, 0)),
      TagDef("wheel_fl", "wheel_fl", (fx_w, tr, 0.04), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (fx_w, -tr, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "wheel_rl", (rx_w, tr, 0.04), (1, 0, 0)),
      TagDef("wheel_rr", "wheel_rr", (rx_w, -tr, 0.04), (1, 0, 0)),
  ]
  lamps = [
      LampDef("head_l", (1.0, 0.94, 0.70), 0.44, LAMP_HEAD),
      LampDef("tail_l", (1.0, 0.14, 0.08), 0.32, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.14, 0.08), 0.32, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.16, 0.10), 0.30, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.16, 0.10), 0.30, LAMP_BRAKE),
      LampDef("blink_rl", (1.0, 0.62, 0.08), 0.22, LAMP_BLINK),
      LampDef("blink_rr", (1.0, 0.62, 0.08), 0.22, LAMP_BLINK),
      LampDef("reverse", (0.94, 0.96, 1.0), 0.20, LAMP_REVERSE),
  ]

  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Vivid alpine postal yellow with crisp lower road-salt frost on the bottom sill only!
    is_b = (part == MAT_BODY)
    snow = smoothstep(0.40, 0.28, P[:, 2]) * 0.42
    yell = np.array([0.98, 0.84, 0.08])
    rgb[is_b] = yell[None, :] * (1.0 - snow[is_b, None]) + np.array([0.90, 0.94, 0.98])[None, :] * snow[is_b, None]
    is_paint[is_b] = True

    # Roof spare rally wheel (dark tread with bright yellow rally rim) & Veit's crisp white helmet + red stripe!
    is_a = (part == MAT_ACCENT)
    if np.any(is_a):
      r2 = (P[is_a, 0] + 0.78) ** 2 + (P[is_a, 1] + 0.18) ** 2
      rgb[is_a] = np.where((r2 < 0.035)[:, None], np.array([0.96, 0.82, 0.12]), np.array([0.14, 0.14, 0.16]))
    is_h = (part == MAT_HELMET)
    if np.any(is_h):
      stripe = np.abs(P[is_h, 1] - 0.29) < 0.04
      rgb[is_h] = np.where(stripe[:, None], np.array([0.94, 0.18, 0.14]), np.array([0.96, 0.96, 0.96]))
      shine[is_h] = 18

    paint_wheel_materials(P, N, part, rgb, shine, wc, wr, rim_col=(0.76, 0.78, 0.80), spokes=4)
    # Chunky silver snow-chain cross-links wrapped visibly across all 4 tyre treads!
    is_t = (part == MAT_TIRE)
    if np.any(is_t):
      ang = np.arctan2(P[is_t, 2] - wr, P[is_t, 0] - np.where(P[is_t, 0] > 0, fx_w, rx_w))
      chain = np.abs(np.sin(ang * 4.0)) > 0.78
      rgb[is_t] = np.where(chain[:, None], np.array([0.84, 0.86, 0.90]), rgb[is_t])
    # Also draw chain retaining ring on outer sidewall!
    is_rs = (part == MAT_RIM_STILL) | (part == MAT_RIM_SPIN)
    if np.any(is_rs):
      cx_w = np.where(P[is_rs, 0] > 0, fx_w, rx_w)
      r = np.sqrt((P[is_rs, 0] - cx_w) ** 2 + (P[is_rs, 2] - wr) ** 2) / wr
      ang = np.arctan2(P[is_rs, 2] - wr, P[is_rs, 0] - cx_w)
      link = (r > 0.68) & (r < 0.96) & (np.abs(np.sin(ang * 4.0)) > 0.80)
      rgb[is_rs] = np.where(link[:, None], np.array([0.84, 0.86, 0.90]), rgb[is_rs])

    paint_standard_lamps_and_glass(P, N, part, rgb, shine)
    non_lamp = (part < 20) & (part != MAT_GLASS)
    rgb[non_lamp] *= (1.0 - 0.18 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("veit", m, sk, paint, standard_car_anims(roll_drift=7.4), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=0.95, height=1.68)


def build_sal():
  """Build `sal`: amphibious machine — a car cabin above, a flared boat hull below (~260 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.32, -1.24, 0.76, 0.34, 0.22
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.56)
  m = Mesh()

  # Deep flared boat hull below (pointed bow at +x = 2.48, flat transom at -x = -2.26)!
  slices = [
      (-2.26, 0.70, 0.26, 0.94, 0.78, 0.84, 0.88, False),  # boat transom
      (-1.30, 0.74, 0.20, 1.00, 0.78, 0.86, 0.88, False),  # wide boat beam
      (-0.88, 0.74, 0.20, 1.00, 0.78, 0.86, 0.86, True),   # cockpit aft
      (0.64,  0.72, 0.20, 0.98, 0.78, 0.85, 0.86, True),   # cockpit bow
      (1.62,  0.52, 0.24, 0.82, 0.80, 0.70, 0.86, False),  # flared prow narrowing
      (2.48,  0.04, 0.34, 0.08, 0.82, 0.06, 0.88, False),  # pointed boat bow!
  ]
  add_car_hull(m, slices, bone="body", front_part=MAT_HULL, rear_part=MAT_HULL)
  # Car greenhouse perched cleanly atop the boat deck + Sal's skipper cap & head inside rear window (10 tris)!
  add_car_greenhouse(m, 0.64, 0.20, -0.74, -1.04, 0.86, 1.44, 0.84, 0.68,
                     bone="body", c_pillar_w=0.14, has_b_pillar=True, glass=True)
  _sb = [(-0.40, 0.12, 0.88), (-0.02, 0.12, 0.88), (-0.02, 0.48, 0.88), (-0.40, 0.48, 0.88), (-0.40, 0.12, 0.88)]
  _st = [(-0.36, 0.16, 1.34), (-0.06, 0.16, 1.34), (-0.06, 0.44, 1.34), (-0.36, 0.44, 1.34), (-0.36, 0.16, 1.34)]
  m.merge(quad_strip(_sb, _st, bone="body", part=MAT_RIDER, flags=TRI_BOTH, importance=1.2))
  v0, v1, v2, v3 = [m.add_vert(p, bone="body") for p in _st[:4]]
  m.add_quad(v0, v1, v2, v3, part=MAT_HELMET, importance=1.2)
  # Stern brass propeller hub & wider rudder blades!
  rx, fx = slices[0][0], slices[-1][0]
  m.merge(rod((rx + 0.04, 0.0, 0.36), (rx - 0.20, 0.0, 0.36), r0=0.07, r1=0.05, sides=5,
              bone="body", part=MAT_ACCENT, smooth=True))
  m.merge(quad_strip([(rx - 0.19, -0.26, 0.36), (rx - 0.19, 0.26, 0.36)],
                     [(rx - 0.19, -0.26, 0.46), (rx - 0.19, 0.26, 0.46)],
                     bone="body", part=MAT_ACCENT, flags=TRI_BOTH))

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww, sides=6)

  # Front marine lamps mounted high on the flared bow deck + green diving fogs!
  for sgn, hl, fl in ((1.0, "head_l", "fog_l"), (-1.0, "head_r", "fog_r")):
    y0, y1 = sgn * 0.54 - 0.09, sgn * 0.54 + 0.09
    add_lamp_quad(m, (1.84, y0, 0.86), (1.84, y0, 0.98),
                  (1.84, y1, 0.98), (1.84, y1, 0.86),
                  part=MAT_LAMP_HEAD, lamp=hl)
    y0, y1 = sgn * 0.32 - 0.07, sgn * 0.32 + 0.07
    add_lamp_quad(m, (2.06, y0, 0.84), (2.06, y0, 0.94),
                  (2.06, y1, 0.94), (2.06, y1, 0.84),
                  part=MAT_LAMP_FOG, lamp=fl)

  # High boat-deck red & green/red stern navigation tail lamps + brake bars!
  _rear_lamp(m, rx, 0.56, 0.84, 0.74, 0.84, MAT_LAMP_TAIL, "tail_l", imp=1.6)
  _rear_lamp(m, rx, -0.84, -0.56, 0.74, 0.84, MAT_LAMP_TAIL, "tail_r", imp=1.6)
  _rear_lamp(m, rx, 0.32, 0.52, 0.74, 0.84, MAT_LAMP_BRAKE, "brake_l")
  _rear_lamp(m, rx, -0.52, -0.32, 0.74, 0.84, MAT_LAMP_BRAKE, "brake_r")

  tags = [
      TagDef("head_l", "body", (1.88, 0.54, 0.92), (1, 0, 0)),
      TagDef("head_r", "body", (1.88, -0.54, 0.92), (1, 0, 0)),
      TagDef("fog_l", "body", (2.10, 0.32, 0.89), (1, 0, 0)),
      TagDef("fog_r", "body", (2.10, -0.32, 0.89), (1, 0, 0)),
      TagDef("tail_l", "body", (rx - 0.04, 0.70, 0.79), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -0.70, 0.79), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, 0.42, 0.79), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -0.42, 0.79), (-1, 0, 0)),
      TagDef("exhaust_l", "body", (rx - 0.16, 0.0, 0.36), (-1, 0, 0)),
      TagDef("wheel_fl", "wheel_fl", (fx_w, tr, 0.04), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (fx_w, -tr, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "wheel_rl", (rx_w, tr, 0.04), (1, 0, 0)),
      TagDef("wheel_rr", "wheel_rr", (rx_w, -tr, 0.04), (1, 0, 0)),
  ]
  lamps = [
      LampDef("head_l", (0.96, 0.98, 0.86), 0.36, LAMP_HEAD),
      LampDef("head_r", (0.96, 0.98, 0.86), 0.36, LAMP_HEAD),
      LampDef("fog_l", (0.34, 0.98, 0.68), 0.32, LAMP_FOG),
      LampDef("fog_r", (0.34, 0.98, 0.68), 0.32, LAMP_FOG),
      LampDef("tail_l", (1.0, 0.16, 0.10), 0.36, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.16, 0.10), 0.36, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.18, 0.12), 0.32, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.18, 0.12), 0.32, LAMP_BRAKE),
  ]

  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Anti-fouling rust-red hull bottom below waterline (z < 0.58), rich deep sea-emerald upper hull & car roof!
    is_b = (part == MAT_BODY) | (part == MAT_HULL)
    z = P[is_b, 2]
    keel = z < 0.58
    wline = (z >= 0.58) & (z < 0.65)
    upper = np.array([0.10, 0.56, 0.44])
    c = np.where(keel[:, None], np.array([0.74, 0.22, 0.16]), upper)
    c = np.where(wline[:, None], np.array([0.96, 0.96, 0.92]), c)
    rgb[is_b] = c
    is_paint[is_b] = (~keel) & (~wline)

    # Sal's warm face/sweater and crisp white skipper's cap inside rear glass.
    is_r = (part == MAT_RIDER)
    if np.any(is_r):
      cap = P[is_r, 2] > 1.22
      rgb[is_r] = np.where(cap[:, None], np.array([0.96, 0.96, 0.92]), np.array([0.82, 0.62, 0.46]))
    rgb[part == MAT_HELMET] = np.array([0.96, 0.96, 0.92])
    rgb[part == MAT_ACCENT] = np.array([0.92, 0.74, 0.24])  # bright brass propeller
    paint_wheel_materials(P, N, part, rgb, shine, wc, wr, rim_col=(0.66, 0.70, 0.72), spokes=4)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine)
    # Underwater green-tinted diving fog lamps!
    rgb[part == MAT_LAMP_FOG] = np.array([0.36, 0.98, 0.68])
    non_lamp = (part < 20) & (part != MAT_GLASS)
    rgb[non_lamp] *= (1.0 - 0.20 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("sal", m, sk, paint, standard_car_anims(roll_drift=6.5), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=1.18, height=1.48)
