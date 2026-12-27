"""Sculpt and animate `moon`: a loaf-thick stone disc with a face and sliding eclipse shell.

Two chalk-outlined eyes with articulated stone eyelids, a line for a nose, a mouth
that means to smile, and a curved dark slate shell that orbits around the disc to wax
and wane cleanly from full moon to crescent.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, loft, slab, wedge,
    sample_keyframes, fbm3, voronoi3, smoothstep,
)

PART_DISC = 1
PART_FACE = 2
PART_LID = 3
PART_SHELL = 4


def build():
  """Construct the 1.4 m `moon` Figure (~180 triangles)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 1.05))
  sk.add("shell", "body", (0.0, 0.0, 1.05))
  sk.add("lid_u", "body", (0.20, 0.0, 1.24))
  sk.add("lid_d", "body", (0.20, 0.0, 1.12))

  m = Mesh()

  # --- Loaf-thick Pale Stone Disc (diameter 1.40 m, thickness 0.36 m, facing +x) ---
  # Revolve around x axis: (radius, x_offset).
  disc_prof = [
      (0.01, -0.19),
      (0.56, -0.17),
      (0.70, -0.07),
      (0.70, 0.08),
      (0.58, 0.17),
      (0.01, 0.19),
  ]
  disc = revolve(disc_prof, sides=12, center=(0.0, 0.0, 1.05), axis="x",
                 cap_start=False, cap_end=False, bone="body", part=PART_DISC,
                 importance=1.4, smooth=True)
  m.merge(disc)

  # Dedicated front face medallion slightly proud on +x for high-res UV face painting!
  face_prof = [(0.54, 0.175), (0.01, 0.195)]
  m.merge(revolve(face_prof, sides=12, center=(0.0, 0.0, 1.05), axis="x",
                  cap_start=False, cap_end=False, bone="body", part=PART_FACE,
                  importance=3.8, smooth=True))

  # --- Articulated Eyelid Shutters (close completely during blink & dream!) ---
  for sy in (-0.21, 0.21):
    m.merge(wedge(center=(0.195, sy, 1.275), size=(0.045, 0.22, 0.105),
                  top_scale=(0.82, 0.85), bone="lid_u", part=PART_LID, importance=1.2, smooth=True))
    m.merge(wedge(center=(0.195, sy, 1.095), size=(0.045, 0.22, 0.095),
                  top_scale=(0.82, 0.85), bone="lid_d", part=PART_LID, importance=1.2, smooth=True))

  # --- Curved Black Eclipse Shell (hemispherical dark cup orbiting the moon!) ---
  # Covers ~190 degrees in azimuth around z, resting behind (-x) when open, swinging around +y to cover +x when waning!
  r_in = 0.74
  r_out = 0.81
  n_lat = 5
  n_lon = 7
  rings = []
  for j in range(n_lat):
    lat = math.radians(-70.0 + 140.0 * j / (n_lat - 1))
    cl, sl = math.cos(lat), math.sin(lat)
    ring = []
    # Sweep back hemisphere from +100 deg to +260 deg (centered at -x = 180 deg).
    for i in range(n_lon):
      lon = math.radians(95.0 + 170.0 * i / (n_lon - 1))
      # Outer shell arc
      ring.append((math.cos(lon) * cl * r_out, math.sin(lon) * cl * r_out, 1.05 + sl * r_out))
    rings.append(ring)
  # Thick curved dark shell (both sides visible from edge).
  shell_m = loft(rings, closed_u=False, cap_start=False, cap_end=False,
                 bone="shell", part=PART_SHELL, flags=1, importance=1.1, smooth=True)
  m.merge(shell_m)

  tags = [
      TagDef("eyes", "body", (0.22, 0.0, 1.19), (1.0, 0.0, 0.0)),
      TagDef("core", "body", (0.0, 0.0, 1.05), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the Moon's cratered porcelain face, black sliding shell, and glowing eyes."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=2.6, octaves=3, seed=43)
    n2 = fbm3(P, scale=11.0, octaves=2, seed=89)
    _, edge_d, _ = voronoi3(P, scale=2.8, seed=17)
    crater = 1.0 - smoothstep(0.08, 0.26, edge_d)

    # Pale silvery-cream lunar limestone loaf (glows softly at least light 16 on face).
    moon_col = np.array([0.74, 0.74, 0.70]) + (n1[:, None] - 0.5) * 0.14 - crater[:, None] * 0.08
    rgb[:] = moon_col
    is_fc = (part == PART_FACE)
    rgb[is_fc] = np.array([0.80, 0.80, 0.75]) + (n1[is_fc, None] - 0.5) * 0.10
    shine[is_fc] = 16

    # Child's drawing of the moon face on PART_FACE:
    # Two big solemn round eyes, vertical line nose, gentle slightly crooked smile!
    dy = P[:, 1]
    dz = P[:, 2] - 1.05
    d_el = np.sqrt((dy - 0.21) ** 2 + (dz - 0.14) ** 2)
    d_er = np.sqrt((dy + 0.21) ** 2 + (dz - 0.13) ** 2)
    eye_ring = is_fc & ((d_el < 0.105) | (d_er < 0.105))
    eye_core = is_fc & ((d_el < 0.068) | (d_er < 0.068))
    eye_pupil = is_fc & ((d_el < 0.028) | (d_er < 0.028))
    rgb[eye_ring] = np.array([0.24, 0.25, 0.34])
    shine[eye_ring] = 0
    rgb[eye_core] = np.array([0.96, 0.92, 0.64])
    shine[eye_core] = 28  # burning lunar gaze!
    rgb[eye_pupil] = np.array([0.14, 0.14, 0.22])
    shine[eye_pupil] = 0

    # Simple vertical chalk/slate line for a nose!
    nose = is_fc & (np.abs(dy) < 0.026) & (dz > -0.10) & (dz < 0.11)
    rgb[nose] = np.array([0.32, 0.33, 0.38])
    shine[nose] = 0

    # Curved gentle mouth that means to smile!
    smile_z = -0.23 + 0.48 * (dy ** 2)
    mouth = is_fc & (np.abs(dy) < 0.26) & (np.abs(dz - smile_z) < 0.024)
    rgb[mouth] = np.array([0.26, 0.26, 0.32])
    shine[mouth] = 0

    # Eyelids match pale lunar stone with darker lash edge.
    is_ld = (part == PART_LID)
    rgb[is_ld] = np.array([0.66, 0.66, 0.63]) + (n2[is_ld, None] - 0.5) * 0.08
    shine[is_ld] = 16

    # Black eclipse shell (deep matte obsidian-slate).
    is_sh = (part == PART_SHELL)
    rgb[is_sh] = np.array([0.12, 0.13, 0.18]) + (n2[is_sh, None] - 0.5) * 0.05
    shine[is_sh] = 0

    rgb[part == PART_DISC] *= (1.0 - 0.24 * hidden[part == PART_DISC, None])
    return np.clip(rgb, 0.0, 1.0), shine

  lids_open = {"lid_u.pos": (-0.015, 0, 0.065), "lid_d.pos": (-0.015, 0, -0.065)}
  lids_shut = {"lid_u.pos": (0.018, 0, -0.062), "lid_d.pos": (0.018, 0, 0.062)}

  def mp(*ds):
    """Merge multiple pose dictionaries into one combined keyframe."""
    out = {}
    for d in ds:
      out.update(d)
    return out

  # 1. open° (6f): gentle floating bob with shell behind.
  open_p = [mp({"body.pos": (0, 0, math.sin(2 * math.pi * i / 6) * 0.07),
                "body": (math.sin(2 * math.pi * i / 6) * 3, 0, 0)}, lids_open) for i in range(6)]
  # 2. blink (5f): quick solemn blink.
  blink_p = sample_keyframes([(0.0, lids_open), (0.45, lids_shut), (1.0, lids_open)], 5, loop=False)
  # 3. look (8f @ 8t = 1.07s telegraph!): leans forward, eyes wide, swells slightly before beam!
  look_p = sample_keyframes([
      (0.0, mp(lids_open, {"body": (0, 0, 0)})),
      (0.5, mp({"lid_u.pos": (0, 0, 0.075), "lid_d.pos": (0, 0, -0.075),
                "body": (0, 6, 0), "body.pos": (0.08, 0, 0.04), "scale": (1.06, 1.04, 1.04)})),
      (1.0, mp({"lid_u.pos": (0, 0, 0.085), "lid_d.pos": (0, 0, -0.085),
                "body": (0, 10, 0), "body.pos": (0.14, 0, 0.06), "scale": (1.10, 1.06, 1.06)})),
  ], 8, loop=False)
  # 4. beam° (4f): intense staring tremor while burning beam fires!
  beam_p = [mp({"lid_u.pos": (0, 0, 0.085), "lid_d.pos": (0, 0, -0.085),
                "body": ((1 if i % 2 == 0 else -1) * 2.5, 10, 0),
                "body.pos": (0.14, 0, 0.06), "scale": (1.08, 1.05, 1.05)}) for i in range(4)]
  # 5. wane (6f): black shell slides smoothly around (+z <= 30 deg/step) to eclipse 75% of the face!
  wane_p = [mp(lids_open, {"shell": (0, 0, i * 26.0)}) for i in range(6)]
  # 6. crescent° (4f): floating as a narrow glowing crescent!
  cresc_p = [mp(lids_open, {"shell": (0, 0, 130.0),
                            "body.pos": (0, 0, math.sin(2 * math.pi * i / 4) * 0.06)}) for i in range(4)]
  # 7. wax (6f): black shell glides back behind to full moon!
  wax_p = [mp(lids_open, {"shell": (0, 0, (5 - i) * 26.0)}) for i in range(6)]
  # 8. dream° (6f): eyes peacefully shut (kind response to DARK!), gently rocking asleep!
  dream_p = [mp(lids_shut, {"body.pos": (0, 0, math.sin(2 * math.pi * i / 6) * 0.05),
                            "body": (math.sin(2 * math.pi * i / 6) * 7.0, -8, 0),
                            "shell": (0, 0, 50.0)}) for i in range(6)]
  # 9. hit (5f) & 10. break (7f)
  hit_p = sample_keyframes([
      (0.0, lids_open),
      (0.4, mp(lids_shut, {"body": (18, -16, -22), "body.pos": (-0.18, 0, 0.04)})),
      (1.0, lids_open),
  ], 5, loop=False)
  break_p = sample_keyframes([
      (0.0, mp(lids_shut, {"body": (0, 0, 0)})),
      (0.5, mp(lids_shut, {"body": (18, 42, 0), "body.pos": (0, 0, -0.45), "shell.pos": (-0.25, 0.20, -0.20)})),
      (1.0, mp(lids_shut, {"body": (12, 86, 0), "body.pos": (0, 0, -0.82), "shell.pos": (-0.45, 0.35, -0.40)})),
  ], 7, loop=False)

  anims = [
      AnimDef("open", open_p, ticks=10, loop=True),
      AnimDef("blink", blink_p, ticks=4, loop=False),
      AnimDef("look", look_p, ticks=8, loop=False, events=[0, 7]),
      AnimDef("beam", beam_p, ticks=5, loop=True),
      AnimDef("wane", wane_p, ticks=6, loop=False),
      AnimDef("crescent", cresc_p, ticks=10, loop=True),
      AnimDef("wax", wax_p, ticks=6, loop=False),
      AnimDef("dream", dream_p, ticks=12, loop=True),
      AnimDef("hit", hit_p, ticks=4, loop=False),
      AnimDef("break", break_p, ticks=6, loop=False, events=[5]),
  ]

  return Figure("moon", m, sk, paint, anims, tags=tags, skin_size=128, radius=0.76, height=1.75)
