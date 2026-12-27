"""Sculpt and animate `twin`: the same fastback coupe as `seven`, factory-new and occupied.

Identical outer hull, lamps, tags, parts, and driving poses to `seven`, with fresh clean
single-colour paint across both doors (no mismatched door, no side scratch, no grime).
Inside the glass cabin: a driver with dark hair, neck scarf, and dark driving gloves on
the wheel, beside a passenger holding a white note pad.
"""

import math
import numpy as np
from sculpt import (
    Mesh, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_FOG, LAMP_ROOF, LAMP_TAIL, LAMP_BRAKE, LAMP_BLINK, LAMP_REVERSE,
    box, wedge, rod, quad_strip,
    fbm3,
)
from _car_common import (
    MAT_BODY, MAT_TRIM, MAT_CHROME, MAT_GLASS, MAT_UNDER, MAT_UPGRADE, MAT_SEAT, MAT_DASH,
    MAT_LAMP_HEAD, MAT_LAMP_FOG, MAT_LAMP_ROOF, MAT_LAMP_TAIL, MAT_LAMP_BRAKE,
    MAT_LAMP_BLINK, MAT_LAMP_REV,
    make_car_skeleton, standard_car_anims, add_four_wheels,
    add_car_hull, add_car_greenhouse, add_lamp_quad,
    mask_hand_painted_7, paint_wheel_materials, paint_standard_lamps_and_glass,
)

MAT_HAIR = 40
MAT_SKIN = 41
MAT_SCARF = 42
MAT_COAT = 43
MAT_PAD = 44


def build():
  """Construct the factory-new occupied `twin` fastback coupe Figure (~400 triangles)."""
  front_x, rear_x = 1.32, -1.28
  track_half, wheel_r, wheel_w = 0.81, 0.355, 0.275

  sk = make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.52)
  sk.add("wing", "body", (-1.94, 0.0, 0.84))

  m = Mesh()

  # --- Exact Same Low Fastback Wedge Hull as `seven`, Both Doors One Clean Colour ---
  slices = [
      (-2.14, 0.84, 0.27, 0.93, 0.72, 0.83, 0.84, False),
      (-1.58, 0.88, 0.23, 0.96, 0.74, 0.85, 0.82, False),
      (-1.14, 0.88, 0.21, 0.94, 0.73, 0.83, 0.80, True),
      (0.54,  0.86, 0.21, 0.91, 0.70, 0.81, 0.77, True),
      (1.48,  0.85, 0.22, 0.90, 0.65, 0.78, 0.72, False),
      (2.18,  0.76, 0.23, 0.82, 0.52, 0.70, 0.58, False),
  ]
  add_car_hull(m, slices, bone="body", door_x_range=None)
  add_car_greenhouse(m, 0.54, 0.04, -0.78, -1.48, 0.78, 1.19, 0.81, 0.62,
                     bone="body", c_pillar_w=0.17, has_b_pillar=True, glass=True)

  # --- Cabin Interior & Two Occupants Visible Through the Glass ---
  cabin_x0, cabin_x1, floor_z, belt_z, half_w = -1.34, 0.48, 0.29, 0.78, 0.74
  p0 = m.add_vert((cabin_x0, -half_w * 0.92, floor_z), bone="body")
  p1 = m.add_vert((cabin_x0, half_w * 0.92, floor_z), bone="body")
  p2 = m.add_vert((cabin_x1, half_w * 0.92, floor_z), bone="body")
  p3 = m.add_vert((cabin_x1, -half_w * 0.92, floor_z), bone="body")
  m.add_quad(p0, p1, p2, p3, part=MAT_UNDER, importance=0.4)

  dash_x = cabin_x1 - 0.14
  m.merge(wedge((dash_x, 0.0, belt_z - 0.09), (0.26, half_w * 1.72, 0.20),
                top_scale=(0.82, 0.96), bone="body", part=MAT_DASH, smooth=True, importance=0.6))

  # Steering wheel on left (+y) side (pentagonal ring = 10 tris).
  sw_y, sw_x, sw_z, rim_r = half_w * 0.44, dash_x - 0.22, belt_z - 0.02, 0.155
  pts_out, pts_in = [], []
  for k in range(6):
    a = 2.0 * math.pi * (k % 5) / 5.0
    cy, cz = math.cos(a), math.sin(a)
    pts_out.append((sw_x - cz * 0.055, sw_y + cy * rim_r, sw_z + cz * rim_r * 0.92))
    pts_in.append((sw_x - cz * 0.044, sw_y + cy * (rim_r * 0.72), sw_z + cz * (rim_r * 0.72) * 0.92))
  m.merge(quad_strip(pts_out, pts_in, bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.5))

  # Two bucket seat backrests.
  seat_x = -0.50
  for sgn in (1.0, -1.0):
    m.merge(wedge((seat_x - 0.08, sgn * half_w * 0.44, floor_z + 0.36), (0.14, 0.38, 0.56),
                  top_scale=(0.76, 0.80), rot=(0.0, -14.0, 0.0),
                  bone="body", part=MAT_SEAT, smooth=True, importance=0.8))

  # Driver (+y): shoulders + warm neck scarf + swept dark hair/head + dark leather gloves on the wheel!
  dy = half_w * 0.44
  m.merge(wedge((-0.34, dy, 0.72), (0.24, 0.34, 0.26), top_scale=(0.82, 0.86),
                bone="body", part=MAT_COAT, smooth=True, importance=1.0))
  # Warm scarf around neck + flowing hair & head clearly silhouetted behind the windscreen & rear glass!
  m.merge(wedge((-0.34, dy, 0.86), (0.18, 0.22, 0.09), top_scale=(0.90, 0.90),
                bone="body", part=MAT_SCARF, smooth=True, importance=1.1))
  m.merge(wedge((-0.34, dy, 1.00), (0.24, 0.22, 0.22), top_scale=(0.82, 0.84),
                bone="body", part=MAT_HAIR, smooth=True, importance=1.4))
  # Two dark leather driving gloves gripping the steering wheel at 10-and-2!
  for gs in (1.0, -1.0):
    m.merge(box((sw_x - 0.02, sw_y + gs * 0.13, sw_z + 0.09), (0.09, 0.08, 0.08),
                bone="body", part=MAT_TRIM, smooth=True, importance=0.7))

  # Passenger (-y): seated companion with bright white route-note pad held up!
  py = -half_w * 0.44
  m.merge(wedge((-0.34, py, 0.72), (0.24, 0.34, 0.26), top_scale=(0.82, 0.86),
                bone="body", part=MAT_COAT, smooth=True, importance=0.9))
  m.merge(wedge((-0.34, py, 0.99), (0.22, 0.20, 0.21), top_scale=(0.86, 0.86),
                bone="body", part=MAT_SKIN, smooth=True, importance=1.2))
  # Crisp bright white pad held forward in front of the passenger!
  m.merge(quad_strip([(0.02, py - 0.11, 0.68), (0.02, py + 0.11, 0.68)],
                     [(-0.06, py - 0.11, 0.88), (-0.06, py + 0.11, 0.88)],
                     bone="body", part=MAT_PAD, flags=TRI_BOTH, importance=1.3))

  # --- Four Wheels (same swappable spin & magnet rim rings) ---
  add_four_wheels(
      m, front_x, rear_x, track_half, wheel_r, wheel_w,
      sides=8, rim_ratio=0.66, dish=0.035,
      vis_still="wheel_still", vis_spin="wheel_spin",
      vis_magnet="magnets", rear_scale=1.04,
  )

  # --- Bumpers & Twin Exhausts ---
  rx, fx = slices[0][0], slices[-1][0]
  m.merge(quad_strip([(rx - 0.07, 0.86, 0.28), (rx - 0.07, -0.86, 0.28)],
                     [(rx - 0.07, 0.86, 0.39), (rx - 0.07, -0.86, 0.39)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.5))
  m.merge(quad_strip([(fx + 0.07, -0.78, 0.26), (fx + 0.07, 0.78, 0.26)],
                     [(fx + 0.07, -0.78, 0.36), (fx + 0.07, 0.78, 0.36)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.5))
  for sgn in (1.0, -1.0):
    m.merge(rod((rx + 0.06, sgn * 0.48, 0.23), (rx - 0.09, sgn * 0.48, 0.23),
                r0=0.036, r1=0.038, sides=3, cap_start=False, cap_end=False,
                bone="body", part=MAT_CHROME, smooth=True, importance=0.4))

  # --- Identical Front & Rear Lamps + Optional Parts ---
  fz = 0.49
  hy_out, hy_in = 0.63, 0.38
  for sgn, hl, fl, bl in ((1.0, "head_l", "fog_l", "blink_fl"), (-1.0, "head_r", "fog_r", "blink_fr")):
    y0, y1 = sgn * hy_out - 0.10, sgn * hy_out + 0.10
    add_lamp_quad(m, (fx + 0.014, y0, fz - 0.06), (fx + 0.014, y0, fz + 0.06),
                  (fx + 0.014, y1, fz + 0.06), (fx + 0.014, y1, fz - 0.06),
                  part=MAT_LAMP_HEAD, lamp=hl)
    y0, y1 = sgn * hy_in - 0.08, sgn * hy_in + 0.08
    add_lamp_quad(m, (fx + 0.016, y0, fz - 0.052), (fx + 0.016, y0, fz + 0.052),
                  (fx + 0.016, y1, fz + 0.052), (fx + 0.016, y1, fz - 0.052),
                  part=MAT_LAMP_FOG, lamp=fl)
    y0, y1 = sgn * 0.72 - 0.06, sgn * 0.72 + 0.06
    add_lamp_quad(m, (fx + 0.015, y0, fz - 0.115), (fx + 0.015, y0, fz - 0.072),
                  (fx + 0.015, y1, fz - 0.072), (fx + 0.015, y1, fz - 0.115),
                  part=MAT_LAMP_BLINK, lamp=bl, importance=1.0)

  tz = 0.70
  def rear_lamp(y_lo, y_hi, z_lo, z_hi, part_id, lname):
    add_lamp_quad(m, (rx - 0.015, y_hi, z_lo), (rx - 0.015, y_hi, z_hi),
                  (rx - 0.015, y_lo, z_hi), (rx - 0.015, y_lo, z_lo),
                  part=part_id, lamp=lname, importance=1.6)

  rear_lamp(0.40, 0.80, tz - 0.052, tz + 0.025, MAT_LAMP_TAIL, "tail_l")
  rear_lamp(-0.80, -0.40, tz - 0.052, tz + 0.025, MAT_LAMP_TAIL, "tail_r")
  rear_lamp(0.36, 0.72, tz + 0.030, tz + 0.072, MAT_LAMP_BRAKE, "brake_l")
  rear_lamp(-0.72, -0.36, tz + 0.030, tz + 0.072, MAT_LAMP_BRAKE, "brake_r")
  rear_lamp(0.81, 0.90, tz - 0.052, tz + 0.055, MAT_LAMP_BLINK, "blink_rl")
  rear_lamp(-0.90, -0.81, tz - 0.052, tz + 0.055, MAT_LAMP_BLINK, "blink_rr")
  rear_lamp(-0.14, 0.14, 0.44, 0.50, MAT_LAMP_REV, "reverse")
  MAT_REAR_7 = 47
  b0 = m.add_vert((rx - 0.014, 0.24, 0.54), bone="body")
  b1 = m.add_vert((rx - 0.014, 0.24, 0.80), bone="body")
  b2 = m.add_vert((rx - 0.014, -0.24, 0.80), bone="body")
  b3 = m.add_vert((rx - 0.014, -0.24, 0.54), bone="body")
  m.add_quad(b0, b1, b2, b3, part=MAT_REAR_7, flags=TRI_SHINY, importance=16.0)

  # Optional roof bar, skirt, and wing (matching seven's parts identically!).
  bar_x, bar_z = -0.06, 1.24
  m.merge(quad_strip([(bar_x - 0.035, -0.58, bar_z), (bar_x - 0.035, 0.58, bar_z)],
                     [(bar_x + 0.035, -0.58, bar_z), (bar_x + 0.035, 0.58, bar_z)],
                     bone="body", part=MAT_UPGRADE, flags=TRI_BOTH, vis="roof_bar", importance=0.5))
  roof_ys = [0.42, 0.15, -0.15, -0.42]
  for idx, ry in enumerate(roof_ys):
    add_lamp_quad(m, (bar_x + 0.04, ry - 0.085, bar_z - 0.005), (bar_x + 0.04, ry - 0.085, bar_z + 0.095),
                  (bar_x + 0.04, ry + 0.085, bar_z + 0.095), (bar_x + 0.04, ry + 0.085, bar_z - 0.005),
                  bone="body", part=MAT_LAMP_ROOF, flags=TRI_BOTH, lamp=f"roof_{idx + 1}", vis="roof_bar")

  sk_pts_top = [(rx - 0.02, 0.85, 0.27), (rx - 0.02, -0.85, 0.27),
                (fx + 0.02, -0.78, 0.24), (fx + 0.02, 0.78, 0.24), (rx - 0.02, 0.85, 0.27)]
  sk_pts_bot = [(rx - 0.09, 0.96, 0.11), (rx - 0.09, -0.96, 0.11),
                (fx + 0.12, -0.90, 0.09), (fx + 0.12, 0.90, 0.09), (rx - 0.09, 0.96, 0.11)]
  m.merge(quad_strip(sk_pts_bot, sk_pts_top, bone="body", part=MAT_UPGRADE,
                     flags=TRI_BOTH, smooth=False, vis="skirt", importance=0.6))

  for sgn in (1.0, -1.0):
    p0 = m.add_vert((-1.86, sgn * 0.46, 0.83), bone="wing")
    p1 = m.add_vert((-2.04, sgn * 0.46, 0.83), bone="wing")
    p2 = m.add_vert((-2.14, sgn * 0.46, 1.07), bone="wing")
    p3 = m.add_vert((-1.96, sgn * 0.46, 1.07), bone="wing")
    m.add_quad(p0, p1, p2, p3, part=MAT_UPGRADE, flags=TRI_BOTH, vis="wing", importance=0.5)
    e0 = m.add_vert((-1.94, sgn * 0.94, 1.03), bone="wing")
    e1 = m.add_vert((-2.22, sgn * 0.94, 1.05), bone="wing")
    e2 = m.add_vert((-2.22, sgn * 0.94, 1.17), bone="wing")
    e3 = m.add_vert((-1.96, sgn * 0.94, 1.15), bone="wing")
    m.add_quad(e0, e1, e2, e3, part=MAT_BODY, flags=TRI_SHINY | TRI_BOTH, vis="wing", importance=0.7)
  w_f = [(-1.96, -0.94, 1.08), (-1.92, 0.0, 1.09), (-1.96, 0.94, 1.08)]
  w_r = [(-2.22, -0.94, 1.13), (-2.18, 0.0, 1.14), (-2.22, 0.94, 1.13)]
  m.merge(quad_strip(w_r, w_f, bone="wing", part=MAT_BODY,
                     flags=TRI_SHINY | TRI_BOTH, smooth=True, vis="wing", importance=1.0))

  tags = [
      TagDef("head_l", "body", (fx + 0.04, hy_out, fz), (1, 0, 0)),
      TagDef("head_r", "body", (fx + 0.04, -hy_out, fz), (1, 0, 0)),
      TagDef("fog_l", "body", (fx + 0.04, hy_in, fz), (1, 0, 0)),
      TagDef("fog_r", "body", (fx + 0.04, -hy_in, fz), (1, 0, 0)),
      TagDef("roof_1", "body", (bar_x + 0.06, roof_ys[0], bar_z + 0.045), (1, 0, 0)),
      TagDef("roof_2", "body", (bar_x + 0.06, roof_ys[1], bar_z + 0.045), (1, 0, 0)),
      TagDef("roof_3", "body", (bar_x + 0.06, roof_ys[2], bar_z + 0.045), (1, 0, 0)),
      TagDef("roof_4", "body", (bar_x + 0.06, roof_ys[3], bar_z + 0.045), (1, 0, 0)),
      TagDef("tail_l", "body", (rx - 0.04, 0.62, tz - 0.01), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -0.62, tz - 0.01), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, 0.54, tz + 0.05), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -0.54, tz + 0.05), (-1, 0, 0)),
      TagDef("blink_fl", "body", (fx + 0.04, 0.72, fz - 0.095), (1, 0.3, 0)),
      TagDef("blink_fr", "body", (fx + 0.04, -0.72, fz - 0.095), (1, -0.3, 0)),
      TagDef("blink_rl", "body", (rx - 0.04, 0.86, tz), (-1, 0.2, 0)),
      TagDef("blink_rr", "body", (rx - 0.04, -0.86, tz), (-1, -0.2, 0)),
      TagDef("reverse", "body", (rx - 0.04, 0.0, 0.47), (-1, 0, 0)),
      TagDef("exhaust_l", "body", (rx - 0.10, 0.48, 0.24), (-1, 0, -0.05)),
      TagDef("exhaust_r", "body", (rx - 0.10, -0.48, 0.24), (-1, 0, -0.05)),
      TagDef("wheel_fl", "wheel_fl", (front_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (front_x, -track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "wheel_rl", (rear_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rr", "wheel_rr", (rear_x, -track_half, 0.04), (1, 0, 0)),
  ]
  lamps = [
      LampDef("head_l", (1.0, 0.96, 0.84), 0.36, LAMP_HEAD),
      LampDef("head_r", (1.0, 0.96, 0.84), 0.36, LAMP_HEAD),
      LampDef("fog_l", (1.0, 0.86, 0.42), 0.30, LAMP_FOG),
      LampDef("fog_r", (1.0, 0.86, 0.42), 0.30, LAMP_FOG),
      LampDef("roof_1", (1.0, 0.96, 0.80), 0.30, LAMP_ROOF, mirrors=False),
      LampDef("roof_2", (1.0, 0.96, 0.80), 0.30, LAMP_ROOF, mirrors=False),
      LampDef("roof_3", (1.0, 0.96, 0.80), 0.30, LAMP_ROOF, mirrors=False),
      LampDef("roof_4", (1.0, 0.96, 0.80), 0.30, LAMP_ROOF, mirrors=False),
      LampDef("tail_l", (1.0, 0.14, 0.08), 0.36, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.14, 0.08), 0.36, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.16, 0.10), 0.34, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.16, 0.10), 0.34, LAMP_BRAKE),
      LampDef("blink_fl", (1.0, 0.60, 0.08), 0.24, LAMP_BLINK),
      LampDef("blink_fr", (1.0, 0.60, 0.08), 0.24, LAMP_BLINK),
      LampDef("blink_rl", (1.0, 0.60, 0.08), 0.26, LAMP_BLINK),
      LampDef("blink_rr", (1.0, 0.60, 0.08), 0.26, LAMP_BLINK),
      LampDef("reverse", (0.94, 0.96, 1.0), 0.24, LAMP_REVERSE),
  ]
  parts = [
      PartDef("wheel_still", default_on=True),
      PartDef("wheel_spin", default_on=False),
      PartDef("roof_bar", default_on=False),
      PartDef("magnets", default_on=False),
      PartDef("skirt", default_on=False),
      PartDef("wing", default_on=False),
  ]
  wc = [
      (front_x, track_half, wheel_r), (front_x, -track_half, wheel_r),
      (rear_x, track_half, wheel_r * 1.04), (rear_x, -track_half, wheel_r * 1.04),
  ]

  def paint(P, N, part, hidden):
    """Shade clean single-colour factory paint, crisp 7 markings, and cabin occupants."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n2 = fbm3(P, scale=14.0, octaves=2, seed=59)
    # Clean, rich showroom oxide-crimson (no mismatched door, no grime, no scratch!).
    fresh_paint = np.array([0.84, 0.21, 0.15])
    num_col = np.array([0.97, 0.95, 0.88])

    is_body = (part == MAT_BODY)
    rgb[is_body] = fresh_paint
    is_paint[is_body] = True

    rear_band = is_body & (P[:, 0] < rx + 0.05) & (N[:, 0] < -0.5) & (P[:, 2] > 0.58) & (P[:, 2] < 0.79)
    rgb[rear_band] = np.array([0.12, 0.11, 0.14])
    is_paint[rear_band] = False

    door_seam = is_body & (np.abs(N[:, 1]) > 0.4) & (
        (np.abs(P[:, 0] - (-0.82)) < 0.015) | (np.abs(P[:, 0] - 0.52) < 0.015)
    )
    rgb[door_seam] *= 0.45
    rub = is_body & (np.abs(N[:, 1]) > 0.5) & (np.abs(P[:, 2] - 0.36) < 0.022) & (P[:, 0] > -1.75) & (P[:, 0] < 1.75)
    rgb[rub] = np.array([0.12, 0.12, 0.14])
    is_paint[rub] = False

    # Crisp clean '7' on both doors, boot deck, and rear transom.
    on_door = is_body & (np.abs(N[:, 1]) > 0.5) & (P[:, 0] > -0.68) & (P[:, 0] < 0.34) & (P[:, 2] > 0.36) & (P[:, 2] < 0.72)
    if np.any(on_door):
      u_d = np.where(P[on_door, 1] > 0, -(P[on_door, 0] + 0.16) / 0.24, (P[on_door, 0] + 0.16) / 0.24)
      v_d = (P[on_door, 2] - 0.54) / 0.16
      idx = np.where(on_door)[0][mask_hand_painted_7(u_d, v_d) > 0.5]
      rgb[idx] = num_col
      is_paint[idx] = False

    on_boot = is_body & (P[:, 0] < -1.48) & (np.abs(P[:, 1]) < 0.30) & (N[:, 2] > 0.55)
    if np.any(on_boot):
      u_b = -P[on_boot, 1] / 0.20
      v_b = (P[on_boot, 0] + 1.80) / 0.22
      idx = np.where(on_boot)[0][mask_hand_painted_7(u_b, v_b) > 0.5]
      rgb[idx] = num_col
      is_paint[idx] = False

    is_r7 = (part == MAT_REAR_7)
    if np.any(is_r7):
      rgb[is_r7] = np.array([0.12, 0.11, 0.14])
      u_r = -P[is_r7, 1] / 0.155
      v_r = (P[is_r7, 2] - 0.67) / 0.112
      idx = np.where(is_r7)[0][mask_hand_painted_7(u_r, v_r) > 0.5]
      rgb[idx] = num_col

    # Occupant colours (hair, warm scarf, skin, dark coat, bright white note pad).
    rgb[part == MAT_HAIR] = np.array([0.14, 0.10, 0.09])
    # Front of driver head slightly lighter face tone so she reads clearly through windscreen!
    drv_face = (part == MAT_HAIR) & (N[:, 0] > 0.45) & (P[:, 2] < 1.04)
    rgb[drv_face] = np.array([0.84, 0.68, 0.56])
    rgb[part == MAT_SKIN] = np.array([0.82, 0.66, 0.54])
    nav_top = (part == MAT_SKIN) & (P[:, 2] > 1.03)
    rgb[nav_top] = np.array([0.42, 0.40, 0.38])
    rgb[part == MAT_SCARF] = np.array([0.94, 0.78, 0.38])
    rgb[part == MAT_COAT] = np.array([0.22, 0.24, 0.28])
    rgb[part == MAT_PAD] = np.array([0.96, 0.96, 0.92])
    shine[part == MAT_PAD] = 16
    rgb[part == MAT_UPGRADE] = np.array([0.16, 0.17, 0.20]) + (n2[part == MAT_UPGRADE, None] - 0.5) * 0.03

    paint_wheel_materials(P, N, part, rgb, shine, wc, wheel_r, rim_col=(0.86, 0.86, 0.88), spokes=5)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine, glass_tint=(0.24, 0.34, 0.44))

    non_lamp = (part < 20) & (part != MAT_GLASS) & (part != 9)
    rgb[non_lamp] *= (1.0 - 0.18 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = standard_car_anims(pitch_brake=3.8, pitch_accel=-3.2, roll_drift=6.0, steer_deg=24.0, squat_land=-0.10)
  anims.append(AnimDef("wing_fold", [{"wing": (0.0, 58.0, 0.0), "wing.pos": (0.14, 0.0, -0.18)}], ticks=6, loop=False))
  anims.append(AnimDef("wing_glide", [{"body": (0.0, -4.5, 0.0), "wing": (0.0, -14.0, 0.0), "wing.pos": (0.0, 0.0, 0.06)}], ticks=6, loop=False))

  return Figure(
      "twin", m, sk, paint, anims,
      tags=tags, lamps=lamps, parts=parts,
      skin_size=128, radius=1.05, height=1.24,
  )
