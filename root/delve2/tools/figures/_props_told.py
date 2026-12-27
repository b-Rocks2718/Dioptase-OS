"""Shared procedural builders for the things of the told places (Sea, Wood, House, Small Place).

Covers swing, boat, lighthouse_lamp, toy_block, giant_shell, spinning_top, teapot,
bowl, cup, chair, table, standing_lamp, curtains, rag_rug, door_leaf, coat_hook,
bed_stone, bed_child, bed_coat, mushroom, fern, and root — compact 64x64 skins, 30..130 tris.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    box, wedge, slab, rod, stone, revolve, loft_path,
    fbm3, smoothstep,
)


def _paint_told(P, N, part, hidden):
  """Told-places palette:
  1=wood/oak, 2=pale stone/marble, 3=faded rose/fabric, 4=porcelain/cream,
  5=dark slate/iron, 6=glowing lamp/gold, 7=violet moss/mushroom, 8=coral/painted toy.
  """
  k = len(P)
  rgb = np.zeros((k, 3), dtype=np.float64)
  shine = np.zeros(k, dtype=np.uint8)
  n1 = fbm3(P, scale=4.5, octaves=3, seed=37)
  n2 = fbm3(P, scale=16.0, octaves=2, seed=83)

  rgb[:] = np.array([0.48, 0.35, 0.24]) + (n1[:, None] - 0.5) * 0.12
  rgb[part == 2] = np.array([0.68, 0.70, 0.68]) + (n1[part == 2, None] - 0.5) * 0.12
  rgb[part == 3] = np.array([0.66, 0.44, 0.46]) + (n1[part == 3, None] - 0.5) * 0.12
  rgb[part == 4] = np.array([0.84, 0.81, 0.75]) + (n2[part == 4, None] - 0.5) * 0.08
  rgb[part == 5] = np.array([0.28, 0.30, 0.35]) + (n1[part == 5, None] - 0.5) * 0.10
  is_gl = (part == 6)
  rgb[is_gl] = np.array([0.52, 0.92, 0.84])
  shine[is_gl] = 28
  is_ms = (part == 7)
  rgb[is_ms] = np.array([0.54, 0.36, 0.78]) + (n2[is_ms, None] - 0.5) * 0.12
  shine[is_ms] = 16
  rgb[part == 8] = np.array([0.74, 0.52, 0.34]) + (n1[part == 8, None] - 0.5) * 0.14

  non_g = ~(is_gl | is_ms)
  rgb[non_g] *= (1.0 - 0.24 * hidden[non_g, None])
  return np.clip(rgb, 0.0, 1.0), shine


def build_swing():
  """Hanging wooden swing on two ropes (`rest`, `swing`, ~56 tris)."""
  sk = Skeleton()
  sk.add("sw", "root", (0, 0, 2.40))
  m = Mesh()
  m.merge(box(center=(0, 0, 0.42), size=(0.34, 0.78, 0.06), bone="sw", part=1, smooth=True))
  for sy in (-0.34, 0.34):
    m.merge(rod((0, sy, 2.40), (0, sy, 0.44), r0=0.018, r1=0.018, sides=4, bone="sw", part=4, smooth=True))
  sw = [{"sw": (0, math.sin(2 * math.pi * i / 8) * 26.0, 0)} for i in range(8)]
  return Figure("swing", m, sk, _paint_told,
                [AnimDef("rest", [{}], ticks=30, loop=True), AnimDef("swing", sw, ticks=6, loop=True)],
                skin_size=64, radius=0.50, height=2.40)


def build_boat():
  """Small carved wooden rowboat (~76 tris)."""
  sk = Skeleton()
  m = Mesh()
  path = [(-1.35, 0, 0.28), (-0.75, 0, 0.24), (0.0, 0, 0.22), (0.75, 0, 0.24), (1.35, 0, 0.34)]
  profs = [(0.08, 0.16, 6), (0.48, 0.24, 6), (0.62, 0.26, 6), (0.48, 0.24, 6), (0.06, 0.20, 6)]
  m.merge(loft_path(path, profs, up_hint=(0, 0, 1), part=1, smooth=True))
  m.merge(box(center=(0, 0, 0.38), size=(0.24, 1.05, 0.05), part=1, smooth=True))
  return Figure("boat", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=1.35, height=0.52)


def build_lighthouse_lamp():
  """Turning turquoise lighthouse lens lamp (`turn`, ~92 tris)."""
  sk = Skeleton()
  sk.add("lens", "root", (0, 0, 0.80))
  m = Mesh()
  m.merge(revolve([(0.52, 0.0), (0.46, 0.24), (0.46, 0.42)], sides=8, part=5, smooth=True))
  m.merge(revolve([(0.34, 0.42), (0.38, 0.78), (0.34, 1.14)], sides=8, bone="lens", part=6, importance=2.4, smooth=False))
  m.merge(revolve([(0.50, 1.14), (0.42, 1.38), (0.04, 1.56)], sides=8, part=5, smooth=True))
  # Rotating lens beam frame bars.
  for ang in (0, 120, 240):
    r = math.radians(ang)
    m.merge(rod((math.cos(r)*0.40, math.sin(r)*0.40, 0.42), (math.cos(r)*0.40, math.sin(r)*0.40, 1.14),
                r0=0.03, r1=0.03, sides=4, bone="lens", part=5, smooth=True))
  turn = [{"lens": (0, 0, i * 36.0)} for i in range(10)]
  return Figure("lighthouse_lamp", m, sk, _paint_told, [AnimDef("turn", turn, ticks=6, loop=True)],
                tags=[TagDef("lamp", "lens", (0.38, 0, 0.78), (1, 0, 0))],
                skin_size=64, radius=0.55, height=1.56)


def build_toy_block():
  """Giant hut-sized painted wooden alphabet block (~36 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 1.10), size=(2.20, 2.20, 2.20), part=8, importance=2.0, smooth=False))
  m.merge(box(center=(0, 0, 1.10), size=(2.26, 1.76, 1.76), part=4, smooth=False))
  m.merge(box(center=(0, 0, 1.10), size=(1.76, 2.26, 1.76), part=3, smooth=False))
  return Figure("toy_block", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=1.50, height=2.20)


def build_giant_shell():
  """Spiral marble sea shell (~78 tris)."""
  sk = Skeleton()
  m = Mesh()
  pts, profs = [], []
  for i in range(9):
    ang = i * 0.75
    r = 0.14 + 0.10 * i
    pts.append((math.cos(ang) * r * 0.5, math.sin(ang) * r * 0.5, 0.15 + i * 0.12))
    profs.append((0.06 + i * 0.075, 0.06 + i * 0.070, 6))
  m.merge(loft_path(pts, profs, up_hint=(0, 0, 1), part=2, importance=1.6, smooth=True))
  return Figure("giant_shell", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.85, height=1.25)


def build_spinning_top():
  """Painted wooden spinning top (`rest`, `spin`, ~64 tris)."""
  sk = Skeleton()
  sk.add("top", "root", (0, 0, 0.0))
  m = Mesh()
  prof = [(0.01, 0.0), (0.34, 0.36), (0.40, 0.50), (0.36, 0.60), (0.06, 0.66), (0.05, 0.84), (0.02, 0.86)]
  m.merge(revolve(prof, sides=8, bone="top", part=8, importance=1.6, smooth=True))
  m.merge(revolve([(0.41, 0.46), (0.41, 0.54)], sides=8, cap_start=False, cap_end=False, bone="top", part=3, smooth=True))
  spin = [{"top": (math.sin(2*math.pi*i/10)*6, math.cos(2*math.pi*i/10)*6, i * 36.0)} for i in range(10)]
  return Figure("spinning_top", m, sk, _paint_told,
                [AnimDef("rest", [{"top": (24, 0, 0), "ground_z": 0.0}], ticks=30, loop=True),
                 AnimDef("spin", spin, ticks=2, loop=True)],
                skin_size=64, radius=0.42, height=0.86)


def build_teapot():
  """Porcelain tea-party teapot with spout and handle (~88 tris)."""
  sk = Skeleton()
  m = Mesh()
  prof = [(0.14, 0.0), (0.22, 0.14), (0.20, 0.28), (0.12, 0.34), (0.14, 0.38), (0.04, 0.44)]
  m.merge(revolve(prof, sides=8, part=4, importance=1.8, smooth=True))
  m.merge(rod((0.18, 0, 0.14), (0.36, 0, 0.34), r0=0.04, r1=0.024, sides=5, part=4, smooth=True))
  m.merge(rod((-0.18, 0, 0.28), (-0.32, 0, 0.22), r0=0.024, r1=0.024, sides=4, part=3, smooth=True))
  m.merge(rod((-0.32, 0, 0.22), (-0.18, 0, 0.10), r0=0.024, r1=0.024, sides=4, part=3, smooth=True))
  return Figure("teapot", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.36, height=0.45)


def build_bowl():
  """Porcelain porridge bowl (~48 tris)."""
  sk = Skeleton()
  m = Mesh()
  prof = [(0.12, 0.0), (0.20, 0.12), (0.22, 0.18), (0.19, 0.18), (0.15, 0.06)]
  m.merge(revolve(prof, sides=8, part=4, smooth=True))
  return Figure("bowl", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.22, height=0.18)


def build_cup():
  """Porcelain tea cup with small handle (~52 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(revolve([(0.06, 0.0), (0.09, 0.12), (0.08, 0.12), (0.06, 0.02)], sides=7, part=4, smooth=True))
  m.merge(rod((-0.08, 0, 0.09), (-0.13, 0, 0.06), r0=0.014, r1=0.014, sides=4, part=3, smooth=True))
  m.merge(rod((-0.13, 0, 0.06), (-0.07, 0, 0.03), r0=0.014, r1=0.014, sides=4, part=3, smooth=True))
  return Figure("cup", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.13, height=0.13)


def build_chair():
  """High-backed House dining chair (scalable by engine to 3 sizes, ~68 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.48), size=(0.50, 0.50, 0.06), part=1, smooth=True))
  for sx in (-0.21, 0.21):
    for sy in (-0.21, 0.21):
      h = 1.12 if sx < 0 else 0.48
      m.merge(box(center=(sx, sy, h * 0.5), size=(0.06, 0.06, h), part=1, smooth=True))
  m.merge(box(center=(-0.21, 0, 0.96), size=(0.05, 0.46, 0.26), part=3, smooth=True))
  return Figure("chair", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.35, height=1.12)


def build_table():
  """House tea-party table (scalable by engine to 3 sizes, ~60 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.78), size=(1.50, 0.95, 0.08), part=1, importance=1.6, smooth=True))
  for sx in (-0.64, 0.64):
    for sy in (-0.38, 0.38):
      m.merge(box(center=(sx, sy, 0.38), size=(0.09, 0.09, 0.76), part=1, smooth=True))
  return Figure("table", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.90, height=0.82)


def build_standing_lamp():
  """House standing floor lamp with warm fabric shade (`on`, `off`, ~74 tris)."""
  sk = Skeleton()
  sk.add("bulb", "root", (0, 0, 1.56))
  m = Mesh()
  m.merge(revolve([(0.24, 0.0), (0.20, 0.08), (0.04, 0.14), (0.03, 1.52)], sides=6, part=1, smooth=True))
  m.merge(revolve([(0.34, 1.38), (0.20, 1.78)], sides=8, cap_start=False, cap_end=False,
                  part=3, flags=1, importance=1.8, smooth=True))
  m.merge(stone(center=(0, 0, 1.56), radii=(0.08, 0.08, 0.10), seed=5, npts=7,
                bone="bulb", part=6, importance=2.0, smooth=True))
  return Figure("standing_lamp", m, sk, _paint_told,
                [AnimDef("on", [{}], ticks=30, loop=True),
                 AnimDef("off", [{"bulb.pos": (0, 0, -1.48)}], ticks=30, loop=True)],
                tags=[TagDef("lamp", "bulb", (0, 0, 1.56), (0, 0, 1))],
                skin_size=64, radius=0.34, height=1.80)


def build_curtains():
  """Tall pleated faded-rose House window curtains (~64 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(rod((0, -0.95, 2.35), (0, 0.95, 2.35), r0=0.03, r1=0.03, sides=5, part=1, smooth=True))
  for sgn in (-1.0, 1.0):
    m.merge(wedge(center=(0, sgn * 0.62, 1.20), size=(0.14, 0.56, 2.30),
                  top_scale=(0.85, 0.72), part=3, importance=1.6, smooth=True))
  return Figure("curtains", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.95, height=2.38)


def build_rag_rug():
  """Braided oval House rag rug (~36 tris)."""
  sk = Skeleton()
  m = Mesh()
  rug = revolve([(0.02, 0.025), (0.70, 0.025), (0.85, 0.005)], sides=10, part=3, importance=2.0, smooth=True)
  rug.deform(lambda p, _: (p[0] * 1.35, p[1], p[2]))
  m.merge(rug)
  return Figure("rag_rug", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=1.15, height=0.04)


def build_door_leaf():
  """Tall House panel door leaf hinged on -y edge (`closed`, `open`, ~48 tris)."""
  sk = Skeleton()
  sk.add("leaf", "root", (0.0, -0.55, 1.15))
  m = Mesh()
  m.merge(box(center=(0, 0, 1.15), size=(0.09, 1.10, 2.30), bone="leaf", part=1, importance=1.8, smooth=False))
  m.merge(box(center=(0.06, 0.42, 1.02), size=(0.06, 0.06, 0.06), bone="leaf", part=6, smooth=True))
  open_p = [{"leaf": (0, 0, i * 22.5)} for i in range(5)]
  return Figure("door_leaf", m, sk, _paint_told,
                [AnimDef("closed", [{}], ticks=30, loop=True), AnimDef("open", open_p, ticks=5, loop=False)],
                skin_size=64, radius=0.60, height=2.30)


def build_coat_hook():
  """Empty wooden coat hook on a wall plaque (with clean space below, ~34 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0.02, 0, 0.0), size=(0.04, 0.22, 0.30), part=1, smooth=True))
  m.merge(rod((0.04, 0, -0.02), (0.16, 0, -0.02), r0=0.018, r1=0.016, sides=4, part=5, smooth=True))
  m.merge(rod((0.16, 0, -0.02), (0.18, 0, 0.08), r0=0.016, r1=0.012, sides=4, part=5, smooth=True))
  return Figure("coat_hook", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.20, height=0.30)


def build_bed_stone():
  """Carved stone bed with a stone pillow (save point, ~60 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.24), size=(1.95, 0.96, 0.48), part=2, importance=1.6, smooth=False))
  m.merge(stone(center=(-0.68, 0, 0.56), radii=(0.22, 0.36, 0.10), seed=4, npts=9, part=2, smooth=True))
  return Figure("bed_stone", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=1.05, height=0.66)


def build_bed_child():
  """Small wooden child's bed with headboard and soft blanket (~76 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.26), size=(1.36, 0.76, 0.20), part=1, smooth=True))
  m.merge(box(center=(-0.66, 0, 0.52), size=(0.08, 0.78, 0.72), part=1, smooth=True))
  m.merge(box(center=(0.66, 0, 0.38), size=(0.08, 0.78, 0.44), part=1, smooth=True))
  m.merge(box(center=(0.06, 0, 0.40), size=(1.16, 0.72, 0.14), part=3, importance=1.6, smooth=True))
  m.merge(stone(center=(-0.44, 0, 0.48), radii=(0.15, 0.26, 0.08), seed=9, npts=8, part=4, smooth=True))
  return Figure("bed_child", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.75, height=0.88)


def build_bed_coat():
  """Very small bed draped carefully with an oversized worn coat (~82 tris)."""
  sk = Skeleton()
  m = Mesh()
  # Very small stone/wood pallet frame.
  m.merge(box(center=(0, 0, 0.14), size=(1.18, 0.68, 0.28), part=2, smooth=True))
  # Folded heavy coat laid gently over the bed (soft draped mound + collar fold).
  coat = stone(center=(0.02, 0, 0.36), radii=(0.56, 0.36, 0.14), seed=19, npts=12,
               flatten_bottom=0.45, part=5, importance=2.2, smooth=True)
  m.merge(coat)
  m.merge(wedge(center=(-0.38, 0, 0.43), size=(0.24, 0.44, 0.12), top_scale=(0.8, 0.8),
                part=5, importance=1.6, smooth=True))
  return Figure("bed_coat", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.65, height=0.52)


def build_mushroom():
  """Cluster of three pale-violet Wood mushrooms (~74 tris)."""
  sk = Skeleton()
  m = Mesh()
  for cx, cy, h, r in ((0.0, 0.0, 0.38, 0.22), (0.20, 0.14, 0.24, 0.14), (-0.16, 0.16, 0.20, 0.12)):
    m.merge(rod((cx, cy, 0.0), (cx, cy, h * 0.72), r0=r * 0.28, r1=r * 0.20, sides=5, part=4, smooth=True))
    m.merge(revolve([(r, h * 0.68), (r * 0.72, h * 0.90), (0.01, h)], sides=7,
                    center=(cx, cy, 0.0), part=7, importance=1.6, smooth=True))
  return Figure("mushroom", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.34, height=0.40)


def build_fern():
  """Rosette of five flat slate fern fronds (~60 tris)."""
  sk = Skeleton()
  m = Mesh()
  for k in range(5):
    ang = 2.0 * math.pi * k / 5.0
    dx, dy = math.cos(ang), math.sin(ang)
    p0 = (dx * 0.04, dy * 0.04, 0.02)
    p1 = (dx * 0.36, dy * 0.36, 0.30)
    p2 = (dx * 0.66, dy * 0.66, 0.20)
    m.merge(slab(p0, p1, w0=0.06, t0=0.02, w1=0.14, t1=0.015, up_hint=(0, 0, 1), part=5, smooth=True))
    m.merge(slab(p1, p2, w0=0.14, t0=0.015, w1=0.02, t1=0.01, up_hint=(0, 0, 1), part=5, smooth=True))
  return Figure("fern", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.68, height=0.35)


def build_root():
  """Twisted arching black-bark Wood root (~64 tris)."""
  sk = Skeleton()
  m = Mesh()
  pts = [(-1.1, 0.0, 0.0), (-0.5, 0.14, 0.32), (0.1, -0.08, 0.42), (0.65, 0.10, 0.22), (1.15, 0.0, 0.0)]
  profs = [(0.16, 0.15, 5), (0.14, 0.13, 5), (0.12, 0.11, 5), (0.09, 0.09, 5), (0.04, 0.04, 5)]
  m.merge(loft_path(pts, profs, up_hint=(0, 0, 1), part=5, smooth=True))
  return Figure("root", m, sk, _paint_told, [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=1.15, height=0.50)


def build_seed():
  """Hard round dark-wood seed half-buried in the Wood floor (AFTER grows a tree, ~42 tris)."""
  sk = Skeleton()
  sk.add("pod", "root", (0, 0, 0.16))
  m = Mesh()
  m.merge(stone(center=(0, 0, 0.17), radii=(0.24, 0.21, 0.19), seed=13, npts=10,
                flatten_bottom=0.35, bone="pod", part=5, importance=1.6, smooth=True))
  # Faint glowing emerald-violet germination seam along the top!
  m.merge(rod((-0.08, 0, 0.30), (0.10, 0, 0.37), r0=0.04, r1=0.015, sides=4,
              bone="pod", part=7, importance=1.8, smooth=True))
  throb = [{"pod.pos": (0, 0, math.sin(2 * math.pi * i / 4) * 0.015),
            "scale": (1.0 + math.sin(2 * math.pi * i / 4) * 0.04,
                      1.0 + math.sin(2 * math.pi * i / 4) * 0.04,
                      1.0 - math.sin(2 * math.pi * i / 4) * 0.04)} for i in range(4)]
  return Figure("seed", m, sk, _paint_told,
                [AnimDef("rest", [{}], ticks=30, loop=True),
                 AnimDef("sprout", throb, ticks=6, loop=True)],
                skin_size=64, radius=0.26, height=0.38)


def build_sapling():
  """Young 2.4 m three-fingered hand-tree sapling (intermediate AFTER growth, ~92 tris)."""
  sk = Skeleton()
  sk.add("stem", "root", (0, 0, 0.3))
  sk.add("hand", "stem", (0, 0, 1.55))
  m = Mesh()
  m.merge(loft_path([(0, 0, 0.0), (0, 0, 0.75), (0, 0, 1.55)],
                    [(0.28, 0.28, 6), (0.19, 0.19, 6), (0.16, 0.18, 6)],
                    up_hint=(1, 0, 0), bone="stem", part=5, smooth=True))
  m.merge(wedge(center=(0, 0, 1.72), size=(0.22, 0.56, 0.34), top_scale=(0.85, 1.05),
                bone="hand", part=1, smooth=True))
  for fy, fh in ((-0.20, 2.36), (0.0, 2.48), (0.20, 2.34)):
    m.merge(rod((0, fy, 1.85), (0.04, fy * 1.45, fh), r0=0.065, r1=0.025, sides=4,
                bone="hand", part=1, smooth=True))
  sway = [{"stem": (math.sin(2 * math.pi * i / 6) * 6, 0, 0),
           "hand": (math.sin(2 * math.pi * i / 6 - 0.5) * 8, 0, 0)} for i in range(6)]
  return Figure("sapling", m, sk, _paint_told,
                [AnimDef("rest", sway, ticks=10, loop=True)],
                skin_size=64, radius=0.45, height=2.48)


def build_sun_spike():
  """Fallen 1.9 m emerald-gold ray spike of the sun (BEFORE sends it flying home, ~44 tris)."""
  sk = Skeleton()
  sk.add("sp", "root", (0, 0, 0.25))
  m = Mesh()
  # Main faceted glowing crystal blade + dark fractured base collar.
  m.merge(rod((0, 0, 0.04), (0.18, 0.04, 1.88), r0=0.22, r1=0.02, sides=5,
              bone="sp", part=6, importance=2.2, smooth=False))
  m.merge(stone(center=(-0.02, 0, 0.14), radii=(0.28, 0.26, 0.16), seed=21, npts=8,
                flatten_bottom=0.4, bone="sp", part=5, smooth=True))
  rise = [{"sp.pos": (0, 0, i * 0.30), "sp": (0, 0, i * 30.0)} for i in range(6)]
  return Figure("sun_spike", m, sk, _paint_told,
                [AnimDef("rest", [{"sp": (0, 26, 0), "ground_z": 0.0}], ticks=30, loop=True),
                 AnimDef("rise", rise, ticks=5, loop=False)],
                tags=[TagDef("core", "sp", (0.10, 0, 0.95), (0, 0, 1))],
                skin_size=64, radius=0.35, height=1.90)
