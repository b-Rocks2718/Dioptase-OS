"""Sculpt and animate `horse`: a 2.0 m painted wooden rocking horse with a crystal mane.

Curved wooden rockers instead of hooves, four stiff splayed wooden legs, a faded
dapple-and-rose painted wooden barrel with saddle (tag `ride`), proud toy horse head,
and a cresting mane of glowing green dioptase crystal rods.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    loft_path, wedge, slab, rod, stone, box,
    sample_keyframes, fbm3, smoothstep,
)

PART_WOOD = 1
PART_SADDLE = 2
PART_ROCKER = 3
PART_MANE = 4
PART_HEAD = 5
PART_TAIL = 6


def build():
  """Construct the 2.0 m `horse` rocking-horse Figure (~290 triangles)."""
  sk = Skeleton()
  # Pivot at rocker contact point so rocking forward/backward rolls naturally on z = 0!
  sk.add("rocker", "root", (0.0, 0.0, 0.28))
  sk.add("body", "rocker", (0.0, 0.0, 1.05))
  sk.add("neck", "body", (0.58, 0.0, 1.24))
  sk.add("head", "neck", (0.86, 0.0, 1.76))
  sk.add("tail", "body", (-0.72, 0.0, 1.10))

  m = Mesh()

  # --- Twin Curved Wooden Rockers (instead of hooves!) ---
  n_arc = 8
  for sgn in (-1.0, 1.0):
    ry = sgn * 0.34
    pts = []
    for k in range(n_arc + 1):
      u = -1.0 + 2.0 * k / n_arc  # -1..+1
      rx = u * 1.28
      rz = 0.05 + 0.34 * (u * u)  # smooth sweeping rocker curve touching z = 0.05 at center
      pts.append((rx, ry, rz))
    profs = [(0.045, 0.065, 4) for _ in pts]
    m.merge(loft_path(pts, profs, up_hint=(0, 0, 1), bone="rocker",
                      part=PART_ROCKER, importance=1.2, smooth=True))
  # Crossbars joining left and right rockers.
  for cx, cz in ((-0.92, 0.22), (0.0, 0.08), (0.92, 0.22)):
    m.merge(rod((cx, -0.34, cz), (cx, 0.34, cz), r0=0.04, r1=0.04, sides=5,
                bone="rocker", part=PART_ROCKER, smooth=True))

  # --- Four Splayed Toy Horse Legs bolted straight to the rockers ---
  leg_specs = [
      ((0.46, 0.20, 0.96), (0.82, 0.34, 0.21)),
      ((0.46, -0.20, 0.96), (0.82, -0.34, 0.21)),
      ((-0.48, 0.20, 0.96), (-0.82, 0.34, 0.21)),
      ((-0.48, -0.20, 0.96), (-0.82, -0.34, 0.21)),
  ]
  for p0, p1 in leg_specs:
    m.merge(slab(p0, p1, w0=0.14, t0=0.11, w1=0.10, t1=0.09,
                 up_hint=(0, 1, 0), bone="body", part=PART_WOOD, importance=0.9, smooth=True))

  # --- Barrel Body & Painted Saddle ---
  b_path = [(-0.74, 0, 1.06), (-0.36, 0, 1.05), (0.10, 0, 1.06), (0.52, 0, 1.12), (0.70, 0, 1.16)]
  b_profs = [(0.14, 0.14, 8), (0.28, 0.27, 8), (0.27, 0.26, 8), (0.30, 0.30, 8), (0.16, 0.16, 8)]
  m.merge(loft_path(b_path, b_profs, up_hint=(0, 0, 1), bone="body",
                    part=PART_WOOD, importance=1.3, smooth=True))
  # Faded crimson saddle blanket & cantle!
  m.merge(wedge(center=(-0.06, 0.0, 1.32), size=(0.54, 0.56, 0.14), top_scale=(0.86, 0.88),
                bone="body", part=PART_SADDLE, importance=1.8, smooth=True))

  # --- Arched Toy Neck, Carved Head, Peg Ears ---
  n_path = [(0.52, 0, 1.18), (0.70, 0, 1.48), (0.84, 0, 1.78)]
  n_profs = [(0.22, 0.24, 7), (0.16, 0.20, 7), (0.13, 0.15, 7)]
  m.merge(loft_path(n_path, n_profs, up_hint=(1, 0, 0), bone="neck",
                    part=PART_WOOD, importance=1.2, smooth=True))
  # Carved toy horse head angled forward-downward (top reaches 2.0 m!).
  m.merge(wedge(center=(0.98, 0.0, 1.80), size=(0.56, 0.26, 0.28),
                top_scale=(0.62, 0.72), top_shift=(-0.08, 0.0), rot=(0, 26, 0),
                bone="head", part=PART_HEAD, importance=2.8, smooth=False))
  for sgn in (-1.0, 1.0):
    m.merge(wedge(center=(0.82, sgn * 0.11, 2.00), size=(0.10, 0.06, 0.18),
                  top_scale=(0.35, 0.5), rot=(sgn * 10, -10, 0),
                  bone="head", part=PART_HEAD, importance=1.2, smooth=True))

  # --- Mane of Glowing Green Crystal Rods along the neck crest! ---
  for k in range(6):
    u = k / 5.0
    mx = 0.44 + u * 0.36
    mz = 1.34 + u * 0.58
    m.merge(rod((mx, 0.0, mz), (mx - 0.18, (0.04 if k % 2 else -0.04), mz + 0.24),
                r0=0.042, r1=0.010, sides=4, bone="neck", part=PART_MANE,
                importance=1.5, smooth=False))

  # --- Flowing Crystal-Tipped Tail ---
  m.merge(slab((-0.72, 0, 1.10), (-1.12, 0, 0.76), w0=0.14, t0=0.10, w1=0.08, t1=0.05,
               up_hint=(0, 1, 0), bone="tail", part=PART_TAIL, importance=1.2, smooth=True))

  tags = [
      TagDef("eyes", "head", (1.08, 0.0, 1.85), (1.0, 0.0, -0.1)),
      TagDef("ride", "body", (-0.06, 0.0, 1.42), (1.0, 0.0, 0.0)),
      TagDef("core", "body", (0.10, 0.0, 1.06), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the painted wooden rocking horse, saddle, and curved rockers."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=3.8, octaves=3, seed=61)
    n2 = fbm3(P, scale=14.0, octaves=2, seed=83)

    # Faded painted dapple-grey toy wood (peeling paint showing warm wood underneath!).
    peel = smoothstep(0.56, 0.74, n1)
    dapple = smoothstep(0.45, 0.65, np.sin(P[:, 0] * 14.0) * np.sin(P[:, 2] * 14.0) + n2 * 0.6)
    paint_c = np.array([0.70, 0.68, 0.64]) - dapple[:, None] * 0.16
    raw_wood = np.array([0.48, 0.35, 0.23])
    rgb[:] = paint_c * (1.0 - 0.55 * peel[:, None]) + raw_wood * (0.55 * peel[:, None])

    # Rockers: weathered painted dark rose-red & worn wood along the bottom arc!
    is_rk = (part == PART_ROCKER)
    rgb[is_rk] = np.array([0.48, 0.23, 0.20]) * (1.0 - 0.45 * peel[is_rk, None]) + raw_wood * (0.45 * peel[is_rk, None])

    # Painted faded crimson-and-gold saddle.
    is_sd = (part == PART_SADDLE)
    rgb[is_sd] = np.array([0.62, 0.24, 0.24]) + (n2[is_sd, None] - 0.5) * 0.10
    gold_trim = is_sd & (P[:, 2] < 1.29)
    rgb[gold_trim] = np.array([0.82, 0.68, 0.26])

    # Painted button eyes and bridle line on the toy horse head!
    is_hd = (part == PART_HEAD)
    d_eye = np.sqrt((P[:, 0] - 0.96) ** 2 + (P[:, 2] - 1.86) ** 2)
    on_e = is_hd & (np.abs(N[:, 1]) > 0.35) & (d_eye < 0.065)
    on_p = is_hd & (np.abs(N[:, 1]) > 0.35) & (d_eye < 0.032)
    rgb[on_e] = np.array([0.92, 0.90, 0.84])
    shine[on_e] = 16
    rgb[on_p] = np.array([0.14, 0.14, 0.18])
    shine[on_p] = 0
    # Red painted bridle strap across muzzle.
    bridle = is_hd & (np.abs(P[:, 0] - 1.12) < 0.035)
    rgb[bridle] = np.array([0.64, 0.24, 0.22])

    # Glowing emerald crystal rod mane!
    is_mn = (part == PART_MANE)
    rgb[is_mn] = np.array([0.10, 0.66, 0.28]) + (n2[is_mn, None] - 0.5) * 0.10
    shine[is_mn] = 28

    rgb[part == PART_TAIL] = np.array([0.38, 0.36, 0.35]) + (n2[part == PART_TAIL, None] - 0.5) * 0.10
    non_g = ~(is_mn | on_e)
    rgb[non_g] *= (1.0 - 0.24 * hidden[non_g, None])
    return np.clip(rgb, 0.0, 1.0), shine

  def rock(deg, **kw):
    """Build a rocking pose rotated by `deg` degrees with matching forward arc translation."""
    # Rocking around y shifts x slightly along the arc so the rocker rolls naturally!
    d = {"rocker": (0, deg, 0), "rocker.pos": (math.sin(math.radians(deg)) * 0.35, 0, 0), "ground_z": 0.0}
    d.update(kw)
    return d

  # 1. stand° (8f): gentle lullaby rocking back and forth.
  stand_p = [rock(math.sin(2 * math.pi * i / 8) * 12.0,
                  neck=(0, math.sin(2 * math.pi * i / 8 - 0.5) * 4.0, 0),
                  tail=(0, math.sin(2 * math.pi * i / 8 - 0.8) * 8.0, 0)) for i in range(8)]
  # 2. wind_up (8f @ 8t = 1.07s telegraph!): rocks further and further backward, rearing up!
  wind_p = sample_keyframes([
      (0.0, rock(8)),
      (0.30, rock(-18, neck=(0, -8, 0))),
      (0.55, rock(14, neck=(0, 6, 0))),
      (0.85, rock(-34, neck=(0, -16, 0), head=(0, -10, 0), tail=(0, 22, 0))),
      (1.0, rock(-38, neck=(0, -18, 0), head=(0, -12, 0), tail=(0, 26, 0))),
  ], 8, loop=False)
  # 3. charge° (8f): furious galloping rock forward and back!
  charge_p = [rock(math.sin(2 * math.pi * i / 8) * 28.0 + 4.0,
                   neck=(0, 10 + math.cos(2 * math.pi * i / 8) * 10, 0),
                   tail=(0, -16 + math.sin(2 * math.pi * i / 8) * 18, 0)) for i in range(8)]
  # 4. skid (6f): leans hard back stopping short!
  skid_p = sample_keyframes([(0.0, rock(24)), (0.45, rock(-26, neck=(0, -14, 0))), (1.0, rock(0))], 6)
  # 5. stuck° (4f): nose-down stuck in a wall/corner, rocking helplessly.
  stuck_p = [rock(28 + math.sin(2 * math.pi * i / 4) * 5.0, neck=(0, 14, 0)) for i in range(4)]
  # 6. hit (5f)
  hit_p = sample_keyframes([(0.0, rock(0)), (0.4, rock(-16, rocker=(18, -16, -12), neck=(14, -10, 14))), (1.0, rock(0))], 5)
  # 7. ridden° (8f): joyful steady rocking while the player rides it!
  ridden_p = [rock(math.sin(2 * math.pi * i / 8) * 18.0,
                   neck=(0, -4 + math.cos(2 * math.pi * i / 8) * 6, 0),
                   head=(0, math.sin(2 * math.pi * i / 8) * 5, 0),
                   tail=(0, math.sin(2 * math.pi * i / 8 - 0.8) * 14, 0)) for i in range(8)]
  # 8. asleep° (4f): still, resting slightly forward, head drooping.
  asleep_p = [rock(8, neck=(0, 18 + math.sin(2 * math.pi * i / 4) * 2, 0), head=(0, 12, 0)) for i in range(4)]
  # 9. dead (6f): tips sideways onto its wooden flank!
  dead_p = sample_keyframes([
      (0.0, rock(0)),
      (0.35, {"rocker": (32, 0, 0), "ground_z": 0.0}),
      (0.7, {"rocker": (64, 0, 0), "ground_z": 0.0}),
      (1.0, {"rocker": (88, 0, 0), "ground_z": 0.0}),
  ], 6, loop=False)

  anims = [
      AnimDef("stand", stand_p, ticks=8, loop=True),
      AnimDef("wind_up", wind_p, ticks=8, loop=False, events=[0, 7]),
      AnimDef("charge", charge_p, ticks=4, loop=True, events=[2, 6]),
      AnimDef("skid", skid_p, ticks=5, loop=False),
      AnimDef("stuck", stuck_p, ticks=8, loop=True),
      AnimDef("hit", hit_p, ticks=4, loop=False),
      AnimDef("ridden", ridden_p, ticks=6, loop=True),
      AnimDef("asleep", asleep_p, ticks=12, loop=True),
      AnimDef("dead", dead_p, ticks=6, loop=False, events=[4]),
  ]

  return Figure("horse", m, sk, paint, anims, tags=tags, skin_size=128, radius=0.95, height=2.02)
