"""Sculpt and animate `odette`: a sleek pearl-white open cabriolet with an old lady and flying scarf.

Low, long-bonneted European roadster with chrome beltline trim, a raked glass windscreen,
burgundy leather cockpit, folded rear tonneau, and signature long low-set ruby tail lamps
hugging the rear bumper. Odette sits upright at the wheel in silver hair and driving coat
while a bright crimson-apricot silk scarf streams behind her across 4 waving poses.
"""

import math
import numpy as np
from sculpt import (
    Mesh, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_FOG, LAMP_TAIL, LAMP_BRAKE, LAMP_BLINK, LAMP_REVERSE,
    box, wedge, rod, quad_strip, cloth_grid,
    fbm3, smoothstep,
)
from _car_common import (
    MAT_BODY, MAT_TRIM, MAT_CHROME, MAT_GLASS, MAT_UNDER, MAT_SEAT, MAT_DASH,
    MAT_LAMP_HEAD, MAT_LAMP_FOG, MAT_LAMP_TAIL, MAT_LAMP_BRAKE, MAT_LAMP_BLINK, MAT_LAMP_REV,
    make_car_skeleton, standard_car_anims, add_four_wheels,
    add_car_hull, add_lamp_quad, add_window_quad,
    paint_wheel_materials, paint_standard_lamps_and_glass,
)

MAT_SCARF = 40
MAT_HAIR = 41
MAT_COAT = 42
MAT_SKIN = 43
MAT_TONNEAU = 44


def build():
  """Construct the `odette` open white cabriolet Figure (~275 triangles)."""
  front_x, rear_x = 1.38, -1.26
  track_half, wheel_r, wheel_w = 0.80, 0.34, 0.24

  sk = make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.50)
  # 3-segment scarf bone chain streaming back from Odette's neck (+y driver side).
  sk.add("scarf1", "body", (-0.28, 0.34, 1.00))
  sk.add("scarf2", "scarf1", (-0.72, 0.36, 1.03))
  sk.add("scarf3", "scarf2", (-1.18, 0.38, 1.05))

  m = Mesh()

  # --- Graceful Long-Bonnet Open Cabriolet Hull (4.48 m x 1.86 m x 1.12 m) ---
  slices = [
      # (x, y_sill, z_sill, y_waist, z_waist, y_deck, z_deck, is_cabin)
      (-2.18, 0.80, 0.26, 0.89, 0.64, 0.78, 0.75, False),  # tapered boat-tail rear
      (-1.46, 0.85, 0.22, 0.93, 0.72, 0.82, 0.79, False),  # sweeping rear fender
      (-0.98, 0.84, 0.21, 0.90, 0.71, 0.80, 0.77, True),   # open cockpit rear edge
      (0.56,  0.84, 0.21, 0.90, 0.71, 0.80, 0.77, True),   # windscreen cowl
      (1.52,  0.84, 0.22, 0.91, 0.69, 0.78, 0.74, False),  # long sculpted front fender
      (2.26,  0.72, 0.24, 0.78, 0.56, 0.66, 0.62, False),  # slender touring nose
  ]
  add_car_hull(m, slices, bone="body", front_part=MAT_CHROME, rear_part=MAT_BODY)

  # --- Open Cockpit Interior (dark floor, burgundy leather seats, folded soft-top tonneau) ---
  p0 = m.add_vert((-0.98, -0.76, 0.30), bone="body")
  p1 = m.add_vert((-0.98, 0.76, 0.30), bone="body")
  p2 = m.add_vert((0.54, 0.76, 0.30), bone="body")
  p3 = m.add_vert((0.54, -0.76, 0.30), bone="body")
  m.add_quad(p0, p1, p2, p3, part=MAT_UNDER, importance=0.4)

  # Dashboard & rolled folded canvas soft-top behind cockpit.
  m.merge(wedge((0.40, 0.0, 0.68), (0.24, 1.48, 0.16), top_scale=(0.82, 0.96),
                bone="body", part=MAT_DASH, smooth=True, importance=0.7))
  m.merge(wedge((-1.06, 0.0, 0.82), (0.28, 1.56, 0.14), top_scale=(0.78, 0.92),
                bone="body", part=MAT_TONNEAU, smooth=True, importance=1.0))

  # Two low burgundy leather seats.
  for sgn in (1.0, -1.0):
    m.merge(wedge((-0.44, sgn * 0.36, 0.64), (0.14, 0.40, 0.52),
                  top_scale=(0.76, 0.84), rot=(0.0, -14.0, 0.0),
                  bone="body", part=MAT_SEAT, smooth=True, importance=0.9))

  # --- Chrome-Framed Raked Open Windscreen (NO roof!) ---
  wf_b, wf_t = 0.54, 0.14
  zb, zt, yb, yt = 0.77, 1.13, 0.79, 0.72
  add_window_quad(m, (wf_b, -yb, zb), (wf_t, -yt, zt), (wf_t, yt, zt), (wf_b, yb, zb),
                  bone="body", importance=1.2)
  # Slim chrome windscreen surround (top bar + 2 side posts, 6 tris total).
  m.merge(quad_strip([(wf_t, -yt, zt), (wf_t, yt, zt)],
                     [(wf_t - 0.03, -yt, zt + 0.03), (wf_t - 0.03, yt, zt + 0.03)],
                     bone="body", part=MAT_CHROME, flags=TRI_SHINY | TRI_BOTH, importance=0.5))
  for sgn in (1.0, -1.0):
    m.merge(quad_strip([(wf_b, sgn * yb, zb), (wf_t, sgn * yt, zt)],
                       [(wf_b - 0.04, sgn * yb, zb), (wf_t - 0.04, sgn * yt, zt)],
                       bone="body", part=MAT_CHROME, flags=TRI_SHINY | TRI_BOTH, importance=0.4))

  # --- Odette at the Wheel (left +y seat: tailored torso, silver hair bun, flying silk scarf!) ---
  dy = 0.36
  # Shoulders & driving coat torso.
  m.merge(wedge((-0.26, dy, 0.84), (0.24, 0.36, 0.34), top_scale=(0.78, 0.86),
                bone="body", part=MAT_COAT, smooth=True, importance=1.1))
  # Head & swept silver hair bun (clearly silhouetted above the open cockpit!).
  m.merge(wedge((-0.24, dy, 1.10), (0.20, 0.18, 0.21), top_scale=(0.86, 0.86),
                bone="body", part=MAT_SKIN, smooth=True, importance=1.3))
  m.merge(wedge((-0.34, dy, 1.15), (0.16, 0.19, 0.16), top_scale=(0.75, 0.80),
                bone="body", part=MAT_HAIR, smooth=True, importance=1.3))

  # Flowing silk scarf: twisted 4-segment ribbon streaming high & wide behind Odette!
  # Twists from horizontal at her neck to vertical-diagonal in the slipstream so it reads
  # boldly from BOTH behind (chase view) and the side profile!
  sc_specs = [
      # (x, y_mid, z_mid, dy_half, dz_half, bone)
      (-0.26, dy,        1.02, 0.09, 0.04, "body"),
      (-0.62, dy + 0.03, 1.11, 0.08, 0.08, "scarf1"),
      (-1.04, dy + 0.06, 1.17, 0.06, 0.11, "scarf2"),
      (-1.48, dy + 0.08, 1.18, 0.05, 0.12, "scarf3"),
      (-1.90, dy + 0.06, 1.13, 0.03, 0.08, "scarf3"),
  ]
  grid_pts = []
  grid_b = []
  for xk, ym, zm, wy, wz, bk in sc_specs:
    grid_pts.append([(xk, ym - wy, zm - wz), (xk, ym + wy, zm + wz)])
    grid_b.append([bk, bk])
  m.merge(cloth_grid(grid_pts, grid_bones=grid_b, both_sides=True, part=MAT_SCARF, importance=1.8))

  # --- Four Wheels (wire-spoke silver look, swappable still/spin) ---
  add_four_wheels(
      m, front_x, rear_x, track_half, wheel_r, wheel_w,
      sides=8, rim_ratio=0.68, dish=0.03,
      vis_still="wheel_still", vis_spin="wheel_spin",
  )

  # --- Chrome Bumpers ---
  rx, fx = slices[0][0], slices[-1][0]
  m.merge(quad_strip([(rx - 0.07, 0.84, 0.26), (rx - 0.07, -0.84, 0.26)],
                     [(rx - 0.07, 0.84, 0.35), (rx - 0.07, -0.84, 0.35)],
                     bone="body", part=MAT_CHROME, flags=TRI_SHINY | TRI_BOTH, importance=0.6))
  m.merge(quad_strip([(fx + 0.07, -0.76, 0.26), (fx + 0.07, 0.76, 0.26)],
                     [(fx + 0.07, -0.76, 0.35), (fx + 0.07, 0.76, 0.35)],
                     bone="body", part=MAT_CHROME, flags=TRI_SHINY | TRI_BOTH, importance=0.6))

  # --- Front Lamps (two classic round-feel outer headlamps + slim chrome fogs + blinkers) ---
  fz = 0.54
  hy_out, hy_in = 0.60, 0.34
  for sgn, hl, fl, bl in ((1.0, "head_l", "fog_l", "blink_fl"), (-1.0, "head_r", "fog_r", "blink_fr")):
    y0, y1 = sgn * hy_out - 0.095, sgn * hy_out + 0.095
    add_lamp_quad(m, (fx + 0.015, y0, fz - 0.075), (fx + 0.015, y0, fz + 0.075),
                  (fx + 0.015, y1, fz + 0.075), (fx + 0.015, y1, fz - 0.075),
                  part=MAT_LAMP_HEAD, lamp=hl)
    y0, y1 = sgn * hy_in - 0.065, sgn * hy_in + 0.065
    add_lamp_quad(m, (fx + 0.018, y0, fz - 0.145), (fx + 0.018, y0, fz - 0.085),
                  (fx + 0.018, y1, fz - 0.085), (fx + 0.018, y1, fz - 0.145),
                  part=MAT_LAMP_FOG, lamp=fl)
    y0, y1 = sgn * 0.70 - 0.045, sgn * 0.70 + 0.045
    add_lamp_quad(m, (fx + 0.016, y0, fz - 0.14), (fx + 0.016, y0, fz - 0.09),
                  (fx + 0.016, y1, fz - 0.09), (fx + 0.016, y1, fz - 0.14),
                  part=MAT_LAMP_BLINK, lamp=bl)

  # --- Signature Long Tail Lamps LOW DOWN (brief: "long tail lamps low down") ---
  # Placed very low (z = 0.40..0.48), sweeping almost full width on both sides of the plate!
  tz = 0.44
  def rear_lamp(y_lo, y_hi, z_lo, z_hi, part_id, lname):
    add_lamp_quad(m, (rx - 0.015, y_hi, z_lo), (rx - 0.015, y_hi, z_hi),
                  (rx - 0.015, y_lo, z_hi), (rx - 0.015, y_lo, z_lo),
                  part=part_id, lamp=lname, importance=1.6)

  rear_lamp(0.22, 0.78, tz - 0.036, tz + 0.036, MAT_LAMP_TAIL, "tail_l")
  rear_lamp(-0.78, -0.22, tz - 0.036, tz + 0.036, MAT_LAMP_TAIL, "tail_r")
  rear_lamp(0.24, 0.56, tz + 0.040, tz + 0.074, MAT_LAMP_BRAKE, "brake_l")
  rear_lamp(-0.56, -0.24, tz + 0.040, tz + 0.074, MAT_LAMP_BRAKE, "brake_r")
  rear_lamp(0.79, 0.87, tz - 0.036, tz + 0.044, MAT_LAMP_BLINK, "blink_rl")
  rear_lamp(-0.87, -0.79, tz - 0.036, tz + 0.044, MAT_LAMP_BLINK, "blink_rr")
  rear_lamp(-0.14, 0.14, tz - 0.030, tz + 0.025, MAT_LAMP_REV, "reverse")

  tags = [
      TagDef("head_l", "body", (fx + 0.04, hy_out, fz), (1, 0, 0)),
      TagDef("head_r", "body", (fx + 0.04, -hy_out, fz), (1, 0, 0)),
      TagDef("fog_l", "body", (fx + 0.04, hy_in, fz - 0.115), (1, 0, 0)),
      TagDef("fog_r", "body", (fx + 0.04, -hy_in, fz - 0.115), (1, 0, 0)),
      TagDef("tail_l", "body", (rx - 0.04, 0.52, tz), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -0.52, tz), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, 0.40, tz + 0.055), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -0.40, tz + 0.055), (-1, 0, 0)),
      TagDef("blink_fl", "body", (fx + 0.04, 0.70, fz - 0.115), (1, 0.3, 0)),
      TagDef("blink_fr", "body", (fx + 0.04, -0.70, fz - 0.115), (1, -0.3, 0)),
      TagDef("blink_rl", "body", (rx - 0.04, 0.83, tz), (-1, 0.2, 0)),
      TagDef("blink_rr", "body", (rx - 0.04, -0.83, tz), (-1, -0.2, 0)),
      TagDef("reverse", "body", (rx - 0.04, 0.0, tz), (-1, 0, 0)),
      TagDef("exhaust_l", "body", (rx - 0.08, 0.44, 0.22), (-1, 0, 0)),
      TagDef("exhaust_r", "body", (rx - 0.08, -0.44, 0.22), (-1, 0, 0)),
      TagDef("wheel_fl", "wheel_fl", (front_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (front_x, -track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "wheel_rl", (rear_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rr", "wheel_rr", (rear_x, -track_half, 0.04), (1, 0, 0)),
  ]

  lamps = [
      LampDef("head_l", (1.0, 0.96, 0.86), 0.36, LAMP_HEAD),
      LampDef("head_r", (1.0, 0.96, 0.86), 0.36, LAMP_HEAD),
      LampDef("fog_l", (1.0, 0.88, 0.50), 0.26, LAMP_FOG),
      LampDef("fog_r", (1.0, 0.88, 0.50), 0.26, LAMP_FOG),
      LampDef("tail_l", (1.0, 0.10, 0.08), 0.38, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.10, 0.08), 0.38, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.15, 0.10), 0.32, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.15, 0.10), 0.32, LAMP_BRAKE),
      LampDef("blink_fl", (1.0, 0.62, 0.10), 0.22, LAMP_BLINK),
      LampDef("blink_fr", (1.0, 0.62, 0.10), 0.22, LAMP_BLINK),
      LampDef("blink_rl", (1.0, 0.62, 0.10), 0.24, LAMP_BLINK),
      LampDef("blink_rr", (1.0, 0.62, 0.10), 0.24, LAMP_BLINK),
      LampDef("reverse", (0.94, 0.96, 1.0), 0.22, LAMP_REVERSE),
  ]

  parts = [
      PartDef("wheel_still", default_on=True),
      PartDef("wheel_spin", default_on=False),
  ]

  wheel_centers = [
      (front_x, track_half, wheel_r), (front_x, -track_half, wheel_r),
      (rear_x, track_half, wheel_r), (rear_x, -track_half, wheel_r),
  ]

  def paint(P, N, part, hidden):
    """Shade Odette's pearl-white cabriolet, chrome beltline, burgundy leather, and silk scarf."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=3.5, octaves=2, seed=29)
    n2 = fbm3(P, scale=14.0, octaves=2, seed=67)

    is_body = (part == MAT_BODY)
    grime = smoothstep(0.40, 0.22, P[:, 2]) * 0.16
    pearl = np.array([0.92, 0.91, 0.87])
    rgb[is_body] = pearl[None, :] * (1.0 - grime[is_body, None] + (n1[is_body, None] - 0.5) * 0.04)
    is_paint[is_body] = True

    # Thin chrome/silver waistline spear along both sides.
    spear = is_body & (np.abs(N[:, 1]) > 0.45) & (np.abs(P[:, 2] - 0.69) < 0.020)
    rgb[spear] = np.array([0.82, 0.85, 0.88])
    is_paint[spear] = False

    # Burgundy leather seats and folded canvas tonneau.
    rgb[part == MAT_TONNEAU] = np.array([0.42, 0.14, 0.16]) + (n2[part == MAT_TONNEAU, None] - 0.5) * 0.05
    rgb[part == MAT_COAT] = np.array([0.22, 0.25, 0.34]) + (n2[part == MAT_COAT, None] - 0.5) * 0.05
    rgb[part == MAT_SKIN] = np.array([0.78, 0.63, 0.54])
    rgb[part == MAT_HAIR] = np.array([0.86, 0.87, 0.90]) + (n2[part == MAT_HAIR, None] - 0.5) * 0.06
    # Bright coral-crimson silk scarf with gold-cream trim so it pops in night light!
    is_sc = (part == MAT_SCARF)
    if np.any(is_sc):
      stripe = (np.sin(P[is_sc, 0] * 16.0) > 0.55).astype(np.float64)
      rgb[is_sc] = np.array([0.96, 0.24, 0.22]) * (1.0 - 0.55 * stripe[:, None]) + np.array([1.0, 0.86, 0.48]) * (0.55 * stripe[:, None])
      shine[is_sc] = 16

    paint_wheel_materials(P, N, part, rgb, shine, wheel_centers, wheel_r,
                          rim_col=(0.82, 0.84, 0.86), spokes=8)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine, glass_tint=(0.30, 0.38, 0.46))
    # Override seat colour to deep burgundy leather for Odette's cabin.
    rgb[part == MAT_SEAT] = np.array([0.48, 0.15, 0.17])

    non_lamp = (part < 20) & (part != MAT_GLASS)
    rgb[non_lamp] *= (1.0 - 0.20 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  # Standard driving poses with scarf blowing into the drift/braking wind!
  def scarf_for_pose(p, name):
    if name == "brake":
      p["scarf1"] = (0.0, -14.0, 6.0)
      p["scarf2"] = (0.0, -10.0, -8.0)
      p["scarf3"] = (0.0, 12.0, 6.0)
    elif name == "drift_l":
      p["scarf1"] = (0.0, 4.0, 18.0)
      p["scarf2"] = (0.0, -8.0, 22.0)
      p["scarf3"] = (0.0, 10.0, 18.0)
    elif name == "drift_r":
      p["scarf1"] = (0.0, 4.0, -18.0)
      p["scarf2"] = (0.0, -8.0, -22.0)
      p["scarf3"] = (0.0, 10.0, -18.0)
    else:
      p["scarf1"] = (0.0, 4.0, 5.0)
      p["scarf2"] = (0.0, -10.0, -8.0)
      p["scarf3"] = (0.0, 14.0, 10.0)

  anims = standard_car_anims(pitch_brake=3.4, pitch_accel=-3.0, roll_drift=5.4,
                             steer_deg=24.0, squat_land=-0.09, extra_bones_fn=scarf_for_pose)

  # Four-frame looping scarf wave animation for cruising!
  wave_poses = []
  for k in range(4):
    ph = 2.0 * math.pi * k / 4.0
    wave_poses.append({
        "scarf1": (math.sin(ph) * 8.0, math.sin(ph) * 10.0, math.cos(ph) * 14.0),
        "scarf2": (math.sin(ph - 1.1) * 12.0, math.sin(ph - 1.1) * 16.0, math.cos(ph - 1.1) * 20.0),
        "scarf3": (math.sin(ph - 2.2) * 14.0, math.sin(ph - 2.2) * 20.0, math.cos(ph - 2.2) * 24.0),
    })
  anims[0] = AnimDef("stand", wave_poses, ticks=6, loop=True)

  return Figure(
      "odette", m, sk, paint, anims,
      tags=tags, lamps=lamps, parts=parts,
      skin_size=128, radius=1.06, height=1.22,
  )
