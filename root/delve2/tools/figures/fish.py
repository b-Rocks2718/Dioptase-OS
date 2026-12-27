"""Sculpt and animate `fish`: an air-swimming leaf of stone with a broad toothy smile.

Flattened sculpted stone leaf body with painted bow-arc scales, hinged lower jaw full
of square white teeth, dorsal and pectoral slate fins, and a forked sweeping tail.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    loft_path, wedge, slab,
    sample_keyframes, fbm3, smoothstep,
)

PART_BODY = 1
PART_JAW = 2
PART_FIN = 3
PART_TEETH = 4


def build():
  """Construct the 1.0 m `fish` Figure (~156 triangles)."""
  sk = Skeleton()
  sk.add("head", "root", (0.20, 0.0, 0.55))
  sk.add("jaw", "head", (0.24, 0.0, 0.45))
  sk.add("mid", "head", (-0.08, 0.0, 0.55))
  sk.add("tail", "mid", (-0.36, 0.0, 0.55))
  sk.add("fin_l", "head", (0.08, 0.13, 0.46))
  sk.add("fin_r", "head", (0.08, -0.13, 0.46))

  m = Mesh()

  # --- Leaf-Shaped Stone Body (tall & laterally flat, swimming along +x) ---
  spine = [
      (0.50, 0.0, 0.56),
      (0.32, 0.0, 0.58),
      (0.08, 0.0, 0.57),
      (-0.18, 0.0, 0.55),
      (-0.38, 0.0, 0.55),
      (-0.48, 0.0, 0.55),
  ]
  profs = [
      (0.04, 0.06, 6),
      (0.14, 0.18, 6),
      (0.16, 0.25, 6),
      (0.12, 0.21, 6),
      (0.06, 0.11, 6),
      (0.02, 0.04, 6),
  ]
  bones = ["head", "head", [("head", 0.5), ("mid", 0.5)], "mid", "tail", "tail"]
  m.merge(loft_path(spine, profs, up_hint=(0, 0, 1), ring_bones=bones,
                    part=PART_BODY, importance=1.6, smooth=True))

  # Hinged broad lower jaw + upper & lower square white chalk tooth bars!
  m.merge(wedge(center=(0.35, 0.0, 0.43), size=(0.24, 0.22, 0.09),
                top_scale=(0.85, 0.90), bone="jaw", part=PART_JAW, importance=1.8, smooth=True))
  m.merge(wedge(center=(0.39, 0.0, 0.475), size=(0.14, 0.19, 0.038),
                top_scale=(0.95, 0.95), bone="jaw", part=PART_TEETH, importance=2.2, smooth=False))
  m.merge(wedge(center=(0.40, 0.0, 0.525), size=(0.14, 0.19, 0.038),
                top_scale=(0.95, 0.95), bone="head", part=PART_TEETH, importance=2.2, smooth=False))

  # Forked slate tail fin (upper and lower sweep lobes).
  m.merge(slab((-0.44, 0.0, 0.56), (-0.70, 0.0, 0.79), w0=0.04, t0=0.12, w1=0.02, t1=0.06,
               up_hint=(0, 1, 0), bone="tail", part=PART_FIN, importance=1.2, smooth=True))
  m.merge(slab((-0.44, 0.0, 0.54), (-0.70, 0.0, 0.31), w0=0.04, t0=0.12, w1=0.02, t1=0.06,
               up_hint=(0, 1, 0), bone="tail", part=PART_FIN, importance=1.2, smooth=True))
  # Dorsal ridge fin & pectoral leaf fins.
  m.merge(slab((0.12, 0.0, 0.77), (-0.22, 0.0, 0.87), w0=0.03, t0=0.14, w1=0.02, t1=0.08,
               up_hint=(0, 1, 0), bone="mid", part=PART_FIN, importance=1.1, smooth=True))
  m.merge(slab((0.08, 0.13, 0.46), (-0.08, 0.32, 0.38), w0=0.09, t0=0.03, w1=0.05, t1=0.02,
               up_hint=(0, 0, 1), bone="fin_l", part=PART_FIN, importance=1.0, smooth=True))
  m.merge(slab((0.08, -0.13, 0.46), (-0.08, -0.32, 0.38), w0=0.09, t0=0.03, w1=0.05, t1=0.02,
               up_hint=(0, 0, 1), bone="fin_r", part=PART_FIN, importance=1.0, smooth=True))

  tags = [
      TagDef("eyes", "head", (0.36, 0.0, 0.64), (1.0, 0.0, 0.0)),
      TagDef("mouth", "head", (0.48, 0.0, 0.50), (1.0, 0.0, 0.0)),
      TagDef("core", "mid", (0.0, 0.0, 0.55), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the air-fish's stone scales, square teeth, and pale fins."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=4.5, octaves=3, seed=23)
    n2 = fbm3(P, scale=18.0, octaves=2, seed=59)

    # Sea-grey-green carved limestone with child-drawn bow-shaped chalk scales!
    rgb[:] = np.array([0.42, 0.50, 0.52]) + (n1[:, None] - 0.5) * 0.12
    # Lighter marble belly.
    belly = smoothstep(0.56, 0.36, P[:, 2])
    rgb = rgb * (1.0 - 0.30 * belly[:, None]) + np.array([0.66, 0.68, 0.66]) * (0.30 * belly[:, None])

    # Scales drawn as repeating scalloped bows across the flanks!
    is_bd = (part == PART_BODY)
    sx = P[:, 0] * 14.0
    sz = P[:, 2] * 14.0
    row_shift = np.floor(sz) * 0.5
    fx = (sx + row_shift) % 1.0 - 0.5
    fz = (sz % 1.0) - 0.5
    bow = np.abs(np.sqrt(fx * fx + (fz + 0.35) ** 2) - 0.45) < 0.075
    on_flank = is_bd & (P[:, 0] < 0.24) & (P[:, 0] > -0.35) & (np.abs(N[:, 1]) > 0.4) & bow
    rgb[on_flank] = np.array([0.78, 0.82, 0.80])

    # Round chalk eyes on both sides of head!
    d_eye = np.sqrt((P[:, 0] - 0.34) ** 2 + (P[:, 2] - 0.64) ** 2)
    on_eye = is_bd & (np.abs(N[:, 1]) > 0.35) & (d_eye < 0.055)
    on_pup = is_bd & (np.abs(N[:, 1]) > 0.35) & (d_eye < 0.022)
    rgb[on_eye] = np.array([0.92, 0.92, 0.86])
    shine[on_eye] = 16
    rgb[on_pup] = np.array([0.12, 0.16, 0.20])
    shine[on_pup] = 0

    # Fins: cooler blue-teal slate with chalk rim.
    is_fn = (part == PART_FIN)
    rgb[is_fn] = np.array([0.30, 0.42, 0.48]) + (n1[is_fn, None] - 0.5) * 0.10

    # Broad square white chalk teeth with dark gaps between them!
    is_th = (part == PART_TEETH)
    gap = np.sin((P[:, 1] * 95.0) + (P[:, 0] * 45.0)) > -0.35
    rgb[is_th] = np.where(gap[is_th, None], np.array([0.92, 0.91, 0.84]), np.array([0.16, 0.18, 0.22]))
    shine[is_th & gap] = 16

    rgb[part == PART_BODY] *= (1.0 - 0.22 * hidden[part == PART_BODY, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # 1. swim° (8f): sinuous air-swimming wave from head -> mid -> tail!
  swim_p = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    swim_p.append({
        "head": (0, 0, math.sin(ph) * 10.0),
        "head.pos": (0, math.sin(ph) * 0.03, math.cos(ph * 2) * 0.02),
        "mid": (0, 0, math.sin(ph - 1.1) * 24.0),
        "tail": (0, 0, math.sin(ph - 2.1) * 32.0),
        "jaw": (0, 6 + math.sin(ph) * 4, 0),
        "fin_l": (0, 0, math.sin(ph) * 18.0),
        "fin_r": (0, 0, -math.sin(ph) * 18.0),
    })

  # 2. dart (6f): fast arrow lunge forward with rapid tail lash!
  dart_p = sample_keyframes([
      (0.0, {"head": (0, 0, -16), "mid": (0, 0, 28), "tail": (0, 0, 34), "jaw": (0, 22, 0)}),
      (0.45, {"head.pos": (0.18, 0, 0), "head": (0, 0, 14), "mid": (0, 0, -28), "tail": (0, 0, -34), "jaw": (0, 34, 0)}),
      (1.0, {"head": (0, 0, 0), "mid": (0, 0, 0), "tail": (0, 0, 0), "jaw": (0, 6, 0)}),
  ], 6, loop=False)

  # 3. bite (6f): broad toothy smile yawns wide and clamps shut!
  bite_p = sample_keyframes([
      (0.0, {"head": (0, -8, 0), "jaw": (0, 16, 0)}),
      (0.4, {"head": (0, -14, 0), "jaw": (0, 52, 0), "mid": (0, 0, 18), "tail": (0, 0, 24)}),
      (0.68, {"head": (0, 8, 0), "jaw": (0, -2, 0), "mid": (0, 0, -14), "tail": (0, 0, -20)}),
      (1.0, {"head": (0, 0, 0), "jaw": (0, 6, 0)}),
  ], 6, loop=False)

  # 4. turn (6f) & 5. hit (5f)
  turn_p = sample_keyframes([
      (0.0, {"head": (0, 0, 0)}),
      (0.5, {"head": (18, 0, 24), "mid": (0, 0, 28), "tail": (0, 0, 30)}),
      (1.0, {"head": (0, 0, 0)}),
  ], 6, loop=False)
  hit_p = sample_keyframes([
      (0.0, {}),
      (0.4, {"head": (34, -18, -22), "jaw": (0, 30, 0), "mid": (0, 0, 24)}),
      (1.0, {}),
  ], 5, loop=False)

  # 6. float° (4f): peacefully asleep, drifting slightly belly-tilted!
  float_p = [{"head": (22 + math.sin(2 * math.pi * i / 4) * 5, 4, 0),
              "head.pos": (0, 0, math.sin(2 * math.pi * i / 4) * 0.05),
              "mid": (0, 0, math.sin(2 * math.pi * i / 4) * 8)} for i in range(4)]

  # 7. dead (6f): flips onto its side on the floor.
  dead_p = sample_keyframes([
      (0.0, {"head": (25, 0, 0)}),
      (0.5, {"head": (60, 0, 0), "ground_z": 0.0}),
      (1.0, {"head": (90, 0, 0), "jaw": (0, 24, 0), "ground_z": 0.0}),
  ], 6, loop=False)

  anims = [
      AnimDef("swim", swim_p, ticks=5, loop=True),
      AnimDef("dart", dart_p, ticks=4, loop=False, events=[2]),
      AnimDef("bite", bite_p, ticks=4, loop=False, events=[3]),
      AnimDef("turn", turn_p, ticks=5, loop=False),
      AnimDef("hit", hit_p, ticks=4, loop=False),
      AnimDef("float", float_p, ticks=12, loop=True),
      AnimDef("dead", dead_p, ticks=6, loop=False, events=[4]),
  ]

  return Figure("fish", m, sk, paint, anims, tags=tags, skin_size=128, radius=0.50, height=0.90)
