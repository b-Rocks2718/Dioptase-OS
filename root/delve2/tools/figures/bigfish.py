"""Sculpt and animate `bigfish`: the 13 m Sea boss with a walkable toothy smile.

Colossal stone-wave leviathan whose mouth opens wide enough to walk straight into;
lined with huge square white teeth, dark hollow maw behind them, a bright turquoise-gold
lamp hanging inside the throat, articulated eyelids, and sweeping segmented spine.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    loft_path, wedge, slab, stone, rod,
    sample_keyframes, fbm3, smoothstep,
)

PART_BODY = 1
PART_JAW = 2
PART_FIN = 3
PART_TEETH = 4
PART_THROAT = 5
PART_LAMP = 6
PART_LID = 7


def build():
  """Construct the 13 m `bigfish` Sea boss Figure (~560 triangles)."""
  sk = Skeleton()
  # Oriented along +x: nose around +6.2 m, tail tip around -6.8 m (total 13 m!).
  sk.add("body", "root", (1.2, 0.0, 2.8))
  sk.add("jaw", "body", (2.6, 0.0, 1.5))
  sk.add("lid_l", "body", (3.6, 1.45, 3.6))
  sk.add("lid_r", "body", (3.6, -1.45, 3.6))
  sk.add("seg1", "body", (-1.4, 0.0, 2.8))
  sk.add("seg2", "seg1", (-3.8, 0.0, 2.8))
  sk.add("tail", "seg2", (-5.6, 0.0, 2.8))
  sk.add("fin_l", "body", (0.6, 1.85, 1.9))
  sk.add("fin_r", "body", (0.6, -1.85, 1.9))

  m = Mesh()

  # --- Massive Upper Head Arch & Cavernous Hollow Mouth Roof ---
  # Main torso from behind the open mouth (-5.8 to +2.8 m).
  spine = [
      (2.8, 0.0, 2.9),
      (0.8, 0.0, 3.0),
      (-1.4, 0.0, 2.9),
      (-3.6, 0.0, 2.8),
      (-5.4, 0.0, 2.8),
      (-6.1, 0.0, 2.8),
  ]
  profs = [
      (2.15, 2.15, 8),
      (2.25, 2.45, 8),
      (1.75, 2.15, 8),
      (1.15, 1.45, 8),
      (0.55, 0.85, 8),
      (0.18, 0.35, 8),
  ]
  bones = ["body", "body", "seg1", "seg2", "tail", "tail"]
  m.merge(loft_path(spine, profs, up_hint=(0, 0, 1), ring_bones=bones,
                    part=PART_BODY, importance=1.2, smooth=True))

  # Upper jaw hood vaulting forward (+2.6 to +6.2 m) above the walkable maw!
  m.merge(wedge(center=(4.4, 0.0, 3.95), size=(3.6, 3.6, 1.55),
                top_scale=(0.82, 0.84), top_shift=(-0.25, 0.0),
                bone="body", part=PART_BODY, importance=1.8, smooth=True))
  # Side cheek walls framing the dark throat opening.
  for sgn in (-1.0, 1.0):
    m.merge(slab((2.6, sgn * 1.75, 2.65), (5.2, sgn * 1.55, 3.25),
                 w0=0.45, t0=1.55, w1=0.35, t1=0.95, up_hint=(0, 0, 1),
                 bone="body", part=PART_BODY, importance=1.2, smooth=True))

  # Dark cavernous throat interior plate + bright hanging lamp deep inside!
  m.merge(slab((2.75, 0.0, 2.75), (2.75, 0.0, 2.85), w0=2.8, t0=2.4,
               up_hint=(0, 1, 0), bone="body", part=PART_THROAT, importance=1.0, smooth=True))
  m.merge(rod((3.8, 0.0, 3.35), (3.8, 0.0, 2.65), r0=0.07, r1=0.06, sides=4,
              bone="body", part=PART_FIN, smooth=True))
  m.merge(stone(center=(3.8, 0.0, 2.45), radii=(0.34, 0.34, 0.44), seed=7, npts=9,
                bone="body", part=PART_LAMP, importance=2.5, smooth=True))

  # Massive hinged lower jaw (drops down flat to ground so player can walk right in!).
  m.merge(wedge(center=(4.3, 0.0, 1.15), size=(3.5, 3.3, 0.85),
                top_scale=(0.94, 0.94), bone="jaw", part=PART_JAW, importance=1.6, smooth=True))

  # Huge square white teeth ringing upper and lower smiles!
  for ty in (-1.20, -0.72, -0.24, 0.24, 0.72, 1.20):
    tx = 5.95 - 0.35 * (ty * ty)
    m.merge(wedge(center=(tx, ty, 3.12), size=(0.24, 0.34, 0.46), top_scale=(0.9, 0.9),
                  bone="body", part=PART_TEETH, importance=1.6, smooth=False))
    m.merge(wedge(center=(tx - 0.05, ty, 1.72), size=(0.24, 0.34, 0.42), top_scale=(0.9, 0.9),
                  bone="jaw", part=PART_TEETH, importance=1.6, smooth=False))

  # Articulated heavy stone eyelids on left and right sides of the head.
  for sgn, b in ((1.0, "lid_l"), (-1.0, "lid_r")):
    m.merge(wedge(center=(3.75, sgn * 1.75, 4.18), size=(0.95, 0.28, 0.36),
                  bone=b, part=PART_LID, importance=1.2, smooth=True))

  # Sweeping dorsal fin, pectoral wings, and towering forked tail fin!
  m.merge(slab((0.8, 0.0, 5.05), (-2.6, 0.0, 6.35), w0=0.28, t0=1.2, w1=0.16, t1=0.7,
               up_hint=(0, 1, 0), bone="seg1", part=PART_FIN, importance=1.0, smooth=True))
  m.merge(slab((-5.7, 0.0, 2.9), (-7.9, 0.0, 5.6), w0=0.32, t0=1.2, w1=0.18, t1=0.6,
               up_hint=(0, 1, 0), bone="tail", part=PART_FIN, importance=1.1, smooth=True))
  m.merge(slab((-5.7, 0.0, 2.7), (-7.9, 0.0, 0.1), w0=0.32, t0=1.2, w1=0.18, t1=0.6,
               up_hint=(0, 1, 0), bone="tail", part=PART_FIN, importance=1.1, smooth=True))
  for sgn, b in ((1.0, "fin_l"), (-1.0, "fin_r")):
    m.merge(slab((0.6, sgn * 1.85, 1.9), (-1.2, sgn * 4.1, 1.1), w0=1.1, t0=0.28, w1=0.55, t1=0.16,
                 up_hint=(0, 0, 1), bone=b, part=PART_FIN, importance=1.0, smooth=True))

  tags = [
      TagDef("eyes", "body", (3.8, 0.0, 3.85), (1.0, 0.0, 0.0)),
      TagDef("mouth", "body", (4.5, 0.0, 2.25), (1.0, 0.0, 0.0)),
      TagDef("core", "body", (3.8, 0.0, 2.45), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the Great Fish's layered stone scales, fins, teeth, and luminous eyes."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=0.45, octaves=3, seed=31)
    n2 = fbm3(P, scale=1.8, octaves=2, seed=79)

    rgb[:] = np.array([0.40, 0.50, 0.52]) + (n1[:, None] - 0.5) * 0.14
    # Bow-arc stone scales along colossal flanks.
    is_bd = (part == PART_BODY)
    sx, sz = P[:, 0] * 1.1, P[:, 2] * 1.1
    fx = ((sx + np.floor(sz) * 0.5) % 1.0) - 0.5
    fz = (sz % 1.0) - 0.5
    bow = np.abs(np.sqrt(fx * fx + (fz + 0.35) ** 2) - 0.45) < 0.08
    flank = is_bd & (P[:, 0] < 2.6) & (np.abs(N[:, 1]) > 0.35) & bow
    rgb[flank] = np.array([0.74, 0.80, 0.78])

    # Giant solemn eyes on both cheeks!
    d_eye = np.sqrt((P[:, 0] - 3.75) ** 2 + (P[:, 2] - 3.85) ** 2)
    on_e = is_bd & (np.abs(N[:, 1]) > 0.35) & (d_eye < 0.52)
    on_p = is_bd & (np.abs(N[:, 1]) > 0.35) & (d_eye < 0.22)
    rgb[on_e] = np.array([0.92, 0.92, 0.84])
    shine[on_e] = 20
    rgb[on_p] = np.array([0.10, 0.14, 0.18])
    shine[on_p] = 0

    rgb[part == PART_FIN] = np.array([0.28, 0.40, 0.46]) + (n1[part == PART_FIN, None] - 0.5) * 0.10
    rgb[part == PART_LID] = np.array([0.36, 0.44, 0.48])
    rgb[part == PART_THROAT] = np.array([0.07, 0.09, 0.12])
    rgb[part == PART_TEETH] = np.array([0.92, 0.91, 0.85])
    shine[part == PART_TEETH] = 16
    # Bright lighthouse-turquoise/gold lamp hanging deep in the dark throat!
    rgb[part == PART_LAMP] = np.array([0.45, 0.94, 0.86])
    shine[part == PART_LAMP] = 31

    non_g = ~((part == PART_LAMP) | (part == PART_TEETH) | on_e)
    rgb[non_g] *= (1.0 - 0.24 * hidden[non_g, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # Movements: swim°, turn_left, turn_right, open (1s!), bite, dive, rise, stranded°, blink.
  swim_p = [{"body": (0, 0, math.sin(2 * math.pi * i / 8) * 7),
             "seg1": (0, 0, math.sin(2 * math.pi * i / 8 - 0.9) * 16),
             "seg2": (0, 0, math.sin(2 * math.pi * i / 8 - 1.7) * 22),
             "tail": (0, 0, math.sin(2 * math.pi * i / 8 - 2.4) * 28),
             "jaw": (0, 8 + math.sin(2 * math.pi * i / 8) * 4, 0)} for i in range(8)]
  tl_p = sample_keyframes([(0.0, {}), (0.5, {"body": (10, 0, 16), "seg1": (0, 0, 22), "seg2": (0, 0, 24), "tail": (0, 0, 26)}), (1.0, {})], 6)
  tr_p = sample_keyframes([(0.0, {}), (0.5, {"body": (-10, 0, -16), "seg1": (0, 0, -22), "seg2": (0, 0, -24), "tail": (0, 0, -26)}), (1.0, {})], 6)
  # Open (1s telegraph = 8f @ 8t): jaw swings wide open revealing the glowing throat lamp!
  open_p = sample_keyframes([
      (0.0, {"jaw": (0, 6, 0)}),
      (0.5, {"body": (0, -8, 0), "jaw": (0, 32, 0)}),
      (1.0, {"body": (0, -14, 0), "jaw": (0, 56, 0)}),
  ], 8, loop=False)
  bite_p = sample_keyframes([
      (0.0, {"body": (0, -14, 0), "jaw": (0, 56, 0)}),
      (0.45, {"body": (0, 8, 0), "jaw": (0, -4, 0)}, "snap"),
      (1.0, {"body": (0, 0, 0), "jaw": (0, 6, 0)}),
  ], 6, loop=False)
  dive_p = sample_keyframes([
      (0.0, {"body": (0, 12, 0)}),
      (0.5, {"body": (0, 42, 0), "seg1": (0, 20, 0), "body.pos": (0, 0, -1.5)}),
      (1.0, {"body": (0, 66, 0), "seg1": (0, 24, 0), "body.pos": (0, 0, -4.5)}),
  ], 7, loop=False)
  rise_p = sample_keyframes([
      (0.0, {"body": (0, -56, 0), "body.pos": (0, 0, -4.2), "jaw": (0, 34, 0)}),
      (0.5, {"body": (0, -24, 0), "body.pos": (0, 0, -1.2), "jaw": (0, 46, 0)}),
      (1.0, {"body": (0, 0, 0), "body.pos": (0, 0, 0.0), "jaw": (0, 10, 0)}),
  ], 7, loop=False)
  stranded_p = [{"body": (16 + math.sin(2 * math.pi * i / 4) * 3, 2, 0),
                 "jaw": (0, 36 + math.sin(2 * math.pi * i / 4) * 8, 0),
                 "ground_z": 0.0} for i in range(4)]
  blink_p = sample_keyframes([
      (0.0, {"lid_l.pos": (0, 0, 0.15), "lid_r.pos": (0, 0, 0.15)}),
      (0.5, {"lid_l.pos": (0, 0, -0.45), "lid_r.pos": (0, 0, -0.45)}),
      (1.0, {"lid_l.pos": (0, 0, 0.15), "lid_r.pos": (0, 0, 0.15)}),
  ], 5, loop=False)

  anims = [
      AnimDef("swim", swim_p, ticks=8, loop=True),
      AnimDef("turn_left", tl_p, ticks=7, loop=False),
      AnimDef("turn_right", tr_p, ticks=7, loop=False),
      AnimDef("open", open_p, ticks=8, loop=False, events=[0, 7]),
      AnimDef("bite", bite_p, ticks=5, loop=False, events=[2]),
      AnimDef("dive", dive_p, ticks=7, loop=False),
      AnimDef("rise", rise_p, ticks=7, loop=False, events=[3]),
      AnimDef("stranded", stranded_p, ticks=12, loop=True),
      AnimDef("blink", blink_p, ticks=5, loop=False),
  ]

  return Figure("bigfish", m, sk, paint, anims, tags=tags, skin_size=128, radius=2.6, height=5.8)
