"""Sculpt and animate `gown`: an empty standing nightgown with overly long arms and careful hands.

2.4 m tall pale linen nightgown floating upright with nobody inside, an empty shadowed
hood, sleeves far too long, and large pale sculpted hands that feel blindly in the dark,
open wide to embrace, or fold around nothing to rock themselves asleep (CLOSE).
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, loft_path, wedge, rod, slab,
    sample_keyframes, add_breath, fbm3, smoothstep,
)

PART_GOWN = 1
PART_HOOD_IN = 2
PART_HAND = 3
PART_LACE = 4


def build():
  """Construct the 2.4 m `gown` House creature Figure (~290 triangles)."""
  sk = Skeleton()
  sk.add("hem", "root", (0.0, 0.0, 0.14))
  sk.add("waist", "hem", (0.0, 0.0, 1.05))
  sk.add("chest", "waist", (0.0, 0.0, 1.68))
  sk.add("hood", "chest", (0.0, 0.0, 2.02))
  # Sleeves FAR too long (~1.45 m reach!).
  sk.add_mirror("sh_l", "chest", (0.0, 0.34, 1.82))
  sk.add_mirror("el_l", "sh_l", (0.34, 0.44, 1.38))
  sk.add_mirror("hd_l", "el_l", (0.76, 0.40, 1.04))

  m = Mesh()

  # --- Floating Nightgown Drapery ---
  prof = [
      (0.50, 0.08), (0.44, 0.45), (0.35, 0.95), (0.28, 1.42),
      (0.36, 1.78), (0.38, 1.94), (0.20, 2.04),
  ]
  bones = ["hem", [("hem", 0.6), ("waist", 0.4)], "waist",
           [("waist", 0.4), ("chest", 0.6)], "chest", "chest", "chest"]
  gown = revolve(prof, sides=9, cap_start=False, cap_end=True, ring_bones=bones,
                 part=PART_GOWN, flags=1, importance=1.2, smooth=True)
  # Soft cloth pleats hanging down the skirt.
  gown.deform(lambda p, _: (
      p[0] * (1.0 + 0.08 * math.sin(5.0 * math.atan2(p[1], p[0])) * (1.0 - smoothstep(0.6, 1.6, p[2]))),
      p[1] * (1.0 + 0.08 * math.sin(5.0 * math.atan2(p[1], p[0])) * (1.0 - smoothstep(0.6, 1.6, p[2]))),
      p[2],
  ))
  m.merge(gown)
  m.merge(revolve([(0.515, 0.07), (0.495, 0.18)], sides=9, cap_start=False, cap_end=False,
                  bone="hem", part=PART_LACE, flags=1, importance=1.5, smooth=True))

  # --- Empty Hollow Hood (deep dark shadow inside — nobody is in it!) ---
  hood_path = [(-0.02, 0, 2.00), (-0.04, 0, 2.22), (-0.10, 0, 2.38), (-0.22, 0, 2.44)]
  hood_profs = [(0.26, 0.27, 7), (0.24, 0.27, 7), (0.15, 0.17, 7), (0.02, 0.03, 7)]
  m.merge(loft_path(hood_path, hood_profs, up_hint=(1, 0, 0), bone="hood",
                    part=PART_GOWN, importance=1.4, smooth=True))
  # Dark recessed void inside the hood opening!
  m.merge(slab((0.18, 0, 2.02), (0.16, 0, 2.30), w0=0.22, t0=0.05, w1=0.18, t1=0.05,
               up_hint=(0, 1, 0), bone="hood", part=PART_HOOD_IN, importance=1.2, smooth=True))

  # --- Overly Long Sleeves & Large Careful Hands ---
  arm_l = Mesh()
  arm_l.merge(loft_path([(0.0, 0.34, 1.82), (0.18, 0.41, 1.58), (0.34, 0.44, 1.38)],
                        [(0.14, 0.16, 6), (0.13, 0.15, 6), (0.13, 0.16, 6)],
                        up_hint=(0, 0, 1), bone="sh_l", part=PART_GOWN, importance=1.0, smooth=True))
  arm_l.merge(loft_path([(0.34, 0.44, 1.38), (0.56, 0.42, 1.20), (0.76, 0.40, 1.04)],
                        [(0.13, 0.16, 6), (0.14, 0.18, 6), (0.16, 0.21, 6)],
                        up_hint=(0, 0, 1), bone="el_l", part=PART_GOWN, importance=1.0, smooth=True))
  # Large careful sculpted hand (broad palm + thumb + gentle open fingers!).
  arm_l.merge(wedge(center=(0.88, 0.39, 0.98), size=(0.24, 0.08, 0.18),
                    top_scale=(0.88, 0.85), rot=(0, 24, 0),
                    bone="hd_l", part=PART_HAND, importance=2.4, smooth=True))
  for fi, dz in enumerate((-0.055, 0.0, 0.055)):
    arm_l.merge(rod((0.96, 0.38, 0.96 + dz), (1.13, 0.35, 0.91 + dz),
                    r0=0.022, r1=0.012, sides=4, bone="hd_l", part=PART_HAND, importance=1.6, smooth=True))
  arm_l.merge(rod((0.88, 0.36, 1.04), (0.98, 0.30, 1.12), r0=0.024, r1=0.014,
                  sides=4, bone="hd_l", part=PART_HAND, importance=1.5, smooth=True))
  m.merge(arm_l)
  m.merge(arm_l.mirror_y())

  tags = [
      TagDef("eyes", "hood", (0.21, 0.0, 2.18), (1.0, 0.0, 0.0)),
      TagDef("hand_l", "hd_l", (1.02, 0.36, 0.95), (1.0, 0.0, 0.0)),
      TagDef("hand_r", "hd_r", (1.02, -0.36, 0.95), (1.0, 0.0, 0.0)),
      TagDef("core", "chest", (0.0, 0.0, 1.65), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the empty Gown's pleated cloth folds and hem shadow."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=3.6, octaves=3, seed=73)
    n2 = fbm3(P, scale=16.0, octaves=2, seed=29)

    # Faded rose-cream linen nightgown (fits the House's faded rose & cream palette!).
    rgb[:] = np.array([0.70, 0.65, 0.62]) + (n1[:, None] - 0.5) * 0.11
    # Subtle faded rose stripe/piping near chest and hem.
    rose = smoothstep(0.55, 0.72, n1)
    rgb = rgb * (1.0 - 0.16 * rose[:, None]) + np.array([0.68, 0.52, 0.54]) * (0.16 * rose[:, None])

    # Chalk-white lace hem band.
    is_lc = (part == PART_LACE)
    lace_p = np.sin(np.arctan2(P[:, 1], P[:, 0]) * 24.0) > 0.0
    rgb[is_lc] = np.where(lace_p[is_lc, None], np.array([0.84, 0.80, 0.76]), np.array([0.52, 0.48, 0.47]))

    # Deep empty void inside the hood!
    is_hi = (part == PART_HOOD_IN)
    rgb[is_hi] = np.array([0.07, 0.06, 0.09])

    # Large careful pale alabaster-stone hands!
    is_hn = (part == PART_HAND)
    rgb[is_hn] = np.array([0.76, 0.73, 0.69]) + (n2[is_hn, None] - 0.5) * 0.07

    rgb[~is_hi] *= (1.0 - 0.24 * hidden[~is_hi, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # 1. drift° (6f) & 2. search° (8f): blindly feeling left and right with long arms!
  drift_p = [{"root_pos": (0, 0, 0.05 + math.sin(2 * math.pi * i / 6) * 0.05),
              "hem": (0, -6, 0), "chest": (0, 6, 0),
              "sh_l": (0, -14 + math.sin(2 * math.pi * i / 6) * 8, 6),
              "sh_r": (0, -14 - math.sin(2 * math.pi * i / 6) * 8, -6)} for i in range(6)]
  search_p = [{"root_pos": (0, 0, 0.04 + math.sin(2 * math.pi * i / 8) * 0.03),
               "chest": (0, 10, math.sin(2 * math.pi * i / 8) * 18),
               "hood": (0, 6, math.sin(2 * math.pi * i / 8) * 22),
               "sh_l": (0, -42 + math.sin(2 * math.pi * i / 8) * 14, 14),
               "el_l": (0, -16, -8),
               "sh_r": (0, -42 - math.sin(2 * math.pi * i / 8) * 14, -14),
               "el_r": (0, -16, 8)} for i in range(8)]
  # 3. see (8f @ 6t = 0.8s telegraph!): arms fling wide open in a huge eerie welcoming silhouette!
  see_p = sample_keyframes([
      (0.0, {"chest": (0, 6, 0), "sh_l": (0, -24, 12), "sh_r": (0, -24, -12)}),
      (0.5, {"chest": (0, -6, 0), "sh_l": (-18, -32, 42), "el_l": (0, -10, 18),
             "sh_r": (18, -32, -42), "el_r": (0, -10, -18)}),
      (1.0, {"chest": (0, -12, 0), "hood": (0, -8, 0),
             "sh_l": (-26, -38, 66), "el_l": (0, -8, 22),
             "sh_r": (26, -38, -66), "el_r": (0, -8, -22)}),
  ], 8, loop=False)
  # 4. rush (6f): leans forward gliding fast with arms spread wide!
  rush_p = [{"root_pos": (0, 0, 0.08), "hem": (0, -14, 0), "waist": (0, 16, 0), "chest": (0, 14, 0),
             "sh_l": (-16, -42, 42 + math.sin(2 * math.pi * i / 6) * 8),
             "sh_r": (16, -42, -42 - math.sin(2 * math.pi * i / 6) * 8)} for i in range(6)]
  # 5. embrace (6f): huge long arms sweep inward and wrap tight!
  emb_p = sample_keyframes([
      (0.0, see_p[-1]),
      (0.45, {"chest": (0, 14, 0), "sh_l": (12, -38, -22), "el_l": (0, -26, -48),
              "sh_r": (-12, -38, 22), "el_r": (0, -26, 48)}, "snap"),
      (1.0, {"chest": (0, 18, 0), "hood": (0, 16, 0),
             "sh_l": (16, -34, -36), "el_l": (0, -34, -64),
             "sh_r": (-16, -34, 36), "el_r": (0, -34, 64)}),
  ], 6, loop=False)
  # 6. miss (6f): stumbles forward clutching empty air!
  miss_p = sample_keyframes([
      (0.0, emb_p[-1]),
      (0.5, {"waist": (0, 22, 0), "chest": (0, 18, 0), "hood": (0, 26, 0),
             "sh_l": (0, -12, -26), "el_l": (0, -20, -40),
             "sh_r": (0, -12, 26), "el_r": (0, -20, 40)}),
      (1.0, {"waist": (0, 6, 0), "chest": (0, 6, 0)}),
  ], 6, loop=False)
  # 7. rock° (8f): kind response to CLOSE — arms folded gently round nothing, rocking herself asleep!
  rock_p = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s = math.sin(ph)
    rock_p.append({
        "waist": (s * 8, 6, s * 10), "chest": (s * 6, 8, s * 10), "hood": (s * 10, 18, s * 8),
        "sh_l": (14, -22, -32), "el_l": (0, -34, -56),
        "sh_r": (-14, -22, 32), "el_r": (0, -34, 56),
        "ground_z": 0.0,
    })
  # 8. hit (5f) & 9. fall (7f)
  hit_p = sample_keyframes([(0.0, {}), (0.4, {"waist": (-14, -18, -14), "sh_l": (0, -42, 46), "sh_r": (0, -42, -46)}), (1.0, {})], 5)
  fall_p = sample_keyframes([
      (0.0, {"scale": (1.0, 1.0, 1.0), "ground_z": 0.0}),
      (0.5, {"scale": (1.18, 1.18, 0.54), "chest": (12, 28, 0), "sh_l": (0, 22, 34), "sh_r": (0, 22, -34), "ground_z": 0.0}),
      (1.0, {"scale": (1.42, 1.38, 0.14), "chest": (18, 48, 0), "sh_l": (0, 40, 48), "sh_r": (0, 40, -48), "ground_z": 0.0}),
  ], 7, loop=False)

  anims = [
      AnimDef("drift", drift_p, ticks=10, loop=True),
      AnimDef("search", search_p, ticks=8, loop=True),
      AnimDef("see", see_p, ticks=6, loop=False, events=[0, 7]),
      AnimDef("rush", rush_p, ticks=5, loop=True),
      AnimDef("embrace", emb_p, ticks=5, loop=False, events=[2]),
      AnimDef("miss", miss_p, ticks=6, loop=False),
      AnimDef("rock", rock_p, ticks=10, loop=True),
      AnimDef("hit", hit_p, ticks=4, loop=False),
      AnimDef("fall", fall_p, ticks=6, loop=False, events=[5]),
  ]

  return Figure("gown", m, sk, paint, anims, tags=tags, skin_size=128, radius=0.52, height=2.44)
