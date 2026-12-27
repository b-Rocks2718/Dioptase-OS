"""Shared procedural builders for the things of the Order (Halls of Answer props).

Includes candlestick, chandelier, lectern, bench, pallet, tablet, book, bell_stand,
censer, broom, and font — all compact 64x64 skins and 30..130 triangles.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    box, wedge, slab, rod, stone, revolve, loft_path,
    fbm3, smoothstep,
)


def _paint_order(P, N, part, hidden):
  """Order palette: 1=limestone, 2=gold, 3=indigo cloth, 4=dark wood, 5=wax, 6=flame, 7=slate, 8=straw."""
  k = len(P)
  rgb = np.zeros((k, 3), dtype=np.float64)
  shine = np.zeros(k, dtype=np.uint8)
  n1 = fbm3(P, scale=5.5, octaves=3, seed=29)
  n2 = fbm3(P, scale=18.0, octaves=2, seed=71)

  # 1: pale Order limestone.
  rgb[:] = np.array([0.62, 0.60, 0.54]) + (n1[:, None] - 0.5) * 0.12
  # 2: gold leaf / brass (glimmers softly at least light 16).
  is_gd = (part == 2)
  rgb[is_gd] = np.array([0.84, 0.68, 0.24]) + (n2[is_gd, None] - 0.5) * 0.10
  shine[is_gd] = 16
  # 3: deep indigo cloth / binding.
  is_in = (part == 3)
  rgb[is_in] = np.array([0.23, 0.24, 0.46]) + (n1[is_in, None] - 0.5) * 0.10
  # 4: dark cathedral oak.
  is_wd = (part == 4)
  grain = np.sin(P[:, 0] * 30.0 + n1 * 5.0) * 0.04
  rgb[is_wd] = np.array([0.34, 0.24, 0.17]) + grain[is_wd, None]
  # 5: beeswax candle / parchment pages.
  is_wx = (part == 5)
  rgb[is_wx] = np.array([0.82, 0.77, 0.63]) + (n2[is_wx, None] - 0.5) * 0.06
  # 6: candle flame (glows bright warm amber).
  is_fl = (part == 6)
  rgb[is_fl] = np.array([1.0, 0.80, 0.34])
  shine[is_fl] = 31
  # 7: inscribed dark slate tablet (with faint gold runes).
  is_sl = (part == 7)
  rgb[is_sl] = np.array([0.22, 0.24, 0.30]) + (n2[is_sl, None] - 0.5) * 0.06
  rune = is_sl & (N[:, 0] > 0.3) & (np.sin(P[:, 1] * 45.0) * np.sin(P[:, 2] * 45.0) > 0.45)
  rgb[rune] = np.array([0.86, 0.72, 0.28])
  shine[rune] = 20
  # 8: broom straw.
  is_st = (part == 8)
  rgb[is_st] = np.array([0.58, 0.46, 0.26]) + (n2[is_st, None] - 0.5) * 0.12

  non_glow = ~(is_gd | is_fl | rune)
  rgb[non_glow] *= (1.0 - 0.26 * hidden[non_glow, None])
  return np.clip(rgb, 0.0, 1.0), shine


def build_candlestick():
  """Tall gilt floor candlestick with wax taper and flame (`off`, `on`, ~68 tris)."""
  sk = Skeleton()
  sk.add("flame", "root", (0, 0, 1.18))
  m = Mesh()
  prof = [(0.18, 0.0), (0.14, 0.08), (0.04, 0.16), (0.03, 0.82), (0.11, 0.88), (0.04, 0.90)]
  m.merge(revolve(prof, sides=6, part=2, smooth=True))
  m.merge(rod((0, 0, 0.88), (0, 0, 1.14), r0=0.028, r1=0.025, sides=6, part=5, smooth=True))
  m.merge(stone(center=(0, 0, 1.19), radii=(0.022, 0.022, 0.048), seed=3, npts=7,
                bone="flame", part=6, importance=2.2, smooth=True))
  off_p = [{"flame.pos": (0, 0, -0.30)}]
  on_p = [{"flame.pos": (0, 0, math.sin(2 * math.pi * i / 4) * 0.008)} for i in range(4)]
  return Figure("candlestick", m, sk, _paint_order,
                [AnimDef("on", on_p, ticks=6, loop=True), AnimDef("off", off_p, ticks=30, loop=True)],
                tags=[TagDef("lamp", "flame", (0, 0, 1.19), (0, 0, 1))],
                skin_size=64, radius=0.18, height=1.24)


def build_chandelier():
  """Hanging six-candle gilt choir chandelier (~128 tris)."""
  sk = Skeleton()
  sk.add("body", "root", (0, 0, 1.20))
  m = Mesh()
  m.merge(rod((0, 0, 1.20), (0, 0, 0.30), r0=0.028, r1=0.032, sides=5, bone="body", part=2, smooth=True))
  # Ring hoop + 6 candle cups with flames.
  r = 0.52
  for k in range(6):
    a0 = 2.0 * math.pi * k / 6.0
    a1 = 2.0 * math.pi * (k + 1) / 6.0
    p0 = (math.cos(a0) * r, math.sin(a0) * r, 0.32)
    p1 = (math.cos(a1) * r, math.sin(a1) * r, 0.32)
    m.merge(rod(p0, p1, r0=0.024, r1=0.024, sides=4, bone="body", part=2, smooth=True))
    m.merge(rod(p0, (p0[0], p0[1], 0.48), r0=0.025, r1=0.022, sides=4, bone="body", part=5, smooth=True))
    m.merge(rod((p0[0], p0[1], 0.48), (p0[0], p0[1], 0.56), r0=0.022, r1=0.004, sides=4,
                bone="body", part=6, importance=1.8, smooth=True))
  sway = [{"body": (math.sin(2 * math.pi * i / 6) * 4.0, 0, 0)} for i in range(6)]
  return Figure("chandelier", m, sk, _paint_order,
                [AnimDef("rest", sway, ticks=12, loop=True)],
                skin_size=64, radius=0.58, height=1.20)


def build_lectern():
  """Carved oak & gilt choir lectern with sloped reading desk (~68 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(revolve([(0.28, 0.0), (0.24, 0.08), (0.09, 0.16), (0.08, 1.04), (0.14, 1.12)],
                  sides=6, part=4, smooth=True))
  m.merge(wedge(center=(0.04, 0, 1.20), size=(0.48, 0.64, 0.09), top_scale=(0.95, 0.98),
                rot=(0, -28, 0), part=4, importance=1.4, smooth=True))
  m.merge(box(center=(0.21, 0, 1.12), size=(0.05, 0.62, 0.06), rot=(0, -28, 0), part=2, smooth=True))
  return Figure("lectern", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.35, height=1.32)


def build_bench():
  """Long dark oak choir bench (~48 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.46), size=(0.42, 1.80, 0.07), part=4, importance=1.5, smooth=True))
  for sy in (-0.72, 0.72):
    m.merge(box(center=(0, sy, 0.22), size=(0.38, 0.09, 0.44), part=4, smooth=True))
  m.merge(box(center=(0, 0, 0.18), size=(0.08, 1.44, 0.07), part=4, smooth=True))
  return Figure("bench", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.92, height=0.50)


def build_pallet():
  """Order dormitory straw pallet with indigo blanket (bed / save point, ~60 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.09), size=(1.90, 0.86, 0.18), part=8, importance=1.5, smooth=True))
  m.merge(box(center=(0.14, 0, 0.20), size=(1.50, 0.84, 0.06), part=3, importance=1.6, smooth=True))
  m.merge(stone(center=(-0.68, 0, 0.24), radii=(0.18, 0.30, 0.09), seed=15, npts=8,
                jitter=0.05, part=5, importance=1.3, smooth=True))
  return Figure("pallet", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.98, height=0.34)


def build_tablet():
  """Standing inscribed slate tablet in a limestone base (~36 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.08), size=(0.30, 0.56, 0.16), part=1, smooth=True))
  m.merge(wedge(center=(0, 0, 0.52), size=(0.09, 0.46, 0.74), top_scale=(0.85, 0.88),
                part=7, importance=2.6, smooth=False))
  return Figure("tablet", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.30, height=0.90)


def build_book():
  """Thick indigo-bound gilded choir tome (~36 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.05), size=(0.32, 0.24, 0.09), part=3, importance=2.0, smooth=False))
  m.merge(box(center=(0.01, 0.01, 0.05), size=(0.30, 0.22, 0.06), part=5, importance=1.5, smooth=True))
  m.merge(box(center=(-0.15, 0, 0.05), size=(0.04, 0.24, 0.095), part=2, smooth=True))
  return Figure("book", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.20, height=0.10)


def build_bell_stand():
  """Ceremonial gilt choir bell hung in a stone/oak yoke (`rest`, `ring`, ~96 tris)."""
  sk = Skeleton()
  sk.add("bell", "root", (0, 0, 1.05))
  m = Mesh()
  # Frame posts + lintel.
  for sy in (-0.40, 0.40):
    m.merge(box(center=(0, sy, 0.56), size=(0.12, 0.12, 1.12), part=4, smooth=True))
  m.merge(box(center=(0, 0, 1.14), size=(0.14, 0.96, 0.12), part=4, smooth=True))
  m.merge(box(center=(0, 0, 0.05), size=(0.44, 0.98, 0.10), part=1, smooth=True))
  # Hanging gilt bell.
  prof = [(0.26, 0.44), (0.20, 0.62), (0.14, 0.84), (0.06, 1.00), (0.02, 1.06)]
  m.merge(revolve(prof, sides=8, cap_start=False, cap_end=True, bone="bell", part=2, importance=2.0, smooth=True))
  ring = [{"bell": (0, math.sin(2 * math.pi * i / 8) * 32.0, 0)} for i in range(8)]
  return Figure("bell_stand", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True),
                 AnimDef("ring", ring, ticks=4, loop=True, events=[2, 6])],
                skin_size=64, radius=0.52, height=1.22)


def build_censer():
  """Hanging gilded incense censer on three chains (`rest`, `swing`, ~76 tris)."""
  sk = Skeleton()
  sk.add("c", "root", (0, 0, 1.10))
  m = Mesh()
  prof = [(0.04, 0.14), (0.14, 0.24), (0.15, 0.34), (0.07, 0.46), (0.02, 0.52)]
  m.merge(revolve(prof, sides=6, bone="c", part=2, importance=1.8, smooth=True))
  # Glowing ember slit around the censer belly.
  m.merge(revolve([(0.155, 0.28), (0.155, 0.32)], sides=6, cap_start=False, cap_end=False,
                  bone="c", part=6, importance=1.6, smooth=True))
  m.merge(rod((0, 0, 0.50), (0, 0, 1.10), r0=0.015, r1=0.015, sides=4, bone="c", part=2, smooth=True))
  swing = [{"c": (math.sin(2 * math.pi * i / 8) * 20.0, 0, 0)} for i in range(8)]
  return Figure("censer", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True),
                 AnimDef("swing", swing, ticks=6, loop=True)],
                skin_size=64, radius=0.18, height=1.10)


def build_broom():
  """Long-handled straw sweeping broom (~36 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(rod((0, 0, 0.22), (0, 0, 1.50), r0=0.020, r1=0.018, sides=5, part=4, smooth=True))
  m.merge(wedge(center=(0, 0, 0.14), size=(0.11, 0.34, 0.28), top_scale=(0.45, 0.28),
                part=8, importance=1.8, smooth=False))
  return Figure("broom", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.20, height=1.50)


def build_font():
  """Carved limestone Order baptismal/water font with gilded rim (~76 tris)."""
  sk = Skeleton()
  m = Mesh()
  prof = [(0.36, 0.0), (0.34, 0.12), (0.18, 0.24), (0.17, 0.62), (0.44, 0.84), (0.48, 0.96), (0.36, 0.96), (0.28, 0.80)]
  m.merge(revolve(prof, sides=8, cap_start=True, cap_end=True, part=1, importance=1.4, smooth=True))
  m.merge(revolve([(0.49, 0.92), (0.49, 0.97)], sides=8, cap_start=False, cap_end=False, part=2, smooth=True))
  return Figure("font", m, sk, _paint_order,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.49, height=0.97)
