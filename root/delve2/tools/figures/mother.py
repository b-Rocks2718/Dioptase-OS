"""Sculpt and animate `mother`: the 6 m pale-stone statue with crystal-rod hair and gentle hands.

Beautiful, classical, and solemn — no monster at all. Sculpted pale limestone with soft
draped vertical folds, a serene smooth featureless oval face, a long flowing cascade of
fine emerald crystal rods for hair, and expressive, believable articulated hands that
feel about, hold, rock, hum, and write signs in the air.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, loft_path, wedge, rod, slab, stone,
    sample_keyframes, add_breath, fbm3, smoothstep,
)

PART_DRAPE = 1
PART_SKIN = 2
PART_HAIR = 3
PART_HAND = 4


def build():
  """Construct the 6.0 m `mother` House boss Figure (~680 triangles, <= 185 frames)."""
  sk = Skeleton()
  sk.add("hem", "root", (0.0, 0.0, 0.25))
  sk.add("hips", "hem", (0.0, 0.0, 2.40))
  sk.add("waist", "hips", (0.0, 0.0, 3.45))
  sk.add("chest", "waist", (0.0, 0.0, 4.35))
  sk.add("neck", "chest", (0.0, 0.0, 5.05))
  sk.add("head", "neck", (0.0, 0.0, 5.38))
  sk.add("hair", "head", (-0.18, 0.0, 5.35))
  # Expressive long arms with shoulder, elbow, wrist/hand, and curling fingers!
  sk.add_mirror("sh_l", "chest", (0.0, 0.82, 4.82))
  sk.add_mirror("el_l", "sh_l", (0.28, 0.96, 3.68))
  sk.add_mirror("wr_l", "el_l", (0.72, 0.88, 2.75))
  sk.add_mirror("fg_l", "wr_l", (0.98, 0.82, 2.52))

  m = Mesh()

  # --- Classical Draped Gown in Soft Flowing Limestone Folds ---
  gown_prof = [
      (1.32, 0.04), (1.16, 0.85), (0.98, 1.85), (0.88, 2.65),
      (0.62, 3.45), (0.78, 4.20), (0.86, 4.78), (0.42, 5.05),
  ]
  gown_bones = [
      "hem", [("hem", 0.7), ("hips", 0.3)], [("hem", 0.3), ("hips", 0.7)], "hips",
      "waist", [("waist", 0.35), ("chest", 0.65)], "chest", "chest",
  ]
  drape = revolve(gown_prof, sides=10, ring_bones=gown_bones,
                  part=PART_DRAPE, importance=1.2, smooth=True)

  def soft_folds(p, _idx):
    """Sculpt draped vertical flutes on the lower gown and soften the upper bodice profile."""
    x, y, z = p
    ang = math.atan2(y, x)
    # Soft vertical Greek drapery flutes stronger along lower skirt, calm across bodice.
    skirt = 1.0 - smoothstep(2.4, 4.4, z)
    fold = 1.0 + (0.075 * math.sin(6.0 * ang) + 0.035 * math.cos(12.0 * ang)) * skirt
    # Graceful slight forward sweep of bodice & elliptical torso cross-section (narrower in x).
    ell_x = 0.78 + 0.14 * skirt
    return (x * ell_x * fold, y * fold, z)

  drape.deform(soft_folds)
  m.merge(drape)

  # Classical draped shoulder shawl / neckline mantle framing her collarbones.
  shawl_prof = [(0.92, 4.42), (0.94, 4.78), (0.56, 5.02), (0.30, 5.06)]
  shawl_m = revolve(shawl_prof, sides=8, cap_start=False, cap_end=True,
                    bone="chest", part=PART_DRAPE, importance=1.2, smooth=True)
  shawl_m.deform(lambda p, _: (p[0] * 0.72, p[1], p[2]))
  m.merge(shawl_m)

  # --- Graceful Sculpted Neck & Serene Smooth Featureless Oval Head (6.0 m!) ---
  m.merge(rod((0.0, 0.0, 4.95), (0.04, 0.0, 5.38), r0=0.22, r1=0.17, sides=8,
              bone="neck", part=PART_SKIN, importance=1.5, smooth=True))
  head_prof = [
      (0.04, 5.26), (0.26, 5.36), (0.34, 5.56), (0.35, 5.76),
      (0.28, 5.96), (0.14, 6.06), (0.02, 6.10),
  ]
  head_m = revolve(head_prof, sides=10, bone="head", part=PART_SKIN, importance=3.8, smooth=True)
  # Slightly elongated classical head oval (+x forward jaw/brow harmony, completely smooth!).
  head_m.deform(lambda p, _: (p[0] * 1.12 + 0.04, p[1] * 0.90, p[2]))
  m.merge(head_m)

  # --- Long Hair of Fine Luminous Crystal Rods cascading softly down shoulders & back ---
  # Smooth crystal-sheen crown cap hugging the top/back of her skull (no bald gap!).
  cap_prof = [(0.34, 5.66), (0.37, 5.84), (0.30, 6.02), (0.14, 6.12), (0.02, 6.14)]
  cap_m = revolve(cap_prof, sides=8, bone="head", part=PART_HAIR, importance=1.4, smooth=True)
  cap_m.deform(lambda p, _: (p[0] * 1.06 - 0.04 if p[0] < 0.14 else p[0] * 0.85, p[1] * 0.94, p[2]))
  m.merge(cap_m)

  n_strands = 9
  for k in range(n_strands):
    u = -1.0 + 2.0 * k / (n_strands - 1)  # -1..+1 across back of head
    ang = math.radians(180.0 + u * 86.0)
    hx = math.cos(ang) * 0.34
    hy = math.sin(ang) * 0.34
    # Strands drape close over shoulders and fall straight down her back with gravity!
    length = 2.90 - 0.55 * (u * u)
    p0 = (hx + 0.02, hy, 5.84 - 0.12 * abs(u))
    p1 = (hx * 1.35 - 0.12, hy * 1.75, 4.92)
    p2 = (hx * 1.25 - 0.18, hy * 1.95, 5.84 - length)
    b_top = [("head", 0.7), ("chest", 0.3)]
    b_mid = [("head", 0.25), ("chest", 0.75)]
    b_low = [("chest", 0.6), ("hair", 0.4)]
    m.merge(loft_path([p0, p1, p2], [(0.052, 0.052, 4), (0.058, 0.054, 4), (0.016, 0.016, 4)],
                      up_hint=(0, 0, 1), ring_bones=[b_top, b_mid, b_low],
                      part=PART_HAIR, importance=1.2, smooth=True))

  # --- Draped Sleeves & Believable Sculpted Hands (palm + thumb + 4 distinct fingers!) ---
  arm_l = Mesh()
  # Flowing draped upper sleeve & forearm.
  arm_l.merge(loft_path([(0.0, 0.80, 4.82), (0.14, 0.90, 4.24), (0.28, 0.96, 3.68)],
                        [(0.28, 0.32, 7), (0.25, 0.30, 7), (0.22, 0.28, 7)],
                        up_hint=(0, 0, 1), bone="sh_l", part=PART_DRAPE, importance=1.0, smooth=True))
  arm_l.merge(loft_path([(0.28, 0.96, 3.68), (0.50, 0.92, 3.20), (0.72, 0.88, 2.75)],
                        [(0.21, 0.26, 7), (0.18, 0.22, 7), (0.15, 0.16, 7)],
                        up_hint=(0, 0, 1), bone="el_l", part=PART_DRAPE, importance=1.0, smooth=True))
  # Expressive sculpted palm (graceful, slightly cupped, warm pale stone!).
  arm_l.merge(wedge(center=(0.86, 0.85, 2.62), size=(0.38, 0.14, 0.30),
                    top_scale=(0.86, 0.84), rot=(10, 26, -8),
                    bone="wr_l", part=PART_HAND, importance=2.8, smooth=True))
  # Sculpted opposable thumb!
  arm_l.merge(rod((0.82, 0.78, 2.72), (1.06, 0.66, 2.80), r0=0.052, r1=0.030,
                  sides=4, bone="wr_l", part=PART_HAND, importance=2.0, smooth=True))
  # Four articulated graceful tapering fingers bound to `fg_l` so her hands curl warmly!
  for fi, (dz, ln) in enumerate(((-0.10, 0.34), (-0.03, 0.42), (0.04, 0.40), (0.11, 0.32))):
    p0 = (0.98, 0.83, 2.54 + dz)
    p1 = (0.98 + ln, 0.77, 2.42 + dz)
    arm_l.merge(rod(p0, p1, r0=0.040, r1=0.018, sides=4,
                    bone="fg_l", part=PART_HAND, importance=2.0, smooth=True))
  m.merge(arm_l)
  m.merge(arm_l.mirror_y())

  tags = [
      TagDef("eyes", "head", (0.38, 0.0, 5.72), (1.0, 0.0, 0.0)),
      TagDef("hand_l", "wr_l", (1.06, 0.80, 2.54), (1.0, 0.0, 0.0)),
      TagDef("hand_r", "wr_r", (1.06, -0.80, 2.54), (1.0, 0.0, 0.0)),
      TagDef("core", "chest", (0.0, 0.0, 4.40), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the pale folded stone gown, blank face, and crystal hair."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=0.8, octaves=3, seed=107)
    n2 = fbm3(P, scale=3.2, octaves=2, seed=131)

    # Warm alabaster / pale classical limestone drapery (delicate cream-ivory with warm veining).
    vein = smoothstep(0.45, 0.52, np.abs(np.sin(P[:, 2] * 2.4 + n1 * 4.5)))
    rgb[:] = np.array([0.74, 0.71, 0.67]) - vein[:, None] * 0.06 + (n1[:, None] - 0.5) * 0.09
    # Subtle faded rose tint woven gently near the lower hem (echoing the House).
    hem_t = 1.0 - smoothstep(0.2, 1.4, P[:, 2])
    rgb = rgb * (1.0 - 0.16 * hem_t[:, None]) + np.array([0.66, 0.55, 0.54]) * (0.16 * hem_t[:, None])

    # Smooth serene face & warm believable hands (slightly warmer ivory marble).
    is_sk = (part == PART_SKIN) | (part == PART_HAND)
    rgb[is_sk] = np.array([0.81, 0.78, 0.73]) + (n2[is_sk, None] - 0.5) * 0.06

    # Long hair of fine luminous emerald-jade crystal rods!
    is_hr = (part == PART_HAIR)
    facet = np.abs(N[:, 0] * 0.4 + N[:, 1] * 0.5 + N[:, 2] * 0.7)
    rgb[is_hr] = np.array([0.14, 0.60, 0.36]) + facet[is_hr, None] * np.array([0.14, 0.16, 0.12]) + (n2[is_hr, None] - 0.5) * 0.08
    shine[is_hr] = 20

    rgb[~is_hr] *= (1.0 - 0.22 * hidden[~is_hr, None])
    return np.clip(rgb, 0.0, 1.0), shine

  def pb(**kw):
    """Build a grounded pose dictionary for the tall figure."""
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  # Sitting pose (~4 m high, peaceful folded knees & hands in lap).
  pose_sit = pb(
      scale=(1.08, 1.08, 0.68), waist=(0, 8, 0), chest=(0, 8, 0), head=(0, 22, 0),
      sh_l=(10, -18, -24), el_l=(0, -34, -36), fg_l=(0, 32, 0),
      sh_r=(-10, -18, 24), el_r=(0, -34, 36), fg_r=(0, 32, 0),
  )

  # 1. sits_asleep° (4f), 2. wakes (6f), 3. gets_up (8f)
  sits_asleep_p = add_breath([dict(pose_sit) for _ in range(4)], {"chest": (0, 2.5, 0), "head": (0, 3.0, 0)})
  wakes_p = sample_keyframes([
      (0.0, pose_sit),
      (0.5, pb(scale=(1.08, 1.08, 0.68), chest=(0, 2, 0), head=(6, -6, 6),
               sh_l=(0, -24, -12), el_l=(0, -20, -18), sh_r=(0, -24, 12), el_r=(0, -20, 18))),
      (1.0, pb(scale=(1.08, 1.08, 0.68), chest=(0, -4, 0), head=(10, -12, 10),
               sh_l=(0, -32, 6), sh_r=(0, -32, -6))),
  ], 6, loop=False)
  gets_up_p = sample_keyframes([
      (0.0, wakes_p[-1]),
      (0.5, pb(scale=(1.04, 1.04, 0.84), waist=(0, 14, 0), chest=(0, 8, 0), head=(0, -8, 0),
               sh_l=(0, -28, 12), sh_r=(0, -28, -12))),
      (1.0, pb(chest=(0, 2, 0), head=(4, 4, 0))),
  ], 8, loop=False)

  # 4. stand° (6f) & 5. walk° (8f)
  stand_p = add_breath([pb(sh_l=(0, -10, 6), sh_r=(0, -10, -6)) for _ in range(6)],
                       {"chest": (0, 2, 0), "head": (3, 2, 4), "hair": (0, 3, 0)})
  walk_p = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s = math.sin(ph)
    walk_p.append(pb(
        hips=(s * 4, 4, s * 6), waist=(-s * 3, 4, -s * 5), chest=(0, 2, -s * 6),
        head=(s * 3, 4, 0), hair=(0, 8 + math.cos(2 * ph) * 4, -s * 6),
        sh_l=(0, -14 + s * 16, 8), sh_r=(0, -14 - s * 16, -8),
    ))

  # 6. feels_about° (8f): reaching gently through the dark without eyes!
  feels_p = [pb(
      waist=(0, 8, math.sin(2 * math.pi * i / 8) * 14),
      chest=(0, 10, math.sin(2 * math.pi * i / 8) * 16),
      head=(8, 10, math.sin(2 * math.pi * i / 8) * 20),
      sh_l=(0, -48 + math.sin(2 * math.pi * i / 8) * 12, 16), el_l=(0, -16, -12),
      sh_r=(0, -48 - math.sin(2 * math.pi * i / 8) * 12, -16), el_r=(0, -16, 12),
  ) for i in range(8)]

  # 7. bends_looks (7f): bows gracefully downward peering intently with her smooth blank face!
  bends_p = sample_keyframes([
      (0.0, pb()),
      (0.5, pb(waist=(0, 28, 0), chest=(0, 26, 0), head=(14, -12, 12),
               sh_l=(0, -24, 18), sh_r=(0, -24, -18), hair=(0, -22, 0))),
      (1.0, pb(waist=(0, 34, 0), chest=(0, 30, 0), head=(-12, -16, -10),
               sh_l=(0, -28, 22), sh_r=(0, -28, -22), hair=(0, -26, 0))),
  ], 7, loop=False)

  # 8. reach_low (7f) & 9. sweep (8f)
  reach_low_p = sample_keyframes([
      (0.0, pb()),
      (0.5, pb(waist=(0, 32, -10), chest=(0, 24, -12), head=(0, 10, 0),
               sh_r=(0, -46, 12), el_r=(0, -10, 0), sh_l=(0, 12, 18))),
      (1.0, pb(waist=(0, 44, -14), chest=(0, 32, -14), head=(0, 14, 0),
               sh_r=(0, -64, 16), el_r=(0, 8, 0), fg_r=(0, 24, 0), sh_l=(0, 18, 22))),
  ], 7, loop=False)
  sweep_p = sample_keyframes([
      (0.0, pb(waist=(0, 18, -28), chest=(0, 14, -26), sh_r=(-14, -52, -42), el_r=(0, -14, -18))),
      (0.45, pb(waist=(0, 24, 24), chest=(0, 16, 32), sh_r=(14, -56, 42), el_r=(0, -10, 26)), "snap"),
      (1.0, pb()),
  ], 8, loop=False)

  # 10. both_hands_close (8f @ 8t = 1.07s telegraph!): arms open wide & tender, then draw slowly in!
  close_p = sample_keyframes([
      (0.0, pb(chest=(0, -6, 0), sh_l=(-20, -42, 54), el_l=(0, -12, 18),
               sh_r=(20, -42, -54), el_r=(0, -12, -18))),
      (0.55, pb(waist=(0, 12, 0), chest=(0, 8, 0), head=(0, 12, 0),
                sh_l=(-10, -56, 32), el_l=(0, -18, 0),
                sh_r=(10, -56, -32), el_r=(0, -18, 0))),
      (1.0, pb(waist=(0, 18, 0), chest=(0, 14, 0), head=(0, 18, 0),
               sh_l=(14, -46, -24), el_l=(0, -34, -44), fg_l=(0, 44, 0),
               sh_r=(-14, -46, 24), el_r=(0, -34, 44), fg_r=(0, 44, 0))),
  ], 8, loop=False)

  # 11. holds° (4f) & 12. rocks° (8f): cradling tenderly against her heart!
  pose_hold = pb(
      waist=(0, 6, 0), chest=(0, 10, 0), head=(8, 22, 6),
      sh_l=(16, -32, -32), el_l=(0, -42, -52), fg_l=(0, 40, 0),
      sh_r=(-16, -32, 32), el_r=(0, -42, 52), fg_r=(0, 40, 0),
  )
  holds_p = add_breath([dict(pose_hold) for _ in range(4)], {"chest": (0, 2, 0), "head": (3, 2, 0)})
  rocks_p = [pb(
      waist=(math.sin(2 * math.pi * i / 8) * 7, 6, math.sin(2 * math.pi * i / 8) * 12),
      chest=(math.sin(2 * math.pi * i / 8) * 5, 10, math.sin(2 * math.pi * i / 8) * 10),
      head=(10 + math.sin(2 * math.pi * i / 8) * 8, 22, math.sin(2 * math.pi * i / 8) * 8),
      sh_l=(16, -32, -32), el_l=(0, -42, -52), fg_l=(0, 40, 0),
      sh_r=(-16, -32, 32), el_r=(0, -42, 52), fg_r=(0, 40, 0),
  ) for i in range(8)]

  # 13-20. Writing signs with left hand (4) and right hand (4): U, D, L, R (clear raised arcs!).
  def write_hand(side, p0, p1):
    sh_k, el_k, wr_k = f"sh_{side}", f"el_{side}", f"wr_{side}"
    out = []
    for i in range(4):
      u = i / 3.0
      pitch = p0[0] + (p1[0] - p0[0]) * u
      yaw = p0[1] + (p1[1] - p0[1]) * u
      out.append(pb(
          chest=(0, -4, yaw * 0.28), head=(0, pitch * 0.15, yaw * 0.28),
          **{sh_k: (0, -86 + pitch, yaw), el_k: (0, -28 + pitch * 0.35, yaw * 0.35), wr_k: (0, 0, 0)},
      ))
    return out

  wlu = write_hand("l", (28, -8), (-42, -8))
  wld = write_hand("l", (-42, -8), (28, -8))
  wll = write_hand("l", (-8, -36), (-8, 36))
  wlr = write_hand("l", (-8, 36), (-8, -36))
  wru = write_hand("r", (28, 8), (-42, 8))
  wrd = write_hand("r", (-42, 8), (28, 8))
  wrl = write_hand("r", (-8, -36), (-8, 36))
  wrr = write_hand("r", (-8, 36), (-8, -36))

  # 21. hums° (6f): head tilted gently listening/humming lullaby!
  hums_p = [pb(
      chest=(math.sin(2 * math.pi * i / 6) * 4, 2, 0),
      head=(18 + math.sin(2 * math.pi * i / 6) * 6, 4 + math.cos(2 * math.pi * i / 6) * 4, 10),
      sh_l=(0, -20, -14), el_l=(0, -34, -22),
      sh_r=(0, -20, 14), el_r=(0, -34, 22),
  ) for i in range(6)]

  # 22. hit (5f), 23. kneels (6f), 24. lets_go (6f), 25. sits_down (7f), 26. asleep° (4f)
  hit_p = sample_keyframes([(0.0, pb()), (0.4, pb(waist=(-10, -14, -12), chest=(-8, -12, -10),
                                                  head=(12, -16, 14), sh_l=(0, -34, 38), sh_r=(0, -34, -38))), (1.0, pb())], 5)
  kneels_p = sample_keyframes([
      (0.0, pb()),
      (0.5, pb(scale=(1.06, 1.06, 0.78), waist=(0, 12, 0), head=(0, 14, 0))),
      (1.0, pb(scale=(1.10, 1.10, 0.66), waist=(0, 18, 0), chest=(0, 12, 0), head=(0, 22, 0),
               sh_l=(0, -24, 14), sh_r=(0, -24, -14))),
  ], 6, loop=False)
  lets_go_p = sample_keyframes([
      (0.0, pose_hold),
      (0.5, pb(chest=(0, 6, 0), head=(0, 14, 0), sh_l=(0, -36, 26), el_l=(0, -12, 10),
               sh_r=(0, -36, -26), el_r=(0, -12, -10), fg_l=(0, -10, 0), fg_r=(0, -10, 0))),
      (1.0, pb(chest=(0, 4, 0), head=(0, 18, 0), sh_l=(0, -14, 12), sh_r=(0, -14, -12))),
  ], 6, loop=False)
  sits_down_p = sample_keyframes([
      (0.0, pb()),
      (0.5, pb(scale=(1.04, 1.04, 0.84), waist=(0, 12, 0), head=(0, 12, 0))),
      (1.0, pose_sit),
  ], 7, loop=False)
  asleep_p = add_breath([dict(pose_sit) for _ in range(4)], {"chest": (0, 2.5, 0), "head": (0, 3.0, 0)})

  anims = [
      AnimDef("sits_asleep", sits_asleep_p, ticks=14, loop=True),
      AnimDef("wakes", wakes_p, ticks=8, loop=False),
      AnimDef("gets_up", gets_up_p, ticks=8, loop=False),
      AnimDef("stand", stand_p, ticks=12, loop=True),
      AnimDef("walk", walk_p, ticks=8, loop=True, events=[2, 6]),
      AnimDef("feels_about", feels_p, ticks=8, loop=True),
      AnimDef("bends_looks", bends_p, ticks=8, loop=False),
      AnimDef("reach_low", reach_low_p, ticks=7, loop=False, events=[5]),
      AnimDef("sweep", sweep_p, ticks=6, loop=False, events=[3]),
      AnimDef("both_hands_close", close_p, ticks=8, loop=False, events=[0, 7]),
      AnimDef("holds", holds_p, ticks=12, loop=True),
      AnimDef("rocks", rocks_p, ticks=10, loop=True),
      AnimDef("write_lu", wlu, ticks=6, loop=False, events=[2]),
      AnimDef("write_ld", wld, ticks=6, loop=False, events=[2]),
      AnimDef("write_ll", wll, ticks=6, loop=False, events=[2]),
      AnimDef("write_lr", wlr, ticks=6, loop=False, events=[2]),
      AnimDef("write_ru", wru, ticks=6, loop=False, events=[2]),
      AnimDef("write_rd", wrd, ticks=6, loop=False, events=[2]),
      AnimDef("write_rl", wrl, ticks=6, loop=False, events=[2]),
      AnimDef("write_rr", wrr, ticks=6, loop=False, events=[2]),
      AnimDef("hums", hums_p, ticks=10, loop=True),
      AnimDef("hit", hit_p, ticks=5, loop=False),
      AnimDef("kneels", kneels_p, ticks=8, loop=False),
      AnimDef("lets_go", lets_go_p, ticks=8, loop=False, events=[3]),
      AnimDef("sits_down", sits_down_p, ticks=8, loop=False),
      AnimDef("asleep", asleep_p, ticks=14, loop=True),
  ]

  return Figure("mother", m, sk, paint, anims, tags=tags, skin_size=128, radius=1.25, height=6.10)
