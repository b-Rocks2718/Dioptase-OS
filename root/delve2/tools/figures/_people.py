"""Shared builders for the pale-light human figures (`child`, `delver`, `monk`, `miner`).

Drawn in game as pale translucent light memories, so clean readable outlines and
expressive silhouette movements are everything, kept compact around ~120..160 tris.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, wedge, rod, slab, box,
    sample_keyframes, add_breath, fbm3,
)

PART_LIGHT = 1
PART_ACCENT = 2
PART_GLOW = 3


def _paint_ghost(P, N, part, hidden):
  """Luminous pale teal-ivory memory light (part 1 body, 2 darker accent, 3 lantern/crystal)."""
  k = len(P)
  rgb = np.zeros((k, 3), dtype=np.float64)
  shine = np.zeros(k, dtype=np.uint8)
  n1 = fbm3(P, scale=4.0, octaves=2, seed=11)
  rgb[:] = np.array([0.62, 0.78, 0.80]) + (n1[:, None] - 0.5) * 0.08
  shine[:] = 20
  is_ac = (part == PART_ACCENT)
  rgb[is_ac] = np.array([0.46, 0.64, 0.70])
  shine[is_ac] = 16
  is_gl = (part == PART_GLOW)
  rgb[is_gl] = np.array([0.36, 0.90, 0.54])
  shine[is_gl] = 31
  return np.clip(rgb, 0.0, 1.0), shine


def build_child():
  """Construct the 1.1 m pale-light `child` figure (plait, short dress, small lantern, ~140 tris)."""
  sk = Skeleton()
  sk.add("hips", "root", (0, 0, 0.46))
  sk.add("torso", "hips", (0, 0, 0.68))
  sk.add("head", "torso", (0, 0, 0.88))
  sk.add("plait", "head", (-0.09, 0, 0.92))
  sk.add_mirror("leg_l", "hips", (0, 0.075, 0.44))
  sk.add_mirror("knee_l", "leg_l", (0, 0.075, 0.22))
  sk.add_mirror("sh_l", "torso", (0, 0.145, 0.82))
  sk.add_mirror("el_l", "sh_l", (0.04, 0.16, 0.62))
  sk.add("lantern", "el_l", (0.14, 0.17, 0.48))

  m = Mesh()
  # Short flaring dress + narrow torso (5-sided for lean ~140 tri budget!).
  m.merge(revolve([(0.20, 0.36), (0.14, 0.62), (0.15, 0.82), (0.07, 0.88)],
                  sides=6, ring_bones=["hips", "hips", "torso", "torso"],
                  part=PART_LIGHT, smooth=True))
  # Round child's head + unmistakable swinging plait behind!
  m.merge(revolve([(0.02, 0.86), (0.105, 0.94), (0.10, 1.04), (0.02, 1.10)],
                  sides=6, bone="head", part=PART_LIGHT, smooth=True))
  m.merge(rod((-0.09, 0, 0.94), (-0.18, 0, 0.68), r0=0.036, r1=0.016, sides=4,
              bone="plait", part=PART_ACCENT, smooth=True))
  # Thin legs (one shoe slightly larger on left foot!).
  for sgn, b_u, b_l, shoe in ((1.0, "leg_l", "knee_l", 0.13), (-1.0, "leg_r", "knee_r", 0.09)):
    m.merge(rod((0, sgn * 0.075, 0.44), (0, sgn * 0.075, 0.22), r0=0.038, r1=0.032, sides=4, bone=b_u, part=PART_LIGHT, smooth=True))
    m.merge(rod((0, sgn * 0.075, 0.22), (0, sgn * 0.075, 0.04), r0=0.032, r1=0.026, sides=4, bone=b_l, part=PART_LIGHT, smooth=True))
    m.merge(box(center=(0.03, sgn * 0.075, 0.025), size=(shoe, 0.06, 0.05), bone=b_l, part=PART_ACCENT, smooth=True))
  # Arms + small glowing green lantern in left hand!
  for sgn, b_u, b_l in ((1.0, "sh_l", "el_l"), (-1.0, "sh_r", "el_r")):
    m.merge(rod((0, sgn * 0.145, 0.82), (0.04, sgn * 0.16, 0.62), r0=0.036, r1=0.030, sides=4, bone=b_u, part=PART_LIGHT, smooth=True))
    m.merge(rod((0.04, sgn * 0.16, 0.62), (0.12, sgn * 0.16, 0.46), r0=0.030, r1=0.024, sides=4, bone=b_l, part=PART_LIGHT, smooth=True))
  m.merge(box(center=(0.15, 0.17, 0.36), size=(0.09, 0.09, 0.13), bone="lantern", part=PART_GLOW, smooth=True))

  tags = [
      TagDef("eyes", "head", (0.11, 0, 0.98), (1, 0, 0)),
      TagDef("hand_l", "el_l", (0.13, 0.16, 0.45), (1, 0, 0)),
      TagDef("hand_r", "el_r", (0.13, -0.16, 0.45), (1, 0, 0)),
      TagDef("lamp", "lantern", (0.15, 0.17, 0.36), (0, 0, 1)),
  ]

  def pb(**kw):
    """Build a grounded pose dictionary for the child scene figure."""
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  stand_p = add_breath([pb() for _ in range(4)], {"torso": (0, 2, 0), "plait": (0, 4, 0)})
  walk_p = [pb(hips=(math.sin(2*math.pi*i/8)*5, 2, 0),
               leg_l=(0, math.sin(2*math.pi*i/8)*26, 0), knee_l=(0, max(0, math.cos(2*math.pi*i/8))*28, 0),
               leg_r=(0, -math.sin(2*math.pi*i/8)*26, 0), knee_r=(0, max(0, -math.cos(2*math.pi*i/8))*28, 0),
               sh_l=(0, -18, 0), sh_r=(0, math.sin(2*math.pi*i/8)*24, 0),
               plait=(0, 8 + abs(math.sin(2*math.pi*i/8))*12, math.cos(2*math.pi*i/8)*10)) for i in range(8)]
  run_p = [pb(hips=(0, 14, 0), torso=(0, 10, 0),
              leg_l=(0, math.sin(2*math.pi*i/6)*44, 0), knee_l=(0, max(0, math.cos(2*math.pi*i/6))*48, 0),
              leg_r=(0, -math.sin(2*math.pi*i/6)*44, 0), knee_r=(0, max(0, -math.cos(2*math.pi*i/6))*48, 0),
              sh_l=(0, -34, 0), sh_r=(0, math.sin(2*math.pi*i/6)*42, 0),
              plait=(0, 32, math.sin(2*math.pi*i/6)*14)) for i in range(6)]
  sit_p = add_breath([pb(leg_l=(0, -82, 0), knee_l=(0, 82, 0), leg_r=(0, -82, 0), knee_r=(0, 82, 0),
                         sh_l=(0, -24, 0), sh_r=(0, -24, 0)) for _ in range(4)], {"torso": (0, 2, 0)})
  draw_p = [pb(hips=(0, 20, 0), torso=(0, 24, 0), head=(0, 14, 0),
               leg_l=(0, -68, 0), knee_l=(0, 118, 0), leg_r=(0, -68, 0), knee_r=(0, 118, 0),
               sh_r=(0, -66 + math.sin(2*math.pi*i/6)*18, math.cos(2*math.pi*i/6)*22),
               el_r=(0, -16, 0), sh_l=(0, 10, 0)) for i in range(6)]
  # Wave: one arm straight up (the HELLO stroke!).
  wave_p = sample_keyframes([
      (0.0, pb()),
      (0.35, pb(torso=(0, -4, 0), sh_r=(0, -148, 0), el_r=(0, -16, 0))),
      (0.75, pb(torso=(0, -4, 0), sh_r=(14, -158, 0), el_r=(0, -10, 0))),
      (1.0, pb()),
  ], 7, loop=False)
  hop_p = sample_keyframes([
      (0.0, pb(leg_l=(0, -24, 0), knee_l=(0, 44, 0), leg_r=(0, -24, 0), knee_r=(0, 44, 0))),
      (0.45, {"root_pos": (0, 0, 0.28), "sh_l": (22, -62, 18), "sh_r": (-22, -62, -18),
              "leg_l": (0, -24, 0), "leg_r": (0, 18, 0), "plait": (0, 28, 0)}),
      (1.0, pb()),
  ], 6, loop=False)
  swing_p = [{"root_pos": (math.sin(2*math.pi*i/8)*0.22, 0, 0.35 + (1 - math.cos(2*math.pi*i/8))*0.14),
              "hips": (0, math.sin(2*math.pi*i/8)*24, 0),
              "leg_l": (0, -62 + math.sin(2*math.pi*i/8)*26, 0), "knee_l": (0, 38 - math.sin(2*math.pi*i/8)*22, 0),
              "leg_r": (0, -62 + math.sin(2*math.pi*i/8)*26, 0), "knee_r": (0, 38 - math.sin(2*math.pi*i/8)*22, 0),
              "sh_l": (0, -76, 0), "sh_r": (0, -76, 0), "plait": (0, 26 - math.sin(2*math.pi*i/8)*18, 0)} for i in range(8)]
  look_up_p = sample_keyframes([(0.0, pb()), (0.5, pb(torso=(0, -10, 0), head=(0, -36, 0), sh_l=(0, -56, 0))), (1.0, pb())], 6)
  step_back_p = sample_keyframes([(0.0, pb()), (0.5, pb(hips=(0, -10, 0), leg_l=(0, -22, 0), leg_r=(0, 24, 0), sh_r=(0, -34, -14))), (1.0, pb())], 6)
  take_hand_p = sample_keyframes([(0.0, pb()), (0.5, pb(torso=(0, 6, 0), sh_r=(0, -108, -10), el_r=(0, -12, 0))),
                                  (1.0, pb(torso=(0, 4, 0), sh_r=(0, -112, -10), el_r=(0, -12, 0)))], 6)
  lie_down_p = sample_keyframes([
      (0.0, pb()),
      (0.5, pb(hips=(45, 0, 0), leg_l=(0, -34, 0), knee_l=(0, 44, 0), leg_r=(0, -30, 0), knee_r=(0, 40, 0))),
      (1.0, pb(hips=(88, 0, 0), torso=(0, 12, 0), head=(0, 14, 0),
               leg_l=(0, -52, 0), knee_l=(0, 68, 0), leg_r=(0, -46, 0), knee_r=(0, 62, 0),
               sh_l=(0, -28, -22), sh_r=(0, -28, 22))),
  ], 7, loop=False)

  anims = [
      AnimDef("stand", stand_p, ticks=12, loop=True),
      AnimDef("walk", walk_p, ticks=6, loop=True, events=[2, 6]),
      AnimDef("run", run_p, ticks=4, loop=True, events=[1, 4]),
      AnimDef("sit", sit_p, ticks=12, loop=True),
      AnimDef("draw", draw_p, ticks=6, loop=True),
      AnimDef("wave", wave_p, ticks=6, loop=False, events=[3]),
      AnimDef("hop", hop_p, ticks=5, loop=False, events=[2]),
      AnimDef("swing", swing_p, ticks=7, loop=True),
      AnimDef("look_up", look_up_p, ticks=8, loop=False),
      AnimDef("step_back", step_back_p, ticks=6, loop=False),
      AnimDef("take_hand", take_hand_p, ticks=7, loop=False),
      AnimDef("lie_down", lie_down_p, ticks=8, loop=False),
  ]
  return Figure("child", m, sk, _paint_ghost, anims, tags=tags, skin_size=64, radius=0.25, height=1.10)


def build_delver():
  """Construct the 1.8 m pale-light `delver` figure (broad shoulders, long coat, staff, ~148 tris)."""
  sk = Skeleton()
  sk.add("hips", "root", (0, 0, 0.88))
  sk.add("torso", "hips", (0, 0, 1.24))
  sk.add("head", "torso", (0, 0, 1.56))
  sk.add_mirror("leg_l", "hips", (0, 0.13, 0.84))
  sk.add_mirror("knee_l", "leg_l", (0, 0.13, 0.44))
  sk.add_mirror("sh_l", "torso", (0, 0.28, 1.48))
  sk.add_mirror("el_l", "sh_l", (0.06, 0.30, 1.12))
  sk.add("staff", "el_r", (0.18, -0.30, 0.96))

  m = Mesh()
  # Long broad-shouldered coat!
  m.merge(revolve([(0.34, 0.32), (0.26, 0.86), (0.28, 1.26), (0.34, 1.50), (0.12, 1.58)],
                  sides=6, ring_bones=["hips", "hips", "torso", "torso", "torso"],
                  part=PART_LIGHT, smooth=True))
  m.merge(revolve([(0.02, 1.55), (0.115, 1.66), (0.11, 1.78), (0.02, 1.84)],
                  sides=6, bone="head", part=PART_LIGHT, smooth=True))
  for sgn, b_u, b_l in ((1.0, "leg_l", "knee_l"), (-1.0, "leg_r", "knee_r")):
    m.merge(rod((0, sgn * 0.13, 0.84), (0, sgn * 0.13, 0.44), r0=0.06, r1=0.05, sides=4, bone=b_u, part=PART_ACCENT, smooth=True))
    m.merge(rod((0, sgn * 0.13, 0.44), (0, sgn * 0.13, 0.04), r0=0.05, r1=0.045, sides=4, bone=b_l, part=PART_ACCENT, smooth=True))
  for sgn, b_u, b_l in ((1.0, "sh_l", "el_l"), (-1.0, "sh_r", "el_r")):
    m.merge(rod((0, sgn * 0.28, 1.48), (0.06, sgn * 0.30, 1.12), r0=0.065, r1=0.055, sides=4, bone=b_u, part=PART_LIGHT, smooth=True))
    m.merge(rod((0.06, sgn * 0.30, 1.12), (0.18, sgn * 0.28, 0.86), r0=0.055, r1=0.042, sides=4, bone=b_l, part=PART_LIGHT, smooth=True))
  # Staff with glowing green crystal head!
  m.merge(rod((0.18, -0.30, 0.04), (0.24, -0.30, 1.76), r0=0.024, r1=0.024, sides=4, bone="staff", part=PART_ACCENT, smooth=True))
  m.merge(box(center=(0.24, -0.30, 1.82), size=(0.11, 0.11, 0.15), bone="staff", part=PART_GLOW, smooth=True))

  tags = [
      TagDef("eyes", "head", (0.12, 0, 1.70), (1, 0, 0)),
      TagDef("hand_l", "el_l", (0.19, 0.28, 0.86), (1, 0, 0)),
      TagDef("hand_r", "el_r", (0.19, -0.28, 0.86), (1, 0, 0)),
      TagDef("head", "staff", (0.24, -0.30, 1.82), (1, 0, 0)),
  ]

  def pb(**kw):
    """Build a grounded pose dictionary for the delver scene figure."""
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  stand_p = add_breath([pb() for _ in range(4)], {"torso": (0, 2, 0)})
  walk_p = [pb(hips=(math.sin(2*math.pi*i/8)*4, 2, 0),
               leg_l=(0, math.sin(2*math.pi*i/8)*24, 0), knee_l=(0, max(0, math.cos(2*math.pi*i/8))*24, 0),
               leg_r=(0, -math.sin(2*math.pi*i/8)*24, 0), knee_r=(0, max(0, -math.cos(2*math.pi*i/8))*24, 0),
               sh_l=(0, -math.sin(2*math.pi*i/8)*20, 0), sh_r=(0, math.sin(2*math.pi*i/8)*12, 0)) for i in range(8)]
  run_p = [pb(hips=(0, 14, 0), torso=(0, 8, 0),
              leg_l=(0, math.sin(2*math.pi*i/6)*40, 0), knee_l=(0, max(0, math.cos(2*math.pi*i/6))*44, 0),
              leg_r=(0, -math.sin(2*math.pi*i/6)*40, 0), knee_r=(0, max(0, -math.cos(2*math.pi*i/6))*44, 0),
              sh_l=(0, -math.sin(2*math.pi*i/6)*34, 0), sh_r=(0, -24, 0)) for i in range(6)]
  wave_p = sample_keyframes([(0.0, pb()), (0.35, pb(sh_l=(0, -148, 0), el_l=(0, -14, 0))),
                             (0.75, pb(sh_l=(12, -156, 0), el_l=(0, -10, 0))), (1.0, pb())], 7)
  cast_p = sample_keyframes([(0.0, pb()), (0.45, pb(torso=(0, 8, -14), sh_r=(0, -78, 12), el_r=(0, -14, 0), staff=(0, 34, 0))), (1.0, pb())], 6)
  sit_p = add_breath([pb(leg_l=(0, -82, 0), knee_l=(0, 82, 0), leg_r=(0, -82, 0), knee_r=(0, 82, 0),
                         torso=(0, 12, 0)) for _ in range(4)], {"torso": (0, 2, 0)})
  hide_p = sample_keyframes([
      (0.0, sit_p[0]),
      (0.5, pb(leg_l=(0, -82, 0), knee_l=(0, 82, 0), leg_r=(0, -82, 0), knee_r=(0, 82, 0),
               torso=(0, 28, 0), head=(0, 24, 0),
               sh_l=(16, -68, -22), el_l=(0, -68, -24), sh_r=(-16, -68, 22), el_r=(0, -68, 24))),
      (1.0, pb(leg_l=(0, -82, 0), knee_l=(0, 82, 0), leg_r=(0, -82, 0), knee_r=(0, 82, 0),
               torso=(0, 32, 0), head=(0, 28, 0),
               sh_l=(18, -72, -24), el_l=(0, -72, -26), sh_r=(-18, -72, 24), el_r=(0, -72, 26))),
  ], 6, loop=False)
  kneel_p = sample_keyframes([(0.0, pb()), (0.5, pb(hips=(0, 12, 0), leg_l=(0, -64, 0), knee_l=(0, 108, 0), leg_r=(0, 16, 0), knee_r=(0, 76, 0))),
                              (1.0, pb(hips=(0, 16, 0), torso=(0, 14, 0), head=(0, 18, 0), leg_l=(0, -74, 0), knee_l=(0, 118, 0), leg_r=(0, 18, 0), knee_r=(0, 86, 0)))], 6)
  take_p = sample_keyframes([(0.0, pb()), (0.5, pb(torso=(0, 24, 0), sh_l=(0, -64, -12), sh_r=(0, -64, 12))),
                             (1.0, pb(torso=(0, 4, 0), sh_l=(12, -32, -28), el_l=(0, -48, -24), sh_r=(-12, -32, 28), el_r=(0, -48, 24)))], 6)
  lay_p = sample_keyframes([(0.0, pb()), (0.45, pb(torso=(0, 38, 0), sh_l=(0, -68, -14), sh_r=(0, -68, 14))),
                            (0.85, pb(torso=(0, 52, 0), sh_l=(0, -44, -8), sh_r=(0, -44, 8))), (1.0, pb())], 7)
  tiptoe_p = [pb(hips=(0, 14, 0), torso=(0, 16, 0), head=(0, -14, 0),
                 leg_l=(0, math.sin(2*math.pi*i/8)*16 - 10, 0), knee_l=(0, 26 + max(0, math.cos(2*math.pi*i/8))*24, 0),
                 leg_r=(0, -math.sin(2*math.pi*i/8)*16 - 10, 0), knee_r=(0, 26 + max(0, -math.cos(2*math.pi*i/8))*24, 0),
                 sh_l=(14, -22, 16), sh_r=(-14, -22, -16)) for i in range(8)]

  anims = [
      AnimDef("stand", stand_p, ticks=12, loop=True),
      AnimDef("walk", walk_p, ticks=6, loop=True, events=[2, 6]),
      AnimDef("run", run_p, ticks=4, loop=True, events=[1, 4]),
      AnimDef("wave", wave_p, ticks=6, loop=False, events=[3]),
      AnimDef("cast", cast_p, ticks=5, loop=False, events=[2]),
      AnimDef("sit", sit_p, ticks=12, loop=True),
      AnimDef("hide_face", hide_p, ticks=8, loop=False),
      AnimDef("kneel", kneel_p, ticks=7, loop=False),
      AnimDef("take", take_p, ticks=7, loop=False, events=[3]),
      AnimDef("lay_coat", lay_p, ticks=8, loop=False, events=[4]),
      AnimDef("tiptoe", tiptoe_p, ticks=8, loop=True),
  ]
  return Figure("delver", m, sk, _paint_ghost, anims, tags=tags, skin_size=64, radius=0.34, height=1.84)


def _build_citizen(kind):
  """Shared 1.75 m pale-light builder for `monk` (hooded robe) and `miner` (cap + belt lamp)."""
  is_monk = (kind == "monk")
  sk = Skeleton()
  sk.add("hips", "root", (0, 0, 0.86))
  sk.add("torso", "hips", (0, 0, 1.22))
  sk.add("head", "torso", (0, 0, 1.52))
  sk.add_mirror("leg_l", "hips", (0, 0.12, 0.82))
  sk.add_mirror("knee_l", "leg_l", (0, 0.12, 0.42))
  sk.add_mirror("sh_l", "torso", (0, 0.25, 1.44))
  sk.add_mirror("el_l", "sh_l", (0.05, 0.27, 1.10))

  m = Mesh()
  if is_monk:
    # Flowing belted Order robe + pointed hood!
    m.merge(revolve([(0.36, 0.04), (0.28, 0.72), (0.22, 1.05), (0.27, 1.46), (0.13, 1.54)],
                    sides=6, ring_bones=["hips", "hips", "hips", "torso", "torso"],
                    part=PART_LIGHT, smooth=True))
    m.merge(wedge(center=(-0.03, 0, 1.66), size=(0.28, 0.24, 0.26), top_scale=(0.45, 0.55),
                  top_shift=(-0.07, 0), bone="head", part=PART_ACCENT, smooth=True))
  else:
    # Miner's jacket, trousers, peaked cap, and glowing belt lamp!
    m.merge(revolve([(0.24, 0.80), (0.25, 1.18), (0.28, 1.44), (0.12, 1.52)],
                    sides=6, ring_bones=["hips", "torso", "torso", "torso"],
                    part=PART_LIGHT, smooth=True))
    m.merge(revolve([(0.02, 1.50), (0.11, 1.61), (0.105, 1.72), (0.02, 1.76)],
                    sides=6, bone="head", part=PART_LIGHT, smooth=True))
    m.merge(wedge(center=(0.04, 0, 1.73), size=(0.26, 0.22, 0.08), top_scale=(0.8, 0.8),
                  bone="head", part=PART_ACCENT, smooth=True))
    m.merge(box(center=(0.18, 0.12, 0.96), size=(0.09, 0.09, 0.13), bone="hips", part=PART_GLOW, smooth=True))

  for sgn, b_u, b_l in ((1.0, "leg_l", "knee_l"), (-1.0, "leg_r", "knee_r")):
    m.merge(rod((0, sgn * 0.12, 0.82), (0, sgn * 0.12, 0.42), r0=0.056, r1=0.048, sides=4, bone=b_u, part=PART_ACCENT, smooth=True))
    m.merge(rod((0, sgn * 0.12, 0.42), (0, sgn * 0.12, 0.04), r0=0.048, r1=0.042, sides=4, bone=b_l, part=PART_ACCENT, smooth=True))
  for sgn, b_u, b_l in ((1.0, "sh_l", "el_l"), (-1.0, "sh_r", "el_r")):
    m.merge(rod((0, sgn * 0.25, 1.44), (0.05, sgn * 0.27, 1.10), r0=0.060, r1=0.050, sides=4, bone=b_u, part=PART_LIGHT, smooth=True))
    m.merge(rod((0.05, sgn * 0.27, 1.10), (0.16, sgn * 0.25, 0.84), r0=0.050, r1=0.038, sides=4, bone=b_l, part=PART_LIGHT, smooth=True))

  tags = [
      TagDef("eyes", "head", (0.12, 0, 1.64), (1, 0, 0)),
      TagDef("hand_l", "el_l", (0.17, 0.25, 0.84), (1, 0, 0)),
      TagDef("hand_r", "el_r", (0.17, -0.25, 0.84), (1, 0, 0)),
  ]

  def pb(**kw):
    """Build a grounded pose dictionary for a monk or miner figure."""
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  stand_p = add_breath([pb() for _ in range(4)], {"torso": (0, 2, 0)})
  walk_p = [pb(hips=(math.sin(2*math.pi*i/8)*4, 2, 0),
               leg_l=(0, math.sin(2*math.pi*i/8)*24, 0), knee_l=(0, max(0, math.cos(2*math.pi*i/8))*24, 0),
               leg_r=(0, -math.sin(2*math.pi*i/8)*24, 0), knee_r=(0, max(0, -math.cos(2*math.pi*i/8))*24, 0),
               sh_l=(0, -math.sin(2*math.pi*i/8)*22, 0), sh_r=(0, math.sin(2*math.pi*i/8)*22, 0)) for i in range(8)]
  run_p = [pb(hips=(0, 14, 0), torso=(0, 8, 0),
              leg_l=(0, math.sin(2*math.pi*i/6)*40, 0), knee_l=(0, max(0, math.cos(2*math.pi*i/6))*44, 0),
              leg_r=(0, -math.sin(2*math.pi*i/6)*40, 0), knee_r=(0, max(0, -math.cos(2*math.pi*i/6))*44, 0),
              sh_l=(0, -math.sin(2*math.pi*i/6)*36, 0), sh_r=(0, math.sin(2*math.pi*i/6)*36, 0)) for i in range(6)]
  kneel_p = add_breath([pb(hips=(0, 12, 0), torso=(0, 12, 0), head=(0, 18, 0),
                           leg_l=(0, -72, 0), knee_l=(0, 114, 0), leg_r=(0, -72, 0), knee_r=(0, 114, 0),
                           sh_l=(0, -34, -18), sh_r=(0, -34, 18)) for _ in range(4)], {"torso": (0, 2, 0)})
  write_p = sample_keyframes([(0.0, pb(sh_r=(0, -42, 16))), (0.35, pb(sh_r=(0, -96, 16), el_r=(0, -18, 0))),
                              (0.7, pb(sh_r=(0, -96, -24), el_r=(0, -18, 0))), (1.0, pb())], 6)
  point_p = sample_keyframes([(0.0, pb()), (0.5, pb(torso=(0, 4, -10), sh_r=(0, -86, 6), el_r=(0, -8, 0))), (1.0, pb())], 5)
  throw_p = sample_keyframes([(0.0, pb(torso=(0, -10, -24), sh_r=(0, -124, -22))),
                              (0.45, pb(torso=(0, 14, 24), sh_r=(0, -26, 20)), "snap"), (1.0, pb())], 6)
  pull_p = sample_keyframes([(0.0, pb(torso=(0, 12, 0), sh_l=(0, -68, -8), sh_r=(0, -68, 8))),
                             (0.5, pb(hips=(0, -14, 0), torso=(0, -16, 0), sh_l=(0, -36, -12), el_l=(0, -48, 0), sh_r=(0, -36, 12), el_r=(0, -48, 0))),
                             (1.0, pb())], 6)
  shut_p = sample_keyframes([(0.0, pb(torso=(0, -8, 0), sh_l=(0, -64, 18), sh_r=(0, -64, -18))),
                             (0.5, pb(torso=(0, 18, 0), sh_l=(0, -86, -12), sh_r=(0, -86, 12))), (1.0, pb())], 6)
  knock_p = sample_keyframes([(0.0, pb(sh_r=(0, -64, 0), el_r=(0, -54, 0))),
                              (0.3, pb(sh_r=(0, -78, 0), el_r=(0, -14, 0))),
                              (0.6, pb(sh_r=(0, -64, 0), el_r=(0, -54, 0))),
                              (0.85, pb(sh_r=(0, -78, 0), el_r=(0, -14, 0))),
                              (1.0, pb())], 6)

  anims = [
      AnimDef("stand", stand_p, ticks=12, loop=True),
      AnimDef("walk", walk_p, ticks=6, loop=True, events=[2, 6]),
      AnimDef("run", run_p, ticks=4, loop=True, events=[1, 4]),
      AnimDef("kneel", kneel_p, ticks=12, loop=True),
      AnimDef("write", write_p, ticks=6, loop=False, events=[2]),
      AnimDef("point", point_p, ticks=7, loop=False),
      AnimDef("throw", throw_p, ticks=5, loop=False, events=[2]),
      AnimDef("pull", pull_p, ticks=6, loop=False, events=[3]),
      AnimDef("shut_door", shut_p, ticks=6, loop=False, events=[3]),
      AnimDef("knock", knock_p, ticks=5, loop=False, events=[2, 5]),
  ]
  return Figure(kind, m, sk, _paint_ghost, anims, tags=tags, skin_size=64, radius=0.32, height=1.76)


def build_monk():
  """Build the robed Halls monk scene figure."""
  return _build_citizen("monk")


def build_miner():
  """Build the Workings miner scene figure."""
  return _build_citizen("miner")
