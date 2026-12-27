"""Sculpt and animate `answerer`: a stiff robed choir figure of the Order.

Indigo robe stiff as slate with gold-embroidered sign hems, pointed hood framing an
empty dark slate where a face should be, and two glowing hands of pale dust and light
(tag `hand`) that write U/D/L/R strokes across the air before casting.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, loft_path, slab, wedge, stone, rod,
    sample_keyframes, add_breath, fbm3, smoothstep,
)

PART_ROBE = 1
PART_HEM = 2
PART_HOOD = 3
PART_SLATE = 4
PART_HAND = 5


def build():
  """Construct the 2.0 m `answerer` Figure (~310 triangles)."""
  sk = Skeleton()
  sk.add("hem", "root", (0.0, 0.0, 0.10))
  sk.add("waist", "hem", (0.0, 0.0, 0.85))
  sk.add("chest", "waist", (0.0, 0.0, 1.38))
  sk.add("hood", "chest", (0.0, 0.0, 1.68))
  sk.add("sleeve_r", "chest", (0.02, -0.32, 1.44))
  sk.add("hand_r", "sleeve_r", (0.34, -0.30, 1.24))
  sk.add("sleeve_l", "chest", (0.02, 0.32, 1.44))
  sk.add("hand_l", "sleeve_l", (0.34, 0.30, 1.24))

  m = Mesh()

  # --- Stiff Sculpted Indigo Robe (faceted octagonal cathedral silhouette) ---
  robe_prof = [
      (0.46, 0.02),
      (0.42, 0.22),
      (0.34, 0.62),
      (0.28, 1.00),
      (0.35, 1.36),
      (0.38, 1.54),
      (0.22, 1.66),
  ]
  robe_bones = [
      "hem",
      [("hem", 0.7), ("waist", 0.3)],
      [("hem", 0.3), ("waist", 0.7)],
      "waist",
      "chest",
      "chest",
      "chest",
  ]
  robe = revolve(robe_prof, sides=8, ring_bones=robe_bones,
                 part=PART_ROBE, importance=1.2, smooth=False)
  # Subtle stiff cloth pleat flutes around the skirt.
  robe.deform(lambda p, _: (
      p[0] * (1.0 + 0.06 * math.cos(4.0 * math.atan2(p[1], p[0])) * (1.0 - smoothstep(0.6, 1.4, p[2]))),
      p[1] * (1.0 + 0.06 * math.cos(4.0 * math.atan2(p[1], p[0])) * (1.0 - smoothstep(0.6, 1.4, p[2]))),
      p[2],
  ))
  m.merge(robe)

  # Gold-embroidered hem & vertical stole sash!
  m.merge(revolve([(0.475, 0.03), (0.450, 0.18)], sides=8, cap_start=False, cap_end=False,
                  bone="hem", part=PART_HEM, importance=1.8, smooth=False))
  m.merge(slab((0.32, 0.0, 1.50), (0.44, 0.0, 0.14), w0=0.14, t0=0.05, w1=0.18, t1=0.05,
               up_hint=(0, 1, 0), bone="waist",
               part=PART_HEM, importance=1.8, smooth=True))

  # --- Pointed Stiff Hood framing an Empty Dark Slate Face ---
  hood_path = [
      (-0.02, 0.0, 1.62),
      (-0.03, 0.0, 1.82),
      (-0.08, 0.0, 1.98),
      (-0.19, 0.0, 2.04),
  ]
  hood_profs = [
      (0.24, 0.24, 7),
      (0.23, 0.24, 7),
      (0.14, 0.16, 7),
      (0.02, 0.03, 7),
  ]
  m.merge(loft_path(hood_path, hood_profs, up_hint=(1, 0, 0), bone="hood",
                    part=PART_HOOD, importance=1.4, smooth=False))
  # Flat empty dark slate recessed inside the front of the hood (no eyes, no mouth!).
  m.merge(slab((0.17, 0.0, 1.65), (0.15, 0.0, 1.91), w0=0.20, t0=0.04, w1=0.17, t1=0.04,
               up_hint=(0, 1, 0), bone="hood", part=PART_SLATE, importance=2.4, smooth=False))

  # --- Wide Bell Sleeves & Floating Glowing Hands of Dust and Light ---
  for side, sgn in (("r", -1.0), ("l", 1.0)):
    b_sl = f"sleeve_{side}"
    b_hd = f"hand_{side}"
    s_path = [
        (0.02, sgn * 0.30, 1.46),
        (0.14, sgn * 0.34, 1.32),
        (0.26, sgn * 0.32, 1.24),
    ]
    s_profs = [(0.13, 0.15, 6), (0.14, 0.17, 6), (0.12, 0.19, 6)]
    m.merge(loft_path(s_path, s_profs, up_hint=(0, 0, 1), bone=b_sl,
                      part=PART_ROBE, importance=1.0, smooth=False))
    # Sculpted glowing hand emerging slightly free from the dark sleeve cuff!
    m.merge(wedge(center=(0.38, sgn * 0.30, 1.24), size=(0.15, 0.06, 0.11),
                  top_scale=(0.82, 0.78), bone=b_hd, part=PART_HAND, importance=2.4, smooth=True))
    # Pointing index/writing finger ridge!
    m.merge(rod((0.43, sgn * 0.30, 1.26), (0.54, sgn * 0.29, 1.27), r0=0.020, r1=0.008,
                sides=4, bone=b_hd, part=PART_HAND, importance=2.0, smooth=True))

  tags = [
      TagDef("eyes", "hood", (0.20, 0.0, 1.80), (1.0, 0.0, 0.0)),
      TagDef("hand", "hand_r", (0.54, -0.29, 1.27), (1.0, 0.0, 0.0)),
      TagDef("hand_r", "hand_r", (0.54, -0.29, 1.27), (1.0, 0.0, 0.0)),
      TagDef("hand_l", "hand_l", (0.54, 0.29, 1.27), (1.0, 0.0, 0.0)),
      TagDef("core", "chest", (0.0, 0.0, 1.35), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the Answerer's indigo robe, stone hands, and slate mask."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=4.5, octaves=3, seed=61)
    n2 = fbm3(P, scale=18.0, octaves=2, seed=97)

    # Stiff aged indigo cloth (rich deep blue-violet, middle value so lights paint it).
    weave = np.sin(P[:, 2] * 90.0) * 0.02
    rgb[:] = np.array([0.23, 0.24, 0.44]) + (n1[:, None] - 0.5) * 0.10 + weave[:, None]
    rgb[part == PART_HOOD] = np.array([0.20, 0.21, 0.39]) + (n1[part == PART_HOOD, None] - 0.5) * 0.09

    # Gold-embroidered sign-motif hem & stole!
    is_hm = (part == PART_HEM)
    # Angular sign-like embroidered squares/hooks along the hem!
    ang = np.arctan2(P[:, 1], P[:, 0])
    pat = ((np.sin(ang * 12.0) > 0.1) & (np.abs(P[:, 2] - 0.11) < 0.045)) | (np.abs(P[:, 2] - 0.16) < 0.015)
    stole_pat = (P[:, 2] > 0.20) & ((np.sin(P[:, 2] * 34.0) > 0.15) | (np.abs(P[:, 1]) > 0.052))
    gold_mask = is_hm & (pat | stole_pat)
    rgb[is_hm] = np.array([0.18, 0.19, 0.36])
    rgb[gold_mask] = np.array([0.84, 0.68, 0.24])
    shine[gold_mask] = 16

    # Empty dark slate face inside the hood (faint pale chalk rim around its edge).
    is_sl = (part == PART_SLATE)
    rgb[is_sl] = np.array([0.16, 0.18, 0.23]) + (n2[is_sl, None] - 0.5) * 0.05
    rim = is_sl & ((np.abs(P[:, 1]) > 0.072) | (P[:, 2] > 1.88))
    rgb[rim] = np.array([0.52, 0.52, 0.56])

    # Luminous hands of dust and pale gold-white light!
    is_hn = (part == PART_HAND)
    rgb[is_hn] = np.array([0.82, 0.78, 0.62]) + (n2[is_hn, None] - 0.5) * 0.08
    shine[is_hn] = 24

    non_glow = ~(is_hn | gold_mask)
    rgb[non_glow] *= (1.0 - 0.28 * hidden[non_glow, None])
    return np.clip(rgb, 0.0, 1.0), shine

  def pb(**kw):
    """Build a grounded pose dictionary for the Answerer."""
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  # 1. stand° (6f) & 2. drift° (6f): glides silently above the stone floor!
  stand_p = add_breath([pb(sleeve_r=(0, 6, 0), sleeve_l=(0, 6, 0)) for _ in range(6)],
                       {"chest": (0, 2, 0), "hand_r.pos": (0, 0, 0.025), "hand_l.pos": (0, 0, -0.025)})
  drift_p = []
  for i in range(6):
    ph = 2.0 * math.pi * i / 6.0
    drift_p.append({
        "root_pos": (0.0, 0.0, 0.06 + math.sin(ph) * 0.04),
        "hem": (0, -8, 0), "waist": (0, 12, 0), "chest": (0, 6, 0),
        "sleeve_r": (0, -14 + math.sin(ph) * 6, -8), "sleeve_l": (0, -14 - math.sin(ph) * 6, 8),
    })

  # 3-6. write_u, write_d, write_l, write_r (each 4 poses @ 6t = 0.4 s, dramatic unmistakable strokes!).
  def stroke_poses(p0, p1):
    out = []
    for i in range(4):
      u = i / 3.0
      dx = p0[0] + (p1[0] - p0[0]) * u
      dy = p0[1] + (p1[1] - p0[1]) * u
      dz = p0[2] + (p1[2] - p0[2]) * u
      out.append(pb(
          chest=(0, -4, dy * 40.0),
          hood=(0, -dz * 26.0, dy * 30.0),
          sleeve_r=(0, -32 - dz * 65.0, 12 + dy * 55.0),
          **{"hand_r.pos": (dx, dy, dz)},
          sleeve_l=(0, 8, 12),
      ))
    return out

  wu = stroke_poses((0.18, 0.14, -0.22), (0.18, 0.14, 0.36))
  wd = stroke_poses((0.18, 0.14, 0.36), (0.18, 0.14, -0.22))
  wl = stroke_poses((0.18, -0.18, 0.12), (0.18, 0.46, 0.12))
  wr = stroke_poses((0.18, 0.46, 0.12), (0.18, -0.18, 0.12))

  # 7. cast (6f): both luminous hands thrust forward launching the completed sign!
  cast_p = sample_keyframes([
      (0.0, pb(chest=(0, -10, 0), sleeve_r=(0, -30, 12), sleeve_l=(0, -30, -12))),
      (0.45, pb(chest=(0, 14, 0), hood=(0, -8, 0),
                sleeve_r=(0, -56, 22), sleeve_l=(0, -56, -22),
                **{"hand_r.pos": (0.28, 0.12, 0.10), "hand_l.pos": (0.28, -0.12, 0.10)}), "snap"),
      (1.0, pb()),
  ], 6, loop=False)

  # 8. mute° (6f): bound by CLOSE — both hands clasped over where a mouth would be, trembling!
  mute_p = []
  for i in range(6):
    s = 1.0 if i % 2 == 0 else -1.0
    mute_p.append(pb(
        chest=(0, 12, s * 3), hood=(s * 5, 18, 0),
        sleeve_r=(-24, -68, 42), sleeve_l=(24, -68, -42),
        **{"hand_r.pos": (-0.08, 0.22, 0.24), "hand_l.pos": (-0.08, -0.22, 0.24)},
    ))

  # 9. hit (5f)
  hit_p = sample_keyframes([
      (0.0, pb()),
      (0.4, pb(waist=(-12, -16, -18), chest=(-10, -14, -14), hood=(14, -18, 18),
               sleeve_r=(20, -36, -34), sleeve_l=(-20, -36, 34))),
      (1.0, pb()),
  ], 5, loop=False)

  # 10. kneel° (4f) & 11. pray° (6f)
  kneel_p = add_breath([pb(scale=(1.08, 1.08, 0.72), chest=(0, 14, 0), hood=(0, 18, 0),
                           sleeve_r=(0, -18, 22), sleeve_l=(0, -18, -22)) for _ in range(4)],
                       {"chest": (0, 2, 0)})
  pray_p = add_breath([pb(scale=(1.08, 1.08, 0.72), chest=(0, -8, 0), hood=(0, -16, 0),
                          sleeve_r=(0, -78, 18), sleeve_l=(0, -78, -18),
                          **{"hand_r.pos": (0.10, 0.10, 0.16), "hand_l.pos": (0.10, -0.10, 0.16)}) for _ in range(6)],
                      {"chest": (0, 3, 0)})

  # 12. fall (7f): the stiff robe sinks straight down into an empty crumpled heap!
  fall_p = sample_keyframes([
      (0.0, pb(scale=(1.0, 1.0, 1.0))),
      (0.45, pb(scale=(1.18, 1.18, 0.56), chest=(12, 26, 0), hood=(16, 32, 0),
                sleeve_r=(0, 24, -22), sleeve_l=(0, 24, 22))),
      (1.0, pb(scale=(1.42, 1.38, 0.16), chest=(18, 42, 0), hood=(22, 48, 0),
               sleeve_r=(0, 42, -36), sleeve_l=(0, 42, 36))),
  ], 7, loop=False)

  anims = [
      AnimDef("stand", stand_p, ticks=10, loop=True),
      AnimDef("drift", drift_p, ticks=8, loop=True),
      AnimDef("write_u", wu, ticks=6, loop=False, events=[2]),
      AnimDef("write_d", wd, ticks=6, loop=False, events=[2]),
      AnimDef("write_l", wl, ticks=6, loop=False, events=[2]),
      AnimDef("write_r", wr, ticks=6, loop=False, events=[2]),
      AnimDef("cast", cast_p, ticks=5, loop=False, events=[2]),
      AnimDef("mute", mute_p, ticks=8, loop=True),
      AnimDef("hit", hit_p, ticks=4, loop=False),
      AnimDef("kneel", kneel_p, ticks=12, loop=True),
      AnimDef("pray", pray_p, ticks=10, loop=True),
      AnimDef("fall", fall_p, ticks=6, loop=False, events=[5]),
  ]

  return Figure(
      name="answerer",
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=128,
      radius=0.45,
      height=2.04,
  )
