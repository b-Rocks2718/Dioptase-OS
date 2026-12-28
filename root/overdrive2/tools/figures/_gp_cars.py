"""Grand Prix roster cars for OVERDRIVE 2: ole, bell, rex, lou.

Each car is strictly <= 220 triangles (for 12-car 60 fps races), follows `odette`'s exact
first 8 poses (stand, brake, accel, drift_l, drift_r, steer_l, steer_r, land) and exact
first 13 lamp tags (head_l/r, fog_l/r, tail_l/r, brake_l/r, blink_fl/fr/rl/rr, reverse),
uses swappable `wheel_still` / `wheel_spin` parts, exposes a contiguous repaintable
`is_paint=True` skin slice, and has a bold rear silhouette readable at 60 m (~25 px wide).
"""

import math
import numpy as np
from sculpt import (
    Mesh, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_FOG, LAMP_TAIL, LAMP_BRAKE, LAMP_BLINK, LAMP_REVERSE, LAMP_ROOF,
    box, wedge, rod, quad_strip,
    fbm3, smoothstep,
)
from _car_common import (
    MAT_BODY, MAT_TRIM, MAT_CHROME, MAT_GLASS, MAT_UNDER, MAT_SEAT, MAT_DASH,
    MAT_LAMP_HEAD, MAT_LAMP_FOG, MAT_LAMP_TAIL, MAT_LAMP_BRAKE, MAT_LAMP_BLINK,
    MAT_LAMP_REV, MAT_LAMP_ROOF,
    make_car_skeleton, standard_car_anims, add_four_wheels,
    add_car_hull, add_lamp_quad, add_window_quad,
    paint_wheel_materials, paint_standard_lamps_and_glass,
)

# Shared GP custom material IDs (>= 40).
MAT_DECK = 40
MAT_ACCENT = 41
MAT_BRIGHT = 42
MAT_DRIVER = 43
MAT_HAT = 44
MAT_ROOF = 45
MAT_SIGN = 46


def _drop_rear_tris(sub, x_cut):
  """Remove rear-facing triangles whose vertices all lie behind x_cut, keeping parallel arrays synced."""
  keep = [i for i, (a, b, c) in enumerate(sub.tris)
          if not (sub.verts[a][0] < x_cut and sub.verts[b][0] < x_cut and sub.verts[c][0] < x_cut)]
  sub.tris = [sub.tris[i] for i in keep]
  sub.flags = [sub.flags[i] for i in keep]
  sub.parts = [sub.parts[i] for i in keep]
  sub.importance = [sub.importance[i] for i in keep]
  sub.vis_groups = [sub.vis_groups[i] for i in keep]
  sub.lamp_names = [sub.lamp_names[i] for i in keep]
  return sub


def _add_odette_lamps(m, fx, rx, fz, tz, hy_out, hy_in, ty_in, ty_out,
                      front_x, rear_x, track_half, extra_lamps=()):
  """Add standard 13 lamp quads, tags, and LampDefs in `odette`'s exact bit order."""
  # Front headlamps, fogs, and front indicators (12 tris).
  for sgn, hl, fl, bl in ((1.0, "head_l", "fog_l", "blink_fl"),
                          (-1.0, "head_r", "fog_r", "blink_fr")):
    y0, y1 = sgn * hy_out - 0.10, sgn * hy_out + 0.10
    add_lamp_quad(m, (fx + 0.015, y0, fz - 0.08), (fx + 0.015, y0, fz + 0.08),
                  (fx + 0.015, y1, fz + 0.08), (fx + 0.015, y1, fz - 0.08),
                  part=MAT_LAMP_HEAD, lamp=hl)
    y0, y1 = sgn * hy_in - 0.07, sgn * hy_in + 0.07
    add_lamp_quad(m, (fx + 0.018, y0, fz - 0.15), (fx + 0.018, y0, fz - 0.08),
                  (fx + 0.018, y1, fz - 0.08), (fx + 0.018, y1, fz - 0.15),
                  part=MAT_LAMP_FOG, lamp=fl)
    y0, y1 = sgn * (hy_out + 0.11) - 0.04, sgn * (hy_out + 0.11) + 0.04
    add_lamp_quad(m, (fx + 0.016, y0, fz - 0.14), (fx + 0.016, y0, fz - 0.08),
                  (fx + 0.016, y1, fz - 0.08), (fx + 0.016, y1, fz - 0.14),
                  part=MAT_LAMP_BLINK, lamp=bl)

  # Rear tail, brake, rear indicators, and reverse lamps (14 tris).
  def rear_lamp(y_lo, y_hi, z_lo, z_hi, part_id, lname):
    add_lamp_quad(m, (rx - 0.015, y_hi, z_lo), (rx - 0.015, y_hi, z_hi),
                  (rx - 0.015, y_lo, z_hi), (rx - 0.015, y_lo, z_lo),
                  part=part_id, lamp=lname, importance=1.6)

  rear_lamp(ty_in, ty_out, tz - 0.055, tz + 0.055, MAT_LAMP_TAIL, "tail_l")
  rear_lamp(-ty_out, -ty_in, tz - 0.055, tz + 0.055, MAT_LAMP_TAIL, "tail_r")
  rear_lamp(ty_in + 0.04, ty_out - 0.04, tz + 0.060, tz + 0.115, MAT_LAMP_BRAKE, "brake_l")
  rear_lamp(-(ty_out - 0.04), -(ty_in + 0.04), tz + 0.060, tz + 0.115, MAT_LAMP_BRAKE, "brake_r")
  rear_lamp(ty_out + 0.01, ty_out + 0.09, tz - 0.05, tz + 0.06, MAT_LAMP_BLINK, "blink_rl")
  rear_lamp(-(ty_out + 0.09), -(ty_out + 0.01), tz - 0.05, tz + 0.06, MAT_LAMP_BLINK, "blink_rr")
  rear_lamp(-0.14, 0.14, tz - 0.045, tz + 0.030, MAT_LAMP_REV, "reverse")

  tags = [
      TagDef("head_l", "body", (fx + 0.04, hy_out, fz), (1, 0, 0)),
      TagDef("head_r", "body", (fx + 0.04, -hy_out, fz), (1, 0, 0)),
      TagDef("fog_l", "body", (fx + 0.04, hy_in, fz - 0.115), (1, 0, 0)),
      TagDef("fog_r", "body", (fx + 0.04, -hy_in, fz - 0.115), (1, 0, 0)),
      TagDef("tail_l", "body", (rx - 0.04, 0.5 * (ty_in + ty_out), tz), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -0.5 * (ty_in + ty_out), tz), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, 0.5 * (ty_in + ty_out), tz + 0.085), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -0.5 * (ty_in + ty_out), tz + 0.085), (-1, 0, 0)),
      TagDef("blink_fl", "body", (fx + 0.04, hy_out + 0.11, fz - 0.11), (1, 0.3, 0)),
      TagDef("blink_fr", "body", (fx + 0.04, -(hy_out + 0.11), fz - 0.11), (1, -0.3, 0)),
      TagDef("blink_rl", "body", (rx - 0.04, ty_out + 0.05, tz), (-1, 0.2, 0)),
      TagDef("blink_rr", "body", (rx - 0.04, -(ty_out + 0.05), tz), (-1, -0.2, 0)),
      TagDef("reverse", "body", (rx - 0.04, 0.0, tz), (-1, 0, 0)),
  ]
  lamps = [
      LampDef("head_l", (1.0, 0.96, 0.86), 0.36, LAMP_HEAD),
      LampDef("head_r", (1.0, 0.96, 0.86), 0.36, LAMP_HEAD),
      LampDef("fog_l", (1.0, 0.88, 0.50), 0.26, LAMP_FOG),
      LampDef("fog_r", (1.0, 0.88, 0.50), 0.26, LAMP_FOG),
      LampDef("tail_l", (1.0, 0.10, 0.08), 0.38, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.10, 0.08), 0.38, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.15, 0.10), 0.34, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.15, 0.10), 0.34, LAMP_BRAKE),
      LampDef("blink_fl", (1.0, 0.62, 0.10), 0.22, LAMP_BLINK),
      LampDef("blink_fr", (1.0, 0.62, 0.10), 0.22, LAMP_BLINK),
      LampDef("blink_rl", (1.0, 0.62, 0.10), 0.24, LAMP_BLINK),
      LampDef("blink_rr", (1.0, 0.62, 0.10), 0.24, LAMP_BLINK),
      LampDef("reverse", (0.94, 0.96, 1.0), 0.22, LAMP_REVERSE),
  ]
  for td, ld in extra_lamps:
    tags.append(td)
    lamps.append(ld)
  tags.extend([
      TagDef("wheel_fl", "wheel_fl", (front_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (front_x, -track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rl", "wheel_rl", (rear_x, track_half, 0.04), (1, 0, 0)),
      TagDef("wheel_rr", "wheel_rr", (rear_x, -track_half, 0.04), (1, 0, 0)),
  ])
  parts = [
      PartDef("wheel_still", default_on=True),
      PartDef("wheel_spin", default_on=False),
  ]
  return tags, lamps, parts


def build_ole():
  """Construct `ole`: the ferry man's boat-decked roadster with life buoy and yellow sou'wester (<= 220 tris)."""
  front_x, rear_x = 1.38, -1.24
  track_half, wheel_r, wheel_w = 0.84, 0.36, 0.25
  sk = make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.52)
  m = Mesh()

  # Flared marine-hull body with pointed prow and broad timber stern deck (4 slices = 38 tris).
  slices = [
      (-2.18, 0.78, 0.28, 0.92, 0.76, 0.88, 0.88, False),  # boat transom stern
      (-0.62, 0.88, 0.24, 0.98, 0.78, 0.92, 0.88, False),  # midship deck
      (0.92,  0.88, 0.24, 0.96, 0.76, 0.88, 0.84, False),  # forward gunwale
      (2.26,  0.54, 0.30, 0.64, 0.70, 0.56, 0.78, False),  # flared boat prow
  ]
  add_car_hull(m, slices, bone="body", front_part=MAT_BODY, rear_part=MAT_BODY)

  # Raised planked teak rear deck panel (2 tris, unmistakable warm wood deck!).
  d0 = m.add_vert((-2.14, -0.82, 0.90), bone="body")
  d1 = m.add_vert((-2.14,  0.82, 0.90), bone="body")
  d2 = m.add_vert((-0.58,  0.86, 0.90), bone="body")
  d3 = m.add_vert((-0.58, -0.86, 0.90), bone="body")
  m.add_quad(d0, d1, d2, d3, part=MAT_DECK, importance=2.2)

  # Brass-framed bridge windscreen cowl + side helm wings (6 tris).
  add_window_quad(m, (0.64, -0.78, 0.85), (0.36, -0.72, 1.24),
                  (0.36, 0.72, 1.24), (0.64, 0.78, 0.85), bone="body", importance=1.2)
  # Forward helm rail bar across top of screen (2 tris).
  m.merge(quad_strip([(0.36, -0.74, 1.24), (0.36, 0.74, 1.24)],
                     [(0.32, -0.74, 1.29), (0.32, 0.74, 1.29)],
                     bone="body", part=MAT_CHROME, flags=TRI_SHINY | TRI_BOTH, importance=0.6))

  # Ole sitting upright at the wheel (+y): navy pea coat + bright yellow oilskin sou'wester hat! (24 tris)
  dy = 0.30
  m.merge(wedge((-0.18, dy, 1.00), (0.36, 0.50, 0.38), top_scale=(0.82, 0.86),
                bone="body", part=MAT_DRIVER, smooth=True, importance=1.5))
  m.merge(wedge((-0.18, dy, 1.32), (0.34, 0.36, 0.24), top_scale=(0.66, 0.66),
                bone="body", part=MAT_HAT, smooth=True, importance=2.2))

  # Big bright orange-and-white ring lifebuoy mounted upright on the starboard rear rail (6-sided ring = 24 tris)!
  # Centered right in rear view at x = -1.78, y = -0.34, z = 1.18 so it pops at 60 m!
  bx, by, bz = -1.82, -0.32, 1.20
  r_out, r_in, th = 0.34, 0.17, 0.055
  pts_fo, pts_fi, pts_bo, pts_bi = [], [], [], []
  for k in range(7):
    a = 2.0 * math.pi * (k % 6) / 6.0
    cy, cz = math.cos(a), math.sin(a)
    pts_fo.append((bx + th, by + cy * r_out, bz + cz * r_out))
    pts_fi.append((bx + th, by + cy * r_in,  bz + cz * r_in))
    pts_bo.append((bx - th, by + cy * r_out, bz + cz * r_out))
    pts_bi.append((bx - th, by + cy * r_in,  bz + cz * r_in))
  m.merge(quad_strip(pts_fo, pts_fi, bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=2.6))
  m.merge(quad_strip(pts_bi, pts_bo, bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=2.6))
  # Port-side little brass bollard/mast post with stern riding lantern on the left rail (12 tris)!
  m.merge(box((-1.88, 0.68, 1.18), (0.12, 0.12, 0.62), bone="body", part=MAT_CHROME, importance=1.0))

  # Four wheels (sides=6, wheel_still + wheel_spin = 80 tris).
  add_four_wheels(m, front_x, rear_x, track_half, wheel_r, wheel_w, sides=6, rim_ratio=0.66, dish=0.03)

  tags, lamps, parts = _add_odette_lamps(
      m, slices[-1][0], slices[0][0], 0.62, 0.56, 0.48, 0.26, 0.24, 0.72,
      front_x, rear_x, track_half,
  )
  wheel_centers = [
      (front_x, track_half, wheel_r), (front_x, -track_half, wheel_r),
      (rear_x, track_half, wheel_r), (rear_x, -track_half, wheel_r),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=4.0, octaves=2, seed=101)
    # Paintable marine navy hull with crisp white waterline sheer stripe & dark red antifouling bottom!
    is_b = (part == MAT_BODY)
    if np.any(is_b):
      z = P[is_b, 2]
      stripe = (z > 0.72) & (z < 0.81) & (np.abs(N[is_b, 2]) < 0.6)
      keel = z < 0.36
      col = np.tile(np.array([0.16, 0.34, 0.58]), (int(is_b.sum()), 1))
      col = col * (0.94 + 0.12 * n1[is_b, None])
      col[stripe] = np.array([0.94, 0.94, 0.92])
      col[keel] = np.array([0.52, 0.16, 0.14])
      rgb[is_b] = col
      paint_ok = np.ones(int(is_b.sum()), dtype=bool)
      paint_ok[stripe | keel] = False
      idx_b = np.where(is_b)[0]
      is_paint[idx_b[paint_ok]] = True

    # Planked warm golden-brown teak stern deck!
    is_d = (part == MAT_DECK)
    if np.any(is_d):
      plank = (np.sin(P[is_d, 1] * 38.0) > 0.75).astype(np.float64)
      rgb[is_d] = np.array([0.66, 0.44, 0.22]) * (1.0 - 0.35 * plank[:, None])

    # Vivid orange-and-white quartered lifebuoy!
    is_a = (part == MAT_ACCENT)
    if np.any(is_a):
      ang = np.arctan2(P[is_a, 2] - bz, P[is_a, 1] - by)
      band = (np.abs(np.sin(ang * 2.0)) < 0.32)[:, None]
      rgb[is_a] = np.where(band, np.array([0.96, 0.96, 0.94]), np.array([0.98, 0.36, 0.08]))
      shine[is_a] = 16

    # Ole: dark oilskin pea-coat + bright yellow sou'wester hat!
    rgb[part == MAT_DRIVER] = np.array([0.14, 0.18, 0.28])
    rgb[part == MAT_HAT] = np.array([0.98, 0.80, 0.12])
    shine[part == MAT_HAT] = 14

    paint_wheel_materials(P, N, part, rgb, shine, wheel_centers, wheel_r, rim_col=(0.82, 0.80, 0.72), spokes=5)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine, glass_tint=(0.24, 0.36, 0.46))
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = standard_car_anims(pitch_brake=4.2, pitch_accel=-3.4, roll_drift=6.4, steer_deg=23.0, squat_land=-0.10)
  return Figure("ole", m, sk, paint, anims, tags=tags, lamps=lamps, parts=parts, skin_size=128, radius=1.18, height=1.54)


def build_bell():
  """Construct `bell`: petrol attendant's small tow truck with pump, A-frame boom, and roof sign (<= 220 tris)."""
  front_x, rear_x = 1.44, -1.26
  track_half, wheel_r, wheel_w = 0.86, 0.38, 0.27
  sk = make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.56)
  m = Mesh()

  # Sturdy low-bed recovery truck chassis (4 slices = 38 tris).
  slices = [
      (-2.28, 0.86, 0.30, 0.96, 0.82, 0.92, 0.86, False),  # flatbed tail
      (-0.18, 0.88, 0.26, 0.98, 0.82, 0.94, 0.86, False),  # cab rear bulkhead
      (1.24,  0.88, 0.26, 0.96, 0.80, 0.90, 0.84, False),  # cab nose
      (2.26,  0.84, 0.28, 0.90, 0.76, 0.84, 0.80, False),  # snub utility grille
  ]
  add_car_hull(m, slices, bone="body", front_part=MAT_TRIM, rear_part=MAT_BODY)

  # Upright boxy truck cab (open rear window wall so Bell shows inside through the rear glass! 10 tris).
  _cab = wedge((0.52, 0.0, 1.28), (1.36, 1.72, 0.86), top_scale=(0.86, 0.92),
               bone="body", part=MAT_BODY, flags=TRI_SHINY | TRI_BOTH, importance=2.0)
  m.merge(_drop_rear_tris(_cab, 0.0))
  # Bell sitting on driver side (+y) visible through the rear cab glass (10 tris).
  _hb = [(-0.02, 0.14, 1.02), (0.34, 0.14, 1.02), (0.34, 0.50, 1.02), (-0.02, 0.50, 1.02), (-0.02, 0.14, 1.02)]
  _ht = [(0.02, 0.18, 1.48), (0.30, 0.18, 1.48), (0.30, 0.46, 1.48), (0.02, 0.46, 1.48), (0.02, 0.18, 1.48)]
  m.merge(quad_strip(_hb, _ht, bone="body", part=MAT_DRIVER, flags=TRI_BOTH, importance=1.2))
  v0, v1, v2, v3 = [m.add_vert(p, bone="body") for p in _ht[:4]]
  m.add_quad(v0, v1, v2, v3, part=MAT_HAT, importance=1.2)
  add_window_quad(m, (1.20, -0.76, 0.94), (1.11, -0.72, 1.62),
                  (1.11, 0.72, 1.62), (1.20, 0.76, 0.94), bone="body", importance=1.0)
  add_window_quad(m, (-0.17, 0.74, 0.96), (-0.09, 0.70, 1.60),
                  (-0.09, -0.70, 1.60), (-0.17, -0.74, 0.96), bone="body", importance=1.1)

  # Illuminated petrol-station roof sign box across the top of the cab (12 tris — unmistakable at 60 m!).
  m.merge(box((0.52, 0.0, 1.90), (0.34, 1.46, 0.38), bone="body", part=MAT_SIGN, importance=2.6))

  # Tall bright crimson vintage petrol pump standing in the right bed + angled steel A-frame tow boom (28 tris)!
  m.merge(box((-0.78, -0.44, 1.38), (0.48, 0.48, 1.04), bone="body", part=MAT_ACCENT, flags=TRI_SHINY, importance=2.2))
  # Tow crane A-frame angled back over the rear tail (two bold triangular struts + hanging hook bar = 16 tris!).
  for sgn in (1.0, -1.0):
    m.merge(quad_strip([(-0.48, sgn * 0.62, 0.88), (-2.10, sgn * 0.08, 2.02)],
                       [(-0.48, sgn * 0.44, 0.88), (-2.10, sgn * 0.01, 1.86)],
                       bone="body", part=MAT_ROOF, flags=TRI_BOTH, importance=1.8))
  # Hanging tow hook block dangling cleanly at the tip of the A-frame boom (12 tris)!
  m.merge(box((-2.16, 0.0, 1.48), (0.18, 0.24, 0.34), bone="body", part=MAT_CHROME, importance=1.6))

  # Four sturdy utility wheels (sides=6 = 80 tris).
  add_four_wheels(m, front_x, rear_x, track_half, wheel_r, wheel_w, sides=6, rim_ratio=0.62, dish=0.03)

  tags, lamps, parts = _add_odette_lamps(
      m, slices[-1][0], slices[0][0], 0.58, 0.56, 0.64, 0.36, 0.30, 0.78,
      front_x, rear_x, track_half,
      extra_lamps=[(TagDef("beacon", "body", (0.52, 0.0, 2.16), (0, 0, 1)),
                    LampDef("beacon", (1.0, 0.72, 0.14), 0.34, LAMP_ROOF))],
  )
  wheel_centers = [
      (front_x, track_half, wheel_r), (front_x, -track_half, wheel_r),
      (rear_x, track_half, wheel_r), (rear_x, -track_half, wheel_r),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=4.0, octaves=2, seed=107)
    # Paintable service-station mint-cream body with crisp warm cream upper cab roof!
    is_b = (part == MAT_BODY)
    if np.any(is_b):
      top_cab = P[is_b, 2] > 1.56
      col = np.tile(np.array([0.36, 0.76, 0.66]), (int(is_b.sum()), 1)) * (0.94 + 0.12 * n1[is_b, None])
      col[top_cab] = np.array([0.95, 0.93, 0.84])
      rgb[is_b] = col
      paint_ok = ~top_cab
      idx_b = np.where(is_b)[0]
      is_paint[idx_b[paint_ok]] = True

    # Glowing warm petrol-station roof sign with red/amber service stripes!
    is_s = (part == MAT_SIGN)
    if np.any(is_s):
      band = (np.abs(P[is_s, 2] - 1.90) < 0.08)[:, None]
      rgb[is_s] = np.where(band, np.array([0.96, 0.24, 0.14]), np.array([1.0, 0.94, 0.66]))
      shine[is_s] = 28

    # Bright red vintage petrol pump with white dial face!
    is_a = (part == MAT_ACCENT)
    if np.any(is_a):
      dial = (P[is_a, 2] > 1.44) & (P[is_a, 2] < 1.72) & (np.abs(P[is_a, 1] + 0.44) < 0.16)
      rgb[is_a] = np.where(dial[:, None], np.array([0.98, 0.96, 0.88]), np.array([0.92, 0.18, 0.14]))
      shine[is_a] = np.where(dial, 22, 0)

    # Hazard yellow-black steel tow A-frame!
    is_r = (part == MAT_ROOF)
    if np.any(is_r):
      st = (np.sin(P[is_r, 0] * 14.0 + P[is_r, 2] * 14.0) > 0.0)[:, None]
      rgb[is_r] = np.where(st, np.array([0.98, 0.76, 0.12]), np.array([0.16, 0.16, 0.18]))

    # Bell's warm skin/hair & service-station cap visible through rear glass.
    is_dr = (part == MAT_DRIVER)
    if np.any(is_dr):
      cap = P[is_dr, 2] > 1.32
      rgb[is_dr] = np.where(cap[:, None], np.array([0.92, 0.22, 0.16]), np.array([0.86, 0.66, 0.48]))
    rgb[part == MAT_HAT] = np.array([0.94, 0.22, 0.16])

    paint_wheel_materials(P, N, part, rgb, shine, wheel_centers, wheel_r, rim_col=(0.84, 0.82, 0.74), spokes=5)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine, glass_tint=(0.24, 0.34, 0.42))
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = standard_car_anims(pitch_brake=3.4, pitch_accel=-2.6, roll_drift=4.8, steer_deg=22.0, squat_land=-0.08)
  return Figure("bell", m, sk, paint, anims, tags=tags, lamps=lamps, parts=parts, skin_size=128, radius=1.24, height=2.16)


def build_rex():
  """Construct `rex`: compact open roadster with Rex the dog upright, ears streaming in the wind (<= 220 tris)."""
  front_x, rear_x = 1.18, -1.08
  track_half, wheel_r, wheel_w = 0.78, 0.34, 0.24
  sk = make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.48)
  # Animated floppy ears streaming in the wind!
  sk.add("ear_l", "body", (-0.16, 0.22, 1.24))
  sk.add("ear_r", "body", (-0.16, -0.22, 1.24))
  m = Mesh()

  # Compact rounded stubby open roadster hull (4 slices = 38 tris).
  slices = [
      (-1.82, 0.76, 0.24, 0.86, 0.68, 0.76, 0.76, False),  # cheeky stubby tail
      (-0.68, 0.82, 0.20, 0.90, 0.70, 0.80, 0.78, False),  # open cockpit rim
      (0.76,  0.80, 0.20, 0.88, 0.68, 0.78, 0.74, False),  # low cowl
      (1.88,  0.70, 0.22, 0.76, 0.58, 0.66, 0.62, False),  # cheerful rounded nose
  ]
  add_car_hull(m, slices, bone="body", front_part=MAT_BODY, rear_part=MAT_BODY)

  # Low wraparound bug windscreen (2 tris) + twin chrome roll hoop behind Rex (4 tris).
  add_window_quad(m, (0.64, -0.68, 0.75), (0.42, -0.62, 0.98),
                  (0.42, 0.62, 0.98), (0.64, 0.68, 0.75), bone="body", importance=0.9)

  # Rex the dog sitting bolt upright right on center so he dominates the silhouette from behind!
  # Chest & upright neck (crimson collar painted onto upper neck band!) + big dog head + snout + 2 floppy ears!
  m.merge(wedge((-0.20, 0.0, 0.96), (0.44, 0.52, 0.44), top_scale=(0.80, 0.82),
                bone="body", part=MAT_DRIVER, smooth=True, importance=2.0))
  # Big cheerful dog head + forward snout (24 tris).
  m.merge(wedge((-0.16, 0.0, 1.34), (0.38, 0.36, 0.34), top_scale=(0.82, 0.84),
                bone="body", part=MAT_DRIVER, smooth=True, importance=2.4))
  m.merge(wedge((0.08, 0.0, 1.28), (0.24, 0.20, 0.18), top_scale=(0.72, 0.76),
                bone="body", part=MAT_HAT, smooth=True, importance=1.8))
  # Two big expressive floppy ears streaming back & outward in the slipstream (12 tris x 2 = 24 tris)!
  for bname, sgn in (("ear_l", 1.0), ("ear_r", -1.0)):
    m.merge(wedge((-0.36, sgn * 0.40, 1.35), (0.54, 0.16, 0.22),
                  top_scale=(0.65, 0.70), rot=(sgn * 22.0, -10.0, sgn * 28.0),
                  bone=bname, part=MAT_ROOF, smooth=True, importance=2.6))

  # Four chunky compact wheels (sides=6 = 80 tris).
  add_four_wheels(m, front_x, rear_x, track_half, wheel_r, wheel_w, sides=6, rim_ratio=0.66, dish=0.03)

  tags, lamps, parts = _add_odette_lamps(
      m, slices[-1][0], slices[0][0], 0.50, 0.52, 0.56, 0.30, 0.22, 0.68,
      front_x, rear_x, track_half,
  )
  wheel_centers = [
      (front_x, track_half, wheel_r), (front_x, -track_half, wheel_r),
      (rear_x, track_half, wheel_r), (rear_x, -track_half, wheel_r),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=5.0, octaves=2, seed=113)
    # Paintable vivid fiery tangerine-orange roadster with crisp white twin racing stripes (distinct from Veit's yellow)!
    is_b = (part == MAT_BODY)
    if np.any(is_b):
      stripe = (np.abs(P[is_b, 1]) < 0.20) & (N[is_b, 2] > 0.3)
      col = np.tile(np.array([0.96, 0.38, 0.08]), (int(is_b.sum()), 1)) * (0.95 + 0.10 * n1[is_b, None])
      col[stripe] = np.array([0.96, 0.96, 0.92])
      rgb[is_b] = col
      paint_ok = ~stripe
      idx_b = np.where(is_b)[0]
      is_paint[idx_b[paint_ok]] = True

    # Rex's warm golden-cinnamon coat, crimson collar band at neck, cream muzzle with black nose tip, chocolate floppy ears!
    is_dr = (part == MAT_DRIVER)
    if np.any(is_dr):
      collar = (P[is_dr, 2] > 1.07) & (P[is_dr, 2] < 1.18)
      coat = np.array([0.76, 0.48, 0.20]) * (0.92 + 0.16 * n1[is_dr, None])
      coat[collar] = np.array([0.96, 0.16, 0.14])
      rgb[is_dr] = coat
      shine[is_dr] = np.where(collar, 12, 0)
    is_h = (part == MAT_HAT)
    if np.any(is_h):
      nose = P[is_h, 0] > 0.15
      rgb[is_h] = np.where(nose[:, None], np.array([0.10, 0.09, 0.10]), np.array([0.88, 0.72, 0.46]))
    rgb[part == MAT_ROOF] = np.array([0.62, 0.34, 0.14])

    paint_wheel_materials(P, N, part, rgb, shine, wheel_centers, wheel_r, rim_col=(0.88, 0.86, 0.80), spokes=5)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine, glass_tint=(0.28, 0.38, 0.48))
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  def ear_pose(p, name):
    if name == "drift_l":
      p["ear_l"] = (12.0, -8.0, 18.0)
      p["ear_r"] = (-16.0, -8.0, 26.0)
    elif name == "drift_r":
      p["ear_l"] = (16.0, -8.0, -26.0)
      p["ear_r"] = (-12.0, -8.0, -18.0)
    elif name == "brake":
      p["ear_l"] = (-14.0, 14.0, -10.0)
      p["ear_r"] = (14.0, 14.0, 10.0)
    else:
      p["ear_l"] = (6.0, -6.0, 8.0)
      p["ear_r"] = (-6.0, -6.0, -8.0)

  anims = standard_car_anims(pitch_brake=4.6, pitch_accel=-4.0, roll_drift=7.2,
                             steer_deg=26.0, squat_land=-0.10, extra_bones_fn=ear_pose)
  # Joyful 4-frame looping ear-flap in `stand`!
  flap = []
  for k in range(4):
    ph = 2.0 * math.pi * k / 4.0
    flap.append({
        "ear_l": (math.sin(ph) * 14.0, -6.0 + math.cos(ph) * 8.0, 6.0 + math.sin(ph) * 10.0),
        "ear_r": (-math.sin(ph) * 14.0, -6.0 - math.cos(ph) * 8.0, -6.0 - math.sin(ph) * 10.0),
    })
  anims[0] = AnimDef("stand", flap, ticks=5, loop=True)
  return Figure("rex", m, sk, paint, anims, tags=tags, lamps=lamps, parts=parts, skin_size=128, radius=1.08, height=1.52)


def build_lou():
  """Construct `lou`: wide vintage broadcast estate with rooftop dish and horn speaker (<= 220 tris)."""
  front_x, rear_x = 1.48, -1.42
  track_half, wheel_r, wheel_w = 0.88, 0.35, 0.25
  sk = make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.52)
  m = Mesh()

  # Long wide classic station-wagon lower hull (4 slices = 38 tris).
  slices = [
      (-2.42, 0.90, 0.24, 0.98, 0.78, 0.92, 0.86, False),  # wide square estate tailgate
      (-0.96, 0.92, 0.22, 1.00, 0.78, 0.94, 0.86, False),  # long cargo flank
      (0.84,  0.90, 0.22, 0.98, 0.76, 0.90, 0.84, False),  # broad bonnet cowl
      (2.40,  0.84, 0.24, 0.90, 0.66, 0.82, 0.72, False),  # wide classic grille
  ]
  add_car_hull(m, slices, bone="body", front_part=MAT_CHROME, rear_part=MAT_BODY)

  # Long cream-roofed estate greenhouse (open rear wall so Lou & yellow headphones show through rear glass! 10 tris).
  _gh = wedge((-0.78, 0.0, 1.15), (2.78, 1.66, 0.60), top_scale=(0.84, 0.88),
              bone="body", part=MAT_ROOF, flags=TRI_SHINY | TRI_BOTH, importance=1.8)
  m.merge(_drop_rear_tris(_gh, -1.5))
  # Lou's head with big yellow studio headphones visible through the wide rear tailgate glass (10 tris).
  _lb = [(-0.88, 0.14, 0.94), (-0.52, 0.14, 0.94), (-0.52, 0.54, 0.94), (-0.88, 0.54, 0.94), (-0.88, 0.14, 0.94)]
  _lt = [(-0.84, 0.18, 1.36), (-0.56, 0.18, 1.36), (-0.56, 0.50, 1.36), (-0.84, 0.50, 1.36), (-0.84, 0.18, 1.36)]
  m.merge(quad_strip(_lb, _lt, bone="body", part=MAT_DRIVER, flags=TRI_BOTH, importance=1.2))
  v0, v1, v2, v3 = [m.add_vert(p, bone="body") for p in _lt[:4]]
  m.add_quad(v0, v1, v2, v3, part=MAT_HAT, importance=1.2)
  add_window_quad(m, (0.62, -0.78, 0.88), (0.38, -0.70, 1.42),
                  (0.38, 0.70, 1.42), (0.62, 0.78, 0.88), bone="body", importance=1.0)
  add_window_quad(m, (-2.18, 0.78, 0.88), (-1.94, 0.70, 1.42),
                  (-1.94, -0.70, 1.42), (-2.18, -0.78, 0.88), bone="body", importance=1.2)
  for sgn in (1.0, -1.0):
    add_window_quad(m, (-1.94, sgn * 0.74, 1.40), (0.36, sgn * 0.74, 1.40),
                    (0.58, sgn * 0.82, 0.88), (-2.14, sgn * 0.82, 0.88), bone="body", importance=0.8)

  # Rooftop chrome rack bar (12 tris) + BIG bright white broadcast dish on left (6 tris) + stem (4 tris)
  # + twin megaphone horn speakers on right (12 tris) -> bold, unforgettable rear silhouette!
  m.merge(box((-0.78, 0.0, 1.50), (1.30, 1.38, 0.08), bone="body", part=MAT_CHROME, importance=1.0))
  dx, dy, dz = -0.72, 0.34, 1.84
  r_dish = 0.42
  rim = []
  for k in range(6):
    a = 2.0 * math.pi * k / 6.0
    rim.append(m.add_vert((dx - 0.10 * math.sin(a), dy + math.cos(a) * r_dish, dz + math.sin(a) * r_dish), bone="body"))
  hub = m.add_vert((dx + 0.14, dy, dz - 0.02), bone="body")
  for k in range(6):
    k2 = (k + 1) % 6
    m.add_tri(hub, rim[k], rim[k2], part=MAT_BRIGHT, flags=TRI_BOTH | TRI_SHINY, importance=2.6)
  # Lean 4-tri dish mast stem.
  m.merge(quad_strip([(dx - 0.05, dy, 1.50), (dx + 0.05, dy, 1.50)],
                     [(dx - 0.05, dy, 1.76), (dx + 0.05, dy, 1.76)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.8))
  m.merge(quad_strip([(dx, dy - 0.05, 1.50), (dx, dy + 0.05, 1.50)],
                     [(dx, dy - 0.05, 1.76), (dx, dy + 0.05, 1.76)],
                     bone="body", part=MAT_TRIM, flags=TRI_BOTH, importance=0.8))
  # Twin outward-flared broadcast megaphone horn on right side of roof rack (wedge = 12 tris)!
  m.merge(wedge((-0.76, -0.38, 1.74), (0.64, 0.44, 0.36), top_scale=(0.76, 0.84),
                rot=(0.0, -8.0, 0.0), bone="body", part=MAT_ACCENT, flags=TRI_SHINY, importance=2.2))

  # Four classic whitewall wheels (sides=6 = 80 tris).
  add_four_wheels(m, front_x, rear_x, track_half, wheel_r, wheel_w, sides=6, rim_ratio=0.68, dish=0.03)

  tags, lamps, parts = _add_odette_lamps(
      m, slices[-1][0], slices[0][0], 0.56, 0.56, 0.68, 0.38, 0.34, 0.84,
      front_x, rear_x, track_half,
      extra_lamps=[(TagDef("on_air", "body", (dx, dy, dz + r_dish + 0.06), (0, 0, 1)),
                    LampDef("on_air", (1.0, 0.16, 0.12), 0.34, LAMP_ROOF))],
  )
  wheel_centers = [
      (front_x, track_half, wheel_r), (front_x, -track_half, wheel_r),
      (rear_x, track_half, wheel_r), (rear_x, -track_half, wheel_r),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=3.8, octaves=2, seed=127)
    # Paintable deep studio-plum estate lower body with woodgrain side trim stripe!
    is_b = (part == MAT_BODY)
    if np.any(is_b):
      trim = (np.abs(N[is_b, 1]) > 0.5) & (P[is_b, 2] > 0.52) & (P[is_b, 2] < 0.72)
      col = np.tile(np.array([0.48, 0.18, 0.42]), (int(is_b.sum()), 1)) * (0.94 + 0.12 * n1[is_b, None])
      col[trim] = np.array([0.62, 0.40, 0.20])
      rgb[is_b] = col
      paint_ok = ~trim
      idx_b = np.where(is_b)[0]
      is_paint[idx_b[paint_ok]] = True

    # Cream estate roof & pillars!
    rgb[part == MAT_ROOF] = np.array([0.92, 0.90, 0.82])
    # Bright white parabolic dish with dark feed center!
    is_br = (part == MAT_BRIGHT)
    if np.any(is_br):
      rgb[is_br] = np.array([0.98, 0.98, 0.96])
      shine[is_br] = 24
    # Coral-orange megaphone speaker horn with dark throat!
    is_a = (part == MAT_ACCENT)
    if np.any(is_a):
      mouth = P[is_a, 0] > -0.52
      rgb[is_a] = np.where(mouth[:, None], np.array([0.16, 0.16, 0.20]), np.array([0.96, 0.46, 0.14]))
      shine[is_a] = np.where(mouth, 0, 18)

    # Lou's head & yellow studio headphones inside the rear glass.
    is_dr = (part == MAT_DRIVER)
    if np.any(is_dr):
      ear = np.abs(P[is_dr, 1] - 0.34) > 0.12
      rgb[is_dr] = np.where(ear[:, None], np.array([0.96, 0.80, 0.14]), np.array([0.44, 0.32, 0.24]))
    rgb[part == MAT_HAT] = np.array([0.96, 0.80, 0.14])

    paint_wheel_materials(P, N, part, rgb, shine, wheel_centers, wheel_r, rim_col=(0.86, 0.86, 0.88), spokes=6)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine, glass_tint=(0.24, 0.30, 0.40))
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = standard_car_anims(pitch_brake=3.8, pitch_accel=-3.0, roll_drift=5.8, steer_deg=23.0, squat_land=-0.09)
  return Figure("lou", m, sk, paint, anims, tags=tags, lamps=lamps, parts=parts, skin_size=128, radius=1.30, height=2.24)
