"""Shared builders for the eight OVERDRIVE 2 traffic vehicles.

Builds `estate`, `van`, `hatch`, `saloon`, `pickup`, `bus`, `milk`, and `taxi`.
Every vehicle keeps ~220-290 triangles, standard driving poses, swappable still/spin
wheels, repaintable body paint range, distinct silhouette and tail-lamp signature,
and a small warm `cabin` lamp in its rear window.
"""

import math
import numpy as np
from sculpt import (
    Mesh, TagDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_TAIL, LAMP_BRAKE, LAMP_BLINK, LAMP_REVERSE, LAMP_CABIN,
    box, wedge, rod, quad_strip,
    fbm3, smoothstep,
)
from _car_common import (
    MAT_BODY, MAT_TRIM, MAT_CHROME, MAT_GLASS, MAT_UNDER,
    MAT_LAMP_HEAD, MAT_LAMP_TAIL, MAT_LAMP_BRAKE, MAT_LAMP_BLINK, MAT_LAMP_REV, MAT_LAMP_CABIN,
    make_car_skeleton, standard_car_anims, add_four_wheels,
    add_car_hull, add_car_greenhouse, add_lamp_quad, add_window_quad,
    paint_wheel_materials, paint_standard_lamps_and_glass,
)

MAT_WOOD = 50
MAT_CHURN = 51
MAT_BUS_TOP = 52
MAT_LIT_WIN = 53
MAT_TAXI_SIGN = 54


def _add_rear_lamp(m, rx, y_lo, y_hi, z_lo, z_hi, part_id, lname, imp=1.5):
  """Add a -x facing rear lamp lens quad at x = rx - 0.014."""
  add_lamp_quad(m, (rx - 0.014, y_hi, z_lo), (rx - 0.014, y_hi, z_hi),
                (rx - 0.014, y_lo, z_hi), (rx - 0.014, y_lo, z_lo),
                part=part_id, lamp=lname, importance=imp)


def _add_front_lamps(m, fx, hy, fz, hw=0.11, hh=0.065):
  """Add standard left/right front headlights and amber corner blinkers at x = fx + 0.014."""
  for sgn, hl, bl in ((1.0, "head_l", "blink_fl"), (-1.0, "head_r", "blink_fr")):
    y0, y1 = sgn * hy - hw, sgn * hy + hw
    add_lamp_quad(m, (fx + 0.014, y0, fz - hh), (fx + 0.014, y0, fz + hh),
                  (fx + 0.014, y1, fz + hh), (fx + 0.014, y1, fz - hh),
                  part=MAT_LAMP_HEAD, lamp=hl)
    by = sgn * (hy + hw + 0.055)
    add_lamp_quad(m, (fx + 0.014, by - 0.04, fz - hh * 0.9), (fx + 0.014, by - 0.04, fz + hh * 0.7),
                  (fx + 0.014, by + 0.04, fz + hh * 0.7), (fx + 0.014, by + 0.04, fz - hh * 0.9),
                  part=MAT_LAMP_BLINK, lamp=bl, importance=1.0)


def _add_bumpers(m, rx, fx, y_r, y_f, z_b=0.31, h_b=0.10, part=MAT_TRIM):
  """Add lean outer-face front and rear bumper bars (4 tris total)."""
  m.merge(quad_strip([(rx - 0.06, y_r, z_b - h_b * 0.5), (rx - 0.06, -y_r, z_b - h_b * 0.5)],
                     [(rx - 0.06, y_r, z_b + h_b * 0.5), (rx - 0.06, -y_r, z_b + h_b * 0.5)],
                     bone="body", part=part, flags=TRI_BOTH, importance=0.5))
  m.merge(quad_strip([(fx + 0.06, -y_f, z_b - h_b * 0.5), (fx + 0.06, y_f, z_b - h_b * 0.5)],
                     [(fx + 0.06, -y_f, z_b + h_b * 0.5), (fx + 0.06, y_f, z_b + h_b * 0.5)],
                     bone="body", part=part, flags=TRI_BOTH, importance=0.5))


def _add_cabin_window_lamp(m, cx, cy, cz, r=0.065):
  """Add the small warm lamp in the rear window (brief: one small warm lamp in its rear window)."""
  # Double-sided tiny warm lantern pane sitting just inside the rear glass, visible from behind.
  add_lamp_quad(m, (cx, cy + r, cz - r * 0.8), (cx, cy + r, cz + r * 0.8),
                (cx, cy - r, cz + r * 0.8), (cx, cy - r, cz - r * 0.8),
                part=MAT_LAMP_CABIN, flags=TRI_BOTH, lamp="cabin", importance=1.3)


def _add_simple_cabin_floor(m, x0, x1, y_h, z_fl):
  """Add a dark cabin floor and subtle headrest silhouettes so glass panes aren't hollow."""
  p0 = m.add_vert((x0, -y_h, z_fl), bone="body")
  p1 = m.add_vert((x0, y_h, z_fl), bone="body")
  p2 = m.add_vert((x1, y_h, z_fl), bone="body")
  p3 = m.add_vert((x1, -y_h, z_fl), bone="body")
  m.add_quad(p0, p1, p2, p3, part=MAT_UNDER, importance=0.3)
  # Simple bench backrest silhouette across mid-cabin (4 tris).
  xm = x0 + (x1 - x0) * 0.45
  m.merge(quad_strip([(xm, -y_h * 0.78, z_fl + 0.10), (xm, y_h * 0.78, z_fl + 0.10)],
                     [(xm - 0.10, -y_h * 0.78, z_fl + 0.56), (xm - 0.10, y_h * 0.78, z_fl + 0.56)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.4))


def _make_traffic_tags_lamps(fx, rx, hy_f, fz, tail_y, tail_z, brake_y, brake_z,
                             blink_ry, blink_rz, rev_z, cab_pos,
                             front_x, rear_x, track_half, extra_tags=None, extra_lamps=None,
                             tail_size=0.30):
  """Build standard traffic lamp tags (first) + non-lamp tags and matching LampDefs."""
  tags = [
      TagDef("head_l", "body", (fx + 0.04, hy_f, fz), (1, 0, 0)),
      TagDef("head_r", "body", (fx + 0.04, -hy_f, fz), (1, 0, 0)),
      TagDef("tail_l", "body", (rx - 0.04, tail_y, tail_z), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -tail_y, tail_z), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, brake_y, brake_z), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -brake_y, brake_z), (-1, 0, 0)),
      TagDef("blink_fl", "body", (fx + 0.04, hy_f + 0.16, fz), (1, 0.3, 0)),
      TagDef("blink_fr", "body", (fx + 0.04, -(hy_f + 0.16), fz), (1, -0.3, 0)),
      TagDef("blink_rl", "body", (rx - 0.04, blink_ry, blink_rz), (-1, 0.2, 0)),
      TagDef("blink_rr", "body", (rx - 0.04, -blink_ry, blink_rz), (-1, -0.2, 0)),
      TagDef("reverse", "body", (rx - 0.04, 0.0, rev_z), (-1, 0, 0)),
      TagDef("cabin", "body", cab_pos, (-1, 0, 0)),
  ]
  lamps = [
      LampDef("head_l", (1.0, 0.95, 0.80), 0.32, LAMP_HEAD),
      LampDef("head_r", (1.0, 0.95, 0.80), 0.32, LAMP_HEAD),
      LampDef("tail_l", (1.0, 0.14, 0.08), tail_size, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.14, 0.08), tail_size, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.16, 0.10), 0.30, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.16, 0.10), 0.30, LAMP_BRAKE),
      LampDef("blink_fl", (1.0, 0.62, 0.08), 0.22, LAMP_BLINK),
      LampDef("blink_fr", (1.0, 0.62, 0.08), 0.22, LAMP_BLINK),
      LampDef("blink_rl", (1.0, 0.62, 0.08), 0.22, LAMP_BLINK),
      LampDef("blink_rr", (1.0, 0.62, 0.08), 0.22, LAMP_BLINK),
      LampDef("reverse", (0.94, 0.96, 1.0), 0.20, LAMP_REVERSE),
      LampDef("cabin", (1.0, 0.78, 0.36), 0.22, LAMP_CABIN, mirrors=False),
  ]
  if extra_tags:
    tags.extend(extra_tags)
  if extra_lamps:
    lamps.extend(extra_lamps)
  # Non-lamp tags at the end.
  tags.extend([
      TagDef("exhaust_l", "body", (rx - 0.06, 0.45, 0.22), (-1, 0, 0)),
      TagDef("wheel_fl", "wheel_fl", (front_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (front_x, -track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "wheel_rl", (rear_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rr", "wheel_rr", (rear_x, -track_half, 0.04), (1, 0, 0)),
  ])
  return tags, lamps


def _make_standard_paint(base_rgb, wheel_centers, wheel_r, extra_fn=None,
                         rim_col=(0.68, 0.70, 0.74), spokes=5):
  """Create a repaintable 3D car paint function with panel seams, road grime, and optional hook."""
  base = np.asarray(base_rgb, dtype=np.float64)

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=3.2, octaves=2, seed=23)
    n2 = fbm3(P, scale=14.0, octaves=2, seed=71)

    is_body = (part == MAT_BODY)
    grime = smoothstep(0.46, 0.20, P[:, 2]) * 0.26
    rgb[is_body] = base[None, :] * (1.0 - grime[is_body, None] + (n1[is_body, None] - 0.5) * 0.07)
    is_paint[is_body] = True

    # Subtle dark side rub-strip on flanks.
    rub = is_body & (np.abs(N[:, 1]) > 0.5) & (np.abs(P[:, 2] - 0.42) < 0.022)
    rgb[rub] = np.array([0.14, 0.14, 0.16])
    is_paint[rub] = False

    paint_wheel_materials(P, N, part, rgb, shine, wheel_centers, wheel_r,
                          rim_col=rim_col, spokes=spokes)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine, glass_tint=(0.24, 0.32, 0.42))

    if extra_fn is not None:
      extra_fn(P, N, part, rgb, shine, is_paint, n1, n2)

    non_lamp = (part < 20) & (part != MAT_GLASS)
    rgb[non_lamp] *= (1.0 - 0.22 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return paint


def build_estate():
  """Build `estate`: long boxy station wagon with tall corner tail lamps and roof rails (~250 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.38, -1.32, 0.78, 0.34, 0.23
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.52)
  m = Mesh()

  slices = [
      (-2.22, 0.80, 0.26, 0.88, 0.76, 0.82, 0.82, True),   # boxy rear estate tailgate
      (-1.42, 0.82, 0.24, 0.90, 0.76, 0.83, 0.82, True),
      (0.66,  0.82, 0.23, 0.89, 0.75, 0.82, 0.81, True),   # cowl
      (1.52,  0.81, 0.24, 0.88, 0.73, 0.80, 0.78, False),
      (2.18,  0.76, 0.26, 0.82, 0.64, 0.74, 0.70, False),
  ]
  add_car_hull(m, slices, bone="body")
  add_car_greenhouse(m, 0.66, 0.22, -1.96, -2.18, 0.82, 1.44, 0.82, 0.68,
                     bone="body", c_pillar_w=0.14, has_b_pillar=True, glass=True)
  _add_simple_cabin_floor(m, -2.10, 0.56, 0.76, 0.32)
  # Twin roof rails (4 tris).
  for sgn in (1.0, -1.0):
    m.merge(quad_strip([(-1.86, sgn * 0.56, 1.44), (0.06, sgn * 0.56, 1.45)],
                       [(-1.86, sgn * 0.56, 1.50), (0.06, sgn * 0.56, 1.51)],
                       bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.4))

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww)
  rx, fx = slices[0][0], slices[-1][0]
  _add_bumpers(m, rx, fx, 0.84, 0.79)
  _add_front_lamps(m, fx, 0.56, 0.57)

  # Tall vertical corner tail-lamp columns hugging the rear pillars!
  _add_rear_lamp(m, rx, 0.74, 0.87, 0.56, 0.94, MAT_LAMP_TAIL, "tail_l")
  _add_rear_lamp(m, rx, -0.87, -0.74, 0.56, 0.94, MAT_LAMP_TAIL, "tail_r")
  _add_rear_lamp(m, rx, 0.64, 0.73, 0.64, 0.86, MAT_LAMP_BRAKE, "brake_l")
  _add_rear_lamp(m, rx, -0.73, -0.64, 0.64, 0.86, MAT_LAMP_BRAKE, "brake_r")
  _add_rear_lamp(m, rx, 0.74, 0.87, 0.45, 0.55, MAT_LAMP_BLINK, "blink_rl")
  _add_rear_lamp(m, rx, -0.87, -0.74, 0.45, 0.55, MAT_LAMP_BLINK, "blink_rr")
  _add_rear_lamp(m, rx, -0.14, 0.14, 0.50, 0.58, MAT_LAMP_REV, "reverse")
  cab_pos = (-2.06, 0.0, 1.06)
  _add_cabin_window_lamp(m, *cab_pos)

  tags, lamps = _make_traffic_tags_lamps(
      fx, rx, 0.56, 0.57, 0.80, 0.76, 0.68, 0.75, 0.80, 0.50, 0.54, cab_pos,
      fx_w, rx_w, tr, tail_size=0.34,
  )
  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]
  paint = _make_standard_paint((0.46, 0.54, 0.42), wc, wr)
  return Figure("estate", m, sk, paint, standard_car_anims(), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=1.08, height=1.50)


def build_van():
  """Build `van`: tall slab-sided panel van with short nose and high rear lamp pods (~240 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.32, -1.26, 0.82, 0.37, 0.25
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.58)
  m = Mesh()

  # High slab-sided cargo body right up to the roofline!
  slices = [
      (-2.24, 0.86, 0.30, 0.94, 0.96, 0.86, 1.94, False),  # full-height rear doors
      (0.74,  0.86, 0.28, 0.94, 0.96, 0.86, 1.96, False),  # cargo bulkhead / roof front
      (1.36,  0.86, 0.28, 0.94, 0.94, 0.85, 1.12, True),   # cab doors
      (1.86,  0.84, 0.28, 0.90, 0.86, 0.80, 1.00, False),  # stubby bonnet
      (2.16,  0.80, 0.30, 0.85, 0.78, 0.76, 0.90, False),  # bluff front nose
  ]
  add_car_hull(m, slices, bone="body")
  # Cab windscreen & side windows closing the front cab gap.
  add_car_greenhouse(m, 1.84, 1.24, 0.74, 0.74, 1.02, 1.95, 0.83, 0.84,
                     bone="body", c_pillar_w=0.10, has_b_pillar=False, glass=True)
  # Small glass pane inset on the upper rear door for the warm cabin lamp.
  rx, fx = slices[0][0], slices[-1][0]
  add_window_quad(m, (rx - 0.01, 0.62, 1.32), (rx - 0.01, 0.62, 1.72),
                  (rx - 0.01, -0.62, 1.72), (rx - 0.01, -0.62, 1.32), bone="body")

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww)
  _add_bumpers(m, rx, fx, 0.88, 0.84, z_b=0.36, h_b=0.14)
  _add_front_lamps(m, fx, 0.62, 0.68, hw=0.12, hh=0.08)

  # High-mounted outer corner rear pods (unmistakably higher than cars at 200 m!).
  _add_rear_lamp(m, rx, 0.74, 0.90, 0.78, 1.12, MAT_LAMP_TAIL, "tail_l")
  _add_rear_lamp(m, rx, -0.90, -0.74, 0.78, 1.12, MAT_LAMP_TAIL, "tail_r")
  _add_rear_lamp(m, rx, 0.74, 0.90, 1.14, 1.28, MAT_LAMP_BRAKE, "brake_l")
  _add_rear_lamp(m, rx, -0.90, -0.74, 1.14, 1.28, MAT_LAMP_BRAKE, "brake_r")
  _add_rear_lamp(m, rx, 0.74, 0.90, 0.64, 0.76, MAT_LAMP_BLINK, "blink_rl")
  _add_rear_lamp(m, rx, -0.90, -0.74, 0.64, 0.76, MAT_LAMP_BLINK, "blink_rr")
  _add_rear_lamp(m, rx, -0.16, 0.16, 0.56, 0.66, MAT_LAMP_REV, "reverse")
  cab_pos = (rx - 0.02, -0.26, 1.50)
  _add_cabin_window_lamp(m, *cab_pos, r=0.075)

  tags, lamps = _make_traffic_tags_lamps(
      fx, rx, 0.62, 0.68, 0.82, 0.95, 0.82, 1.21, 0.82, 0.70, 0.61, cab_pos,
      fx_w, rx_w, tr, tail_size=0.34,
  )
  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]

  def van_extra(P, N, part, rgb, shine, is_paint, n1, n2):
    # Rear double-door vertical seam + crisp horizontal body swage line.
    seam = (part == MAT_BODY) & (N[:, 0] < -0.5) & (np.abs(P[:, 1]) < 0.02)
    rgb[seam] *= 0.35
    swage = (part == MAT_BODY) & (np.abs(N[:, 1]) > 0.5) & (np.abs(P[:, 2] - 0.96) < 0.025)
    rgb[swage] *= 0.72

  paint = _make_standard_paint((0.76, 0.75, 0.70), wc, wr, extra_fn=van_extra, spokes=4)
  return Figure("van", m, sk, paint, standard_car_anims(roll_drift=6.8), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=1.15, height=1.96)


def build_hatch():
  """Build `hatch`: short, nimble 3-door compact hatchback with angled rear hatch (~235 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.12, -1.08, 0.72, 0.32, 0.21
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.48)
  m = Mesh()

  slices = [
      (-1.74, 0.74, 0.25, 0.82, 0.74, 0.76, 0.82, True),   # stubby chopped tail
      (-0.96, 0.76, 0.22, 0.84, 0.75, 0.77, 0.81, True),
      (0.54,  0.76, 0.22, 0.83, 0.73, 0.76, 0.79, True),
      (1.24,  0.75, 0.23, 0.81, 0.70, 0.74, 0.75, False),
      (1.80,  0.69, 0.24, 0.75, 0.60, 0.68, 0.65, False),
  ]
  add_car_hull(m, slices, bone="body")
  add_car_greenhouse(m, 0.54, 0.14, -1.26, -1.70, 0.80, 1.38, 0.76, 0.62,
                     bone="body", c_pillar_w=0.18, has_b_pillar=True, glass=True)
  _add_simple_cabin_floor(m, -1.56, 0.46, 0.70, 0.30)

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww)
  rx, fx = slices[0][0], slices[-1][0]
  _add_bumpers(m, rx, fx, 0.78, 0.72)
  _add_front_lamps(m, fx, 0.50, 0.54, hw=0.10, hh=0.06)

  # Compact wide corner square tail blocks closer together on the narrow hatch body!
  _add_rear_lamp(m, rx, 0.54, 0.78, 0.60, 0.74, MAT_LAMP_TAIL, "tail_l")
  _add_rear_lamp(m, rx, -0.78, -0.54, 0.60, 0.74, MAT_LAMP_TAIL, "tail_r")
  _add_rear_lamp(m, rx, 0.42, 0.53, 0.60, 0.74, MAT_LAMP_BRAKE, "brake_l")
  _add_rear_lamp(m, rx, -0.53, -0.42, 0.60, 0.74, MAT_LAMP_BRAKE, "brake_r")
  _add_rear_lamp(m, rx, 0.58, 0.78, 0.52, 0.59, MAT_LAMP_BLINK, "blink_rl")
  _add_rear_lamp(m, rx, -0.78, -0.58, 0.52, 0.59, MAT_LAMP_BLINK, "blink_rr")
  _add_rear_lamp(m, rx, -0.12, 0.12, 0.48, 0.55, MAT_LAMP_REV, "reverse")
  cab_pos = (-1.52, 0.0, 1.02)
  _add_cabin_window_lamp(m, *cab_pos)

  tags, lamps = _make_traffic_tags_lamps(
      fx, rx, 0.50, 0.54, 0.66, 0.67, 0.48, 0.67, 0.68, 0.55, 0.51, cab_pos,
      fx_w, rx_w, tr, tail_size=0.28,
  )
  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]
  paint = _make_standard_paint((0.40, 0.56, 0.68), wc, wr, spokes=4)
  return Figure("hatch", m, sk, paint, standard_car_anims(), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=0.92, height=1.40)


def build_saloon():
  """Build `saloon`: classic 3-box four-door sedan with horizontal tail bars (~240 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.34, -1.28, 0.78, 0.34, 0.23
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.50)
  m = Mesh()

  slices = [
      (-2.18, 0.78, 0.25, 0.86, 0.72, 0.78, 0.80, False),  # 3-box trunk tail
      (-1.38, 0.82, 0.23, 0.90, 0.75, 0.82, 0.82, False),  # rear quarter
      (-1.02, 0.82, 0.22, 0.89, 0.75, 0.82, 0.81, True),   # rear window base
      (0.62,  0.82, 0.22, 0.89, 0.74, 0.82, 0.80, True),   # cowl
      (1.48,  0.80, 0.23, 0.88, 0.72, 0.79, 0.77, False),
      (2.16,  0.74, 0.25, 0.80, 0.62, 0.72, 0.68, False),
  ]
  add_car_hull(m, slices, bone="body")
  add_car_greenhouse(m, 0.62, 0.16, -0.78, -1.16, 0.81, 1.36, 0.82, 0.66,
                     bone="body", c_pillar_w=0.16, has_b_pillar=True, glass=True)
  _add_simple_cabin_floor(m, -1.08, 0.54, 0.76, 0.30)

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww)
  rx, fx = slices[0][0], slices[-1][0]
  _add_bumpers(m, rx, fx, 0.82, 0.77)
  _add_front_lamps(m, fx, 0.54, 0.56)

  # Classic mid-height horizontal twin-block rear lamps!
  _add_rear_lamp(m, rx, 0.44, 0.76, 0.60, 0.70, MAT_LAMP_TAIL, "tail_l")
  _add_rear_lamp(m, rx, -0.76, -0.44, 0.60, 0.70, MAT_LAMP_TAIL, "tail_r")
  _add_rear_lamp(m, rx, 0.30, 0.43, 0.60, 0.70, MAT_LAMP_BRAKE, "brake_l")
  _add_rear_lamp(m, rx, -0.43, -0.30, 0.60, 0.70, MAT_LAMP_BRAKE, "brake_r")
  _add_rear_lamp(m, rx, 0.77, 0.85, 0.60, 0.70, MAT_LAMP_BLINK, "blink_rl")
  _add_rear_lamp(m, rx, -0.85, -0.77, 0.60, 0.70, MAT_LAMP_BLINK, "blink_rr")
  _add_rear_lamp(m, rx, -0.14, 0.14, 0.54, 0.61, MAT_LAMP_REV, "reverse")
  cab_pos = (-1.04, 0.0, 0.98)
  _add_cabin_window_lamp(m, *cab_pos)

  tags, lamps = _make_traffic_tags_lamps(
      fx, rx, 0.54, 0.56, 0.60, 0.65, 0.37, 0.65, 0.81, 0.65, 0.57, cab_pos,
      fx_w, rx_w, tr, tail_size=0.31,
  )
  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]
  paint = _make_standard_paint((0.56, 0.30, 0.34), wc, wr, spokes=5)
  return Figure("saloon", m, sk, paint, standard_car_anims(), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=1.05, height=1.38)


def build_pickup():
  """Build `pickup`: utility truck with single cab, open flatbed, cargo box, and slim edge tails (~255 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.42, -1.36, 0.83, 0.39, 0.26
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.58)
  m = Mesh()

  # Open rear cargo bed (is_cabin=True from -2.26 to 0.86 so bed & cab are open on top!).
  slices = [
      (-2.26, 0.84, 0.34, 0.92, 0.88, 0.85, 0.96, True),   # tailgate
      (-0.34, 0.86, 0.32, 0.94, 0.88, 0.86, 0.96, True),   # bed front / cab back
      (0.86,  0.86, 0.32, 0.93, 0.88, 0.85, 0.95, True),   # cab cowl
      (1.60,  0.85, 0.32, 0.92, 0.86, 0.84, 0.93, False),  # high square hood
      (2.24,  0.80, 0.34, 0.86, 0.78, 0.78, 0.86, False),  # flat truck nose
  ]
  add_car_hull(m, slices, bone="body")
  # Single cab greenhouse over [0.86 .. -0.34].
  add_car_greenhouse(m, 0.86, 0.44, -0.28, -0.36, 0.95, 1.62, 0.85, 0.74,
                     bone="body", c_pillar_w=0.14, has_b_pillar=False, glass=True)
  # Recessed cargo bed floor + dark toolbox against cab bulkhead!
  p0 = m.add_vert((-2.24, -0.82, 0.62), bone="body")
  p1 = m.add_vert((-2.24, 0.82, 0.62), bone="body")
  p2 = m.add_vert((-0.34, 0.82, 0.62), bone="body")
  p3 = m.add_vert((-0.34, -0.82, 0.62), bone="body")
  m.add_quad(p0, p1, p2, p3, part=MAT_UNDER, importance=0.6)
  m.merge(box((-0.72, 0.0, 0.78), (0.48, 1.50, 0.34), bone="body", part=MAT_TRIM, smooth=True, importance=0.8))

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww)
  rx, fx = slices[0][0], slices[-1][0]
  _add_bumpers(m, rx, fx, 0.88, 0.84, z_b=0.38, h_b=0.14, part=MAT_CHROME)
  _add_front_lamps(m, fx, 0.60, 0.66, hw=0.12, hh=0.075)

  # Slim outer vertical tailgate-edge tail lamps!
  _add_rear_lamp(m, rx, 0.80, 0.91, 0.56, 0.90, MAT_LAMP_TAIL, "tail_l")
  _add_rear_lamp(m, rx, -0.91, -0.80, 0.56, 0.90, MAT_LAMP_TAIL, "tail_r")
  _add_rear_lamp(m, rx, 0.80, 0.91, 0.76, 0.90, MAT_LAMP_BRAKE, "brake_l")
  _add_rear_lamp(m, rx, -0.91, -0.80, 0.76, 0.90, MAT_LAMP_BRAKE, "brake_r")
  _add_rear_lamp(m, rx, 0.80, 0.91, 0.46, 0.55, MAT_LAMP_BLINK, "blink_rl")
  _add_rear_lamp(m, rx, -0.91, -0.80, 0.46, 0.55, MAT_LAMP_BLINK, "blink_rr")
  _add_rear_lamp(m, rx, -0.16, 0.16, 0.44, 0.52, MAT_LAMP_REV, "reverse")
  # Warm rear-window lamp glowing inside the cab's back glass!
  cab_pos = (-0.36, 0.0, 1.26)
  _add_cabin_window_lamp(m, *cab_pos, r=0.075)

  tags, lamps = _make_traffic_tags_lamps(
      fx, rx, 0.60, 0.66, 0.85, 0.72, 0.85, 0.83, 0.85, 0.50, 0.48, cab_pos,
      fx_w, rx_w, tr, tail_size=0.32,
  )
  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]
  paint = _make_standard_paint((0.66, 0.42, 0.24), wc, wr, spokes=5)
  return Figure("pickup", m, sk, paint, standard_car_anims(roll_drift=6.2), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=1.16, height=1.64)


def build_bus():
  """Build `bus`: long evening coach with lit warm windows and high roof markers (~265 tris)."""
  fx_w, rx_w, tr, wr, ww = 2.45, -2.35, 1.04, 0.46, 0.30
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.72)
  m = Mesh()

  # Long lower skirt (repaintable) + lit upper passenger body (8.6 m long x 2.34 m wide x 2.75 m tall).
  slices = [
      (-4.25, 1.12, 0.38, 1.18, 1.24, 1.12, 2.70, False),  # flat rear coach wall
      (-2.00, 1.12, 0.36, 1.18, 1.24, 1.12, 2.74, False),
      (2.40,  1.12, 0.36, 1.18, 1.24, 1.12, 2.74, False),
      (4.25,  1.08, 0.38, 1.14, 1.22, 1.06, 2.66, False),  # slightly raked coach front
  ]
  add_car_hull(m, slices, bone="body", front_part=MAT_BODY, rear_part=MAT_BODY)
  add_four_wheels(m, fx_w, rx_w, tr, wr, ww, sides=8)

  rx, fx = slices[0][0], slices[-1][0]
  _add_bumpers(m, rx, fx, 1.14, 1.10, z_b=0.44, h_b=0.16)
  _add_front_lamps(m, fx, 0.80, 0.72, hw=0.14, hh=0.085)

  # Distinct coach tail-lamp cluster + TWO HIGH RED ROOF MARKERS (instantly a bus at 200 m!).
  _add_rear_lamp(m, rx, 0.84, 1.08, 0.64, 0.82, MAT_LAMP_TAIL, "tail_l", imp=1.6)
  _add_rear_lamp(m, rx, -1.08, -0.84, 0.64, 0.82, MAT_LAMP_TAIL, "tail_r", imp=1.6)
  _add_rear_lamp(m, rx, 0.84, 1.08, 0.84, 0.98, MAT_LAMP_BRAKE, "brake_l")
  _add_rear_lamp(m, rx, -1.08, -0.84, 0.84, 0.98, MAT_LAMP_BRAKE, "brake_r")
  _add_rear_lamp(m, rx, 0.84, 1.08, 0.50, 0.62, MAT_LAMP_BLINK, "blink_rl")
  _add_rear_lamp(m, rx, -1.08, -0.84, 0.50, 0.62, MAT_LAMP_BLINK, "blink_rr")
  _add_rear_lamp(m, rx, -0.18, 0.18, 0.56, 0.66, MAT_LAMP_REV, "reverse")
  # High red roof marker lights!
  _add_rear_lamp(m, rx, 0.86, 1.04, 2.48, 2.60, MAT_LAMP_TAIL, "roof_tail_l", imp=1.4)
  _add_rear_lamp(m, rx, -1.04, -0.86, 2.48, 2.60, MAT_LAMP_TAIL, "roof_tail_r", imp=1.4)
  # Warm rear-window interior lamp!
  cab_pos = (rx - 0.03, 0.0, 1.88)
  _add_cabin_window_lamp(m, *cab_pos, r=0.12)

  extra_tags = [
      TagDef("roof_tail_l", "body", (rx - 0.04, 0.95, 2.54), (-1, 0, 0)),
      TagDef("roof_tail_r", "body", (rx - 0.04, -0.95, 2.54), (-1, 0, 0)),
  ]
  extra_lamps = [
      LampDef("roof_tail_l", (1.0, 0.16, 0.10), 0.28, LAMP_TAIL, mirrors=False),
      LampDef("roof_tail_r", (1.0, 0.16, 0.10), 0.28, LAMP_TAIL, mirrors=False),
  ]

  tags, lamps = _make_traffic_tags_lamps(
      fx, rx, 0.80, 0.72, 0.96, 0.73, 0.96, 0.91, 0.96, 0.56, 0.61, cab_pos,
      fx_w, rx_w, tr, extra_tags=extra_tags, extra_lamps=extra_lamps, tail_size=0.38,
  )
  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]

  def bus_extra(P, N, part, rgb, shine, is_paint, n1, n2):
    # Cream upper coach roof band above z = 1.28, keeping lower body repaintable!
    is_b = (part == MAT_BODY)
    upper = is_b & (P[:, 2] > 1.28)
    rgb[upper] = np.array([0.88, 0.85, 0.76])
    is_paint[upper] = False

    # Warm glowing yellow passenger window strip along BOTH sides (framed by dark mullions!).
    on_side = is_b & (np.abs(N[:, 1]) > 0.5) & (P[:, 2] > 1.34) & (P[:, 2] < 2.30) & (P[:, 0] > -3.98) & (P[:, 0] < 3.94)
    if np.any(on_side):
      px = P[on_side, 0]
      pz = P[on_side, 2]
      frame = (pz < 1.40) | (pz > 2.24) | (np.abs(((px + 4.1) % 1.15) - 0.08) < 0.09)
      all_idx = np.where(on_side)[0]
      rgb[all_idx[frame]] = np.array([0.14, 0.16, 0.20])
      rgb[all_idx[~frame]] = np.array([0.98, 0.80, 0.38])
      shine[all_idx[~frame]] = 24
      is_paint[all_idx] = False

    # Lit front destination box + big front coach windscreen + glowing rear window!
    on_front = is_b & (N[:, 0] > 0.5)
    win_f = on_front & (P[:, 2] > 1.32) & (P[:, 2] < 2.24) & (np.abs(P[:, 1]) < 0.96)
    rgb[win_f] = np.array([0.22, 0.28, 0.36])
    is_paint[win_f] = False
    dest = on_front & (P[:, 2] > 2.34) & (P[:, 2] < 2.56) & (np.abs(P[:, 1]) < 0.65)
    rgb[dest] = np.array([1.0, 0.80, 0.32])
    shine[dest] = 24
    is_paint[dest] = False

    on_rear = is_b & (N[:, 0] < -0.5) & (P[:, 2] > 1.48) & (P[:, 2] < 2.22) & (np.abs(P[:, 1]) < 0.86)
    rgb[on_rear] = np.array([0.62, 0.48, 0.26])
    shine[on_rear] = 16
    is_paint[on_rear] = False

  paint = _make_standard_paint((0.20, 0.46, 0.52), wc, wr, extra_fn=bus_extra, spokes=6)
  return Figure("bus", m, sk, paint, standard_car_anims(pitch_brake=2.2, pitch_accel=-1.8, roll_drift=5.5),
                tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=2.10, height=2.76)


def build_milk():
  """Build `milk`: small coastal milk lorry with wooden-slat flatbed and gleaming churns (~265 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.28, -1.24, 0.78, 0.36, 0.24
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.56)
  m = Mesh()

  # Narrow cab forward [0.40 .. 2.08] + flat wooden tray behind [-2.18 .. 0.38].
  # Build the wooden flatbed platform + side slats first.
  m.merge(box((-0.88, 0.0, 0.76), (2.56, 1.82, 0.14), bone="body", part=MAT_WOOD, smooth=True, importance=1.2))
  for sgn in (1.0, -1.0):
    # Wooden side stakes/rail along bed edges (double-sided planks = 2 tris each).
    m.merge(quad_strip([(-2.14, sgn * 0.90, 0.83), (0.36, sgn * 0.90, 0.83)],
                       [(-2.14, sgn * 0.90, 1.20), (0.36, sgn * 0.90, 1.20)],
                       bone="body", part=MAT_WOOD, flags=TRI_BOTH, importance=1.0))
  # Low rear wooden tailgate bar.
  m.merge(quad_strip([(-2.16, 0.90, 0.83), (-2.16, -0.90, 0.83)],
                     [(-2.16, 0.90, 1.12), (-2.16, -0.90, 1.12)],
                     bone="body", part=MAT_WOOD, flags=TRI_BOTH, importance=1.0))

  # Six gleaming steel milk churns standing in two rows on the flatbed (5-sided tapered drums = 10 tris each)!
  for cx in (-1.68, -0.92, -0.18):
    for cy in (0.42, -0.42):
      m.merge(rod((cx, cy, 0.83), (cx, cy, 1.46), r0=0.22, r1=0.14, sides=5,
                  cap_start=False, cap_end=True, bone="body", part=MAT_CHURN,
                  flags=TRI_SHINY, smooth=True, importance=1.1))

  # Cute boxy forward cab [0.40 .. 2.08].
  cab_slices = [
      (0.40, 0.78, 0.34, 0.84, 0.92, 0.78, 1.04, True),
      (1.48, 0.78, 0.34, 0.84, 0.92, 0.78, 1.04, True),
      (1.88, 0.76, 0.34, 0.82, 0.86, 0.75, 0.96, False),
      (2.10, 0.72, 0.36, 0.78, 0.78, 0.70, 0.86, False),
  ]
  add_car_hull(m, cab_slices, bone="body")
  add_car_greenhouse(m, 1.80, 1.38, 0.44, 0.40, 1.02, 1.72, 0.77, 0.70,
                     bone="body", c_pillar_w=0.12, has_b_pillar=False, glass=True)

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww, sides=8)
  rx, fx = -2.18, 2.10
  _add_front_lamps(m, fx, 0.56, 0.64, hw=0.10, hh=0.07)

  # Low underslung rear lorry lamps tucked beneath the wooden bed (z = 0.52)!
  _add_rear_lamp(m, rx, 0.54, 0.74, 0.46, 0.58, MAT_LAMP_TAIL, "tail_l")
  _add_rear_lamp(m, rx, -0.74, -0.54, 0.46, 0.58, MAT_LAMP_TAIL, "tail_r")
  _add_rear_lamp(m, rx, 0.38, 0.52, 0.46, 0.58, MAT_LAMP_BRAKE, "brake_l")
  _add_rear_lamp(m, rx, -0.52, -0.38, 0.46, 0.58, MAT_LAMP_BRAKE, "brake_r")
  _add_rear_lamp(m, rx, 0.75, 0.86, 0.46, 0.58, MAT_LAMP_BLINK, "blink_rl")
  _add_rear_lamp(m, rx, -0.86, -0.75, 0.46, 0.58, MAT_LAMP_BLINK, "blink_rr")
  _add_rear_lamp(m, rx, -0.14, 0.14, 0.46, 0.55, MAT_LAMP_REV, "reverse")
  # Warm small lamp in the cab's rear window, shining between the churns!
  cab_pos = (0.36, 0.0, 1.44)
  _add_cabin_window_lamp(m, *cab_pos, r=0.075)

  tags, lamps = _make_traffic_tags_lamps(
      fx, rx, 0.56, 0.64, 0.64, 0.52, 0.45, 0.52, 0.80, 0.52, 0.50, cab_pos,
      fx_w, rx_w, tr, tail_size=0.30,
  )
  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]

  def milk_extra(P, N, part, rgb, shine, is_paint, n1, n2):
    is_w = (part == MAT_WOOD)
    if np.any(is_w):
      plank = (np.sin(P[is_w, 2] * 34.0) > 0.75).astype(np.float64)
      rgb[is_w] = np.array([0.56, 0.40, 0.25]) * (1.0 - 0.32 * plank[:, None]) + (n2[is_w, None] - 0.5) * 0.06
    is_c = (part == MAT_CHURN)
    if np.any(is_c):
      # Gleaming tinned-steel milk churns with blue dairy band around the shoulder!
      band = (P[is_c, 2] > 1.24) & (P[is_c, 2] < 1.32)
      rgb[is_c] = np.where(band[:, None], np.array([0.24, 0.48, 0.78]), np.array([0.82, 0.84, 0.88]))

  paint = _make_standard_paint((0.36, 0.58, 0.78), wc, wr, extra_fn=milk_extra, spokes=4)
  return Figure("milk", m, sk, paint, standard_car_anims(roll_drift=6.6), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=1.15, height=1.76)


def build_taxi():
  """Build `taxi`: classic city cab saloon with glowing TAXI roof sign and checker stripe (~255 tris)."""
  fx_w, rx_w, tr, wr, ww = 1.34, -1.28, 0.78, 0.34, 0.23
  sk = make_car_skeleton(fx_w, rx_w, tr, wr, body_z=0.50)
  m = Mesh()

  slices = [
      (-2.16, 0.78, 0.25, 0.87, 0.73, 0.79, 0.81, False),
      (-1.36, 0.82, 0.23, 0.90, 0.75, 0.82, 0.82, False),
      (-1.00, 0.82, 0.22, 0.89, 0.75, 0.82, 0.81, True),
      (0.62,  0.82, 0.22, 0.89, 0.74, 0.82, 0.80, True),
      (1.48,  0.80, 0.23, 0.88, 0.72, 0.79, 0.77, False),
      (2.16,  0.75, 0.25, 0.81, 0.63, 0.73, 0.69, False),
  ]
  add_car_hull(m, slices, bone="body")
  add_car_greenhouse(m, 0.62, 0.16, -0.78, -1.16, 0.81, 1.37, 0.82, 0.66,
                     bone="body", c_pillar_w=0.16, has_b_pillar=True, glass=True)
  _add_simple_cabin_floor(m, -1.06, 0.54, 0.76, 0.30)

  # Glowing roof TAXI sign box (smooth=True -> 8 verts, 12 tris, lit with `sign` lamp!).
  m.merge(wedge((-0.24, 0.0, 1.46), (0.20, 0.52, 0.14), top_scale=(0.76, 0.86),
                bone="body", part=MAT_TAXI_SIGN, smooth=True, lamp="sign", importance=1.5))

  add_four_wheels(m, fx_w, rx_w, tr, wr, ww)
  rx, fx = slices[0][0], slices[-1][0]
  _add_bumpers(m, rx, fx, 0.82, 0.78)
  _add_front_lamps(m, fx, 0.54, 0.56)

  _add_rear_lamp(m, rx, 0.50, 0.78, 0.60, 0.72, MAT_LAMP_TAIL, "tail_l")
  _add_rear_lamp(m, rx, -0.78, -0.50, 0.60, 0.72, MAT_LAMP_TAIL, "tail_r")
  _add_rear_lamp(m, rx, 0.34, 0.49, 0.60, 0.72, MAT_LAMP_BRAKE, "brake_l")
  _add_rear_lamp(m, rx, -0.49, -0.34, 0.60, 0.72, MAT_LAMP_BRAKE, "brake_r")
  _add_rear_lamp(m, rx, 0.79, 0.86, 0.60, 0.72, MAT_LAMP_BLINK, "blink_rl")
  _add_rear_lamp(m, rx, -0.86, -0.79, 0.60, 0.72, MAT_LAMP_BLINK, "blink_rr")
  _add_rear_lamp(m, rx, -0.14, 0.14, 0.54, 0.62, MAT_LAMP_REV, "reverse")
  cab_pos = (-1.04, 0.0, 0.99)
  _add_cabin_window_lamp(m, *cab_pos)

  extra_tags = [TagDef("sign", "body", (-0.24, 0.0, 1.47), (-1, 0, 0))]
  extra_lamps = [LampDef("sign", (1.0, 0.88, 0.34), 0.30, LAMP_CABIN, mirrors=False)]

  tags, lamps = _make_traffic_tags_lamps(
      fx, rx, 0.54, 0.56, 0.64, 0.66, 0.42, 0.66, 0.82, 0.66, 0.58, cab_pos,
      fx_w, rx_w, tr, extra_tags=extra_tags, extra_lamps=extra_lamps, tail_size=0.31,
  )
  wc = [(fx_w, tr, wr), (fx_w, -tr, wr), (rx_w, tr, wr), (rx_w, -tr, wr)]

  def taxi_extra(P, N, part, rgb, shine, is_paint, n1, n2):
    # Classic black-and-white checker stripe along both flanks!
    chk = (part == MAT_BODY) & (np.abs(N[:, 1]) > 0.5) & (P[:, 2] > 0.58) & (P[:, 2] < 0.70) & (P[:, 0] > -1.85) & (P[:, 0] < 1.85)
    if np.any(chk):
      cx = np.floor(P[chk, 0] / 0.10).astype(np.int32)
      cz = np.floor((P[chk, 2] - 0.58) / 0.06).astype(np.int32)
      wht = ((cx + cz) & 1) == 0
      rgb[chk] = np.where(wht[:, None], np.array([0.94, 0.94, 0.92]), np.array([0.10, 0.10, 0.12]))
      is_paint[chk] = False
    is_sg = (part == MAT_TAXI_SIGN)
    if np.any(is_sg):
      rgb[is_sg] = np.array([1.0, 0.86, 0.30])
      shine[is_sg] = 0

  paint = _make_standard_paint((0.90, 0.70, 0.16), wc, wr, extra_fn=taxi_extra, spokes=5)
  return Figure("taxi", m, sk, paint, standard_car_anims(), tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=1.05, height=1.52)
