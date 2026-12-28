"""Grand Prix pickups, road hazards, and the night bus for OVERDRIVE 2.

Triangle budgets (strict):
  - `gp_bus`  <= 220 tris (odette-compatible poses/lamps, glowing interior, faces in windows)
  - `gp_tape`, `gp_oil`, `gp_flare`, `gp_hook`, `gp_works`, `gp_sling` <= 40 tris each.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_FOG, LAMP_TAIL, LAMP_BRAKE, LAMP_BLINK, LAMP_REVERSE,
    LAMP_ROOF, LAMP_CABIN, LAMP_BEACON,
    box, wedge, quad_strip,
    fbm3,
)
from _car_common import (
    MAT_BODY, MAT_TRIM, MAT_CHROME, MAT_GLASS, MAT_UNDER,
    MAT_LAMP_HEAD, MAT_LAMP_FOG, MAT_LAMP_TAIL, MAT_LAMP_BRAKE, MAT_LAMP_BLINK,
    MAT_LAMP_REV, MAT_LAMP_CABIN,
    make_car_skeleton, standard_car_anims, add_four_wheels,
    add_car_hull, add_lamp_quad, add_window_quad,
    paint_wheel_materials, paint_standard_lamps_and_glass,
)

MAT_A = 40
MAT_B = 41
MAT_C = 42
MAT_D = 43
MAT_E = 44


def _static_sk():
  """Return a single-bone static skeleton for pickups and props."""
  sk = Skeleton()
  sk.add("root_prop", "root", (0.0, 0.0, 0.0))
  return sk


def _pyramid4(center, rx, ry, h, bone="root_prop", part=MAT_A, flags=TRI_BOTH, importance=1.5):
  """Create a 4-sided open-bottom pyramid cone (4 tris) centered at base `center`."""
  cx, cy, cz = center
  m = Mesh()
  b0 = m.add_vert((cx + rx, cy, cz), bone=bone)
  b1 = m.add_vert((cx, cy + ry, cz), bone=bone)
  b2 = m.add_vert((cx - rx, cy, cz), bone=bone)
  b3 = m.add_vert((cx, cy - ry, cz), bone=bone)
  tip = m.add_vert((cx, cy, cz + h), bone=bone)
  for a, b in ((b0, b1), (b1, b2), (b2, b3), (b3, b0)):
    m.add_tri(a, tip, b, part=part, flags=flags, importance=importance)
  return m


def build_gp_bus():
  """Construct `gp_bus`: huge glowing night bus with startled/cheering passenger faces in windows (<= 220 tris)."""
  front_x, rear_x = 2.65, -2.55
  track_half, wheel_r, wheel_w = 1.12, 0.48, 0.34
  sk = make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.72)
  m = Mesh()

  # Massive wide high-sided lower coach hull (3 slices = 30 tris — clean, bold, imposing!).
  slices = [
      (-4.20, 1.16, 0.42, 1.24, 1.38, 1.22, 1.48, False),  # flat towering stern
      (0.05,  1.18, 0.40, 1.26, 1.38, 1.24, 1.48, False),  # broad mid-coach
      (4.25,  1.14, 0.42, 1.22, 1.36, 1.18, 1.48, False),  # towering blunt nose
  ]
  add_car_hull(m, slices, bone="body", front_part=MAT_BODY, rear_part=MAT_BODY)

  # Glowing warm-lit panoramic upper cabin box (12 tris, self-lit inside with bold passenger faces painted on all 4 sides!).
  m.merge(box((0.02, 0.0, 2.22), (8.24, 2.38, 1.46), bone="body", part=MAT_A, flags=TRI_SHINY, importance=3.4))
  # Contrasting rounded cream roof cap + glowing destination blind header at front & rear (12 tris)!
  m.merge(wedge((0.02, 0.0, 3.06), (8.16, 2.24, 0.28), top_scale=(0.94, 0.90),
                bone="body", part=MAT_B, flags=TRI_SHINY, importance=1.6))
  # Heavy steel front & rear wrap bumpers (24 tris -> use lean 12-tri front cowcatcher + 4-tri rear bumper = 16 tris!).
  m.merge(box((4.34, 0.0, 0.56), (0.20, 2.48, 0.28), bone="body", part=MAT_CHROME, importance=1.0))
  m.merge(quad_strip([(-4.28, 1.22, 0.44), (-4.28, -1.22, 0.44)],
                     [(-4.28, 1.22, 0.68), (-4.28, -1.22, 0.68)],
                     bone="body", part=MAT_CHROME, flags=TRI_BOTH, importance=0.8))

  # Four big bus wheels (sides=6, wheel_still + wheel_spin = 80 tris).
  add_four_wheels(m, front_x, rear_x, track_half, wheel_r, wheel_w, sides=6, rim_ratio=0.60, dish=0.04)

  # Standard 13 odette-order lamps (26 tris) + cabin interior glow lamp (bit 13) + destination blind glow (bit 14)!
  fx, rx = 4.25, -4.20
  fz, tz = 0.94, 1.02
  for sgn, hl, fl, bl in ((1.0, "head_l", "fog_l", "blink_fl"), (-1.0, "head_r", "fog_r", "blink_fr")):
    y0, y1 = sgn * 0.84 - 0.16, sgn * 0.84 + 0.16
    add_lamp_quad(m, (fx + 0.02, y0, fz - 0.14), (fx + 0.02, y0, fz + 0.14),
                  (fx + 0.02, y1, fz + 0.14), (fx + 0.02, y1, fz - 0.14),
                  part=MAT_LAMP_HEAD, lamp=hl, importance=1.8)
    y0, y1 = sgn * 0.48 - 0.10, sgn * 0.48 + 0.10
    add_lamp_quad(m, (fx + 0.02, y0, fz - 0.24), (fx + 0.02, y0, fz - 0.10),
                  (fx + 0.02, y1, fz - 0.10), (fx + 0.02, y1, fz - 0.24),
                  part=MAT_LAMP_FOG, lamp=fl)
    y0, y1 = sgn * 1.08 - 0.06, sgn * 1.08 + 0.06
    add_lamp_quad(m, (fx + 0.02, y0, fz - 0.14), (fx + 0.02, y0, fz + 0.10),
                  (fx + 0.02, y1, fz + 0.10), (fx + 0.02, y1, fz - 0.14),
                  part=MAT_LAMP_BLINK, lamp=bl)

  def rlamp(y_lo, y_hi, z_lo, z_hi, pt, ln):
    add_lamp_quad(m, (rx - 0.02, y_hi, z_lo), (rx - 0.02, y_hi, z_hi),
                  (rx - 0.02, y_lo, z_hi), (rx - 0.02, y_lo, z_lo),
                  part=pt, lamp=ln, importance=1.6)

  rlamp(0.68, 1.12, tz - 0.12, tz + 0.12, MAT_LAMP_TAIL, "tail_l")
  rlamp(-1.12, -0.68, tz - 0.12, tz + 0.12, MAT_LAMP_TAIL, "tail_r")
  rlamp(0.72, 1.08, tz + 0.16, tz + 0.30, MAT_LAMP_BRAKE, "brake_l")
  rlamp(-1.08, -0.72, tz + 0.16, tz + 0.30, MAT_LAMP_BRAKE, "brake_r")
  rlamp(1.13, 1.22, tz - 0.10, tz + 0.16, MAT_LAMP_BLINK, "blink_rl")
  rlamp(-1.22, -1.13, tz - 0.10, tz + 0.16, MAT_LAMP_BLINK, "blink_rr")
  rlamp(-0.22, 0.22, tz - 0.08, tz + 0.06, MAT_LAMP_REV, "reverse")
  # Glowing front & rear destination blind signs above the windows (4 tris, lamp="cabin").
  add_lamp_quad(m, (fx + 0.02, -0.78, 2.74), (fx + 0.02, -0.78, 2.98),
                (fx + 0.02, 0.78, 2.98), (fx + 0.02, 0.78, 2.74),
                part=MAT_LAMP_CABIN, lamp="cabin", importance=1.8)
  add_lamp_quad(m, (rx - 0.02, 0.78, 2.74), (rx - 0.02, 0.78, 2.98),
                (rx - 0.02, -0.78, 2.98), (rx - 0.02, -0.78, 2.74),
                part=MAT_LAMP_CABIN, lamp="cabin", importance=1.8)

  tags = [
      TagDef("head_l", "body", (fx + 0.06, 0.84, fz), (1, 0, 0)),
      TagDef("head_r", "body", (fx + 0.06, -0.84, fz), (1, 0, 0)),
      TagDef("fog_l", "body", (fx + 0.06, 0.48, fz - 0.17), (1, 0, 0)),
      TagDef("fog_r", "body", (fx + 0.06, -0.48, fz - 0.17), (1, 0, 0)),
      TagDef("tail_l", "body", (rx - 0.06, 0.90, tz), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.06, -0.90, tz), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.06, 0.90, tz + 0.23), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.06, -0.90, tz + 0.23), (-1, 0, 0)),
      TagDef("blink_fl", "body", (fx + 0.06, 1.08, fz), (1, 0.3, 0)),
      TagDef("blink_fr", "body", (fx + 0.06, -1.08, fz), (1, -0.3, 0)),
      TagDef("blink_rl", "body", (rx - 0.06, 1.18, tz), (-1, 0.2, 0)),
      TagDef("blink_rr", "body", (rx - 0.06, -1.18, tz), (-1, -0.2, 0)),
      TagDef("reverse", "body", (rx - 0.06, 0.0, tz), (-1, 0, 0)),
      TagDef("cabin", "body", (0.0, 0.0, 2.35), (0, 0, 1)),
      TagDef("wheel_fl", "wheel_fl", (front_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (front_x, -track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "wheel_rl", (rear_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rr", "wheel_rr", (rear_x, -track_half, 0.04), (1, 0, 0)),
  ]
  lamps = [
      LampDef("head_l", (1.0, 0.96, 0.84), 0.56, LAMP_HEAD),
      LampDef("head_r", (1.0, 0.96, 0.84), 0.56, LAMP_HEAD),
      LampDef("fog_l", (1.0, 0.84, 0.42), 0.36, LAMP_FOG),
      LampDef("fog_r", (1.0, 0.84, 0.42), 0.36, LAMP_FOG),
      LampDef("tail_l", (1.0, 0.10, 0.08), 0.48, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.10, 0.08), 0.48, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.14, 0.08), 0.44, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.14, 0.08), 0.44, LAMP_BRAKE),
      LampDef("blink_fl", (1.0, 0.62, 0.08), 0.28, LAMP_BLINK),
      LampDef("blink_fr", (1.0, 0.62, 0.08), 0.28, LAMP_BLINK),
      LampDef("blink_rl", (1.0, 0.62, 0.08), 0.30, LAMP_BLINK),
      LampDef("blink_rr", (1.0, 0.62, 0.08), 0.30, LAMP_BLINK),
      LampDef("reverse", (0.94, 0.96, 1.0), 0.26, LAMP_REVERSE),
      LampDef("cabin", (1.0, 0.86, 0.46), 0.64, LAMP_CABIN),
  ]
  wc = [(front_x, track_half, wheel_r), (front_x, -track_half, wheel_r),
        (rear_x, track_half, wheel_r), (rear_x, -track_half, wheel_r)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Bold repaintable municipal night-bus lower body with crisp cream waistband stripe!
    is_b = (part == MAT_BODY)
    if np.any(is_b):
      z = P[is_b, 2]
      stripe = (z > 1.24) & (z < 1.38)
      grille = (N[is_b, 0] > 0.6) & (np.abs(P[is_b, 1]) < 0.72) & (z > 0.68) & (z < 1.18)
      col = np.tile(np.array([0.88, 0.24, 0.16]), (int(is_b.sum()), 1))
      col[stripe] = np.array([0.98, 0.94, 0.82])
      col[grille] = np.array([0.16, 0.16, 0.20])
      rgb[is_b] = col
      paint_ok = ~(stripe | grille)
      idx_b = np.where(is_b)[0]
      is_paint[idx_b[paint_ok]] = True

    # Upper panoramic glowing night-bus windows WITH COMICAL PASSENGER FACES INSIDE!
    is_a = (part == MAT_A)
    if np.any(is_a):
      p = P[is_a]
      n = N[is_a]
      x, y, z = p[:, 0], p[:, 1], p[:, 2]
      # Warm blazing tungsten interior base glow!
      col = np.tile(np.array([1.0, 0.90, 0.54]), (len(p), 1))
      sh = np.full(len(p), 28, dtype=np.uint8)

      # Dark vertical window mullions along sides (6 bays!) and front/rear corner pillars!
      side_face = np.abs(n[:, 1]) > 0.5
      end_face = np.abs(n[:, 0]) > 0.5
      pillar_s = side_face & ((np.abs(((x + 4.0) % 1.34) - 0.67) > 0.56) | (z < 1.62) | (z > 2.82))
      pillar_e = end_face & ((np.abs(y) > 1.04) | (z < 1.62) | (z > 2.74))
      frame = pillar_s | pillar_e
      col[frame] = np.array([0.20, 0.18, 0.22])
      sh[frame] = 0

      # Side windows: 6 comical passengers pressed up to the glass (bobbing heads, wide eyes, O-mouths, colourful coats)!
      bay_i = np.floor((x + 4.02) / 1.34).astype(int)
      bx = ((x + 4.02) % 1.34) - 0.67  # [-0.67 .. +0.67] inside each window bay
      head_z = 2.24 + 0.08 * np.sin(bay_i * 2.3)
      d_head = np.sqrt((bx / 0.24) ** 2 + ((z - head_z) / 0.24) ** 2)
      in_head = side_face & (~frame) & (d_head < 1.0)
      in_body = side_face & (~frame) & (z < head_z - 0.16) & (np.abs(bx) < 0.34)
      in_hair = in_head & (z > head_z + 0.10)
      # Wide shocked white eyes + dark pupils + startled O-mouth!
      in_eyes = in_head & (np.abs(z - (head_z + 0.02)) < 0.055) & (np.abs(np.abs(bx) - 0.085) < 0.05)
      in_pupil = in_head & (np.abs(z - (head_z + 0.02)) < 0.026) & (np.abs(np.abs(bx) - 0.085) < 0.024)
      in_mouth = in_head & (np.abs(bx) < 0.055) & (np.abs(z - (head_z - 0.10)) < 0.055)

      # Coat colours alternate per passenger bay!
      coat_pal = np.array([[0.18, 0.34, 0.72], [0.76, 0.18, 0.28], [0.18, 0.56, 0.36],
                           [0.64, 0.30, 0.66], [0.84, 0.46, 0.14], [0.22, 0.24, 0.30]])
      c_idx = np.clip(bay_i, 0, 5)
      col[in_body] = coat_pal[c_idx[in_body]]
      col[in_head] = np.array([0.96, 0.76, 0.56])
      col[in_hair] = np.array([0.20, 0.14, 0.10])
      col[in_eyes] = np.array([0.98, 0.98, 0.98])
      col[in_pupil] = np.array([0.08, 0.08, 0.10])
      col[in_mouth] = np.array([0.24, 0.08, 0.08])

      # Rear window (-x): THREE hilarious faces staring back out the rear glass at whoever is behind the bus!
      rear_w = (n[:, 0] < -0.5) & (~frame)
      for fy, fz_h, coat in ((-0.58, 2.24, [0.20, 0.36, 0.74]),
                             (0.00,  2.34, [0.82, 0.22, 0.20]),
                             (0.58,  2.20, [0.18, 0.58, 0.34])):
        dh = np.sqrt(((y - fy) / 0.21) ** 2 + ((z - fz_h) / 0.23) ** 2)
        hd = rear_w & (dh < 1.0)
        bd = rear_w & (z < fz_h - 0.16) & (np.abs(y - fy) < 0.26)
        ey = hd & (np.abs(z - (fz_h + 0.02)) < 0.05) & (np.abs(np.abs(y - fy) - 0.075) < 0.045)
        pu = hd & (np.abs(z - (fz_h + 0.02)) < 0.025) & (np.abs(np.abs(y - fy) - 0.075) < 0.022)
        mo = hd & (np.abs(y - fy) < 0.05) & (np.abs(z - (fz_h - 0.095)) < 0.05)
        col[bd] = np.array(coat)
        col[hd] = np.array([0.96, 0.76, 0.56])
        col[hd & (z > fz_h + 0.11)] = np.array([0.22, 0.15, 0.10])
        col[ey] = np.array([0.98, 0.98, 0.98])
        col[pu] = np.array([0.08, 0.08, 0.10])
        col[mo] = np.array([0.22, 0.06, 0.06])

      # Front windscreen (+x): determined bus driver in peaked cap gripping the wheel!
      front_w = (n[:, 0] > 0.5) & (~frame)
      dh_d = np.sqrt(((y - 0.42) / 0.24) ** 2 + ((z - 2.24) / 0.24) ** 2)
      hd_d = front_w & (dh_d < 1.0)
      bd_d = front_w & (z < 2.04) & (np.abs(y - 0.42) < 0.32)
      col[bd_d] = np.array([0.16, 0.22, 0.36])
      col[hd_d] = np.array([0.94, 0.72, 0.52])
      col[hd_d & (z > 2.34)] = np.array([0.14, 0.18, 0.30])
      col[hd_d & (np.abs(z - 2.26) < 0.045) & (np.abs(np.abs(y - 0.42) - 0.08) < 0.04)] = np.array([0.98, 0.98, 0.98])

      rgb[is_a] = col
      shine[is_a] = sh

    # Cream coach roof.
    rgb[part == MAT_B] = np.array([0.94, 0.92, 0.84])
    paint_wheel_materials(P, N, part, rgb, shine, wc, wheel_r, rim_col=(0.80, 0.80, 0.82), spokes=5)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine)
    # Bright glowing amber destination blinds!
    is_cb = (part == MAT_LAMP_CABIN)
    if np.any(is_cb):
      txt = (np.abs(P[is_cb, 2] - 2.86) < 0.045) & (np.sin(P[is_cb, 1] * 18.0) > 0.0)
      rgb[is_cb] = np.where(txt[:, None], np.array([0.18, 0.10, 0.04]), np.array([1.0, 0.86, 0.26]))
      shine[is_cb] = 30
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = standard_car_anims(pitch_brake=2.6, pitch_accel=-2.2, roll_drift=4.2, steer_deg=20.0, squat_land=-0.06)
  return Figure("gp_bus", m, sk, paint, anims, tags=tags, lamps=lamps,
                parts=[PartDef("wheel_still", True), PartDef("wheel_spin", False)],
                skin_size=128, radius=2.60, height=3.20)


def build_gp_tape():
  """Construct `gp_tape`: chunky high-contrast audio cassette readable at 40 m (<= 40 tris)."""
  sk = _static_sk()
  m = Mesh()
  # Main cassette shell standing upright (1.56 m wide in Y, 1.00 m tall in Z, 0.28 m thick in X -> 12 tris).
  m.merge(box((0.0, 0.0, 0.52), (0.28, 1.56, 1.00), bone="root_prop", part=MAT_A, flags=TRI_SHINY, importance=3.0))
  # Raised bottom trapezoid magnetic-tape bridge lip (12 tris -> total 24 tris!).
  m.merge(wedge((0.0, 0.0, 0.14), (0.34, 1.14, 0.26), top_scale=(0.86, 0.82),
                bone="root_prop", part=MAT_B, importance=1.4))

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Bold high-contrast retro cassette: crisp bright cream-yellow outer body, vivid coral-orange upper label strip,
    # deep charcoal center tape window, and TWO HUGE BRIGHT WHITE SPOOL REEL HUBS that read even at 40 m!
    is_a = (part == MAT_A)
    if np.any(is_a):
      y, z = P[is_a, 1], P[is_a, 2]
      face = np.abs(N[is_a, 0]) > 0.5
      # Shell frame border vs bright inner paper label.
      in_lbl = face & (np.abs(y) < 0.66) & (z > 0.30) & (z < 0.90)
      top_bar = in_lbl & (z > 0.72)
      # Dark central spool window spanning both reels!
      win = face & (np.abs(y) < 0.52) & (z > 0.42) & (z < 0.68)
      # Twin bold white spool rings + dark spindle centers at y = ±0.32, z = 0.55!
      r_l = np.sqrt((y - 0.31) ** 2 + (z - 0.55) ** 2)
      r_r = np.sqrt((y + 0.31) ** 2 + (z - 0.55) ** 2)
      spool_ring = face & ((r_l < 0.14) | (r_r < 0.14))
      spool_hole = face & ((r_l < 0.065) | (r_r < 0.065))

      col = np.tile(np.array([0.96, 0.92, 0.76]), (int(is_a.sum()), 1))
      col[in_lbl] = np.array([0.98, 0.98, 0.94])
      col[top_bar] = np.array([0.98, 0.34, 0.12])
      col[win] = np.array([0.14, 0.14, 0.18])
      col[spool_ring] = np.array([0.98, 0.98, 0.98])
      col[spool_hole] = np.array([0.16, 0.12, 0.10])
      rgb[is_a] = col
      shine[is_a] = np.where(spool_ring | top_bar, 24, 14)

    rgb[part == MAT_B] = np.array([0.22, 0.22, 0.26])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("gp_tape", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                skin_size=128, radius=0.88, height=1.06)


def build_gp_oil():
  """Construct `gp_oil`: vintage metal motor oil can with angled pouring spout and handle (<= 40 tris)."""
  sk = _static_sk()
  m = Mesh()
  # Squat tapered tin body (12 tris).
  m.merge(wedge((0.0, 0.0, 0.34), (0.58, 0.58, 0.64), top_scale=(0.68, 0.68),
                bone="root_prop", part=MAT_A, flags=TRI_SHINY, importance=2.4))
  # Long tapered brass pouring spout pointing forward-up (+x, +z) (12 tris).
  m.merge(wedge((0.36, 0.0, 0.80), (0.18, 0.16, 0.64), top_scale=(0.38, 0.38),
                rot=(0.0, 42.0, 0.0), bone="root_prop", part=MAT_B, flags=TRI_SHINY, importance=1.8))
  # Rear grip loop handle (2 double-sided quads = 4 tris -> total 28 tris!).
  m.merge(quad_strip([(-0.26, 0.0, 0.22), (-0.44, 0.0, 0.34), (-0.42, 0.0, 0.56), (-0.22, 0.0, 0.58)],
                     [(-0.26, 0.0, 0.14), (-0.52, 0.0, 0.32), (-0.50, 0.0, 0.62), (-0.22, 0.0, 0.66)],
                     bone="root_prop", part=MAT_C, flags=TRI_BOTH, importance=1.0))

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Classic scarlet-crimson oil tin with bright yellow-gold hazard band & dark oil drop!
    is_a = (part == MAT_A)
    if np.any(is_a):
      z = P[is_a, 2]
      band = (z > 0.24) & (z < 0.44)
      rgb[is_a] = np.where(band[:, None], np.array([0.98, 0.82, 0.14]), np.array([0.86, 0.16, 0.12]))
      shine[is_a] = 20
    rgb[part == MAT_B] = np.array([0.92, 0.74, 0.26])  # brass spout
    shine[part == MAT_B] = 26
    rgb[part == MAT_C] = np.array([0.22, 0.22, 0.26])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("gp_oil", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                skin_size=64, radius=0.58, height=1.08)


def build_gp_flare():
  """Construct `gp_flare`: bright flying road flare stick with pointed flame tail (+x forward, <= 40 tris)."""
  sk = _static_sk()
  m = Mesh()
  # Red-and-white cylindrical flare tube oriented along +x (12 tris).
  m.merge(box((0.20, 0.0, 0.0), (0.86, 0.22, 0.22), bone="root_prop", part=MAT_A, flags=TRI_SHINY, importance=2.2))
  # Pointed streaming flame cone tapering sharply backward along -x (4-sided open cone = 4 tris + bright inner collar 4 tris -> 22 tris!).
  b0 = m.add_vert((-0.24,  0.18,  0.0), bone="root_prop")
  b1 = m.add_vert((-0.24,  0.0,   0.18), bone="root_prop")
  b2 = m.add_vert((-0.24, -0.18,  0.0), bone="root_prop")
  b3 = m.add_vert((-0.24,  0.0,  -0.18), bone="root_prop")
  tip = m.add_vert((-1.05, 0.0, 0.0), bone="root_prop")
  for a, b in ((b0, b1), (b1, b2), (b2, b3), (b3, b0)):
    m.add_tri(a, b, tip, part=MAT_B, flags=TRI_BOTH, lamp="flame", importance=2.4)
  # Bright white-hot nose cap (2 tris -> total 18 tris <= 40!).
  add_lamp_quad(m, (0.64, -0.12, -0.12), (0.64, -0.12, 0.12),
                (0.64, 0.12, 0.12), (0.64, 0.12, -0.12),
                bone="root_prop", part=MAT_B, lamp="flame", importance=2.0)

  tags = [TagDef("flame", "root_prop", (-0.42, 0.0, 0.0), (-1, 0, 0))]
  lamps = [LampDef("flame", (1.0, 0.56, 0.16), 0.52, LAMP_BEACON)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    is_a = (part == MAT_A)
    if np.any(is_a):
      stripe = np.abs(P[is_a, 0] - 0.16) < 0.14
      rgb[is_a] = np.where(stripe[:, None], np.array([0.98, 0.98, 0.96]), np.array([0.96, 0.16, 0.12]))
      shine[is_a] = 22
    is_b = (part == MAT_B)
    if np.any(is_b):
      hot = P[is_b, 0] > -0.45
      rgb[is_b] = np.where(hot[:, None], np.array([1.0, 0.96, 0.72]), np.array([1.0, 0.44, 0.10]))
      shine[is_b] = 31
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("gp_flare", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=64, radius=0.88, height=0.38)


def build_gp_hook():
  """Construct `gp_hook`: unmistakable curved steel-and-yellow J-shaped tow hook (+x forward, <= 40 tris)."""
  sk = _static_sk()
  m = Mesh()
  # Cyan rope-eye collar at rear (-x) (12 tris).
  m.merge(box((-0.56, 0.0, 0.0), (0.24, 0.30, 0.22), bone="root_prop", part=MAT_C, flags=TRI_SHINY, importance=1.6))
  # Curved steel + yellow J-hook profile swept as a thick ribbon along a 5-point hook curve (24 tris -> 36 tris total!).
  outer = [(-0.44, -0.07, 0.0), (0.24, -0.07, 0.0), (0.58, 0.16, 0.0), (0.44, 0.50, 0.0), (0.06, 0.40, 0.0)]
  inner = [(-0.44,  0.07, 0.0), (0.18,  0.07, 0.0), (0.38, 0.18, 0.0), (0.30, 0.34, 0.0), (0.12, 0.28, 0.0)]
  top_o = [(x, y,  0.08) for x, y, _ in outer]
  top_i = [(x, y,  0.08) for x, y, _ in inner]
  bot_o = [(x, y, -0.08) for x, y, _ in outer]
  bot_i = [(x, y, -0.08) for x, y, _ in inner]
  m.merge(quad_strip(top_o, top_i, bone="root_prop", part=MAT_B, flags=TRI_BOTH | TRI_SHINY, importance=2.4))
  m.merge(quad_strip(bot_o, bot_i, bone="root_prop", part=MAT_B, flags=TRI_BOTH | TRI_SHINY, importance=2.0))
  m.merge(quad_strip(bot_o, top_o, bone="root_prop", part=MAT_A, flags=TRI_BOTH | TRI_SHINY, importance=1.8))

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    rgb[part == MAT_A] = np.array([0.80, 0.84, 0.88])
    shine[part == MAT_A] = 24
    rgb[part == MAT_B] = np.array([0.98, 0.72, 0.10])  # high-vis yellow hook barb
    shine[part == MAT_B] = 24
    rgb[part == MAT_C] = np.array([0.22, 0.78, 0.96])  # bright cyan rope collar (matches rope colour!)
    shine[part == MAT_C] = 20
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("gp_hook", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                skin_size=64, radius=0.72, height=0.44)


def build_gp_works():
  """Construct `gp_works`: roadworks barrier + blinking top lamp + two cones at y=±2.0 m in ONE figure (<= 40 tris)."""
  sk = _static_sk()
  m = Mesh()
  # Red-and-white diagonal striped roadworks plank across y = -1.35..+1.35 (12 tris).
  m.merge(box((0.0, 0.0, 0.92), (0.14, 2.70, 0.42), bone="root_prop", part=MAT_A, importance=2.6))
  # Twin angled dark trestle legs (2 double-sided quads = 4 tris).
  for sgn in (1.0, -1.0):
    m.merge(quad_strip([(-0.34, sgn * 1.12, 0.0), (0.34, sgn * 1.12, 0.0)],
                       [(-0.08, sgn * 1.12, 0.86), (0.08, sgn * 1.12, 0.86)],
                       bone="root_prop", part=MAT_C, flags=TRI_BOTH, importance=0.8))
  # Top blinking amber roadworks beacon housing at z = 1.32 (12 tris, lamp="beacon").
  m.merge(box((0.0, 0.0, 1.30), (0.20, 0.24, 0.30), bone="root_prop", part=MAT_B, lamp="beacon", importance=2.2))
  # Two flanking bright orange-and-white cones at y = ±2.00 m (4 tris each = 8 tris -> total 36 tris <= 40!).
  for sgn in (1.0, -1.0):
    m.merge(_pyramid4((0.0, sgn * 2.00, 0.0), 0.34, 0.34, 0.92, bone="root_prop", part=MAT_D, importance=2.0))

  tags = [TagDef("beacon", "root_prop", (0.0, 0.0, 1.35), (0, 0, 1))]
  lamps = [LampDef("beacon", (1.0, 0.68, 0.10), 0.48, LAMP_BEACON)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Diagonal red-and-white warning stripes on barrier plank!
    is_a = (part == MAT_A)
    if np.any(is_a):
      st = (np.sin((P[is_a, 1] + P[is_a, 2] * 0.9) * 7.5) > 0.0)[:, None]
      rgb[is_a] = np.where(st, np.array([0.96, 0.16, 0.12]), np.array([0.98, 0.98, 0.96]))
      shine[is_a] = 16
    # Amber blinking lamp lens!
    rgb[part == MAT_B] = np.array([1.0, 0.72, 0.12])
    shine[part == MAT_B] = 30
    rgb[part == MAT_C] = np.array([0.20, 0.22, 0.26])
    # Vivid fluorescent orange cones with bright reflective white band!
    is_d = (part == MAT_D)
    if np.any(is_d):
      band = (P[is_d, 2] > 0.38) & (P[is_d, 2] < 0.60)
      rgb[is_d] = np.where(band[:, None], np.array([0.98, 0.98, 0.98]), np.array([0.98, 0.38, 0.06]))
      shine[is_d] = np.where(band, 26, 12)
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("gp_works", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=2.36, height=1.48)


def build_gp_sling():
  """Construct `gp_sling`: breakdown lorry's recovery hook + yellow spreader & hanging sling cradle (<= 40 tris)."""
  sk = _static_sk()
  m = Mesh()
  # Heavy yellow-and-black striped crane pulley/hook block at top (origin at hook shackle z=0, 12 tris).
  m.merge(box((0.0, 0.0, 0.24), (0.36, 0.42, 0.48), bone="root_prop", part=MAT_A, flags=TRI_SHINY, importance=2.2))
  # Wide horizontal steel spreader bar below the hook (12 tris).
  m.merge(box((0.0, 0.0, -0.14), (0.24, 2.26, 0.16), bone="root_prop", part=MAT_B, flags=TRI_SHINY, importance=2.0))
  # Twin wide high-vis sling straps descending from spreader ends down to cradle beneath the car sills (4 tris x 2 = 8 tris)!
  for sgn in (1.0, -1.0):
    m.merge(quad_strip([(-0.18, sgn * 1.06, -0.18), (0.18, sgn * 1.06, -0.18)],
                       [(-0.22, sgn * 0.94, -1.24), (0.22, sgn * 0.94, -1.24)],
                       bone="root_prop", part=MAT_C, flags=TRI_BOTH, importance=1.8))
  # Bottom cradle strap connecting left and right slings under the car (2 tris -> total 34 tris <= 40!).
  m.merge(quad_strip([(-0.22, -0.94, -1.24), (0.22, -0.94, -1.24)],
                     [(-0.22,  0.94, -1.24), (0.22,  0.94, -1.24)],
                     bone="root_prop", part=MAT_C, flags=TRI_BOTH, importance=1.6))

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Hazard yellow-and-black pulley hook block!
    is_a = (part == MAT_A)
    if np.any(is_a):
      st = (np.sin((P[is_a, 1] + P[is_a, 2]) * 18.0) > 0.0)[:, None]
      rgb[is_a] = np.where(st, np.array([0.98, 0.78, 0.10]), np.array([0.14, 0.14, 0.18]))
      shine[is_a] = 16
    rgb[part == MAT_B] = np.array([0.72, 0.76, 0.80])
    shine[part == MAT_B] = 22
    # Vivid safety-orange woven recovery sling straps!
    rgb[part == MAT_C] = np.array([0.98, 0.44, 0.08])
    shine[part == MAT_C] = 10
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("gp_sling", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                skin_size=64, radius=1.28, height=1.74)
