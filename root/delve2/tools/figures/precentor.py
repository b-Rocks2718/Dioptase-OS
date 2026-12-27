"""Sculpt and animate `precentor`: the 4.5 m last choir-leader boss of the Halls.

Layered cathedral robes of indigo and gold, an empty-slate hooded head framed by a
radiant halo of eight floating dark slates (breaking away in four stages), two primary
luminous writing arms, and two extra arms folded on its back that sweep open for the
second half of the fight.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, loft_path, slab, wedge, rod,
    sample_keyframes, add_breath, fbm3, smoothstep,
)

PART_ROBE = 1
PART_MANTLE = 2
PART_GOLD = 3
PART_SLATE_FACE = 4
PART_HALO = 5
PART_HAND = 6


def build():
  """Construct the 4.5 m `precentor` Halls boss Figure (~680 triangles, <= 180 frames)."""
  sk = Skeleton()
  sk.add("hem", "root", (0.0, 0.0, 0.20))
  sk.add("waist", "hem", (0.0, 0.0, 1.75))
  sk.add("chest", "waist", (0.0, 0.0, 2.95))
  sk.add("hood", "chest", (0.0, 0.0, 3.65))
  # Primary arms (right & left).
  sk.add("arm_r", "chest", (0.10, -0.78, 3.18))
  sk.add("hand_r", "arm_r", (0.78, -0.82, 2.75))
  sk.add("arm_l", "chest", (0.10, 0.78, 3.18))
  sk.add("hand_l", "arm_l", (0.78, 0.82, 2.75))
  # Secondary arms folded on the back that unfold in phase 2!
  sk.add("arm_r2", "chest", (-0.34, -0.58, 3.32))
  sk.add("hand_r2", "arm_r2", (-0.52, -0.68, 2.60))
  sk.add("arm_l2", "chest", (-0.34, 0.58, 3.32))
  sk.add("hand_l2", "arm_l2", (-0.52, 0.68, 2.60))
  # Four paired halo bones (8 slates total: pair 0..3 break in four steps!).
  for pair in range(4):
    sk.add(f"halo_{pair}", "hood", (-0.28, 0.0, 3.92))

  m = Mesh()

  # --- Layered Choir Robe over Robe (towering 4.5 m presence) ---
  outer_prof = [
      (1.18, 0.04), (1.06, 0.65), (0.86, 1.55), (0.74, 2.35),
      (0.88, 3.05), (0.94, 3.45), (0.50, 3.70),
  ]
  outer_bones = [
      "hem", [("hem", 0.7), ("waist", 0.3)], [("hem", 0.3), ("waist", 0.7)],
      "waist", "chest", "chest", "chest",
  ]
  m.merge(revolve(outer_prof, sides=10, ring_bones=outer_bones,
                  part=PART_ROBE, importance=1.1, smooth=True))

  # Layered ceremonial shoulder mantle / cope over the robe!
  mantle_prof = [
      (1.06, 2.15), (1.04, 2.75), (1.02, 3.25), (0.96, 3.54), (0.54, 3.74),
  ]
  m.merge(revolve(mantle_prof, sides=10, cap_start=False, cap_end=True,
                  bone="chest", part=PART_MANTLE, importance=1.2, smooth=True))

  # Gold borders along hem, mantle rim, and twin front stoles.
  m.merge(revolve([(1.21, 0.05), (1.14, 0.34)], sides=10, cap_start=False, cap_end=False,
                  bone="hem", part=PART_GOLD, importance=1.6, smooth=True))
  m.merge(revolve([(1.09, 2.12), (1.08, 2.28)], sides=10, cap_start=False, cap_end=False,
                  bone="chest", part=PART_GOLD, importance=1.5, smooth=True))
  for sy in (-0.24, 0.24):
    m.merge(slab((0.78, sy, 3.35), (1.08, sy * 1.15, 0.32), w0=0.22, t0=0.08, w1=0.28, t1=0.08,
                 up_hint=(0, 1, 0), bone="waist",
                 part=PART_GOLD, importance=1.6, smooth=True))

  # --- Towering Mitre-like Hood & Empty Dark Slate Face ---
  hood_path = [
      (-0.04, 0.0, 3.60), (-0.06, 0.0, 4.02), (-0.14, 0.0, 4.38), (-0.30, 0.0, 4.56),
  ]
  hood_profs = [(0.52, 0.52, 8), (0.48, 0.50, 8), (0.28, 0.32, 8), (0.04, 0.05, 8)]
  m.merge(loft_path(hood_path, hood_profs, up_hint=(1, 0, 0), bone="hood",
                    part=PART_MANTLE, importance=1.4, smooth=True))
  m.merge(slab((0.38, 0.0, 3.66), (0.34, 0.0, 4.24), w0=0.44, t0=0.08, w1=0.38, t1=0.08,
               up_hint=(0, 1, 0), bone="hood", part=PART_SLATE_FACE, importance=2.5, smooth=True))

  # --- Eight Slates in a Radiant Ring Behind the Head (4 symmetric pairs) ---
  halo_r = 1.28
  angles_deg = [-78, -56, -34, -12, 12, 34, 56, 78]  # mirrored pairs (0,7), (1,6), (2,5), (3,4)
  pair_map = [0, 1, 2, 3, 3, 2, 1, 0]
  for idx, deg in enumerate(angles_deg):
    rad = math.radians(deg)
    dy = math.sin(rad)
    dz = math.cos(rad)
    p0 = (-0.28, dy * (halo_r - 0.38), 3.92 + dz * (halo_r - 0.38))
    p1 = (-0.28, dy * (halo_r + 0.38), 3.92 + dz * (halo_r + 0.38))
    m.merge(slab(p0, p1, w0=0.28, t0=0.08, w1=0.36, t1=0.07,
                 up_hint=(1, 0, 0), bone=f"halo_{pair_map[idx]}",
                 part=PART_HALO, importance=1.6, smooth=True))

  # --- Primary Sleeves & Luminous Hands ---
  for side, sgn in (("r", -1.0), ("l", 1.0)):
    b_ar = f"arm_{side}"
    b_hd = f"hand_{side}"
    m.merge(loft_path([
        (0.10, sgn * 0.78, 3.20),
        (0.38, sgn * 0.88, 2.94),
        (0.68, sgn * 0.84, 2.76),
    ], [(0.28, 0.34, 6), (0.30, 0.42, 6), (0.26, 0.48, 6)],
        up_hint=(0, 0, 1), bone=b_ar, part=PART_ROBE, importance=1.0, smooth=True))
    m.merge(wedge(center=(0.88, sgn * 0.82, 2.75), size=(0.34, 0.14, 0.26),
                  top_scale=(0.82, 0.78), bone=b_hd, part=PART_HAND, importance=2.2, smooth=True))
    m.merge(rod((1.00, sgn * 0.82, 2.80), (1.26, sgn * 0.80, 2.82), r0=0.045, r1=0.018,
                sides=4, bone=b_hd, part=PART_HAND, importance=1.8, smooth=True))

  # --- Secondary Back Arms (folded tightly on back in phase 1, unfurled wide in phase 2!) ---
  for side, sgn in (("r2", -1.0), ("l2", 1.0)):
    b_ar = f"arm_{side}"
    b_hd = f"hand_{side}"
    m.merge(loft_path([
        (-0.34, sgn * 0.58, 3.32),
        (-0.48, sgn * 0.68, 2.92),
        (-0.54, sgn * 0.68, 2.58),
    ], [(0.22, 0.26, 6), (0.24, 0.32, 6), (0.20, 0.34, 6)],
        up_hint=(0, 0, 1), bone=b_ar, part=PART_MANTLE, importance=0.9, smooth=True))
    m.merge(wedge(center=(-0.54, sgn * 0.68, 2.38), size=(0.24, 0.14, 0.30),
                  top_scale=(0.82, 0.80), bone=b_hd, part=PART_HAND, importance=1.8, smooth=True))

  tags = [
      TagDef("eyes", "hood", (0.44, 0.0, 3.96), (1.0, 0.0, 0.0)),
      TagDef("hand_r", "hand_r", (1.26, -0.80, 2.82), (1.0, 0.0, 0.0)),
      TagDef("hand_l", "hand_l", (1.26, 0.80, 2.82), (1.0, 0.0, 0.0)),
      TagDef("hand_r2", "hand_r2", (-0.54, -0.68, 2.25), (1.0, 0.0, 0.0)),
      TagDef("hand_l2", "hand_l2", (-0.54, 0.68, 2.25), (1.0, 0.0, 0.0)),
      TagDef("core", "chest", (0.0, 0.0, 3.00), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the Precentor's indigo vestment, stone slates, and luminous hands."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=1.8, octaves=3, seed=71)
    n2 = fbm3(P, scale=8.0, octaves=2, seed=113)

    rgb[:] = np.array([0.21, 0.22, 0.44]) + (n1[:, None] - 0.5) * 0.10
    rgb[part == PART_MANTLE] = np.array([0.28, 0.22, 0.46]) + (n1[part == PART_MANTLE, None] - 0.5) * 0.10

    is_gd = (part == PART_GOLD)
    rgb[is_gd] = np.array([0.86, 0.70, 0.24]) + (n2[is_gd, None] - 0.5) * 0.10
    shine[is_gd] = 16

    is_sf = (part == PART_SLATE_FACE)
    rgb[is_sf] = np.array([0.14, 0.16, 0.22]) + (n2[is_sf, None] - 0.5) * 0.05

    # Eight choir slates: dark blue-black slate with glowing gold sign marks etched on front!
    is_hl = (part == PART_HALO)
    rgb[is_hl] = np.array([0.20, 0.22, 0.29]) + (n2[is_hl, None] - 0.5) * 0.08
    etch = is_hl & (N[:, 0] > 0.4) & (np.sin(P[:, 1] * 18.0) * np.sin(P[:, 2] * 18.0) > 0.35)
    rgb[etch] = np.array([0.88, 0.74, 0.28])
    shine[etch] = 20

    is_hn = (part == PART_HAND)
    rgb[is_hn] = np.array([0.84, 0.80, 0.62]) + (n2[is_hn, None] - 0.5) * 0.08
    shine[is_hn] = 24

    non_glow = ~(is_gd | is_hn | etch)
    rgb[non_glow] *= (1.0 - 0.26 * hidden[non_glow, None])
    return np.clip(rgb, 0.0, 1.0), shine

  def pb(**kw):
    """Build a grounded pose dictionary for the Precentor."""
    d = {"ground_z": 0.0}
    d.update(kw)
    return d

  # Secondary arms open pose (spread wide so all four luminous hands read from front!).
  arms2_open = {
      "arm_r2": (36, -112, -52), "hand_r2.pos": (0.95, -0.92, 0.72),
      "arm_l2": (-36, -112, 52), "hand_l2.pos": (0.95, 0.92, 0.72),
  }

  def merge_p(*ds):
    """Merge multiple pose dictionaries into one combined keyframe."""
    out = {}
    for d in ds:
      out.update(d)
    return out

  stand_p = add_breath([pb() for _ in range(4)], {"chest": (0, 2, 0), "hand_r.pos": (0, 0, 0.06)})
  glide_p = [{"root_pos": (0, 0, 0.14 + math.sin(2 * math.pi * i / 6) * 0.08),
              "hem": (0, -8, 0), "waist": (0, 12, 0),
              "arm_r": (0, -14, -12), "arm_l": (0, -14, 12)} for i in range(6)]

  def write_side(arm_k, hand_k, p0, p1, extra=None):
    """Generate a 4-frame writing sweep interpolating one arm and hand from p0 to p1."""
    out = []
    for i in range(4):
      u = i / 3.0
      dx = p0[0] + (p1[0] - p0[0]) * u
      dy = p0[1] + (p1[1] - p0[1]) * u
      dz = p0[2] + (p1[2] - p0[2]) * u
      d = pb(chest=(0, -4, dy * 16.0), **{arm_k: (0, -34 - dz * 36.0, dy * 32.0), f"{hand_k}.pos": (dx, dy, dz)})
      if extra:
        d = merge_p(d, extra)
      out.append(d)
    return out

  wru = write_side("arm_r", "hand_r", (0.35, 0.2, -0.45), (0.35, 0.2, 0.75))
  wrd = write_side("arm_r", "hand_r", (0.35, 0.2, 0.75), (0.35, 0.2, -0.45))
  wrl = write_side("arm_r", "hand_r", (0.35, -0.45, 0.20), (0.35, 0.85, 0.20))
  wrr = write_side("arm_r", "hand_r", (0.35, 0.85, 0.20), (0.35, -0.45, 0.20))

  wlu = write_side("arm_l", "hand_l", (0.35, -0.2, -0.45), (0.35, -0.2, 0.75))
  wld = write_side("arm_l", "hand_l", (0.35, -0.2, 0.75), (0.35, -0.2, -0.45))
  wll = write_side("arm_l", "hand_l", (0.35, -0.85, 0.20), (0.35, 0.45, 0.20))
  wlr = write_side("arm_l", "hand_l", (0.35, 0.45, 0.20), (0.35, -0.85, 0.20))

  # Phase-2 dual back-arms writing flourish!
  w_back = [merge_p(pb(chest=(0, -6, 0)), arms2_open, {
      "arm_r2": (24, -108 - math.sin(2 * math.pi * i / 6) * 24, -42),
      "arm_l2": (-24, -108 + math.sin(2 * math.pi * i / 6) * 24, 42),
  }) for i in range(6)]

  cast_p = sample_keyframes([
      (0.0, pb(chest=(0, -10, 0), arm_r=(0, -28, 12), arm_l=(0, -28, -12))),
      (0.45, merge_p(pb(chest=(0, 14, 0), arm_r=(0, -56, 22), arm_l=(0, -56, -22),
                        **{"hand_r.pos": (0.60, 0.25, 0.25), "hand_l.pos": (0.60, -0.25, 0.25)}), arms2_open), "snap"),
      (1.0, pb()),
  ], 6, loop=False)

  conduct_p = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    conduct_p.append(merge_p(pb(
        chest=(0, -4 + math.sin(ph) * 4, math.cos(ph) * 6),
        arm_r=(0, -48 + math.sin(ph) * 24, math.cos(ph) * 28),
        arm_l=(0, -48 - math.sin(ph) * 24, -math.cos(ph) * 28),
    ), arms2_open))

  mute_p = [pb(chest=(0, 12, (1 if i % 2 == 0 else -1) * 3), hood=(0, 18, 0),
               arm_r=(-22, -68, 44), arm_l=(22, -68, -44),
               **{"hand_r.pos": (-0.20, 0.45, 0.55), "hand_l.pos": (-0.20, -0.45, 0.55)}) for i in range(4)]

  # Halo slates breaking away in four steps (dropping down and tilting out!).
  def make_break(step_n):
    broken = {}
    for k in range(step_n):
      broken[f"halo_{k}.pos"] = (-0.4, 0.0, -3.5)
      broken[f"halo_{k}"] = (0, 68, 0)
    mid = dict(broken)
    mid[f"halo_{step_n - 1}.pos"] = (-0.25, 0.0, -1.4)
    mid[f"halo_{step_n - 1}"] = (0, 32, 0)
    prev = {k: v for k, v in broken.items() if not k.startswith(f"halo_{step_n - 1}")}
    return sample_keyframes([
        (0.0, merge_p(pb(chest=(0, -10, 0)), prev)),
        (0.5, merge_p(pb(chest=(0, -16, 0), hood=(0, -14, 0)), mid)),
        (1.0, merge_p(pb(), broken)),
    ], 5, loop=False)

  arms_open_p = sample_keyframes([
      (0.0, pb(chest=(0, 6, 0))),
      (0.4, pb(chest=(0, -6, 0), arm_r2=(12, -54, -20), arm_l2=(-12, -54, 20))),
      (0.75, merge_p(pb(chest=(0, -14, 0), hood=(0, -10, 0), arm_r=(0, -24, -24), arm_l=(0, -24, 24)), arms2_open)),
      (1.0, merge_p(pb(), arms2_open)),
  ], 7, loop=False)

  hit_p = sample_keyframes([
      (0.0, pb()),
      (0.4, pb(waist=(-10, -14, -14), chest=(-8, -12, -12), hood=(12, -16, 14))),
      (1.0, pb()),
  ], 5, loop=False)

  kneel_p = sample_keyframes([
      (0.0, pb()),
      (0.5, pb(scale=(1.08, 1.08, 0.72), chest=(0, 14, 0), hood=(0, 18, 0))),
      (1.0, pb(scale=(1.14, 1.14, 0.62), chest=(0, 22, 0), hood=(0, 26, 0))),
  ], 5, loop=False)

  fall_p = sample_keyframes([
      (0.0, pb()),
      (0.45, pb(scale=(1.18, 1.18, 0.56), chest=(10, 26, 0), hood=(14, 32, 0))),
      (1.0, pb(scale=(1.44, 1.40, 0.16), chest=(16, 44, 0), hood=(20, 48, 0))),
  ], 7, loop=False)

  anims = [
      AnimDef("stand", stand_p, ticks=12, loop=True),
      AnimDef("glide", glide_p, ticks=8, loop=True),
      AnimDef("write_ru", wru, ticks=6, loop=False, events=[2]),
      AnimDef("write_rd", wrd, ticks=6, loop=False, events=[2]),
      AnimDef("write_rl", wrl, ticks=6, loop=False, events=[2]),
      AnimDef("write_rr", wrr, ticks=6, loop=False, events=[2]),
      AnimDef("write_lu", wlu, ticks=6, loop=False, events=[2]),
      AnimDef("write_ld", wld, ticks=6, loop=False, events=[2]),
      AnimDef("write_ll", wll, ticks=6, loop=False, events=[2]),
      AnimDef("write_lr", wlr, ticks=6, loop=False, events=[2]),
      AnimDef("write_back", w_back, ticks=6, loop=True, events=[2, 5]),
      AnimDef("cast", cast_p, ticks=5, loop=False, events=[2]),
      AnimDef("conduct", conduct_p, ticks=7, loop=True),
      AnimDef("mute", mute_p, ticks=8, loop=True),
      AnimDef("break_1", make_break(1), ticks=6, loop=False, events=[2]),
      AnimDef("break_2", make_break(2), ticks=6, loop=False, events=[2]),
      AnimDef("break_3", make_break(3), ticks=6, loop=False, events=[2]),
      AnimDef("break_4", make_break(4), ticks=6, loop=False, events=[2]),
      AnimDef("arms_open", arms_open_p, ticks=6, loop=False, events=[4]),
      AnimDef("hit", hit_p, ticks=4, loop=False),
      AnimDef("kneel", kneel_p, ticks=7, loop=False),
      AnimDef("fall", fall_p, ticks=6, loop=False, events=[5]),
  ]

  return Figure(
      name="precentor",
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=128,
      radius=1.15,
      height=4.55,
  )
