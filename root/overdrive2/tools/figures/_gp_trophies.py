"""Grand Prix cup trophies (Lamp, Neon, Snow, Midnight) and three-stepped winners' podium.

All five figures are strictly <= 150 triangles. The four trophies expose a contiguous
repaintable `is_paint=True` metallic body so FigureDraw.paint renders them cleanly in
gold (e.g. 0x2BF), silver (0xCCD), or bronze (0x36A) over an unpainted dark wood plinth.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_ROOF, LAMP_HEAD,
    box, wedge, rod, revolve, quad_strip,
    fbm3,
)

MAT_METAL = 40
MAT_PLINTH = 41
MAT_GLOW = 42
MAT_TRIM = 43
MAT_STEP1 = 44
MAT_STEP2 = 45
MAT_STEP3 = 46


def _sk():
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  return sk


def _add_plinth(m):
  """Add a two-tier dark walnut/ebony trophy plinth from z = 0.00 to z = 0.34 (24 tris)."""
  m.merge(wedge((0.0, 0.0, 0.09), (0.62, 0.62, 0.18), top_scale=(0.88, 0.88),
                bone="body", part=MAT_PLINTH, flags=TRI_SHINY, importance=1.4))
  m.merge(wedge((0.0, 0.0, 0.25), (0.48, 0.48, 0.16), top_scale=(0.84, 0.84),
                bone="body", part=MAT_PLINTH, flags=TRI_SHINY, importance=1.4))


def _trophy_paint_fn(glow_rgb=(1.0, 0.94, 0.72), seed=201):
  """Return a paint_fn with repaintable metallic gold body (`is_paint=True`) and dark plinth."""
  gcol = np.asarray(glow_rgb, dtype=np.float64)

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    n1 = fbm3(P, scale=6.0, octaves=2, seed=seed)
    # Repaintable metallic trophy body (default championship gold; shine=0 so is_paint slice is active, TRI_SHINY gives specular!).
    is_m = (part == MAT_METAL)
    if np.any(is_m):
      grad = 0.78 + 0.22 * np.clip(N[is_m, 2] * 0.5 + 0.5, 0.0, 1.0) + 0.08 * n1[is_m]
      rgb[is_m] = np.array([0.98, 0.82, 0.24])[None, :] * grad[:, None]
      shine[is_m] = 0
      is_paint[is_m] = True

    # Dark ebony/walnut plinth with small bright front & back engraving plaque!
    is_p = (part == MAT_PLINTH)
    if np.any(is_p):
      plaque = (np.abs(N[is_p, 0]) > 0.6) & (np.abs(P[is_p, 1]) < 0.16) & (P[is_p, 2] > 0.18) & (P[is_p, 2] < 0.30)
      rgb[is_p] = np.where(plaque[:, None], np.array([0.94, 0.84, 0.46]), np.array([0.16, 0.11, 0.09]))
      shine[is_p] = np.where(plaque, 24, 10)

    # Luminous accent core (lamp lens / neon tube / ice crystal core / crescent star).
    is_g = (part == MAT_GLOW)
    if np.any(is_g):
      rgb[is_g] = gcol
      shine[is_g] = 31

    rgb[part == MAT_TRIM] = np.array([0.24, 0.24, 0.28])
    shine[part == MAT_TRIM] = 16
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return paint


def build_trophy_lamp():
  """Construct `trophy_lamp`: Lamp Cup — vintage round headlamp chalice on pedestal (<= 150 tris)."""
  sk = _sk()
  m = Mesh()
  _add_plinth(m)  # 24 tris

  # Fluted goblet pedestal stem (revolve 6 sides, 4 profile pts -> 36 tris).
  stem_prof = [(0.18, 0.33), (0.09, 0.50), (0.08, 0.72), (0.20, 0.82)]
  m.merge(revolve(stem_prof, sides=6,
                  bone="body", part=MAT_METAL, flags=TRI_SHINY, importance=1.8))

  # Sculpted classic round vintage headlamp bucket perched atop the stem (facing +x & -x, 6-sided drum = 36 tris).
  cx, cy, cz = 0.0, 0.0, 1.18
  r_bezel, r_back, half_d = 0.36, 0.24, 0.18
  pts_f, pts_b = [], []
  for k in range(7):
    a = 2.0 * math.pi * (k % 6) / 6.0
    pts_f.append((cx + half_d, cy + math.cos(a) * r_bezel, cz + math.sin(a) * r_bezel))
    pts_b.append((cx - half_d, cy + math.cos(a) * r_back,  cz + math.sin(a) * r_back))
  m.merge(quad_strip(pts_b, pts_f, bone="body", part=MAT_METAL, flags=TRI_SHINY, importance=2.4))
  # Back metallic dome cap (6 tris) + glowing fluted crystal front lens (6 tris)!
  b_hub = m.add_vert((cx - half_d - 0.12, cy, cz), bone="body")
  f_hub = m.add_vert((cx + half_d + 0.06, cy, cz), bone="body")
  v_b = [m.add_vert(p, bone="body") for p in pts_b[:6]]
  v_f = [m.add_vert(p, bone="body") for p in pts_f[:6]]
  for k in range(6):
    k2 = (k + 1) % 6
    m.add_tri(b_hub, v_b[k2], v_b[k], part=MAT_METAL, flags=TRI_SHINY, importance=1.6)
    m.add_tri(f_hub, v_f[k], v_f[k2], part=MAT_GLOW, flags=TRI_SHINY, lamp="lens", importance=2.6)

  # Twin swept chalice wing handles flanking the headlamp (2 x 8 = 16 tris -> total ~118 tris <= 150!).
  for sgn in (1.0, -1.0):
    ho = [(0.0, sgn * 0.20, 0.78), (0.0, sgn * 0.54, 0.96), (0.0, sgn * 0.54, 1.30), (0.0, sgn * 0.34, 1.40)]
    hi = [(0.0, sgn * 0.16, 0.84), (0.0, sgn * 0.44, 0.98), (0.0, sgn * 0.44, 1.24), (0.0, sgn * 0.30, 1.32)]
    m.merge(quad_strip(ho, hi, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=1.6))

  tags = [TagDef("lens", "body", (cx + half_d + 0.08, cy, cz), (1, 0, 0))]
  lamps = [LampDef("lens", (1.0, 0.94, 0.70), 0.36, LAMP_HEAD)]
  return Figure("trophy_lamp", m, sk, _trophy_paint_fn((1.0, 0.96, 0.78), seed=201),
                [AnimDef("stand", [{}], ticks=8)], tags=tags, lamps=lamps,
                skin_size=128, radius=0.62, height=1.56)


def build_trophy_neon():
  """Construct `trophy_neon`: Neon Cup — Art-Deco swept neon-tube arch ribbon on plinth (<= 150 tris)."""
  sk = _sk()
  m = Mesh()
  _add_plinth(m)  # 24 tris

  # Twin sculpted metallic outer Deco arch frame sweeping up and over (10 segments -> 40 tris).
  n_seg = 10
  outer_f, inner_f, outer_b, inner_b = [], [], [], []
  for i in range(n_seg + 1):
    t = i / n_seg  # 0..1 around tall horseshoe arch
    ang = math.pi * (1.12 - 1.24 * t)  # left base -> top -> right base
    r_out, r_in = 0.48, 0.35
    cy = math.cos(ang)
    cz = math.sin(ang)
    # Elongate vertically into a proud monumental arch.
    yo, zo = cy * r_out, 0.92 + cz * 0.64
    yi, zi = cy * r_in,  0.92 + cz * 0.50
    zo = max(zo, 0.33)
    zi = max(zi, 0.33)
    outer_f.append((0.08, yo, zo))
    inner_f.append((0.08, yi, zi))
    outer_b.append((-0.08, yo, zo))
    inner_b.append((-0.08, yi, zi))
  m.merge(quad_strip(outer_f, inner_f, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=2.4))
  m.merge(quad_strip(inner_b, outer_b, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=2.4))
  m.merge(quad_strip(outer_b, outer_f, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=1.8))

  # Inner glowing neon tube loop nestled cleanly inside the metallic arch (8 segments = 32 tris -> total ~116 tris <= 150!).
  n_in = 8
  g_out, g_in = [], []
  for i in range(n_in + 1):
    t = i / n_in
    ang = math.pi * (1.08 - 1.16 * t)
    cy, cz = math.cos(ang), math.sin(ang)
    g_out.append((0.0, cy * 0.28, max(0.35, 0.92 + cz * 0.42)))
    g_in.append((0.0,  cy * 0.18, max(0.35, 0.92 + cz * 0.30)))
  m.merge(quad_strip(g_out, g_in, bone="body", part=MAT_GLOW, flags=TRI_BOTH | TRI_SHINY, lamp="tube", importance=2.8))
  # Central vertical metallic finial spike inside the neon arch (12 tris).
  m.merge(wedge((0.0, 0.0, 0.68), (0.14, 0.14, 0.70), top_scale=(0.35, 0.35),
                bone="body", part=MAT_METAL, flags=TRI_SHINY, importance=1.8))

  tags = [TagDef("tube", "body", (0.0, 0.0, 1.12), (1, 0, 0))]
  lamps = [LampDef("tube", (0.30, 0.92, 1.0), 0.40, LAMP_ROOF)]
  return Figure("trophy_neon", m, sk, _trophy_paint_fn((0.36, 0.96, 1.0), seed=207),
                [AnimDef("stand", [{}], ticks=8)], tags=tags, lamps=lamps,
                skin_size=128, radius=0.58, height=1.58)


def build_trophy_snow():
  """Construct `trophy_snow`: Snow Cup — faceted six-pointed snow crystal on pedestal (<= 150 tris)."""
  sk = _sk()
  m = Mesh()
  _add_plinth(m)  # 24 tris

  # Tapered fluted pedestal column (12 tris).
  m.merge(wedge((0.0, 0.0, 0.56), (0.22, 0.22, 0.48), top_scale=(0.55, 0.55),
                bone="body", part=MAT_METAL, flags=TRI_SHINY, importance=1.6))

  # Six-pointed faceted snow crystal centered at (0, 0, 1.14) in the YZ plane (3 intersecting faceted blades = 36 tris + 6 side chevrons = 48 tris!).
  cz = 1.14
  for k in range(3):
    ang = k * 60.0
    m.merge(wedge((0.0, 0.0, cz), (0.12, 0.14, 0.96), top_scale=(0.95, 0.95),
                  rot=(ang, 0.0, 0.0), bone="body", part=MAT_METAL, flags=TRI_SHINY, importance=2.4))
  # Glowing frosty ice-blue hexagonal jewel heart at the center of the crystal (12 tris)!
  m.merge(wedge((0.0, 0.0, cz), (0.22, 0.26, 0.26), top_scale=(0.92, 0.92),
                rot=(45.0, 0.0, 0.0), bone="body", part=MAT_GLOW, flags=TRI_SHINY, importance=2.6))
  # Six little angled crystalline frost tips (6 x 4 = 24 tris -> total ~108 tris <= 150!).
  for k in range(6):
    a = math.radians(k * 60.0 + 30.0)
    sy, sz = math.sin(a), math.cos(a)
    r0, r1 = 0.28, 0.46
    py, pz = -sz * 0.09, sy * 0.09
    p0 = [(0.0, sy * r0 + py, cz + sz * r0 + pz), (0.0, sy * r1, cz + sz * r1)]
    p1 = [(0.0, sy * r0 - py, cz + sz * r0 - pz), (0.0, sy * r1, cz + sz * r1)]
    m.merge(quad_strip(p0, p1, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=1.6))

  return Figure("trophy_snow", m, sk, _trophy_paint_fn((0.72, 0.94, 1.0), seed=213),
                [AnimDef("stand", [{}], ticks=8)],
                skin_size=128, radius=0.58, height=1.64)


def build_trophy_moon():
  """Construct `trophy_moon`: Midnight Cup — sculpted crescent moon cradling a star on pedestal (<= 150 tris)."""
  sk = _sk()
  m = Mesh()
  _add_plinth(m)  # 24 tris

  # Tall slender sculpted chalice stem (12 tris).
  m.merge(wedge((0.0, 0.0, 0.56), (0.20, 0.20, 0.46), top_scale=(0.52, 0.52),
                bone="body", part=MAT_METAL, flags=TRI_SHINY, importance=1.6))

  # Sculpted thick crescent moon in the YZ plane centered at (0, 0, 1.14) (8 segments x 4 faces = 64 tris).
  n_seg = 8
  cz = 1.14
  of, inf, ob, inb = [], [], [], []
  for i in range(n_seg + 1):
    # Sweep from top horn (+55 deg) around left belly (+180 deg) to bottom horn (+305 deg)!
    a = math.radians(52.0 + 256.0 * (i / n_seg))
    # Outer circle centered at (0, cz) radius 0.48; inner arc shifted right by +0.18, radius 0.38!
    yo, zo = math.cos(a) * 0.48, cz + math.sin(a) * 0.48
    # Blend inner point smoothly so horns pinch to sharp elegant crescent points!
    belly = math.sin(math.pi * (i / n_seg))
    yi = yo + 0.22 * belly
    zi = zo * (1.0 - 0.16 * belly) + cz * (0.16 * belly)
    th = 0.09 * (0.25 + 0.75 * belly)
    of.append((th, yo, zo))
    inf.append((th, yi, zi))
    ob.append((-th, yo, zo))
    inb.append((-th, yi, zi))
  m.merge(quad_strip(of, inf, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=2.6))
  m.merge(quad_strip(inb, ob, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=2.6))
  m.merge(quad_strip(ob, of, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=2.0))
  m.merge(quad_strip(inf, inb, bone="body", part=MAT_METAL, flags=TRI_BOTH | TRI_SHINY, importance=1.6))

  # Gleaming small 4-pointed star nestled in the hollow of the crescent (+y = +0.20, z = 1.18, 12 tris -> total ~112 tris <= 150!).
  m.merge(wedge((0.0, 0.22, 1.18), (0.10, 0.24, 0.24), top_scale=(0.95, 0.95),
                rot=(45.0, 0.0, 0.0), bone="body", part=MAT_GLOW, flags=TRI_SHINY, lamp="star", importance=2.4))

  tags = [TagDef("star", "body", (0.0, 0.22, 1.18), (1, 0, 0))]
  lamps = [LampDef("star", (1.0, 0.96, 0.80), 0.34, LAMP_ROOF)]
  return Figure("trophy_moon", m, sk, _trophy_paint_fn((1.0, 0.96, 0.82), seed=219),
                [AnimDef("stand", [{}], ticks=8)], tags=tags, lamps=lamps,
                skin_size=128, radius=0.58, height=1.64)


def build_podium():
  """Construct `podium`: 3-stepped Grand Prix winners' podium sized for full cars (<= 150 tris).

  Car deck centers (facing +x):
    - 1st place (center): (0.0,  0.00, 1.20)
    - 2nd place (+y left): (0.0, +2.90, 0.78)
    - 3rd place (-y right): (0.0, -2.90, 0.44)
  """
  sk = _sk()
  m = Mesh()

  # Wide dark ceremonial base apron (12 tris).
  m.merge(box((0.0, 0.0, 0.07), (5.60, 9.20, 0.14), bone="body", part=MAT_PLINTH, importance=1.2))
  # Three sturdy car-sized podium bays (3 x 12 = 36 tris):
  # 1st center: y in [-1.50..+1.50], z in [0.14..1.20]
  # 2nd left:   y in [+1.50..+4.30], z in [0.14..0.78]
  # 3rd right:  y in [-4.30..-1.50], z in [0.14..0.44]
  m.merge(box((0.0,  0.00, 0.67), (5.20, 3.00, 1.06), bone="body", part=MAT_STEP1, flags=TRI_SHINY, importance=3.0))
  m.merge(box((0.0,  2.90, 0.46), (5.20, 2.80, 0.64), bone="body", part=MAT_STEP2, flags=TRI_SHINY, importance=2.6))
  m.merge(box((0.0, -2.90, 0.29), (5.20, 2.80, 0.30), bone="body", part=MAT_STEP3, flags=TRI_SHINY, importance=2.4))

  # Metallic gold/silver/bronze glowing edge lip strips along the front (+x) top edge of each step (3 x 12 = 36 tris).
  m.merge(box((2.58,  0.00, 1.17), (0.14, 3.04, 0.10), bone="body", part=MAT_METAL, flags=TRI_SHINY, importance=1.8))
  m.merge(box((2.58,  2.90, 0.75), (0.14, 2.84, 0.10), bone="body", part=MAT_GLOW,  flags=TRI_SHINY, importance=1.6))
  m.merge(box((2.58, -2.90, 0.41), (0.14, 2.84, 0.10), bone="body", part=MAT_TRIM,  flags=TRI_SHINY, importance=1.6))

  # Ceremonial chequered gantry backdrop arch standing behind the podium at x = -2.65 (3 boxes = 36 tris -> total 120 tris <= 150!).
  m.merge(box((-2.65,  4.20, 1.95), (0.36, 0.36, 3.80), bone="body", part=MAT_PLINTH, importance=1.2))
  m.merge(box((-2.65, -4.20, 1.95), (0.36, 0.36, 3.80), bone="body", part=MAT_PLINTH, importance=1.2))
  m.merge(box((-2.65,  0.00, 3.72), (0.38, 8.90, 0.56), bone="body", part=MAT_METAL, flags=TRI_SHINY, importance=2.4))

  tags = [
      TagDef("spot_1", "body", (0.0,  0.00, 1.20), (1, 0, 0)),
      TagDef("spot_2", "body", (0.0,  2.90, 0.78), (1, 0, 0)),
      TagDef("spot_3", "body", (0.0, -2.90, 0.44), (1, 0, 0)),
      TagDef("lamp_1", "body", (-2.42,  0.00, 3.44), (1, 0, -0.35)),
      TagDef("lamp_2", "body", (-2.42,  2.90, 3.44), (1, 0, -0.35)),
      TagDef("lamp_3", "body", (-2.42, -2.90, 3.44), (1, 0, -0.35)),
  ]
  lamps = [
      LampDef("lamp_1", (1.0, 0.88, 0.36), 0.50, LAMP_ROOF),
      LampDef("lamp_2", (0.86, 0.90, 1.0), 0.42, LAMP_ROOF),
      LampDef("lamp_3", (1.0, 0.58, 0.28), 0.40, LAMP_ROOF),
  ]

  def _digit_mask(y_rel, z_rel, digit):
    """Crisp blocky numeral mask in local [-0.55..+0.55] x [-0.40..+0.40] coordinates."""
    if digit == 1:
      stem = (np.abs(y_rel) < 0.11) & (np.abs(z_rel) < 0.34)
      serif = (y_rel > 0.0) & (y_rel < 0.26) & (z_rel > 0.18) & (z_rel < 0.34)
      foot = (np.abs(y_rel) < 0.28) & (z_rel < -0.22) & (z_rel > -0.34)
      return stem | serif | foot
    if digit == 2:
      top = (np.abs(y_rel) < 0.28) & (z_rel > 0.15) & (z_rel < 0.25)
      mid = (np.abs(y_rel) < 0.28) & (np.abs(z_rel) < 0.05)
      bot = (np.abs(y_rel) < 0.28) & (z_rel < -0.15) & (z_rel > -0.25)
      # Front face (+x) viewed from +x: viewer's left is +y, viewer's right is -y!
      rt = (y_rel < -0.14) & (y_rel > -0.28) & (z_rel > 0.0) & (z_rel < 0.25)
      lt = (y_rel > 0.14) & (y_rel < 0.28) & (z_rel < 0.0) & (z_rel > -0.25)
      return top | mid | bot | rt | lt
    # digit == 3
    top = (np.abs(y_rel) < 0.24) & (z_rel > 0.07) & (z_rel < 0.13)
    mid = (np.abs(y_rel) < 0.22) & (np.abs(z_rel) < 0.035)
    bot = (np.abs(y_rel) < 0.24) & (z_rel < -0.07) & (z_rel > -0.13)
    rt = (y_rel < -0.12) & (y_rel > -0.24) & (np.abs(z_rel) < 0.13)
    return top | mid | bot | rt

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    rgb[part == MAT_PLINTH] = np.array([0.16, 0.17, 0.22])

    # Step 1 (1st place — rich royal midnight-navy block with gold top rim and crisp gold `1` on front!).
    is_s1 = (part == MAT_STEP1)
    if np.any(is_s1):
      p, n = P[is_s1], N[is_s1]
      front = n[:, 0] > 0.6
      top = n[:, 2] > 0.6
      d1 = front & _digit_mask(p[:, 1], p[:, 2] - 0.68, 1)
      col = np.tile(np.array([0.22, 0.25, 0.34]), (len(p), 1))
      col[top] = np.array([0.28, 0.30, 0.38])
      col[d1] = np.array([0.98, 0.84, 0.22])
      rgb[is_s1] = col
      shine[is_s1] = np.where(d1, 28, 10)

    # Step 2 (2nd place — slate block with crisp silver `2` on front!).
    is_s2 = (part == MAT_STEP2)
    if np.any(is_s2):
      p, n = P[is_s2], N[is_s2]
      front = n[:, 0] > 0.6
      top = n[:, 2] > 0.6
      d2 = front & _digit_mask(p[:, 1] - 2.90, p[:, 2] - 0.44, 2)
      col = np.tile(np.array([0.24, 0.27, 0.34]), (len(p), 1))
      col[top] = np.array([0.32, 0.34, 0.40])
      col[d2] = np.array([0.92, 0.94, 0.98])
      rgb[is_s2] = col
      shine[is_s2] = np.where(d2, 26, 8)

    # Step 3 (3rd place — dark slate block with warm bronze `3` on front!).
    is_s3 = (part == MAT_STEP3)
    if np.any(is_s3):
      p, n = P[is_s3], N[is_s3]
      front = n[:, 0] > 0.6
      top = n[:, 2] > 0.6
      d3 = front & _digit_mask(p[:, 1] + 2.90, p[:, 2] - 0.29, 3)
      col = np.tile(np.array([0.22, 0.24, 0.30]), (len(p), 1))
      col[top] = np.array([0.30, 0.30, 0.34])
      col[d3] = np.array([0.92, 0.56, 0.26])
      rgb[is_s3] = col
      shine[is_s3] = np.where(d3, 24, 8)

    # Gold trim lip + chequered banner crossbeam at top of backdrop!
    is_m = (part == MAT_METAL)
    if np.any(is_m):
      p = P[is_m]
      banner = p[:, 2] > 2.5
      chk = ((np.floor(p[:, 1] * 2.5).astype(int) + np.floor(p[:, 2] * 3.5).astype(int)) & 1) == 0
      col = np.tile(np.array([0.98, 0.82, 0.20]), (len(p), 1))
      col[banner & chk] = np.array([0.96, 0.96, 0.94])
      col[banner & (~chk)] = np.array([0.14, 0.14, 0.18])
      rgb[is_m] = col
      shine[is_m] = np.where(banner, 14, 28)

    rgb[part == MAT_GLOW] = np.array([0.88, 0.90, 0.96])   # silver lip
    shine[part == MAT_GLOW] = 26
    rgb[part == MAT_TRIM] = np.array([0.86, 0.50, 0.22])   # bronze lip
    shine[part == MAT_TRIM] = 24
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("podium", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=5.40, height=4.05)
