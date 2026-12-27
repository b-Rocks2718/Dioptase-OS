"""Sculpt and animate the five-legged stone hound (`dog`) and its four-legged kin (`gooddog`).

Built from fitted river stones on articulated slate-slab legs, a heavy square stone head
with roof-tile ears and two crooked chalk eye dots, a glowing green crystal nestled in
its chest joint, and a fifth slate leg (with paw) wagging where the tail should be.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    stone, chamfer_box, wedge, slab, rod,
    sample_keyframes, add_breath, add_tremble,
    fbm3, voronoi3, smoothstep,
)

PART_CHEST = 1
PART_WAIST = 2
PART_RUMP = 3
PART_HEAD = 4
PART_JAW = 5
PART_EAR_L = 6
PART_EAR_R = 7
PART_LEG_FL = 8
PART_LEG_FR = 9
PART_LEG_HL = 10
PART_LEG_HR = 11
PART_FIFTH = 12
PART_CRYSTAL = 13


def _build_leg_pair(sk, mesh, x_hip, y_hip, z_hip, is_front):
  """Add left and right articulated two-segment slate legs with blocky paws."""
  tag = "f" if is_front else "h"
  part_l = PART_LEG_FL if is_front else PART_LEG_HL
  part_r = PART_LEG_FR if is_front else PART_LEG_HR

  if is_front:
    p_hip = (x_hip, y_hip, z_hip)
    p_mid = (x_hip - 0.03, y_hip + 0.015, z_hip * 0.52)
    p_paw = (x_hip + 0.025, y_hip, 0.055)
    u_w, u_t = 0.145, 0.090
    l_w, l_t = 0.125, 0.082
    l_w_bot, l_t_bot = 0.155, 0.105  # thicker towards the feet for heavy grounded weight!
  else:
    p_hip = (x_hip, y_hip, z_hip)
    p_mid = (x_hip - 0.11, y_hip + 0.015, z_hip * 0.50)
    p_paw = (x_hip - 0.02, y_hip, 0.055)
    u_w, u_t = 0.165, 0.095
    l_w, l_t = 0.125, 0.082
    l_w_bot, l_t_bot = 0.155, 0.102

  parent = "chest" if is_front else "rump"
  up_b = f"leg_{tag}u_l"
  lo_b = f"leg_{tag}l_l"
  sk.add_mirror(up_b, parent, p_hip)
  sk.add_mirror(lo_b, up_b, p_mid)

  leg = Mesh()
  leg.merge(slab(p_hip, p_mid, w0=u_w, t0=u_t, w1=u_w * 0.88, t1=u_t * 0.90,
                 up_hint=(0, 1, 0), bone=up_b, part=part_l, importance=0.95, smooth=False))
  leg.merge(slab(p_mid, p_paw, w0=l_w, t0=l_t, w1=l_w_bot, t1=l_t_bot,
                 up_hint=(0, 1, 0), bone=lo_b, part=part_l, importance=0.95, smooth=False))
  paw_c = (p_paw[0] + 0.055, p_paw[1], 0.048)
  leg.merge(wedge(center=paw_c, size=(0.185, 0.13, 0.096), top_scale=(0.82, 0.86),
                  top_shift=(-0.02, 0.0), bone=lo_b, part=part_l, importance=0.85, smooth=True))

  mesh.merge(leg)
  mesh.merge(leg.mirror_y(part_map={part_l: part_r}))


def build_dog_figure(name="dog", is_good=False):
  """Construct either the five-legged `dog` or four-legged `gooddog` Figure."""
  sk = Skeleton()
  # Lower, heavier grounded stance: belly closer to floor, shoulder ~0.78 m, length ~1.40 m.
  sk.add("pelvis", "root", (-0.10, 0.0, 0.47))
  sk.add("chest", "pelvis", (0.20, 0.0, 0.53))
  sk.add("rump", "pelvis", (-0.28, 0.0, 0.50))
  sk.add("neck", "chest", (0.37, 0.0, 0.63))
  sk.add("head", "neck", (0.49, 0.0, 0.73))
  sk.add("jaw", "head", (0.51, 0.0, 0.635))
  sk.add("ear_l", "head", (0.49, 0.14, 0.86))
  sk.add("ear_r", "head", (0.49, -0.14, 0.86))
  sk.add("fifth_u", "rump", (-0.49, 0.0, 0.58))
  sk.add("fifth_l", "fifth_u", (-0.65, 0.0, 0.76))

  m = Mesh()

  # --- Torso: three broad, heavy, low-slung fitted river stones ---
  m.merge(stone(center=(0.20, 0.0, 0.52), radii=(0.31, 0.275, 0.250), seed=101, npts=11,
                jitter=0.12, rot=(0, 6, 0), bone="chest", part=PART_CHEST, importance=1.25, smooth=True))
  m.merge(stone(center=(-0.06, 0.0, 0.48), radii=(0.23, 0.220, 0.210), seed=202, npts=9,
                jitter=0.10, bone=[("chest", 0.5), ("rump", 0.5)],
                part=PART_WAIST, importance=1.0, smooth=True))
  m.merge(stone(center=(-0.30, 0.0, 0.50), radii=(0.28, 0.240, 0.220), seed=303, npts=11,
                jitter=0.12, rot=(0, -5, 0), bone="rump", part=PART_RUMP, importance=1.15, smooth=True))

  # --- Green dioptase crystal nestled in the chest/collar joint (clean & iconic) ---
  cs = 1.22 if is_good else 1.0
  m.merge(rod((0.35, 0.0, 0.45), (0.50 + 0.02 * (cs - 1.0), 0.0, 0.51),
              r0=0.056 * cs, r1=0.012, sides=5, bone="chest", part=PART_CRYSTAL, importance=1.6, smooth=False))
  m.merge(rod((0.08, 0.0, 0.59), (0.14, 0.02, 0.75 + 0.02 * (cs - 1.0)),
              r0=0.042 * cs, r1=0.010, sides=4, bone="chest", part=PART_CRYSTAL, importance=1.3, smooth=False))

  # --- Thick Stone Neck, Bold Square Head, Hinged Jaw, Roof-Tile Ears ---
  m.merge(wedge(center=(0.41, 0.0, 0.63), size=(0.24, 0.23, 0.24),
                top_scale=(0.86, 0.86), top_shift=(0.04, 0.0), rot=(0, 22, 0),
                bone=[("neck", 0.7), ("chest", 0.3)], part=PART_CHEST, importance=1.0, smooth=True))

  m.merge(wedge(center=(0.56, 0.0, 0.755), size=(0.31, 0.31, 0.25),
                top_scale=(0.90, 0.92), top_shift=(-0.01, 0.0), rot=(0, 4, 0),
                bone="head", part=PART_HEAD, importance=3.8, smooth=False))
  m.merge(wedge(center=(0.75, 0.0, 0.715), size=(0.20, 0.22, 0.14),
                top_scale=(0.86, 0.86), top_shift=(-0.02, 0.0), rot=(0, 6, 0),
                bone="head", part=PART_HEAD, importance=3.0, smooth=False))
  m.merge(wedge(center=(0.665, 0.0, 0.62), size=(0.25, 0.19, 0.08),
                top_scale=(0.94, 0.92), top_shift=(0.01, 0.0), rot=(0, 3, 0),
                bone="jaw", part=PART_JAW, importance=1.8, smooth=False))

  ear_l_h = 0.155 if is_good else 0.225
  ear_l = wedge(center=(0.50, 0.155, 0.87 + ear_l_h * 0.44),
                size=(0.145, 0.055, ear_l_h),
                top_scale=(0.70 if is_good else 0.45, 0.65),
                top_shift=(-0.015, 0.022), rot=(15, -8, 6),
                bone="ear_l", part=PART_EAR_L, importance=1.6, smooth=False)
  ear_r = wedge(center=(0.49, -0.155, 0.87 + 0.215 * 0.44),
                size=(0.145, 0.055, 0.215),
                top_scale=(0.45, 0.65),
                top_shift=(-0.02, -0.025), rot=(-22, -4, -5),
                bone="ear_r", part=PART_EAR_R, importance=1.6, smooth=False)
  m.merge(ear_l)
  m.merge(ear_r)

  # --- Four Heavy Articulated Slate Legs ---
  _build_leg_pair(sk, m, x_hip=0.25, y_hip=0.21, z_hip=0.43, is_front=True)
  _build_leg_pair(sk, m, x_hip=-0.32, y_hip=0.20, z_hip=0.43, is_front=False)

  # --- Fifth Leg (where the tail should be) or Clean Broken Stump (gooddog) ---
  if is_good:
    m.merge(slab((-0.47, 0.0, 0.56), (-0.61, 0.0, 0.70),
                 w0=0.105, t0=0.070, w1=0.085, t1=0.060,
                 up_hint=(0, 1, 0), bone="fifth_u", part=PART_FIFTH, importance=1.5, smooth=False))
  else:
    m.merge(slab((-0.48, 0.0, 0.56), (-0.65, 0.0, 0.75),
                 w0=0.105, t0=0.070, w1=0.088, t1=0.058,
                 up_hint=(0, 1, 0), bone="fifth_u", part=PART_FIFTH, importance=1.6, smooth=False))
    m.merge(slab((-0.65, 0.0, 0.75), (-0.81, 0.0, 0.94),
                 w0=0.086, t0=0.056, w1=0.068, t1=0.048,
                 up_hint=(0, 1, 0), bone="fifth_l", part=PART_FIFTH, importance=1.6, smooth=False))
    m.merge(wedge(center=(-0.84, 0.0, 0.98), size=(0.135, 0.095, 0.075),
                  top_scale=(0.74, 0.82), rot=(0, -38, 0),
                  bone="fifth_l", part=PART_FIFTH, importance=1.7, smooth=True))

  tags = [
      TagDef("eyes", "head", (0.72, 0.0, 0.79), (1.0, 0.0, 0.0)),
      TagDef("mouth", "head", (0.82, 0.0, 0.665), (1.0, 0.0, -0.05)),
      TagDef("core", "chest", (0.36, 0.0, 0.49), (1.0, 0.0, 0.0)),
  ]

  # --- Spatial 3D Skin Painting ---
  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)

    n_lo = fbm3(P, scale=3.2, octaves=3, seed=17)
    n_hi = fbm3(P, scale=14.0, octaves=2, seed=41)
    _, edge_d, cid = voronoi3(P, scale=3.4, seed=73)
    seam = 1.0 - smoothstep(0.02, 0.09, edge_d)

    # Warm river-stone body (mean ~0.49 so lamplight brings out stone warmth).
    stone_base = np.array([0.50, 0.46, 0.42])
    stone_var = (cid[:, None] - 0.5) * np.array([0.11, 0.09, 0.07])
    rgb[:] = stone_base + stone_var + (n_lo[:, None] - 0.5) * 0.14 + (n_hi[:, None] - 0.5) * 0.06

    # Cool blue-charcoal slate legs and fifth leg with layered cleavage bands.
    is_slate = np.isin(part, [PART_LEG_FL, PART_LEG_FR, PART_LEG_HL, PART_LEG_HR, PART_FIFTH])
    strata = np.sin(P[:, 2] * 36.0 + n_lo * 4.5) * 0.045
    slate_col = np.array([0.34, 0.39, 0.46]) + (n_lo[:, None] - 0.5) * 0.10 + strata[:, None]
    rgb[is_slate] = slate_col[is_slate]

    # Roof-tile ears: weathered terracotta-slate.
    is_ear = (part == PART_EAR_L) | (part == PART_EAR_R)
    rgb[is_ear] = np.array([0.46, 0.36, 0.32]) + (n_lo[is_ear, None] - 0.5) * 0.11

    if is_good:
      # Pale freshly chipped break on left ear tip & broken stump end.
      chip = (part == PART_EAR_L) & (P[:, 2] > 0.98)
      rgb[chip] = np.array([0.78, 0.75, 0.68])
      stump_break = (part == PART_FIFTH) & (P[:, 0] < -0.58) & (N[:, 0] < -0.25)
      rgb[stump_break] = np.array([0.79, 0.76, 0.69])

    # Head: paler warm limestone so face & chalk eyes dominate the read.
    is_head = (part == PART_HEAD) | (part == PART_JAW)
    rgb[is_head] = np.array([0.55, 0.52, 0.47]) + (n_lo[is_head, None] - 0.5) * 0.10 + (n_hi[is_head, None] - 0.5) * 0.05

    # River-stone crevices and joint cavities.
    rgb *= (1.0 - 0.28 * seam[:, None]) * (1.0 - 0.28 * hidden[:, None])

    # Mine ochre dirt near the paws.
    mud = 1.0 - smoothstep(0.03, 0.24, P[:, 2])
    rgb = rgb * (1.0 - 0.30 * mud[:, None]) + np.array([0.36, 0.25, 0.16]) * (0.30 * mud[:, None])

    # Child's chalk-white drawing lines (broken crumbly stroke).
    chalk = np.array([0.90, 0.88, 0.82])
    crumb = smoothstep(0.28, 0.55, n_hi)
    # Chalk spine line + collar + rib ticks on the flanks (like a child's chalk drawing!).
    spine_line = np.isin(part, [PART_CHEST, PART_WAIST, PART_RUMP]) & (N[:, 2] > 0.72) & (np.abs(P[:, 1]) < 0.032) & (crumb > 0.35)
    rgb[spine_line] = rgb[spine_line] * 0.35 + chalk * 0.65

    # Chalk collar ring around chest-neck seam.
    collar = (part == PART_CHEST) & (P[:, 0] > 0.33) & (P[:, 0] < 0.39) & (P[:, 2] > 0.47) & (crumb > 0.3)
    rgb[collar] = rgb[collar] * 0.4 + chalk * 0.6

    # Chalk outline rim along ear edges & fifth leg paw.
    ear_rim = is_ear & (P[:, 2] > 0.90) & (np.abs(N[:, 0]) > 0.5) & (crumb > 0.35)
    rgb[ear_rim] = rgb[ear_rim] * 0.45 + chalk * 0.55
    fifth_rim = (part == PART_FIFTH) & (P[:, 2] > 0.89) & (crumb > 0.3)
    rgb[fifth_rim] = rgb[fifth_rim] * 0.45 + chalk * 0.55

    # Front of head: TWO CHALK DOTS FOR EYES, ONE A LITTLE TOO HIGH!
    face_front = (part == PART_HEAD) & (P[:, 0] > 0.66) & (N[:, 0] > 0.45)
    d_eye_l = np.sqrt((P[:, 1] - 0.080) ** 2 + (P[:, 2] - 0.815) ** 2)
    d_eye_r = np.sqrt((P[:, 1] + 0.080) ** 2 + (P[:, 2] - 0.772) ** 2)
    eye_ring = face_front & ((d_eye_l < 0.048) | (d_eye_r < 0.048))
    eye_dot = face_front & ((d_eye_l < 0.034) | (d_eye_r < 0.034))
    eye_pupil = face_front & ((d_eye_l < 0.012) | (d_eye_r < 0.012))
    rgb[eye_ring] = np.array([0.20, 0.19, 0.22])
    rgb[eye_dot] = np.array([0.94, 0.92, 0.86])
    shine[eye_dot] = 16
    rgb[eye_pupil] = np.array([0.12, 0.13, 0.16])
    shine[eye_pupil] = 0

    # Broad dark slate nose patch on front of snout.
    nose = (part == PART_HEAD) & (P[:, 0] > 0.82) & (np.abs(P[:, 1]) < 0.068) & (P[:, 2] > 0.70)
    rgb[nose] = np.array([0.16, 0.16, 0.18])

    # Chalk muzzle smile & square chalk teeth along the mouth edge.
    mouth_edge = (part == PART_HEAD) & (P[:, 0] > 0.67) & (P[:, 2] < 0.675) & (P[:, 2] > 0.642)
    tooth = (np.sin(P[:, 0] * 105.0) > 0.3) | (np.abs(P[:, 1]) < 0.08)
    rgb[mouth_edge & tooth] = chalk

    # Green dioptase chest crystal (warmer emerald-gold on gooddog).
    is_crys = (part == PART_CRYSTAL)
    if is_good:
      c_col = np.array([0.46, 0.96, 0.44]) + (n_hi[:, None] - 0.5) * 0.14
      rgb[is_crys] = c_col[is_crys]
      shine[is_crys] = 28
    else:
      c_col = np.array([0.16, 0.92, 0.46]) + (n_hi[:, None] - 0.5) * 0.14
      rgb[is_crys] = c_col[is_crys]
      shine[is_crys] = 24

    return np.clip(rgb, 0.0, 1.0), shine

  # --- Animations ---
  def p_base(**kw):
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  wag_scale = 1.45 if is_good else 1.0

  # 1. stand° (8f)
  stand_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    wag = math.sin(ph) * 24.0 * wag_scale
    stand_poses.append(p_base(
        pelvis=(0, math.sin(ph) * 1.5, 0),
        chest=(0, math.sin(ph) * 2.0, math.sin(ph) * 1.5),
        neck=(math.sin(ph) * 2.5, -3.0 + math.sin(ph) * 2.5, math.sin(ph) * 3.0),
        head=(math.sin(ph) * 4.0, 2.0, math.cos(ph) * 3.5),
        ear_l=(math.sin(ph) * 5.0, 0, 0),
        ear_r=(-math.sin(ph) * 5.0, 0, 0),
        fifth_u=(0, -6.0 + math.cos(ph) * 5.0, wag),
        fifth_l=(0, -8.0, wag * 0.75),
    ))

  # 2. sniff (8f)
  sniff_poses = sample_keyframes([
      (0.0, p_base(chest=(0, 8, 0), neck=(0, 26, 0), head=(0, 18, 0), fifth_u=(0, -14, 0))),
      (0.32, p_base(chest=(0, 16, -4), neck=(0, 42, -16), head=(0, 24, -14),
                    leg_fu_l=(0, -10, 0), leg_fu_r=(0, 8, 0), fifth_u=(0, -24, 20))),
      (0.68, p_base(chest=(0, 16, 4), neck=(0, 44, 18), head=(0, 22, 14),
                    leg_fu_l=(0, 8, 0), leg_fu_r=(0, -10, 0), fifth_u=(0, -22, -20))),
      (1.0, p_base(chest=(0, 4, 0), neck=(0, 10, 0), head=(0, 6, 0), fifth_u=(0, -10, 6))),
  ], 8, loop=False)

  # 3. walk° (8f)
  walk_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s, c = math.sin(ph), math.cos(ph)
    walk_poses.append(p_base(
        pelvis=(s * 4.5, math.sin(2.0 * ph) * 3.5, s * 3.0),
        chest=(-s * 4.5, math.sin(2.0 * ph) * 3.0, -s * 5.0),
        rump=(s * 4.5, -math.sin(2.0 * ph) * 2.5, s * 5.0),
        neck=(0, -4.0 - math.sin(2.0 * ph) * 4.5, -s * 4.0),
        head=(-s * 3.5, 3.0 + math.sin(2.0 * ph) * 4.5, -s * 3.0),
        leg_fu_l=(0, s * 26.0, 0), leg_fl_l=(0, max(0.0, -c) * 32.0, 0),
        leg_fu_r=(0, -s * 26.0, 0), leg_fl_r=(0, max(0.0, c) * 32.0, 0),
        leg_hu_l=(0, -s * 24.0, 0), leg_hl_l=(0, -max(0.0, c) * 28.0, 0),
        leg_hu_r=(0, s * 24.0, 0), leg_hl_r=(0, -max(0.0, -c) * 28.0, 0),
        fifth_u=(0, -10.0 + math.cos(2.0 * ph) * 6.0, math.sin(ph - 0.7) * 26.0 * wag_scale),
        fifth_l=(0, -12.0, math.sin(ph - 1.2) * 24.0),
    ))

  # 4. run° (8f): huge predatory gallop — stretched suspension vs coiled tuck!
  run_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s, c = math.sin(ph), math.cos(ph)
    f_swing = s * 50.0
    h_swing = -s * 50.0
    air_z = max(0.0, c) * 0.16
    run_poses.append({
        "root_pos": (0.0, 0.0, air_z),
        "pelvis": (0, -c * 18.0, 0),
        "chest": (0, -s * 14.0, 0),
        "rump": (0, s * 18.0, 0),
        "neck": (0, 14.0 + c * 10.0, 0),
        "head": (0, -8.0 - c * 8.0, 0),
        "jaw": (0, 22.0 + max(0.0, s) * 14.0, 0),
        "ear_l": (24, -40, 0),
        "ear_r": (-24, -40, 0),
        "leg_fu_l": (0, f_swing + 8, 0), "leg_fl_l": (0, max(0.0, -s) * 48.0, 0),
        "leg_fu_r": (0, f_swing - 8, 0), "leg_fl_r": (0, max(0.0, -s) * 42.0, 0),
        "leg_hu_l": (0, h_swing - 8, 0), "leg_hl_l": (0, -max(0.0, s) * 44.0, 0),
        "leg_hu_r": (0, h_swing + 8, 0), "leg_hl_r": (0, -max(0.0, s) * 38.0, 0),
        "fifth_u": (0, 22.0 + s * 24.0, math.sin(ph * 2.0) * 18.0),
        "fifth_l": (0, 18.0 + c * 20.0, math.cos(ph * 2.0) * 20.0),
        "ground_z": air_z,
    })

  # 5. crouch (10f, ticks=4 => 0.67s): head slammed FAR DOWN and FORWARD between wide-splayed
  # front elbows, rump sky-high, fifth leg towering and trembling — totally transforms front outline!
  crouch_keys = [
      (0.0, p_base(pelvis=(0, 14, 0), chest=(0, 10, 0), neck=(0, 10, 0), fifth_u=(0, -18, 0))),
      (0.32, p_base(
          pelvis=(0, 34, 0), chest=(0, 16, 0), rump=(0, -22, 0),
          neck=(0, 28, 0), head=(0, -48, 0), jaw=(0, 26, 0),
          **{"neck.pos": (0.10, 0.0, -0.06)},
          ear_l=(38, -46, 0), ear_r=(-38, -46, 0),
          leg_fu_l=(-38, -58, 0), leg_fl_l=(0, 86, 0),
          leg_fu_r=(38, -58, 0), leg_fl_r=(0, 86, 0),
          leg_hu_l=(0, -22, 0), leg_hl_l=(0, 26, 0),
          leg_hu_r=(0, -22, 0), leg_hl_r=(0, 26, 0),
          fifth_u=(0, -44, 0), fifth_l=(0, -26, 0),
      ), "ease_out"),
      (1.0, p_base(
          pelvis=(0, 38, 0), chest=(0, 20, 0), rump=(0, -26, 0),
          neck=(0, 36, 0), head=(0, -56, 0), jaw=(0, 34, 0),
          **{"neck.pos": (0.15, 0.0, -0.09)},
          ear_l=(44, -52, 0), ear_r=(-44, -52, 0),
          leg_fu_l=(-44, -64, 0), leg_fl_l=(0, 94, 0),
          leg_fu_r=(44, -64, 0), leg_fl_r=(0, 94, 0),
          leg_hu_l=(0, -26, 0), leg_hl_l=(0, 32, 0),
          leg_hu_r=(0, -26, 0), leg_hl_r=(0, 32, 0),
          fifth_u=(0, -50, 0), fifth_l=(0, -30, 0),
      )),
  ]
  crouch_poses = sample_keyframes(crouch_keys, 10, loop=False)
  crouch_poses = add_tremble(crouch_poses, "fifth_u", amp=(4.0, 6.0, 16.0), seed=31)
  crouch_poses = add_tremble(crouch_poses, "fifth_l", amp=(5.0, 7.0, 20.0), seed=37)

  # 6. leap (8f): head thrust far forward & low like a missile, jaws wide, paws reaching!
  leap_poses = sample_keyframes([
      (0.0, crouch_poses[-1], "snap"),
      (0.35, {
          "root_pos": (0.20, 0.0, 0.34),
          "pelvis": (0, -14, 0), "chest": (0, 8, 0), "rump": (0, 16, 0),
          "neck": (0, 32, 0), "head": (0, -24, 0), "jaw": (0, 46, 0),
          "neck.pos": (0.16, 0.0, -0.05),
          "ear_l": (36, -48, 0), "ear_r": (-36, -48, 0),
          "leg_fu_l": (-18, -64, 0), "leg_fl_l": (0, 12, 0),
          "leg_fu_r": (18, -60, 0), "leg_fl_r": (0, 10, 0),
          "leg_hu_l": (0, 54, 0), "leg_hl_l": (0, -22, 0),
          "leg_hu_r": (0, 54, 0), "leg_hl_r": (0, -22, 0),
          "fifth_u": (0, 36, 0), "fifth_l": (0, 22, 0),
      }, "smooth"),
      (0.75, p_base(
          pelvis=(0, 16, 0), chest=(0, 6, 0), neck=(0, -10, 0), jaw=(0, 12, 0),
          leg_fu_l=(0, -28, 0), leg_fl_l=(0, 50, 0),
          leg_fu_r=(0, -28, 0), leg_fl_r=(0, 50, 0),
          leg_hu_l=(0, -20, 0), leg_hl_l=(0, 26, 0),
          leg_hu_r=(0, -20, 0), leg_hl_r=(0, 26, 0),
          fifth_u=(0, -24, 0),
      ), "ease_out"),
      (1.0, p_base()),
  ], 8, loop=False)

  # 7. bite (7f)
  bite_poses = sample_keyframes([
      (0.0, p_base(chest=(0, -10, 0), neck=(0, -16, 0), head=(0, -12, 0), jaw=(0, 16, 0)), "anticipate"),
      (0.38, p_base(
          pelvis=(0, 10, 0), chest=(0, 14, 0), neck=(0, 22, 0), head=(0, 8, 0), jaw=(0, 48, 0),
          ear_l=(26, -34, 0), ear_r=(-26, -34, 0),
          leg_fu_l=(0, -16, 0), leg_fu_r=(0, 14, 0), fifth_u=(0, -26, 12),
      ), "snap"),
      (0.65, p_base(
          pelvis=(0, 12, 0), chest=(0, 16, 0), neck=(0, 24, 0), head=(0, 12, 0), jaw=(0, -2, 0),
          ear_l=(22, -26, 0), ear_r=(-22, -26, 0), fifth_u=(0, -20, -12),
      ), "ease_out"),
      (1.0, p_base()),
  ], 7, loop=False)

  # 8. bring° (8f)
  bring_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s, c = math.sin(ph), math.cos(ph)
    bring_poses.append(p_base(
        pelvis=(s * 5.0, -5.0 + math.sin(2.0 * ph) * 3.0, s * 4.0),
        chest=(-s * 4.0, -8.0, -s * 5.0),
        neck=(0, -18.0 + math.sin(2.0 * ph) * 4.0, -s * 5.0),
        head=(s * 4.0, 10.0, -s * 4.0),
        jaw=(0, 18.0, 0),
        ear_l=(-10, 10, 0), ear_r=(10, 10, 0),
        leg_fu_l=(0, s * 30.0, 0), leg_fl_l=(0, max(0.0, -c) * 36.0, 0),
        leg_fu_r=(0, -s * 30.0, 0), leg_fl_r=(0, max(0.0, c) * 36.0, 0),
        leg_hu_l=(0, -s * 26.0, 0), leg_hl_l=(0, -max(0.0, c) * 30.0, 0),
        leg_hu_r=(0, s * 26.0, 0), leg_hl_r=(0, -max(0.0, -c) * 30.0, 0),
        fifth_u=(0, -24.0, math.sin(ph * 2.0) * 32.0 * wag_scale),
        fifth_l=(0, -18.0, math.cos(ph * 2.0) * 28.0),
    ))

  # 9. hit (5f)
  hit_poses = sample_keyframes([
      (0.0, p_base()),
      (0.35, p_base(
          pelvis=(-14, -10, -18), chest=(-10, -8, -14), neck=(12, -16, 22),
          head=(16, -12, 18), jaw=(0, 26, 0),
          leg_fu_l=(0, -24, 0), leg_fu_r=(0, 26, 0), fifth_u=(0, 14, -28),
      ), "snap"),
      (1.0, p_base()),
  ], 5, loop=False)

  # 10. lie_down (6f), 11. lie° (4f), 12. asleep° (4f): settled flat and peaceful!
  pose_lie = p_base(
      pelvis=(0, 4, 0), chest=(0, 2, 0), neck=(0, -8, 0), head=(0, 10, 0),
      ear_l=(10, -8, 0), ear_r=(-10, -8, 0),
      leg_fu_l=(-10, -78, 0), leg_fl_l=(0, 14, 0),
      leg_fu_r=(10, -78, 0), leg_fl_r=(0, 14, 0),
      leg_hu_l=(14, -76, 0), leg_hl_l=(0, 88, 0),
      leg_hu_r=(-14, -76, 0), leg_hl_r=(0, 88, 0),
      fifth_u=(0, 52, 22), fifth_l=(0, 24, 24),
  )
  lie_down_poses = sample_keyframes([(0.0, p_base()), (0.5, p_base(
      pelvis=(0, 14, 0), leg_fu_l=(0, -40, 0), leg_fl_l=(0, 58, 0),
      leg_fu_r=(0, -40, 0), leg_fl_r=(0, 58, 0),
      leg_hu_l=(0, -42, 0), leg_hl_l=(0, 54, 0),
      leg_hu_r=(0, -42, 0), leg_hl_r=(0, 54, 0),
  )), (1.0, pose_lie)], 6, loop=False)

  lie_poses = add_breath([dict(pose_lie) for _ in range(4)], {
      "chest": (0, 2.0, 0), "head": (0, 2.5, 4.0), "fifth_u": (0, 4.0, 16.0 * wag_scale),
  })

  # Asleep: curled flat on its belly with chin resting gently on front paws and fifth leg relaxed.
  pose_asleep = p_base(
      pelvis=(0, 6, 8), chest=(2, 6, 10), rump=(-2, 2, -6),
      neck=(6, 26, 14), head=(14, 16, 10),
      ear_l=(28, -22, 0), ear_r=(-22, -22, 0),
      leg_fu_l=(-14, -84, 0), leg_fl_l=(0, 14, 0),
      leg_fu_r=(14, -82, 0), leg_fl_r=(0, 18, 0),
      leg_hu_l=(18, -80, 0), leg_hl_l=(0, 94, 0),
      leg_hu_r=(-12, -78, 0), leg_hl_r=(0, 92, 0),
      fifth_u=(10, 62, 28), fifth_l=(6, 26, 24),
  )
  asleep_poses = add_breath([dict(pose_asleep) for _ in range(4)], {
      "chest": (0, 3.0, 0), "neck": (0, 2.5, 0),
  })

  # 13. sit° (6f): upright, proud, head cocked warmly, fifth leg wagging across the ground!
  sit_poses = []
  for i in range(6):
    ph = 2.0 * math.pi * i / 6.0
    wag = math.sin(ph) * 30.0 * wag_scale
    sit_poses.append(p_base(
        pelvis=(0, -34, 0), chest=(0, -8, 0), rump=(0, -8, 0),
        neck=(6, 24, 4), head=(16 + math.sin(ph) * 4.5, 14, 6),
        ear_l=(-12, 12, 0), ear_r=(12, 12, 0),
        leg_fu_l=(0, 34, 0), leg_fl_l=(0, 4, 0),
        leg_fu_r=(0, 34, 0), leg_fl_r=(0, 4, 0),
        leg_hu_l=(12, -46, 0), leg_hl_l=(0, 54, 0),
        leg_hu_r=(-12, -46, 0), leg_hl_r=(0, 54, 0),
        fifth_u=(0, 46, wag), fifth_l=(0, 16, wag * 0.8),
    ))

  # 14. shake (8f)
  shake_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * 2.0 * i / 8.0
    shake_poses.append(p_base(
        pelvis=(math.sin(ph - 1.2) * 14.0, 4, 0),
        chest=(math.sin(ph - 0.6) * 22.0, 4, 0),
        neck=(math.sin(ph) * 28.0, 12, 0),
        head=(math.sin(ph + 0.3) * 34.0, 8, 0),
        ear_l=(math.sin(ph + 0.8) * 38.0, -10, 0),
        ear_r=(math.sin(ph + 0.8) * 38.0, -10, 0),
        fifth_u=(math.sin(ph - 1.6) * 24.0, 0, math.sin(ph - 1.8) * 32.0),
        fifth_l=(0, 0, math.sin(ph - 2.2) * 34.0),
    ))

  # 15. dead (6f)
  dead_poses = sample_keyframes([
      (0.0, p_base(pelvis=(14, -6, 0), head=(12, -10, 0))),
      (0.45, p_base(
          pelvis=(48, 8, -12), chest=(14, 12, -8), neck=(12, 18, 10),
          leg_fu_l=(-20, -34, 0), leg_fl_l=(0, 42, 0),
          leg_fu_r=(18, 22, 0), leg_fl_r=(0, 34, 0),
          leg_hu_l=(-16, -24, 0), leg_hu_r=(20, 32, 0),
          fifth_u=(18, 26, -20),
      ), "ease_in"),
      (1.0, p_base(
          pelvis=(86, 4, -18), chest=(8, 14, -12), rump=(-10, -8, 14),
          neck=(10, 24, 16), head=(6, 18, 12), jaw=(0, 22, 0),
          ear_l=(24, -18, 0), ear_r=(-24, -18, 0),
          leg_fu_l=(-18, -52, 16), leg_fl_l=(0, 48, 0),
          leg_fu_r=(24, 34, -12), leg_fl_r=(0, 28, 0),
          leg_hu_l=(-12, -46, 14), leg_hl_l=(0, 56, 0),
          leg_hu_r=(22, 26, -14), leg_hl_r=(0, -24, 0),
          fifth_u=(20, 42, -32), fifth_l=(12, 26, -24),
      ), "snap"),
  ], 6, loop=False)

  # 16. get_up (6f)
  get_up_poses = sample_keyframes([
      (0.0, pose_lie),
      (0.45, p_base(
          pelvis=(0, -20, 0), neck=(0, 12, 0),
          leg_fu_l=(0, 20, 0), leg_fu_r=(0, 20, 0),
          leg_hu_l=(0, -56, 0), leg_hl_l=(0, 66, 0),
          leg_hu_r=(0, -56, 0), leg_hl_r=(0, 66, 0),
      )),
      (1.0, p_base()),
  ], 6, loop=False)

  anims = [
      AnimDef("stand", stand_poses, ticks=8, loop=True),
      AnimDef("sniff", sniff_poses, ticks=5, loop=False),
      AnimDef("walk", walk_poses, ticks=5, loop=True, events=[1, 5]),
      AnimDef("run", run_poses, ticks=4, loop=True, events=[1, 5]),
      AnimDef("crouch", crouch_poses, ticks=4, loop=False, events=[0, 8]),
      AnimDef("leap", leap_poses, ticks=4, loop=False, events=[3, 6]),
      AnimDef("bite", bite_poses, ticks=4, loop=False, events=[3]),
      AnimDef("bring", bring_poses, ticks=5, loop=True, events=[1, 5]),
      AnimDef("hit", hit_poses, ticks=4, loop=False),
      AnimDef("lie_down", lie_down_poses, ticks=5, loop=False),
      AnimDef("lie", lie_poses, ticks=10, loop=True),
      AnimDef("asleep", asleep_poses, ticks=12, loop=True),
      AnimDef("sit", sit_poses, ticks=8, loop=True),
      AnimDef("shake", shake_poses, ticks=3, loop=False),
      AnimDef("dead", dead_poses, ticks=5, loop=False, events=[4]),
      AnimDef("get_up", get_up_poses, ticks=5, loop=False),
  ]

  if is_good:
    point_poses = sample_keyframes([
        (0.0, sit_poses[0]),
        (0.5, p_base(
            pelvis=(0, -32, 0), chest=(0, -10, 0),
            neck=(0, 14, 0), head=(0, 16, 0),
            ear_l=(-14, 18, 0), ear_r=(14, 18, 0),
            leg_fu_l=(0, -36, 0), leg_fl_l=(0, 24, 0),
            leg_fu_r=(0, 32, 0),
            leg_hu_l=(12, -46, 0), leg_hl_l=(0, 54, 0),
            leg_hu_r=(-12, -46, 0), leg_hl_r=(0, 54, 0),
            fifth_u=(0, 30, 0),
        )),
        (1.0, p_base(
            pelvis=(0, -32, 0), chest=(0, -10, 0),
            neck=(0, 12, 0), head=(0, 16, 0),
            ear_l=(-14, 20, 0), ear_r=(14, 20, 0),
            leg_fu_l=(0, -40, 0), leg_fl_l=(0, 20, 0),
            leg_fu_r=(0, 32, 0),
            leg_hu_l=(12, -46, 0), leg_hl_l=(0, 54, 0),
            leg_hu_r=(-12, -46, 0), leg_hl_r=(0, 54, 0),
            fifth_u=(0, 28, 12),
        )),
    ], 6, loop=False)

    wag_poses = []
    for i in range(6):
      ph = 2.0 * math.pi * i / 6.0
      s = math.sin(ph)
      wag_poses.append(p_base(
          pelvis=(s * 5.0, 2, s * 8.0), rump=(s * 8.0, -4, s * 16.0),
          chest=(-s * 4.0, 4, -s * 6.0), neck=(s * 5.0, -8, -s * 6.0),
          head=(s * 8.0, 6, -s * 4.0), jaw=(0, 14, 0),
          ear_l=(-10, 12, 0), ear_r=(10, 12, 0),
          fifth_u=(0, -24, s * 44.0),
      ))

    dig_poses = []
    for i in range(6):
      ph = 2.0 * math.pi * i / 6.0
      s = math.sin(ph)
      dig_poses.append(p_base(
          pelvis=(0, 22, 0), chest=(0, 14, 0), rump=(0, -14, 0),
          neck=(0, 16, 0), head=(0, 12, 0),
          leg_fu_l=(0, -34 + s * 28.0, 0), leg_fl_l=(0, 42 - s * 22.0, 0),
          leg_fu_r=(0, -34 - s * 28.0, 0), leg_fl_r=(0, 42 + s * 22.0, 0),
          fifth_u=(0, -28, s * 22.0),
      ))

    howl_poses = sample_keyframes([
        (0.0, sit_poses[0]),
        (0.35, p_base(
            pelvis=(0, -38, 0), chest=(0, -14, 0),
            neck=(0, -24, 0), head=(0, -42, 0), jaw=(0, 32, 0),
            ear_l=(18, -28, 0), ear_r=(-18, -28, 0),
            leg_fu_l=(0, 36, 0), leg_fu_r=(0, 36, 0),
            leg_hu_l=(12, -46, 0), leg_hl_l=(0, 54, 0),
            leg_hu_r=(-12, -46, 0), leg_hl_r=(0, 54, 0),
            fifth_u=(0, 38, 0),
        )),
        (0.80, p_base(
            pelvis=(0, -38, 0), chest=(0, -16, 0),
            neck=(0, -28, 0), head=(0, -46, 0), jaw=(0, 36, 0),
            ear_l=(20, -30, 0), ear_r=(-20, -30, 0),
            leg_fu_l=(0, 36, 0), leg_fu_r=(0, 36, 0),
            leg_hu_l=(12, -46, 0), leg_hl_l=(0, 54, 0),
            leg_hu_r=(-12, -46, 0), leg_hl_r=(0, 54, 0),
            fifth_u=(0, 38, 8),
        )),
        (1.0, sit_poses[0]),
    ], 7, loop=False)

    roll_poses = sample_keyframes([
        (0.0, pose_lie),
        (0.35, p_base(
            pelvis=(152, 0, 0), chest=(12, 4, 0), head=(14, 12, 0), jaw=(0, 18, 0),
            leg_fu_l=(-18, -32, 0), leg_fl_l=(0, 62, 0),
            leg_fu_r=(18, -24, 0), leg_fl_r=(0, 52, 0),
            leg_hu_l=(-16, -28, 0), leg_hl_l=(0, 56, 0),
            leg_hu_r=(16, -34, 0), leg_hl_r=(0, 60, 0),
            fifth_u=(0, -16, 22),
        )),
        (0.68, p_base(
            pelvis=(194, 0, 0), chest=(-12, 4, 0), head=(-14, 12, 0), jaw=(0, 18, 0),
            leg_fu_l=(-16, -24, 0), leg_fl_l=(0, 52, 0),
            leg_fu_r=(18, -34, 0), leg_fl_r=(0, 62, 0),
            leg_hu_l=(-16, -34, 0), leg_hl_l=(0, 60, 0),
            leg_hu_r=(16, -24, 0), leg_hl_r=(0, 52, 0),
            fifth_u=(0, -16, -22),
        )),
        (1.0, pose_lie),
    ], 8, loop=False)

    anims.extend([
        AnimDef("point", point_poses, ticks=6, loop=False),
        AnimDef("wag", wag_poses, ticks=4, loop=True),
        AnimDef("dig", dig_poses, ticks=4, loop=False, events=[1, 4]),
        AnimDef("howl", howl_poses, ticks=7, loop=False, events=[2]),
        AnimDef("roll_over", roll_poses, ticks=6, loop=False),
    ])

  return Figure(
      name=name,
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=128,
      radius=0.45,
      height=0.95,
  )


def build():
  """Entry point called by tools/figures.py."""
  return build_dog_figure(name="dog", is_good=False)
