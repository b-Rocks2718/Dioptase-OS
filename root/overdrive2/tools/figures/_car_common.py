"""Shared vehicle sculpting, rigging, animation, and 3D painting helpers for OVERDRIVE 2.

Provides the standard 4-wheel car skeleton (sprung chassis body + four independent wheel
pivots), standard driving poses (stand, brake, accel, drift_l, drift_r, steer_l, steer_r,
land), cabin interior builder, and 3D procedural paint helpers for tyres, rims, glass,
panel seams, and hand-painted numerals.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef,
    TRI_BOTH, TRI_CLEAR, TRI_GLASS, TRI_SHINY,
    box, wedge, slab, rod, loft, quad_strip, wheel_mesh,
    fbm3, smoothstep,
)

# Shared sculpt material IDs (internal to paint_fn & UV charts; not packed to FigTri.part).
MAT_BODY = 1
MAT_DOOR_ALT = 2
MAT_TRIM = 3
MAT_CHROME = 4
MAT_GLASS = 5
MAT_TIRE = 6
MAT_RIM_STILL = 7
MAT_RIM_SPIN = 8
MAT_MAGNET = 9
MAT_SEAT = 10
MAT_BELT = 11
MAT_BLANKET = 12
MAT_DASH = 13
MAT_LAMP_HEAD = 20
MAT_LAMP_FOG = 21
MAT_LAMP_TAIL = 22
MAT_LAMP_BRAKE = 23
MAT_LAMP_BLINK = 24
MAT_LAMP_REV = 25
MAT_LAMP_ROOF = 26
MAT_LAMP_CABIN = 27
MAT_LAMP_BLUE = 28
MAT_UPGRADE = 30
MAT_UNDER = 31


def make_car_skeleton(front_x, rear_x, track_half, wheel_r, body_z=0.52):
  """Create a standard 4-wheel vehicle skeleton with sprung body and steering front hubs."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, body_z))
  sk.add("wheel_fl", "root", (front_x, track_half, wheel_r))
  sk.add("wheel_fr", "root", (front_x, -track_half, wheel_r))
  sk.add("wheel_rl", "root", (rear_x, track_half, wheel_r))
  sk.add("wheel_rr", "root", (rear_x, -track_half, wheel_r))
  return sk


def standard_car_anims(pitch_brake=3.8, pitch_accel=-3.2, roll_drift=5.8,
                       steer_deg=24.0, squat_land=-0.10, extra_bones_fn=None):
  """Build the standard 8 driving poses for any 4-wheel vehicle.

  Poses:
    stand: level resting stance
    brake: nose dips forward, rear rises slightly
    accel: nose lifts, rear squats
    drift_l: sliding left — body rolls right (outside) while front wheels counter-steer right
    drift_r: sliding right — body rolls left while front wheels counter-steer left
    steer_l: front wheels turned left, slight outward body roll
    steer_r: front wheels turned right, slight outward body roll
    land: body compressed deep into its springs
  """
  def mk(body_rot=(0, 0, 0), body_pos=(0, 0, 0), steer=0.0, name="stand"):
    p = {
        "body": body_rot,
        "body.pos": body_pos,
        "wheel_fl": (0.0, 0.0, steer),
        "wheel_fr": (0.0, 0.0, steer),
    }
    if extra_bones_fn is not None:
      extra_bones_fn(p, name)
    return p

  # Note: +y is left, +x is forward, +z is up.
  # Positive rot_y pitches nose DOWN (+x -> -z).
  # Positive rot_x rolls body RIGHT (+y -> +z, left side rises, right side dips).
  # Positive rot_z turns front wheels LEFT (+x -> +y).
  return [
      AnimDef("stand", [mk(name="stand")], ticks=8, loop=False),
      AnimDef("brake", [mk((0.0, pitch_brake, 0.0), (0.0, 0.0, -0.025), 0.0, "brake")], ticks=6, loop=False),
      AnimDef("accel", [mk((0.0, pitch_accel, 0.0), (0.0, 0.0, 0.012), 0.0, "accel")], ticks=6, loop=False),
      AnimDef("drift_l", [mk((roll_drift, 1.0, 0.0), (0.0, -0.03, -0.03), -steer_deg, "drift_l")], ticks=6, loop=False),
      AnimDef("drift_r", [mk((-roll_drift, 1.0, 0.0), (0.0, 0.03, -0.03), steer_deg, "drift_r")], ticks=6, loop=False),
      AnimDef("steer_l", [mk((roll_drift * 0.45, 0.0, 0.0), (0.0, -0.01, -0.01), steer_deg * 0.85, "steer_l")], ticks=6, loop=False),
      AnimDef("steer_r", [mk((-roll_drift * 0.45, 0.0, 0.0), (0.0, 0.01, -0.01), -steer_deg * 0.85, "steer_r")], ticks=6, loop=False),
      AnimDef("land", [mk((0.0, 1.8, 0.0), (0.0, 0.0, squat_land), 0.0, "land")], ticks=6, loop=False),
  ]


def add_four_wheels(m, front_x, rear_x, track_half, wheel_r, wheel_w,
                    sides=8, rim_ratio=0.66, dish=0.035,
                    vis_still="wheel_still", vis_spin="wheel_spin",
                    vis_magnet=None, rear_scale=1.0):
  """Attach four wheels (with optional swappable blurred spin rims and magnet rings) to `m`."""
  specs = [
      ("wheel_fl", front_x, track_half, 1.0, wheel_r, wheel_w),
      ("wheel_fr", front_x, -track_half, -1.0, wheel_r, wheel_w),
      ("wheel_rl", rear_x, track_half, 1.0, wheel_r * rear_scale, wheel_w * (1.0 + (rear_scale - 1.0) * 1.4)),
      ("wheel_rr", rear_x, -track_half, -1.0, wheel_r * rear_scale, wheel_w * (1.0 + (rear_scale - 1.0) * 1.4)),
  ]
  for bname, wx, wy, sgn, wr, ww in specs:
    m.merge(wheel_mesh(
        (wx, wy, wr), wr, ww, side_sign=sgn, bone=bname,
        part_tire=MAT_TIRE, part_rim=MAT_RIM_STILL,
        part_rim_spin=MAT_RIM_SPIN if vis_spin else None,
        vis_still=vis_still if vis_still else 0,
        vis_spin=vis_spin,
        part_magnet=MAT_MAGNET if vis_magnet else None,
        vis_magnet=vis_magnet,
        sides=sides, rim_ratio=rim_ratio, dish=dish,
    ))


def add_lamp_quad(m, p0, p1, p2, p3, bone="body", part=MAT_LAMP_TAIL,
                  lamp=None, vis=0, importance=1.6, flags=0):
  """Add a clockwise-outward lamp lens quad bound to a runtime lamp tag."""
  ia = m.add_vert(p0, bone=bone)
  ib = m.add_vert(p1, bone=bone)
  ic = m.add_vert(p2, bone=bone)
  id_ = m.add_vert(p3, bone=bone)
  m.add_quad(ia, ib, ic, id_, part=part, flags=flags, importance=importance, vis=vis, lamp=lamp)


def add_window_quad(m, p0, p1, p2, p3, bone="body", importance=1.2):
  """Add a clockwise-outward double-sided TRI_GLASS window quad."""
  ia = m.add_vert(p0, bone=bone)
  ib = m.add_vert(p1, bone=bone)
  ic = m.add_vert(p2, bone=bone)
  id_ = m.add_vert(p3, bone=bone)
  m.add_quad(ia, ib, ic, id_, part=MAT_GLASS, flags=TRI_GLASS | TRI_BOTH, importance=importance)


def add_car_interior(m, cabin_x0, cabin_x1, floor_z, belt_z, half_w,
                     bone="body", with_empty_belt=True, with_blanket=True):
  """Build a lean, clearly readable coupe interior visible through TRI_GLASS windows (~68 tris).

  Includes cabin floor, dashboard cowl, steering wheel on the left (+y), two sculpted
  bucket seats with backrests & headrests, a diagonal safety belt fastened over the empty
  driver's seat, and a folded plaid blanket resting on the rear parcel shelf.
  """
  # Dark recessed cabin floor panel (2 tris).
  p0 = m.add_vert((cabin_x0, -half_w * 0.92, floor_z), bone=bone)
  p1 = m.add_vert((cabin_x0, half_w * 0.92, floor_z), bone=bone)
  p2 = m.add_vert((cabin_x1, half_w * 0.92, floor_z), bone=bone)
  p3 = m.add_vert((cabin_x1, -half_w * 0.92, floor_z), bone=bone)
  m.add_quad(p0, p1, p2, p3, part=MAT_UNDER, importance=0.4)

  # Dashboard cowl at front of cabin (12 tris, shared verts = 8 verts).
  dash_x = cabin_x1 - 0.14
  m.merge(wedge((dash_x, 0.0, belt_z - 0.09),
                (0.26, half_w * 1.72, 0.20),
                top_scale=(0.82, 0.96), bone=bone, part=MAT_DASH, smooth=True, importance=0.8))

  # Steering wheel on left (+y) side: hexagonal double-sided ring (12 tris, 12 verts).
  sw_y = half_w * 0.44
  sw_x = dash_x - 0.22
  sw_z = belt_z - 0.02
  rim_r = 0.155
  pts_out = []
  pts_in = []
  for k in range(7):
    a = 2.0 * math.pi * (k % 6) / 6.0
    cy, cz = math.cos(a), math.sin(a)
    pts_out.append((sw_x - cz * 0.055, sw_y + cy * rim_r, sw_z + cz * rim_r * 0.92))
    pts_in.append((sw_x - cz * 0.044, sw_y + cy * (rim_r * 0.72), sw_z + cz * (rim_r * 0.72) * 0.92))
  m.merge(quad_strip(pts_out, pts_in, bone=bone, part=MAT_TRIM, flags=TRI_BOTH, importance=0.7))

  # Two bucket seats (driver +y, passenger -y): single clean reclined backrest+headrest block each (12 tris x 2).
  seat_x = cabin_x0 + (cabin_x1 - cabin_x0) * 0.46
  for sgn in (1.0, -1.0):
    sy = sgn * half_w * 0.44
    m.merge(wedge((seat_x - 0.06, sy, floor_z + 0.42), (0.15, 0.40, 0.68),
                  top_scale=(0.74, 0.76), rot=(0.0, -15.0, 0.0),
                  bone=bone, part=MAT_SEAT, smooth=True, importance=1.2))

  # Fastened diagonal seat belt ribbon across the empty driver's seat (+y) (2 tris, 4 verts!).
  if with_empty_belt:
    dy = half_w * 0.44
    b0 = m.add_vert((seat_x - 0.04, dy + 0.18, floor_z + 0.66), bone=bone)
    b1 = m.add_vert((seat_x - 0.04, dy + 0.11, floor_z + 0.68), bone=bone)
    b2 = m.add_vert((seat_x + 0.10, dy - 0.19, floor_z + 0.18), bone=bone)
    b3 = m.add_vert((seat_x + 0.10, dy - 0.12, floor_z + 0.16), bone=bone)
    m.add_quad(b0, b1, b2, b3, part=MAT_BELT, flags=TRI_BOTH, importance=1.4)

  # Folded wool blanket resting on the rear parcel shelf (12 tris, 8 verts).
  if with_blanket:
    bx = cabin_x0 + 0.22
    bz = floor_z + 0.34
    m.merge(wedge((bx, -0.06, bz), (0.32, half_w * 1.12, 0.14),
                  top_scale=(0.86, 0.90), rot=(0.0, 4.0, 3.0),
                  bone=bone, part=MAT_BLANKET, smooth=True, importance=1.3))


def add_car_hull(m, slices, bone="body", door_x_range=None, door_side=-1.0,
                 front_part=MAT_TRIM, rear_part=MAT_BODY, body_flags=TRI_SHINY):
  """Loft a sculpted lower car hull from longitudinal cross-section slices.

  Each slice is (x, y_sill, z_sill, y_waist, z_waist, y_deck, z_deck, is_cabin).
  Vertices are shared along longitudinal bands for smooth specular highlights while
  splitting across the waistline crease so light catches cleanly along the shoulder.
  """
  n = len(slices)

  def add_band(p_lo, p_hi, part_fn, flags=body_flags, imp=1.5, flip=False):
    v_lo = [m.add_vert(p, bone=bone) for p in p_lo]
    v_hi = [m.add_vert(p, bone=bone) for p in p_hi]
    for i in range(n - 1):
      xm = 0.5 * (slices[i][0] + slices[i + 1][0])
      pt = part_fn(xm)
      if flip:
        m.add_quad(v_lo[i], v_hi[i], v_hi[i + 1], v_lo[i + 1], part=pt, flags=flags, importance=imp)
      else:
        m.add_quad(v_lo[i], v_lo[i + 1], v_hi[i + 1], v_hi[i], part=pt, flags=flags, importance=imp)

  def side_part(sgn):
    def fn(xm):
      if door_x_range is not None and sgn == door_side and door_x_range[0] <= xm <= door_x_range[1]:
        return MAT_DOOR_ALT
      return MAT_BODY
    return fn

  sill_l = [(s[0], s[1], s[2]) for s in slices]
  waist_l = [(s[0], s[3], s[4]) for s in slices]
  deck_l = [(s[0], s[5], s[6]) for s in slices]
  sill_r = [(s[0], -s[1], s[2]) for s in slices]
  waist_r = [(s[0], -s[3], s[4]) for s in slices]
  deck_r = [(s[0], -s[5], s[6]) for s in slices]

  # Left (+y outward): flip=False; Right (-y outward): flip=True.
  add_band(sill_l, waist_l, side_part(1.0), flags=body_flags, imp=1.9, flip=False)
  add_band(waist_l, deck_l, side_part(1.0), flags=body_flags, imp=1.6, flip=False)
  add_band(sill_r, waist_r, side_part(-1.0), flags=body_flags, imp=1.9, flip=True)
  add_band(waist_r, deck_r, side_part(-1.0), flags=body_flags, imp=1.6, flip=True)

  # Top bonnet & boot decks (skipping open cabin segments where both slices have is_cabin).
  for i in range(n - 1):
    if slices[i][7] and slices[i + 1][7]:
      continue
    a0 = m.add_vert(deck_r[i], bone=bone)
    a1 = m.add_vert(deck_l[i], bone=bone)
    b1 = m.add_vert(deck_l[i + 1], bone=bone)
    b0 = m.add_vert(deck_r[i + 1], bone=bone)
    m.add_quad(a0, a1, b1, b0, part=MAT_BODY, flags=body_flags, importance=1.6)

  # Underbody belly pan (-z outward, single shared strip).
  u_r = [m.add_vert(p, bone=bone) for p in sill_r]
  u_l = [m.add_vert(p, bone=bone) for p in sill_l]
  for i in range(n - 1):
    m.add_quad(u_r[i], u_r[i + 1], u_l[i + 1], u_l[i], part=MAT_UNDER, flags=0, importance=0.3)

  # Rear transom (-x outward) and front fascia (+x outward).
  rear_pts = [sill_l[0], waist_l[0], deck_l[0], deck_r[0], waist_r[0], sill_r[0]]
  m.add_polygon_cw([m.add_vert(p, bone=bone) for p in rear_pts],
                   part=rear_part, flags=body_flags, importance=2.0)
  front_pts = [sill_r[-1], waist_r[-1], deck_r[-1], deck_l[-1], waist_l[-1], sill_l[-1]]
  m.add_polygon_cw([m.add_vert(p, bone=bone) for p in front_pts],
                   part=front_part, flags=body_flags, importance=1.6)


def add_car_greenhouse(m, wf_bot_x, wf_top_x, wr_top_x, wr_bot_x,
                       z_belt, z_roof, y_belt, y_roof, bone="body",
                       c_pillar_w=0.14, has_b_pillar=True, glass=True,
                       roof_part=MAT_BODY, body_flags=TRI_SHINY):
  """Build a lean car roof, pillars, and glass panes (~44 tris total, low vert count)."""
  r_fl = (wf_top_x, y_roof, z_roof)
  r_fr = (wf_top_x, -y_roof, z_roof)
  r_rl = (wr_top_x, y_roof * 0.96, z_roof - 0.015)
  r_rr = (wr_top_x, -y_roof * 0.96, z_roof - 0.015)
  r_mf = (wf_top_x, 0.0, z_roof + 0.032)
  r_mr = (wr_top_x, 0.0, z_roof + 0.020)

  # Crowned 2-quad roof panel (4 tris, 6 shared verts).
  v_rr = m.add_vert(r_rr, bone=bone)
  v_mr = m.add_vert(r_mr, bone=bone)
  v_rl = m.add_vert(r_rl, bone=bone)
  v_fr = m.add_vert(r_fr, bone=bone)
  v_mf = m.add_vert(r_mf, bone=bone)
  v_fl = m.add_vert(r_fl, bone=bone)
  m.add_quad(v_rr, v_mr, v_mf, v_fr, part=roof_part, flags=body_flags, importance=1.4)
  m.add_quad(v_mr, v_rl, v_fl, v_mf, part=roof_part, flags=body_flags, importance=1.4)

  b_fl = (wf_bot_x, y_belt, z_belt)
  b_fr = (wf_bot_x, -y_belt, z_belt)
  b_rl = (wr_bot_x, y_belt * 0.98, z_belt + 0.02)
  b_rr = (wr_bot_x, -y_belt * 0.98, z_belt + 0.02)

  # Lean ribbon pillars (double-sided quads: 2 tris each instead of 12-tri slabs!).
  for sgn in (1.0, -1.0):
    # A-pillar ribbon (angled strip along front windscreen edge).
    a0 = m.add_vert((wf_bot_x, sgn * y_belt, z_belt), bone=bone)
    a1 = m.add_vert((wf_bot_x - 0.075, sgn * y_belt, z_belt), bone=bone)
    a2 = m.add_vert((wf_top_x - 0.065, sgn * y_roof, z_roof), bone=bone)
    a3 = m.add_vert((wf_top_x, sgn * y_roof, z_roof), bone=bone)
    m.add_quad(a0, a1, a2, a3, part=roof_part, flags=body_flags | TRI_BOTH, importance=0.8)

    # C-pillar sail panel (sculpted coupe rear quarter pillar).
    c0 = m.add_vert((wr_bot_x + c_pillar_w, sgn * y_belt * 0.98, z_belt + 0.02), bone=bone)
    c1 = m.add_vert((wr_bot_x, sgn * y_belt * 0.98, z_belt + 0.02), bone=bone)
    c2 = m.add_vert((wr_top_x, sgn * y_roof * 0.96, z_roof - 0.015), bone=bone)
    c3 = m.add_vert((wr_top_x + c_pillar_w * 0.72, sgn * y_roof * 0.96, z_roof - 0.015), bone=bone)
    m.add_quad(c0, c1, c2, c3, part=roof_part, flags=body_flags | TRI_BOTH, importance=1.0)

    if has_b_pillar:
      bx0 = wr_bot_x + (wf_bot_x - wr_bot_x) * 0.46
      bx1 = wr_top_x + (wf_top_x - wr_top_x) * 0.42
      p0 = m.add_vert((bx0 + 0.03, sgn * (y_belt - 0.005), z_belt), bone=bone)
      p1 = m.add_vert((bx0 - 0.03, sgn * (y_belt - 0.005), z_belt), bone=bone)
      p2 = m.add_vert((bx1 - 0.025, sgn * y_roof, z_roof), bone=bone)
      p3 = m.add_vert((bx1 + 0.025, sgn * y_roof, z_roof), bone=bone)
      m.add_quad(p0, p1, p2, p3, part=MAT_TRIM, flags=TRI_BOTH, importance=0.5)

  if glass:
    # Front windscreen, rear backlight, and left/right side windows (TRI_GLASS).
    add_window_quad(m, b_fr, r_fr, r_fl, b_fl, bone=bone, importance=1.3)
    add_window_quad(m, b_rl, r_rl, r_rr, b_rr, bone=bone, importance=1.3)
    add_window_quad(m, b_rl, b_fl, r_fl, r_rl, bone=bone, importance=1.1)
    add_window_quad(m, b_fr, b_rr, r_rr, r_fr, bone=bone, importance=1.1)


def mask_hand_painted_7(u, v):
  """Return float mask in [0, 1] for a hand-painted numeral '7' in normalized coords u,v in [-1, 1].

  `u` runs left-to-right across the glyph, `v` runs bottom-to-top. Includes a slight
  hand-brushed tilt, crossbar stroke, and organic stroke-width variation.
  """
  # Slight italic slant and brush wobble.
  wob = 0.03 * np.sin(v * 7.0 + u * 3.0)
  # Top horizontal bar: v in [0.52, 0.80], u in [-0.62, 0.66].
  top_bar = (
      (u >= -0.62 + wob) & (u <= 0.66 + wob)
      & (v >= 0.50 + 0.06 * u) & (v <= 0.80 + 0.05 * u)
  )
  # Small serif tick hanging off left end of top bar.
  serif = (
      (u >= -0.64) & (u <= -0.44)
      & (v >= 0.34) & (v <= 0.58)
  )
  # Main diagonal downstroke from (0.52, 0.64) to (-0.28, -0.82).
  t = np.clip((0.64 - v) / 1.46, 0.0, 1.0)
  u_center = 0.50 - 0.78 * t + 0.05 * np.sin(t * math.pi) + wob
  diag = (v >= -0.82) & (v <= 0.68) & (np.abs(u - u_center) <= 0.165)
  # European hand-painted middle crossbar on the 7 (gives extra character & readability!).
  cross = (
      (u >= -0.26) & (u <= 0.34)
      & (v >= -0.09 + 0.04 * u) & (v <= 0.08 + 0.04 * u)
  )
  return (top_bar | serif | diag | cross).astype(np.float64)


def paint_wheel_materials(P, N, part, rgb, shine, wheel_centers, wheel_r,
                          rim_col=(0.68, 0.68, 0.72), spokes=5):
  """Shade MAT_TIRE, MAT_RIM_STILL (spokes), MAT_RIM_SPIN (blurred), and MAT_MAGNET."""
  n2 = fbm3(P, scale=18.0, octaves=2, seed=41)

  # Tyre rubber: matte charcoal with tread ribs and subtle road dust.
  is_tire = (part == MAT_TIRE)
  if np.any(is_tire):
    tread = 0.5 + 0.5 * np.sin(P[is_tire, 0] * 48.0 + P[is_tire, 2] * 48.0)
    sidewall = np.abs(N[is_tire, 1]) > 0.5
    base = np.where(sidewall[:, None], np.array([0.13, 0.13, 0.15]),
                    np.array([0.10, 0.10, 0.12]) + tread[:, None] * 0.03)
    rgb[is_tire] = base + (n2[is_tire, None] - 0.5) * 0.04

  def nearest_wheel_local(pts):
    """Return local (dx, dz, r_norm, angle) relative to the closest wheel center."""
    best_d2 = np.full(len(pts), 1e9)
    dx_o = np.zeros(len(pts))
    dz_o = np.zeros(len(pts))
    for wx, wy, wz in wheel_centers:
      dx = pts[:, 0] - wx
      dy = pts[:, 1] - wy
      dz = pts[:, 2] - wz
      d2 = dx * dx + dy * dy + dz * dz
      closer = d2 < best_d2
      best_d2 = np.where(closer, d2, best_d2)
      dx_o = np.where(closer, dx, dx_o)
      dz_o = np.where(closer, dz, dz_o)
    r = np.sqrt(dx_o * dx_o + dz_o * dz_o) / max(wheel_r, 0.05)
    ang = np.arctan2(dz_o, dx_o)
    return r, ang

  # Still outer wheel face: dark tyre sidewall (r > 0.66) + crisp alloy spokes inside (r <= 0.66).
  is_still = (part == MAT_RIM_STILL)
  if np.any(is_still):
    r, ang = nearest_wheel_local(P[is_still])
    rr = r / 0.66
    spoke_v = np.abs(np.cos(ang * (spokes * 0.5)))
    is_tyre = r > 0.67
    is_lip = (rr > 0.80) | (rr < 0.28)
    is_spoke = (spoke_v > 0.62) & (rr >= 0.24) & (rr <= 0.84)
    dark_hole = np.array([0.10, 0.10, 0.13])
    tyre_c = np.array([0.13, 0.13, 0.15])
    metal = np.array(rim_col)
    c = np.where((is_lip | is_spoke)[:, None], metal, dark_hole)
    c = np.where((rr < 0.13)[:, None], np.array([0.24, 0.24, 0.28]), c)
    c = np.where(is_tyre[:, None], tyre_c, c)
    rgb[is_still] = c

  # Blurred spinning outer wheel face: dark tyre sidewall + radial motion-blurred alloy bands!
  is_spin = (part == MAT_RIM_SPIN)
  if np.any(is_spin):
    r, ang = nearest_wheel_local(P[is_spin])
    rr = r / 0.66
    is_tyre = r > 0.67
    ring = 0.55 + 0.35 * np.sin(rr * 16.0)
    streak = 0.90 + 0.10 * np.sin(ang * 2.0)
    metal = np.array(rim_col)
    dark = np.array([0.16, 0.17, 0.20])
    mix = np.where((rr > 0.82) | (rr < 0.24), 0.92, np.clip(ring * streak, 0.28, 0.82))
    c = dark[None, :] * (1.0 - mix[:, None]) + metal[None, :] * mix[:, None]
    c = np.where(is_tyre[:, None], np.array([0.13, 0.13, 0.15]), c)
    rgb[is_spin] = c

  # Magnet wheel luminous rim ring (cyan-white electric glow!).
  is_mag = (part == MAT_MAGNET)
  if np.any(is_mag):
    rgb[is_mag] = np.array([0.45, 0.92, 1.0])
    shine[is_mag] = 28


def paint_standard_lamps_and_glass(P, N, part, rgb, shine,
                                   glass_tint=(0.24, 0.34, 0.44)):
  """Shade standard glass, trim, chrome, interior, and lamp lens materials."""
  n2 = fbm3(P, scale=14.0, octaves=2, seed=73)

  is_glass = (part == MAT_GLASS)
  if np.any(is_glass):
    # Subtle vertical sky reflection gradient across glass panes.
    grad = np.clip((P[is_glass, 2] - 0.75) * 0.65, 0.0, 0.35)
    rgb[is_glass] = np.array(glass_tint)[None, :] + grad[:, None] * np.array([0.25, 0.28, 0.35])[None, :]

  is_trim = (part == MAT_TRIM)
  if np.any(is_trim):
    rgb[is_trim] = np.array([0.14, 0.14, 0.16]) + (n2[is_trim, None] - 0.5) * 0.04

  is_under = (part == MAT_UNDER)
  if np.any(is_under):
    rgb[is_under] = np.array([0.08, 0.08, 0.10])

  is_chrome = (part == MAT_CHROME)
  if np.any(is_chrome):
    rgb[is_chrome] = np.array([0.74, 0.76, 0.80]) + (n2[is_chrome, None] - 0.5) * 0.06

  is_seat = (part == MAT_SEAT)
  if np.any(is_seat):
    # Warm worn tan/brown leather-cloth seats so they read clearly inside the dark cabin!
    rgb[is_seat] = np.array([0.44, 0.31, 0.23]) + (n2[is_seat, None] - 0.5) * 0.08

  is_dash = (part == MAT_DASH)
  if np.any(is_dash):
    rgb[is_dash] = np.array([0.18, 0.18, 0.21])

  is_belt = (part == MAT_BELT)
  if np.any(is_belt):
    # Slightly lighter warm grey/tan webbing with a bright metallic buckle dot so it catches light!
    rgb[is_belt] = np.array([0.62, 0.56, 0.46])

  is_blanket = (part == MAT_BLANKET)
  if np.any(is_blanket):
    # Plaid wool blanket in warm muted rust/cream stripes!
    st = (np.sin(P[is_blanket, 1] * 28.0) > 0.2).astype(np.float64)
    st2 = (np.sin(P[is_blanket, 0] * 30.0) > 0.35).astype(np.float64)
    base = np.array([0.56, 0.28, 0.22])
    stripe = np.array([0.76, 0.66, 0.48])
    rgb[is_blanket] = base[None, :] * (1.0 - 0.55 * np.maximum(st, st2)[:, None]) + stripe[None, :] * (0.55 * np.maximum(st, st2)[:, None])

  # Lamp lens materials: shine = 0 in palette so unlit lamps look like dark coloured lenses,
  # while burning lamps (FigureDraw.lamps bit set) get forced to full brightness!
  lamp_cols = {
      MAT_LAMP_HEAD: (0.95, 0.93, 0.82),
      MAT_LAMP_FOG: (0.98, 0.84, 0.40),
      MAT_LAMP_ROOF: (0.98, 0.94, 0.78),
      MAT_LAMP_TAIL: (0.92, 0.14, 0.10),
      MAT_LAMP_BRAKE: (1.00, 0.16, 0.10),
      MAT_LAMP_BLINK: (0.98, 0.62, 0.10),
      MAT_LAMP_REV: (0.92, 0.94, 0.96),
      MAT_LAMP_CABIN: (0.98, 0.76, 0.36),
      MAT_LAMP_BLUE: (0.20, 0.56, 1.00),
  }
  for mp, col in lamp_cols.items():
    m_k = (part == mp)
    if np.any(m_k):
      rgb[m_k] = np.array(col)
      shine[m_k] = 0
