"""Group 12: THE LEVIATHAN (`gull_*`, 11 jointed figures) — 1300 m Thorn apex dreadnought-beast.

Preserves the exact joint and pose contract wired in `gull.c` (`2*(68 + 262 + 320) = 1300.0 m`):
  - `gull_body`      (`FIG_GULL_BODY`):      320x140x120 m armoured obsidian bio-hull; mounts
                                             neck (+155,0,+18), tail (-155,0,+10),
                                             wing_l/r (+20,+/-68,+22), hip_l/r (-20,+/-36,-54).
  - `gull_neck`      (`FIG_GULL_NECK`):      armoured spine-neck (0,0,0) to head (+110,0,+12).
  - `gull_head`      (`FIG_GULL_HEAD`):      horned obsidian skull, serrated obsidian jaws,
                                             blazing violet eyes w/ armoured blast-lids;
                                             exact poses 0=shut, 1=open, 2=blink, 3=open_blink.
  - `gull_tail`      (`FIG_GULL_TAIL`):      140x170 m 7-blade obsidian fan tail (`spread`, `fold`).
  - `gull_wing_in_l` (`FIG_GULL_WING_IN_L`): shoulder (0,0,0) to wrist (0,+262,0), obsidian armour
                                             & trailing scythe-plates (`flat`).
  - `gull_wing_in_r` (`FIG_GULL_WING_IN_R`): mirror on -y to wrist (0,-262,0) (`flat`).
  - `gull_wing_out_l`(`FIG_GULL_WING_OUT_L`):wrist (0,0,0) to 5 razor obsidian-violet wing blades
                                             reaching (-35,+320,0) (`flat`).
  - `gull_wing_out_r`(`FIG_GULL_WING_OUT_R`):mirror on -y to (-35,-320,0) (`flat`).
  - `gull_leg_a`     (`FIG_GULL_LEG_A`):     hip (0,0,0) to knee (0,0,-105).
  - `gull_leg_b`     (`FIG_GULL_LEG_B`):     knee (0,0,0) to clawed talon foot (0,0,-125) (`stand`, `tuck`).
  - `gull_feather`   (`FIG_GULL_FEATHER`):   90x24 m falling obsidian-and-violet wing-shard (`glide` 2f).
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    TRI_BOTH, TRI_SHINY,
    loft, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_OBSIDIAN = 1     # primary glossy jet-black alien dreadnought hull & carapace plates
MAT_CARAPACE = 2     # layered faceted dorsal obsidian armour with deep-violet fissure seams
MAT_WING_BLADE = 3   # outer wing spars & razor blades with glowing violet energy nodes
MAT_MANDIBLE = 4     # jagged black obsidian jaw-beak with glowing violet inner serrations
MAT_EYE = 5          # blazing white-violet alien sensor eye with deep-violet iris ring
MAT_LID = 6          # heavy faceted black obsidian blast-shutter eyelid
MAT_GULLET = 7       # deep-violet veined plasma furnace throat with white-hot center
MAT_STRUT = 8        # dark gunmetal-obsidian leg struts & taloned claws
MAT_TALON = 9        # bright violet-edged razor claw points
MAT_SHARD = 10       # falling 90 m obsidian wing-shard with luminous violet keel vein


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def paint_leviathan(P, N, part, hidden):
  """High-resolution 3D shader for the 1300 m obsidian-and-violet alien Leviathan."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g_macro = fbm3(P, scale=0.015, octaves=3, seed=13)
  g_fine = fbm3(P, scale=0.080, octaves=2, seed=41)
  up_k = smoothstep(-0.35, 0.72, N[:, 2])
  rim = smoothstep(0.45, 0.92, np.abs(N[:, 1]) * 0.55 + np.abs(N[:, 2]) * 0.45)

  plate_seam = _falloff(0.05, 0.16, np.abs(np.sin(P[:, 0] * 0.055 + g_macro * 1.4)))

  # 1. Primary glossy jet-black obsidian bio-hull with cool silver-slate rim highlights
  #    and tight deep-violet (0x8_1_9) structural veins (never washes out!).
  m_ob = part == MAT_OBSIDIAN
  if np.any(m_ob):
    po = P[m_ob]
    base = np.array([0.04, 0.04, 0.07])[None, :] * (0.84 + 0.28 * g_fine[m_ob, None])
    edge = np.array([0.24, 0.22, 0.36])[None, :] * (rim[m_ob, None] * 0.56)
    rib = _falloff(0.05, 0.14, np.abs(np.sin(po[:, 0] * 0.050))) * (1.0 - smoothstep(0.55, 0.85, np.abs(N[m_ob, 2])))
    col = (base + edge) * (1.0 - rib[:, None] * 0.72) + np.array([0.46, 0.08, 0.58])[None, :] * (rib[:, None] * 0.72)
    rgb[m_ob] = col * (1.0 - hidden[m_ob, None] * 0.26)
    shine[m_ob] = np.where(rib > 0.45, 18, 0).astype(np.uint8)

  # 2. Overlapping dorsal carapace armour plates: dark charcoal-obsidian with crisp seam borders.
  m_ca = part == MAT_CARAPACE
  if np.any(m_ca):
    base = np.array([0.06, 0.05, 0.10])[None, :] * (0.86 + 0.24 * up_k[m_ca, None])
    edge = np.array([0.26, 0.24, 0.40])[None, :] * (rim[m_ca, None] * 0.50)
    vk = plate_seam[m_ca] * 0.62
    col = (base + edge) * (1.0 - vk[:, None]) + np.array([0.50, 0.09, 0.62])[None, :] * vk[:, None]
    rgb[m_ca] = col * (1.0 - hidden[m_ca, None] * 0.28)
    shine[m_ca] = np.where(vk > 0.35, 16, 0).astype(np.uint8)

  # 3. Outer wing blades: obsidian leading spars & feather-blades with deep-violet energy channels
  #    and two luminous violet-white wingtip conduit nodes (readable from kilometres away!).
  m_wb = part == MAT_WING_BLADE
  if np.any(m_wb):
    pp = P[m_wb]
    ay = np.abs(pp[:, 1])
    base = np.array([0.04, 0.04, 0.08])[None, :] * (0.85 + 0.25 * up_k[m_wb, None])
    edge = np.array([0.24, 0.22, 0.38])[None, :] * (rim[m_wb, None] * 0.54)
    vein = _falloff(0.06, 0.18, np.abs(np.sin(pp[:, 0] * 0.09 + ay * 0.04)))
    col = (base + edge) * (1.0 - vein[:, None] * 0.70) + np.array([0.48, 0.09, 0.60])[None, :] * (vein[:, None] * 0.70)
    # Bright violet-white plasma conduit nodes near outer tips (|y| ~ 255 & 215 m).
    md1 = np.hypot((pp[:, 0] + 12.0) / 14.0, (ay - 255.0) / 16.0)
    md2 = np.hypot((pp[:, 0] + 30.0) / 12.0, (ay - 215.0) / 14.0)
    node = np.maximum(_falloff(0.70, 1.0, md1), _falloff(0.70, 1.0, md2))
    col = col * (1.0 - node[:, None]) + np.array([0.96, 0.74, 1.00])[None, :] * node[:, None]
    rgb[m_wb] = col * (1.0 - hidden[m_wb, None] * 0.25)
    shine[m_wb] = np.where(node > 0.35, 30, np.where(vein > 0.45, 16, 0)).astype(np.uint8)

  # 4. Serrated obsidian-black jaw mandibles with glowing violet-crimson plasma seam along bite edge!
  m_md = part == MAT_MANDIBLE
  if np.any(m_md):
    pb = P[m_md]
    base = np.array([0.05, 0.04, 0.09])[None, :] * (0.88 + 0.22 * g_fine[m_md, None])
    edge = np.array([0.28, 0.24, 0.44])[None, :] * (rim[m_md, None] * 0.55)
    bite = _falloff(1.5, 4.8, np.abs(pb[:, 2] + 3.0)) * smoothstep(65.0, 95.0, pb[:, 0])
    col = (base + edge) * (1.0 - bite[:, None] * 0.85) + np.array([0.82, 0.22, 0.96])[None, :] * (bite[:, None] * 0.85)
    rgb[m_md] = col * (1.0 - hidden[m_md, None] * 0.22)
    shine[m_md] = np.where(bite > 0.35, 26, 0).astype(np.uint8)

  # 5. Blazing alien dreadnought eye: deep-violet orbital ring, intense violet iris, white-hot slit core!
  m_ey = part == MAT_EYE
  if np.any(m_ey):
    pe = P[m_ey]
    r_eye = np.hypot(pe[:, 0] - 38.0, pe[:, 2] - 12.0) / 9.2
    is_core = _falloff(0.32, 0.50, r_eye)
    is_ring = smoothstep(0.78, 0.96, r_eye)
    c_iris = np.array([0.74, 0.16, 0.96])
    c_core = np.array([0.99, 0.90, 1.00])
    c_rim = np.array([0.10, 0.03, 0.16])
    col = c_iris[None, :] * (1.0 - is_core[:, None]) + c_core[None, :] * is_core[:, None]
    col = col * (1.0 - is_ring[:, None]) + c_rim[None, :] * is_ring[:, None]
    rgb[m_ey] = col
    shine[m_ey] = np.where(is_ring > 0.5, 6, 31).astype(np.uint8)

  # 6. Heavy faceted black obsidian eyelid armour shutter (slides over the eye in `blink`).
  m_ld = part == MAT_LID
  if np.any(m_ld):
    rgb[m_ld] = (np.array([0.07, 0.06, 0.12])[None, :] + np.array([0.24, 0.20, 0.36])[None, :] * (rim[m_ld, None] * 0.50)) * (1.0 - hidden[m_ld, None] * 0.24)

  # 7. Inner plasma throat furnace revealed when jaws swing open: deep-violet veins + white-hot core!
  m_gu = part == MAT_GULLET
  if np.any(m_gu):
    pg = P[m_gu]
    hot = _falloff(4.0, 12.0, np.abs(pg[:, 1]))
    c_deep = np.array([0.46, 0.08, 0.58])
    c_hot = np.array([0.98, 0.86, 1.00])
    rgb[m_gu] = c_deep[None, :] * (1.0 - hot[:, None] * 0.88) + c_hot[None, :] * (hot[:, None] * 0.88)
    shine[m_gu] = np.where(hot > 0.35, 31, 20).astype(np.uint8)

  # 8. Armoured obsidian landing struts with narrow violet joint bands.
  m_st = part == MAT_STRUT
  if np.any(m_st):
    pl = P[m_st]
    band = _falloff(0.06, 0.18, np.abs(np.sin(pl[:, 2] * 0.22)))
    base = np.array([0.05, 0.05, 0.09])[None, :] + np.array([0.22, 0.20, 0.34])[None, :] * (rim[m_st, None] * 0.52)
    rgb[m_st] = (base * (1.0 - band[:, None] * 0.65) + np.array([0.48, 0.09, 0.60])[None, :] * (band[:, None] * 0.65)) * (1.0 - hidden[m_st, None] * 0.24)
    shine[m_st] = np.where(band > 0.5, 16, 0).astype(np.uint8)

  # 9. Razor glowing-edged obsidian foot talons.
  m_tl = part == MAT_TALON
  if np.any(m_tl):
    rgb[m_tl] = np.array([0.52, 0.12, 0.68])[None, :] * (0.86 + 0.20 * g_fine[m_tl, None])
    shine[m_tl] = 18

  # 10. Falling 90 m obsidian wing-shard: glossy black blade with glowing violet-white center vein!
  m_sh = part == MAT_SHARD
  if np.any(m_sh):
    pf = P[m_sh]
    shaft = _falloff(0.9, 2.8, np.abs(pf[:, 1]))
    base = np.array([0.05, 0.04, 0.09])[None, :] + np.array([0.22, 0.20, 0.36])[None, :] * (rim[m_sh, None] * 0.50)
    col = base * (1.0 - shaft[:, None] * 0.90) + np.array([0.92, 0.54, 1.00])[None, :] * (shaft[:, None] * 0.90)
    rgb[m_sh] = col
    shine[m_sh] = np.where(shaft > 0.35, 29, 0).astype(np.uint8)

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def _body_ring(x, ry, rz_up, rz_dn, zc=0.0):
  """Return a faceted alien dreadnought-beast torso cross-section ring (10 vertices)."""
  angles = [0.0, 36.0, 72.0, 108.0, 144.0, 180.0, 216.0, 252.0, 288.0, 324.0]
  pts = []
  for deg in angles:
    rad = math.radians(deg)
    cy, sz = math.cos(rad), math.sin(rad)
    rz = rz_up if sz >= 0.0 else rz_dn
    if sz < -0.7:
      cy *= 0.80
    pts.append((x, cy * ry, zc + sz * rz))
  return pts


def build_gull_body():
  """Build `gull_body` (`FIG_GULL_BODY`): 320x140x120 m armoured obsidian Leviathan hull."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  stations = [
      (-160.0, 24.0, 18.0, 16.0,  10.0),
      (-115.0, 52.0, 42.0, 38.0,   6.0),
      ( -45.0, 68.0, 56.0, 54.0,   2.0),
      (  25.0, 70.0, 58.0, 58.0,   0.0),
      (  95.0, 62.0, 52.0, 52.0,   4.0),
      ( 142.0, 44.0, 38.0, 34.0,  14.0),
      ( 160.0, 28.0, 24.0, 20.0,  18.0),
  ]
  hull = loft([_body_ring(*s) for s in stations], cap_start=True, cap_end=True,
              bone="body", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=False, importance=2.4)
  for ti, (a, b, c) in enumerate(hull.tris):
    mid = (hull.verts[a] + hull.verts[b] + hull.verts[c]) / 3.0
    if mid[2] > 24.0 and -135.0 <= mid[0] <= 115.0:
      hull.parts[ti] = MAT_CARAPACE
  m.merge(hull)

  # Sweeping overlapping dorsal obsidian armour plates & jagged dorsal spine fins!
  for rx0, rx1, rw, rz in [
      ( 88.0,  20.0, 58.0, 57.0),
      ( 34.0, -38.0, 64.0, 56.0),
      (-24.0, -96.0, 56.0, 48.0),
      (-82.0,-144.0, 40.0, 34.0),
  ]:
    for sgn in (1.0, -1.0):
      pm = quad_strip(
          [(rx0, sgn * 4.0, rz + 3.0), (rx1, sgn * 6.0, rz + 7.5)],
          [(rx0 - 8.0, sgn * rw, rz - 12.0), (rx1 - 6.0, sgn * (rw * 0.85), rz - 7.0)],
          bone="body", part=MAT_CARAPACE, flags=TRI_BOTH | TRI_SHINY, importance=1.8,
      )
      pm.ensure_outward_from((0.5 * (rx0 + rx1), 0.0, -40.0))
      m.merge(pm)
    # Sharp swept-back obsidian dorsal crest fin along centerline.
    m.merge(rod((rx0 - 10.0, 0.0, rz + 1.0), (rx1 - 12.0, 0.0, rz + 18.0),
                r0=4.5, r1=0.8, sides=4, bone="body", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=False))

  tags = [
      TagDef("wing_l", "body", (20.0, 68.0, 22.0), (0.0, 1.0, 0.0)),
      TagDef("wing_r", "body", (20.0, -68.0, 22.0), (0.0, -1.0, 0.0)),
      TagDef("hip_l", "body", (-20.0, 36.0, -54.0), (0.0, 0.0, -1.0)),
      TagDef("hip_r", "body", (-20.0, -36.0, -54.0), (0.0, 0.0, -1.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("gull_body", m, sk, paint_leviathan, [AnimDef("stand", [{}], ticks=12, loop=True)],
                tags=tags, skin_size=128, radius=170.0, height=130.0)


def build_gull_neck():
  """Build `gull_neck` (`FIG_GULL_NECK`): armoured obsidian spine-neck (0,0,0) to (+110,0,+12)."""
  sk = Skeleton()
  sk.add("neck", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  stations = [
      (-18.0, 42.0, 38.0, -2.0),
      ( 15.0, 38.0, 35.0,  2.0),
      ( 55.0, 33.0, 31.0,  7.0),
      ( 95.0, 30.0, 29.0, 11.0),
      (120.0, 28.0, 27.0, 13.0),
  ]
  rings = [
      [(x, math.cos(2.0 * math.pi * k / 8) * ry, zc + math.sin(2.0 * math.pi * k / 8) * rz)
       for k in range(8)]
      for x, ry, rz, zc in stations
  ]
  m.merge(loft(rings, cap_start=True, cap_end=True, bone="neck",
               part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=False, importance=2.4))

  # Three swept-back dorsal spine horns along the armoured neck!
  for nx, nz in ((20.0, 34.0), (55.0, 36.0), (88.0, 37.0)):
    m.merge(rod((nx, 0.0, nz), (nx - 22.0, 0.0, nz + 18.0), r0=4.2, r1=0.6, sides=4,
                bone="neck", part=MAT_CARAPACE, flags=TRI_SHINY, smooth=False))

  tags = [
      TagDef("head", "neck", (110.0, 0.0, 12.0), (1.0, 0.0, 0.0)),
      TagDef("center", "neck", (55.0, 0.0, 6.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("gull_neck", m, sk, paint_leviathan, [AnimDef("stand", [{}], ticks=12, loop=True)],
                tags=tags, skin_size=128, radius=75.0, height=80.0)


def build_gull_head():
  """Build `gull_head` (`FIG_GULL_HEAD`): horned obsidian dreadnought skull, glowing jaws & eyes.

  Exact pose indices expected by `gull.c` (`bill + blink*2`):
    0: shut, 1: open, 2: blink, 3: open_blink.
  """
  sk = Skeleton()
  sk.add("head", "root", (0.0, 0.0, 0.0))
  sk.add("jaw", "head", (52.0, 0.0, -8.0))
  sk.add("lid_l", "head", (38.0, 26.0, 12.0))
  sk.add("lid_r", "head", (38.0, -26.0, 12.0))
  m = Mesh()

  skull_specs = [
      (-14.0, 26.0, 24.0, 22.0,  2.0),
      (  8.0, 32.0, 31.0, 26.0,  4.0),
      ( 34.0, 31.0, 30.0, 24.0,  5.0),
      ( 56.0, 23.0, 22.0, 18.0,  2.0),
      ( 68.0, 15.0, 14.0, 12.0, -1.0),
  ]
  m.merge(loft([_body_ring(*s) for s in skull_specs], cap_start=True, cap_end=True,
               bone="head", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=False, importance=2.4))

  # Twin colossal swept-back obsidian dreadnought crown horns rising off the rear skull!
  for sgn in (1.0, -1.0):
    m.merge(rod((20.0, sgn * 18.0, 28.0), (-34.0, sgn * 36.0, 48.0), r0=6.5, r1=1.0, sides=4,
                bone="head", part=MAT_CARAPACE, flags=TRI_SHINY, smooth=False, importance=1.6))

  # Razor-hooked obsidian upper mandible (x = +56..+136 m).
  ub_specs = [
      ( 56.0, 15.0, 14.0,  0.0,  1.0),
      ( 86.0, 12.0, 13.0,  0.0,  0.0),
      (114.0,  8.5, 11.5,  0.0, -1.5),
      (128.0,  5.0,  8.0,  0.0, -5.5),
      (136.0,  1.4,  2.5,  0.0, -12.5),
  ]
  ub_rings = [
      [(x, 0.0, zc + rzu), (x, ry, zc + rzu * 0.25), (x, ry * 0.85, zc - 2.0),
       (x, -ry * 0.85, zc - 2.0), (x, -ry, zc + rzu * 0.25)]
      for x, ry, rzu, rzd, zc in ub_specs
  ]
  m.merge(loft(ub_rings, cap_start=True, cap_end=True, bone="head",
               part=MAT_MANDIBLE, flags=TRI_SHINY, smooth=False, importance=3.0))

  # Articulated obsidian lower mandible.
  lb_specs = [
      ( 52.0, 13.5, -1.5, -14.0),
      ( 84.0, 10.5, -1.5, -15.5),
      (104.0,  8.0, -2.0, -19.5),
      (122.0,  4.2, -3.5, -14.0),
      (130.0,  1.2, -5.0,  -9.0),
  ]
  lb_rings = [
      [(x, ry * 0.82, ztop), (x, ry, 0.5 * (ztop + zbot)), (x, 0.0, zbot),
       (x, -ry, 0.5 * (ztop + zbot)), (x, -ry * 0.82, ztop)]
      for x, ry, ztop, zbot in lb_specs
  ]
  m.merge(loft(lb_rings, cap_start=True, cap_end=True, bone="jaw",
               part=MAT_MANDIBLE, flags=TRI_SHINY, smooth=False, importance=3.0))

  # Blazing violet-white plasma furnace core inside the jaws (revealed when jaw swings open!).
  m.merge(wedge((78.0, 0.0, -7.0), (42.0, 13.0, 8.0), top_scale=(0.55, 0.50),
                bone="jaw", part=MAT_GULLET, flags=TRI_SHINY, smooth=True, importance=1.4))

  # Blazing violet-white alien eyes + sliding black obsidian blast-shutter eyelids!
  for sgn, lbone in ((1.0, "lid_l"), (-1.0, "lid_r")):
    em = Mesh()
    c_i = em.add_vert((38.0, sgn * 32.5, 12.0), bone="head")
    rim_i = [em.add_vert((38.0 + math.cos(2.0 * math.pi * k / 10) * 9.5,
                          sgn * 26.8,
                          12.0 + math.sin(2.0 * math.pi * k / 10) * 9.5), bone="head")
             for k in range(10)]
    for k in range(10):
      k2 = (k + 1) % 10
      if sgn > 0:
        em.add_tri(c_i, rim_i[k], rim_i[k2], part=MAT_EYE, flags=TRI_SHINY, importance=3.8)
      else:
        em.add_tri(c_i, rim_i[k2], rim_i[k], part=MAT_EYE, flags=TRI_SHINY, importance=3.8)
    m.merge(em)

    lm = Mesh()
    lc = lm.add_vert((38.0, sgn * 24.0, 12.0), bone=lbone)
    lrim = [lm.add_vert((38.0 + math.cos(2.0 * math.pi * k / 10) * 10.6,
                         sgn * 18.0,
                         12.0 + math.sin(2.0 * math.pi * k / 10) * 10.6), bone=lbone)
            for k in range(10)]
    for k in range(10):
      k2 = (k + 1) % 10
      if sgn > 0:
        lm.add_tri(lc, lrim[k], lrim[k2], part=MAT_LID, flags=TRI_SHINY, importance=2.0)
      else:
        lm.add_tri(lc, lrim[k2], lrim[k], part=MAT_LID, flags=TRI_SHINY, importance=2.0)
    m.merge(lm)

  p_shut = {}
  p_open = {"jaw": (0.0, 34.0, 0.0)}
  p_blink = {"lid_l.pos": (0.0, 10.2, 0.0), "lid_r.pos": (0.0, -10.2, 0.0)}
  p_open_blink = {"jaw": (0.0, 34.0, 0.0), "lid_l.pos": (0.0, 10.2, 0.0), "lid_r.pos": (0.0, -10.2, 0.0)}
  anims = [
      AnimDef("shut", [p_shut], ticks=12, loop=True),
      AnimDef("open", [p_open], ticks=12, loop=True),
      AnimDef("blink", [p_blink], ticks=12, loop=True),
      AnimDef("open_blink", [p_open_blink], ticks=12, loop=True),
  ]
  tags = [
      TagDef("eye_l", "head", (38.0, 26.0, 12.0), (0.0, 1.0, 0.0)),
      TagDef("eye_r", "head", (38.0, -26.0, 12.0), (0.0, -1.0, 0.0)),
      TagDef("beak", "head", (120.0, 0.0, -6.0), (1.0, 0.0, 0.0)),
      TagDef("center", "head", (45.0, 0.0, 4.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("gull_head", m, sk, paint_leviathan, anims, tags=tags,
                skin_size=128, radius=140.0, height=75.0)


def build_gull_tail():
  """Build `gull_tail` (`FIG_GULL_TAIL`): 140x170 m 7-blade obsidian fan tail (`spread`, `fold`)."""
  sk = Skeleton()
  sk.add("tail", "root", (0.0, 0.0, 0.0))
  blades = [
      ("t_c",   0.0,  0.0,   0.0),
      ("t_l1",  11.0,  6.0, -1.2),
      ("t_r1", -11.0, -6.0, -1.2),
      ("t_l2",  22.0, 11.0, -2.5),
      ("t_r2", -22.0, -11.0, -2.5),
      ("t_l3",  32.0, 16.0, -4.0),
      ("t_r3", -32.0, -16.0, -4.0),
  ]
  m = Mesh()
  m.merge(wedge((-16.0, 0.0, 4.0), (48.0, 46.0, 22.0), top_scale=(0.65, 0.72),
                bone="tail", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=False))

  fold_pose = {}
  for bname, ang_spread, ang_fold, dz in blades:
    sk.add(bname, "tail", (0.0, 0.0, dz))
    rad = math.radians(ang_spread)
    ca, sa = math.cos(rad), math.sin(rad)
    pts_a, pts_b = [], []
    for x_loc, hw in ((0.0, 10.0), (-50.0, 17.0), (-115.0, 16.0), (-140.0, 4.0)):
      for dst, sgn in ((pts_a, -1.0), (pts_b, 1.0)):
        ly = sgn * hw
        dst.append((x_loc * ca - ly * sa, x_loc * sa + ly * ca, dz + (1.5 if abs(x_loc) < 60 else -1.5)))
    m.merge(quad_strip(pts_a, pts_b, bone=bname, part=MAT_CARAPACE,
                       flags=TRI_BOTH | TRI_SHINY, importance=2.2))
    delta = ang_fold - ang_spread
    if abs(delta) > 0.1:
      fold_pose[bname] = (0.0, 0.0, delta)

  anims = [
      AnimDef("spread", [{}], ticks=12, loop=True),
      AnimDef("fold", [fold_pose], ticks=12, loop=True),
  ]
  tags = [TagDef("center", "tail", (-70.0, 0.0, 0.0), (-1.0, 0.0, 0.0))]
  return Figure("gull_tail", m, sk, paint_leviathan, anims, tags=tags,
                skin_size=128, radius=150.0, height=35.0)


def _build_wing_in(side):
  """Build `gull_wing_in_l` (`side=+1`) or `gull_wing_in_r` (`side=-1`): shoulder 0 to wrist +/-262."""
  name = "gull_wing_in_l" if side > 0 else "gull_wing_in_r"
  sk = Skeleton()
  sk.add("wing", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  specs = [
      (-14.0,  50.0, -108.0,  2.0, 38.0),
      ( 55.0,  55.0, -115.0,  4.0, 34.0),
      (135.0,  52.0, -112.0,  3.0, 28.0),
      (205.0,  46.0, -102.0,  1.0, 22.0),
      (266.0,  38.0,  -92.0,  0.0, 18.0),
  ]
  rings = []
  for y_abs, xle, xte, zm, th in specs:
    y = side * y_abs
    xm = xte + (xle - xte) * 0.65
    xa = xte + (xle - xte) * 0.30
    ht = th * 0.5
    pts = [
        (xle, y, zm + 2.0), (xm, y, zm + ht + 6.0), (xa, y, zm + ht * 0.72 + 4.0),
        (xte, y, zm), (xa, y, zm - ht * 0.65), (xm, y, zm - ht * 0.85),
    ]
    rings.append(pts if side > 0 else list(reversed(pts)))
  arm = loft(rings, cap_start=True, cap_end=True, bone="wing",
             part=MAT_CARAPACE, flags=TRI_SHINY, smooth=False, importance=2.4)
  for ti, (a, b, c) in enumerate(arm.tris):
    mid = (arm.verts[a] + arm.verts[b] + arm.verts[c]) / 3.0
    if mid[2] < -2.0:
      arm.parts[ti] = MAT_OBSIDIAN
  m.merge(arm)

  # Six giant overlapping obsidian trailing wing-blades with deep-violet edge veins.
  for k in range(6):
    y0 = side * (16.0 + k * 41.0)
    y1 = side * (16.0 + (k + 1) * 41.0 - 4.0)
    z_step = -2.0 + (k % 2) * 3.5
    m.merge(quad_strip(
        [(-50.0, y0, z_step + 4.0), (-132.0, y0 - side * 5.0, z_step - 4.0)],
        [(-50.0, y1, z_step + 4.0), (-132.0, y1 - side * 5.0, z_step - 4.0)],
        bone="wing", part=MAT_CARAPACE, flags=TRI_BOTH | TRI_SHINY, importance=1.6,
    ))

  tags = [TagDef("center", "wing", (-25.0, side * 120.0, 0.0), (0.0, side, 0.0))]
  return Figure(name, m, sk, paint_leviathan, [AnimDef("flat", [{}], ticks=12, loop=True)],
                tags=tags, skin_size=128, radius=280.0, height=55.0)


def _build_wing_out(side):
  """Build `gull_wing_out_l` (`side=+1`) or `gull_wing_out_r` (`side=-1`): wrist 0 to tips (-35,+/-320,0)."""
  name = "gull_wing_out_l" if side > 0 else "gull_wing_out_r"
  sk = Skeleton()
  sk.add("wing", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  specs = [
      (-10.0,  38.0, -90.0,  0.0, 18.0),
      ( 70.0,  28.0, -88.0,  1.0, 15.0),
      (150.0,  12.0, -82.0,  1.5, 11.0),
      (225.0,  -8.0, -70.0,  1.0,  7.0),
      (285.0, -24.0, -56.0,  0.0,  4.0),
  ]
  rings = []
  for y_abs, xle, xte, zm, th in specs:
    y = side * y_abs
    xm = xte + (xle - xte) * 0.62
    ht = th * 0.5
    pts = [(xle, y, zm), (xm, y, zm + ht + 2.5), (xte, y, zm), (xm, y, zm - ht * 0.75)]
    rings.append(pts if side > 0 else list(reversed(pts)))
  m.merge(loft(rings, cap_start=True, cap_end=True, bone="wing",
               part=MAT_WING_BLADE, flags=TRI_SHINY, smooth=False, importance=2.6))

  # Five colossal separated obsidian-and-violet scythe blades fanning out to exact y = +/-320.0 m!
  fingers = [
      (215.0, -20.0, 320.0, -35.0,  6.0, 10.0),
      (195.0, -40.0, 304.0, -64.0,  4.5, 11.0),
      (175.0, -56.0, 280.0, -90.0,  2.5, 11.5),
      (155.0, -68.0, 248.0, -110.0, 0.5, 12.0),
      (130.0, -76.0, 208.0, -118.0,-1.0, 12.5),
  ]
  for yr, xr, yt, xt, zc, hw in fingers:
    m.merge(quad_strip(
        [(xr + hw, side * yr, 0.0), (xt + hw * 0.35, side * yt, zc)],
        [(xr - hw, side * yr, 0.0), (xt - hw * 0.35, side * yt, zc)],
        bone="wing", part=MAT_WING_BLADE, flags=TRI_BOTH | TRI_SHINY, importance=2.2,
    ))

  tags = [TagDef("center", "wing", (-25.0, side * 120.0, 0.0), (0.0, side, 0.0))]
  return Figure(name, m, sk, paint_leviathan, [AnimDef("flat", [{}], ticks=12, loop=True)],
                tags=tags, skin_size=128, radius=330.0, height=35.0)


def build_gull_leg_a():
  """Build `gull_leg_a` (`FIG_GULL_LEG_A`): armoured obsidian thigh strut (`knee` at 0,0,-105)."""
  sk = Skeleton()
  sk.add("leg", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  m.merge(revolve([(26.0, 18.0), (24.0, -10.0), (16.0, -42.0)], sides=6, axis="z",
                  bone="leg", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=False, importance=1.8))
  m.merge(revolve([(14.0, -38.0), (11.5, -75.0), (12.5, -105.0), (9.0, -110.0)], sides=6, axis="z",
                  bone="leg", part=MAT_STRUT, flags=TRI_SHINY, smooth=False, importance=2.2))

  tags = [
      TagDef("knee", "leg", (0.0, 0.0, -105.0), (0.0, 0.0, -1.0)),
      TagDef("center", "leg", (0.0, 0.0, -52.0), (0.0, 0.0, -1.0)),
  ]
  return Figure("gull_leg_a", m, sk, paint_leviathan, [AnimDef("stand", [{}], ticks=12, loop=True)],
                tags=tags, skin_size=128, radius=115.0, height=130.0)


def build_gull_leg_b():
  """Build `gull_leg_b` (`FIG_GULL_LEG_B`): lower obsidian leg & colossal talons (`stand`, `tuck`)."""
  sk = Skeleton()
  sk.add("shank", "root", (0.0, 0.0, 0.0))
  sk.add("foot", "shank", (0.0, 0.0, -120.0))
  m = Mesh()

  m.merge(revolve([(11.5, 8.0), (9.5, -40.0), (8.8, -95.0), (11.0, -122.0)], sides=6, axis="z",
                  bone="shank", part=MAT_STRUT, flags=TRI_SHINY, smooth=False, importance=2.0))

  toes = [
      ((0.0,  0.0, -121.0), (62.0,   0.0, -122.0)),
      ((0.0,  6.0, -121.0), (54.0,  34.0, -122.0)),
      ((0.0, -6.0, -121.0), (54.0, -34.0, -122.0)),
      ((0.0,  0.0, -121.0), (-18.0,  0.0, -121.0)),
  ]
  for p0, p1 in toes:
    m.merge(rod(p0, p1, r0=5.5, r1=3.2, sides=4, bone="foot", part=MAT_STRUT,
                flags=TRI_SHINY, smooth=False, importance=1.8))
    if p1[0] > 0:
      m.merge(rod(p1, (p1[0] + 11.0, p1[1] * 1.06, -125.0), r0=3.0, r1=0.5, sides=4,
                  bone="foot", part=MAT_TALON, flags=TRI_SHINY, smooth=False))

  anims = [
      AnimDef("stand", [{}], ticks=12, loop=True),
      AnimDef("tuck", [{"foot": (0.0, 82.0, 0.0)}], ticks=12, loop=True),
  ]
  tags = [
      TagDef("foot", "foot", (0.0, 0.0, -125.0), (0.0, 0.0, -1.0)),
      TagDef("center", "shank", (0.0, 0.0, -62.0), (0.0, 0.0, -1.0)),
  ]
  return Figure("gull_leg_b", m, sk, paint_leviathan, anims, tags=tags,
                skin_size=128, radius=145.0, height=140.0)


def build_gull_feather():
  """Build `gull_feather` (`FIG_GULL_FEATHER`): 90x24 m falling obsidian-and-violet wing-shard."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  xs = [-45.0, -24.0, 0.0, 24.0, 45.0]
  hws = [2.0, 11.5, 12.2, 10.0, 2.2]
  zs = [-2.5, 1.5, 3.0, 1.2, -2.0]
  pts_l = [(x,  hw, z - 0.8) for x, hw, z in zip(xs, hws, zs)]
  pts_c = [(x, 0.0, z + 0.6) for x, z in zip(xs, zs)]
  pts_r = [(x, -hw, z - 0.8) for x, hw, z in zip(xs, hws, zs)]
  m.merge(quad_strip(pts_l, pts_c, bone="body", part=MAT_SHARD,
                     flags=TRI_BOTH | TRI_SHINY, importance=2.6))
  m.merge(quad_strip(pts_c, pts_r, bone="body", part=MAT_SHARD,
                     flags=TRI_BOTH | TRI_SHINY, importance=2.6))
  m.merge(rod((-44.0, 0.0, -2.2), (43.0, 0.0, -1.8), r0=1.3, r1=0.5, sides=4,
              bone="body", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=False))

  anims = [
      AnimDef("glide", [{"body": (0.0, 0.0, 0.0)}, {"body": (4.0, -3.0, 0.0)}], ticks=14, loop=True),
  ]
  tags = [TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0))]
  return Figure("gull_feather", m, sk, paint_leviathan, anims, tags=tags,
                skin_size=128, radius=48.0, height=12.0)
