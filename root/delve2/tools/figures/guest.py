"""Sculpt and animate `guest`: a polite 2.2 m white-stone tea-party doll.

Long slender neck, smooth porcelain-stone oval face with only a thin polite line for a
mouth, tailored stone gown/coat. Never moves while watched: ten still poses in sequence
(sit_upright, sit_cup, sit_turn, stand_chair, stand_door, bow, reach, step_near,
bent_near, back_turned).
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, loft_path, wedge, rod, stone,
    fbm3, smoothstep,
)

PART_STONE = 1
PART_COAT = 2
PART_FACE = 3
PART_CUP = 4


def build():
  """Construct the 2.2 m `guest` House creature Figure (~270 triangles, 10 poses)."""
  sk = Skeleton()
  sk.add("hips", "root", (0.0, 0.0, 0.96))
  sk.add("torso", "hips", (0.0, 0.0, 1.38))
  sk.add("neck", "torso", (0.0, 0.0, 1.72))
  sk.add("head", "neck", (0.0, 0.0, 1.94))
  sk.add_mirror("leg_l", "hips", (0.0, 0.12, 0.90))
  sk.add_mirror("knee_l", "leg_l", (0.0, 0.12, 0.46))
  sk.add_mirror("sh_l", "torso", (0.0, 0.25, 1.66))
  sk.add_mirror("el_l", "sh_l", (0.04, 0.27, 1.30))
  sk.add("cup", "hips", (0.0, 0.0, 0.72))

  m = Mesh()

  # --- Tall Slender White-Stone Dress Coat / Gown ---
  skirt_prof = [(0.34, 0.06), (0.30, 0.48), (0.23, 0.96), (0.17, 1.22)]
  m.merge(revolve(skirt_prof, sides=8, ring_bones=["hips", "hips", "hips", [("hips", 0.5), ("torso", 0.5)]],
                  part=PART_COAT, importance=1.2, smooth=True))
  torso_prof = [(0.17, 1.20), (0.23, 1.48), (0.26, 1.66), (0.12, 1.74)]
  m.merge(revolve(torso_prof, sides=8, bone="torso", part=PART_COAT, importance=1.2, smooth=True))

  # Slender legs tucked beneath the hem (bend forward when seated!).
  leg_l = Mesh()
  leg_l.merge(rod((0, 0.12, 0.90), (0, 0.12, 0.46), r0=0.068, r1=0.056, sides=5, bone="leg_l", part=PART_STONE, smooth=True))
  leg_l.merge(rod((0, 0.12, 0.46), (0, 0.12, 0.06), r0=0.056, r1=0.046, sides=5, bone="knee_l", part=PART_STONE, smooth=True))
  leg_l.merge(wedge(center=(0.06, 0.12, 0.035), size=(0.20, 0.09, 0.07), bone="knee_l", part=PART_STONE, smooth=True))
  m.merge(leg_l)
  m.merge(leg_l.mirror_y())

  # --- Unnaturally Long Slender Neck & Smooth Oval Face (2.2 m tall!) ---
  m.merge(rod((0, 0, 1.70), (0, 0, 1.98), r0=0.072, r1=0.058, sides=7,
              bone="neck", part=PART_STONE, importance=1.5, smooth=True))
  # Smooth porcelain-white oval egg head!
  head_prof = [(0.02, 1.92), (0.11, 1.98), (0.135, 2.08), (0.125, 2.18), (0.07, 2.24), (0.01, 2.26)]
  m.merge(revolve(head_prof, sides=10, bone="head", part=PART_FACE, importance=3.4, smooth=True))

  # --- Long Polite Arms & White Stone Hands ---
  arm_l = Mesh()
  arm_l.merge(rod((0, 0.25, 1.66), (0.04, 0.27, 1.30), r0=0.062, r1=0.052, sides=5, bone="sh_l", part=PART_COAT, smooth=True))
  arm_l.merge(rod((0.04, 0.27, 1.30), (0.12, 0.24, 0.96), r0=0.052, r1=0.042, sides=5, bone="el_l", part=PART_COAT, smooth=True))
  arm_l.merge(wedge(center=(0.14, 0.23, 0.90), size=(0.09, 0.06, 0.12), bone="el_l", part=PART_STONE, importance=1.4, smooth=True))
  m.merge(arm_l)
  m.merge(arm_l.mirror_y())

  # Small teacup tucked hidden inside the skirt except in sit_cup!
  m.merge(revolve([(0.05, 0.68), (0.07, 0.76), (0.05, 0.76)], sides=6, bone="cup",
                  part=PART_CUP, importance=1.5, smooth=True))

  tags = [
      TagDef("eyes", "head", (0.14, 0.0, 2.12), (1.0, 0.0, 0.0)),
      TagDef("hand_l", "el_l", (0.14, 0.23, 0.90), (1.0, 0.0, 0.0)),
      TagDef("hand_r", "el_r", (0.14, -0.23, 0.90), (1.0, 0.0, 0.0)),
      TagDef("core", "torso", (0.0, 0.0, 1.45), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the white porcelain Guest's glazed body, coat, and teacup."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=4.0, octaves=3, seed=37)
    n2 = fbm3(P, scale=16.0, octaves=2, seed=71)

    # White porcelain/alabaster stone doll!
    rgb[:] = np.array([0.80, 0.79, 0.76]) + (n1[:, None] - 0.5) * 0.08
    # Dress coat: slightly cooler pale pearl-grey stone with subtle collar line.
    is_ct = (part == PART_COAT)
    rgb[is_ct] = np.array([0.72, 0.71, 0.73]) + (n1[is_ct, None] - 0.5) * 0.09
    lapel = is_ct & (P[:, 0] > 0.14) & (P[:, 2] > 1.38) & (np.abs(P[:, 1]) < 0.025)
    rgb[lapel] = np.array([0.46, 0.45, 0.48])

    # Smooth white oval face: ONLY a thin polite horizontal line for a mouth — NO EYES!
    is_fc = (part == PART_FACE)
    rgb[is_fc] = np.array([0.84, 0.83, 0.79]) + (n2[is_fc, None] - 0.5) * 0.05
    mouth = is_fc & (P[:, 0] > 0.08) & (N[:, 0] > 0.45) & (np.abs(P[:, 1]) < 0.048) & (np.abs(P[:, 2] - 2.025) < 0.009)
    rgb[mouth] = np.array([0.22, 0.22, 0.25])

    # Painted porcelain teacup (faded rose rim).
    is_cp = (part == PART_CUP)
    rgb[is_cp] = np.array([0.84, 0.66, 0.68])

    rgb *= (1.0 - 0.22 * hidden[:, None])
    return np.clip(rgb, 0.0, 1.0), shine

  hide_cup = {"cup.pos": (0.0, 0.0, 0.0)}

  def pose(**kw):
    """Return a single-frame grounded pose list with the teacup hidden unless overridden."""
    d = {"ground_z": 0.0}
    d.update(hide_cup)
    d.update(kw)
    return [d]

  # Ten distinct uncanny still poses in exact creatures.md order!
  p0 = pose(hips=(0, 6, 0), leg_l=(0, -82, 0), knee_l=(0, 82, 0),
            leg_r=(0, -82, 0), knee_r=(0, 82, 0),
            sh_l=(0, -24, -14), el_l=(0, -52, -22),
            sh_r=(0, -24, 14), el_r=(0, -52, 22))
  p1 = [{"ground_z": 0.0, "hips": (0, 6, 0), "leg_l": (0, -82, 0), "knee_l": (0, 82, 0),
         "leg_r": (0, -82, 0), "knee_r": (0, 82, 0),
         "sh_l": (0, -24, -14), "el_l": (0, -52, -22),
         "sh_r": (0, -54, 18), "el_r": (0, -68, 22), "cup.pos": (0.46, -0.14, 0.74)}]
  p2 = pose(hips=(0, 6, 0), torso=(0, 4, 16), neck=(0, 4, 24), head=(12, 6, 36),
            leg_l=(0, -82, 0), knee_l=(0, 82, 0), leg_r=(0, -82, 0), knee_r=(0, 82, 0),
            sh_l=(0, -24, -14), el_l=(0, -52, -22), sh_r=(0, -24, 14), el_r=(0, -52, 22))
  p3 = pose(torso=(0, 4, 0), head=(8, 4, 0), sh_r=(0, -18, -10), el_r=(0, -18, 0))
  p4 = pose(torso=(0, 6, -12), head=(10, 6, 18),
            sh_l=(24, -84, 38), el_l=(0, -16, 0), sh_r=(0, 8, 0))
  p5 = pose(hips=(0, 12, 0), torso=(0, 42, 0), neck=(0, 18, 0), head=(0, 16, 0),
            sh_l=(0, -12, -20), el_l=(0, -46, -24), sh_r=(0, 12, 18))
  p6 = pose(torso=(0, 14, 0), head=(0, -6, 0),
            sh_l=(0, -82, -8), el_l=(0, -12, 0), sh_r=(0, -82, 8), el_r=(0, -12, 0))
  p7 = pose(hips=(0, 6, 0), torso=(0, 10, -8), head=(12, -4, 12),
            leg_l=(0, -22, 0), leg_r=(0, 18, 0),
            sh_l=(0, -48, 12), sh_r=(0, -34, -8))
  p8 = pose(hips=(0, 18, 0), torso=(0, 44, 0), neck=(0, 16, 0), head=(18, -28, 8),
            sh_l=(0, -64, 18), el_l=(0, -28, 0), sh_r=(0, -64, -18), el_r=(0, -28, 0))
  p9 = pose(hips=(0, 0, 180), torso=(0, -4, 0), head=(8, 6, 22))

  anims = [
      AnimDef("sit_upright", p0, ticks=30, loop=True),
      AnimDef("sit_cup", p1, ticks=30, loop=True),
      AnimDef("sit_turn", p2, ticks=30, loop=True),
      AnimDef("stand_chair", p3, ticks=30, loop=True),
      AnimDef("stand_door", p4, ticks=30, loop=True),
      AnimDef("bow", p5, ticks=30, loop=True),
      AnimDef("reach", p6, ticks=30, loop=True),
      AnimDef("step_near", p7, ticks=30, loop=True),
      AnimDef("bent_near", p8, ticks=30, loop=True),
      AnimDef("back_turned", p9, ticks=30, loop=True),
  ]

  return Figure("guest", m, sk, paint, anims, tags=tags, skin_size=128, radius=0.38, height=2.25)
