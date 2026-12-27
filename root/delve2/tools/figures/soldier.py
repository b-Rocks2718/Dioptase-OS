"""Sculpt and animate `soldier`, `guard`, and `verger` (stone sentinels of the Halls).

A turned pillar with a skittle-shaped head, tall ceremonial hat, round foot plate that
tilts side to side as it marches, pegged sword and shield arms (or broom for verger),
and a smooth square breast field (tag `sign`) where the game draws a living sign.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, box, wedge, slab, rod, stone,
    sample_keyframes, add_breath, fbm3, voronoi3, smoothstep,
)

PART_PILLAR = 1
PART_BASE = 2
PART_HEAD = 3
PART_HAT = 4
PART_SIGN = 5
PART_ARM = 6
PART_SWORD = 7
PART_SHIELD = 8
PART_GOLD = 9
PART_BROOM = 10


def build_sentinel(variant="soldier"):
  """Build `soldier` (stocky stone toy), `guard` (slimmer gilded Order copy), or `verger`."""
  is_guard = variant in ("guard", "verger")
  is_verger = (variant == "verger")
  h_scale = 0.96 if is_verger else 1.0
  w_scale = 0.84 if is_guard else 1.0

  sk = Skeleton()
  sk.add("plate", "root", (0.0, 0.0, 0.06))
  sk.add("body", "plate", (0.0, 0.0, 0.55 * h_scale))
  sk.add("chest", "body", (0.0, 0.0, 1.18 * h_scale))
  sk.add("head", "chest", (0.0, 0.0, 1.62 * h_scale))
  # Pegged arms at shoulder height.
  sy = 0.34 * w_scale
  sk.add("arm_r", "chest", (0.0, -sy, 1.38 * h_scale))
  sk.add("forearm_r", "arm_r", (0.06, -sy - 0.06, 1.04 * h_scale))
  sk.add("arm_l", "chest", (0.0, sy, 1.38 * h_scale))
  sk.add("forearm_l", "arm_l", (0.06, sy + 0.06, 1.04 * h_scale))

  m = Mesh()

  # --- Round Foot Plate (chess-piece/toy base that rocks side-to-side in march!) ---
  plate_prof = [
      (0.36 * w_scale, 0.0),
      (0.38 * w_scale, 0.05),
      (0.33 * w_scale, 0.11),
      (0.24 * w_scale, 0.16),
  ]
  m.merge(revolve(plate_prof, sides=8, bone="plate", part=PART_BASE, importance=1.0, smooth=True))

  # --- Turned Pillar Body (chess-skittle lathe profile) ---
  pillar_prof = [
      (0.22 * w_scale, 0.14 * h_scale),
      (0.26 * w_scale, 0.42 * h_scale),
      (0.20 * w_scale, 0.72 * h_scale),
      (0.25 * w_scale, 0.96 * h_scale),
      (0.31 * w_scale, 1.24 * h_scale),
      (0.32 * w_scale, 1.46 * h_scale),
      (0.18 * w_scale, 1.56 * h_scale),
  ]
  pillar_bones = [
      "plate",
      [("plate", 0.4), ("body", 0.6)],
      "body",
      [("body", 0.5), ("chest", 0.5)],
      "chest",
      "chest",
      "chest",
  ]
  m.merge(revolve(pillar_prof, sides=8, ring_bones=pillar_bones,
                  part=PART_PILLAR, importance=1.1, smooth=True))

  # Gilded collar & waist rings on Order guards / verger.
  if is_guard:
    for gz, gr in ((0.96 * h_scale, 0.275 * w_scale), (1.46 * h_scale, 0.335 * w_scale)):
      m.merge(revolve([(gr, gz - 0.025), (gr, gz + 0.025)], sides=8,
                      cap_start=False, cap_end=False, bone="chest", part=PART_GOLD,
                      importance=1.2, smooth=True))

  # --- Smooth Square Sign Field on the Breast (tag `sign` faces +x!) ---
  sx_front = 0.29 * w_scale
  m.merge(box(center=(sx_front, 0.0, 1.24 * h_scale), size=(0.08, 0.38 * w_scale, 0.38 * h_scale),
              bone="chest", part=PART_SIGN, importance=3.4, smooth=False))
  # Raised gilded/carved frame strips around the sign square.
  if is_guard:
    fw = 0.41 * w_scale
    fh = 0.41 * h_scale
    m.merge(box(center=(sx_front - 0.01, 0.0, 1.24 * h_scale), size=(0.06, fw, fh),
                bone="chest", part=PART_GOLD, importance=1.2, smooth=False))

  # --- Skittle-Shaped Head + Tall Ceremonial Hat (2.3 m overall!) ---
  head_prof = [
      (0.13 * w_scale, 1.55 * h_scale),
      (0.185 * w_scale, 1.70 * h_scale),
      (0.175 * w_scale, 1.84 * h_scale),
      (0.14 * w_scale, 1.94 * h_scale),
  ]
  m.merge(revolve(head_prof, sides=8, bone="head", part=PART_HEAD, importance=2.6, smooth=True))

  # Tall shako / grenadier stone hat (makes the 2.3 m silhouette unmistakable at 12 m!).
  hat_top_r = 0.21 * w_scale if not is_guard else 0.17 * w_scale
  hat_h = 2.24 * h_scale if is_verger else 2.32 * h_scale
  hat_prof = [
      (0.17 * w_scale, 1.88 * h_scale),
      (0.22 * w_scale, 1.92 * h_scale),  # brim
      (0.165 * w_scale, 1.95 * h_scale),
      (hat_top_r, hat_h - 0.05),
      (hat_top_r * 0.72, hat_h),
  ]
  hat_m = revolve(hat_prof, sides=7, bone="head", part=PART_HAT, importance=1.5, smooth=True)
  if is_verger:
    # Chipped notch in the verger's old hat rim!
    hat_m.deform(lambda p, _: (p[0], p[1], p[2] - (0.09 if (p[0] > 0.05 and p[1] > 0.05 and p[2] > 2.05) else 0.0)))
  m.merge(hat_m)

  # --- Pegged Arms (stuck on like wooden/stone toy pegs at shoulders) ---
  for side, sgn in (("r", -1.0), ("l", 1.0)):
    b_up = f"arm_{side}"
    b_lo = f"forearm_{side}"
    p0 = (0.0, sgn * sy, 1.38 * h_scale)
    p1 = (0.06, sgn * (sy + 0.07), 1.04 * h_scale)
    p2 = (0.28, sgn * (sy + 0.05), 0.96 * h_scale)
    # Shoulder peg boss.
    m.merge(rod((0.0, sgn * (sy - 0.08), 1.38 * h_scale), (0.0, sgn * (sy + 0.06), 1.38 * h_scale),
                r0=0.065, r1=0.065, sides=5, bone=b_up, part=PART_ARM, importance=0.8, smooth=True))
    m.merge(rod(p0, p1, r0=0.072 * w_scale, r1=0.058 * w_scale, sides=5,
                bone=b_up, part=PART_ARM, importance=0.9, smooth=True))
    m.merge(rod(p1, p2, r0=0.058 * w_scale, r1=0.050 * w_scale, sides=5,
                bone=b_lo, part=PART_ARM, importance=0.9, smooth=True))
    # Blocky stone hand fist.
    m.merge(box(center=(p2[0] + 0.03, p2[1], p2[2]), size=(0.11, 0.09, 0.09),
                bone=b_lo, part=PART_HEAD, importance=1.0, smooth=True))

  if is_verger:
    # Verger's long wooden broom with splayed bristle brush held in right hand!
    m.merge(rod((0.26, -sy - 0.04, 1.68), (0.36, -sy + 0.02, 0.16), r0=0.022, r1=0.022,
                sides=5, bone="forearm_r", part=PART_SWORD, importance=1.0, smooth=True))
    m.merge(wedge(center=(0.37, -sy + 0.03, 0.14), size=(0.12, 0.36, 0.26),
                  top_scale=(0.55, 0.35), bone="forearm_r", part=PART_BROOM,
                  importance=1.5, smooth=False))
  else:
    # Right hand: broad stone/slate sword with crossguard!
    hy = -(sy + 0.05)
    m.merge(box(center=(0.32, hy, 1.00 * h_scale), size=(0.06, 0.24, 0.05),
                bone="forearm_r", part=PART_GOLD if is_guard else PART_SWORD, importance=1.1, smooth=True))
    m.merge(slab((0.32, hy, 1.02 * h_scale), (0.48, hy, 1.98 * h_scale),
                 w0=0.11, t0=0.036, w1=0.025, t1=0.016, up_hint=(0, 1, 0),
                 bone="forearm_r", part=PART_SWORD, importance=1.4, smooth=False))
    # Left hand: tall kite/heater stone shield!
    ly = sy + 0.10
    m.merge(wedge(center=(0.32, ly, 1.08 * h_scale), size=(0.07, 0.44 * w_scale, 0.82 * h_scale),
                  top_scale=(0.90, 1.15), rot=(0, 0, -14),
                  bone="forearm_l", part=PART_SHIELD, importance=1.8, smooth=False))

  tags = [
      TagDef("eyes", "head", (0.19 * w_scale, 0.0, 1.78 * h_scale), (1.0, 0.0, 0.0)),
      TagDef("sign", "chest", (sx_front + 0.045, 0.0, 1.24 * h_scale), (1.0, 0.0, 0.0)),
      TagDef("hand_l", "forearm_l", (0.31, sy + 0.05, 0.96 * h_scale), (1.0, 0.0, 0.0)),
      TagDef("hand_r", "forearm_r", (0.31, -(sy + 0.05), 0.96 * h_scale), (1.0, 0.0, 0.0)),
      TagDef("core", "chest", (0.0, 0.0, 1.24 * h_scale), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the stone Soldier or Verger's chiseled armour, base plate, and weapon or broom."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=3.8, octaves=3, seed=51)
    n2 = fbm3(P, scale=14.0, octaves=2, seed=83)
    _, edge_d, _ = voronoi3(P, scale=3.2, seed=67)
    crack = 1.0 - smoothstep(0.015, 0.06, edge_d)

    if is_guard:
      # Pale carved Order limestone with subtle indigo trim & gold leaf!
      base_st = np.array([0.62, 0.60, 0.55])
      hat_col = np.array([0.24, 0.26, 0.42])  # deep Order indigo hat
      sw_col = np.array([0.52, 0.55, 0.60])
      sh_col = np.array([0.26, 0.28, 0.44])
    else:
      # Older deep-made river/slate toy soldier: warmer grey stone & dark slate hat.
      base_st = np.array([0.50, 0.48, 0.45])
      hat_col = np.array([0.26, 0.29, 0.35])
      sw_col = np.array([0.36, 0.40, 0.46])
      sh_col = np.array([0.40, 0.42, 0.46])

    rgb[:] = base_st + (n1[:, None] - 0.5) * 0.12 + (n2[:, None] - 0.5) * 0.05
    rgb[part == PART_BASE] = np.array([0.34, 0.35, 0.38]) + (n1[part == PART_BASE, None] - 0.5) * 0.10
    rgb[part == PART_HAT] = hat_col + (n1[part == PART_HAT, None] - 0.5) * 0.10
    rgb[part == PART_SWORD] = sw_col + (n2[part == PART_SWORD, None] - 0.5) * 0.09
    rgb[part == PART_SHIELD] = sh_col + (n1[part == PART_SHIELD, None] - 0.5) * 0.10

    # Smooth dark-slate sign field on the breast (high contrast for glowing game sign!).
    is_sg = (part == PART_SIGN)
    if is_verger:
      # Worn, chalky scratched field where the verger's sign wore away centuries ago.
      rgb[is_sg] = np.array([0.46, 0.45, 0.42]) + (n1[is_sg, None] - 0.5) * 0.16
    else:
      rgb[is_sg] = np.array([0.20, 0.22, 0.27]) + (n2[is_sg, None] - 0.5) * 0.05

    # Skittle head: two austere chalk/carved dot eyes + straight mouth slit!
    is_hd = (part == PART_HEAD) & (P[:, 0] > 0.10) & (N[:, 0] > 0.4)
    d_el = np.sqrt((P[:, 1] - 0.055) ** 2 + (P[:, 2] - 1.79 * h_scale) ** 2)
    d_er = np.sqrt((P[:, 1] + 0.055) ** 2 + (P[:, 2] - 1.79 * h_scale) ** 2)
    edot = is_hd & ((d_el < 0.022) | (d_er < 0.022))
    rgb[edot] = np.array([0.90, 0.88, 0.80]) if not is_guard else np.array([0.92, 0.80, 0.36])
    shine[edot] = 16
    mouth = is_hd & (np.abs(P[:, 1]) < 0.05) & (np.abs(P[:, 2] - 1.70 * h_scale) < 0.012)
    rgb[mouth] = np.array([0.22, 0.22, 0.25])

    # Gold leaf trim (glimmers in the dark at least light 16).
    is_gd = (part == PART_GOLD)
    rgb[is_gd] = np.array([0.82, 0.66, 0.22]) + (n2[is_gd, None] - 0.5) * 0.10
    shine[is_gd] = 16

    # Broom straw bristles on verger.
    is_br = (part == PART_BROOM)
    br_lines = np.sin(P[:, 1] * 140.0 + n2 * 5.0) * 0.08
    rgb[is_br] = np.array([0.58, 0.46, 0.26]) + br_lines[is_br, None]

    # Shield rim trim (chalk on old soldier, gold on Order guard).
    sh_rim = (part == PART_SHIELD) & ((np.abs(P[:, 1] - (sy + 0.10)) > 0.16 * w_scale) | (P[:, 2] > 1.42 * h_scale))
    rgb[sh_rim] = np.array([0.82, 0.66, 0.22]) if is_guard else np.array([0.86, 0.84, 0.78])
    if is_guard:
      shine[sh_rim] = 16

    # Stone weathering & wear cracks (extra weathered on verger).
    c_amt = 0.34 if is_verger else 0.20
    non_glow = ~(is_gd | edot)
    rgb[non_glow] *= (1.0 - c_amt * crack[non_glow, None]) * (1.0 - 0.26 * hidden[non_glow, None])
    return np.clip(rgb, 0.0, 1.0), shine

  def pb(**kw):
    """Build a grounded pose dictionary for the Soldier or Verger."""
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  # --- Animations ---
  if is_verger:
    # Verger: stand°, sweep°, walk°, listen, write U/D/L/R, nod, shake_head, bow, sit°.
    stand_p = add_breath([pb(arm_r=(0, 8, 0), arm_l=(0, 12, -10)) for _ in range(4)],
                         {"chest": (0, 2, 0), "head": (0, 2, 3)})
    sweep_p = []
    for i in range(8):
      ph = 2.0 * math.pi * i / 8.0
      s = math.sin(ph)
      sweep_p.append(pb(
          plate=(s * 4, 0, 0), body=(0, 10, s * 14), chest=(0, 6, s * 16), head=(0, 14, -s * 8),
          arm_r=(14, -22 + s * 18, 18 + s * 28), forearm_r=(0, -18, s * 16),
          arm_l=(-10, -24 - s * 16, -24 + s * 26), forearm_l=(0, -22, 0),
      ))
    walk_p = []
    for i in range(8):
      ph = 2.0 * math.pi * i / 8.0
      s = math.sin(ph)
      walk_p.append(pb(plate=(s * 12, 0, s * 8), body=(-s * 4, 4, -s * 6),
                       arm_r=(0, -s * 14, 0), arm_l=(0, s * 18, 0)))
    listen_p = sample_keyframes([
        (0.0, pb()),
        (0.5, pb(chest=(0, -4, 6), head=(16, -6, 12), arm_l=(14, -56, 22), forearm_l=(0, -68, 0))),
        (1.0, pb(chest=(0, -4, 6), head=(18, -6, 14), arm_l=(14, -58, 22), forearm_l=(0, -70, 0))),
    ], 6, loop=False)

    def make_write(p0, p1):
      """Sample a 4-frame left-arm writing gesture for the Verger between shoulder/forearm angles p0 and p1."""
      return sample_keyframes([
          (0.0, pb(chest=(0, 0, -6), arm_l=p0[0], forearm_l=p0[1])),
          (0.5, pb(chest=(0, 0, 0), arm_l=((p0[0][0]+p1[0][0])/2, (p0[0][1]+p1[0][1])/2, (p0[0][2]+p1[0][2])/2),
                   forearm_l=((p0[1][0]+p1[1][0])/2, (p0[1][1]+p1[1][1])/2, (p0[1][2]+p1[1][2])/2))),
          (1.0, pb(chest=(0, 0, 6), arm_l=p1[0], forearm_l=p1[1])),
      ], 4, loop=False)

    wu = make_write(((10, -20, 12), (0, -20, 0)), ((10, -110, 12), (0, -20, 0)))
    wd = make_write(((10, -110, 12), (0, -20, 0)), ((10, -20, 12), (0, -20, 0)))
    wl = make_write(((10, -68, -28), (0, -24, 0)), ((10, -68, 36), (0, -24, 0)))
    wr = make_write(((10, -68, 36), (0, -24, 0)), ((10, -68, -28), (0, -24, 0)))

    nod_p = sample_keyframes([(0.0, pb()), (0.35, pb(head=(0, 22, 0))),
                              (0.7, pb(head=(0, -8, 0))), (1.0, pb())], 6, loop=False)
    shk_p = sample_keyframes([(0.0, pb()), (0.28, pb(head=(0, 0, 26))),
                              (0.65, pb(head=(0, 0, -26))), (1.0, pb())], 6, loop=False)
    bow_p = sample_keyframes([
        (0.0, pb()),
        (0.45, pb(body=(0, 24, 0), chest=(0, 22, 0), head=(0, 16, 0), arm_l=(0, 24, 18))),
        (1.0, pb()),
    ], 7, loop=False)
    sit_p = add_breath([pb(body=(0, 12, 0), chest=(0, 8, 0), head=(0, 6, 0),
                           arm_r=(0, -18, 0), arm_l=(0, -18, 0)) for _ in range(4)],
                       {"chest": (0, 2, 0)})
    anims = [
        AnimDef("stand", stand_p, ticks=12, loop=True),
        AnimDef("sweep", sweep_p, ticks=6, loop=True, events=[2, 6]),
        AnimDef("walk", walk_p, ticks=7, loop=True, events=[2, 6]),
        AnimDef("listen", listen_p, ticks=7, loop=False),
        AnimDef("write_u", wu, ticks=6, loop=False, events=[2]),
        AnimDef("write_d", wd, ticks=6, loop=False, events=[2]),
        AnimDef("write_l", wl, ticks=6, loop=False, events=[2]),
        AnimDef("write_r", wr, ticks=6, loop=False, events=[2]),
        AnimDef("nod", nod_p, ticks=5, loop=False),
        AnimDef("shake_head", shk_p, ticks=5, loop=False),
        AnimDef("bow", bow_p, ticks=7, loop=False),
        AnimDef("sit", sit_p, ticks=12, loop=True),
    ]
  else:
    # Soldier & Guard: stand°, march°, turn, raise (0.8s!), strike, thrust,
    # shield_up°, shield_away, salute, hit, off, stand_up, dead.
    stand_p = add_breath([pb(arm_l=(0, -16, -12), arm_r=(0, -8, 0)) for _ in range(4)],
                         {"chest": (0, 1.5, 0), "arm_r": (0, 2.0, 0)})
    # March: chess-piece rock from side to side on its round plate!
    march_p = []
    for i in range(8):
      ph = 2.0 * math.pi * i / 8.0
      s = math.sin(ph)
      march_p.append(pb(
          plate=(s * 14.0, 0, s * 10.0),
          body=(-s * 4.0, 4, -s * 6.0),
          chest=(0, 2, -s * 8.0),
          arm_r=(0, -12 - s * 16.0, 0),
          arm_l=(0, -20 + s * 10.0, -14),
      ))
    turn_p = sample_keyframes([
        (0.0, pb()),
        (0.5, pb(plate=(10, 0, 24), chest=(0, 0, 28), arm_r=(0, -24, 0), arm_l=(0, -26, -18))),
        (1.0, pb()),
    ], 5, loop=False)
    # Raise (0.8 s telegraph = 8f @ 6t): sword lifted towering overhead!
    raise_p = sample_keyframes([
        (0.0, pb(arm_r=(0, -10, 0), arm_l=(0, -16, -12))),
        (0.35, pb(chest=(0, -8, -14), arm_r=(18, -74, -18), forearm_r=(0, -14, 0), arm_l=(0, -10, 16))),
        (0.75, pb(chest=(0, -14, -22), head=(0, -8, 12),
                  arm_r=(26, -138, -24), forearm_r=(0, -18, 0), arm_l=(0, 6, 26))),
        (1.0, pb(chest=(0, -16, -26), head=(0, -10, 14),
                 arm_r=(28, -156, -26), forearm_r=(0, -20, 0), arm_l=(0, 10, 30))),
    ], 8, loop=False)
    # Strike (8f so the fast downward cleave stays <= 35 deg per frame and never shrinks!).
    strike_p = sample_keyframes([
        (0.0, raise_p[-1]),
        (0.25, pb(chest=(0, -2, -6), arm_r=(10, -88, -6), forearm_r=(0, -20, 0), arm_l=(0, 8, 22))),
        (0.52, pb(plate=(0, 6, 12), chest=(0, 16, 22), arm_r=(-8, -12, 16), forearm_r=(0, 24, 0), arm_l=(0, 16, 28))),
        (0.72, pb(plate=(0, 8, 16), chest=(0, 20, 26), arm_r=(-10, 18, 20), forearm_r=(0, 34, 0), arm_l=(0, 18, 30))),
        (1.0, pb(arm_l=(0, -16, -12), arm_r=(0, -8, 0))),
    ], 8, loop=False)
    # Thrust (7f): straight piercing stab forward!
    thrust_p = sample_keyframes([
        (0.0, pb(chest=(0, 0, -22), arm_r=(0, 24, -18), forearm_r=(0, -56, 0))),
        (0.45, pb(plate=(0, 6, 16), chest=(0, 10, 28), arm_r=(0, -68, 16), forearm_r=(0, 58, 0),
                  arm_l=(0, 12, 26)), "snap"),
        (1.0, pb(arm_l=(0, -16, -12), arm_r=(0, -8, 0))),
    ], 7, loop=False)
    # Shield up° (4f) & shield_away (6f, when PULL tears its guard open!).
    sh_up = add_breath([pb(chest=(0, 4, 22), arm_l=(-18, -42, -46), forearm_l=(0, -24, -22),
                           arm_r=(0, -24, -12)) for _ in range(4)], {"chest": (0, 1.5, 0)})
    sh_away = sample_keyframes([
        (0.0, sh_up[0]),
        (0.45, pb(chest=(0, -10, -24), head=(0, -8, 16),
                  arm_l=(32, -28, 62), forearm_l=(0, 10, 24), arm_r=(0, 18, -20))),
        (1.0, pb(chest=(0, -4, -10), arm_l=(18, -14, 42), arm_r=(0, 10, -10))),
    ], 6, loop=False)
    # Salute (8f): kind response to GOODBYE — sword raised vertical in front of breast, head bows!
    salute_p = sample_keyframes([
        (0.0, pb()),
        (0.35, pb(chest=(0, -4, 0), arm_r=(-18, -48, 36), forearm_r=(0, -34, 16),
                  arm_l=(0, 10, 10))),
        (0.75, pb(chest=(0, -4, 0), head=(0, 14, 0),
                  arm_r=(-18, -54, 42), forearm_r=(0, -38, 18), arm_l=(0, 12, 12))),
        (1.0, pb()),
    ], 8, loop=False)
    hit_p = sample_keyframes([
        (0.0, pb()),
        (0.4, pb(plate=(-10, -12, -16), chest=(-10, -14, -18), head=(12, -16, 18),
                 arm_r=(18, -32, -24), arm_l=(-18, -28, 28))),
        (1.0, pb()),
    ], 5, loop=False)
    # Off (sinks together / powers down) & stand_up.
    pose_off = pb(body=(0, 18, 0), chest=(0, 24, 0), head=(0, 32, 0),
                  arm_r=(0, 26, 0), forearm_r=(0, 22, 0),
                  arm_l=(0, 26, 0), forearm_l=(0, 22, 0))
    off_p = sample_keyframes([(0.0, pb()), (0.5, pb(body=(0, 10, 0), chest=(0, 14, 0), head=(0, 18, 0))),
                              (1.0, pose_off)], 6, loop=False)
    stand_up_p = sample_keyframes([(0.0, pose_off), (0.5, pb(body=(0, 10, 0), chest=(0, 10, 0))),
                                   (1.0, pb())], 6, loop=False)
    # Dead (7f): topples over stiffly like a stone chess piece (steps <= 30 deg).
    dead_p = sample_keyframes([
        (0.0, pb()),
        (0.33, pb(plate=(0, -28, 0), arm_r=(0, -24, -18), arm_l=(0, -20, 18))),
        (0.66, pb(plate=(0, -58, 0), head=(0, -16, 0), arm_r=(0, -36, -28), arm_l=(0, -30, 28))),
        (1.0, pb(plate=(0, -88, 0), head=(0, -18, 0), arm_r=(0, -42, -32), arm_l=(0, -36, 32))),
    ], 7, loop=False)

    anims = [
        AnimDef("stand", stand_p, ticks=10, loop=True),
        AnimDef("march", march_p, ticks=6, loop=True, events=[2, 6]),
        AnimDef("turn", turn_p, ticks=5, loop=False),
        AnimDef("raise", raise_p, ticks=6, loop=False, events=[0, 7]),
        AnimDef("strike", strike_p, ticks=4, loop=False, events=[4]),
        AnimDef("thrust", thrust_p, ticks=4, loop=False, events=[3]),
        AnimDef("shield_up", sh_up, ticks=10, loop=True),
        AnimDef("shield_away", sh_away, ticks=5, loop=False, events=[2]),
        AnimDef("salute", salute_p, ticks=7, loop=False, events=[4]),
        AnimDef("hit", hit_p, ticks=4, loop=False),
        AnimDef("off", off_p, ticks=6, loop=False),
        AnimDef("stand_up", stand_up_p, ticks=6, loop=False),
        AnimDef("dead", dead_p, ticks=5, loop=False, events=[6]),
    ]

  return Figure(
      name=variant,
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=128,
      radius=0.42 * w_scale,
      height=2.30 * h_scale,
  )


def build():
  """Entry point for `soldier`."""
  return build_sentinel("soldier")
