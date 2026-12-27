"""Sculpt and animate `sun`: the 5 m crystal sun with alternating ray spikes and one great eye.

A radiant green-and-gold crystal sphere ringed with long, short, long ray spikes (just
as a child draws the sun) and a single huge eye with articulated crystal eyelids.
Starts as a broken half-shell (`dead`), reassembles (`comes_together`), opens its great
eye, extends spikes, rolls, and sets peacefully (`asleep`).
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    stone, rod, revolve, wedge,
    sample_keyframes, fbm3, smoothstep,
)

PART_SHELL = 1
PART_SPIKE_LONG = 2
PART_SPIKE_SHORT = 3
PART_EYE = 4
PART_LID = 5


def build():
  """Construct the 5.0 m `sun` Wood boss Figure (~480 triangles)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 2.7))
  sk.add("top_half", "body", (0.0, 0.0, 2.7))
  sk.add("lid_u", "body", (1.28, 0.0, 3.05))
  sk.add("lid_d", "body", (1.28, 0.0, 2.35))
  # Radial spike bones (6 long, 6 short alternating around the yz coronal plane + 4 front/back).
  n_ring = 12
  for i in range(n_ring):
    ang = 2.0 * math.pi * i / n_ring
    sk.add(f"sp_{i}", "top_half" if math.sin(ang) >= -0.05 else "body",
           (0.0, math.cos(ang) * 1.15, 2.7 + math.sin(ang) * 1.15))

  m = Mesh()

  # --- Two Hemispheres of Faceted Green Crystal (so `dead` splits into a broken half-shell!) ---
  lower_prof = [(0.02, -1.35), (0.85, -1.08), (1.26, -0.52), (1.36, 0.0)]
  upper_prof = [(1.36, 0.0), (1.26, 0.52), (0.85, 1.08), (0.02, 1.35)]
  m.merge(revolve(lower_prof, sides=10, center=(0.0, 0.0, 2.7), axis="z",
                  cap_start=False, cap_end=True, bone="body", part=PART_SHELL,
                  importance=1.2, smooth=False))
  m.merge(revolve(upper_prof, sides=10, center=(0.0, 0.0, 2.7), axis="z",
                  cap_start=True, cap_end=False, bone="top_half", part=PART_SHELL,
                  importance=1.2, smooth=False))

  # --- Alternating Long, Short, Long Ray Spikes (deeply rooted so spikes_out stays joined!) ---
  for i in range(n_ring):
    ang = 2.0 * math.pi * i / n_ring
    is_long = (i % 2 == 0)
    r_base = 0.28 if is_long else 0.20
    length = 1.85 if is_long else 1.20
    cy, cz = math.cos(ang), math.sin(ang)
    p0 = (0.0, cy * 0.72, 2.7 + cz * 0.72)
    p1 = (0.0, cy * (0.72 + length), 2.7 + cz * (0.72 + length))
    m.merge(rod(p0, p1, r0=r_base, r1=0.025, sides=4,
                bone=f"sp_{i}", part=PART_SPIKE_LONG if is_long else PART_SPIKE_SHORT,
                importance=1.3, smooth=False))
  # Four secondary diagonal crown rays tilted slightly backward for 3D depth.
  for ang_deg in (45, 135, 225, 315):
    rad = math.radians(ang_deg)
    cy, cz = math.cos(rad), math.sin(rad)
    b = "top_half" if cz >= 0 else "body"
    m.merge(rod((-0.55, cy * 0.92, 2.7 + cz * 0.92), (-1.45, cy * 1.65, 2.7 + cz * 1.65),
                r0=0.18, r1=0.02, sides=4, bone=b, part=PART_SPIKE_SHORT, importance=1.0, smooth=False))

  # --- One Great Burning Eye on the +x Face + Heavy Articulated Eyelids ---
  m.merge(revolve([(0.62, 1.24), (0.02, 1.46)], sides=10, center=(0.0, 0.0, 2.7), axis="x",
                  cap_start=False, cap_end=False, bone="body", part=PART_EYE,
                  importance=4.0, smooth=True))
  m.merge(wedge(center=(1.36, 0.0, 3.16), size=(0.30, 1.24, 0.42),
                top_scale=(0.8, 0.82), bone="lid_u", part=PART_LID, importance=1.4, smooth=False))
  m.merge(wedge(center=(1.36, 0.0, 2.24), size=(0.30, 1.24, 0.42),
                top_scale=(0.8, 0.82), bone="lid_d", part=PART_LID, importance=1.4, smooth=False))

  tags = [
      TagDef("eyes", "body", (1.48, 0.0, 2.7), (1.0, 0.0, 0.0)),
      TagDef("core", "body", (0.0, 0.0, 2.7), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the Sun's faceted green crystal shell, radial spikes, and inner glowing eye."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=1.4, octaves=3, seed=53)
    n2 = fbm3(P, scale=5.0, octaves=2, seed=97)

    # Faceted emerald dioptase crystal sphere (kept rich emerald under high shine!).
    facet = np.abs(N[:, 0] * 0.5 + N[:, 1] * 0.4 + N[:, 2] * 0.7)
    rgb[:] = np.array([0.08, 0.56, 0.24]) + facet[:, None] * np.array([0.12, 0.16, 0.08]) + (n1[:, None] - 0.5) * 0.08
    shine[:] = 24

    # Long rays glow warm gold-emerald; short rays deep emerald!
    is_sl = (part == PART_SPIKE_LONG)
    rgb[is_sl] = np.array([0.62, 0.72, 0.16]) + (n2[is_sl, None] - 0.5) * 0.10
    shine[is_sl] = 28
    is_ss = (part == PART_SPIKE_SHORT)
    rgb[is_ss] = np.array([0.12, 0.64, 0.28]) + (n2[is_ss, None] - 0.5) * 0.10
    shine[is_ss] = 24

    # Eyelids: darker hammered emerald-bronze crystal plates.
    is_ld = (part == PART_LID)
    rgb[is_ld] = np.array([0.14, 0.42, 0.24]) + (n1[is_ld, None] - 0.5) * 0.08
    shine[is_ld] = 16

    # One Great Eye: concentric golden-white sclera, emerald iris, blazing slit pupil!
    is_ey = (part == PART_EYE)
    r_eye = np.sqrt(P[:, 1] ** 2 + (P[:, 2] - 2.7) ** 2)
    rgb[is_ey] = np.array([0.82, 0.78, 0.36])
    shine[is_ey] = 28
    iris = is_ey & (r_eye < 0.36)
    rgb[iris] = np.array([0.10, 0.68, 0.26])
    shine[iris] = 28
    pupil = is_ey & (r_eye < 0.16)
    rgb[pupil] = np.array([0.06, 0.08, 0.10])
    shine[pupil] = 0

    return np.clip(rgb, 0.0, 1.0), shine

  def spikes_radial(delta):
    """Shift every ring spike outward along its radial direction by `delta` metres."""
    d = {}
    for i in range(n_ring):
      ang = 2.0 * math.pi * i / n_ring
      d[f"sp_{i}.pos"] = (0.0, math.cos(ang) * delta, math.sin(ang) * delta)
    return d

  lids_open = {"lid_u.pos": (0, 0, 0.20), "lid_d.pos": (0, 0, -0.20)}
  lids_shut = {"lid_u.pos": (0.04, 0, -0.24), "lid_d.pos": (0.04, 0, 0.24)}

  def mp(*ds):
    """Merge multiple pose dictionaries into one combined keyframe."""
    out = {}
    for d in ds:
      out.update(d)
    return out

  # Broken dead half-shell lying on the ground!
  pose_dead = mp(lids_shut, {
      "body.pos": (0, 0, -1.35), "body": (0, 32, 0),
      "top_half.pos": (-0.6, 0.7, -0.85), "top_half": (24, -46, 35),
  }, spikes_radial(-0.65))

  dead_p = [pose_dead]
  come_p = sample_keyframes([
      (0.0, pose_dead),
      (0.5, mp(lids_shut, {"body.pos": (0, 0, -0.45), "body": (0, 12, 0),
                           "top_half.pos": (-0.2, 0.2, -0.2), "top_half": (10, -16, 12)}, spikes_radial(-0.25))),
      (1.0, mp(lids_open)),
  ], 8, loop=False)
  # Turn° (10f, 36 deg per step around x so spikes never shrink!).
  turn_p = [mp(lids_open, {"body": (i * 36.0, 0, 0)}) for i in range(10)]
  eye_open_p = sample_keyframes([(0.0, lids_shut), (1.0, lids_open)], 5, loop=False)
  look_p = [mp(lids_open, {"body": (0, math.sin(2 * math.pi * i / 6) * 8, math.cos(2 * math.pi * i / 6) * 14),
                           "body.pos": (0, 0, math.sin(2 * math.pi * i / 6) * 0.14)}) for i in range(6)]
  eye_shut_p = sample_keyframes([(0.0, lids_open), (1.0, lids_shut)], 5, loop=False)
  sp_out_p = sample_keyframes([(0.0, mp(lids_open)), (0.5, mp(lids_open, spikes_radial(0.32))),
                               (1.0, mp(lids_open, spikes_radial(0.52)))], 6, loop=False)
  sp_in_p = sample_keyframes([(0.0, mp(lids_open, spikes_radial(0.52))), (1.0, mp(lids_open, spikes_radial(-0.42)))], 6, loop=False)
  # Roll° (10f, 36 deg pitch per step around y).
  roll_p = [mp(lids_shut, {"body": (0, i * 36.0, 0), "body.pos": (0, 0, -0.8)}) for i in range(10)]
  hit_p = sample_keyframes([(0.0, lids_open), (0.4, mp(lids_shut, {"body": (16, -20, -18), "body.pos": (-0.35, 0, 0)})), (1.0, lids_open)], 5)
  sinks_p = sample_keyframes([
      (0.0, mp(lids_open)),
      (0.5, mp(lids_shut, {"body.pos": (0, 0, -0.9)}, spikes_radial(-0.35))),
      (1.0, mp(lids_shut, {"body.pos": (0, 0, -1.8)}, spikes_radial(-0.65))),
  ], 7, loop=False)
  asleep_p = [mp(lids_shut, {"body.pos": (0, 0, -1.75 + math.sin(2 * math.pi * i / 4) * 0.06)}, spikes_radial(-0.65)) for i in range(4)]

  anims = [
      AnimDef("dead", dead_p, ticks=30, loop=True),
      AnimDef("comes_together", come_p, ticks=7, loop=False, events=[6]),
      AnimDef("turn", turn_p, ticks=6, loop=True),
      AnimDef("eye_opens", eye_open_p, ticks=6, loop=False, events=[4]),
      AnimDef("look", look_p, ticks=10, loop=True),
      AnimDef("eye_shuts", eye_shut_p, ticks=6, loop=False),
      AnimDef("spikes_out", sp_out_p, ticks=5, loop=False, events=[4]),
      AnimDef("spikes_in", sp_in_p, ticks=5, loop=False),
      AnimDef("roll", roll_p, ticks=4, loop=True),
      AnimDef("hit", hit_p, ticks=4, loop=False),
      AnimDef("sinks", sinks_p, ticks=8, loop=False),
      AnimDef("asleep", asleep_p, ticks=12, loop=True),
  ]

  return Figure("sun", m, sk, paint, anims, tags=tags, skin_size=128, radius=2.3, height=5.0)
