"""Sculpt and animate `seven`: the player's thirty-year-old fastback night coupe.

Chosen from three concept sketches (fastback wedge, box-arch rally, GT Kammback):
low, wide fastback stance in weathered oxide-red with a mismatched faded slate-primer
right door, hand-painted cream '7' on both doors and the rear deck/transom, a bare-metal
scratch running along the left side, quad front lamps, twin wide horizontal red tail
slits, and glass all round revealing two empty tan seats, steering wheel, fastened
driver's belt, and a folded plaid blanket behind.

Optional visibility parts (toggled via FigureDraw.parts):
  wheel_still (default ON), wheel_spin (blurred at speed), roof_bar (4 roof lamps),
  magnets (luminous cyan rim rings), skirt (lower aero/water skirt), wing (articulated
  rear aero wing mounted on its own unfolding bone).
"""

import math
import numpy as np
from sculpt import (
    Mesh, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_FOG, LAMP_ROOF, LAMP_TAIL, LAMP_BRAKE, LAMP_BLINK, LAMP_REVERSE,
    box, wedge, slab, rod, quad_strip,
    fbm3, smoothstep,
)
from _car_common import (
    MAT_BODY, MAT_DOOR_ALT, MAT_TRIM, MAT_CHROME, MAT_GLASS, MAT_UNDER, MAT_UPGRADE,
    MAT_LAMP_HEAD, MAT_LAMP_FOG, MAT_LAMP_ROOF, MAT_LAMP_TAIL, MAT_LAMP_BRAKE,
    MAT_LAMP_BLINK, MAT_LAMP_REV,
    make_car_skeleton, standard_car_anims, add_four_wheels,
    add_car_hull, add_car_greenhouse, add_lamp_quad, add_car_interior,
    mask_hand_painted_7, paint_wheel_materials, paint_standard_lamps_and_glass,
)


def build():
  """Construct the hero `seven` fastback coupe Figure (<= 400 triangles incl. all upgrades)."""
  front_x, rear_x = 1.32, -1.28
  track_half, wheel_r, wheel_w = 0.81, 0.355, 0.275

  sk = make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.52)
  # Articulated wing hinge at rear boot lip + driver seat slide rail for the `driven` pose!
  sk.add("wing", "body", (-1.94, 0.0, 0.84))
  sk.add("seat_drv", "body", (-0.50, 0.33, 0.56))

  m = Mesh()

  # --- Sculpted Low Fastback Wedge Hull (4.36 m x 1.90 m x 1.19 m) ---
  slices = [
      # (x, y_sill, z_sill, y_waist, z_waist, y_deck, z_deck, is_cabin)
      (-2.14, 0.84, 0.27, 0.93, 0.72, 0.83, 0.84, False),  # kicked-up ducktail rear
      (-1.58, 0.88, 0.23, 0.96, 0.74, 0.85, 0.82, False),  # broad rear haunch
      (-1.14, 0.88, 0.21, 0.94, 0.73, 0.83, 0.80, True),   # C-pillar base
      (0.54,  0.86, 0.21, 0.91, 0.70, 0.81, 0.77, True),   # A-pillar cowl
      (1.48,  0.85, 0.22, 0.90, 0.65, 0.78, 0.72, False),  # front fender crest
      (2.18,  0.76, 0.23, 0.82, 0.52, 0.70, 0.58, False),  # low wedge nose
  ]
  # Right door (-y) is the mismatched replacement shade; left side (+y) carries the scratch.
  add_car_hull(m, slices, bone="body", door_x_range=(-0.82, 0.52), door_side=-1.0)

  # --- Airy Fastback Greenhouse & Open Interior ---
  # (wf_bot, wf_top, wr_top, wr_bot, z_belt, z_roof, y_belt, y_roof)
  add_car_greenhouse(m, 0.54, 0.04, -0.78, -1.48, 0.78, 1.19, 0.81, 0.62,
                     bone="body", c_pillar_w=0.17, has_b_pillar=True, glass=True)
  add_car_interior(m, -1.34, 0.48, 0.29, 0.78, 0.74, bone="body",
                   with_empty_belt=True, with_blanket=True)
  # Optional `driven` part (default OFF): seat moved forward + small driver at the wheel!
  dy_d = 0.74 * 0.44
  MAT_DRV_HEAD = 45
  MAT_DRV_JACKET = 46
  m.merge(wedge((-0.34, dy_d, 0.64), (0.14, 0.38, 0.58), top_scale=(0.76, 0.78),
                rot=(0.0, -10.0, 0.0), bone="seat_drv", part=10, smooth=True, vis="driven", importance=0.8))
  m.merge(wedge((-0.24, dy_d, 0.74), (0.20, 0.30, 0.24), top_scale=(0.82, 0.84),
                bone="seat_drv", part=MAT_DRV_JACKET, smooth=True, vis="driven", importance=0.9))
  m.merge(wedge((-0.22, dy_d, 0.96), (0.20, 0.19, 0.19), top_scale=(0.86, 0.86),
                bone="seat_drv", part=MAT_DRV_HEAD, smooth=True, vis="driven", importance=1.2))
  for hs in (1.0, -1.0):
    m.merge(box((0.11, dy_d + hs * 0.12, 0.83), (0.07, 0.07, 0.07),
                bone="seat_drv", part=MAT_DRV_HEAD, smooth=True, vis="driven", importance=0.6))

  # --- Four Wheels (slightly larger than life, with swappable spin & magnet rim rings) ---
  add_four_wheels(
      m, front_x, rear_x, track_half, wheel_r, wheel_w,
      sides=8, rim_ratio=0.66, dish=0.035,
      vis_still="wheel_still", vis_spin="wheel_spin",
      vis_magnet="magnets", rear_scale=1.04,
  )

  # --- Bumpers, Rear Smoked Light Mask & Twin Exhausts (lean outer-face bars) ---
  rx = slices[0][0]
  fx = slices[-1][0]
  # Rear bumper bar (outer -x face + top lip = 4 tris instead of 12).
  m.merge(quad_strip([(rx - 0.07, 0.86, 0.28), (rx - 0.07, -0.86, 0.28)],
                     [(rx - 0.07, 0.86, 0.39), (rx - 0.07, -0.86, 0.39)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.6))
  m.merge(quad_strip([(rx - 0.07, 0.86, 0.39), (rx - 0.07, -0.86, 0.39)],
                     [(rx + 0.01, 0.86, 0.39), (rx + 0.01, -0.86, 0.39)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.5))
  # Front chin bumper (outer +x face + top lip = 4 tris).
  m.merge(quad_strip([(fx + 0.07, -0.78, 0.26), (fx + 0.07, 0.78, 0.26)],
                     [(fx + 0.07, -0.78, 0.36), (fx + 0.07, 0.78, 0.36)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.6))
  m.merge(quad_strip([(fx + 0.07, -0.78, 0.36), (fx + 0.07, 0.78, 0.36)],
                     [(fx - 0.01, -0.78, 0.36), (fx - 0.01, 0.78, 0.36)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.5))
  # Twin chrome exhaust tips under rear bumper (3-sided crisp pipes = 6 tris each).
  for sgn in (1.0, -1.0):
    m.merge(rod((rx + 0.06, sgn * 0.48, 0.23), (rx - 0.09, sgn * 0.48, 0.23),
                r0=0.036, r1=0.038, sides=3, cap_start=False, cap_end=False,
                bone="body", part=MAT_CHROME, smooth=True, importance=0.4))

  # --- Quad Front Lamps (outer head_l/r, inner fog_l/r, corner blink_fl/fr) ---
  fz = 0.49
  hy_out, hy_in = 0.63, 0.38
  for sgn, hl, fl, bl in ((1.0, "head_l", "fog_l", "blink_fl"), (-1.0, "head_r", "fog_r", "blink_fr")):
    # Outer headlamp (+x facing).
    y0, y1 = sgn * hy_out - 0.10, sgn * hy_out + 0.10
    add_lamp_quad(m, (fx + 0.014, y0, fz - 0.06), (fx + 0.014, y0, fz + 0.06),
                  (fx + 0.014, y1, fz + 0.06), (fx + 0.014, y1, fz - 0.06),
                  part=MAT_LAMP_HEAD, lamp=hl)
    # Inner rally fog/high-beam lamp.
    y0, y1 = sgn * hy_in - 0.08, sgn * hy_in + 0.08
    add_lamp_quad(m, (fx + 0.016, y0, fz - 0.052), (fx + 0.016, y0, fz + 0.052),
                  (fx + 0.016, y1, fz + 0.052), (fx + 0.016, y1, fz - 0.052),
                  part=MAT_LAMP_FOG, lamp=fl)
    # Front corner amber blinker below outer headlamp.
    y0, y1 = sgn * 0.72 - 0.06, sgn * 0.72 + 0.06
    add_lamp_quad(m, (fx + 0.015, y0, fz - 0.115), (fx + 0.015, y0, fz - 0.072),
                  (fx + 0.015, y1, fz - 0.072), (fx + 0.015, y1, fz - 0.115),
                  part=MAT_LAMP_BLINK, lamp=bl, importance=1.1)

  # --- Signature Rear Tail-Lamp Cluster (wide twin horizontal slits + inner brake + outer blinkers + reverse) ---
  tz = 0.70
  def rear_lamp(y_lo, y_hi, z_lo, z_hi, part_id, lname):
    add_lamp_quad(m, (rx - 0.015, y_hi, z_lo), (rx - 0.015, y_hi, z_hi),
                  (rx - 0.015, y_lo, z_hi), (rx - 0.015, y_lo, z_lo),
                  part=part_id, lamp=lname, importance=1.6)

  # Wide outer horizontal red slit tail lamps (distinctive wide glowing bars at 200 m!).
  rear_lamp(0.40, 0.80, tz - 0.052, tz + 0.025, MAT_LAMP_TAIL, "tail_l")
  rear_lamp(-0.80, -0.40, tz - 0.052, tz + 0.025, MAT_LAMP_TAIL, "tail_r")
  # Upper crimson brake bar strips right above the tail slits.
  rear_lamp(0.36, 0.72, tz + 0.030, tz + 0.072, MAT_LAMP_BRAKE, "brake_l")
  rear_lamp(-0.72, -0.36, tz + 0.030, tz + 0.072, MAT_LAMP_BRAKE, "brake_r")
  # Outer amber rear blinkers at the extreme corners.
  rear_lamp(0.81, 0.90, tz - 0.052, tz + 0.055, MAT_LAMP_BLINK, "blink_rl")
  rear_lamp(-0.90, -0.81, tz - 0.052, tz + 0.055, MAT_LAMP_BLINK, "blink_rr")
  # Small central white reverse lamp beneath the '7' / plate bay.
  rear_lamp(-0.14, 0.14, 0.44, 0.50, MAT_LAMP_REV, "reverse")
  # Dedicated high-resolution rear transom '7' badge panel so the numeral reads crisply at 320x240.
  MAT_REAR_7 = 47
  b0 = m.add_vert((rx - 0.014, 0.24, 0.54), bone="body")
  b1 = m.add_vert((rx - 0.014, 0.24, 0.80), bone="body")
  b2 = m.add_vert((rx - 0.014, -0.24, 0.80), bone="body")
  b3 = m.add_vert((rx - 0.014, -0.24, 0.54), bone="body")
  m.add_quad(b0, b1, b2, b3, part=MAT_REAR_7, flags=TRI_SHINY, importance=16.0)

  # --- Upgrade Part 1: Roof Light Bar + 4 Roof Lamps (`roof_bar`, default OFF) ---
  bar_x, bar_z = -0.06, 1.24
  # Slim flat crossbar (2 tris, double-sided) + 4 lamp quads (double-sided so visible from behind too!).
  m.merge(quad_strip([(bar_x - 0.035, -0.58, bar_z), (bar_x - 0.035, 0.58, bar_z)],
                     [(bar_x + 0.035, -0.58, bar_z), (bar_x + 0.035, 0.58, bar_z)],
                     bone="body", part=MAT_UPGRADE, flags=TRI_BOTH, vis="roof_bar", importance=0.5))
  roof_ys = [0.42, 0.15, -0.15, -0.42]
  for idx, ry in enumerate(roof_ys):
    rname = f"roof_{idx + 1}"
    add_lamp_quad(
        m,
        (bar_x + 0.04, ry - 0.085, bar_z - 0.005),
        (bar_x + 0.04, ry - 0.085, bar_z + 0.095),
        (bar_x + 0.04, ry + 0.085, bar_z + 0.095),
        (bar_x + 0.04, ry + 0.085, bar_z - 0.005),
        bone="body", part=MAT_LAMP_ROOF, flags=TRI_BOTH, lamp=rname, vis="roof_bar", importance=1.2,
    )

  # --- Upgrade Part 2: Aero/Water Hover Skirt (`skirt`, default OFF) ---
  # Flared dark rubber/composite apron wrapping front chin, both sills, and rear diffuser.
  sk_pts_top = [
      (rx - 0.02, 0.85, 0.27), (rx - 0.02, -0.85, 0.27),
      (fx + 0.02, -0.78, 0.24), (fx + 0.02, 0.78, 0.24), (rx - 0.02, 0.85, 0.27),
  ]
  sk_pts_bot = [
      (rx - 0.09, 0.96, 0.11), (rx - 0.09, -0.96, 0.11),
      (fx + 0.12, -0.90, 0.09), (fx + 0.12, 0.90, 0.09), (rx - 0.09, 0.96, 0.11),
  ]
  m.merge(quad_strip(sk_pts_bot, sk_pts_top, bone="body", part=MAT_UPGRADE,
                     flags=TRI_BOTH, smooth=False, vis="skirt", importance=0.8))

  # --- Upgrade Part 3: Unfolding Rear Wing (`wing`, default OFF, on hinged `wing` bone) ---
  # Twin upright pylons + wide swept airfoil blade + angled endplates!
  for sgn in (1.0, -1.0):
    p0 = m.add_vert((-1.86, sgn * 0.46, 0.83), bone="wing")
    p1 = m.add_vert((-2.04, sgn * 0.46, 0.83), bone="wing")
    p2 = m.add_vert((-2.14, sgn * 0.46, 1.07), bone="wing")
    p3 = m.add_vert((-1.96, sgn * 0.46, 1.07), bone="wing")
    m.add_quad(p0, p1, p2, p3, part=MAT_UPGRADE, flags=TRI_BOTH, vis="wing", importance=0.6)
    # Wing endplate.
    e0 = m.add_vert((-1.94, sgn * 0.94, 1.03), bone="wing")
    e1 = m.add_vert((-2.22, sgn * 0.94, 1.05), bone="wing")
    e2 = m.add_vert((-2.22, sgn * 0.94, 1.17), bone="wing")
    e3 = m.add_vert((-1.96, sgn * 0.94, 1.15), bone="wing")
    m.add_quad(e0, e1, e2, e3, part=MAT_BODY, flags=TRI_SHINY | TRI_BOTH, vis="wing", importance=0.8)
  # Swept main wing blade (double-sided glossy body-colour airfoil).
  w_f = [(-1.96, -0.94, 1.08), (-1.92, 0.0, 1.09), (-1.96, 0.94, 1.08)]
  w_r = [(-2.22, -0.94, 1.13), (-2.18, 0.0, 1.14), (-2.22, 0.94, 1.13)]
  m.merge(quad_strip(w_r, w_f, bone="wing", part=MAT_BODY,
                     flags=TRI_SHINY | TRI_BOTH, smooth=True, vis="wing", importance=1.2))

  # --- Tags (all lamp tags first in FigureDraw.lamps order, then exhausts & wheels) ---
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
      # Non-lamp vehicle tags.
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
      PartDef("driven", default_on=False),
  ]

  wheel_centers = [
      (front_x, track_half, wheel_r), (front_x, -track_half, wheel_r),
      (rear_x, track_half, wheel_r * 1.04), (rear_x, -track_half, wheel_r * 1.04),
  ]

  def paint(P, N, part, hidden):
    """Shade seven's weathered oxide-red body, mismatched right door, hand-painted 7s, and left scratch."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=3.2, octaves=3, seed=17)
    n2 = fbm3(P, scale=14.0, octaves=2, seed=59)

    base_paint = np.array([0.75, 0.22, 0.16])   # warm weathered oxide-red (repaintable!)
    alt_door = np.array([0.48, 0.54, 0.58])     # faded blue-grey primer replacement right door
    num_col = np.array([0.95, 0.91, 0.80])      # hand-brushed cream '7'

    is_body = (part == MAT_BODY)
    is_alt = (part == MAT_DOOR_ALT)
    body_any = is_body | is_alt

    grime = smoothstep(0.45, 0.21, P[:, 2]) * 0.28
    wear = (n1 - 0.5) * 0.08 + (n2 - 0.5) * 0.04
    rgb[is_body] = base_paint[None, :] * (1.0 - grime[is_body, None] + wear[is_body, None])
    is_paint[is_body] = True

    rgb[is_alt] = alt_door[None, :] * (1.0 - grime[is_alt, None] + wear[is_alt, None])

    # Subtle dark smoked rear-fascia tail band behind the red tail slits & central '7'.
    rear_band = is_body & (P[:, 0] < rx + 0.05) & (N[:, 0] < -0.5) & (P[:, 2] > 0.58) & (P[:, 2] < 0.79)
    rgb[rear_band] = np.array([0.14, 0.13, 0.16])
    is_paint[rear_band] = False

    # Crisp dark door-cut & bonnet panel lines.
    door_seam = body_any & (np.abs(N[:, 1]) > 0.4) & (
        (np.abs(P[:, 0] - (-0.82)) < 0.016) | (np.abs(P[:, 0] - 0.52) < 0.016)
    )
    rgb[door_seam] *= 0.40
    # Subtle dark rub-strip running along the lower mid-flank.
    rub = body_any & (np.abs(N[:, 1]) > 0.5) & (np.abs(P[:, 2] - 0.36) < 0.022) & (P[:, 0] > -1.75) & (P[:, 0] < 1.75)
    rgb[rub] = np.array([0.14, 0.14, 0.16])
    is_paint[rub] = False

    # Hand-painted '7' on BOTH doors (oriented properly right-reading from outside each side!).
    on_door = body_any & (np.abs(N[:, 1]) > 0.5) & (P[:, 0] > -0.68) & (P[:, 0] < 0.34) & (P[:, 2] > 0.36) & (P[:, 2] < 0.72)
    if np.any(on_door):
      # Viewed from +y (left), +x is to the LEFT and -x is to the RIGHT -> u = -(x - cx) / w.
      # Viewed from -y (right), +x is to the RIGHT and -x is to the LEFT -> u = +(x - cx) / w.
      u_d = np.where(P[on_door, 1] > 0, -(P[on_door, 0] + 0.16) / 0.24, (P[on_door, 0] + 0.16) / 0.24)
      v_d = (P[on_door, 2] - 0.54) / 0.16
      m7 = mask_hand_painted_7(u_d, v_d) > 0.5
      idx = np.where(on_door)[0][m7]
      rgb[idx] = num_col
      is_paint[idx] = False

    # Hand-painted '7' on the boot deck AND rear transom (central between the red tail slits!).
    on_boot = is_body & (P[:, 0] < -1.48) & (np.abs(P[:, 1]) < 0.30) & (N[:, 2] > 0.55)
    if np.any(on_boot):
      u_b = -P[on_boot, 1] / 0.20
      v_b = (P[on_boot, 0] + 1.80) / 0.22
      m7 = mask_hand_painted_7(u_b, v_b) > 0.5
      idx = np.where(on_boot)[0][m7]
      rgb[idx] = num_col
      is_paint[idx] = False

    # Dedicated rear transom badge panel: dark smoked surround + bold right-reading cream '7'.
    is_r7 = (part == MAT_REAR_7)
    if np.any(is_r7):
      rgb[is_r7] = np.array([0.14, 0.13, 0.16])
      # Viewed from behind (-x looking +x): +y is LEFT (u < 0), -y is RIGHT (u > 0), +z is UP (v > 0).
      u_r = -P[is_r7, 1] / 0.155
      v_r = (P[is_r7, 2] - 0.67) / 0.112
      m7 = mask_hand_painted_7(u_r, v_r) > 0.5
      idx = np.where(is_r7)[0][m7]
      rgb[idx] = num_col

    # Bare-metal key/guardrail scratch running along the left (+y) side (cleanly above the door '7'!).
    on_left = body_any & (P[:, 1] > 0.45) & (N[:, 1] > 0.4) & (P[:, 0] > -1.45) & (P[:, 0] < 1.25)
    if np.any(on_left):
      z_scr = 0.68 - 0.03 * np.sin((P[on_left, 0] + 0.3) * 1.6) - 0.025 * P[on_left, 0]
      hit_scr = np.abs(P[on_left, 2] - z_scr) < 0.014
      idx = np.where(on_left)[0][hit_scr]
      rgb[idx] = np.array([0.84, 0.86, 0.88])
      is_paint[idx] = False

    # Upgrade hardware (roof bar, skirt, wing pylons): satin dark gunmetal-rubber.
    is_up = (part == MAT_UPGRADE)
    if np.any(is_up):
      rgb[is_up] = np.array([0.16, 0.17, 0.20]) + (n2[is_up, None] - 0.5) * 0.04
    # Optional `driven` occupant colours (jacket, warm skin, dark hair).
    rgb[part == MAT_DRV_JACKET] = np.array([0.28, 0.36, 0.46])
    is_dh = (part == MAT_DRV_HEAD)
    if np.any(is_dh):
      hair = (P[is_dh, 2] > 0.96) | (N[is_dh, 0] < -0.25)
      rgb[is_dh] = np.where(hair[:, None], np.array([0.18, 0.14, 0.11]), np.array([0.84, 0.68, 0.56]))

    paint_wheel_materials(P, N, part, rgb, shine, wheel_centers, wheel_r,
                          rim_col=(0.74, 0.72, 0.68), spokes=5)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine, glass_tint=(0.22, 0.30, 0.40))

    non_lamp = (part < 20) & (part != MAT_GLASS) & (part != 9)
    rgb[non_lamp] *= (1.0 - 0.24 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = standard_car_anims(pitch_brake=3.8, pitch_accel=-3.2, roll_drift=6.0, steer_deg=24.0, squat_land=-0.10)
  # Add wing folded flush against the boot + wing deployed for air glide + seat-forward driven pose!
  anims.append(AnimDef("wing_fold", [{"wing": (0.0, 58.0, 0.0), "wing.pos": (0.14, 0.0, -0.18)}], ticks=6, loop=False))
  anims.append(AnimDef("wing_glide", [{"body": (0.0, -4.5, 0.0), "wing": (0.0, -14.0, 0.0), "wing.pos": (0.0, 0.0, 0.06)}], ticks=6, loop=False))
  anims.append(AnimDef("driven", [{"seat_drv.pos": (0.14, 0.0, 0.03)}], ticks=6, loop=False))

  return Figure(
      "seven", m, sk, paint, anims,
      tags=tags, lamps=lamps, parts=parts,
      skin_size=128, radius=1.05, height=1.24,
  )
