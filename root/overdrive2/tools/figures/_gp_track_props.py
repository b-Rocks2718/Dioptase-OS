"""Grand Prix track-specific hero figures for T2: tram, tram_car, car_ferry, airship, shutter, icicle, ice_rubble.

All figures stand with +x forward, +y left, +z up, and strictly respect T2's per-figure
triangle limits, dimensions, origins, and lamp tags.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_CLEAR, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_FOG, LAMP_TAIL, LAMP_ROOF, LAMP_BEACON, LAMP_CABIN,
    box, wedge, rod, revolve, quad_strip,
    fbm3,
)

MAT_LOWER = 40
MAT_WINDOW = 41
MAT_ROOF = 42
MAT_DARK = 43
MAT_ACCENT = 44
MAT_GLOW = 45
MAT_LAMP_H = 46
MAT_LAMP_T = 47
MAT_GLASS_P = 48


def _static_sk():
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  return sk


def _add_quad(m, p0, p1, p2, p3, bone="body", part=MAT_LAMP_H, flags=0, lamp=None, importance=1.6):
  a = m.add_vert(p0, bone=bone)
  b = m.add_vert(p1, bone=bone)
  c = m.add_vert(p2, bone=bone)
  d = m.add_vert(p3, bone=bone)
  m.add_quad(a, b, c, d, part=part, flags=flags, lamp=lamp, importance=importance)


def _tram_ring(z, scale_x=1.0, scale_y=1.0):
  """Return 8-point rounded vintage tram perimeter (12.4 m x 2.7 m) CCW seen from above."""
  # Rounded bow/stern: flat front/rear center span (±0.74 m) tapering smoothly into full ±1.35 m flanks!
  hx = 6.20 * scale_x
  cx = 5.42 * scale_x
  hy = 1.35 * scale_y
  cy = 0.76 * scale_y
  pts = [
      ( hx, -cy, z),
      ( hx,  cy, z),
      ( cx,  hy, z),
      (-cx,  hy, z),
      (-hx,  cy, z),
      (-hx, -cy, z),
      (-cx, -hy, z),
      ( cx, -hy, z),
  ]
  pts.append(pts[0])
  return pts


def _build_tram_common(name, is_motor=True):
  """Construct vintage city tram (`tram`) or matching trailer (`tram_car`): 12.4 x 2.7 x 3.5 m, <= 150 tris."""
  sk = _static_sk()
  m = Mesh()

  # Lower coral-red body skirt (z = 0.34 .. 1.42) — 8 quads = 16 tris.
  r_bot = _tram_ring(0.34, 0.99, 0.99)
  r_belt = _tram_ring(1.42, 1.00, 1.00)
  m.merge(quad_strip(r_bot, r_belt, bone="body", part=MAT_LOWER, flags=TRI_SHINY, importance=2.2))

  # Upper luminous window & cream pillar band (z = 1.42 .. 3.06) — 8 quads = 16 tris.
  r_eave = _tram_ring(3.06, 0.99, 0.98)
  m.merge(quad_strip(r_belt, r_eave, bone="body", part=MAT_WINDOW, flags=TRI_SHINY, importance=3.8))

  # Rounded stepped cream-and-slate roof crown (z = 3.06 .. 3.48) — 8 quads + 6 cap tris = 22 tris.
  r_top = _tram_ring(3.48, 0.92, 0.80)
  m.merge(quad_strip(r_eave, r_top, bone="body", part=MAT_ROOF, flags=TRI_SHINY, importance=1.4))
  rv = [m.add_vert(p, bone="body") for p in r_top[:8]]
  for i in range(1, 7):
    m.add_tri(rv[0], rv[i], rv[i + 1], part=MAT_ROOF, importance=0.8)

  # Dark recessed rail wheel bogies (2 boxes = 24 tris) + heavy front/rear cast-iron fenders/couplers (2 boxes = 24 tris -> use 16 tris!).
  m.merge(box(( 3.35, 0.0, 0.24), (2.30, 2.05, 0.44), bone="body", part=MAT_DARK, importance=0.6))
  m.merge(box((-3.35, 0.0, 0.24), (2.30, 2.05, 0.44), bone="body", part=MAT_DARK, importance=0.6))
  # Front & rear bumper aprons (4-quad strips = 8 tris total).
  m.merge(quad_strip([(6.26, -0.82, 0.26), (6.26, 0.82, 0.26)],
                     [(6.26, -0.82, 0.46), (6.26, 0.82, 0.46)],
                     bone="body", part=MAT_DARK, flags=TRI_BOTH, importance=0.5))
  m.merge(quad_strip([(-6.26, 0.82, 0.26), (-6.26, -0.82, 0.26)],
                     [(-6.26, 0.82, 0.46), (-6.26, -0.82, 0.46)],
                     bone="body", part=MAT_DARK, flags=TRI_BOTH, importance=0.5))

  # Twin low rear crimson tail lamps (`tail_l`, `tail_r`) on the rounded stern skirt (4 tris).
  for sgn, lname in ((1.0, "tail_l"), (-1.0, "tail_r")):
    yc = sgn * 0.62
    _add_quad(m, (-6.23, yc + 0.14, 0.62), (-6.23, yc + 0.14, 0.88),
              (-6.23, yc - 0.14, 0.88), (-6.23, yc - 0.14, 0.62),
              part=MAT_LAMP_T, lamp=lname, importance=1.8)

  tags = []
  lamps = []
  if is_motor:
    # ONE BIG ROUND HEADLAMP IN THE MIDDLE OF THE BROW (`z = 2.94`, right above the broad lit front windscreen!).
    # Housing bezel (box = 12 tris) + big glowing round front lens quad (2 tris)!
    m.merge(box((6.16, 0.0, 2.94), (0.28, 0.56, 0.56), bone="body", part=MAT_DARK, importance=1.2))
    _add_quad(m, (6.32, -0.25, 2.69), (6.32, -0.25, 3.19),
              (6.32,  0.25, 3.19), (6.32,  0.25, 2.69),
              part=MAT_LAMP_H, lamp="head", importance=2.6)
    # Short angled trolley pole & harp collector shoe on roof (visible from both side and front, 10 tris)!
    m.merge(box((0.20, 0.0, 3.56), (0.85, 0.48, 0.16), bone="body", part=MAT_DARK, importance=0.6))
    m.merge(quad_strip([(0.20, 0.0, 3.56), (-2.60, 0.0, 4.44)],
                       [(0.20, 0.0, 3.68), (-2.60, 0.0, 4.54)],
                       bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=1.0))
    m.merge(quad_strip([(0.20, -0.05, 3.62), (-2.60, -0.05, 4.49)],
                       [(0.20,  0.05, 3.62), (-2.60,  0.05, 4.49)],
                       bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=0.9))
    m.merge(quad_strip([(-2.70, -0.40, 4.48), (-2.50, -0.40, 4.48)],
                       [(-2.70,  0.40, 4.48), (-2.50,  0.40, 4.48)],
                       bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=0.9))
    tags.append(TagDef("head", "body", (6.38, 0.0, 2.94), (1, 0, 0)))
    lamps.append(LampDef("head", (1.0, 0.94, 0.72), 0.90, LAMP_HEAD, mirrors=True))
  else:
    # Trailer still carries `head` tag at bit 0 (small dim warm front marker) OR only `tail_l`/`tail_r`?
    # Give `tram_car` the exact same lamp tag indices (`head`, `tail_l`, `tail_r`) with a subtle front coupler marker,
    # so T2 can drive both with identical bitmasks (or mask bit 0 off on the trailer).
    _add_quad(m, (6.23, -0.14, 0.66), (6.23, -0.14, 0.86),
              (6.23,  0.14, 0.86), (6.23,  0.14, 0.66),
              part=MAT_LAMP_H, lamp="head", importance=1.0)
    tags.append(TagDef("head", "body", (6.28, 0.0, 0.76), (1, 0, 0)))
    lamps.append(LampDef("head", (1.0, 0.86, 0.56), 0.24, LAMP_FOG, mirrors=False))

  tags.extend([
      TagDef("tail_l", "body", (-6.28,  0.62, 0.75), (-1, 0, 0)),
      TagDef("tail_r", "body", (-6.28, -0.62, 0.75), (-1, 0, 0)),
  ])
  lamps.extend([
      LampDef("tail_l", (1.0, 0.14, 0.10), 0.44, LAMP_TAIL, mirrors=True),
      LampDef("tail_r", (1.0, 0.14, 0.10), 0.44, LAMP_TAIL, mirrors=True),
  ])

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=2.2, octaves=2, seed=301 if is_motor else 307)

    # Coral-red lower body with crisp cream pinstripe belt & dark undercarriage shadow!
    is_l = (part == MAT_LOWER)
    if np.any(is_l):
      z = P[is_l, 2]
      belt_line = z > 1.30
      skirt = z < 0.48
      col = np.tile(np.array([0.88, 0.30, 0.22]), (int(is_l.sum()), 1)) * (0.94 + 0.12 * n1[is_l, None])
      col[belt_line] = np.array([0.96, 0.91, 0.76])
      col[skirt] = np.array([0.24, 0.14, 0.14])
      rgb[is_l] = col
      paint_ok = ~(belt_line | skirt)
      idx_l = np.where(is_l)[0]
      is_paint[idx_l[paint_ok]] = True

    # Upper cream frame + ROW OF LARGE WARMLY LIT LUMINOUS WINDOWS with dark passenger head silhouettes!
    is_w = (part == MAT_WINDOW)
    if np.any(is_w):
      p, n = P[is_w], N[is_w]
      x, y, z = p[:, 0], p[:, 1], p[:, 2]
      # Warm vintage cream upper panels & mullions.
      col = np.tile(np.array([0.95, 0.90, 0.76]), (len(p), 1))
      sh = np.zeros(len(p), dtype=np.uint8)

      # Side flanks (|Ny| > 0.4): 6 big luminous passenger windows spanning x in [-5.10 .. +5.10], z in [1.54 .. 2.74]!
      side_f = np.abs(n[:, 1]) > 0.35
      in_side_band = side_f & (z > 1.54) & (z < 2.74) & (np.abs(x) < 5.18)
      # Window bay pitch = 1.72 m -> 6 generous wide windows with slim 0.24 m cream mullions!
      bay_pos = ((x + 5.16) % 1.72) - 0.86
      bay_id = np.floor((x + 5.16) / 1.72).astype(int)
      in_side_win = in_side_band & (np.abs(bay_pos) < 0.70)

      # Front & rear broad panoramic lit windows (|Nx| > 0.45): z in [1.54 .. 2.66] (sitting cleanly UNDER the brow headlamp!).
      end_f = np.abs(n[:, 0]) > 0.45
      in_end_win = end_f & (z > 1.54) & (z < 2.64) & (np.abs(y) < 1.06)
      # Slim twin mullions on rounded corners of front/rear windscreen.
      in_end_win = in_end_win & (np.abs(np.abs(y) - 0.68) > 0.06)

      any_win = in_side_win | in_end_win
      # Warm rich golden-amber glowing interior light (`shine = 28` -> luminous at night, NEVER grey!).
      warm_grad = np.clip((z - 1.50) / 1.25, 0.0, 1.0)
      win_col = np.stack([
          np.full(len(p), 1.00),
          0.76 + 0.16 * warm_grad,
          0.34 + 0.20 * warm_grad,
      ], axis=-1)
      col[any_win] = win_col[any_win]
      sh[any_win] = 28

      # A few people's heads & shoulders as dark warm-brown silhouettes inside selected side windows!
      # Place 4 distinct passengers at varied heights in bays 0, 2, 3, 5 (and 1, 4 on trailer for variety).
      occ_bays = (0, 2, 3, 5) if is_motor else (1, 2, 4, 5)
      for b_idx, ox, hz in zip(occ_bays, (-0.12, 0.18, -0.20, 0.10), (2.22, 2.16, 2.26, 2.18)):
        in_bay = in_side_win & (bay_id == b_idx)
        d_hd = np.sqrt(((bay_pos - ox) / 0.17) ** 2 + ((z - hz) / 0.21) ** 2)
        d_sh = (z < hz - 0.16) & (np.abs(bay_pos - ox) < 0.28)
        sil = in_bay & ((d_hd < 1.0) | d_sh)
        col[sil] = np.array([0.24, 0.15, 0.12])
        sh[sil] = 16

      # Front windscreen driver silhouette (on motor tram) + one rear passenger head silhouette!
      if is_motor:
        fd = in_end_win & (n[:, 0] > 0.5)
        d_drv = np.sqrt((y / 0.18) ** 2 + ((z - 2.14) / 0.22) ** 2)
        sil_d = fd & ((d_drv < 1.0) | ((z < 1.96) & (np.abs(y) < 0.30)))
        col[sil_d] = np.array([0.22, 0.14, 0.12])
        sh[sil_d] = 16
      rd = in_end_win & (n[:, 0] < -0.5)
      d_rp = np.sqrt(((y - 0.24) / 0.16) ** 2 + ((z - 2.12) / 0.20) ** 2)
      sil_r = rd & ((d_rp < 1.0) | ((z < 1.94) & (np.abs(y - 0.24) < 0.24)))
      col[sil_r] = np.array([0.24, 0.15, 0.12])
      sh[sil_r] = 16

      # Upper destination strip / coral accent band right below the roof eaves!
      eave_band = (z > 2.86) & (~any_win)
      col[eave_band] = np.array([0.84, 0.28, 0.20])

      rgb[is_w] = col
      shine[is_w] = sh

    # Rounded vintage tram roof (warm weathered grey-cream with dark mechanical spine).
    is_r = (part == MAT_ROOF)
    if np.any(is_r):
      spine = np.abs(P[is_r, 1]) < 0.36
      rgb[is_r] = np.where(spine[:, None], np.array([0.32, 0.31, 0.32]), np.array([0.66, 0.64, 0.58]))

    rgb[part == MAT_DARK] = np.array([0.16, 0.16, 0.19])
    rgb[part == MAT_ACCENT] = np.array([0.74, 0.72, 0.66])
    # Big round brow headlamp lens (warm brilliant white-gold disk inside dark round ring!).
    is_lh = (part == MAT_LAMP_H)
    if np.any(is_lh):
      if is_motor:
        rr = np.sqrt(P[is_lh, 1] ** 2 + (P[is_lh, 2] - 2.94) ** 2)
        in_disk = rr < 0.22
        rgb[is_lh] = np.where(in_disk[:, None], np.array([1.0, 0.98, 0.86]), np.array([0.16, 0.16, 0.18]))
        shine[is_lh] = np.where(in_disk, 31, 0)
      else:
        rgb[is_lh] = np.array([1.0, 0.88, 0.56])
        shine[is_lh] = 24
    rgb[part == MAT_LAMP_T] = np.array([1.0, 0.16, 0.10])
    shine[part == MAT_LAMP_T] = 30
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure(name, m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128,
                radius=6.35, height=4.48 if is_motor else 3.52)


def build_tram():
  """Build `tram` (FIG_TRAM): vintage coral-red and cream motor city tram (12.4 x 2.7 x 3.5 m, <= 150 tris)."""
  return _build_tram_common("tram", is_motor=True)


def build_tram_car():
  """Build `tram_car` (FIG_TRAM_CAR): matching vintage tram trailer car (12.4 x 2.7 x 3.5 m, <= 150 tris)."""
  return _build_tram_common("tram_car", is_motor=False)


# ---------------------------------------------------------------------------
# 2. CAR FERRY (FIG_CAR_FERRY): 72 m x 18 m drive-through coastal ferry (<= 350 tris)
# ---------------------------------------------------------------------------

def build_car_ferry():
  """Construct `car_ferry`: 72 m x 18 m daylight car ferry with 14 m x 7 m clear drive-through deck (<= 350 tris)."""
  sk = _static_sk()
  m = Mesh()

  # Main submerged/waterline hull from z = -5.0 m to deck z = 0.0 m (x = -30..+30 m, y = -9..+9 m).
  # Taper waterline slightly inward at bow & stern for a handsome seagoing profile (16 tris).
  w_bot = [
      ( 26.5, -7.2, -5.0), ( 26.5,  7.2, -5.0),
      (-26.5,  7.2, -5.0), (-26.5, -7.2, -5.0), ( 26.5, -7.2, -5.0),
  ]
  w_top = [
      ( 30.0, -9.0,  0.0), ( 30.0,  9.0,  0.0),
      (-30.0,  9.0,  0.0), (-30.0, -9.0,  0.0), ( 30.0, -9.0,  0.0),
  ]
  # Flip to (w_top, w_bot) + TRI_BOTH so the submerged white hull & red waterline are solid from every angle!
  m.merge(quad_strip(w_top, w_bot, bone="body", part=MAT_LOWER, flags=TRI_SHINY | TRI_BOTH, importance=2.4))
  # Solid underwater keel cap at z = -5.0 (2 tris) so the hull never looks hollow from below/angles.
  _add_quad(m, (26.5, -7.2, -5.0), (-26.5, -7.2, -5.0), (-26.5, 7.2, -5.0), (26.5, 7.2, -5.0),
            part=MAT_LOWER, flags=TRI_BOTH, importance=0.6)

  # Completely flat car deck at z = 0.0 (60 m main deck + 6 m lowered bow & stern loading flaps = 72 m total!).
  # Main car deck surface (2 tris) + bow/stern lowered steel flaps x in [30..36] and [-36..-30] (2 boxes = 24 tris).
  _add_quad(m, (-30.0, -9.0, 0.0), (30.0, -9.0, 0.0), (30.0, 9.0, 0.0), (-30.0, 9.0, 0.0),
            part=MAT_DARK, flags=TRI_BOTH, importance=2.6)
  m.merge(box(( 33.0, 0.0, -0.18), (6.0, 14.0, 0.36), bone="body", part=MAT_DARK, importance=1.8))
  m.merge(box((-33.0, 0.0, -0.18), (6.0, 14.0, 0.36), bone="body", part=MAT_DARK, importance=1.8))
  # Ramp side hinge cheeks (outside the 14 m car path: y = ±7.3 m -> 4 quads = 8 tris).
  for xs in (30.0, -30.0):
    for ys in (7.4, -7.4):
      x1 = xs + (5.8 if xs > 0 else -5.8)
      m.merge(quad_strip([(xs, ys, 0.0), (x1, ys, 0.0)],
                         [(xs, ys, 1.4), (x1, ys, 0.55)],
                         bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=0.8))

  # Two slim side gallery walls OUTSIDE y = ±7.0 m (y in [+7.1..+9.0] and [-9.0..-7.1], z = 0.0..7.4 m, x = -28..+28 m).
  # Lower solid white bulwark (z = 0.0..2.6 m) + upper gallery wall with real see-through ROUND OPENINGS (TRI_CLEAR, z = 2.6..7.4 m)!
  for sgn in (1.0, -1.0):
    yc = sgn * 8.05
    # Solid lower bulwark box (z = 0..2.6 m, 12 tris each = 24 tris).
    m.merge(box((0.0, yc, 1.30), (56.0, 1.90, 2.60), bone="body", part=MAT_LOWER, flags=TRI_SHINY, importance=2.4))
    # Upper pierced side gallery outer & inner skins + top promenade deck cap (6 quads each = 24 tris total!).
    y_out = sgn * 9.00
    y_in  = sgn * 7.10
    if sgn > 0:
      _add_quad(m, (28.0, y_out, 2.60), (-28.0, y_out, 2.60), (-28.0, y_out, 7.40), (28.0, y_out, 7.40),
                part=MAT_WINDOW, flags=TRI_BOTH | TRI_CLEAR, importance=3.4)
      _add_quad(m, (-28.0, y_in, 2.60), (28.0, y_in, 2.60), (28.0, y_in, 7.40), (-28.0, y_in, 7.40),
                part=MAT_WINDOW, flags=TRI_BOTH | TRI_CLEAR, importance=2.8)
      _add_quad(m, (-28.0, y_in, 7.40), (28.0, y_in, 7.40), (28.0, y_out, 7.40), (-28.0, y_out, 7.40),
                part=MAT_ROOF, flags=TRI_BOTH, importance=1.6)
    else:
      _add_quad(m, (-28.0, y_out, 2.60), (28.0, y_out, 2.60), (28.0, y_out, 7.40), (-28.0, y_out, 7.40),
                part=MAT_WINDOW, flags=TRI_BOTH | TRI_CLEAR, importance=3.4)
      _add_quad(m, (28.0, y_in, 2.60), (-28.0, y_in, 2.60), (-28.0, y_in, 7.40), (28.0, y_in, 7.40),
                part=MAT_WINDOW, flags=TRI_BOTH | TRI_CLEAR, importance=2.8)
      _add_quad(m, (-28.0, y_out, 7.40), (28.0, y_out, 7.40), (28.0, y_in, 7.40), (-28.0, y_in, 7.40),
                part=MAT_ROOF, flags=TRI_BOTH, importance=1.6)
    # Two bold orange-and-white lifebelts mounted on each outer hull flank + one bright orange slung lifeboat on top promenade!
    for lx in (-16.0, 16.0):
      m.merge(box((lx, sgn * 9.20, 1.55), (1.70, 0.28, 1.70), bone="body", part=MAT_ACCENT, importance=1.6))
    m.merge(wedge((-15.0, sgn * 8.10, 8.20), (8.2, 2.1, 1.55), top_scale=(0.76, 0.72),
                  bone="body", part=MAT_ACCENT, flags=TRI_SHINY, importance=1.5))

  # Overhead navigation bridge spanning ACROSS the car deck like a grand gate (z = 7.40 .. 11.40 m -> > 7.0 m clear!).
  # Main bridge house (x in [-6.0..+6.0], y in [-10.2..+10.2] with overhanging wings, wedge = 12 tris)
  # + lower bridge girder soffit (z = 7.40..8.10, box = 12 tris) + top compass deck cap (12 tris).
  m.merge(box((0.0, 0.0, 7.80), (11.6, 18.8, 0.80), bone="body", part=MAT_LOWER, importance=1.8))
  m.merge(wedge((0.0, 0.0, 9.75), (10.4, 20.4, 3.10), top_scale=(0.86, 0.96),
                bone="body", part=MAT_GLASS_P, flags=TRI_SHINY, importance=3.4))
  m.merge(box((0.0, 0.0, 11.48), (8.8, 19.6, 0.36), bone="body", part=MAT_ROOF, importance=1.4))

  # ONE TILTED FUNNEL in bright yellow with a blue band beside the bridge (port side, raked aft 14 deg, 6-sided = 24 tris)!
  # Center at (x=-2.2, y=+5.8, z=11.4..16.2).
  f_bot, f_top = [], []
  for k in range(7):
    a = 2.0 * math.pi * (k % 6) / 6.0
    rx, ry = 1.95 * math.cos(a), 1.30 * math.sin(a)
    f_bot.append((-1.4 + rx, 5.4 + ry, 11.40))
    f_top.append((-2.8 + rx * 0.84, 5.4 + ry * 0.84, 16.20))
  m.merge(quad_strip(f_bot, f_top, bone="body", part=MAT_GLOW, flags=TRI_SHINY, importance=2.6))
  fv = [m.add_vert(p, bone="body") for p in f_top[:6]]
  for i in range(1, 5):
    m.add_tri(fv[0], fv[i], fv[i + 1], part=MAT_DARK, importance=0.8)

  # Tall bridge radar mast + crossyard (center x=+0.8, y=-2.0, z=11.6..17.6 m -> 20 tris).
  m.merge(rod((0.8, -1.6, 11.6), (0.0, -1.6, 17.6), r0=0.28, r1=0.14, sides=4,
              bone="body", part=MAT_ROOF, importance=1.0))
  m.merge(box((0.3, -1.6, 15.2), (0.24, 5.6, 0.24), bone="body", part=MAT_ROOF, importance=0.8))

  # Fluttering bright maritime flags at bow & stern promenade corners (OUTSIDE the 14 m lane, 8 tris)!
  for fx, fy in ((27.0, 8.2), (-27.0, -8.2)):
    m.merge(quad_strip([(fx, fy, 7.4), (fx, fy, 11.4)],
                       [(fx - 0.16, fy, 7.4), (fx - 0.16, fy, 11.4)],
                       bone="body", part=MAT_ROOF, flags=TRI_BOTH, importance=0.5))
    m.merge(quad_strip([(fx, fy, 9.8), (fx - 3.6, fy + 0.4, 9.5)],
                       [(fx, fy, 11.2), (fx - 3.6, fy + 0.4, 10.9)],
                       bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=1.4))

  # Lamp lens quads: `mast` (white top mast), `port` (red +y bridge wing), `starboard` (green -y bridge wing) (6 tris).
  _add_quad(m, (0.28, -1.95, 17.45), (0.28, -1.95, 18.05), (0.28, -1.25, 18.05), (0.28, -1.25, 17.45),
            part=MAT_LAMP_H, flags=TRI_BOTH, lamp="mast", importance=1.2)
  _add_quad(m, (4.8, 10.25, 9.3), (4.8, 10.25, 10.1), (4.8, 9.55, 10.1), (4.8, 9.55, 9.3),
            part=MAT_LAMP_T, flags=TRI_BOTH, lamp="port", importance=1.2)
  _add_quad(m, (4.8, -9.55, 9.3), (4.8, -9.55, 10.1), (4.8, -10.25, 10.1), (4.8, -10.25, 9.3),
            part=MAT_LAMP_T, flags=TRI_BOTH, lamp="starboard", importance=1.2)

  # The renderer paints the triangles in this order and tests depth. What encloses somebody who drives through the ship
  # comes first, so that he does not see the outer walls and the bridge being painted and then painted over.
  def outside(t):
    q = [m.verts[v] for v in m.tris[t]]
    y, z = [abs(float(v[1])) for v in q], [float(v[2]) for v in q]
    if max(z) <= 0.01 and min(z) >= -0.01:
      return 0                                                   # the deck
    if max(y) <= 7.45 and min(z) >= -0.01 and max(z) <= 7.45:
      return 1                                                   # the walls beside it, the ends of the bulwarks
    if max(z) - min(z) < 0.01 and abs(z[0] - 7.4) < 0.02:
      return 2                                                   # the underside of the bridge
    return 3
  order = sorted(range(len(m.tris)), key=outside)
  for name in ("tris", "flags", "parts", "importance", "vis_groups", "lamp_names"):
    row = getattr(m, name)
    setattr(m, name, [row[t] for t in order])

  tags = [
      TagDef("mast", "body", (0.1, -1.6, 17.9), (1, 0, 0)),
      TagDef("port", "body", (4.9, 10.0, 9.7), (1, 0.3, 0)),
      TagDef("starboard", "body", (4.9, -10.0, 9.7), (1, -0.3, 0)),
  ]
  lamps = [
      LampDef("mast", (1.0, 0.98, 0.90), 0.90, LAMP_ROOF, mirrors=False),
      LampDef("port", (1.0, 0.16, 0.12), 0.80, LAMP_TAIL, mirrors=False),
      LampDef("starboard", (0.18, 0.96, 0.42), 0.80, LAMP_ROOF, mirrors=False),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # White marine hull with bold crimson-red waterline stripe & deep navy-blue sheer trim!
    is_l = (part == MAT_LOWER)
    if np.any(is_l):
      z = P[is_l, 2]
      red_bot = z < -3.0
      red_line = (z >= -0.95) & (z < -0.15)
      blue_stripe = (z > 2.25) & (z < 2.65)
      col = np.tile(np.array([0.94, 0.95, 0.95]), (int(is_l.sum()), 1))
      col[red_bot] = np.array([0.72, 0.18, 0.16])
      col[red_line] = np.array([0.88, 0.18, 0.14])
      col[blue_stripe] = np.array([0.14, 0.32, 0.66])
      rgb[is_l] = col

    # Side gallery walls with real round porthole openings (`opaque=False` -> TRI_CLEAR cutouts!).
    is_w = (part == MAT_WINDOW)
    if np.any(is_w):
      x, z = P[is_w, 0], P[is_w, 2]
      # 9 big round openings spaced every 5.8 m along x in [-25..+25], centered at z = 5.0 m, radius = 1.65 m!
      bx = ((x + 26.1) % 5.8) - 2.9
      in_span = np.abs(x) < 25.5
      r = np.sqrt(bx ** 2 + (z - 5.05) ** 2)
      hole = in_span & (r < 1.55)
      rim = in_span & (r >= 1.55) & (r < 1.80)
      top_band = z > 7.02
      col = np.tile(np.array([0.94, 0.95, 0.94]), (int(is_w.sum()), 1))
      col[rim] = np.array([0.18, 0.36, 0.64])
      col[top_band] = np.array([0.88, 0.20, 0.16])
      rgb[is_w] = col
      idx_w = np.where(is_w)[0]
      opaque[idx_w[hole]] = False

    # Flat car deck + lowered loading ramps: dark asphalt-steel deck with crisp lane markings & yellow/black ramp tips!
    is_d = (part == MAT_DARK)
    if np.any(is_d):
      x, y, z = P[is_d, 0], P[is_d, 1], P[is_d, 2]
      col = np.tile(np.array([0.24, 0.26, 0.30]), (int(is_d.sum()), 1))
      on_deck = z > -0.08
      dash = on_deck & (np.abs(x) < 29.0) & (np.sin(x * 0.9) > 0.0) & ((np.abs(y) < 0.22) | (np.abs(np.abs(y) - 3.6) < 0.18))
      edge_y = on_deck & (np.abs(y) > 6.55) & (np.abs(y) < 7.15)
      ramp_tip = on_deck & (np.abs(x) > 34.4)
      chev = ramp_tip & (np.sin(y * 3.5) > 0.0)
      col[dash] = np.array([0.92, 0.92, 0.90])
      col[edge_y] = np.array([0.96, 0.78, 0.16])
      col[chev] = np.array([0.98, 0.76, 0.12])
      rgb[is_d] = col

    # Overhead bridge house: bright white superstructure with broad panoramic sky-blue/dark windows across it!
    is_gp = (part == MAT_GLASS_P)
    if np.any(is_gp):
      x, y, z = P[is_gp, 0], P[is_gp, 1], P[is_gp, 2]
      col = np.tile(np.array([0.95, 0.96, 0.96]), (int(is_gp.sum()), 1))
      win_band = (z > 9.35) & (z < 10.65)
      mullion = (np.abs(((y + 10.0) % 2.4) - 1.2) > 1.02) & (np.abs(N[is_gp, 0]) > 0.5)
      in_win = win_band & (~mullion) & (np.abs(y) < 9.6)
      col[in_win] = np.array([0.16, 0.34, 0.54])
      # Warm red/blue name stripe beneath bridge windows!
      stripe = (z > 8.45) & (z < 8.95)
      col[stripe] = np.array([0.14, 0.34, 0.68])
      rgb[is_gp] = col

    # Tilted yellow funnel with crisp royal-blue band & dark smoke cap!
    is_g = (part == MAT_GLOW)
    if np.any(is_g):
      z = P[is_g, 2]
      band = (z > 13.5) & (z < 14.8)
      cap = z > 15.65
      col = np.tile(np.array([0.98, 0.78, 0.12]), (int(is_g.sum()), 1))
      col[band] = np.array([0.14, 0.34, 0.78])
      col[cap] = np.array([0.16, 0.16, 0.20])
      rgb[is_g] = col

    # Promenade deck & bridge roof (cool sea-slate green-grey deck).
    rgb[part == MAT_ROOF] = np.array([0.52, 0.60, 0.62])
    # Orange lifebelts (with white stripes), lifeboats, and crimson/blue coastal pennant flags!
    is_ac = (part == MAT_ACCENT)
    if np.any(is_ac):
      z = P[is_ac, 2]
      is_flag = z > 9.2
      is_belt = (z > 1.3) & (z < 2.8)
      col = np.tile(np.array([0.98, 0.42, 0.10]), (int(is_ac.sum()), 1))
      # White cross bands on lifebelts!
      white_b = is_belt & (np.abs(z - 2.05) < 0.22)
      col[white_b] = np.array([0.98, 0.98, 0.96])
      # Crisp blue-and-yellow striped maritime flag!
      col[is_flag & (z > 10.35)] = np.array([0.14, 0.36, 0.82])
      col[is_flag & (z <= 10.35)] = np.array([0.98, 0.80, 0.14])
      rgb[is_ac] = col

    rgb[part == MAT_LAMP_H] = np.array([1.0, 0.98, 0.88])
    shine[part == MAT_LAMP_H] = 30
    is_lt = (part == MAT_LAMP_T)
    if np.any(is_lt):
      is_port = P[is_lt, 1] > 0.0
      rgb[is_lt] = np.where(is_port[:, None], np.array([1.0, 0.16, 0.12]), np.array([0.18, 0.98, 0.40]))
      shine[is_lt] = 30

    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("car_ferry", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=36.5, height=18.2)


# ---------------------------------------------------------------------------
# 3. AIRSHIP (FIG_AIRSHIP): 46 m night blimp for Neon Mile (<= 120 tris)
# ---------------------------------------------------------------------------

def build_airship():
  """Construct `airship`: 46 m plum-and-gold night airship with glowing smiling cassette flank billboard (<= 120 tris)."""
  sk = _static_sk()
  m = Mesh()

  # Fat 46 m cigar envelope along +x (x in [-23..+23], max radius 7.4 m, 8-sided x 5 rings = 64 + 16 = 80 tris).
  rings = [
      (-23.0, 0.01),
      (-18.0, 4.4),
      (-9.0,  7.2),
      ( 0.0,  7.4),
      ( 9.5,  7.0),
      (18.5,  4.6),
      (23.0,  0.01),
  ]
  # Build 8-sided horizontal loft along +x (skipping degenerate caps, using clean apex verts -> 5*16 + 16 = 96 -> use 5 rings = 64+16 = 80 tris!).
  rings = [(-18.5, 4.4), (-9.0, 7.2), (9.5, 7.1), (18.5, 4.6)]
  ring_vs = []
  for rx, rad in rings:
    rv = []
    for k in range(8):
      a = 2.0 * math.pi * k / 8.0 + math.pi / 8.0  # flat side panels facing ±y for crisp billboard!
      rv.append(m.add_vert((rx, math.cos(a) * rad, math.sin(a) * rad), bone="body"))
    ring_vs.append(rv)
  tail_v = m.add_vert((-23.0, 0.0, 0.0), bone="body")
  nose_v = m.add_vert(( 23.0, 0.0, 0.0), bone="body")

  # Body segments (3 x 8 quads = 48 tris).
  for ri in range(len(ring_vs) - 1):
    r0, r1 = ring_vs[ri], ring_vs[ri + 1]
    for k in range(8):
      k2 = (k + 1) % 8
      # Highlight the middle side billboard panels (ri == 1 and k in (7, 3) -> facing +y/-y!) with high UV importance!
      is_bill = (ri == 1) and (k in (3, 7))
      m.add_quad(r0[k], r1[k], r1[k2], r0[k2],
                 part=MAT_WINDOW if is_bill else MAT_LOWER,
                 flags=TRI_SHINY, importance=4.2 if is_bill else 1.4)
  # Nose & tail cones (8 + 8 = 16 tris -> 64 tris total for envelope!).
  for k in range(8):
    k2 = (k + 1) % 8
    m.add_tri(tail_v, ring_vs[0][k], ring_vs[0][k2], part=MAT_LOWER, flags=TRI_SHINY, importance=1.0)
    m.add_tri(nose_v, ring_vs[-1][k2], ring_vs[-1][k], part=MAT_ACCENT, flags=TRI_SHINY, importance=1.2)

  # Four cruciform gold-trimmed stern tail fins (4 x 2 = 8 tris).
  for dy, dz in ((0.0, 1.0), (0.0, -1.0), (1.0, 0.0), (-1.0, 0.0)):
    p0 = [(-13.5, dy * 4.5, dz * 4.5), (-20.8, dy * 3.0, dz * 3.0)]
    p1 = [(-15.5, dy * 8.6, dz * 8.6), (-21.8, dy * 8.2, dz * 8.2)]
    m.merge(quad_strip(p0, p1, bone="body", part=MAT_ACCENT, flags=TRI_BOTH | TRI_SHINY, importance=1.0))

  # Small lit passenger gondola slung beneath the envelope (wedge = 12 tris) + blinking under-beacon quad (2 tris -> 86 tris <= 120!).
  m.merge(wedge((1.5, 0.0, -8.3), (8.2, 2.4, 2.2), top_scale=(0.86, 0.90),
                bone="body", part=MAT_ROOF, flags=TRI_SHINY, importance=1.8))
  _add_quad(m, (0.8, -0.7, -9.55), (2.2, -0.7, -9.55), (2.2, 0.7, -9.55), (0.8, 0.7, -9.55),
            part=MAT_LAMP_H, flags=TRI_BOTH, lamp="beacon", importance=1.2)

  tags = [TagDef("beacon", "body", (1.5, 0.0, -9.7), (0, 0, -1))]
  lamps = [LampDef("beacon", (1.0, 0.42, 0.14), 1.40, LAMP_BEACON, mirrors=False)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Rich royal plum envelope with sleek longitudinal gold speed bands!
    is_l = (part == MAT_LOWER)
    if np.any(is_l):
      z = P[is_l, 2]
      gold_band = (np.abs(z) < 1.15) | (np.abs(z - 5.2) < 0.65)
      rgb[is_l] = np.where(gold_band[:, None], np.array([0.96, 0.76, 0.22]), np.array([0.38, 0.14, 0.36]))

    # HUGE LUMINOUS FLANK BILLBOARD: glowing retro cassette with a big cheeky neon smile (readable at 500 m!)!
    is_w = (part == MAT_WINDOW)
    if np.any(is_w):
      x, z = P[is_w, 0], P[is_w, 2]
      # Outer neon gold-amber illuminated billboard frame (x in [-8.4..+8.4], z in [-2.6..+2.6]).
      in_board = (np.abs(x) < 8.4) & (np.abs(z) < 2.55)
      in_cass = (np.abs(x) < 7.2) & (np.abs(z) < 2.10)
      # Glowing cyan-white cassette label interior + twin big glowing tape reels as eyes + wide bright smile!
      r1 = np.sqrt((x + 3.1) ** 2 + (z - 0.45) ** 2)
      r2 = np.sqrt((x - 3.1) ** 2 + (z - 0.45) ** 2)
      eye_ring = (r1 < 1.15) | (r2 < 1.15)
      eye_core = (r1 < 0.50) | (r2 < 0.50)
      # Curving smile arc across bottom of cassette (x in [-3.4..+3.4], z = -1.35 + 0.08 * x^2)!
      smile_z = -1.35 + 0.075 * (x ** 2)
      in_smile = (np.abs(x) < 3.6) & (np.abs(z - smile_z) < 0.34)
      top_stripe = in_cass & (z > 1.48)

      col = np.tile(np.array([0.38, 0.14, 0.36]), (int(is_w.sum()), 1))
      sh = np.zeros(int(is_w.sum()), dtype=np.uint8)
      col[in_board] = np.array([1.0, 0.78, 0.18])
      sh[in_board] = 28
      col[in_cass] = np.array([0.16, 0.08, 0.24])
      sh[in_cass] = 20
      col[top_stripe] = np.array([1.0, 0.36, 0.22])
      sh[top_stripe] = 30
      col[eye_ring] = np.array([0.38, 0.96, 1.0])
      sh[eye_ring] = 31
      col[eye_core] = np.array([1.0, 0.98, 0.88])
      sh[eye_core] = 31
      col[in_smile] = np.array([1.0, 0.88, 0.22])
      sh[in_smile] = 31
      rgb[is_w] = col
      shine[is_w] = sh

    # Gold nose cone & tail fins!
    rgb[part == MAT_ACCENT] = np.array([0.96, 0.76, 0.22])
    # Gondola with warm glowing cabin window strip!
    is_r = (part == MAT_ROOF)
    if np.any(is_r):
      win = (P[is_r, 2] > -8.55) & (P[is_r, 2] < -7.75)
      rgb[is_r] = np.where(win[:, None], np.array([1.0, 0.90, 0.46]), np.array([0.24, 0.16, 0.26]))
      shine[is_r] = np.where(win, 28, 0)
    rgb[part == MAT_LAMP_H] = np.array([1.0, 0.46, 0.14])
    shine[part == MAT_LAMP_H] = 31
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("airship", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=23.5, height=18.0)


# ---------------------------------------------------------------------------
# 4. SHUTTER (FIG_SHUTTER): 120-deg rotating steel pipe gate (<= 60 tris)
# ---------------------------------------------------------------------------

def build_shutter():
  """Construct `shutter`: 120-deg third-of-a-disc steel gate (r=7.7 m, thick=0.5 m), apex at origin, pointing -z (<= 60 tris)."""
  sk = _static_sk()
  m = Mesh()

  rad = 7.70
  hx = 0.25  # 0.50 m thick across X
  n_seg = 6  # 20 deg per arc segment across 120 deg (-60..+60 deg around -z)
  arc_f, arc_b = [], []
  for i in range(n_seg + 1):
    a = math.radians(-60.0 + 120.0 * (i / n_seg))
    py = rad * math.sin(a)
    pz = -rad * math.cos(a)
    arc_f.append(( hx, py, pz))
    arc_b.append((-hx, py, pz))

  apex_f = m.add_vert(( hx, 0.0, 0.0), bone="body")
  apex_b = m.add_vert((-hx, 0.0, 0.0), bone="body")
  vf = [m.add_vert(p, bone="body") for p in arc_f]
  vb = [m.add_vert(p, bone="body") for p in arc_b]

  # Front (+x) and back (-x) circular-sector faces (6 + 6 = 12 tris, outward winding!).
  for i in range(n_seg):
    m.add_tri(apex_f, vf[i + 1], vf[i], part=MAT_LOWER, flags=TRI_SHINY | TRI_BOTH, importance=3.4)
    m.add_tri(apex_b, vb[i], vb[i + 1], part=MAT_LOWER, flags=TRI_SHINY | TRI_BOTH, importance=3.4)

  # Outer curved steel rim strip (6 quads = 12 tris).
  m.merge(quad_strip(arc_b, arc_f, bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=1.6))

  # Two straight radial edge strips from apex to outer corners (2 quads = 4 tris -> 28 tris!).
  m.merge(quad_strip([(-hx, 0.0, 0.0), arc_b[0]],  [( hx, 0.0, 0.0), arc_f[0]],
                     bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=1.4))
  m.merge(quad_strip([( hx, 0.0, 0.0), arc_f[-1]], [(-hx, 0.0, 0.0), arc_b[-1]],
                     bone="body", part=MAT_ACCENT, flags=TRI_BOTH, importance=1.4))

  # Three amber warning lamp lenses (visible from BOTH sides via TRI_BOTH): `tip`, `left`, `right` (6 tris -> 34 tris <= 60!).
  c_ly, c_lz = rad * math.sin(math.radians(60.0)), -rad * math.cos(math.radians(60.0))  # (+6.67, -3.85)
  for lname, ly, lz in (("tip", 0.0, -0.42), ("left", c_ly * 0.93, c_lz * 0.93), ("right", -c_ly * 0.93, c_lz * 0.93)):
    for sx in (hx + 0.03, -hx - 0.03):
      _add_quad(m, (sx, ly - 0.24, lz - 0.24), (sx, ly - 0.24, lz + 0.24),
                (sx, ly + 0.24, lz + 0.24), (sx, ly + 0.24, lz - 0.24),
                part=MAT_LAMP_H, flags=TRI_BOTH, lamp=lname, importance=1.8)

  tags = [
      TagDef("tip",   "body", (0.0,  0.0,  -0.42), (1, 0, 0)),
      TagDef("left",  "body", (0.0,  c_ly * 0.95, c_lz * 0.95), (1, 0, 0)),
      TagDef("right", "body", (0.0, -c_ly * 0.95, c_lz * 0.95), (1, 0, 0)),
  ]
  lamps = [
      LampDef("tip",   (1.0, 0.68, 0.10), 0.70, LAMP_BEACON, mirrors=False),
      LampDef("left",  (1.0, 0.68, 0.10), 0.70, LAMP_BEACON, mirrors=False),
      LampDef("right", (1.0, 0.68, 0.10), 0.70, LAMP_BEACON, mirrors=False),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=1.2, octaves=2, seed=331)

    # Heavy riveted steel disc with bold YELLOW-AND-BLACK HAZARD STRIPES along BOTH straight edges AND outer curved rim!
    is_l = (part == MAT_LOWER)
    if np.any(is_l):
      y, z = P[is_l, 1], P[is_l, 2]
      r = np.sqrt(y ** 2 + z ** 2)
      ang = np.abs(np.arctan2(y, -z))  # 0 at -z, pi/3 (60 deg) at both straight edges
      # Distance from either straight edge = r * sin(pi/3 - ang)
      d_edge = r * np.sin(np.maximum(0.0, math.pi / 3.0 - ang))
      in_border = (r > rad - 0.88) | (d_edge < 0.78)
      # Crisp diagonal hazard stripes along borders!
      stripe = ((np.floor((y + z) * 1.45).astype(int)) & 1) == 0
      # Industrial steel panel with seam rings & dark rivets inside!
      col = np.tile(np.array([0.34, 0.38, 0.44]), (int(is_l.sum()), 1)) * (0.90 + 0.20 * n1[is_l, None])
      seam = (np.abs(r - 4.0) < 0.08) | (np.abs(ang) < 0.018)
      col[seam] = np.array([0.20, 0.22, 0.26])
      # Rivet dots arrayed along two inner arcs (r = 3.6, r = 6.4)!
      r_ring = (np.abs(r - 6.45) < 0.12) | (np.abs(r - 3.65) < 0.12)
      riv = r_ring & (np.abs(np.sin(ang * 18.0)) > 0.82)
      col[riv] = np.array([0.14, 0.15, 0.18])

      col[in_border & stripe] = np.array([0.98, 0.78, 0.10])
      col[in_border & (~stripe)] = np.array([0.12, 0.12, 0.14])
      rgb[is_l] = col

    # Rim & straight edge thickness strips also hazard-striped!
    is_ac = (part == MAT_ACCENT)
    if np.any(is_ac):
      st = ((np.floor((P[is_ac, 1] + P[is_ac, 2]) * 1.45).astype(int)) & 1) == 0
      rgb[is_ac] = np.where(st[:, None], np.array([0.98, 0.78, 0.10]), np.array([0.14, 0.14, 0.16]))

    rgb[part == MAT_LAMP_H] = np.array([1.0, 0.72, 0.12])
    shine[part == MAT_LAMP_H] = 31
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("shutter", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=7.75, height=0.0)


# ---------------------------------------------------------------------------
# 5. ICICLE (FIG_ICICLE, <= 40 tris) & ICE RUBBLE (FIG_ICE_RUBBLE, <= 50 tris)
# ---------------------------------------------------------------------------

def _add_ice_spike(m, cx, cy, z_root, rx, ry, length, sides=4, part=MAT_GLOW, importance=2.2):
  """Append a downward-pointing crystalline icicle spire from z = z_root down to z_root - length."""
  r0 = []
  r1 = []
  z_mid = z_root - length * 0.42
  for k in range(sides):
    a = 2.0 * math.pi * k / sides + 0.3
    r0.append(m.add_vert((cx + math.cos(a) * rx, cy + math.sin(a) * ry, z_root), bone="body"))
    r1.append(m.add_vert((cx + math.cos(a) * rx * 0.52, cy + math.sin(a) * ry * 0.52, z_mid), bone="body"))
  tip = m.add_vert((cx, cy, z_root - length), bone="body")
  for k in range(sides):
    k2 = (k + 1) % sides
    # Clockwise seen from outside (-z is down, so looking from outside: top-right -> bottom-right -> bottom-left -> top-left)
    m.add_quad(r0[k], r0[k2], r1[k2], r1[k], part=part, flags=TRI_SHINY | TRI_BOTH, importance=importance)
    m.add_tri(r1[k], r1[k2], tip, part=part, flags=TRI_SHINY | TRI_BOTH, importance=importance)


def build_icicle():
  """Construct `icicle`: 6 m long, 1.6 m root, origin at root, hanging -z, 3 fused luminous spikes (<= 40 tris)."""
  sk = _static_sk()
  m = Mesh()
  # Main central spire (5-sided = 15 tris, length 6.0 m, radius ~0.52 m)
  # + two fused sister spikes (4-sided = 12 tris each -> 39 tris <= 40!), spanning 1.6 m across at root!
  _add_ice_spike(m,  0.00,  0.00, 0.0, 0.54, 0.54, 6.00, sides=5, part=MAT_GLOW, importance=2.6)
  _add_ice_spike(m,  0.34,  0.42, 0.0, 0.38, 0.36, 4.15, sides=4, part=MAT_GLOW, importance=2.0)
  _add_ice_spike(m, -0.32, -0.44, 0.0, 0.36, 0.34, 3.25, sides=4, part=MAT_GLOW, importance=1.8)

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=1.4, octaves=2, seed=347)
    # Blue-white glassy glacier ice, luminous glowing crystalline core toward the tips!
    t = np.clip(-P[:, 2] / 6.0, 0.0, 1.0)
    deep_ice = np.array([0.42, 0.78, 1.00])
    pure_tip = np.array([0.92, 0.98, 1.00])
    col = deep_ice[None, :] * (1.0 - t[:, None]) + pure_tip[None, :] * t[:, None]
    # Crisp bright icy specular facet veins!
    facet = np.clip(N[:, 0] * 0.4 + N[:, 1] * 0.4 + 0.5 + 0.25 * n1, 0.65, 1.15)
    rgb = np.clip(col * facet[:, None], 0.0, 1.0)
    # Luminous interior glow (`shine = 20..28`) so it shines inside the Ice Tunnel!
    shine = np.where(t > 0.32, 24, 16).astype(np.uint8)
    return rgb, shine, opaque, is_paint

  return Figure("icicle", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                skin_size=64, radius=0.85, height=0.0)


def build_ice_rubble():
  """Construct `ice_rubble`: shattered fallen icicle shards, 3.5 m across, 1.2 m high, origin on ground (<= 50 tris)."""
  sk = _static_sk()
  m = Mesh()

  # Cluster of 5 jagged broken ice chunks/shards spanning 3.5 m across (radius ~1.75 m) and 1.2 m tall!
  # Use 4-sided crystal pyramids/prisms (8 tris each x 5 = 40 tris + 6-tri low frost mound = 46 tris <= 50!).
  def shard(cx, cy, cz, rx, ry, h, tilt_x=0.0, tilt_y=0.0):
    b = []
    for k in range(4):
      a = 2.0 * math.pi * k / 4.0 + 0.4
      b.append(m.add_vert((cx + math.cos(a) * rx, cy + math.sin(a) * ry, cz), bone="body"))
    tip = m.add_vert((cx + tilt_x, cy + tilt_y, cz + h), bone="body")
    for k in range(4):
      k2 = (k + 1) % 4
      m.add_tri(b[k], tip, b[k2], part=MAT_GLOW, flags=TRI_SHINY | TRI_BOTH, importance=2.2)
    m.add_quad(b[0], b[1], b[2], b[3], part=MAT_LOWER, flags=TRI_BOTH, importance=0.8)

  # Central broken main spire butt (tallest: 1.20 m) + 4 splayed shattered crystalline shards across 3.5 m!
  shard( 0.05,  0.00, 0.0, 0.85, 0.76, 1.20,  0.18, -0.10)
  shard( 0.95,  0.55, 0.0, 0.72, 0.52, 0.78,  0.55,  0.28)
  shard(-0.98,  0.48, 0.0, 0.68, 0.56, 0.86, -0.48,  0.22)
  shard(-0.55, -0.95, 0.0, 0.74, 0.58, 0.70, -0.25, -0.45)
  shard( 0.78, -0.78, 0.0, 0.66, 0.54, 0.62,  0.45, -0.35)
  # Low shattered snow-ice scatter plate at ground level (6 tris -> total 36 tris <= 50!).
  ring = []
  for k in range(6):
    a = 2.0 * math.pi * k / 6.0
    ring.append(m.add_vert((math.cos(a) * 1.75, math.sin(a) * 1.75, 0.04), bone="body"))
  ctr = m.add_vert((0.0, 0.0, 0.24), bone="body")
  for k in range(6):
    k2 = (k + 1) % 6
    m.add_tri(ctr, ring[k], ring[k2], part=MAT_LOWER, flags=TRI_BOTH, importance=1.2)

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=2.2, octaves=2, seed=353)
    is_g = (part == MAT_GLOW)
    if np.any(is_g):
      t = np.clip(P[is_g, 2] / 1.15, 0.0, 1.0)
      col = np.array([0.46, 0.82, 1.00])[None, :] * (1.0 - t[:, None]) + np.array([0.94, 0.99, 1.00])[None, :] * t[:, None]
      rgb[is_g] = np.clip(col * (0.90 + 0.18 * n1[is_g, None]), 0.0, 1.0)
      shine[is_g] = np.where(t > 0.30, 24, 16)
    is_l = (part == MAT_LOWER)
    if np.any(is_l):
      rgb[is_l] = np.array([0.78, 0.92, 1.00]) * (0.90 + 0.16 * n1[is_l, None])
      shine[is_l] = 16
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("ice_rubble", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                skin_size=64, radius=1.78, height=1.22)


# ---------------------------------------------------------------------------
# 6. SAILING BOAT (FIG_SAIL): 9 m x 2.8 m, 11 m mast, 8 deg heel, 34t near / 8t far
# ---------------------------------------------------------------------------

def build_sail():
  """Construct `sail`: 9 m daylight yacht with 11 m mast, 8 deg heel, repaintable sail panel (34t near / 8t far)."""
  sk = _static_sk()
  m = Mesh()

  # Heel all geometry 8 deg to starboard around the waterline X-axis (y' = y cos - z sin, z' = y sin + z cos;
  # rolling starboard tilts +z masthead toward -y, so pass angle = +8 deg in (z -> -y) sense).
  heel = math.radians(8.0)
  ch, sh = math.cos(heel), math.sin(heel)

  def H(x, y, z):
    return (x, y * ch - z * sh, y * sh + z * ch)

  def add_v(x, y, z):
    return m.add_vert(H(x, y, z), bone="body")

  # ---- NEAR VERSION (`vis="near"`, default ON): 34 triangles (<= 36) ----
  # Pointed yacht hull: waterline z=0.0, sheer z=1.00 (1.12 at bow), x in [-4.50..+4.50], beam ±1.40 m.
  wb = add_v( 4.15,  0.00, 0.00)  # waterline bow
  wl = add_v(-0.10,  1.18, 0.00)  # waterline port mid
  wr = add_v(-0.10, -1.18, 0.00)  # waterline stbd mid
  wtl = add_v(-4.35,  0.82, 0.00) # waterline port transom
  wtr = add_v(-4.35, -0.82, 0.00) # waterline stbd transom

  sb = add_v( 4.50,  0.00, 1.12)  # sheer bow tip
  sl = add_v(-0.10,  1.40, 1.00)  # sheer port mid
  sr = add_v(-0.10, -1.40, 1.00)  # sheer stbd mid
  stl = add_v(-4.50,  0.96, 0.96) # sheer port transom
  str_ = add_v(-4.50, -0.96, 0.96)# sheer stbd transom

  # Hull port & starboard sides (4 quads = 8 tris) + stern transom (2 tris) = 10 tris.
  m.add_quad(wb, sb, sl, wl, part=MAT_LOWER, flags=TRI_SHINY | TRI_BOTH, vis="near", importance=2.2)
  m.add_quad(wl, sl, stl, wtl, part=MAT_LOWER, flags=TRI_SHINY | TRI_BOTH, vis="near", importance=2.2)
  m.add_quad(wb, wr, sr, sb, part=MAT_LOWER, flags=TRI_SHINY | TRI_BOTH, vis="near", importance=2.2)
  m.add_quad(wr, wtr, str_, sr, part=MAT_LOWER, flags=TRI_SHINY | TRI_BOTH, vis="near", importance=2.2)
  m.add_quad(wtl, stl, str_, wtr, part=MAT_LOWER, flags=TRI_SHINY | TRI_BOTH, vis="near", importance=1.2)
  # Teak deck (3 tris: foredeck triangle + aft deck quad).
  m.add_tri(sb, sr, sl, part=MAT_ROOF, flags=TRI_BOTH, vis="near", importance=1.4)
  m.add_quad(sl, sr, str_, stl, part=MAT_ROOF, flags=TRI_BOTH, vis="near", importance=1.6)
  # Sleek low white cabin coachroof in the midship (open-bottom 5-face ridge = 7 tris -> 20 tris for hull+cabin!).
  cfl = add_v( 1.50,  0.62, 1.00); cfr = add_v( 1.50, -0.62, 1.00)
  cal = add_v(-1.45,  0.76, 0.98); car = add_v(-1.45, -0.76, 0.98)
  ctl = add_v( 0.85,  0.48, 1.48); ctr = add_v( 0.85, -0.48, 1.48)
  cbl = add_v(-1.30,  0.60, 1.44); cbr = add_v(-1.30, -0.60, 1.44)
  m.add_quad(cfl, cfr, ctr, ctl, part=MAT_DARK, flags=TRI_SHINY, vis="near", importance=1.0)  # front cabin glass
  m.add_quad(ctl, ctr, cbr, cbl, part=MAT_LOWER, flags=TRI_SHINY, vis="near", importance=1.0) # cabin roof
  m.add_quad(cfl, ctl, cbl, cal, part=MAT_LOWER, flags=TRI_SHINY, vis="near", importance=0.9) # port side
  m.add_quad(cfr, car, cbr, ctr, part=MAT_LOWER, flags=TRI_SHINY, vis="near", importance=0.9) # stbd side
  # (8 tris for cabin -> 21 tris total for hull+deck+cabin!)

  # Slim aluminium mast (z = 1.00..11.00 at x = 0.55, 2 crossed strips = 4 tris) + horizontal boom (2 tris) = 6 tris.
  mx = 0.55
  m0 = add_v(mx - 0.08, 0.0, 1.00); m1 = add_v(mx + 0.08, 0.0, 1.00)
  m2 = add_v(mx + 0.04, 0.0, 11.00); m3 = add_v(mx - 0.04, 0.0, 11.00)
  m.add_quad(m0, m1, m2, m3, part=MAT_ACCENT, flags=TRI_BOTH, vis="near", importance=0.8)
  mb0 = add_v(mx, -0.07, 1.00); mb1 = add_v(mx, 0.07, 1.00)
  mb2 = add_v(mx,  0.03, 11.00); mb3 = add_v(mx, -0.03, 11.00)
  m.add_quad(mb0, mb1, mb2, mb3, part=MAT_ACCENT, flags=TRI_BOTH, vis="near", importance=0.8)
  bo0 = add_v(mx, 0.0, 1.98); bo1 = add_v(-3.85, -0.26, 1.92)
  bo2 = add_v(-3.85, -0.26, 2.12); bo3 = add_v(mx, 0.0, 2.16)
  m.add_quad(bo0, bo1, bo2, bo3, part=MAT_ACCENT, flags=TRI_BOTH, vis="near", importance=0.7)

  # Large softly bellied mainsail (4 tris, TRI_BOTH, billowing gently leeward toward -y!).
  ms_head = add_v(mx - 0.06,  0.00, 10.90)
  ms_mid_l = add_v(mx - 0.06, -0.18, 5.80)
  ms_mid_r = add_v(-2.05,     -0.58, 5.55)
  ms_tack = add_v(mx - 0.06,  0.00, 2.12)
  ms_clew = add_v(-3.85,     -0.28, 2.08)
  m.add_tri(ms_head, ms_mid_r, ms_mid_l, part=MAT_WINDOW, flags=TRI_BOTH, vis="near", importance=3.4)
  m.add_quad(ms_mid_l, ms_mid_r, ms_clew, ms_tack, part=MAT_WINDOW, flags=TRI_BOTH, vis="near", importance=4.0)

  # Swept triangular jib sail ahead of mast (3 tris, TRI_BOTH, gentle leeward camber!).
  jb_head = add_v(mx + 0.06,  0.00, 10.15)
  jb_mid_f = add_v(2.62,     -0.16, 5.30)
  jb_mid_a = add_v(0.68,     -0.46, 5.20)
  jb_tack = add_v(4.42,       0.00, 1.15)
  jb_clew = add_v(0.74,      -0.36, 2.05)
  m.add_tri(jb_head, jb_mid_a, jb_mid_f, part=MAT_WINDOW, flags=TRI_BOTH, vis="near", importance=2.4)
  m.add_quad(jb_mid_f, jb_mid_a, jb_clew, jb_tack, part=MAT_WINDOW, flags=TRI_BOTH, vis="near", importance=2.8)
  # Near total: 10 + 3 + 8 + 6 + 3 + 3 = 33 triangles (<= 36)!

  # ---- FAR VERSION (`vis="far"`, default OFF): EXACTLY 8 TRIANGLES ----
  # 4-tri sleek hull (port flank, stbd flank, deck, transom) + 1-tri mast + 2-tri mainsail + 1-tri jib = 8 tris!
  fb = add_v( 4.50,  0.00, 0.96)
  fl = add_v(-4.40,  1.25, 0.96)
  fr = add_v(-4.40, -1.25, 0.96)
  fk = add_v(-1.00,  0.00, 0.00)
  m.add_tri(fb, fr, fl, part=MAT_ROOF, flags=TRI_BOTH, vis="far", importance=1.2)
  m.add_tri(fb, fl, fk, part=MAT_LOWER, flags=TRI_BOTH, vis="far", importance=1.6)
  m.add_tri(fb, fk, fr, part=MAT_LOWER, flags=TRI_BOTH, vis="far", importance=1.6)
  m.add_tri(fl, fr, fk, part=MAT_LOWER, flags=TRI_BOTH, vis="far", importance=1.0)
  # 1-tri mast spine
  fm0 = add_v(mx + 0.09, 0.0, 1.00); fm1 = add_v(mx - 0.09, 0.0, 1.00); fm2 = add_v(mx, 0.0, 11.00)
  m.add_tri(fm0, fm1, fm2, part=MAT_ACCENT, flags=TRI_BOTH, vis="far", importance=0.6)
  # 2-tri mainsail (split horizontally at mid-sail for clean camber & crisp coloured band)
  fms0 = add_v(mx - 0.06, 0.00, 10.90)
  fms1 = add_v(mx - 0.06, 0.00, 2.08)
  fms2 = add_v(-3.85,    -0.28, 2.08)
  fms3 = add_v(-2.05,    -0.44, 5.80)
  m.add_tri(fms0, fms3, fms1, part=MAT_WINDOW, flags=TRI_BOTH, vis="far", importance=2.8)
  m.add_tri(fms1, fms3, fms2, part=MAT_WINDOW, flags=TRI_BOTH, vis="far", importance=2.8)
  # 1-tri jib
  fjb0 = add_v(mx + 0.06, 0.00, 10.15)
  fjb1 = add_v(4.42,      0.00, 1.15)
  fjb2 = add_v(0.74,     -0.34, 2.05)
  m.add_tri(fjb0, fjb2, fjb1, part=MAT_WINDOW, flags=TRI_BOTH, vis="far", importance=2.2)

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    # Crisp white yacht hull with bold repaintable cove stripe + dark navy boot-top waterline!
    is_l = (part == MAT_LOWER)
    if np.any(is_l):
      z = P[is_l, 2]
      waterline = z < 0.22
      stripe = (z >= 0.62) & (z <= 0.84)
      col = np.tile(np.array([0.96, 0.96, 0.95]), (int(is_l.sum()), 1))
      col[waterline] = np.array([0.14, 0.22, 0.36])
      col[stripe] = np.array([0.92, 0.22, 0.18])
      rgb[is_l] = col
      idx_l = np.where(is_l)[0]
      is_paint[idx_l[stripe]] = True

    # White sails with ONE BOLD COLOURED PANEL across the mainsail (z in [4.2 .. 7.1]) -> repaintable via `paint`!
    is_w = (part == MAT_WINDOW)
    if np.any(is_w):
      x, z = P[is_w, 0], P[is_w, 2]
      # Bold diagonal/horizontal regatta band across mainsail (x < 0.58, z in [4.3 .. 7.2]) + crisp foot stripe on jib!
      main_band = (x < 0.58) & (z > 4.30) & (z < 7.20)
      jib_band = (x >= 0.58) & (z > 3.20) & (z < 4.50)
      coloured = main_band | jib_band
      col = np.tile(np.array([0.97, 0.97, 0.95]), (int(is_w.sum()), 1))
      col[coloured] = np.array([0.94, 0.22, 0.16])
      rgb[is_w] = col
      idx_w = np.where(is_w)[0]
      is_paint[idx_w[coloured]] = True

    # Warm varnished teak deck, dark tinted cabin window, silver-aluminium mast/boom.
    rgb[part == MAT_ROOF] = np.array([0.74, 0.54, 0.32])
    rgb[part == MAT_DARK] = np.array([0.16, 0.28, 0.42])
    rgb[part == MAT_ACCENT] = np.array([0.78, 0.80, 0.84])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  parts = [
      PartDef("near", default_on=True),
      PartDef("far", default_on=False),
  ]
  return Figure("sail", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                parts=parts, skin_size=128, radius=4.65, height=11.0)

