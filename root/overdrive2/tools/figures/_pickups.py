"""Roadside pickup figures for OVERDRIVE 2: tape, bulb, valve, tin, card.

Each pickup is 0.76-0.90 m tall (~50-66 triangles, 64x64 skin, single root bone) with
bold silhouettes and bright emissive/high-contrast shading so it reads unmistakably at
60 m/s as the game spins it slowly above the road. `tin` exposes a contiguous repaintable
paint slice (`is_paint=True`) so `FigureDraw.paint` tints the paint can dynamically.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY, LAMP_HEAD,
    box, wedge, rod, loft, quad_strip,
    fbm3,
)

# Local sculpt material IDs for pickups.
MP_MAIN = 1
MP_ACCENT = 2
MP_METAL = 3
MP_GLOW = 4
MP_DARK = 5
MP_STAMP = 6


def _simple_skel():
  """Return a single-root skeleton for a rotating pickup."""
  return Skeleton()


def _stand_anim():
  """Return a single static pose (the game rotates pickups continuously)."""
  return [AnimDef("stand", [{}], ticks=8, loop=False)]


def build_tape():
  """Construct `tape`: a bright cassette tape (~58 tris, 0.86 m tall)."""
  sk = _simple_skel()
  m = Mesh()

  # Main rectangular cassette body tilted slightly back so both faces catch overhead light.
  m.merge(box((0.0, 0.0, 0.50), (0.13, 0.90, 0.58), rot=(0.0, -7.0, 0.0),
              bone="root", part=MP_MAIN, flags=TRI_SHINY, importance=3.6))
  # Signature tapered bottom tape-head bridge.
  m.merge(wedge((0.02, 0.0, 0.21), (0.18, 0.62, 0.16), top_scale=(0.82, 0.84),
                rot=(0.0, -7.0, 0.0), bone="root", part=MP_DARK, importance=1.2))
  # Twin proud white-rimmed spool hubs protruding slightly through both faces (2 x 6-sided rods).
  for sy in (-0.21, 0.21):
    m.merge(rod((-0.085, sy, 0.49), (0.085, sy, 0.51), r0=0.105, r1=0.105, sides=6,
                cap_start=True, cap_end=True, bone="root", part=MP_GLOW, importance=1.6))

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)

    is_main = (part == MP_MAIN)
    if np.any(is_main):
      y = P[is_main, 1]
      z = P[is_main, 2]
      face = np.abs(N[is_main, 0]) > 0.5
      # Warm cream plastic cassette shell.
      col = np.tile(np.array([0.94, 0.90, 0.80]), (int(is_main.sum()), 1))
      sh = np.full(int(is_main.sum()), 16, dtype=np.uint8)
      # Bright coral-orange upper label band.
      lbl_top = face & (np.abs(y) < 0.39) & (z > 0.62) & (z < 0.74)
      col[lbl_top] = np.array([0.96, 0.42, 0.18])
      sh[lbl_top] = 20
      # Crisp white title stripe across upper label.
      title = face & (np.abs(y) < 0.34) & (z > 0.66) & (z < 0.71)
      col[title] = np.array([0.98, 0.96, 0.90])
      sh[title] = 24
      # Dark recessed central magnetic-tape window between the two spools.
      win = face & (np.abs(y) < 0.33) & (z > 0.39) & (z < 0.60)
      col[win] = np.array([0.14, 0.14, 0.18])
      sh[win] = 0
      # Dark oxide tape pack showing behind the middle window.
      pack = win & (np.abs(y) < 0.12) & (z > 0.44) & (z < 0.55)
      col[pack] = np.array([0.36, 0.24, 0.16])
      rgb[is_main] = col
      shine[is_main] = sh

    is_dark = (part == MP_DARK)
    rgb[is_dark] = np.array([0.18, 0.19, 0.23])

    is_glow = (part == MP_GLOW)
    if np.any(is_glow):
      # Crisp glowing white toothed reel hub with dark center spindle hole.
      dy = np.minimum(np.abs(P[is_glow, 1] - 0.21), np.abs(P[is_glow, 1] + 0.21))
      dz = P[is_glow, 2] - 0.50
      r = np.sqrt(dy * dy + dz * dz)
      hole = r < 0.048
      rgb[is_glow] = np.where(hole[:, None], np.array([0.10, 0.10, 0.13]), np.array([0.98, 0.96, 0.88]))
      shine[is_glow] = np.where(hole, 0, 28)

    return np.clip(rgb, 0.0, 1.0), shine, opaque

  return Figure("tape", m, sk, paint, _stand_anim(), skin_size=64, radius=0.48, height=0.86)


def build_bulb():
  """Construct `bulb`: a bright round headlamp unit with glowing lens and brass base (~62 tris, 0.86 m tall)."""
  sk = _simple_skel()
  m = Mesh()

  # Parabolic chrome reflector bowl facing +x (8-sided loft, 3 rings = 32 tris + rear cap 6 tris).
  cz = 0.50
  rings = [
      [(-0.28, math.cos(a) * 0.14, cz + math.sin(a) * 0.14) for a in (2 * math.pi * i / 8 for i in range(8))],
      [(-0.08, math.cos(a) * 0.30, cz + math.sin(a) * 0.30) for a in (2 * math.pi * i / 8 for i in range(8))],
      [(0.12, math.cos(a) * 0.36, cz + math.sin(a) * 0.36) for a in (2 * math.pi * i / 8 for i in range(8))],
  ]
  # Loft rings (outward normal points outward radially & rearward).
  m.merge(loft(rings, bone="root", part=MP_METAL, flags=TRI_SHINY, smooth=True,
               cap_start=True, cap_end=False, importance=1.6))

  # Domed warm-white glowing glass lens face on the front (+x, 8-sided dome = 16 tris).
  rim_ring = [(0.12, math.cos(a) * 0.34, cz + math.sin(a) * 0.34) for a in (2 * math.pi * i / 8 for i in range(8))]
  tip_ring = [(0.23, math.cos(a) * 0.14, cz + math.sin(a) * 0.14) for a in (2 * math.pi * i / 8 for i in range(8))]
  m.merge(loft([rim_ring, tip_ring], bone="root", part=MP_GLOW, flags=TRI_SHINY,
               smooth=True, cap_start=False, cap_end=True, importance=2.4))

  # Rear brass socket collar + twin copper contact pins (12 tris total -> 66 tris max, keep lean!).
  m.merge(box((-0.34, 0.0, cz), (0.14, 0.22, 0.22), bone="root", part=MP_ACCENT, importance=1.0))

  tags = [TagDef("glow", "root", (0.24, 0.0, cz), (1, 0, 0))]
  lamps = [LampDef("glow", (1.0, 0.96, 0.78), 0.42, LAMP_HEAD)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)

    is_m = (part == MP_METAL)
    if np.any(is_m):
      # Gleaming silver chrome housing with bright bezel lip.
      lip = P[is_m, 0] > 0.06
      rgb[is_m] = np.where(lip[:, None], np.array([0.94, 0.95, 0.98]), np.array([0.74, 0.78, 0.84]))
      shine[is_m] = np.where(lip, 20, 16)

    is_g = (part == MP_GLOW)
    if np.any(is_g):
      # Radiant warm-white fluted glass headlamp lens!
      r = np.sqrt(P[is_g, 1] ** 2 + (P[is_g, 2] - cz) ** 2)
      flute = 0.92 + 0.08 * np.cos(P[is_g, 1] * 38.0)
      core = r < 0.18
      col = np.where(core[:, None], np.array([1.0, 0.99, 0.90]), np.array([1.0, 0.90, 0.56]) * flute[:, None])
      rgb[is_g] = col
      shine[is_g] = 31

    is_a = (part == MP_ACCENT)
    if np.any(is_a):
      # Warm polished brass bulb socket.
      rgb[is_a] = np.array([0.88, 0.68, 0.24])
      shine[is_a] = 16

    return np.clip(rgb, 0.0, 1.0), shine, opaque

  return Figure("bulb", m, sk, paint, _stand_anim(), tags=tags, lamps=lamps,
                skin_size=64, radius=0.42, height=0.88)


def build_valve():
  """Construct `valve`: a bright brass overdrive pipe valve with crimson spoked handwheel (~62 tris, 0.90 m tall)."""
  sk = _simple_skel()
  m = Mesh()

  # Horizontal brass pipe body with chunky end collars (6-sided rod = 12 + 8 caps = 20 tris).
  m.merge(rod((0.0, -0.36, 0.34), (0.0, 0.36, 0.34), r0=0.14, r1=0.14, sides=6,
              cap_start=True, cap_end=True, bone="root", part=MP_METAL, flags=TRI_SHINY, smooth=True, importance=1.8))
  # Central upright brass bonnet & valve stem (6-sided open rod = 12 tris).
  m.merge(rod((0.0, 0.0, 0.34), (0.0, 0.0, 0.78), r0=0.095, r1=0.065, sides=6,
              cap_start=False, cap_end=True, bone="root", part=MP_METAL, flags=TRI_SHINY, smooth=True, importance=1.4))

  # Iconic vivid crimson spoked handwheel on top (8-sided double-sided ring = 16 tris + 2 crossed spokes = 8 tris).
  wz = 0.78
  r_out, r_in = 0.34, 0.24
  pts_out, pts_in = [], []
  for i in range(9):
    a = 2.0 * math.pi * (i % 8) / 8.0
    pts_out.append((math.cos(a) * r_out, math.sin(a) * r_out, wz))
    pts_in.append((math.cos(a) * r_in, math.sin(a) * r_in, wz))
  m.merge(quad_strip(pts_out, pts_in, bone="root", part=MP_ACCENT, flags=TRI_BOTH | TRI_SHINY, importance=2.2))
  # Two perpendicular wheel spokes (double-sided quads = 4 tris).
  for ang in (0.0, math.pi * 0.5):
    ca, sa = math.cos(ang), math.sin(ang)
    px, py = -sa * 0.035, ca * 0.035
    v0 = m.add_vert((-ca * r_in + px, -sa * r_in + py, wz), bone="root")
    v1 = m.add_vert((ca * r_in + px, sa * r_in + py, wz), bone="root")
    v2 = m.add_vert((ca * r_in - px, sa * r_in - py, wz), bone="root")
    v3 = m.add_vert((-ca * r_in - px, -sa * r_in - py, wz), bone="root")
    m.add_quad(v0, v1, v2, v3, part=MP_ACCENT, flags=TRI_BOTH | TRI_SHINY, importance=1.2)
  # Bright white pressure-gauge dial disc mounted on the front (+x) of the brass valve body (4 tris)!
  g0 = m.add_vert((0.16, -0.10, 0.24), bone="root")
  g1 = m.add_vert((0.16, -0.10, 0.44), bone="root")
  g2 = m.add_vert((0.16, 0.10, 0.44), bone="root")
  g3 = m.add_vert((0.16, 0.10, 0.24), bone="root")
  m.add_quad(g0, g1, g2, g3, part=MP_GLOW, flags=TRI_BOTH, importance=2.6)

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)

    is_m = (part == MP_METAL)
    if np.any(is_m):
      # Gleaming golden brass with bright machined flange bands near ends.
      flange = np.abs(P[is_m, 1]) > 0.28
      rgb[is_m] = np.where(flange[:, None], np.array([0.98, 0.84, 0.36]), np.array([0.86, 0.66, 0.22]))
      shine[is_m] = np.where(flange, 20, 16)

    is_a = (part == MP_ACCENT)
    if np.any(is_a):
      # Vivid bright crimson handwheel.
      rgb[is_a] = np.array([0.98, 0.18, 0.14])
      shine[is_a] = 24

    is_g = (part == MP_GLOW)
    if np.any(is_g):
      # Bright white gauge face with dark red needle.
      dy = P[is_g, 1]
      dz = P[is_g, 2] - 0.34
      r = np.sqrt(dy * dy + dz * dz)
      rim = r > 0.082
      needle = (dz > -0.01) & (np.abs(dy - dz * 0.7) < 0.016) & (r < 0.075)
      col = np.tile(np.array([0.98, 0.98, 0.94]), (int(is_g.sum()), 1))
      col[rim] = np.array([0.22, 0.20, 0.20])
      col[needle] = np.array([0.96, 0.16, 0.12])
      rgb[is_g] = col
      shine[is_g] = np.where(rim, 0, 24)

    return np.clip(rgb, 0.0, 1.0), shine, opaque

  return Figure("valve", m, sk, paint, _stand_anim(), skin_size=64, radius=0.40, height=0.88)


def build_tin():
  """Construct `tin`: a bright metal paint tin whose paint colour is driven by FigureDraw.paint (~60 tris, 0.88 m tall)."""
  sk = _simple_skel()
  m = Mesh()

  # 8-sided cylindrical paint can (z=0.08..0.74, r=0.31): 16 wall tris + 12 top/bottom cap tris = 28 tris.
  m.merge(rod((0.0, 0.0, 0.08), (0.0, 0.0, 0.74), r0=0.31, r1=0.31, sides=8,
              cap_start=True, cap_end=True, bone="root", part=MP_MAIN, flags=TRI_SHINY, smooth=True, importance=3.4))
  # Raised gleaming silver rolled rim collar around the top lip (8-sided double-sided ring = 16 tris).
  r_out, r_in = 0.335, 0.255
  pts_out, pts_in = [], []
  for i in range(9):
    a = 2.0 * math.pi * (i % 8) / 8.0
    pts_out.append((math.cos(a) * r_out, math.sin(a) * r_out, 0.75))
    pts_in.append((math.cos(a) * r_in, math.sin(a) * r_in, 0.75))
  m.merge(quad_strip(pts_out, pts_in, bone="root", part=MP_METAL, flags=TRI_BOTH | TRI_SHINY, importance=1.4))

  # Classic arched wire bail handle rising above the open paint tin (4 double-sided ribbon segments = 8 tris).
  arch_pts = [
      (0.0, -0.32, 0.70),
      (0.0, -0.26, 0.87),
      (0.0, 0.00, 0.94),
      (0.0, 0.26, 0.87),
      (0.0, 0.32, 0.70),
  ]
  a_lo = [(p[0] - 0.022, p[1], p[2]) for p in arch_pts]
  a_hi = [(p[0] + 0.022, p[1], p[2]) for p in arch_pts]
  m.merge(quad_strip(a_lo, a_hi, bone="root", part=MP_METAL, flags=TRI_BOTH, importance=0.8))

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    is_main = (part == MP_MAIN)
    if np.any(is_main):
      z = P[is_main, 2]
      ang = np.arctan2(P[is_main, 1], P[is_main, 0])
      top_face = N[is_main, 2] > 0.6
      # Thick paint drips running down over the silver upper lip, plus bold full-colour paint band!
      drip_z = 0.62 - 0.14 * np.maximum(0.0, np.sin(ang * 3.0 + 0.4)) - 0.09 * np.maximum(0.0, np.cos(ang * 5.0))
      in_band = (z > 0.20) & (z < 0.60)
      in_drip = (z >= 0.56) & (z >= drip_z)
      painted = top_face | in_band | in_drip

      # High-value vivid paint swatch so FigureDraw.paint tints cleanly to any colour without darkening!
      col = np.where(painted[:, None], np.array([0.96, 0.28, 0.18]), np.array([0.84, 0.86, 0.90]))
      # Crisp white stripe border along the bottom of the paint label.
      stripe = (~top_face) & (np.abs(z - 0.22) < 0.025)
      col[stripe] = np.array([0.98, 0.98, 0.96])
      rgb[is_main] = col
      is_paint[is_main] = painted & (~stripe)
      # Non-paint metallic strips get mild self-lit sheen so the can reads brightly at night.
      shine[is_main] = np.where(painted, 0, np.where(stripe, 20, 16))

    is_m = (part == MP_METAL)
    rgb[is_m] = np.array([0.92, 0.94, 0.96])
    shine[is_m] = 16

    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("tin", m, sk, paint, _stand_anim(), skin_size=64, radius=0.36, height=0.94)


def build_card():
  """Construct `card`: a bright upright postcard with picture front and stamped address back (~44 tris, 0.78 m tall)."""
  sk = _simple_skel()
  m = Mesh()

  # Gentle breezy arched postcard (3x2 grid on front +x and back -x + thin edges = 36 tris).
  # Split front (+x) and back (-x) into separate sculpt parts so each side gets generous 64x64 UV space!
  ys = [-0.46, 0.0, 0.46]
  zs = [0.14, 0.46, 0.78]
  def bend_x(y, z):
    return 0.035 * math.cos(y * 3.1) - 0.06 * (z - 0.46)

  # Front face (+x outward, part=MP_MAIN) and Back face (-x outward, part=MP_ACCENT).
  th = 0.022
  vf = [[m.add_vert((bend_x(y, z) + th, y, z), bone="root") for y in ys] for z in zs]
  vb = [[m.add_vert((bend_x(y, z) - th, y, z), bone="root") for y in ys] for z in zs]
  for iz in range(2):
    for iy in range(2):
      # Front (+x outward): clockwise from +x is (y_hi,z_lo) -> (y_lo,z_lo) -> (y_lo,z_hi) -> (y_hi,z_hi).
      m.add_quad(vf[iz][iy + 1], vf[iz][iy], vf[iz + 1][iy], vf[iz + 1][iy + 1],
                 part=MP_MAIN, flags=TRI_SHINY, importance=4.5)
      # Back (-x outward): clockwise from -x is (y_lo,z_lo) -> (y_hi,z_lo) -> (y_hi,z_hi) -> (y_lo,z_hi).
      m.add_quad(vb[iz][iy], vb[iz][iy + 1], vb[iz + 1][iy + 1], vb[iz + 1][iy],
                 part=MP_ACCENT, flags=TRI_SHINY, importance=4.5)

  # Crisp white perimeter rim connecting front & back (16 tris -> total 32 tris + raised stamp 2 = 34 tris!).
  perim_f = [vf[0][0], vf[0][1], vf[0][2], vf[1][2], vf[2][2], vf[2][1], vf[2][0], vf[1][0], vf[0][0]]
  perim_b = [vb[0][0], vb[0][1], vb[0][2], vb[1][2], vb[2][2], vb[2][1], vb[2][0], vb[1][0], vb[0][0]]
  for i in range(8):
    m.add_quad(perim_f[i], perim_b[i], perim_b[i + 1], perim_f[i + 1], part=MP_GLOW, importance=0.4)

  # Proud raised postage stamp on the back (-x, top-right seen from -x -> y in [-0.40, -0.18], z in [0.54, 0.72]).
  s0 = m.add_vert((bend_x(-0.18, 0.54) - th - 0.008, -0.18, 0.54), bone="root")
  s1 = m.add_vert((bend_x(-0.40, 0.54) - th - 0.008, -0.40, 0.54), bone="root")
  s2 = m.add_vert((bend_x(-0.40, 0.72) - th - 0.008, -0.40, 0.72), bone="root")
  s3 = m.add_vert((bend_x(-0.18, 0.72) - th - 0.008, -0.18, 0.72), bone="root")
  m.add_quad(s0, s1, s2, s3, part=MP_STAMP, flags=TRI_BOTH, importance=3.0)

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)

    # Front (+x): bright sunset-horizon postcard art inside a crisp white border!
    is_f = (part == MP_MAIN)
    if np.any(is_f):
      y = P[is_f, 1]
      z = P[is_f, 2]
      border = (np.abs(y) > 0.40) | (z < 0.20) | (z > 0.72)
      col = np.zeros((int(is_f.sum()), 3), dtype=np.float64)
      # Warm twilight/sunset sky gradient (gold horizon -> rose -> cobalt top).
      t_sky = np.clip((z - 0.44) / 0.28, 0.0, 1.0)
      sky = (1.0 - t_sky)[:, None] * np.array([0.98, 0.68, 0.34]) + t_sky[:, None] * np.array([0.28, 0.44, 0.82])
      # Deep turquoise coastal water below horizon + golden sun disc + dark headland.
      sea = np.tile(np.array([0.16, 0.50, 0.64]), (int(is_f.sum()), 1))
      col = np.where((z >= 0.44)[:, None], sky, sea)
      sun = ((y + 0.10) ** 2 + (z - 0.53) ** 2) < 0.009
      col[sun] = np.array([1.0, 0.96, 0.74])
      hill = (z >= 0.43) & (z < 0.44 + 0.09 * np.clip((y - 0.04) / 0.34, 0.0, 1.0))
      col[hill] = np.array([0.24, 0.20, 0.32])
      col[border] = np.array([0.98, 0.96, 0.90])
      rgb[is_f] = col
      shine[is_f] = 20

    # Back (-x): cream postcard with vertical divider, handwritten address lines, and postmark waves!
    is_b = (part == MP_ACCENT)
    if np.any(is_b):
      y = P[is_b, 1]
      z = P[is_b, 2]
      col = np.tile(np.array([0.96, 0.93, 0.84]), (int(is_b.sum()), 1))
      # Center vertical divider line.
      div = (np.abs(y) < 0.015) & (z > 0.21) & (z < 0.70)
      # Three horizontal address lines on right half (y < -0.05 seen from -x).
      addr = (y < -0.06) & (y > -0.40) & (
          (np.abs(z - 0.44) < 0.012) | (np.abs(z - 0.34) < 0.012) | (np.abs(z - 0.24) < 0.012)
      )
      # Handwritten message scribbles on left half (y > 0.06).
      msg = (y > 0.08) & (y < 0.38) & (
          (np.abs(z - 0.56) < 0.014) | (np.abs(z - 0.46) < 0.014) | (np.abs(z - 0.36) < 0.014)
      )
      col[div | addr] = np.array([0.36, 0.34, 0.32])
      col[msg] = np.array([0.22, 0.30, 0.56])
      rgb[is_b] = col
      shine[is_b] = 16

    # Vivid crimson postage stamp with crisp white perforated edge!
    is_s = (part == MP_STAMP)
    if np.any(is_s):
      y = P[is_s, 1]
      z = P[is_s, 2]
      edge = (y > -0.20) | (y < -0.38) | (z < 0.56) | (z > 0.70)
      motif = ((y + 0.29) ** 2 + (z - 0.63) ** 2) < 0.0018
      col = np.tile(np.array([0.92, 0.18, 0.22]), (int(is_s.sum()), 1))
      col[motif] = np.array([0.98, 0.86, 0.36])
      col[edge] = np.array([0.98, 0.98, 0.96])
      rgb[is_s] = col
      shine[is_s] = 24

    is_g = (part == MP_GLOW)
    rgb[is_g] = np.array([0.98, 0.96, 0.90])
    shine[is_g] = 16

    return np.clip(rgb, 0.0, 1.0), shine, opaque

  return Figure("card", m, sk, paint, _stand_anim(), skin_size=64, radius=0.48, height=0.80)
