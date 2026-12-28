"""Mission 19 Hive Crown (`great_kite`), symmetric arch turret pod (`kite_bow`), and tether pylon (`thread_post`).

Resculpted to THE THORN (`theme.md`) while preserving all IDs, dimensions, poses, and tags:
  `great_kite`  (`FIG_GREAT_KITE`)  800 m wide x 960 m long floating alien HIVE CROWN: giant curved
                                    glossy-black obsidian sovereign ring-crown with towering horn
                                    arches, glowing violet inner energy nexus, and blazing brow eyes.
                                    Origin at center (0,0,0), spans x=-580..+380, y=-400..+400.
  `kite_bow`    (`FIG_KITE_BOW`)    60 m symmetric alien turret eye-pod (+x forward, +z up, symmetric
                                    in y) designed to mount cleanly on EITHER side of the Crown arch
                                    and along its 3 km tail of turrets (A3's spec!). Paintable!
  `thread_post` (`FIG_THREAD_POST`) 36 m curved black obsidian tether monolith with glowing violet
                                    anchor collar at `knot (2.0, 0.0, 26.0)`.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    TRI_BOTH, TRI_SHINY,
    loft, revolve, rod, box, quad_strip,
    fbm3, smoothstep,
)

MAT_SHELL = 1        # glossy near-black obsidian crown & turret carapace
MAT_VIOLET = 2       # searing violet-magenta nexus energy & inner seams
MAT_CORE_W = 3       # white-hot violet focal eyes
MAT_PAINT = 4        # paintable violet/faction accent on `kite_bow` turret pod (is_paint=True)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _paint_crown(P, N, part, hidden):
  """Alien Thorn shader for the 800 m floating Hive Crown, symmetric turret pods, and tether pylon."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)
  is_paint = np.zeros(n, dtype=bool)

  g = fbm3(P, scale=0.014, octaves=3, seed=61)
  up_k = smoothstep(-0.25, 0.72, N[:, 2])
  spec = smoothstep(0.54, 0.94, up_k)
  vein = _falloff(0.05, 0.14, np.abs(np.sin(P[:, 0] * 0.035 + P[:, 1] * 0.035 + g * 2.2)))

  m_sh = part == MAT_SHELL
  if np.any(m_sh):
    col = np.array([0.02, 0.02, 0.04])[None, :] * (1.0 - spec[m_sh, None] * 0.85) + np.array([0.18, 0.17, 0.26])[None, :] * (spec[m_sh, None] * 0.85)
    vk = vein[m_sh] * 0.48
    rgb[m_sh] = (col * (1.0 - vk[:, None]) + np.array([0.82, 0.24, 0.98])[None, :] * vk[:, None]) * (1.0 - hidden[m_sh, None] * 0.20)
    shine[m_sh] = (vk * 24.0).astype(np.uint8)

  # The inner side of the ring is nearly as dark as the rest: only a seam all the way round and ribs that rise from it glow.
  # The nexus in the middle burns in slow whirls.
  m_v = part == MAT_VIOLET
  if np.any(m_v):
    x, y, z = (P[m_v, 0] + 80.0) / 460.0, P[m_v, 1] / 400.0, P[m_v, 2]
    along = np.arctan2(y, x) * 330.0
    rib = _falloff(0.16, 0.30, np.abs((along / 57.6) % 1.0 - 0.5) * 2.0)
    seam = np.exp(-((z + 25.0) / 7.0) ** 2)
    lit = np.clip(seam + rib * (0.75 - np.abs(z + 25.0) / 60.0), 0.0, 1.0)
    whirl = 0.45 + 0.55 * np.sin(np.arctan2(P[m_v, 2], P[m_v, 1]) * 3.0 + P[m_v, 0] * 0.045 + g[m_v] * 3.0) ** 2
    lit = np.where(np.hypot(x, y) < 0.45, whirl, lit)
    rgb[m_v] = np.array([0.13, 0.04, 0.24])[None, :] * (1.0 - lit[:, None]) + np.array([0.96, 0.42, 1.00])[None, :] * lit[:, None]
    shine[m_v] = (3.0 + 26.0 * lit).astype(np.uint8)

  m_cw = part == MAT_CORE_W
  if np.any(m_cw):
    rgb[m_cw] = np.array([0.98, 0.88, 1.00])
    shine[m_cw] = 31

  m_p = part == MAT_PAINT
  if np.any(m_p):
    rgb[m_p] = np.array([0.86, 0.24, 0.98])[None, :] * (0.85 + 0.20 * up_k[m_p, None])
    is_paint[m_p] = True

  return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint


def build_great_kite():
  """Build `great_kite` (`FIG_GREAT_KITE` — THE HIVE CROWN): 800x960 m floating alien obsidian crown."""
  sk = Skeleton()
  sk.add("spine", "root", (0.0, 0.0, 0.0))
  sk.add("wing_l", "spine", (80.0, 0.0, 20.0))
  sk.add("wing_r", "spine", (80.0, 0.0, 20.0))
  m = Mesh()

  # Colossal hollow elliptical obsidian CROWN RING spanning y = -400..+400 m, x = -540..+380 m,
  # rising into towering sovereign crown horns around its perimeter & glowing violet inner ring!
  n_seg = 12
  ring_out, ring_top, ring_in, ring_bot = [], [], [], []
  for k in range(n_seg):
    th = 2.0 * math.pi * k / n_seg
    cx, cy = math.cos(th), math.sin(th)
    # Center at x = -80 m, rx = 460 m (x = -540..+380), ry = 400 m (y = -400..+400).
    x0 = -80.0 + cx * 460.0
    y0 = cy * 400.0
    # Crown arches rise dramatically at 6 sovereign points!
    horn = 68.0 if (k % 2 == 0) else 22.0
    ring_out.append((x0, y0, -18.0))
    ring_top.append((-80.0 + cx * 410.0, cy * 355.0, horn))
    ring_in.append((-80.0 + cx * 330.0, cy * 285.0, 6.0))
    ring_bot.append((-80.0 + cx * 395.0, cy * 345.0, -52.0))
  # Close the loop smoothly around the 12-segment crown!
  for idx in range(n_seg):
    j = (idx + 1) % n_seg
    for p0, p1, p2, p3, mat in (
        (ring_out[idx], ring_out[j], ring_top[j], ring_top[idx], MAT_SHELL),
        (ring_top[idx], ring_top[j], ring_in[j],  ring_in[idx],  MAT_SHELL),
        (ring_in[idx],  ring_in[j],  ring_bot[j], ring_bot[idx], MAT_VIOLET),
        (ring_bot[idx], ring_bot[j], ring_out[j], ring_out[idx], MAT_SHELL),
    ):
      q = Mesh()
      v = [q.add_vert(p, bone="spine") for p in (p0, p1, p2, p3)]
      q.add_quad(v[0], v[1], v[2], v[3], part=mat, flags=TRI_SHINY | TRI_BOTH, importance=2.2)
      m.merge(q)

  # Blazing violet central energy nexus suspended inside the Crown + twin sweeping arch ribs!
  m.merge(revolve([(10.0, -190.0), (88.0, -80.0), (10.0, 30.0)], sides=8, axis="x",
                  bone="spine", part=MAT_VIOLET, flags=TRI_SHINY, smooth=True, importance=2.4))
  for sgn, wbone in ((1.0, "wing_l"), (-1.0, "wing_r")):
    # Sweeping outer obsidian horn arches + glowing forward crown eyes!
    m.merge(rod((380.0, 0.0, 12.0), (120.0, sgn * 400.0, -40.0), r0=24.0, r1=14.0, sides=5,
                bone=wbone, part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
    m.merge(rod((120.0, sgn * 400.0, -40.0), (-580.0, 0.0, -24.0), r0=14.0, r1=20.0, sides=5,
                bone=wbone, part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
    # Glaring white-violet Crown brow eyes at (+240, +/-180, +36)!
    m.merge(box((240.0, sgn * 180.0, 36.0), (54.0, 54.0, 32.0), bone="spine", part=MAT_CORE_W, smooth=True))

  pull_poses = [
      {"spine": (0.0, 0.0, 0.0), "wing_l": (0.0, 0.0, 0.0), "wing_r": (0.0, 0.0, 0.0)},
      {"spine": (3.0, -4.0, 0.0), "wing_l": (-6.0, 0.0, 0.0), "wing_r": (6.0, 0.0, 0.0)},
  ]
  tags = [
      TagDef("center", "spine", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("bridle", "spine", (60.0, 0.0, -32.0), (0.0, 0.0, -1.0)),
  ]
  return Figure("great_kite", m, sk, _paint_crown, [AnimDef("pull", pull_poses, ticks=16, loop=True)],
                tags=tags, skin_size=128, radius=590.0, height=130.0)


def build_kite_bow():
  """Build `kite_bow` (`FIG_KITE_BOW` — CROWN TURRET EYE-POD): 60 m symmetric pod (+x fwd, +z up).

  Symmetric across y = 0 so A3 can mount it cleanly on EITHER side of the Hive Crown arch
  and along its 3 km turret tail! Paintable violet accent, glowing forward eye, pulsing obsidian petals.
  """
  sk = Skeleton()
  sk.add("knot", "root", (0.0, 0.0, 0.0))
  sk.add("wing_l", "knot", (0.0, 6.0, 0.0))
  sk.add("wing_r", "knot", (0.0, -6.0, 0.0))
  m = Mesh()

  # Central glossy-black alien eye-turret sphere/pod (+x forward, +z up, symmetric in y)!
  m.merge(revolve([(2.0, -16.0), (11.5, -8.0), (13.0, 0.0), (10.5, 9.0), (3.0, 15.0)],
                  sides=8, axis="x", bone="knot", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  # Blazing white-violet targeting eye facing +x + dorsal crest fin along +z!
  m.merge(revolve([(1.0, 9.0), (7.5, 13.5), (2.0, 18.5)], sides=8, axis="x",
                  bone="knot", part=MAT_CORE_W, smooth=True, importance=2.4))
  m.merge(quad_strip([(-10.0, 0.0, 11.0), (8.0, 0.0, 10.0)],
                     [(-16.0, 0.0, 24.0), (2.0, 0.0, 20.0)],
                     bone="knot", part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=1.6))

  # Symmetric pair of curved floating obsidian turret-shield petals (spanning y = -30..+30 m)!
  for sgn, wbone in ((1.0, "wing_l"), (-1.0, "wing_r")):
    pm = quad_strip(
        [( 14.0, sgn * 13.0,  6.0), ( 22.0, sgn * 28.0,  2.0)],
        [(-12.0, sgn * 13.0, -6.0), ( -6.0, sgn * 28.0, -4.0)],
        bone=wbone, part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=2.2,
    )
    pm.ensure_outward_from((0.0, 0.0, 0.0))
    m.merge(pm)
    m.merge(rod((6.0, sgn * 14.0, 0.0), (20.0, sgn * 24.0, 0.0), r0=2.2, r1=0.8, sides=4,
                bone=wbone, part=MAT_PAINT, flags=TRI_SHINY, smooth=True))

  flutter_poses = []
  for k in range(4):
    ph = 2.0 * math.pi * k / 4.0
    flutter_poses.append({
        "wing_l": (12.0 * math.sin(ph), 0.0, 6.0 * math.cos(ph)),
        "wing_r": (-12.0 * math.sin(ph), 0.0, -6.0 * math.cos(ph)),
    })
  tags = [TagDef("knot", "knot", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0))]
  return Figure("kite_bow", m, sk, _paint_crown, [AnimDef("flutter", flutter_poses, ticks=7, loop=True)],
                tags=tags, skin_size=64, radius=31.0, height=28.0)
