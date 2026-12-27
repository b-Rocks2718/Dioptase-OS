"""Sculpt and animate `tree`: a 6 m black-barked forearm trunk crowned with a five-fingered hand.

Bark grows in horizontal sleeve-like bands up a sturdy tapering forearm trunk, opening
into a broad wooden palm and five articulated branch fingers that reach down, grab,
clench into a fist, or wave warmly in answer to HELLO.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    loft_path, wedge, rod,
    sample_keyframes, add_breath, fbm3, smoothstep,
)

PART_TRUNK = 1
PART_PALM = 2
PART_FINGER = 3
PART_MOSS = 4


def build():
  """Construct the 6.0 m `tree` Wood creature Figure (~320 triangles)."""
  sk = Skeleton()
  sk.add("base", "root", (0.0, 0.0, 0.4))
  sk.add("mid", "base", (0.0, 0.0, 2.0))
  sk.add("wrist", "mid", (0.0, 0.0, 3.6))
  sk.add("palm", "wrist", (0.0, 0.0, 4.2))
  # Five articulated fingers (thumb + 4 fingers) fanning across y.
  f_specs = [
      ("f0", (0.14, 0.62, 4.15), (0.30, 1.05, 4.70), (0.40, 1.25, 5.25)),   # thumb
      ("f1", (0.04, 0.42, 4.55), (0.08, 0.64, 5.25), (0.10, 0.78, 5.90)),   # index
      ("f2", (0.00, 0.14, 4.62), (0.02, 0.18, 5.40), (0.04, 0.22, 6.12)),   # middle
      ("f3", (-0.02, -0.16, 4.58), (0.00, -0.26, 5.34), (0.02, -0.34, 6.02)), # ring
      ("f4", (-0.04, -0.44, 4.46), (-0.02, -0.70, 5.10), (0.00, -0.88, 5.68)), # pinky
  ]
  for fn, p0, p1, p2 in f_specs:
    sk.add(f"{fn}_u", "palm", p0)
    sk.add(f"{fn}_l", f"{fn}_u", p1)

  m = Mesh()

  # --- Forearm Trunk with Root Flare and Sleeve-Cuff Collar at the Wrist ---
  trunk_path = [(0, 0, 0.0), (0, 0, 0.55), (0, 0, 1.85), (0, 0, 3.20), (0, 0, 3.72), (0, 0, 4.05)]
  trunk_profs = [
      (0.95, 1.05, 8),
      (0.62, 0.68, 8),
      (0.50, 0.54, 8),
      (0.42, 0.46, 8),
      (0.48, 0.52, 8),  # rolled bark sleeve cuff at wrist!
      (0.36, 0.42, 8),
  ]
  t_bones = ["base", "base", "mid", [("mid", 0.5), ("wrist", 0.5)], "wrist", "wrist"]
  m.merge(loft_path(trunk_path, trunk_profs, up_hint=(1, 0, 0), ring_bones=t_bones,
                    part=PART_TRUNK, importance=1.2, smooth=True))

  # Broad flat wooden palm block on top of the wrist!
  m.merge(wedge(center=(0.0, 0.0, 4.26), size=(0.44, 1.18, 0.68),
                top_scale=(0.86, 1.08), bone="palm", part=PART_PALM, importance=1.8, smooth=True))

  # Five articulated tapered branch fingers!
  for fn, p0, p1, p2 in f_specs:
    r_base = 0.14 if fn != "f4" else 0.11
    m.merge(rod(p0, p1, r0=r_base, r1=r_base * 0.78, sides=5,
                bone=f"{fn}_u", part=PART_FINGER, importance=1.3, smooth=True))
    m.merge(rod(p1, p2, r0=r_base * 0.78, r1=r_base * 0.42, sides=5,
                bone=f"{fn}_l", part=PART_FINGER, importance=1.3, smooth=True))

  # Violet glowing moss tufts clinging to the root base and sleeve cuff!
  for ang in (20, 110, 210, 300):
    rad = math.radians(ang)
    m.merge(wedge(center=(math.cos(rad) * 0.65, math.sin(rad) * 0.65, 0.30),
                  size=(0.35, 0.35, 0.26), top_scale=(0.5, 0.5),
                  bone="base", part=PART_MOSS, importance=1.2, smooth=True))

  tags = [
      TagDef("eyes", "palm", (0.28, 0.0, 4.30), (1.0, 0.0, 0.0)),
      TagDef("hand_l", "palm", (0.35, 0.0, 4.85), (1.0, 0.0, 0.0)),
      TagDef("core", "mid", (0.0, 0.0, 2.2), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the hand-tree's furrowed bark trunk, mossed roots, and jointed wooden fingers."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=1.2, octaves=3, seed=47)
    n2 = fbm3(P, scale=4.5, octaves=2, seed=91)

    # Black wood bark in horizontal sleeve-like bands!
    band = np.sin(P[:, 2] * 7.5 + n1 * 2.5)
    stripe = smoothstep(-0.2, 0.35, band)
    bark_dark = np.array([0.18, 0.17, 0.22])
    bark_pale = np.array([0.36, 0.33, 0.40])
    rgb[:] = bark_dark * (1.0 - stripe[:, None]) + bark_pale * stripe[:, None] + (n2[:, None] - 0.5) * 0.07

    # Palm & fingers slightly paler silver-charcoal wood with subtle violet moss seams.
    is_hand = (part == PART_PALM) | (part == PART_FINGER)
    rgb[is_hand] = rgb[is_hand] * 0.7 + np.array([0.14, 0.13, 0.17])
    # Pale chalky bark-band ring at the wrist sleeve cuff!
    cuff = (part == PART_TRUNK) & (P[:, 2] > 3.55) & (P[:, 2] < 3.88)
    rgb[cuff] = np.array([0.52, 0.48, 0.58])

    # Luminous violet Wood moss!
    is_ms = (part == PART_MOSS)
    rgb[is_ms] = np.array([0.52, 0.32, 0.78]) + (n2[is_ms, None] - 0.5) * 0.12
    shine[is_ms] = 20

    rgb[~is_ms] *= (1.0 - 0.26 * hidden[~is_ms, None])
    return np.clip(rgb, 0.0, 1.0), shine

  def fingers_curl(deg_u, deg_l):
    """Curl all five tree-hand fingers to upper/lower joint angles `deg_u` and `deg_l`."""
    d = {}
    for k in range(5):
      sgn = 1.0
      d[f"f{k}_u"] = (0, sgn * deg_u, 0)
      d[f"f{k}_l"] = (0, sgn * deg_l, 0)
    d["f0_u"] = (-deg_u * 0.5, deg_u * 0.6, -deg_u * 0.6)
    d["f0_l"] = (-deg_l * 0.4, deg_l * 0.5, -deg_l * 0.4)
    return d

  def mp(*ds):
    """Merge multiple pose dictionaries into one combined keyframe."""
    out = {}
    for d in ds:
      out.update(d)
    return out

  still_p = [mp(fingers_curl(8, 10))]
  sway_p = [mp({"mid": (math.sin(2 * math.pi * i / 6) * 8, math.cos(2 * math.pi * i / 6) * 5, 0),
                "wrist": (math.sin(2 * math.pi * i / 6 - 0.7) * 10, 0, 0)},
               fingers_curl(12 + math.sin(2 * math.pi * i / 6) * 6, 14)) for i in range(6)]
  # Reach (1 s telegraph = 8f @ 8t): trunk bends slowly down toward the player, fingers spread wide!
  reach_p = sample_keyframes([
      (0.0, mp(fingers_curl(8, 10))),
      (0.5, mp({"mid": (0, 28, 0), "wrist": (0, 26, 0), "palm": (0, 14, 0)}, fingers_curl(-10, -8))),
      (1.0, mp({"mid": (0, 52, 0), "wrist": (0, 44, 0), "palm": (0, 18, 0)}, fingers_curl(-16, -12))),
  ], 8, loop=False)
  grab_p = sample_keyframes([
      (0.0, reach_p[-1]),
      (0.5, mp({"mid": (0, 54, 0), "wrist": (0, 46, 0)}, fingers_curl(62, 68)), "snap"),
      (1.0, mp({"mid": (0, 44, 0), "wrist": (0, 34, 0)}, fingers_curl(78, 82))),
  ], 6, loop=False)
  lift_p = [mp({"mid": (0, 10 + math.sin(2 * math.pi * i / 4) * 5, 0),
                "wrist": (0, 12, 0)}, fingers_curl(76, 80)) for i in range(4)]
  throw_p = sample_keyframes([
      (0.0, mp({"mid": (0, -24, 0), "wrist": (0, -18, 0)}, fingers_curl(72, 76))),
      (0.45, mp({"mid": (0, 36, 0), "wrist": (0, 34, 0)}, fingers_curl(-14, -12)), "snap"),
      (1.0, mp(fingers_curl(8, 10))),
  ], 6, loop=False)
  shut_p = [mp({"mid": (0, 4, 0)}, fingers_curl(82, 86)) for _ in range(4)]
  # Wave° (8f): friendly waving hand in response to HELLO!
  wave_p = [mp({"mid": (math.sin(2 * math.pi * i / 8) * 14, 0, 0),
                "wrist": (math.sin(2 * math.pi * i / 8 - 0.5) * 26, 0, 0),
                "palm": (math.sin(2 * math.pi * i / 8 - 0.8) * 14, 0, 0)},
               fingers_curl(-6, -4)) for i in range(8)]
  hit_p = sample_keyframes([(0.0, {}), (0.4, mp({"mid": (14, -22, 0), "wrist": (16, -18, 0)}, fingers_curl(-16, -12))), (1.0, {})], 5)
  die_p = sample_keyframes([
      (0.0, mp(fingers_curl(12, 14))),
      (0.5, mp({"mid": (0, 32, 0), "wrist": (0, 28, 0), "scale": (0.95, 0.95, 0.72)}, fingers_curl(58, 64))),
      (1.0, mp({"mid": (0, 62, 0), "wrist": (0, 42, 0), "scale": (0.85, 0.85, 0.42)}, fingers_curl(84, 88))),
  ], 7, loop=False)

  anims = [
      AnimDef("still", still_p, ticks=30, loop=True),
      AnimDef("sway", sway_p, ticks=10, loop=True),
      AnimDef("reach", reach_p, ticks=8, loop=False, events=[0, 7]),
      AnimDef("grab", grab_p, ticks=5, loop=False, events=[2]),
      AnimDef("lift", lift_p, ticks=10, loop=True),
      AnimDef("throw", throw_p, ticks=5, loop=False, events=[2]),
      AnimDef("shut", shut_p, ticks=12, loop=True),
      AnimDef("wave", wave_p, ticks=6, loop=True),
      AnimDef("hit", hit_p, ticks=4, loop=False),
      AnimDef("die_back", die_p, ticks=7, loop=False, events=[5]),
  ]

  return Figure("tree", m, sk, paint, anims, tags=tags, skin_size=128, radius=1.10, height=6.10)
