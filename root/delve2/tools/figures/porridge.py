"""Sculpt and animate `porridge`: a steaming, bubbling heap the colour of oats.

Built as a lumpy multi-ring mound with a thin creased skin skirt and four bulging bubble
domes on top. Animations use both bone motion and squash/stretch/bubble vertex
deformations for crawling, drawing up (0.7 s telegraph), lunging, splashing, boiling,
and cooling into a flat dull crust.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    revolve, stone, sample_keyframes,
    fbm3, voronoi3, smoothstep,
)

PART_BODY = 1
PART_RIM = 2
PART_BUBBLE = 3


def build():
  """Construct the `porridge` creature Figure (~210 triangles)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.22))
  sk.add("top", "body", (0.0, 0.0, 0.44))
  sk.add("b0", "top", (0.14, 0.08, 0.50))
  sk.add("b1", "top", (-0.12, 0.14, 0.47))
  sk.add("b2", "top", (-0.10, -0.15, 0.46))
  sk.add("b3", "top", (0.10, -0.14, 0.48))

  m = Mesh()

  # Lumpy oat heap: revolved profile deformed with organic asymmetry so it never looks lathe-turned.
  profile = [
      (0.47, 0.00),
      (0.49, 0.06),
      (0.45, 0.16),
      (0.39, 0.30),
      (0.28, 0.46),
      (0.14, 0.56),
      (0.01, 0.60),
  ]
  ring_bones = [
      [("root", 0.75), ("body", 0.25)],
      [("root", 0.45), ("body", 0.55)],
      "body",
      [("body", 0.65), ("top", 0.35)],
      [("body", 0.30), ("top", 0.70)],
      "top",
      "top",
  ]
  heap = revolve(profile, sides=10, cap_start=True, cap_end=False,
                 ring_bones=ring_bones, part=PART_BODY, importance=1.2, smooth=True)

  def lump_deform(p, idx):
    """Shape the base heap into an uneven slumped mound with a scalloped lower apron."""
    x, y, z = p
    ang = math.atan2(y, x)
    # Uneven slumped heap (slightly pushed forward along +x, scalloped lower apron).
    apron = 1.0 + 0.12 * math.sin(3.0 * ang + 0.4) + 0.08 * math.cos(5.0 * ang - 0.7)
    x_new = x * apron + (0.04 * smoothstep(0.1, 0.5, z))
    y_new = y * apron
    z_new = z + (0.03 * math.sin(2.0 * ang + 0.8) * smoothstep(0.05, 0.35, z))
    return (x_new, y_new, max(0.0, z_new))

  heap.deform(lump_deform)
  m.merge(heap)

  # Four porridge bubbles on the upper dome (swell and burst in boil/draw_up, vanish in crust).
  bub_specs = [
      ("b0", (0.16, 0.09, 0.50), (0.14, 0.13, 0.115), 11),
      ("b1", (-0.13, 0.15, 0.47), (0.13, 0.125, 0.105), 22),
      ("b2", (-0.11, -0.15, 0.46), (0.125, 0.12, 0.10), 33),
      ("b3", (0.11, -0.14, 0.48), (0.115, 0.115, 0.095), 44),
  ]
  for bname, ctr, rad, sd in bub_specs:
    m.merge(stone(center=ctr, radii=rad, seed=sd, npts=8, jitter=0.06,
                  bone=bname, part=PART_BUBBLE, importance=1.4, smooth=True))

  tags = [
      TagDef("eyes", "top", (0.30, 0.0, 0.36), (1.0, 0.0, 0.0)),
      TagDef("core", "body", (0.0, 0.0, 0.28), (1.0, 0.0, 0.0)),
  ]

  def paint(P, N, part, hidden):
    """Shade the Porridge's lumpy warm oat surface and glistening bubbles."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)

    n_oat = fbm3(P, scale=11.0, octaves=3, seed=5)
    n_grain = fbm3(P, scale=28.0, octaves=2, seed=29)
    _, edge_d, cid = voronoi3(P, scale=15.0, seed=19)

    # Warm cream-ochre oat porridge base with oatmeal flake specks & skin folds!
    oat_base = np.array([0.66, 0.57, 0.41])
    flake = (cid[:, None] - 0.5) * np.array([0.16, 0.14, 0.10])
    skin_wrinkle = np.sin(P[:, 2] * 26.0 + n_oat * 7.5) * 0.06
    rgb[:] = oat_base + flake + (n_oat[:, None] - 0.5) * 0.14 + skin_wrinkle[:, None]

    # Slightly darker cooked skin crust near the lower rim and creases.
    rim_dark = 1.0 - smoothstep(0.02, 0.18, P[:, 2])
    rgb = rgb * (1.0 - 0.24 * rim_dark[:, None]) + np.array([0.42, 0.33, 0.22]) * (0.24 * rim_dark[:, None])
    # Fine porridge skin cracks.
    crack = 1.0 - smoothstep(0.015, 0.065, edge_d)
    rgb *= (1.0 - 0.18 * crack[:, None]) * (1.0 - 0.26 * hidden[:, None])

    # Hot steamy bubbles: slightly paler creamy centre with a warm faint hot glow at top!
    is_b = (part == PART_BUBBLE)
    b_col = np.array([0.78, 0.69, 0.50]) + (n_grain[:, None] - 0.5) * 0.08
    rgb[is_b] = b_col[is_b]
    hot_tip = is_b & (N[:, 2] > 0.55)
    rgb[hot_tip] = np.array([0.88, 0.78, 0.56])
    shine[hot_tip] = 16  # gentle warm glow suggesting heat inside

    return np.clip(rgb, 0.0, 1.0), shine

  def _squash_deform(sx, sy, sz, lean_x=0.0, wob=0.0):
    """Create a vertex deformation closure that squashes, leans, and wobbles the porridge body."""
    def fn(v, _pose):
      """Apply the configured squash, forward lean, and height-dependent wobble to vertices."""
      out = v.copy()
      z = out[:, 2]
      out[:, 0] = out[:, 0] * sx + lean_x * smoothstep(0.0, 0.55, z) + wob * np.sin(z * 10.0)
      out[:, 1] = out[:, 1] * sy
      out[:, 2] = np.maximum(0.0, z * sz)
      return out
    return fn

  def bub_pulse(ph, amp=0.045):
    """Return phased vertical offsets for the four surface bubbles at phase `ph`."""
    return {
        "b0.pos": (0, 0, math.sin(ph) * amp),
        "b1.pos": (0, 0, math.sin(ph + 1.6) * amp),
        "b2.pos": (0, 0, math.sin(ph + 3.1) * amp),
        "b3.pos": (0, 0, math.sin(ph + 4.7) * amp),
    }

  # 1. rest° (6f): gentle simmering throb & bubbling.
  rest_poses = []
  for i in range(6):
    ph = 2.0 * math.pi * i / 6.0
    s = math.sin(ph)
    p = bub_pulse(ph, 0.035)
    p["deform"] = _squash_deform(1.0 + 0.04 * s, 1.0 + 0.04 * s, 1.0 - 0.06 * s)
    rest_poses.append(p)

  # 2. crawl° (8f): inchworm slither — stretches forward low, then pulls rear up high!
  crawl_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s, c = math.sin(ph), math.cos(ph)
    p = bub_pulse(ph, 0.03)
    p["body.pos"] = (s * 0.09, 0.0, max(0.0, -s) * 0.06)
    p["top"] = (0, s * 16.0, 0)
    p["deform"] = _squash_deform(1.0 + 0.24 * s, 1.0 - 0.14 * s, 1.0 - 0.18 * s, lean_x=0.12 * c)
    crawl_poses.append(p)

  # 3. draw_up (8f, ticks=5 => 0.67s): unmistakable 0.7 s telegraph!
  # Gathers narrow and tall like a rising wave before hurling itself!
  draw_up_poses = []
  for i in range(8):
    u = i / 7.0
    t = u * u * (3.0 - 2.0 * u)
    wob = math.sin(i * 2.5) * 0.025 * t
    p = bub_pulse(i * 1.1, 0.05)
    p["body.pos"] = (-0.08 * t, 0.0, 0.12 * t)
    p["top"] = (0, -18.0 * t, 0)
    p["deform"] = _squash_deform(1.0 - 0.26 * t, 1.0 - 0.26 * t, 1.0 + 0.58 * t, lean_x=-0.10 * t, wob=wob)
    draw_up_poses.append(p)

  # 4. throw (7f): hurls itself forward in a stretched blob arc!
  throw_specs = [
      (0.76, 0.76, 1.52, -0.10, (0.0, 0.0, 0.08)),
      (1.38, 0.74, 0.88, 0.28, (0.12, 0.0, 0.22)),
      (1.52, 0.70, 0.74, 0.36, (0.20, 0.0, 0.30)),
      (1.42, 0.76, 0.78, 0.30, (0.16, 0.0, 0.20)),
      (1.26, 1.24, 0.58, 0.12, (0.06, 0.0, 0.00)),
      (1.12, 1.12, 0.84, 0.04, (0.0, 0.0, 0.00)),
      (1.00, 1.00, 1.00, 0.00, (0.0, 0.0, 0.00)),
  ]
  throw_poses = []
  for sx, sy, sz, lx, rp in throw_specs:
    throw_poses.append({
        "root_pos": rp,
        "deform": _squash_deform(sx, sy, sz, lean_x=lx),
    })

  # 5. splash (6f): splats wide and pancake-flat, then oozes back up.
  splash_specs = [
      (1.05, 1.05, 0.88),
      (1.56, 1.56, 0.34),
      (1.62, 1.62, 0.28),
      (1.38, 1.38, 0.52),
      (1.14, 1.14, 0.84),
      (1.00, 1.00, 1.00),
  ]
  splash_poses = []
  for sx, sy, sz in splash_specs:
    splash_poses.append({
        "b0.pos": (0, 0, -0.06 * (sx - 1.0)),
        "b1.pos": (0, 0, -0.06 * (sx - 1.0)),
        "b2.pos": (0, 0, -0.06 * (sx - 1.0)),
        "b3.pos": (0, 0, -0.06 * (sx - 1.0)),
        "deform": _squash_deform(sx, sy, sz),
    })

  # 6. boil° (8f): swells furiously with huge popping bubbles!
  boil_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s = math.sin(ph)
    p = bub_pulse(ph * 2.0, 0.085)
    p["deform"] = _squash_deform(1.14 + 0.10 * s, 1.14 + 0.10 * s, 1.16 - 0.12 * s,
                                 wob=0.025 * math.cos(ph * 2.0))
    boil_poses.append(p)

  # 7. crust° (4f): cooled to pudding — completely settled, flat, still!
  crust_poses = []
  for _ in range(4):
    crust_poses.append({
        "b0.pos": (0, 0, -0.11), "b1.pos": (0, 0, -0.11),
        "b2.pos": (0, 0, -0.11), "b3.pos": (0, 0, -0.11),
        "deform": _squash_deform(1.24, 1.24, 0.44),
    })

  # 8. melt (6f): softens and rises back from crust to warm porridge.
  melt_poses = []
  for i in range(6):
    t = i / 5.0
    melt_poses.append({
        "b0.pos": (0, 0, -0.11 * (1.0 - t)),
        "b1.pos": (0, 0, -0.11 * (1.0 - t)),
        "b2.pos": (0, 0, -0.11 * (1.0 - t)),
        "b3.pos": (0, 0, -0.11 * (1.0 - t)),
        "deform": _squash_deform(1.24 - 0.24 * t, 1.24 - 0.24 * t, 0.44 + 0.56 * t),
    })

  anims = [
      AnimDef("rest", rest_poses, ticks=8, loop=True),
      AnimDef("crawl", crawl_poses, ticks=5, loop=True, events=[2, 6]),
      AnimDef("draw_up", draw_up_poses, ticks=5, loop=False, events=[0, 7]),
      AnimDef("throw", throw_poses, ticks=4, loop=False, events=[2, 4]),
      AnimDef("splash", splash_poses, ticks=5, loop=False, events=[1]),
      AnimDef("boil", boil_poses, ticks=4, loop=True),
      AnimDef("crust", crust_poses, ticks=12, loop=True),
      AnimDef("melt", melt_poses, ticks=6, loop=False),
  ]

  return Figure(
      name="porridge",
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=128,
      radius=0.45,
      height=0.60,
  )
