"""Sculpt and animate `bird`: a flying fold of two slate slabs, nothing but a V.

No body, no head — two swept slate wings with crisp chalk edges joined at a crystal
hinge. ~40 triangles so flocks of twenty cost almost nothing.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    loft, rod, sample_keyframes, fbm3, smoothstep,
)

PART_WING_L = 1
PART_WING_R = 2
PART_HINGE = 3


def build():
  """Construct the `bird` Figure (~40 triangles, 0.9 m span)."""
  sk = Skeleton()
  sk.add("hinge", "root", (0.0, 0.0, 0.35))
  sk.add("wing_l", "hinge", (0.0, 0.015, 0.35))
  sk.add("wing_r", "hinge", (0.0, -0.015, 0.35))

  m = Mesh()

  # Left wing: bold swept V-shaped slate slab (3 cross-sections along +y -> 16 tris).
  r0 = [
      (0.14, 0.012, 0.35 - 0.022),
      (0.14, 0.012, 0.35 + 0.022),
      (-0.13, 0.012, 0.35 + 0.015),
      (-0.13, 0.012, 0.35 - 0.015),
  ]
  r1 = [
      (0.08, 0.25, 0.39 - 0.018),
      (0.08, 0.25, 0.39 + 0.018),
      (-0.18, 0.25, 0.38 + 0.013),
      (-0.18, 0.25, 0.38 - 0.013),
  ]
  r2 = [
      (-0.15, 0.48, 0.45 - 0.010),
      (-0.15, 0.48, 0.45 + 0.010),
      (-0.30, 0.48, 0.44 + 0.008),
      (-0.30, 0.48, 0.44 - 0.008),
  ]
  wing_l = loft([r0, r1, r2], cap_start=True, cap_end=True,
                bone="wing_l", part=PART_WING_L, importance=1.5, smooth=True)
  m.merge(wing_l)
  m.merge(wing_l.mirror_y(part_map={PART_WING_L: PART_WING_R}))

  # Tiny emerald crystal pin right along the V hinge!
  m.merge(rod((-0.07, 0.0, 0.35), (0.09, 0.0, 0.35), r0=0.016, r1=0.010,
              sides=4, bone="hinge", part=PART_HINGE, importance=1.8, smooth=True))

  tags = [
      TagDef("eyes", "hinge", (0.11, 0.0, 0.35), (1.0, 0.0, 0.0)),
      TagDef("core", "hinge", (0.0, 0.0, 0.35), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the folded slate bird's creased wings, beak, and pale crease lines."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=9.0, octaves=3, seed=7)
    n2 = fbm3(P, scale=26.0, octaves=2, seed=19)

    # Dark blue-charcoal slate wings with cleavage strata.
    strata = np.sin(P[:, 0] * 34.0 + n1 * 4.0) * 0.04
    rgb[:] = np.array([0.30, 0.34, 0.41]) + (n1[:, None] - 0.5) * 0.10 + strata[:, None]

    # Crisp chalk-white edge along the leading and trailing rim of the V!
    ay = np.abs(P[:, 1])
    lead_x = 0.11 - ay * 0.52
    trail_x = -0.10 - ay * 0.34
    near_edge = (np.abs(P[:, 0] - lead_x) < 0.036) | (np.abs(P[:, 0] - trail_x) < 0.030) | (ay > 0.41)
    chalk_break = smoothstep(0.20, 0.50, n2)
    on_chalk = (part != PART_HINGE) & near_edge & (chalk_break > 0.25)
    rgb[on_chalk] = np.array([0.92, 0.90, 0.85])
    shine[on_chalk] = 16  # chalk V outline catches the eye even in near-darkness!

    # Crystal hinge glows softly emerald.
    is_h = (part == PART_HINGE)
    rgb[is_h] = np.array([0.18, 0.90, 0.45])
    shine[is_h] = 24

    return np.clip(rgb, 0.0, 1.0), shine

  # 1. fly° (8f): strong V flap — opens wide, snaps shut upward, glides through!
  fly_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    flap = math.sin(ph) * 44.0 + 6.0
    bob = -math.sin(ph) * 0.08
    fly_poses.append({
        "hinge.pos": (0.0, 0.0, bob),
        "hinge": (0, math.cos(ph) * 8.0, 0),
        "wing_l": (flap, 0, 0),
        "wing_r": (-flap, 0, 0),
    })

  # 2. glide° (4f): crisp shallow V soaring with gentle rock.
  glide_poses = []
  for i in range(4):
    ph = 2.0 * math.pi * i / 4.0
    glide_poses.append({
        "hinge": (math.sin(ph) * 6.0, 4.0, 0),
        "wing_l": (20.0 + math.cos(ph) * 3.0, 0, 0),
        "wing_r": (-20.0 - math.cos(ph) * 3.0, 0, 0),
    })

  # 3. dive (6f): steep nose-down fold into a darting arrowhead!
  dive_poses = sample_keyframes([
      (0.0, {"hinge": (0, 10, 0), "wing_l": (22, 0, 0), "wing_r": (-22, 0, 0)}),
      (0.4, {"hinge": (0, 46, 0), "wing_l": (56, 0, -18), "wing_r": (-56, 0, 18)}),
      (1.0, {"hinge": (0, 52, 0), "wing_l": (64, 0, -22), "wing_r": (-64, 0, 22)}),
  ], 6, loop=False)

  # 4. turn (6f): sharp banking turn to one side.
  turn_poses = sample_keyframes([
      (0.0, {"hinge": (0, 0, 0), "wing_l": (18, 0, 0), "wing_r": (-18, 0, 0)}),
      (0.45, {"hinge": (46, -6, 12), "wing_l": (28, 0, 0), "wing_r": (-12, 0, 0)}),
      (1.0, {"hinge": (0, 0, 0), "wing_l": (18, 0, 0), "wing_r": (-18, 0, 0)}),
  ], 6, loop=False)

  # 5. fold° (4f): stands upright on its wing edges like a half-open book!
  fold_poses = []
  for i in range(4):
    ph = 2.0 * math.pi * i / 4.0
    ang = 42.0 + math.sin(ph) * 4.0
    fold_poses.append({
        "hinge": (0, 82, 0),
        "wing_l": (ang, 0, 0),
        "wing_r": (-ang, 0, 0),
        "ground_z": 0.0,
    })

  # 6. hit (5f): tumbled sideways, wings clapped unevenly.
  hit_poses = sample_keyframes([
      (0.0, {"hinge": (0, 0, 0), "wing_l": (16, 0, 0), "wing_r": (-16, 0, 0)}),
      (0.4, {"hinge": (68, -28, -22), "wing_l": (62, 0, 0), "wing_r": (18, 0, 0)}),
      (1.0, {"hinge": (0, 0, 0), "wing_l": (16, 0, 0), "wing_r": (-16, 0, 0)}),
  ], 5, loop=False)

  # 7. dead (6f): falls flat onto the floor like a closed slate book.
  dead_poses = sample_keyframes([
      (0.0, {"hinge": (24, 18, 0), "wing_l": (36, 0, 0), "wing_r": (-20, 0, 0)}),
      (0.55, {"hinge": (82, 12, 18), "wing_l": (72, 0, 0), "wing_r": (-52, 0, 0), "ground_z": 0.0}),
      (1.0, {"hinge": (88, 0, 24), "wing_l": (82, 0, 0), "wing_r": (-78, 0, 0), "ground_z": 0.0}),
  ], 6, loop=False)

  anims = [
      AnimDef("fly", fly_poses, ticks=4, loop=True, events=[2]),
      AnimDef("glide", glide_poses, ticks=10, loop=True),
      AnimDef("dive", dive_poses, ticks=4, loop=False, events=[2]),
      AnimDef("turn", turn_poses, ticks=4, loop=False),
      AnimDef("fold", fold_poses, ticks=10, loop=True),
      AnimDef("hit", hit_poses, ticks=4, loop=False),
      AnimDef("dead", dead_poses, ticks=5, loop=False, events=[4]),
  ]

  return Figure(
      name="bird",
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=64,
      radius=0.40,
      height=0.45,
  )
