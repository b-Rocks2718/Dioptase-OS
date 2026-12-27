"""Shared builders for the eight OVERDRIVE 2 roadside props and station attendant.

Builds `cone`, `barrier`, `oil_drum`, `crate`, `petrol_pump`, `attendant`, `phone_box`,
and `sign_post`. Small repeated props stay ultra-lean (30-120 tris) with 64x64 or 128x128
skins; lit props (barrier lantern, burning drum, petrol pump globe, phone box light)
declare FigLamp tags so they glow cleanly in night scenes.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_BLINK, LAMP_CABIN, LAMP_TAIL,
    box, wedge, slab, rod, loft_path, revolve, quad_strip,
    sample_keyframes, add_breath, fbm3, smoothstep,
)

# Local prop material IDs.
P_MAIN = 1
P_ACCENT = 2
P_DARK = 3
P_METAL = 4
P_WOOD = 5
P_GLASS = 6
P_LAMP = 7
P_FLAME = 8
P_SKIN = 9
P_HAIR = 10
P_VEST = 11


def build_cone():
  """Build `cone`: weighted rubber-base traffic cone with reflective white bands (~36 tris)."""
  sk = Skeleton()
  sk.add("cone", "root", (0.0, 0.0, 0.06))
  m = Mesh()
  # Heavy dark square base.
  m.merge(box((0.0, 0.0, 0.03), (0.38, 0.38, 0.06), bone="cone", part=P_DARK, smooth=True))
  # 6-sided tapered orange cone body (0.76 m tall).
  m.merge(rod((0.0, 0.0, 0.06), (0.0, 0.0, 0.78), r0=0.14, r1=0.032, sides=6,
              cap_start=False, cap_end=True, bone="cone", part=P_MAIN, smooth=True, importance=1.6))

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    rgb[part == P_DARK] = np.array([0.10, 0.10, 0.12])
    is_c = (part == P_MAIN)
    if np.any(is_c):
      z = P[is_c, 2]
      stripe = ((z > 0.28) & (z < 0.40)) | ((z > 0.50) & (z < 0.62))
      rgb[is_c] = np.where(stripe[:, None], np.array([0.96, 0.96, 0.94]), np.array([0.96, 0.34, 0.08]))
      shine[is_c] = np.where(stripe, 20, 0).astype(np.uint8)
    rgb *= (1.0 - 0.18 * hidden[:, None])
    return np.clip(rgb, 0.0, 1.0), shine

  anims = [
      AnimDef("stand", [{}], ticks=8, loop=False),
      AnimDef("tipped", [{"cone": (0.0, 82.0, 12.0), "cone.pos": (0.0, 0.0, 0.10), "ground_z": 0.0}], ticks=6, loop=False),
  ]
  return Figure("cone", m, sk, paint, anims, skin_size=64, radius=0.22, height=0.78)


def build_barrier():
  """Build `barrier`: timber roadblock sawhorse with hand-painted board and warning lantern (~84 tris)."""
  sk = Skeleton()
  sk.add("frame", "root", (0.0, 0.0, 0.50))
  m = Mesh()

  # Four splayed timber A-frame legs (wider along y = road width 2.2 m).
  for sy in (0.90, -0.90):
    for sx in (1.0, -1.0):
      m.merge(slab((sx * 0.38, sy, 0.0), (sx * 0.05, sy, 1.05),
                   w0=0.09, t0=0.07, up_hint=(0, 1, 0), bone="frame", part=P_WOOD, smooth=True))

  # Main striped top barrier plank + lower hand-painted message board.
  m.merge(box((0.0, 0.0, 0.92), (0.08, 2.36, 0.24), bone="frame", part=P_MAIN, smooth=True, importance=2.0))
  m.merge(box((0.08, 0.0, 0.56), (0.05, 1.56, 0.30), bone="frame", part=P_ACCENT, smooth=True, importance=2.2))

  # Clamped amber roadwork warning lantern on left end (+y).
  m.merge(box((0.0, 0.98, 1.12), (0.14, 0.14, 0.16), bone="frame", part=P_LAMP,
              lamp="lamp", smooth=True, importance=1.4))

  tags = [TagDef("lamp", "frame", (0.0, 0.98, 1.14), (1, 0, 0))]
  lamps = [LampDef("lamp", (1.0, 0.62, 0.10), 0.32, LAMP_BLINK, mirrors=True)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n2 = fbm3(P, scale=14.0, octaves=2, seed=31)

    rgb[part == P_WOOD] = np.array([0.46, 0.34, 0.22]) + (n2[part == P_WOOD, None] - 0.5) * 0.10

    # Diagonal red/white hazard stripes on main top plank.
    is_m = (part == P_MAIN)
    if np.any(is_m):
      diag = np.sin((P[is_m, 1] + P[is_m, 2] * 0.85) * 14.0) > 0.0
      rgb[is_m] = np.where(diag[:, None], np.array([0.90, 0.20, 0.16]), np.array([0.94, 0.92, 0.86]))
      shine[is_m] = np.where(~diag, 16, 0).astype(np.uint8)

    # Hand-painted weathered plank board with dark painted hand-lettering bars.
    is_a = (part == P_ACCENT)
    if np.any(is_a):
      wood_w = np.array([0.84, 0.79, 0.66]) + (n2[is_a, None] - 0.5) * 0.08
      # Two hand-brushed dark text lines across the board (visually reads as hand-painted notice).
      y = P[is_a, 1]
      z = P[is_a, 2]
      row1 = (z > 0.59) & (z < 0.65) & (np.abs(y) < 0.62) & (np.sin(y * 38.0 + n2[is_a] * 3.0) > -0.25)
      row2 = (z > 0.47) & (z < 0.53) & (np.abs(y) < 0.52) & (np.sin(y * 44.0 + 1.5) > -0.20)
      ink = (row1 | row2) & (np.abs(N[is_a, 0]) > 0.5)
      rgb[is_a] = np.where(ink[:, None], np.array([0.16, 0.16, 0.20]), wood_w)

    rgb[part == P_LAMP] = np.array([1.0, 0.68, 0.12])
    rgb[part != P_LAMP] *= (1.0 - 0.22 * hidden[part != P_LAMP, None])
    return np.clip(rgb, 0.0, 1.0), shine

  anims = [
      AnimDef("stand", [{}], ticks=8, loop=False),
      AnimDef("broken", [{"frame": (0.0, -78.0, 8.0), "frame.pos": (-0.20, 0.0, -0.22), "ground_z": 0.0}], ticks=6, loop=False),
  ]
  return Figure("barrier", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=1.18, height=1.22)


def build_oil_drum():
  """Build `oil_drum`: rusted steel 200L drum burning with animated flame tongues (~76 tris)."""
  sk = Skeleton()
  sk.add("drum", "root", (0.0, 0.0, 0.46))
  sk.add("flame_a", "drum", (0.0, 0.0, 0.90))
  sk.add("flame_b", "drum", (0.0, 0.0, 0.90))
  m = Mesh()

  # Ribbed cylindrical steel barrel (8 sides, 0.92 m tall, 0.30 m radius).
  prof = [
      (0.30, 0.00), (0.30, 0.28), (0.32, 0.31), (0.30, 0.34),
      (0.30, 0.58), (0.32, 0.61), (0.30, 0.64), (0.30, 0.92),
  ]
  m.merge(revolve(prof, sides=8, axis="z", cap_start=False, cap_end=True,
                  bone="drum", part=P_MAIN, smooth=True, importance=1.4))

  # Crossed double-sided animated flame tongues rising out of the burning barrel!
  for ang_deg, bname, h_f, w_f in ((15.0, "flame_a", 0.62, 0.26), (105.0, "flame_b", 0.54, 0.23)):
    r = math.radians(ang_deg)
    ca, sa = math.cos(r), math.sin(r)
    pts_l = [(-ca * w_f, -sa * w_f, 0.88), (-ca * w_f * 0.62, -sa * w_f * 0.62, 0.88 + h_f * 0.55), (0.0, 0.0, 0.88 + h_f)]
    pts_r = [(ca * w_f, sa * w_f, 0.88), (ca * w_f * 0.62, sa * w_f * 0.62, 0.88 + h_f * 0.55), (0.0, 0.0, 0.88 + h_f)]
    m.merge(quad_strip(pts_l, pts_r, bone=bname, part=P_FLAME, flags=TRI_BOTH, smooth=True, importance=1.6))

  tags = [TagDef("fire", "drum", (0.0, 0.0, 1.15), (0, 0, 1))]
  lamps = [LampDef("fire", (1.0, 0.56, 0.14), 0.62, LAMP_CABIN, mirrors=True)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=5.5, octaves=3, seed=43)

    is_d = (part == P_MAIN)
    if np.any(is_d):
      # Rusted industrial steel with scorched black top & ember-lit interior rim!
      rust = smoothstep(0.35, 0.72, n1[is_d])
      base = np.array([0.24, 0.28, 0.30]) * (1.0 - rust[:, None]) + np.array([0.46, 0.24, 0.14]) * rust[:, None]
      scorch = smoothstep(0.68, 0.90, P[is_d, 2]) * 0.65
      top_cap = N[is_d, 2] > 0.75
      rgb[is_d] = np.where(top_cap[:, None], np.array([1.0, 0.42, 0.08]), base * (1.0 - scorch[:, None]))
      shine[is_d] = np.where(top_cap, 28, 0).astype(np.uint8)

    is_f = (part == P_FLAME)
    if np.any(is_f):
      t = np.clip((P[is_f, 2] - 0.88) / 0.60, 0.0, 1.0)
      core = np.array([1.0, 0.94, 0.42])
      tip = np.array([1.0, 0.28, 0.06])
      rgb[is_f] = core[None, :] * (1.0 - t[:, None]) + tip[None, :] * t[:, None]
      shine[is_f] = 31

    rgb[is_d] *= (1.0 - 0.20 * hidden[is_d, None])
    return np.clip(rgb, 0.0, 1.0), shine

  burn_poses = []
  for k in range(4):
    ph = 2.0 * math.pi * k / 4.0
    burn_poses.append({
        "flame_a": (math.sin(ph) * 14.0, math.cos(ph) * 12.0, k * 14.0),
        "flame_a.pos": (0.0, 0.0, math.sin(ph) * 0.04),
        "flame_b": (-math.cos(ph) * 16.0, math.sin(ph) * 14.0, -k * 12.0),
        "flame_b.pos": (0.0, 0.0, math.cos(ph) * 0.05),
    })
  anims = [AnimDef("stand", burn_poses, ticks=5, loop=True)]
  return Figure("oil_drum", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=0.34, height=1.50)


def build_crate():
  """Build `crate`: wooden harbour shipping crate with corner battens and diagonal brace (~36 tris)."""
  sk = Skeleton()
  sk.add("crate", "root", (0.0, 0.0, 0.46))
  m = Mesh()
  m.merge(box((0.0, 0.0, 0.46), (0.96, 0.92, 0.92), bone="crate", part=P_WOOD, smooth=False, importance=1.8))

  def paint(P, N, part, hidden):
    k = len(P)
    n2 = fbm3(P, scale=12.0, octaves=2, seed=53)
    base = np.array([0.60, 0.44, 0.26]) + (n2[:, None] - 0.5) * 0.09
    # Wooden frame border & diagonal brace painted sharply onto all 6 faces!
    ax = np.abs(P[:, 0]) / 0.48
    ay = np.abs(P[:, 1]) / 0.46
    az = np.abs(P[:, 2] - 0.46) / 0.46
    border = ((ax > 0.78) & (ay > 0.78)) | ((ax > 0.78) & (az > 0.78)) | ((ay > 0.78) & (az > 0.78))
    # Horizontal plank grooves.
    plank = np.abs(np.sin(P[:, 2] * 20.0)) < 0.08
    # Diagonal cross slat on side faces.
    diag = (np.abs(N[:, 2]) < 0.5) & (np.abs(P[:, 0] + P[:, 1] - (P[:, 2] - 0.46)) < 0.08)
    rgb = base.copy()
    rgb[border | diag] *= 1.15
    rgb[plank & ~border] *= 0.62
    rgb *= (1.0 - 0.20 * hidden[:, None])
    return np.clip(rgb, 0.0, 1.0), np.zeros(k, dtype=np.uint8)

  anims = [
      AnimDef("stand", [{}], ticks=8, loop=False),
      AnimDef("tipped", [{"crate": (22.0, 40.0, 18.0), "ground_z": 0.0}], ticks=6, loop=False),
  ]
  return Figure("crate", m, sk, paint, anims, skin_size=64, radius=0.56, height=0.92)


def build_petrol_pump():
  """Build `petrol_pump`: vintage roadside fuel pump with lit dial, glowing globe, and hose (~92 tris)."""
  sk = Skeleton()
  sk.add("pump", "root", (0.0, 0.0, 0.85))
  m = Mesh()

  # Plinth base + tall red-and-cream pump cabinet.
  m.merge(box((0.0, 0.0, 0.08), (0.64, 0.76, 0.16), bone="pump", part=P_DARK, smooth=True))
  m.merge(wedge((0.0, 0.0, 0.96), (0.48, 0.64, 1.60), top_scale=(0.86, 0.92),
                bone="pump", part=P_MAIN, flags=TRI_SHINY, smooth=False, importance=2.0))
  # Glowing round vintage glass globe atop the pump (6-sided lantern).
  m.merge(revolve([(0.06, 1.76), (0.20, 1.94), (0.18, 2.10), (0.04, 2.18)],
                  sides=6, axis="z", cap_start=False, cap_end=True,
                  bone="pump", part=P_LAMP, lamp="globe", smooth=True, importance=1.6))
  # Curved black fuel hose hanging down the +y side!
  hose_pts = [(0.04, 0.34, 1.32), (0.08, 0.50, 0.92), (0.04, 0.46, 0.52), (0.02, 0.34, 0.95)]
  m.merge(loft_path(hose_pts, [(0.028, 0.028, 5)] * 4, bone="pump", part=P_DARK, smooth=True, importance=0.6))

  tags = [TagDef("globe", "pump", (0.0, 0.0, 2.02), (0, 0, 1))]
  lamps = [LampDef("globe", (1.0, 0.88, 0.52), 0.48, LAMP_CABIN, mirrors=True)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    rgb[part == P_DARK] = np.array([0.12, 0.12, 0.14])
    is_m = (part == P_MAIN)
    if np.any(is_m):
      # Classic crimson enamel lower body (repaintable) + cream upper face + lit white price dial!
      z = P[is_m, 2]
      is_face = np.abs(N[is_m, 0]) > 0.5
      dial = is_face & (z > 1.10) & (z < 1.56) & (np.abs(P[is_m, 1]) < 0.22)
      cream_band = (z > 0.98) & (z < 1.66)
      base = np.where(cream_band[:, None], np.array([0.92, 0.89, 0.78]), np.array([0.78, 0.18, 0.14]))
      base = np.where(dial[:, None], np.array([1.0, 0.95, 0.74]), base)
      rgb[is_m] = base
      shine[is_m] = np.where(dial, 24, 0).astype(np.uint8)
      is_paint[is_m] = (~cream_band) & (~dial)

    rgb[part == P_LAMP] = np.array([1.0, 0.90, 0.58])
    rgb[part != P_LAMP] *= (1.0 - 0.18 * hidden[part != P_LAMP, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("petrol_pump", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=0.44, height=2.18)


def build_attendant():
  """Build `attendant`: station attendant who stands, raises his hand, and waves (~196 tris)."""
  sk = Skeleton()
  sk.add("pelvis", "root", (0.0, 0.0, 0.92))
  sk.add("torso", "pelvis", (0.0, 0.0, 1.02))
  sk.add("head", "torso", (0.0, 0.0, 1.52))
  sk.add("arm_l", "torso", (0.0, 0.25, 1.44))
  sk.add("forearm_l", "arm_l", (0.0, 0.27, 1.14))
  sk.add("arm_r", "torso", (0.0, -0.25, 1.44))
  sk.add("forearm_r", "arm_r", (0.0, -0.27, 1.14))
  sk.add("leg_l", "pelvis", (0.0, 0.11, 0.90))
  sk.add("leg_r", "pelvis", (0.0, -0.11, 0.90))

  m = Mesh()

  # Boots & boiler-suit legs.
  for sgn, bname in ((1.0, "leg_l"), (-1.0, "leg_r")):
    y = sgn * 0.11
    m.merge(slab((0.0, y, 0.92), (0.0, y, 0.12), w0=0.14, t0=0.15, w1=0.11, t1=0.11,
                 bone=bname, part=P_MAIN, smooth=True))
    m.merge(box((0.04, y, 0.06), (0.24, 0.11, 0.12), bone=bname, part=P_DARK, smooth=True))

  # Broad-shouldered station boiler suit torso with high-vis reflective stripes!
  m.merge(wedge((0.0, 0.0, 1.24), (0.24, 0.42, 0.56), top_scale=(0.95, 1.12),
                bone="torso", part=P_VEST, smooth=True, importance=1.6))

  # Head + peaked petrol-station cap!
  m.merge(wedge((0.0, 0.0, 1.62), (0.20, 0.18, 0.22), top_scale=(0.90, 0.90),
                bone="head", part=P_SKIN, smooth=True, importance=1.8))
  m.merge(wedge((0.03, 0.0, 1.74), (0.24, 0.20, 0.09), top_scale=(0.76, 0.86),
                bone="head", part=P_ACCENT, smooth=True, importance=1.2))

  # Left arm (relaxed at side) & right arm (articulates cleanly for raise & wave!).
  for sgn, ba, bf in ((1.0, "arm_l", "forearm_l"), (-1.0, "arm_r", "forearm_r")):
    y = sgn * 0.25
    m.merge(slab((0.0, y, 1.44), (0.0, y + sgn * 0.02, 1.14), w0=0.10, t0=0.10, w1=0.09, t1=0.09,
                 bone=ba, part=P_MAIN, smooth=True))
    m.merge(slab((0.0, y + sgn * 0.02, 1.14), (0.03, y + sgn * 0.02, 0.86), w0=0.085, t0=0.085, w1=0.07, t1=0.07,
                 bone=bf, part=P_MAIN, smooth=True))
    m.merge(box((0.04, y + sgn * 0.02, 0.81), (0.09, 0.08, 0.11), bone=bf, part=P_SKIN, smooth=True, importance=1.2))

  tags = [
      TagDef("eyes", "head", (0.11, 0.0, 1.65), (1, 0, 0)),
      TagDef("hand_r", "forearm_r", (0.04, -0.27, 0.80), (1, 0, 0)),
      TagDef("hand_l", "forearm_l", (0.04, 0.27, 0.80), (1, 0, 0)),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n2 = fbm3(P, scale=14.0, octaves=2, seed=89)

    rgb[part == P_MAIN] = np.array([0.20, 0.28, 0.42]) + (n2[part == P_MAIN, None] - 0.5) * 0.06
    rgb[part == P_DARK] = np.array([0.12, 0.11, 0.10])
    rgb[part == P_ACCENT] = np.array([0.74, 0.20, 0.18])
    rgb[part == P_SKIN] = np.array([0.82, 0.66, 0.54])

    # High-vis station vest with bright reflective yellow-lime horizontal band!
    is_v = (part == P_VEST)
    if np.any(is_v):
      z = P[is_v, 2]
      refl = (np.abs(z - 1.12) < 0.045) | (np.abs(z - 1.32) < 0.040)
      rgb[is_v] = np.where(refl[:, None], np.array([0.96, 0.94, 0.52]), np.array([0.22, 0.32, 0.48]))
      shine[is_v] = np.where(refl, 20, 0).astype(np.uint8)

    rgb *= (1.0 - 0.22 * hidden[:, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # 1. stand (4f gentle idle)
  stand_p = add_breath([{} for _ in range(4)], {"torso": (0.0, 2.0, 0.0), "arm_r": (-3.0, 0.0, 0.0)})
  # 2. raise (5f lifting right arm outward and high overhead in greeting!)
  # Arm hangs along -z; rot_x(-90) swings -z toward -y (outward right), rot_x(-152) raises high!
  raise_p = sample_keyframes([
      (0.0, {"arm_r": (0, 0, 0), "forearm_r": (0, 0, 0), "torso": (0, 0, 0)}),
      (0.45, {"arm_r": (-80, -16, 0), "forearm_r": (-24, -18, 0), "torso": (4, -3, 0), "head": (0, -4, 0)}),
      (1.0, {"arm_r": (-146, -14, 0), "forearm_r": (-16, -10, 0), "torso": (6, -5, 0), "head": (0, -6, 0)}),
  ], 5, loop=False)
  # 3. wave (6f friendly overhead wave!)
  wave_p = []
  for k in range(6):
    ph = 2.0 * math.pi * k / 6.0
    s = math.sin(ph)
    wave_p.append({
        "arm_r": (-146.0 + s * 16.0, -14.0, 0.0),
        "forearm_r": (-12.0 + s * 32.0, -8.0, 0.0),
        "torso": (5.0 + s * 3.0, -4.0, 0.0),
        "head": (0.0, -6.0, s * 6.0),
    })

  anims = [
      AnimDef("stand", stand_p, ticks=10, loop=True),
      AnimDef("raise", raise_p, ticks=6, loop=False),
      AnimDef("wave", wave_p, ticks=6, loop=True),
  ]
  return Figure("attendant", m, sk, paint, anims, tags=tags, skin_size=128, radius=0.38, height=1.80)


def build_phone_box():
  """Build `phone_box`: classic glowing glass roadside telephone kiosk (~112 tris)."""
  sk = Skeleton()
  sk.add("box", "root", (0.0, 0.0, 1.15))
  m = Mesh()

  hw = 0.48
  # Solid red plinth + domed roof cap + 4 corner posts.
  m.merge(box((0.0, 0.0, 0.18), (hw * 2.0, hw * 2.0, 0.36), bone="box", part=P_MAIN, flags=TRI_SHINY, smooth=True))
  m.merge(wedge((0.0, 0.0, 2.24), (hw * 2.08, hw * 2.08, 0.24), top_scale=(0.82, 0.82),
                bone="box", part=P_MAIN, flags=TRI_SHINY, smooth=True))
  for sx in (1.0, -1.0):
    for sy in (1.0, -1.0):
      m.merge(slab((sx * (hw - 0.04), sy * (hw - 0.04), 0.36),
                   (sx * (hw - 0.04), sy * (hw - 0.04), 2.12),
                   w0=0.08, t0=0.08, bone="box", part=P_MAIN, flags=TRI_SHINY, smooth=True))

  # Interior dark telephone shelf + warm overhead ceiling bulb (lit via `lamp`!).
  m.merge(box((-0.24, 0.0, 1.14), (0.30, 0.54, 0.32), bone="box", part=P_DARK, smooth=True))
  m.merge(box((0.0, 0.0, 2.02), (0.20, 0.20, 0.12), bone="box", part=P_LAMP, lamp="lamp", smooth=True))

  # Four TRI_GLASS paned walls around the kiosk!
  z0, z1 = 0.36, 2.12
  g = hw - 0.02
  # +x front, -x back, +y left, -y right.
  quads = [
      ((g, -g, z0), (g, -g, z1), (g, g, z1), (g, g, z0)),
      ((-g, g, z0), (-g, g, z1), (-g, -g, z1), (-g, -g, z0)),
      ((-g, g, z0), (g, g, z0), (g, g, z1), (-g, g, z1)),
      ((g, -g, z0), (-g, -g, z0), (-g, -g, z1), (g, -g, z1)),
  ]
  for p0, p1, p2, p3 in quads:
    ids = [m.add_vert(p, bone="box") for p in (p0, p1, p2, p3)]
    m.add_quad(ids[0], ids[1], ids[2], ids[3], part=P_GLASS, flags=TRI_GLASS | TRI_BOTH, importance=1.4)

  tags = [TagDef("lamp", "box", (0.0, 0.0, 1.92), (0, 0, -1))]
  lamps = [LampDef("lamp", (1.0, 0.86, 0.44), 0.56, LAMP_CABIN, mirrors=True)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    rgb[part == P_MAIN] = np.array([0.78, 0.14, 0.12])
    is_paint[part == P_MAIN] = True
    rgb[part == P_DARK] = np.array([0.14, 0.14, 0.18])
    rgb[part == P_LAMP] = np.array([1.0, 0.90, 0.54])

    # Warm lit paned glass mullions.
    is_g = (part == P_GLASS)
    if np.any(is_g):
      z = P[is_g, 2]
      bar = (np.abs(((z - 0.36) % 0.44) - 0.02) < 0.025)
      rgb[is_g] = np.where(bar[:, None], np.array([0.62, 0.14, 0.12]), np.array([0.82, 0.72, 0.44]))
      shine[is_g] = np.where(~bar, 16, 0).astype(np.uint8)

    rgb[part != P_LAMP] *= (1.0 - 0.18 * hidden[part != P_LAMP, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("phone_box", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=0.62, height=2.36)


def build_sign_post():
  """Build `sign_post`: steel roadside sign post with directional chevron board and reflector (~48 tris)."""
  sk = Skeleton()
  sk.add("post", "root", (0.0, 0.0, 1.20))
  m = Mesh()

  # Concrete footing + tall 2.6 m steel post.
  m.merge(box((0.0, 0.0, 0.12), (0.28, 0.28, 0.24), bone="post", part=P_DARK, smooth=True))
  m.merge(rod((0.0, 0.0, 0.24), (0.0, 0.0, 2.55), r0=0.048, r1=0.044, sides=5,
              cap_start=False, cap_end=True, bone="post", part=P_METAL, smooth=True))
  # Wide highway signboard facing -x (toward approaching driver!).
  m.merge(box((-0.07, 0.0, 2.08), (0.05, 1.38, 0.68), bone="post", part=P_MAIN,
              flags=TRI_SHINY, smooth=False, importance=2.4))
  # Small glowing red road-edge reflector stud halfway up the post.
  m.merge(box((-0.06, 0.0, 0.96), (0.04, 0.10, 0.14), bone="post", part=P_LAMP,
              lamp="reflector", smooth=True, importance=1.0))

  tags = [TagDef("reflector", "post", (-0.09, 0.0, 0.96), (-1, 0, 0))]
  lamps = [LampDef("reflector", (1.0, 0.20, 0.12), 0.18, LAMP_TAIL, mirrors=False)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    rgb[part == P_DARK] = np.array([0.46, 0.46, 0.48])
    rgb[part == P_METAL] = np.array([0.66, 0.68, 0.72])
    rgb[part == P_LAMP] = np.array([1.0, 0.22, 0.14])

    is_s = (part == P_MAIN)
    if np.any(is_s):
      front = N[is_s, 0] < -0.5
      y = P[is_s, 1]
      z = P[is_s, 2] - 2.08
      border = (np.abs(y) > 0.61) | (np.abs(z) > 0.27)
      # Crisp white directional arrow + text bars on coastal motorway blue board!
      arrow = (np.abs(z) < 0.055) & (y > -0.45) & (y < 0.45)
      tip = (y > 0.22) & (y < 0.48) & (np.abs(z) < (0.48 - y) * 0.95)
      bar = (z > 0.10) & (z < 0.18) & (y > -0.44) & (y < 0.22)
      white = front & (border | arrow | tip | bar)
      blue = np.array([0.14, 0.34, 0.66])
      back = np.array([0.46, 0.48, 0.50])
      c = np.where(front[:, None], blue, back)
      c = np.where(white[:, None], np.array([0.96, 0.96, 0.94]), c)
      rgb[is_s] = c
      shine[is_s] = np.where(white, 20, 0).astype(np.uint8)
      is_paint[is_s] = front & (~white)

    rgb[part != P_LAMP] *= (1.0 - 0.16 * hidden[part != P_LAMP, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  anims = [
      AnimDef("stand", [{}], ticks=8, loop=False),
      AnimDef("bent", [{"post": (0.0, -34.0, 0.0), "post.pos": (0.18, 0.0, -0.10)}], ticks=6, loop=False),
  ]
  return Figure("sign_post", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=0.45, height=2.56)
