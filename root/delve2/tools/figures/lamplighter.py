"""Sculpt and animate `lamplighter`: the very old man who stayed in the upper mine.

1.6 m tall, stooped shoulders, an oversized faded miner's coat hanging nearly to his
boots, flat cap, weathered face, and a long wooden lighting pole with an iron hook and
a warm glowing flame at its tip.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    loft_path, wedge, rod, slab, stone,
    sample_keyframes, add_breath, fbm3, smoothstep,
)

PART_COAT = 1
PART_BOOTS = 2
PART_SKIN = 3
PART_CAP = 4
PART_POLE = 5
PART_HOOK = 6
PART_FLAME = 7


def build():
  """Construct the `lamplighter` NPC Figure (~290 triangles, 1.6 m bent)."""
  sk = Skeleton()
  sk.add("hips", "root", (0.0, 0.0, 0.72))
  sk.add("torso", "hips", (0.04, 0.0, 1.02))
  sk.add("head", "torso", (0.14, 0.0, 1.38))
  sk.add_mirror("leg_l", "hips", (0.0, 0.12, 0.68))
  sk.add_mirror("knee_l", "leg_l", (0.02, 0.12, 0.36))
  sk.add_mirror("arm_l", "torso", (0.06, 0.24, 1.26))
  sk.add_mirror("forearm_l", "arm_l", (0.14, 0.25, 0.96))
  sk.add("pole", "forearm_r", (0.28, -0.24, 0.92))

  m = Mesh()

  # --- Oversized stooped coat (flares wide from hunched shoulders down past the knees) ---
  coat_path = [
      (-0.04, 0.0, 0.34),
      (-0.02, 0.0, 0.66),
      (0.02, 0.0, 0.98),
      (0.08, 0.0, 1.24),
      (0.11, 0.0, 1.34),
  ]
  coat_profs = [
      (0.28, 0.24, 8),
      (0.24, 0.22, 8),
      (0.23, 0.21, 8),
      (0.27, 0.22, 8),
      (0.14, 0.14, 8),
  ]
  coat_bones = [
      [("hips", 0.75), ("root", 0.25)],
      "hips",
      [("hips", 0.4), ("torso", 0.6)],
      "torso",
      "torso",
  ]
  m.merge(loft_path(coat_path, coat_profs, up_hint=(1, 0, 0), cap_start=True, cap_end=True,
                    ring_bones=coat_bones, part=PART_COAT, importance=1.2, smooth=True))

  # High turned-up collar around his stooped neck.
  m.merge(rod((0.08, 0.0, 1.28), (0.13, 0.0, 1.40), r0=0.16, r1=0.15, sides=7,
              bone="torso", part=PART_COAT, importance=1.1, smooth=True))

  # --- Head, bearded chin, flat miner's cap ---
  m.merge(stone(center=(0.17, 0.0, 1.46), radii=(0.125, 0.11, 0.135), seed=88, npts=10,
                jitter=0.07, bone="head", part=PART_SKIN, importance=2.6, smooth=True))
  # Flat cap crown + front peak.
  m.merge(wedge(center=(0.16, 0.0, 1.59), size=(0.27, 0.25, 0.085),
                top_scale=(0.82, 0.84), top_shift=(-0.02, 0.0), rot=(0, -8, 0),
                bone="head", part=PART_CAP, importance=1.5, smooth=True))
  m.merge(wedge(center=(0.29, 0.0, 1.54), size=(0.13, 0.20, 0.025),
                top_scale=(0.85, 0.85), rot=(0, 14, 0),
                bone="head", part=PART_CAP, importance=1.2, smooth=True))

  # --- Boots peeking under the long coat ---
  leg_l = Mesh()
  leg_l.merge(rod((0.0, 0.12, 0.66), (0.02, 0.12, 0.36), r0=0.075, r1=0.068,
                  sides=5, bone="leg_l", part=PART_COAT, importance=0.6, smooth=True))
  leg_l.merge(rod((0.02, 0.12, 0.36), (0.01, 0.12, 0.08), r0=0.068, r1=0.060,
                  sides=5, bone="knee_l", part=PART_BOOTS, importance=0.8, smooth=True))
  leg_l.merge(wedge(center=(0.06, 0.12, 0.05), size=(0.22, 0.11, 0.10),
                    top_scale=(0.75, 0.85), top_shift=(-0.03, 0.0),
                    bone="knee_l", part=PART_BOOTS, importance=0.9, smooth=True))
  m.merge(leg_l)
  m.merge(leg_l.mirror_y())

  # --- Oversized Coat Sleeves and Weathered Hands ---
  arm_l = Mesh()
  arm_l.merge(rod((0.06, 0.24, 1.26), (0.14, 0.26, 0.96), r0=0.095, r1=0.085,
                  sides=6, bone="arm_l", part=PART_COAT, importance=0.9, smooth=True))
  arm_l.merge(rod((0.14, 0.26, 0.96), (0.26, 0.24, 0.88), r0=0.085, r1=0.072,
                  sides=6, bone="forearm_l", part=PART_COAT, importance=0.9, smooth=True))
  arm_l.merge(stone(center=(0.30, 0.23, 0.87), radii=(0.055, 0.045, 0.048), seed=14,
                    npts=7, jitter=0.06, bone="forearm_l", part=PART_SKIN, importance=1.2, smooth=True))
  m.merge(arm_l)
  m.merge(arm_l.mirror_y())

  # --- Long Wooden Lighting Pole with Iron Hook and Small Warm Flame ---
  m.merge(rod((0.16, -0.25, 0.06), (0.48, -0.24, 2.02), r0=0.022, r1=0.017,
              sides=5, bone="pole", part=PART_POLE, importance=1.0, smooth=True))
  # Iron hook arching out from the tip of the pole.
  m.merge(rod((0.48, -0.24, 2.00), (0.58, -0.24, 2.12), r0=0.014, r1=0.011,
              sides=4, bone="pole", part=PART_HOOK, importance=1.2, smooth=True))
  m.merge(rod((0.58, -0.24, 2.12), (0.64, -0.24, 2.04), r0=0.011, r1=0.008,
              sides=4, bone="pole", part=PART_HOOK, importance=1.2, smooth=True))
  # Small flickering amber taper flame at the pole tip!
  m.merge(stone(center=(0.55, -0.24, 2.06), radii=(0.045, 0.042, 0.078), seed=27,
                npts=7, jitter=0.08, bone="pole", part=PART_FLAME, importance=2.2, smooth=True))

  tags = [
      TagDef("eyes", "head", (0.28, 0.0, 1.49), (1.0, 0.0, -0.05)),
      TagDef("hand_l", "forearm_l", (0.31, 0.23, 0.87), (1.0, 0.0, 0.0)),
      TagDef("hand_r", "forearm_r", (0.31, -0.23, 0.87), (1.0, 0.0, 0.0)),
      TagDef("lamp", "pole", (0.55, -0.24, 2.06), (0.0, 0.0, 1.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the Lamplighter's coat, lantern brass, hook pole, and warm lamp glow."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=5.0, octaves=3, seed=31)
    n2 = fbm3(P, scale=18.0, octaves=2, seed=47)

    # Heavy worn wool coat (faded charcoal-brown / slate-olive, lighter dusty hem).
    is_ct = (part == PART_COAT)
    rgb[is_ct] = np.array([0.34, 0.32, 0.29]) + (n1[is_ct, None] - 0.5) * 0.10
    # Coat front lapel seam + brass buttons.
    lapel = is_ct & (P[:, 0] > 0.14) & (np.abs(P[:, 1]) < 0.03) & (P[:, 2] > 0.55)
    rgb[lapel] = np.array([0.22, 0.20, 0.18])

    # Worn dark leather boots with mine dust.
    is_bt = (part == PART_BOOTS)
    rgb[is_bt] = np.array([0.28, 0.22, 0.17]) + (n1[is_bt, None] - 0.5) * 0.08

    # Flat wool cap.
    is_cp = (part == PART_CAP)
    rgb[is_cp] = np.array([0.30, 0.29, 0.32]) + (n1[is_cp, None] - 0.5) * 0.09

    # Weathered face + pale grey-white beard on lower half of face!
    is_sk = (part == PART_SKIN)
    rgb[is_sk] = np.array([0.62, 0.49, 0.40]) + (n2[is_sk, None] - 0.5) * 0.08
    beard = is_sk & (P[:, 2] < 1.44) & (P[:, 2] > 1.20) & (P[:, 0] > 0.16)
    rgb[beard] = np.array([0.68, 0.66, 0.62]) + (n2[beard, None] - 0.5) * 0.09
    # Gentle shadowed eyes under cap brim.
    eyes = is_sk & (P[:, 0] > 0.24) & (P[:, 2] > 1.47) & (P[:, 2] < 1.51) & (np.abs(np.abs(P[:, 1]) - 0.042) < 0.018)
    rgb[eyes] = np.array([0.16, 0.14, 0.14])

    # Wooden pole & iron hook.
    is_pl = (part == PART_POLE)
    rgb[is_pl] = np.array([0.46, 0.34, 0.22]) + (n2[is_pl, None] - 0.5) * 0.08
    is_hk = (part == PART_HOOK)
    rgb[is_hk] = np.array([0.32, 0.33, 0.36]) + (n2[is_hk, None] - 0.5) * 0.06

    # Warm amber oil flame at the tip of the lighting pole!
    is_fl = (part == PART_FLAME)
    rgb[is_fl] = np.array([1.0, 0.78, 0.32])
    shine[is_fl] = 31

    non_fl = ~is_fl
    rgb[non_fl] *= (1.0 - 0.28 * hidden[non_fl, None])
    return np.clip(rgb, 0.0, 1.0), shine

  def pb(**kw):
    """Build a grounded pose dictionary for the Lamplighter."""
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  # 1. sit° (6f): seated on a crate/stool, pole resting upright beside him.
  pose_sit = pb(
      hips=(0, 8, 0), torso=(0, 12, 0), head=(0, -6, 0),
      leg_l=(0, -78, 0), knee_l=(0, 78, 0),
      leg_r=(0, -78, 0), knee_r=(0, 78, 0),
      arm_l=(0, -18, 0), forearm_l=(0, -28, 0),
      arm_r=(0, -14, 0), forearm_r=(0, -20, 0), pole=(0, 18, 0),
  )
  sit_p = add_breath([dict(pose_sit) for _ in range(6)], {
      "torso": (0, 2.5, 0), "head": (2.0, 2.0, 4.0),
  })

  # 2. stand° (6f): gentle stooped breathing, leaning slightly on the pole.
  stand_p = add_breath([pb(torso=(0, 10, 0), head=(0, -4, 0)) for _ in range(6)], {
      "torso": (0, 2.5, 0), "head": (0, 2.0, 3.0), "arm_l": (0, 2.0, 0),
  })

  # 3. walk° (8f): slow shuffling gait with pole tapping rhythmically.
  walk_p = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s, c = math.sin(ph), math.cos(ph)
    walk_p.append(pb(
        hips=(s * 4.0, 4, -s * 4.0), torso=(-s * 3.0, 12 + abs(s) * 3.0, s * 4.0),
        head=(0, -6, -s * 3.0),
        leg_l=(0, s * 18, 0), knee_l=(0, max(0.0, c) * 20, 0),
        leg_r=(0, -s * 18, 0), knee_r=(0, max(0.0, -c) * 20, 0),
        arm_l=(0, -s * 14, 0),
        arm_r=(0, s * 10 - 8, 0), pole=(0, -s * 8, 0),
    ))

  # 4. raise_hand (7f): raises his left hand clear of his silhouette in quiet greeting.
  raise_p = sample_keyframes([
      (0.0, pb(torso=(0, 10, 0))),
      (0.4, pb(torso=(0, 4, 6), head=(0, -10, 0),
               arm_l=(28, -96, 18), forearm_l=(0, -34, 0)), "ease_out"),
      (0.75, pb(torso=(0, 4, 6), head=(4, -10, 4),
                arm_l=(32, -104, 22), forearm_l=(0, -38, 0))),
      (1.0, pb(torso=(0, 10, 0))),
  ], 7, loop=False)

  # 5. light_lamp (8f): reaches high forward with the lighting pole to kindle an oil lamp!
  light_p = sample_keyframes([
      (0.0, pb(torso=(0, 10, 0))),
      (0.45, pb(torso=(0, -4, -10), head=(0, -24, 0),
                arm_r=(-10, -76, -8), forearm_r=(0, -22, 0), pole=(0, 26, 0),
                arm_l=(0, -22, 0)), "ease_out"),
      (0.75, pb(torso=(0, -2, -10), head=(0, -26, 0),
                arm_r=(-10, -82, -6), forearm_r=(0, -16, 0), pole=(0, 32, 0),
                arm_l=(0, -22, 0))),
      (1.0, pb(torso=(0, 10, 0))),
  ], 8, loop=False)

  # 6. look_up (6f): tilts his head up slowly toward the shaft above.
  look_p = sample_keyframes([
      (0.0, pb(torso=(0, 10, 0), head=(0, -4, 0))),
      (0.45, pb(torso=(0, -2, 0), head=(0, -34, 6))),
      (1.0, pb(torso=(0, 10, 0), head=(0, -4, 0))),
  ], 6, loop=False)

  # 7. nod (6f): slow wise nod.
  nod_p = sample_keyframes([
      (0.0, pb(torso=(0, 10, 0), head=(0, -4, 0))),
      (0.35, pb(torso=(0, 12, 0), head=(0, 18, 0))),
      (0.70, pb(torso=(0, 10, 0), head=(0, -8, 0))),
      (1.0, pb(torso=(0, 10, 0), head=(0, -4, 0))),
  ], 6, loop=False)

  anims = [
      AnimDef("sit", sit_p, ticks=12, loop=True),
      AnimDef("stand", stand_p, ticks=12, loop=True),
      AnimDef("walk", walk_p, ticks=8, loop=True, events=[1, 5]),
      AnimDef("raise_hand", raise_p, ticks=7, loop=False, events=[3]),
      AnimDef("light_lamp", light_p, ticks=7, loop=False, events=[4]),
      AnimDef("look_up", look_p, ticks=8, loop=False),
      AnimDef("nod", nod_p, ticks=6, loop=False),
  ]

  return Figure(
      name="lamplighter",
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=128,
      radius=0.36,
      height=1.62,
  )
