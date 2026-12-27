"""Sculpt and animate `bigdog`: the colossal 3.2 m first-try hound of the mine.

Built from massive quarry boulders shingled with overlapping slate fur slabs, a bent
mine rail and splintered timbers jutting from its back, a spoked iron ore-cart wheel
worn around its neck as a collar, a glowing crystal core exposed between its shoulder
blades, huge crooked chalk eyes, and a towering fifth leg wagging behind.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    stone, wedge, slab, rod, box,
    sample_keyframes, add_breath, add_tremble,
    fbm3, voronoi3, smoothstep,
)

PART_STONE = 1
PART_SLAB = 2
PART_HEAD = 3
PART_JAW = 4
PART_EAR = 5
PART_LEG = 6
PART_FIFTH = 7
PART_TIMBER = 8
PART_RAIL = 9
PART_WHEEL = 10
PART_CRYSTAL = 11


def _add_big_leg(sk, m, x_hip, y_hip, z_hip, is_front):
  """Add a pair of monumental articulated slate-pillar legs with heavy paws."""
  tag = "f" if is_front else "h"
  if is_front:
    p_hip = (x_hip, y_hip, z_hip)
    p_mid = (x_hip - 0.14, y_hip + 0.06, z_hip * 0.50)
    p_paw = (x_hip + 0.10, y_hip, 0.20)
    u_w, u_t = 0.56, 0.36
    l_w, l_t = 0.42, 0.28
  else:
    p_hip = (x_hip, y_hip, z_hip)
    p_mid = (x_hip - 0.46, y_hip + 0.06, z_hip * 0.48)
    p_paw = (x_hip - 0.08, y_hip, 0.20)
    u_w, u_t = 0.64, 0.38
    l_w, l_t = 0.44, 0.28

  parent = "chest" if is_front else "rump"
  up_b = f"leg_{tag}u_l"
  lo_b = f"leg_{tag}l_l"
  sk.add_mirror(up_b, parent, p_hip)
  sk.add_mirror(lo_b, up_b, p_mid)

  leg = Mesh()
  leg.merge(slab(p_hip, p_mid, w0=u_w, t0=u_t, w1=u_w * 0.78, t1=u_t * 0.82,
                 up_hint=(0, 1, 0), bone=up_b, part=PART_LEG, importance=0.9, smooth=True))
  # Shingled knee slab guard.
  leg.merge(slab((p_hip[0] + 0.12, p_hip[1] + 0.14, p_hip[2] - 0.25),
                 (p_mid[0] + 0.12, p_mid[1] + 0.12, p_mid[2] - 0.12),
                 w0=0.34, t0=0.10, w1=0.22, t1=0.08,
                 up_hint=(1, 0, 0), bone=up_b, part=PART_SLAB, importance=0.7, smooth=True))
  leg.merge(slab(p_mid, p_paw, w0=l_w, t0=l_t, w1=l_w * 0.82, t1=l_t * 0.86,
                 up_hint=(0, 1, 0), bone=lo_b, part=PART_LEG, importance=0.9, smooth=True))
  leg.merge(wedge(center=(p_paw[0] + 0.20, p_paw[1], 0.16), size=(0.66, 0.46, 0.32),
                  top_scale=(0.74, 0.80), top_shift=(-0.08, 0.0),
                  bone=lo_b, part=PART_LEG, importance=0.8, smooth=True))
  m.merge(leg)
  m.merge(leg.mirror_y())


def build():
  """Construct the 3.2 m `bigdog` mine boss Figure (~700 triangles, <= 200 frames)."""
  sk = Skeleton()
  # Shoulder height ~3.2 m, total length ~5.4 m.
  sk.add("pelvis", "root", (-0.40, 0.0, 2.25))
  sk.add("chest", "pelvis", (0.85, 0.0, 2.55))
  sk.add("rump", "pelvis", (-1.15, 0.0, 2.30))
  sk.add("neck", "chest", (1.50, 0.0, 2.85))
  sk.add("head", "neck", (1.95, 0.0, 3.20))
  sk.add("jaw", "head", (2.02, 0.0, 2.82))
  sk.add("ear_l", "head", (1.92, 0.56, 3.72))
  sk.add("ear_r", "head", (1.92, -0.56, 3.72))
  sk.add("fifth_u", "rump", (-1.88, 0.0, 2.60))
  sk.add("fifth_l", "fifth_u", (-2.55, 0.0, 3.30))

  m = Mesh()

  # --- Massive Quarry-Boulder Torso ---
  m.merge(stone(center=(0.82, 0.0, 2.48), radii=(1.18, 1.04, 0.96), seed=401, npts=14,
                jitter=0.14, rot=(0, 7, 0), bone="chest", part=PART_STONE, importance=1.1, smooth=True))
  m.merge(stone(center=(-0.22, 0.0, 2.26), radii=(0.86, 0.80, 0.76), seed=402, npts=10,
                jitter=0.12, bone=[("chest", 0.5), ("rump", 0.5)],
                part=PART_STONE, importance=0.9, smooth=True))
  m.merge(stone(center=(-1.18, 0.0, 2.34), radii=(1.04, 0.88, 0.82), seed=403, npts=12,
                jitter=0.14, rot=(0, -6, 0), bone="rump", part=PART_STONE, importance=1.0, smooth=True))

  # --- Fur of Overlapping Slate Slabs along shoulders and back ---
  fur_specs = [
      ((1.10, 0.72, 2.95), (0.55, 0.92, 3.38), "chest"),
      ((1.10, -0.72, 2.95), (0.55, -0.92, 3.38), "chest"),
      ((0.40, 0.78, 2.82), (-0.15, 0.88, 3.12), "chest"),
      ((0.40, -0.78, 2.82), (-0.15, -0.88, 3.12), "chest"),
      ((-0.55, 0.66, 2.75), (-1.15, 0.74, 3.04), "rump"),
      ((-0.55, -0.66, 2.75), (-1.15, -0.74, 3.04), "rump"),
  ]
  for p0, p1, b in fur_specs:
    m.merge(slab(p0, p1, w0=0.46, t0=0.11, w1=0.34, t1=0.07,
                 up_hint=(0, 0, 1), bone=b, part=PART_SLAB, importance=0.7, smooth=True))

  # --- Weak Point: Huge Glowing Emerald Crystal Core between the shoulder blades ---
  m.merge(rod((0.68, 0.0, 3.15), (0.50, 0.04, 3.88), r0=0.22, r1=0.04, sides=5,
              bone="chest", part=PART_CRYSTAL, importance=2.2, smooth=False))
  m.merge(rod((0.76, 0.22, 3.10), (0.62, 0.42, 3.68), r0=0.15, r1=0.03, sides=4,
              bone="chest", part=PART_CRYSTAL, importance=1.8, smooth=False))
  m.merge(rod((0.76, -0.22, 3.10), (0.64, -0.40, 3.62), r0=0.14, r1=0.03, sides=4,
              bone="chest", part=PART_CRYSTAL, importance=1.8, smooth=False))

  # --- Mine Timbers & Bent Iron Rail stuck in its fur of slabs! ---
  # Splintered mine timber beams wedged across shoulder and flank.
  m.merge(slab((0.20, 0.55, 2.60), (-0.42, 1.32, 3.65), w0=0.22, t0=0.20, w1=0.16, t1=0.14,
               up_hint=(1, 0, 0), bone="chest", part=PART_TIMBER, importance=1.1, smooth=True))
  m.merge(slab((-0.82, -0.48, 2.55), (-1.38, -1.16, 3.36), w0=0.20, t0=0.18, w1=0.15, t1=0.13,
               up_hint=(1, 0, 0), bone="rump", part=PART_TIMBER, importance=1.0, smooth=True))
  # Bent iron mine rail sticking out of the right shoulder!
  m.merge(slab((0.95, -0.52, 2.75), (0.65, -1.35, 3.72), w0=0.11, t0=0.15, w1=0.10, t1=0.14,
               up_hint=(1, 0, 0), bone="chest", part=PART_RAIL, importance=1.1, smooth=True))
  m.merge(slab((0.65, -1.35, 3.72), (0.18, -1.68, 3.98), w0=0.10, t0=0.14, w1=0.09, t1=0.12,
               up_hint=(1, 0, 0), bone="chest", part=PART_RAIL, importance=1.0, smooth=True))

  # --- Ore-Cart Wheel Worn Around Its Neck as a Collar! ---
  # Bold octagonal iron wheel ring tilted around the massive neck, with spokes framing it.
  w_ctr = np.array([1.58, 0.0, 2.78])
  w_rad = 1.00
  n_seg = 8
  tilt = math.radians(26.0)
  for k in range(n_seg):
    a0 = 2.0 * math.pi * k / n_seg
    a1 = 2.0 * math.pi * (k + 1) / n_seg
    p0 = w_ctr + np.array([math.sin(tilt) * math.cos(a0) * w_rad,
                           math.sin(a0) * w_rad,
                           math.cos(tilt) * math.cos(a0) * w_rad])
    p1 = w_ctr + np.array([math.sin(tilt) * math.cos(a1) * w_rad,
                           math.sin(a1) * w_rad,
                           math.cos(tilt) * math.cos(a1) * w_rad])
    m.merge(slab(p0, p1, w0=0.21, t0=0.15, up_hint=(1, 0, 0),
                 bone="neck", part=PART_WHEEL, importance=1.5, smooth=True))
    if k % 2 == 0:
      inner = w_ctr + (p0 - w_ctr) * 0.58
      m.merge(rod(p0, inner, r0=0.055, r1=0.04, sides=4,
                  bone="neck", part=PART_WHEEL, importance=0.9, smooth=True))

  # --- Massive Neck, Square Quarry Head, Hinged Jaw, Roof-Tile Ears ---
  m.merge(wedge(center=(1.55, 0.0, 2.82), size=(0.95, 0.88, 0.96),
                top_scale=(0.86, 0.86), top_shift=(0.14, 0.0), rot=(0, 22, 0),
                bone=[("neck", 0.7), ("chest", 0.3)], part=PART_STONE, importance=0.9, smooth=True))
  m.merge(wedge(center=(2.18, 0.0, 3.26), size=(1.22, 1.24, 0.98),
                top_scale=(0.90, 0.92), rot=(0, 5, 0),
                bone="head", part=PART_HEAD, importance=3.4, smooth=False))
  m.merge(wedge(center=(2.92, 0.0, 3.12), size=(0.76, 0.86, 0.54),
                top_scale=(0.86, 0.86), top_shift=(-0.08, 0.0), rot=(0, 6, 0),
                bone="head", part=PART_HEAD, importance=2.6, smooth=False))
  m.merge(wedge(center=(2.60, 0.0, 2.75), size=(0.98, 0.74, 0.32),
                top_scale=(0.94, 0.92), rot=(0, 3, 0),
                bone="jaw", part=PART_JAW, importance=1.6, smooth=False))

  # Two huge roof-tile ears.
  m.merge(wedge(center=(1.96, 0.62, 4.08), size=(0.56, 0.22, 0.88),
                top_scale=(0.46, 0.65), top_shift=(-0.06, 0.08), rot=(16, -8, 6),
                bone="ear_l", part=PART_EAR, importance=1.3, smooth=True))
  m.merge(wedge(center=(1.92, -0.62, 4.04), size=(0.56, 0.22, 0.84),
                top_scale=(0.46, 0.65), top_shift=(-0.08, -0.09), rot=(-22, -4, -5),
                bone="ear_r", part=PART_EAR, importance=1.3, smooth=True))

  # --- Four Colossal Legs ---
  _add_big_leg(sk, m, x_hip=0.98, y_hip=0.80, z_hip=2.05, is_front=True)
  _add_big_leg(sk, m, x_hip=-1.24, y_hip=0.74, z_hip=2.05, is_front=False)

  # --- Towering Fifth Leg Tail ---
  m.merge(slab((-1.86, 0.0, 2.58), (-2.55, 0.0, 3.30), w0=0.40, t0=0.28, w1=0.34, t1=0.24,
               up_hint=(0, 1, 0), bone="fifth_u", part=PART_FIFTH, importance=1.2, smooth=True))
  m.merge(slab((-2.55, 0.0, 3.30), (-3.16, 0.0, 4.06), w0=0.34, t0=0.22, w1=0.26, t1=0.19,
               up_hint=(0, 1, 0), bone="fifth_l", part=PART_FIFTH, importance=1.2, smooth=True))
  m.merge(wedge(center=(-3.30, 0.0, 4.22), size=(0.52, 0.36, 0.28),
                top_scale=(0.74, 0.82), rot=(0, -38, 0),
                bone="fifth_l", part=PART_FIFTH, importance=1.3, smooth=True))

  tags = [
      TagDef("eyes", "head", (2.82, 0.0, 3.42), (1.0, 0.0, 0.0)),
      TagDef("mouth", "head", (3.22, 0.0, 2.92), (1.0, 0.0, -0.05)),
      TagDef("core", "chest", (0.62, 0.0, 3.55), (-0.25, 0.0, 0.96)),
  ]

  def paint(P, N, part, hidden):
    """Shade the Big Dog's mine-slate slabs, iron rails, timbers, and glowing eyes."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=0.85, octaves=3, seed=101)
    n2 = fbm3(P, scale=3.6, octaves=2, seed=203)
    _, edge_d, cid = voronoi3(P, scale=0.95, seed=307)
    seam = 1.0 - smoothstep(0.02, 0.09, edge_d)

    # Heavy mine granite / river-stone body.
    rgb[:] = np.array([0.46, 0.43, 0.39]) + (cid[:, None] - 0.5) * 0.11 + (n1[:, None] - 0.5) * 0.13
    # Shingled slate fur & legs.
    is_sl = np.isin(part, [PART_SLAB, PART_LEG, PART_FIFTH])
    strata = np.sin(P[:, 2] * 9.0 + n1 * 4.0) * 0.045
    rgb[is_sl] = np.array([0.33, 0.37, 0.43]) + (n1[is_sl, None] - 0.5) * 0.10 + strata[is_sl, None]
    # Roof-tile ears.
    is_ear = (part == PART_EAR)
    rgb[is_ear] = np.array([0.46, 0.35, 0.31]) + (n1[is_ear, None] - 0.5) * 0.10
    # Mine timbers (warm weathered brown pine beams).
    is_tm = (part == PART_TIMBER)
    grain = np.sin((P[:, 0] + P[:, 1]) * 14.0 + n1 * 5.0) * 0.06
    rgb[is_tm] = np.array([0.49, 0.34, 0.21]) + grain[is_tm, None]
    # Bent iron rail & ore-cart wheel collar (warm oxidized orange-rust & bright steel edge).
    is_ir = (part == PART_RAIL) | (part == PART_WHEEL)
    rust = smoothstep(0.38, 0.68, n2)
    ir_c = np.array([0.44, 0.46, 0.50]) * (1.0 - 0.55 * rust[:, None]) + np.array([0.66, 0.34, 0.16]) * (0.55 * rust[:, None])
    rgb[is_ir] = ir_c[is_ir]

    # Head: slightly paler stone with HUGE crooked chalk eyes!
    is_hd = (part == PART_HEAD) | (part == PART_JAW)
    rgb[is_hd] = np.array([0.53, 0.50, 0.46]) + (n1[is_hd, None] - 0.5) * 0.11

    rgb *= (1.0 - 0.26 * seam[:, None]) * (1.0 - 0.28 * hidden[:, None])

    # Mine dirt near the colossal paws.
    mud = 1.0 - smoothstep(0.10, 0.90, P[:, 2])
    rgb = rgb * (1.0 - 0.32 * mud[:, None]) + np.array([0.35, 0.24, 0.16]) * (0.32 * mud[:, None])

    # Chalk eyes & smile on the head.
    face_front = (part == PART_HEAD) & (P[:, 0] > 2.60) & (N[:, 0] > 0.45)
    d_el = np.sqrt((P[:, 1] - 0.32) ** 2 + (P[:, 2] - 3.52) ** 2)
    d_er = np.sqrt((P[:, 1] + 0.32) ** 2 + (P[:, 2] - 3.35) ** 2)
    rgb[face_front & ((d_el < 0.19) | (d_er < 0.19))] = np.array([0.18, 0.18, 0.20])
    edot = face_front & ((d_el < 0.135) | (d_er < 0.135))
    rgb[edot] = np.array([0.94, 0.92, 0.86])
    shine[edot] = 20
    rgb[face_front & ((d_el < 0.048) | (d_er < 0.048))] = np.array([0.12, 0.12, 0.15])
    shine[face_front & ((d_el < 0.048) | (d_er < 0.048))] = 0

    nose = (part == PART_HEAD) & (P[:, 0] > 3.20) & (np.abs(P[:, 1]) < 0.26) & (P[:, 2] > 3.06)
    rgb[nose] = np.array([0.16, 0.16, 0.18])
    teeth = (part == PART_HEAD) & (P[:, 0] > 2.62) & (P[:, 2] < 2.96) & (P[:, 2] > 2.84) & (np.sin(P[:, 0] * 26.0) > 0.25)
    rgb[teeth] = np.array([0.90, 0.88, 0.82])

    # Exposed bright emerald crystal weak point between the shoulders!
    is_cr = (part == PART_CRYSTAL)
    rgb[is_cr] = np.array([0.16, 0.94, 0.44]) + (n2[is_cr, None] - 0.5) * 0.14
    shine[is_cr] = 28

    return np.clip(rgb, 0.0, 1.0), shine

  # --- Animations (18 movements, <= 200 frames total, weighty boss timing!) ---
  def pb(**kw):
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  # 1. stand° (6f)
  stand_p = [pb(pelvis=(0, math.sin(2 * math.pi * i / 6) * 2.0, 0),
                chest=(0, math.sin(2 * math.pi * i / 6) * 2.5, 0),
                head=(math.sin(2 * math.pi * i / 6) * 3.0, 2, 0),
                fifth_u=(0, -8, math.sin(2 * math.pi * i / 6) * 18.0)) for i in range(6)]

  # 2. walk° (8f)
  walk_p = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s, c = math.sin(ph), math.cos(ph)
    walk_p.append(pb(
        pelvis=(s * 5.0, math.sin(2 * ph) * 3.0, s * 3.0),
        chest=(-s * 5.0, math.sin(2 * ph) * 2.5, -s * 5.0),
        neck=(0, -4 - math.sin(2 * ph) * 4.0, -s * 4.0),
        leg_fu_l=(0, s * 24, 0), leg_fl_l=(0, max(0.0, -c) * 26, 0),
        leg_fu_r=(0, -s * 24, 0), leg_fl_r=(0, max(0.0, c) * 26, 0),
        leg_hu_l=(0, -s * 22, 0), leg_hl_l=(0, -max(0.0, c) * 24, 0),
        leg_hu_r=(0, s * 22, 0), leg_hl_r=(0, -max(0.0, -c) * 24, 0),
        fifth_u=(0, -10, math.sin(ph - 0.7) * 22.0),
    ))

  # 3. run° (8f)
  run_p = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s, c = math.sin(ph), math.cos(ph)
    air = max(0.0, c) * 0.42
    run_p.append({
        "pelvis": (0, -c * 14, 0), "chest": (0, -s * 10, 0), "rump": (0, s * 14, 0),
        "neck": (0, 12 + c * 8, 0), "jaw": (0, 24 + max(0.0, s) * 12, 0),
        "ear_l": (22, -36, 0), "ear_r": (-22, -36, 0),
        "leg_fu_l": (0, s * 42 + 6, 0), "leg_fl_l": (0, max(0.0, -s) * 40, 0),
        "leg_fu_r": (0, s * 42 - 6, 0), "leg_fl_r": (0, max(0.0, -s) * 34, 0),
        "leg_hu_l": (0, -s * 42 - 6, 0), "leg_hl_l": (0, -max(0.0, s) * 36, 0),
        "leg_hu_r": (0, -s * 42 + 6, 0), "leg_hl_r": (0, -max(0.0, s) * 32, 0),
        "fifth_u": (0, 20 + s * 18, math.sin(ph * 2) * 14),
        "ground_z": air,
    })

  # 4. crouch (8f, telegraph!)
  crouch_p = sample_keyframes([
      (0.0, pb(pelvis=(0, 12, 0), neck=(0, -8, 0))),
      (0.4, pb(pelvis=(0, 32, 0), chest=(0, 12, 0), rump=(0, -18, 0),
               neck=(0, -34, 0), jaw=(0, 26, 0), ear_l=(28, -38, 0), ear_r=(-28, -38, 0),
               leg_fu_l=(-26, -54, 0), leg_fl_l=(0, 80, 0),
               leg_fu_r=(26, -54, 0), leg_fl_r=(0, 80, 0),
               fifth_u=(0, -42, 0), fifth_l=(0, -24, 0)), "ease_out"),
      (1.0, pb(pelvis=(0, 36, 0), chest=(0, 14, 0), rump=(0, -22, 0),
               neck=(0, -38, 0), jaw=(0, 32, 0), ear_l=(32, -44, 0), ear_r=(-32, -44, 0),
               leg_fu_l=(-30, -58, 0), leg_fl_l=(0, 88, 0),
               leg_fu_r=(30, -58, 0), leg_fl_r=(0, 88, 0),
               fifth_u=(0, -48, 0), fifth_l=(0, -28, 0))),
  ], 8, loop=False)
  crouch_p = add_tremble(crouch_p, "fifth_u", amp=(4, 5, 14), seed=55)

  # 5. pounce (6f) & 6. land (6f)
  pounce_p = sample_keyframes([
      (0.0, crouch_p[-1], "snap"),
      (0.55, {"root_pos": (0.4, 0, 1.15), "pelvis": (0, -22, 0), "jaw": (0, 44, 0),
              "leg_fu_l": (0, -58, 0), "leg_fu_r": (0, -54, 0),
              "leg_hu_l": (0, 52, 0), "leg_hu_r": (0, 52, 0), "fifth_u": (0, 34, 0)}),
      (1.0, {"root_pos": (0.5, 0, 0.70), "pelvis": (0, 10, 0), "jaw": (0, 32, 0),
             "leg_fu_l": (0, -42, 0), "leg_fu_r": (0, -42, 0),
             "leg_hu_l": (0, 22, 0), "leg_hu_r": (0, 22, 0)}),
  ], 6, loop=False)

  land_p = sample_keyframes([
      (0.0, pb(pelvis=(0, 24, 0), leg_fu_l=(-22, -42, 0), leg_fl_l=(0, 66, 0),
               leg_fu_r=(22, -42, 0), leg_fl_r=(0, 66, 0), fifth_u=(0, -28, 0)), "snap"),
      (0.45, pb(pelvis=(0, 28, 0), chest=(0, 10, 0), neck=(0, -18, 0),
                leg_fu_l=(-26, -48, 0), leg_fl_l=(0, 74, 0),
                leg_fu_r=(26, -48, 0), leg_fl_r=(0, 74, 0), fifth_u=(0, -34, 0))),
      (1.0, pb()),
  ], 6, loop=False)

  # 7. paw (8f): colossal sweeping front-left paw swipe!
  paw_p = sample_keyframes([
      (0.0, pb()),
      (0.35, pb(pelvis=(0, -14, -12), chest=(0, -10, -16), neck=(0, 10, 20), jaw=(0, 22, 0),
                leg_fu_l=(-36, -64, -24), leg_fl_l=(0, 42, 0)), "ease_out"),
      (0.65, pb(pelvis=(0, 8, 18), chest=(0, 10, 26), neck=(0, 4, -18), jaw=(0, 34, 0),
                leg_fu_l=(18, -32, 48), leg_fl_l=(0, 10, 0)), "snap"),
      (1.0, pb()),
  ], 8, loop=False)

  # 8. bring° (6f): prancing proudly with jaws open around cart wheel (`mouth` tag).
  bring_p = []
  for i in range(6):
    ph = 2.0 * math.pi * i / 6.0
    s, c = math.sin(ph), math.cos(ph)
    bring_p.append(pb(
        pelvis=(s * 4, -6, s * 3), chest=(-s * 4, -8, -s * 4),
        neck=(0, -18, -s * 4), head=(0, 8, 0), jaw=(0, 28, 0),
        leg_fu_l=(0, s * 28, 0), leg_fl_l=(0, max(0.0, -c) * 32, 0),
        leg_fu_r=(0, -s * 28, 0), leg_fl_r=(0, max(0.0, c) * 32, 0),
        leg_hu_l=(0, -s * 24, 0), leg_hu_r=(0, s * 24, 0),
        fifth_u=(0, -24, math.sin(ph * 2) * 28),
    ))

  # 9. drop_it (5f) & 10. toss (7f)
  drop_p = sample_keyframes([
      (0.0, pb(neck=(0, -12, 0), jaw=(0, 26, 0))),
      (0.5, pb(chest=(0, 16, 0), neck=(0, 38, 0), head=(0, 18, 0), jaw=(0, 46, 0))),
      (1.0, pb(chest=(0, 6, 0), neck=(0, 10, 0), jaw=(0, 8, 0))),
  ], 5, loop=False)

  toss_p = sample_keyframes([
      (0.0, pb(chest=(0, 14, 0), neck=(0, 34, 0), jaw=(0, 28, 0)), "anticipate"),
      (0.45, pb(pelvis=(0, -14, 0), chest=(0, -16, 0), neck=(0, -34, 0), head=(0, -28, 0),
                jaw=(0, 46, 0), ear_l=(20, -32, 0), ear_r=(-20, -32, 0)), "snap"),
      (1.0, pb()),
  ], 7, loop=False)

  # 11. chase° (6f): eager lunging trot with head down & wagging fifth leg.
  chase_p = []
  for i in range(6):
    ph = 2.0 * math.pi * i / 6.0
    s, c = math.sin(ph), math.cos(ph)
    chase_p.append(pb(
        pelvis=(0, 8 - c * 8, 0), chest=(0, 8, 0), neck=(0, 12, 0), jaw=(0, 24, 0),
        leg_fu_l=(0, s * 36, 0), leg_fl_l=(0, max(0.0, -s) * 36, 0),
        leg_fu_r=(0, -s * 36, 0), leg_fl_r=(0, max(0.0, s) * 36, 0),
        leg_hu_l=(0, -s * 34, 0), leg_hu_r=(0, s * 34, 0),
        fifth_u=(0, -18, math.sin(ph) * 30),
    ))

  # 12. stumble (7f): crashes forward onto knees, exposing shoulder crystal high!
  stumble_p = sample_keyframes([
      (0.0, pb(pelvis=(14, 18, -10))),
      (0.42, pb(pelvis=(22, 34, -14), chest=(10, 18, -8), neck=(0, 24, 16), jaw=(0, 30, 0),
                leg_fu_l=(-30, -68, 0), leg_fl_l=(0, 96, 0),
                leg_fu_r=(24, -62, 0), leg_fl_r=(0, 90, 0),
                fifth_u=(0, -36, -24)), "snap"),
      (0.75, pb(pelvis=(14, 28, -8), chest=(6, 14, -4), neck=(0, 18, 10),
                leg_fu_l=(-22, -56, 0), leg_fl_l=(0, 82, 0),
                leg_fu_r=(18, -54, 0), leg_fl_r=(0, 80, 0))),
      (1.0, pb()),
  ], 7, loop=False)

  # 13. back_turned (6f): bows front down & looks away so the emerald crystal between shoulders shines!
  back_p = sample_keyframes([
      (0.0, pb(pelvis=(0, 24, 0), chest=(0, 16, 0), neck=(0, 28, 18), head=(0, 16, 16),
               leg_fu_l=(-20, -48, 0), leg_fl_l=(0, 74, 0),
               leg_fu_r=(20, -48, 0), leg_fl_r=(0, 74, 0))),
      (0.5, pb(pelvis=(0, 28, 0), chest=(0, 20, 0), neck=(0, 34, -18), head=(0, 18, -16),
               leg_fu_l=(-24, -54, 0), leg_fl_l=(0, 80, 0),
               leg_fu_r=(24, -54, 0), leg_fl_r=(0, 80, 0))),
      (1.0, pb(pelvis=(0, 24, 0), chest=(0, 16, 0), neck=(0, 28, 18), head=(0, 16, 16),
               leg_fu_l=(-20, -48, 0), leg_fl_l=(0, 74, 0),
               leg_fu_r=(20, -48, 0), leg_fl_r=(0, 74, 0))),
  ], 6, loop=False)

  # 14. shake_off (8f)
  shake_p = []
  for i in range(8):
    ph = 2.0 * math.pi * 2.0 * i / 8.0
    shake_p.append(pb(
        pelvis=(math.sin(ph - 1.0) * 14, 4, 0),
        chest=(math.sin(ph - 0.5) * 22, 4, 0),
        neck=(math.sin(ph) * 26, 10, 0),
        head=(math.sin(ph + 0.3) * 32, 8, 0),
        fifth_u=(math.sin(ph - 1.4) * 20, 0, math.sin(ph - 1.6) * 26),
    ))

  # 15. pant° (6f)
  pant_p = []
  for i in range(6):
    ph = 2.0 * math.pi * i / 6.0
    s = math.sin(ph)
    pant_p.append(pb(
        pelvis=(0, 4 + s * 2.5, 0), chest=(0, 4 + s * 3.5, 0),
        neck=(0, 8, 0), head=(0, 4 + s * 4.0, 0),
        jaw=(0, 24 + s * 14.0, 0),
        fifth_u=(0, 6, s * 16.0),
    ))

  # 16. lie_down (6f), 17. asleep° (4f), 18. fall (6f)
  pose_lie = pb(
      pelvis=(0, 6, 0), chest=(0, 6, 0), neck=(0, 26, 8), head=(6, 18, 8),
      ear_l=(26, -18, 0), ear_r=(-26, -18, 0),
      leg_fu_l=(-14, -82, 0), leg_fl_l=(0, 14, 0),
      leg_fu_r=(14, -82, 0), leg_fl_r=(0, 14, 0),
      leg_hu_l=(16, -78, 0), leg_hl_l=(0, 90, 0),
      leg_hu_r=(-16, -78, 0), leg_hl_r=(0, 90, 0),
      fifth_u=(0, 60, 24), fifth_l=(0, 26, 22),
  )
  lie_down_p = sample_keyframes([
      (0.0, pb()),
      (0.5, pb(pelvis=(0, 16, 0), leg_fu_l=(0, -44, 0), leg_fl_l=(0, 62, 0),
               leg_fu_r=(0, -44, 0), leg_fl_r=(0, 62, 0),
               leg_hu_l=(0, -44, 0), leg_hl_l=(0, 58, 0),
               leg_hu_r=(0, -44, 0), leg_hl_r=(0, 58, 0))),
      (1.0, pose_lie),
  ], 6, loop=False)

  asleep_p = add_breath([dict(pose_lie) for _ in range(4)], {
      "chest": (0, 3.5, 0), "neck": (0, 2.5, 0),
  })

  fall_p = sample_keyframes([
      (0.0, pb(pelvis=(18, -8, 0))),
      (0.45, pb(pelvis=(54, 10, -12), chest=(14, 14, -8), jaw=(0, 30, 0),
                leg_fu_l=(-22, -44, 0), leg_fu_r=(20, 26, 0), fifth_u=(16, 28, -22)), "ease_in"),
      (1.0, pb(pelvis=(88, 4, -18), chest=(8, 12, -12), neck=(10, 22, 14), jaw=(0, 26, 0),
               leg_fu_l=(-18, -54, 14), leg_fl_l=(0, 48, 0),
               leg_fu_r=(24, 34, -12), leg_hu_l=(-14, -48, 14), leg_hu_r=(22, 26, -14),
               fifth_u=(20, 44, -30), fifth_l=(10, 26, -24)), "snap"),
  ], 6, loop=False)

  anims = [
      AnimDef("stand", stand_p, ticks=10, loop=True),
      AnimDef("walk", walk_p, ticks=7, loop=True, events=[1, 5]),
      AnimDef("run", run_p, ticks=5, loop=True, events=[1, 5]),
      AnimDef("crouch", crouch_p, ticks=6, loop=False, events=[0, 6]),
      AnimDef("pounce", pounce_p, ticks=5, loop=False, events=[2]),
      AnimDef("land", land_p, ticks=5, loop=False, events=[1]),
      AnimDef("paw", paw_p, ticks=5, loop=False, events=[4]),
      AnimDef("bring", bring_p, ticks=6, loop=True, events=[1, 4]),
      AnimDef("drop_it", drop_p, ticks=6, loop=False, events=[2]),
      AnimDef("toss", toss_p, ticks=5, loop=False, events=[3]),
      AnimDef("chase", chase_p, ticks=5, loop=True, events=[1, 4]),
      AnimDef("stumble", stumble_p, ticks=6, loop=False, events=[2]),
      AnimDef("back_turned", back_p, ticks=8, loop=False),
      AnimDef("shake_off", shake_p, ticks=4, loop=False),
      AnimDef("pant", pant_p, ticks=6, loop=True),
      AnimDef("lie_down", lie_down_p, ticks=7, loop=False),
      AnimDef("asleep", asleep_p, ticks=14, loop=True),
      AnimDef("fall", fall_p, ticks=6, loop=False, events=[4]),
  ]

  return Figure(
      name="bigdog",
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=128,
      radius=1.75,
      height=3.60,
  )
