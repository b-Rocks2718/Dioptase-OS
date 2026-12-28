"""Sculpt and animate the Warden (90 m alien colossus, 9 jointed obsidian figures).

Joints and exact measures (standing height = 22 + 20 + 28 + 20 = 90.0 m):
  king_body    Armoured obsidian torso, origin at pelvis center (0, 0, 0), height 28.0 m up
               to neck (+z). Joint tags: `hip_l (0, +7.5, 0)`, `hip_r (0, -7.5, 0)`,
               `shoulder_l (0, +13.5, 24.5)`, `shoulder_r (0, -13.5, 24.5)`,
               `neck (0, 0, 28.0)`, `key (-9.5, 0, 15.5)`.
  king_head    Horned faceless obsidian helm with blazing violet visor slit. Joint `neck` at
               (0, 0, 0); height 20.0 m along +z to `top (0, 0, 20.0)`.
  king_arm_a   Symmetric upper arm obsidian carapace & pauldron (left & right). Joint
               `shoulder` at (0, 0, 0), length 16.0 m along -z to `elbow (0, 0, -16.0)`.
  king_arm_b   Symmetric forearm gauntlet + clawed alien hand (left & right). Joint `elbow`
               at (0, 0, 0), length 16.0 m along -z to `hand (0, 0, -16.0)`. Poses: `fist`,
               `open`.
  king_leg_a   Obsidian upper thigh greave. Joint `hip` at (0, 0, 0), length 20.0 m along -z
               to `knee (0, 0, -20.0)`.
  king_leg_b   Lower shin armour + clawed stride foot (+x toe). Joint `knee` at (0, 0, 0),
               length 22.0 m along -z to flat sole `foot (0, 0, -22.0)`.
  king_sword   Plasma energy greatsword. Joint `grip` at (0, 0, 0), length 56.0 m along +x to
               `tip (56.0, 0, 0)`.
  king_shield  Faceted obsidian aegis shield (diameter 30.0 m) with radiating violet energy
               ribs on the front (+x) face. Joint `grip` at (0, 0, 0).
  king_key     Three-bladed luminous violet energy core rotor (34.0 m across). Joint `shaft`
               at (0, 0, 0), extends 14.0 m along -x, rotates around x.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    TRI_BOTH, TRI_SHINY,
    loft, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_OBSIDIAN = 1
MAT_CARAPACE = 2
MAT_DARK_CORE = 3
MAT_CRIMSON_TRIM = 4
MAT_VIOLET_GLOW = 5
MAT_VISOR = 6
MAT_PLASMA_BLADE = 7
MAT_SHIELD_FACE = 8
MAT_SHIELD_RIM = 9


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _paint_king(P, N, part, hidden):
  """3D surface shader for glossy obsidian plates, crimson-violet seams, visor, and plasma blade."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)

  g = fbm3(P, scale=0.085, octaves=3, seed=37)
  fine = fbm3(P, scale=0.28, octaves=2, seed=61)

  # Rim highlight helper so near-black obsidian armour reads sharply against dark terrain.
  rim_edge = smoothstep(0.55, 0.92, np.abs(N[:, 0]) * 0.45 + np.abs(N[:, 1]) * 0.55)
  seam_x = _falloff(0.25, 0.80, np.abs(P[:, 0]))

  # Primary glossy near-black obsidian chest & limb plates with subtle deep-violet veins.
  m_obs = part == MAT_OBSIDIAN
  if np.any(m_obs):
    po = P[m_obs]
    base = np.array([0.04, 0.04, 0.07])[None, :] * (0.85 + 0.30 * fine[m_obs, None])
    edge = np.array([0.24, 0.22, 0.36])[None, :] * (rim_edge[m_obs, None] * 0.56)
    v_line = _falloff(0.45, 1.05, np.abs(np.abs(po[:, 1]) - (po[:, 2] - 8.5) * 0.62))
    v_mask = v_line * smoothstep(8.0, 11.0, po[:, 2]) * _falloff(21.5, 24.5, po[:, 2])
    vein = np.clip(np.maximum(v_mask, seam_x[m_obs] * 0.35), 0.0, 1.0)
    col = base + edge
    col = col * (1.0 - vein[:, None] * 0.78) + np.array([0.50, 0.09, 0.62])[None, :] * (vein[:, None] * 0.78)
    rgb[m_obs] = col * (1.0 - hidden[m_obs, None] * 0.25)
    shine[m_obs] = np.where(vein > 0.45, 18, 0).astype(np.uint8)

  # Secondary dark slate-obsidian leg/lower plates with narrow deep-violet channel seams.
  m_car = part == MAT_CARAPACE
  if np.any(m_car):
    pc = P[m_car]
    base = np.array([0.06, 0.06, 0.10])[None, :] * (0.85 + 0.28 * g[m_car, None])
    edge = np.array([0.22, 0.20, 0.34])[None, :] * (rim_edge[m_car, None] * 0.46)
    stripe = _falloff(0.28, 0.72, np.abs(pc[:, 0])) * smoothstep(0.45, 0.82, np.abs(N[m_car, 1]))
    col = (base + edge) * (1.0 - stripe[:, None] * 0.80) + np.array([0.48, 0.08, 0.58])[None, :] * (stripe[:, None] * 0.80)
    rgb[m_car] = col * (1.0 - hidden[m_car, None] * 0.25)
    shine[m_car] = np.where(stripe > 0.45, 16, 0).astype(np.uint8)

  # Deep near-black recessed joints, crown horns, and claws with silver-slate edge glint.
  m_dk = part == MAT_DARK_CORE
  if np.any(m_dk):
    base = np.array([0.04, 0.04, 0.07])[None, :] * (0.84 + 0.30 * fine[m_dk, None])
    edge = np.array([0.26, 0.24, 0.38])[None, :] * (rim_edge[m_dk, None] * 0.58)
    rgb[m_dk] = (base + edge) * (1.0 - hidden[m_dk, None] * 0.22)

  # Deep plum-obsidian armour trim (pauldrons, waist conduit, hilt, rotor hub).
  m_cr = part == MAT_CRIMSON_TRIM
  if np.any(m_cr):
    c0 = np.array([0.16, 0.04, 0.22])
    c1 = np.array([0.46, 0.09, 0.56])
    k = np.clip(0.32 + 0.48 * g[m_cr] + 0.20 * fine[m_cr], 0.0, 1.0)
    rgb[m_cr] = (c0[None, :] * (1.0 - k[:, None]) + c1[None, :] * k[:, None]) * (1.0 - hidden[m_cr, None] * 0.22)
    shine[m_cr] = 12

  # Pure luminous violet-white cores (what one shoots: rotor core, chest core, crown gem).
  m_vg = part == MAT_VIOLET_GLOW
  if np.any(m_vg):
    c0 = np.array([0.64, 0.16, 0.88])
    c1 = np.array([0.98, 0.84, 1.00])
    k = np.clip(0.35 + 0.45 * fine[m_vg] + 0.20 * rim_edge[m_vg], 0.0, 1.0)
    rgb[m_vg] = c0[None, :] * (1.0 - k[:, None]) + c1[None, :] * k[:, None]
    shine[m_vg] = 29

  # Faceless obsidian helm with a blazing horizontal violet-white visor slit on +x.
  m_vis = part == MAT_VISOR
  if np.any(m_vis):
    pf = P[m_vis]
    nf = N[m_vis]
    front = smoothstep(0.15, 0.50, nf[:, 0])
    base = np.array([0.05, 0.04, 0.09])[None, :] * (0.85 + 0.25 * g[m_vis, None])
    edge = np.array([0.24, 0.22, 0.38])[None, :] * (rim_edge[m_vis, None] * 0.50)
    z_slit = 5.6 + 0.24 * np.abs(pf[:, 1])
    slit = _falloff(0.42, 0.95, np.abs(pf[:, 2] - z_slit)) * _falloff(3.4, 4.6, np.abs(pf[:, 1])) * front
    crown_v = _falloff(0.28, 0.70, np.abs(pf[:, 1])) * smoothstep(6.2, 7.2, pf[:, 2]) * front
    glow = np.clip(np.maximum(slit, crown_v * 0.65), 0.0, 1.0)
    col = (base + edge) * (1.0 - glow[:, None]) + np.array([0.98, 0.78, 1.00])[None, :] * glow[:, None]
    rgb[m_vis] = col * (1.0 - hidden[m_vis, None] * 0.20)
    shine[m_vis] = np.where(glow > 0.25, 31, 0).astype(np.uint8)

  # Plasma energy greatsword blade: deep-violet edge framing a razor-bright white-violet spine.
  m_bl = part == MAT_PLASMA_BLADE
  if np.any(m_bl):
    pb = P[m_bl]
    spine = _falloff(0.45, 1.8, np.abs(pb[:, 1]))
    c_edge = np.array([0.52, 0.10, 0.68])
    c_core = np.array([0.98, 0.88, 1.00])
    rgb[m_bl] = c_edge[None, :] * (1.0 - spine[:, None]) + c_core[None, :] * spine[:, None]
    shine[m_bl] = np.where(spine > 0.35, 31, 20).astype(np.uint8)

  # Round shield of dark faceted obsidian crystal with subtle deep-violet energy lattice
  # (flares cleanly when king.c applies its hit/throw tint!).
  m_sf = part == MAT_SHIELD_FACE
  if np.any(m_sf):
    ps = P[m_sf]
    r = np.hypot(ps[:, 1], ps[:, 2])
    ang = np.arctan2(ps[:, 2], ps[:, 1])
    base_s = np.array([0.05, 0.04, 0.10])[None, :] * (0.82 + 0.32 * g[m_sf, None])
    facet = np.array([0.14, 0.12, 0.24])[None, :] * (0.5 + 0.5 * np.sin(ang * 6.0))[:, None] * 0.55
    ring_out = _falloff(0.40, 1.00, np.abs(r - 12.2))
    ring_in = _falloff(0.38, 0.95, np.abs(r - 4.6))
    spoke = smoothstep(0.92, 0.98, np.cos(6.0 * ang)) * smoothstep(2.4, 4.5, r) * _falloff(12.0, 12.8, r)
    core = _falloff(1.2, 2.4, r)
    front = smoothstep(0.20, 0.65, N[m_sf, 0])
    glow = np.clip(np.maximum.reduce([ring_out * 0.7, ring_in * 0.8, spoke * 0.65, core]), 0.0, 1.0) * front
    c_vein = np.array([0.54, 0.12, 0.72])
    c_core = np.array([0.96, 0.78, 1.00])
    c_g = c_vein[None, :] * (1.0 - core[:, None]) + c_core[None, :] * core[:, None]
    rgb[m_sf] = (base_s + facet) * (1.0 - glow[:, None]) + c_g * glow[:, None]
    shine[m_sf] = np.where(core * front > 0.35, 30, np.where(glow > 0.35, 16, 0)).astype(np.uint8)

  m_sr = part == MAT_SHIELD_RIM
  if np.any(m_sr):
    rgb[m_sr] = np.array([0.14, 0.08, 0.22])[None, :] * (0.86 + 0.24 * g[m_sr, None])
    shine[m_sr] = 10

  return np.clip(rgb, 0.0, 1.0), shine, opaque


def build_king_body():
  """Build `king_body`: 28 m obsidian alien war-torso with hip, shoulder, neck, and rotor tags."""
  sk = Skeleton()
  m = Mesh()

  # Angular sculpted obsidian carapace chest, tapered alien waist, and split armoured hip tassets.
  stations = [
      (-6.0,  7.4, 12.6),  # flared obsidian battle-tasset skirt
      ( 0.0,  7.0, 10.4),  # hip / pelvis origin z = 0
      ( 6.5,  6.4,  8.8),  # narrow armoured waist
      (16.0,  9.2, 13.4),  # broad angular alien chest
      (24.0,  8.8, 14.2),  # sweeping armoured shoulder mantle
      (27.5,  5.6,  6.8),  # high obsidian gorget collar
      (29.5,  4.8,  5.2),  # collar lip
  ]
  rings = []
  for z, rx, ry in stations:
    ring = []
    for k in range(10):
      ang = 2.0 * math.pi * k / 10.0
      # Subtle angular facet flare along the front sternum (+x) and dorsal spine (-x).
      r_fac = 1.12 if (k in (0, 5)) else 1.0
      ring.append((rx * r_fac * math.cos(ang), ry * math.sin(ang), z))
    rings.append(ring)
  m.merge(loft(rings, cap_start=True, cap_end=True, part=MAT_OBSIDIAN,
               flags=TRI_SHINY, smooth=True, importance=2.4))

  # Crimson-violet energy conduit belt + blazing chest reactor core diamond on +x sternum.
  m.merge(revolve([(9.8, 4.8), (10.2, 5.3), (10.2, 7.5), (9.8, 8.0)],
                  sides=10, part=MAT_CRIMSON_TRIM, flags=TRI_SHINY, smooth=True, importance=1.2))
  m.merge(wedge((9.4, 0.0, 16.8), (2.8, 5.4, 7.2), top_scale=(0.55, 0.55),
                part=MAT_VIOLET_GLOW, flags=TRI_SHINY, smooth=False, importance=1.4))

  # Back rotor power collar at x = -8.6, z = 15.5 (mounts `king_key` energy rotor).
  m.merge(rod((-7.0, 0.0, 15.5), (-10.2, 0.0, 15.5), r0=3.0, r1=2.6, sides=6,
              part=MAT_CRIMSON_TRIM, flags=TRI_SHINY, smooth=True))

  tags = [
      TagDef("hip_l", "root", (0.0, 7.5, 0.0), (0.0, 0.0, -1.0)),
      TagDef("hip_r", "root", (0.0, -7.5, 0.0), (0.0, 0.0, -1.0)),
      TagDef("shoulder_l", "root", (0.0, 13.5, 24.5), (0.0, 0.0, -1.0)),
      TagDef("shoulder_r", "root", (0.0, -13.5, 24.5), (0.0, 0.0, -1.0)),
      TagDef("neck", "root", (0.0, 0.0, 28.0), (0.0, 0.0, 1.0)),
      TagDef("key", "root", (-9.5, 0.0, 15.5), (-1.0, 0.0, 0.0)),
  ]
  return Figure("king_body", m, sk, _paint_king, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=128, radius=16.0, height=36.0)


def build_king_head():
  """Build `king_head`: 20 m horned faceless obsidian helm with blazing violet visor slit."""
  sk = Skeleton()
  m = Mesh()

  # Sleek angular obsidian helm head (z = 0 to 11.4 m) with glowing violet visor slit on +x.
  m.merge(revolve([
      (3.6, 0.0), (4.8, 1.6), (6.0, 4.8), (6.2, 7.8), (5.0, 10.4), (3.4, 11.6),
  ], sides=8, part=MAT_VISOR, flags=TRI_SHINY, smooth=True, importance=3.4))

  # Crown of 5 swept obsidian horns rising to z = 20.0 m (two tall outer horns, two cheek
  # horns, and one central spire crest) framing the blazing violet brow jewel!
  m.merge(wedge((-0.8, 0.0, 14.8), (8.6, 2.0, 9.6), top_scale=(0.45, 0.22),
                part=MAT_DARK_CORE, flags=TRI_SHINY, smooth=False, importance=1.4))
  for sgn in (1.0, -1.0):
    m.merge(rod((0.4, sgn * 3.8, 9.2), (-2.0, sgn * 8.2, 15.6), r0=1.7, r1=1.2, sides=5,
                part=MAT_DARK_CORE, flags=TRI_SHINY, smooth=True, importance=1.2))
    m.merge(rod((-2.0, sgn * 8.2, 15.6), (1.8, sgn * 5.6, 20.2), r0=1.2, r1=0.25, sides=5,
                part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=True, importance=1.0))
    # Secondary lower crown horn curving outward & upward behind the temples.
    m.merge(rod((-1.2, sgn * 4.4, 7.6), (-4.2, sgn * 9.0, 13.8), r0=1.3, r1=0.22, sides=4,
                part=MAT_DARK_CORE, flags=TRI_SHINY, smooth=True, importance=0.8))

  # Glowing violet crown jewel shard nestled between the obsidian horns.
  m.merge(wedge((3.8, 0.0, 13.6), (2.4, 2.4, 5.2), top_scale=(0.35, 0.35),
                part=MAT_VIOLET_GLOW, flags=TRI_SHINY, smooth=False, importance=1.1))

  tags = [
      TagDef("neck", "root", (0.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
      TagDef("top", "root", (0.0, 0.0, 20.0), (0.0, 0.0, 1.0)),
  ]
  return Figure("king_head", m, sk, _paint_king, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=128, radius=9.5, height=20.2)


def build_king_arm_a():
  """Build `king_arm_a`: symmetric 16 m obsidian upper arm & spiked pauldron (both sides)."""
  sk = Skeleton()
  m = Mesh()

  # Faceted obsidian upper arm down to elbow at z = -16.0.
  m.merge(revolve([
      (0.2, 3.8), (4.8, 2.2), (5.0, 0.0), (4.4, -7.0), (3.8, -14.0), (3.2, -16.2), (0.2, -16.8),
  ], sides=6, part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=True, importance=1.8))
  # Swept crimson-rimmed alien shoulder pauldron cowl.
  m.merge(revolve([
      (5.6, 1.2), (6.0, 2.6), (4.8, 4.2), (0.4, 4.8),
  ], sides=6, part=MAT_CRIMSON_TRIM, flags=TRI_SHINY, smooth=True, importance=1.2))

  tags = [
      TagDef("shoulder", "root", (0.0, 0.0, 0.0), (0.0, 0.0, -1.0)),
      TagDef("elbow", "root", (0.0, 0.0, -16.0), (0.0, 0.0, -1.0)),
  ]
  return Figure("king_arm_a", m, sk, _paint_king, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=6.4, height=21.6)


def build_king_arm_b():
  """Build `king_arm_b`: symmetric 16 m obsidian forearm gauntlet and clawed hand (fist & open)."""
  sk = Skeleton()
  sk.add("arm", "root", (0.0, 0.0, 0.0))
  sk.add("hand", "arm", (0.0, 0.0, -13.0))
  m = Mesh()

  # Faceted obsidian forearm (z = 0 to -10.5) + glowing crimson-violet wrist collar (-10.5 to -13.0).
  m.merge(revolve([
      (0.2, 2.0), (3.7, 0.8), (3.9, -2.0), (3.4, -10.5),
  ], sides=6, bone="arm", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=True, importance=1.6))
  m.merge(revolve([
      (4.1, -10.2), (4.3, -12.8), (2.9, -13.2),
  ], sides=6, bone="arm", part=MAT_CRIMSON_TRIM, flags=TRI_SHINY, smooth=True, importance=1.0))

  # Angular clawed obsidian gauntlet hand (grip center at z = -16.0).
  m.merge(wedge((0.6, 0.0, -15.4), (5.0, 3.8, 4.6), top_scale=(0.76, 0.84),
                bone="hand", part=MAT_DARK_CORE, flags=TRI_SHINY, smooth=False, importance=1.2))

  anims = [
      AnimDef("fist", [{}], ticks=12, loop=True),
      AnimDef("open", [{"hand": (0.0, -28.0, 0.0)}], ticks=12, loop=False),
  ]
  tags = [
      TagDef("elbow", "arm", (0.0, 0.0, 0.0), (0.0, 0.0, -1.0)),
      TagDef("hand", "hand", (0.0, 0.0, -16.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("king_arm_b", m, sk, _paint_king, anims, tags=tags,
                skin_size=64, radius=5.5, height=19.5)


def build_king_leg_a():
  """Build `king_leg_a`: 20 m obsidian thigh greave with violet seam (hip at 0, knee at -20 m)."""
  sk = Skeleton()
  m = Mesh()

  m.merge(revolve([
      (0.2, 3.2), (5.4, 1.2), (5.8, -2.0), (5.2, -11.0), (4.4, -19.5), (3.6, -21.0), (0.2, -21.5),
  ], sides=6, part=MAT_CARAPACE, flags=TRI_SHINY, smooth=True, importance=2.0))

  tags = [
      TagDef("hip", "root", (0.0, 0.0, 0.0), (0.0, 0.0, -1.0)),
      TagDef("knee", "root", (0.0, 0.0, -20.0), (0.0, 0.0, -1.0)),
  ]
  return Figure("king_leg_a", m, sk, _paint_king, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=6.5, height=25.0)


def build_king_leg_b():
  """Build `king_leg_b`: 22 m obsidian shin greave and clawed stride foot (knee 0, sole -22 m)."""
  sk = Skeleton()
  m = Mesh()

  # Upper obsidian shin down to crimson knee-cuff at z = -8.0.
  m.merge(revolve([
      (0.2, 2.5), (4.3, 0.8), (4.5, -2.0), (4.1, -8.5),
  ], sides=6, part=MAT_CARAPACE, flags=TRI_SHINY, smooth=True, importance=1.4))
  m.merge(revolve([
      (4.8, -7.8), (4.9, -9.2), (4.4, -9.4),
  ], sides=6, part=MAT_CRIMSON_TRIM, flags=TRI_SHINY, smooth=True, importance=0.8))
  m.merge(revolve([
      (4.4, -9.0), (4.2, -16.5), (4.6, -21.6), (4.2, -22.0),
  ], sides=6, part=MAT_DARK_CORE, flags=TRI_SHINY, smooth=True, importance=1.6))
  # Angular forward talon boot (+x toe reaching x = +9.2 m, resting flat at z = -22.0).
  m.merge(wedge((3.2, 0.0, -19.5), (12.0, 7.8, 5.0), top_scale=(0.68, 0.78),
                part=MAT_DARK_CORE, flags=TRI_SHINY, smooth=False, importance=1.5))

  tags = [
      TagDef("knee", "root", (0.0, 0.0, 0.0), (0.0, 0.0, -1.0)),
      TagDef("foot", "root", (0.0, 0.0, -22.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("king_leg_b", m, sk, _paint_king, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=9.5, height=24.5)


def build_king_sword():
  """Build `king_sword`: 56 m violet plasma energy greatsword (grip at origin, tip at +56 m)."""
  sk = Skeleton()
  m = Mesh()

  # Dark obsidian grip (-7.5 to +3.8), pommel shard, and swept forked crossguard at x = +4.2.
  m.merge(rod((-7.5, 0.0, 0.0), (3.8, 0.0, 0.0), r0=1.6, r1=1.4, sides=6,
              part=MAT_DARK_CORE, flags=TRI_SHINY, smooth=True))
  m.merge(box((-8.0, 0.0, 0.0), (2.8, 3.4, 3.4), part=MAT_CRIMSON_TRIM, flags=TRI_SHINY, smooth=False))
  for sgn in (1.0, -1.0):
    m.merge(rod((3.8, 0.0, 0.0), (6.4, sgn * 8.5, 0.0), r0=1.6, r1=0.65, sides=4,
                part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=True, importance=1.0))

  # Blazing faceted plasma energy blade (+4.8 to +56.0 m) — unmistakably luminous at 300 m!
  blade_stations = [
      (4.8,  4.2, 1.4),
      (22.0, 3.9, 1.25),
      (44.0, 3.1, 0.95),
      (52.0, 2.0, 0.65),
      (56.0, 0.15, 0.15),
  ]
  rings = [
      [(x, wy, 0.0), (x, 0.0, wz), (x, -wy, 0.0), (x, 0.0, -wz)]
      for (x, wy, wz) in blade_stations
  ]
  m.merge(loft(rings, cap_start=True, cap_end=False, part=MAT_PLASMA_BLADE,
               flags=TRI_SHINY, smooth=False, importance=2.4))

  tags = [
      TagDef("grip", "root", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("tip", "root", (56.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("king_sword", m, sk, _paint_king, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=64, radius=56.0, height=17.0)


def build_king_shield():
  """Build `king_shield`: 30 m faceted obsidian aegis shield with violet energy triad on +x."""
  sk = Skeleton()
  m = Mesh()

  r_outer = 15.0
  n = 12
  fm = Mesh()
  v_ctr = fm.add_vert((3.6, 0.0, 0.0))
  r_mid = [fm.add_vert((2.8, math.cos(2.0 * math.pi * k / n) * 8.2,
                        math.sin(2.0 * math.pi * k / n) * 8.2)) for k in range(n)]
  r_out = [fm.add_vert((1.2, math.cos(2.0 * math.pi * k / n) * r_outer,
                        math.sin(2.0 * math.pi * k / n) * r_outer)) for k in range(n)]
  for k in range(n):
    k2 = (k + 1) % n
    fm.add_tri(v_ctr, r_mid[k2], r_mid[k], part=MAT_SHIELD_FACE, flags=TRI_SHINY, importance=4.5)
    fm.add_quad(r_mid[k], r_mid[k2], r_out[k2], r_out[k], part=MAT_SHIELD_FACE, flags=TRI_SHINY, importance=4.5)
  fm.ensure_outward_from((-20.0, 0.0, 0.0))
  m.merge(fm)

  # Faceted obsidian-violet bevel rim & dark rear grip bar at (0, 0, 0).
  ring_f = [(1.2, math.cos(2.0 * math.pi * k / n) * r_outer, math.sin(2.0 * math.pi * k / n) * r_outer) for k in range(n)]
  ring_b = [(0.0, math.cos(2.0 * math.pi * k / n) * (r_outer - 0.5), math.sin(2.0 * math.pi * k / n) * (r_outer - 0.5)) for k in range(n)]
  m.merge(loft([ring_f, ring_b], cap_start=False, cap_end=True,
               part=MAT_SHIELD_RIM, flags=TRI_SHINY, smooth=True, importance=1.0))
  m.merge(rod((-0.8, 0.0, -4.5), (-0.8, 0.0, 4.5), r0=0.8, r1=0.8, sides=4,
              part=MAT_DARK_CORE, smooth=True))

  tags = [
      TagDef("grip", "root", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("face", "root", (3.6, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("king_shield", m, sk, _paint_king, [AnimDef("stand", [{}], ticks=12)],
                tags=tags, skin_size=128, radius=15.5, height=30.0)


def build_king_key():
  """Build `king_key`: spinning 3-bladed violet energy core rotor (34 m across).

  Joint: origin (0, 0, 0) plugs into `king_body`'s `key` tag; extends 14.0 m along -x and
  rotates around x. Three sweeping obsidian-and-plasma rotor vanes span 34.0 m across.
  """
  sk = Skeleton()
  sk.add("key", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Central dark obsidian rotor drive shaft & glowing violet reactor core orb along -x.
  m.merge(rod((0.0, 0.0, 0.0), (-14.0, 0.0, 0.0), r0=2.2, r1=2.6, sides=6,
              bone="key", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=True, importance=1.4))
  m.merge(rod((-9.2, 0.0, 0.0), (-12.0, 0.0, 0.0), r0=2.8, r1=4.2, sides=8,
              bone="key", part=MAT_VIOLET_GLOW, flags=TRI_SHINY, smooth=True, importance=1.4))
  m.merge(rod((-12.0, 0.0, 0.0), (-14.6, 0.0, 0.0), r0=4.2, r1=2.2, sides=8,
              bone="key", part=MAT_VIOLET_GLOW, flags=TRI_SHINY, smooth=True, importance=1.4))

  # Three sweeping curved obsidian-framed plasma rotor vanes spaced 120 deg around the X-axis.
  for bi in range(3):
    a0 = bi * (2.0 * math.pi / 3.0)
    ca, sa = math.cos(a0), math.sin(a0)
    ta, tb = -sa, ca  # tangential unit vector in YZ plane
    # Glowing plasma vane blade (radius 3.2 -> 17.0 m, canted for turbine silhouette).
    pts_f = [
        (-7.4,  ca * 3.2 + ta * 1.4,  sa * 3.2 + tb * 1.4),
        (-6.2,  ca * 10.5 + ta * 3.2, sa * 10.5 + tb * 3.2),
        (-8.6,  ca * 17.0 + ta * 1.8, sa * 17.0 + tb * 1.8),
    ]
    pts_b = [
        (-13.8, ca * 3.2 - ta * 1.4,  sa * 3.2 - tb * 1.4),
        (-14.6, ca * 10.5 - ta * 3.2, sa * 10.5 - tb * 3.2),
        (-12.6, ca * 17.0 - ta * 1.8, sa * 17.0 - tb * 1.8),
    ]
    m.merge(quad_strip(pts_f, pts_b, bone="key", part=MAT_VIOLET_GLOW,
                       flags=TRI_SHINY | TRI_BOTH, importance=2.0))
    # Dark obsidian leading spar bracing each rotor vane.
    m.merge(rod((-9.5, ca * 2.6, sa * 2.6), (-10.6, ca * 17.2, sa * 17.2), r0=1.0, r1=0.6, sides=4,
                bone="key", part=MAT_OBSIDIAN, flags=TRI_SHINY, smooth=True))

  turn_poses = [{"key": (k * 45.0, 0.0, 0.0)} for k in range(4)]
  anims = [
      AnimDef("stand", [{}], ticks=12, loop=True),
      AnimDef("turn", turn_poses, ticks=8, loop=True),
  ]
  tags = [
      TagDef("shaft", "key", (0.0, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("end", "key", (-14.0, 0.0, 0.0), (-1.0, 0.0, 0.0)),
  ]
  return Figure("king_key", m, sk, _paint_king, anims, tags=tags,
                skin_size=64, radius=18.0, height=34.0)
