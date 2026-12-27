"""Shared builders for Ines's road train: `haul` tractor and four trailers.

Builds `haul` (<= 400 tris) and `trailer_box`, `trailer_tank`, `trailer_flat` (pipes),
and `trailer_ramp` (car carrier with ramp down, <= 200 tris each). Every unit carries
rear `hitch` and `coupling` lamp tags plus distinct rear/upper marker lamps for night fog.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_FOG, LAMP_TAIL, LAMP_BRAKE, LAMP_BLINK, LAMP_BEACON, LAMP_CABIN,
    box, wedge, slab, rod, revolve, quad_strip, wheel_mesh,
    fbm3, smoothstep,
)
from _car_common import (
    MAT_BODY, MAT_TRIM, MAT_CHROME, MAT_GLASS, MAT_UNDER, MAT_TIRE, MAT_RIM_STILL, MAT_RIM_SPIN,
    MAT_LAMP_HEAD, MAT_LAMP_FOG, MAT_LAMP_TAIL, MAT_LAMP_BRAKE, MAT_LAMP_BLINK, MAT_LAMP_CABIN,
    add_car_hull, add_car_greenhouse, add_lamp_quad,
    paint_wheel_materials, paint_standard_lamps_and_glass,
)

MAT_STEEL = 70
MAT_HAZARD = 71


def _rear_lamp(m, rx, y_lo, y_hi, z_lo, z_hi, part_id, lname, imp=1.5):
  """Add a -x facing rear lamp lens quad."""
  add_lamp_quad(m, (rx - 0.015, y_hi, z_lo), (rx - 0.015, y_hi, z_hi),
                (rx - 0.015, y_lo, z_hi), (rx - 0.015, y_lo, z_lo),
                part=part_id, lamp=lname, importance=imp)


def _add_axle_wheels(m, xs, track_half, wr, ww, bone="body", sides=6):
  """Attach left/right wheels for each axle x in `xs` (lean 6-sided for multi-axle trailers)."""
  wc = []
  for i, wx in enumerate(xs):
    for sgn in (1.0, -1.0):
      m.merge(wheel_mesh((wx, sgn * track_half, wr), wr, ww, side_sign=sgn, bone=bone,
                         part_tire=MAT_TIRE, part_rim=MAT_RIM_STILL, sides=sides, rim_ratio=0.62))
      wc.append((wx, sgn * track_half, wr))
  return wc


def build_haul():
  """Build `haul`: heavy 6-wheel road-train tractor with twin stacks and bull bar (~320 tris)."""
  fx_w, rx1, rx2 = 2.15, -1.15, -2.35
  tr, wr, ww = 1.06, 0.52, 0.34

  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.90))
  sk.add("wheel_fl", "root", (fx_w, tr, wr))
  sk.add("wheel_fr", "root", (fx_w, -tr, wr))
  sk.add("wheel_rl", "root", (rx1, tr, wr))
  sk.add("wheel_rr", "root", (rx1, -tr, wr))

  m = Mesh()

  # Massive steel chassis frame rail + rear fifth-wheel coupling plate!
  m.merge(box((-0.25, 0.0, 0.84), (5.80, 1.88, 0.30), bone="body", part=MAT_TRIM, smooth=True, importance=0.8))
  # Tall square heavy tractor cab & long muscular hood [0.0 .. 3.15].
  cab_slices = [
      (0.05, 1.10, 0.94, 1.18, 1.60, 1.10, 1.86, True),   # cab rear wall
      (1.48, 1.10, 0.94, 1.18, 1.60, 1.10, 1.86, True),   # cab cowl
      (2.40, 0.94, 0.92, 1.00, 1.62, 0.90, 1.78, False),  # long heavy engine hood
      (3.15, 0.88, 0.88, 0.94, 1.50, 0.84, 1.66, False),  # upright radiator grille
  ]
  add_car_hull(m, cab_slices, bone="body", front_part=MAT_CHROME, rear_part=MAT_BODY)
  add_car_greenhouse(m, 1.48, 1.24, 0.14, 0.05, 1.86, 2.86, 1.10, 1.00,
                     bone="body", c_pillar_w=0.16, has_b_pillar=False, glass=True)

  # Heavy chrome bull-bar ram guard at nose + twin vertical chrome exhaust stacks behind cab!
  fx, rx = 3.15, -3.15
  m.merge(box((fx + 0.16, 0.0, 0.92), (0.14, 2.18, 0.72), bone="body", part=MAT_CHROME,
              flags=TRI_SHINY, smooth=True, importance=1.2))
  for sgn in (1.0, -1.0):
    m.merge(rod((-0.08, sgn * 1.14, 0.96), (-0.08, sgn * 1.14, 3.24), r0=0.075, r1=0.075,
                sides=5, cap_start=False, cap_end=True, bone="body", part=MAT_CHROME,
                flags=TRI_SHINY, smooth=True, importance=0.9))
    # Big cylindrical fuel tanks along the mid chassis!
    m.merge(rod((-0.68, sgn * 0.96, 0.62), (1.02, sgn * 0.96, 0.62), r0=0.24, r1=0.24,
                sides=6, bone="body", part=MAT_STEEL, flags=TRI_SHINY, smooth=True, importance=0.8))

  # Dual amber roof beacons + 3 central cab roof clearance markers.
  for sgn, bname in ((1.0, "beacon_l"), (-1.0, "beacon_r")):
    m.merge(box((0.92, sgn * 0.72, 2.98), (0.20, 0.24, 0.18), bone="body",
                part=MAT_LAMP_BLINK, lamp=bname, smooth=True, importance=1.2))

  # Glowing fifth-wheel rear coupling latch lamp!
  m.merge(box((-2.25, 0.0, 1.04), (0.34, 0.44, 0.14), bone="body",
              part=MAT_LAMP_CABIN, lamp="coupling", smooth=True, importance=1.2))

  # 6 massive truck wheels (steerable front axle + tandem rear drive axles).
  wc = []
  for sgn, bn in ((1.0, "wheel_fl"), (-1.0, "wheel_fr")):
    m.merge(wheel_mesh((fx_w, sgn * tr, wr), wr, ww, side_sign=sgn, bone=bn,
                       part_tire=MAT_TIRE, part_rim=MAT_RIM_STILL, sides=8, rim_ratio=0.60))
    wc.append((fx_w, sgn * tr, wr))
  wc.extend(_add_axle_wheels(m, (rx1, rx2), tr, wr, ww * 1.1, bone="body", sides=6))

  # Quad headlights on massive bumper + rear tractor tail lights.
  for sgn, hl, fl in ((1.0, "head_l", "fog_l"), (-1.0, "head_r", "fog_r")):
    y0, y1 = sgn * 0.88 - 0.12, sgn * 0.88 + 0.12
    add_lamp_quad(m, (fx + 0.24, y0, 0.86), (fx + 0.24, y0, 1.04),
                  (fx + 0.24, y1, 1.04), (fx + 0.24, y1, 0.86),
                  part=MAT_LAMP_HEAD, lamp=hl)
    y0, y1 = sgn * 0.56 - 0.10, sgn * 0.56 + 0.10
    add_lamp_quad(m, (fx + 0.24, y0, 0.86), (fx + 0.24, y0, 1.02),
                  (fx + 0.24, y1, 1.02), (fx + 0.24, y1, 0.86),
                  part=MAT_LAMP_FOG, lamp=fl)
  _rear_lamp(m, rx, 0.62, 0.90, 0.72, 0.90, MAT_LAMP_TAIL, "tail_l")
  _rear_lamp(m, rx, -0.90, -0.62, 0.72, 0.90, MAT_LAMP_TAIL, "tail_r")
  _rear_lamp(m, rx, 0.34, 0.58, 0.72, 0.90, MAT_LAMP_BRAKE, "brake_l")
  _rear_lamp(m, rx, -0.58, -0.34, 0.72, 0.90, MAT_LAMP_BRAKE, "brake_r")

  tags = [
      TagDef("head_l", "body", (fx + 0.26, 0.88, 0.95), (1, 0, 0)),
      TagDef("head_r", "body", (fx + 0.26, -0.88, 0.95), (1, 0, 0)),
      TagDef("fog_l", "body", (fx + 0.26, 0.56, 0.94), (1, 0, 0)),
      TagDef("fog_r", "body", (fx + 0.26, -0.56, 0.94), (1, 0, 0)),
      TagDef("beacon_l", "body", (0.92, 0.72, 3.04), (0, 0, 1)),
      TagDef("beacon_r", "body", (0.92, -0.72, 3.04), (0, 0, 1)),
      TagDef("tail_l", "body", (rx - 0.04, 0.76, 0.81), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -0.76, 0.81), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, 0.46, 0.81), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -0.46, 0.81), (-1, 0, 0)),
      TagDef("coupling", "body", (-2.25, 0.0, 1.08), (0, 0, 1)),
      TagDef("hitch", "body", (-2.25, 0.0, 1.02), (-1, 0, 0)),
      TagDef("exhaust_l", "body", (-0.08, 1.14, 3.28), (0, 0, 1)),
      TagDef("exhaust_r", "body", (-0.08, -1.14, 3.28), (0, 0, 1)),
      TagDef("wheel_fl", "wheel_fl", (fx_w, tr, 0.05), (1, 0, 0)),
      TagDef("wheel_fr", "wheel_fr", (fx_w, -tr, 0.05), (1, 0, 0)),
      TagDef("wheel_rl", "body", (rx1, tr, 0.05), (1, 0, 0)),
      TagDef("wheel_rr", "body", (rx1, -tr, 0.05), (1, 0, 0)),
  ]
  lamps = [
      LampDef("head_l", (1.0, 0.95, 0.80), 0.44, LAMP_HEAD),
      LampDef("head_r", (1.0, 0.95, 0.80), 0.44, LAMP_HEAD),
      LampDef("fog_l", (1.0, 0.82, 0.36), 0.38, LAMP_FOG),
      LampDef("fog_r", (1.0, 0.82, 0.36), 0.38, LAMP_FOG),
      LampDef("beacon_l", (1.0, 0.62, 0.10), 0.48, LAMP_BEACON, mirrors=False),
      LampDef("beacon_r", (1.0, 0.62, 0.10), 0.48, LAMP_BEACON, mirrors=False),
      LampDef("tail_l", (1.0, 0.14, 0.08), 0.38, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.14, 0.08), 0.38, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.16, 0.10), 0.34, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.16, 0.10), 0.34, LAMP_BRAKE),
      LampDef("coupling", (0.36, 1.0, 0.56), 0.42, LAMP_CABIN, mirrors=False),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)
    n1 = fbm3(P, scale=2.6, octaves=2, seed=19)

    is_b = (part == MAT_BODY)
    stripe = (np.abs(N[is_b, 1]) > 0.45) & (np.abs(P[is_b, 2] - 1.52) < 0.08)
    # Industrial weathered burnt-amber/rust tractor with cream-gold racing band!
    rgb[is_b] = np.where(stripe[:, None], np.array([0.92, 0.84, 0.64]),
                         np.array([0.74, 0.34, 0.14]) + (n1[is_b, None] - 0.5) * 0.08)
    is_paint[is_b] = ~stripe
    rgb[part == MAT_STEEL] = np.array([0.58, 0.62, 0.66])
    paint_wheel_materials(P, N, part, rgb, shine, wc, wr, rim_col=(0.66, 0.68, 0.72), spokes=6)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine)
    rgb[part == MAT_LAMP_CABIN] = np.array([0.36, 1.0, 0.56])
    non_lamp = (part < 20) & (part != MAT_GLASS)
    rgb[non_lamp] *= (1.0 - 0.22 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = [
      AnimDef("stand", [{}], ticks=8),
      AnimDef("brake", [{"body": (0.0, 2.6, 0.0), "body.pos": (0.0, 0.0, -0.04)}], ticks=6),
      AnimDef("accel", [{"body": (0.0, -2.0, 0.0)}], ticks=6),
      AnimDef("steer_l", [{"wheel_fl": (0.0, 0.0, 20.0), "wheel_fr": (0.0, 0.0, 20.0)}], ticks=6),
      AnimDef("steer_r", [{"wheel_fl": (0.0, 0.0, -20.0), "wheel_fr": (0.0, 0.0, -20.0)}], ticks=6),
  ]
  return Figure("haul", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=2.35, height=3.28)


def _trailer_base(name, build_cargo_fn, paint_cargo_fn, length=9.0, height=3.35,
                  extra_anims_fn=None):
  """Common tandem-axle road-train trailer builder (<= 200 tris, lit coupling + hitch)."""
  hl = length * 0.5
  tr, wr, ww = 1.04, 0.50, 0.32
  axles = (-hl + 1.35, -hl + 2.55)

  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 1.10))
  m = Mesh()

  # Heavy steel flatbed deck at z = 1.08 + front coupling drawbar + rear hitch coupling!
  m.merge(box((0.0, 0.0, 1.08), (length, 2.40, 0.20), bone="body", part=MAT_TRIM, smooth=True, importance=0.8))
  m.merge(box((hl + 0.22, 0.0, 1.02), (0.48, 0.36, 0.14), bone="body", part=MAT_LAMP_CABIN,
              lamp="coupling", smooth=True, importance=1.0))

  build_cargo_fn(m, sk, hl)
  wc = _add_axle_wheels(m, axles, tr, wr, ww, bone="body", sides=6)

  rx = -hl
  _rear_lamp(m, rx, 0.72, 1.12, 0.96, 1.16, MAT_LAMP_TAIL, "tail_l", imp=1.6)
  _rear_lamp(m, rx, -1.12, -0.72, 0.96, 1.16, MAT_LAMP_TAIL, "tail_r", imp=1.6)
  _rear_lamp(m, rx, 0.34, 0.68, 0.96, 1.16, MAT_LAMP_BRAKE, "brake_l")
  _rear_lamp(m, rx, -0.68, -0.34, 0.96, 1.16, MAT_LAMP_BRAKE, "brake_r")

  tags = [
      TagDef("tail_l", "body", (rx - 0.04, 0.92, 1.06), (-1, 0, 0)),
      TagDef("tail_r", "body", (rx - 0.04, -0.92, 1.06), (-1, 0, 0)),
      TagDef("brake_l", "body", (rx - 0.04, 0.50, 1.06), (-1, 0, 0)),
      TagDef("brake_r", "body", (rx - 0.04, -0.50, 1.06), (-1, 0, 0)),
      TagDef("coupling", "body", (hl + 0.28, 0.0, 1.06), (1, 0, 0)),
      TagDef("hitch", "body", (rx - 0.18, 0.0, 1.02), (-1, 0, 0)),
      TagDef("wheel_rl", "body", (axles[0], tr, 0.05), (1, 0, 0)),
      TagDef("wheel_rr", "body", (axles[0], -tr, 0.05), (1, 0, 0)),
  ]
  lamps = [
      LampDef("tail_l", (1.0, 0.14, 0.08), 0.40, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.14, 0.08), 0.40, LAMP_TAIL),
      LampDef("brake_l", (1.0, 0.16, 0.10), 0.36, LAMP_BRAKE),
      LampDef("brake_r", (1.0, 0.16, 0.10), 0.36, LAMP_BRAKE),
      LampDef("coupling", (0.36, 1.0, 0.56), 0.44, LAMP_CABIN, mirrors=False),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)
    paint_wheel_materials(P, N, part, rgb, shine, wc, wr, rim_col=(0.64, 0.66, 0.70), spokes=5)
    paint_standard_lamps_and_glass(P, N, part, rgb, shine)
    rgb[part == MAT_LAMP_CABIN] = np.array([0.36, 1.0, 0.56])
    paint_cargo_fn(P, N, part, rgb, shine, is_paint)
    non_lamp = (part < 20) & (part != MAT_GLASS)
    rgb[non_lamp] *= (1.0 - 0.20 * hidden[non_lamp, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = [AnimDef("stand", [{}], ticks=8)]
  if extra_anims_fn:
    anims.extend(extra_anims_fn())
  return Figure(name, m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=hl * 0.65, height=height)


def build_trailer_box():
  """Build `trailer_box`: tall corrugated steel freight trailer (~145 tris)."""
  def cargo(m, sk, hl):
    m.merge(box((0.0, 0.0, 2.34), (hl * 1.96, 2.44, 2.34), bone="body",
                part=MAT_BODY, flags=TRI_SHINY, smooth=False, importance=2.2))

  def p_cargo(P, N, part, rgb, shine, is_paint):
    is_b = (part == MAT_BODY)
    if np.any(is_b):
      rib = np.sin(P[is_b, 0] * 14.0) * 0.07
      stripe = (np.abs(N[is_b, 1]) > 0.5) & (np.abs(P[is_b, 2] - 2.30) < 0.14)
      base = np.array([0.24, 0.46, 0.44]) + rib[:, None]
      rgb[is_b] = np.where(stripe[:, None], np.array([0.92, 0.88, 0.76]), base)
      is_paint[is_b] = ~stripe

  return _trailer_base("trailer_box", cargo, p_cargo, length=9.0, height=3.52)


def build_trailer_tank():
  """Build `trailer_tank`: gleaming cylindrical steel road-train tanker (~165 tris)."""
  def cargo(m, sk, hl):
    # Horizontal 8-sided steel tank barrel along x (driveable with magnet wheels!).
    m.merge(rod((-hl + 0.22, 0.0, 2.22), (hl - 0.22, 0.0, 2.22), r0=1.06, r1=1.06,
                sides=8, bone="body", part=MAT_STEEL, flags=TRI_SHINY, smooth=True, importance=2.4))
    # Top steel catwalk strip along the spine!
    m.merge(box((0.0, 0.0, 3.30), (hl * 1.75, 0.74, 0.08), bone="body",
                part=MAT_TRIM, smooth=True, importance=0.8))

  def p_cargo(P, N, part, rgb, shine, is_paint):
    is_s = (part == MAT_STEEL)
    if np.any(is_s):
      band = (np.abs(P[is_s, 0]) < 0.35) | (np.abs(np.abs(P[is_s, 0]) - 2.8) < 0.22)
      rgb[is_s] = np.where(band[:, None], np.array([0.92, 0.48, 0.12]), np.array([0.78, 0.82, 0.86]))
      is_paint[is_s] = band

  return _trailer_base("trailer_tank", cargo, p_cargo, length=9.0, height=3.36)


def build_trailer_flat():
  """Build `trailer_flat`: flatbed trailer hauling three stacked steel industrial pipes (~185 tris)."""
  def cargo(m, sk, hl):
    # Three huge industrial pipes (two lower, one pyramid-stacked on top) strapped on deck!
    for py, pz in ((0.56, 1.66), (-0.56, 1.66), (0.0, 2.52)):
      m.merge(rod((-hl + 0.12, py, pz), (hl - 0.12, py, pz), r0=0.48, r1=0.48,
                  sides=6, bone="body", part=MAT_STEEL, flags=TRI_SHINY, smooth=True, importance=1.6))

  def p_cargo(P, N, part, rgb, shine, is_paint):
    is_s = (part == MAT_STEEL)
    if np.any(is_s):
      # Rust-primed industrial steel pipes with bright yellow tie-down strap bands!
      strap = (np.abs(np.abs(P[is_s, 0]) - 2.2) < 0.14) | (np.abs(P[is_s, 0]) < 0.14)
      rgb[is_s] = np.where(strap[:, None], np.array([0.96, 0.76, 0.14]), np.array([0.52, 0.42, 0.36]))
      is_paint[is_s] = ~strap

  return _trailer_base("trailer_flat", cargo, p_cargo, length=9.0, height=3.02)


def build_trailer_ramp():
  """Build `trailer_ramp`: steel car-carrier trailer with its sloped rear ramp down (~180 tris)."""
  def cargo(m, sk, hl):
    sk.add("ramp", "body", (-hl, 0.0, 1.08))
    # Upper carrier deck + side truss posts (open so you see straight through and drive up!).
    m.merge(box((0.40, 0.0, 2.58), (hl * 1.68, 2.28, 0.14), bone="body",
                part=MAT_BODY, flags=TRI_SHINY, smooth=True, importance=1.6))
    for sx in (-hl + 0.5, 0.0, hl - 0.5):
      for sy in (1.12, -1.12):
        m.merge(slab((sx, sy, 1.16), (sx, sy, 2.56), w0=0.14, t0=0.12,
                     bone="body", part=MAT_BODY, smooth=True, importance=0.6))
    # Wide driveable rear loading ramp sloping cleanly down to ground z = 0.06 (up_hint=+z puts w0 along y!).
    m.merge(slab((-hl + 0.10, 0.0, 1.10), (-hl - 2.85, 0.0, 0.07), w0=2.24, t0=0.14,
                 up_hint=(0, 0, 1), bone="ramp", part=MAT_HAZARD, flags=TRI_SHINY, smooth=True, importance=2.2))

  def p_cargo(P, N, part, rgb, shine, is_paint):
    is_b = (part == MAT_BODY)
    rgb[is_b] = np.array([0.24, 0.38, 0.56])
    is_paint[is_b] = True
    is_h = (part == MAT_HAZARD)
    if np.any(is_h):
      # Bold yellow-and-black chevron ramp deck so the player spots the jump ramp immediately!
      chev = np.sin((P[is_h, 0] * 3.5 + np.abs(P[is_h, 1]) * 4.0) * 2.2) > 0.0
      rgb[is_h] = np.where(chev[:, None], np.array([0.96, 0.74, 0.14]), np.array([0.18, 0.20, 0.24]))
      shine[is_h] = np.where(chev, 16, 0).astype(np.uint8)

  def extra_anims():
    return [AnimDef("ramp_up", [{"ramp": (0.0, -72.0, 0.0)}], ticks=6)]

  return _trailer_base("trailer_ramp", cargo, p_cargo, length=9.0, height=2.66,
                       extra_anims_fn=extra_anims)
