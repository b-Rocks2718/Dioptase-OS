"""Shared procedural builders for crystals and mine props (30..120 triangles each).

Each prop uses a compact 64x64 skin and cheap geometry so dozens can stand in one
region without crowding the 1500-triangle figure budget.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    box, wedge, slab, rod, stone, revolve, loft_path,
    sample_keyframes, fbm3, smoothstep,
)


def _paint_crystal(P, N, part, hidden):
  """Emerald dioptase crystal facets on dark rough host rock."""
  k = len(P)
  rgb = np.zeros((k, 3), dtype=np.float64)
  shine = np.zeros(k, dtype=np.uint8)
  n1 = fbm3(P, scale=8.0, octaves=3, seed=7)
  n2 = fbm3(P, scale=24.0, octaves=2, seed=23)
  # Host rock (part 1) vs emerald crystal (part 2) vs bright core tip (part 3).
  rgb[:] = np.array([0.34, 0.31, 0.28]) + (n1[:, None] - 0.5) * 0.14
  is_cr = (part == 2)
  facet = np.abs(N[:, 0] * 0.4 + N[:, 1] * 0.55 + N[:, 2] * 0.7)
  rgb[is_cr] = np.array([0.07, 0.56, 0.22]) + facet[is_cr, None] * np.array([0.10, 0.16, 0.08]) + (n2[is_cr, None] - 0.5) * 0.06
  shine[is_cr] = 28
  is_tip = (part == 3)
  rgb[is_tip] = np.array([0.18, 0.72, 0.30])
  shine[is_tip] = 31
  is_rk = (part == 1)
  rgb[is_rk] *= (1.0 - 0.30 * hidden[is_rk, None])
  return np.clip(rgb, 0.0, 1.0), shine


def _paint_mine_prop(P, N, part, hidden):
  """General mine material palette: 1=wood, 2=iron/rust, 3=cloth/rope, 4=stone, 5=flame, 6=brass."""
  k = len(P)
  rgb = np.zeros((k, 3), dtype=np.float64)
  shine = np.zeros(k, dtype=np.uint8)
  n1 = fbm3(P, scale=6.0, octaves=3, seed=19)
  n2 = fbm3(P, scale=18.0, octaves=2, seed=41)

  # 1: weathered mine timber / planks.
  grain = np.sin((P[:, 0] * 26.0 + P[:, 2] * 26.0) + n1 * 5.0) * 0.055
  rgb[:] = np.array([0.48, 0.34, 0.22]) + grain[:, None] + (n1[:, None] - 0.5) * 0.10

  # 2: dark hammered iron with warm rust flecks.
  is_ir = (part == 2)
  rust = smoothstep(0.46, 0.74, n2)
  ir = np.array([0.30, 0.32, 0.36]) * (1.0 - 0.50 * rust[:, None]) + np.array([0.54, 0.28, 0.14]) * (0.50 * rust[:, None])
  rgb[is_ir] = ir[is_ir]

  # 3: hemp rope / rough canvas cot blanket.
  is_cl = (part == 3)
  weave = np.sin(P[:, 0] * 70.0) * np.sin(P[:, 1] * 70.0) * 0.03
  rgb[is_cl] = np.array([0.56, 0.50, 0.38]) + (n1[is_cl, None] - 0.5) * 0.12 + weave[is_cl, None]

  # 4: slate/stone.
  is_st = (part == 4)
  rgb[is_st] = np.array([0.42, 0.43, 0.46]) + (n1[is_st, None] - 0.5) * 0.12

  # 5: glowing amber lantern flame / glowing glass.
  is_fl = (part == 5)
  rgb[is_fl] = np.array([1.0, 0.80, 0.34])
  shine[is_fl] = 31

  # 6: tarnished brass bell / lock.
  is_br = (part == 6)
  rgb[is_br] = np.array([0.74, 0.58, 0.24]) + (n2[is_br, None] - 0.5) * 0.12
  shine[is_br] = 16

  non_glow = ~(is_fl | is_br)
  rgb[non_glow] *= (1.0 - 0.28 * hidden[non_glow, None])
  return np.clip(rgb, 0.0, 1.0), shine


def build_crystal_small():
  """Collectible green dioptase crystal (gently turning & bobbing, ~28 tris)."""
  sk = Skeleton()
  sk.add("crys", "root", (0.0, 0.0, 0.24))
  m = Mesh()
  path = [(0, 0, 0.06), (0, 0, 0.18), (0, 0, 0.32), (0, 0, 0.44)]
  profs = [(0.005, 0.005, 5), (0.095, 0.085, 5), (0.075, 0.070, 5), (0.004, 0.004, 5)]
  m.merge(loft_path(path, profs, up_hint=(1, 0, 0), bone="crys", part=2, importance=2.0, smooth=False))
  # Small side shard.
  m.merge(rod((0.02, 0.03, 0.14), (0.10, 0.08, 0.29), r0=0.045, r1=0.006, sides=4,
              bone="crys", part=3, importance=1.5, smooth=False))
  # 10 poses so each step is 36 deg (< 40 deg linear-gliding rule!).
  idle = []
  for i in range(10):
    ph = 2.0 * math.pi * i / 10.0
    idle.append({"crys": (0, 0, i * 36.0), "crys.pos": (0, 0, math.sin(ph) * 0.04)})
  return Figure("crystal_small", m, sk, _paint_crystal,
                [AnimDef("idle", idle, ticks=6, loop=True)],
                tags=[TagDef("core", "crys", (0, 0, 0.24), (0, 0, 1))],
                skin_size=64, radius=0.18, height=0.45)


def build_crystal_cluster():
  """Cluster of three green dioptase crystals on dark rock (~66 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(stone(center=(0, 0, 0.10), radii=(0.32, 0.28, 0.14), seed=5, npts=9,
                flatten_bottom=0.35, part=1, smooth=True))
  shards = [
      ((0.0, 0.0, 0.10), (0.04, -0.02, 0.72), 0.11, 0.015, 2),
      ((-0.10, 0.12, 0.08), (-0.26, 0.26, 0.52), 0.085, 0.012, 2),
      ((0.12, -0.10, 0.08), (0.28, -0.22, 0.44), 0.075, 0.012, 3),
  ]
  for p0, p1, r0, r1, pt in shards:
    m.merge(rod(p0, p1, r0=r0, r1=r1, sides=5, part=pt, importance=1.8, smooth=False))
  return Figure("crystal_cluster", m, sk, _paint_crystal,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                tags=[TagDef("core", "root", (0, 0, 0.40), (0, 0, 1))],
                skin_size=64, radius=0.36, height=0.72)


def build_crystal_seam():
  """Wall/floor crystal seam of five jagged dioptase spikes (~80 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(slab((-0.55, 0, 0.04), (0.55, 0, 0.04), w0=0.22, t0=0.08, part=1, smooth=True))
  for x, y, h, tilt in ((-0.38, 0.02, 0.34, -0.10), (-0.16, -0.03, 0.52, -0.04),
                        (0.05, 0.02, 0.62, 0.04), (0.24, -0.02, 0.46, 0.09), (0.42, 0.01, 0.30, 0.14)):
    m.merge(rod((x, y, 0.04), (x + tilt, y * 1.6, h), r0=0.068, r1=0.010, sides=4,
                part=2 if h < 0.55 else 3, importance=1.6, smooth=False))
  return Figure("crystal_seam", m, sk, _paint_crystal,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.55, height=0.62)


def build_ore_cart():
  """Iron-bound wooden mine ore cart on four iron wheels (~116 tris)."""
  sk = Skeleton()
  sk.add("body", "root", (0, 0, 0.55))
  m = Mesh()
  # Flared wooden hopper body.
  m.merge(wedge(center=(0, 0, 0.62), size=(1.15, 0.74, 0.56), top_scale=(1.16, 1.18),
                bone="body", part=1, importance=1.4, smooth=True))
  # Iron rim band & bumpers.
  m.merge(box(center=(0, 0, 0.90), size=(1.36, 0.90, 0.07), bone="body", part=2, smooth=True))
  m.merge(box(center=(0, 0, 0.32), size=(1.18, 0.62, 0.08), bone="body", part=2, smooth=True))
  # Four chunky iron wheels on axles.
  for wx in (-0.38, 0.38):
    for wy in (-0.36, 0.36):
      m.merge(rod((wx, wy - 0.04, 0.18), (wx, wy + 0.04, 0.18), r0=0.18, r1=0.18,
                  sides=8, bone="body", part=2, smooth=True))
  # Gentle roll wobble animation.
  roll = [{"body": (math.sin(2 * math.pi * i / 4) * 2.5, 0, 0),
           "body.pos": (0, 0, abs(math.sin(2 * math.pi * i / 4)) * 0.015)} for i in range(4)]
  return Figure("ore_cart", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True),
                 AnimDef("roll", roll, ticks=6, loop=True)],
                skin_size=64, radius=0.72, height=0.95)


def build_wheel():
  """Iron spoked ore-cart wheel (fetchable toy for dogs & bigdog, ~96 tris)."""
  sk = Skeleton()
  sk.add("w", "root", (0, 0, 0.34))
  m = Mesh()
  n_seg = 8
  r = 0.32
  for k in range(n_seg):
    a0 = 2.0 * math.pi * k / n_seg
    a1 = 2.0 * math.pi * (k + 1) / n_seg
    p0 = (math.cos(a0) * r, 0.0, 0.34 + math.sin(a0) * r)
    p1 = (math.cos(a1) * r, 0.0, 0.34 + math.sin(a1) * r)
    m.merge(slab(p0, p1, w0=0.08, t0=0.07, up_hint=(0, 1, 0), bone="w", part=2, smooth=True))
  for k in range(4):
    ang = k * math.pi / 4.0
    p0 = (-math.cos(ang) * r * 0.9, 0.0, 0.34 - math.sin(ang) * r * 0.9)
    p1 = (math.cos(ang) * r * 0.9, 0.0, 0.34 + math.sin(ang) * r * 0.9)
    m.merge(rod(p0, p1, r0=0.025, r1=0.025, sides=4, bone="w", part=2, smooth=True))
  m.merge(rod((0, -0.07, 0.34), (0, 0.07, 0.34), r0=0.08, r1=0.08, sides=6, bone="w", part=2, smooth=True))
  roll = [{"w": (0, i * 30.0, 0)} for i in range(12)]
  return Figure("wheel", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True),
                 AnimDef("roll", roll, ticks=3, loop=True)],
                skin_size=64, radius=0.35, height=0.68)


def build_ball():
  """Wooden ball bound with crossed iron bands (dog fetch toy, ~68 tris)."""
  sk = Skeleton()
  sk.add("b", "root", (0, 0, 0.18))
  m = Mesh()
  m.merge(stone(center=(0, 0, 0.18), radii=(0.175, 0.175, 0.175), seed=12, npts=12,
                jitter=0.03, bone="b", part=1, smooth=True))
  # Two crossed iron bands slightly proud of the wooden sphere.
  m.merge(revolve([(0.184, -0.028), (0.184, 0.028)], sides=8, center=(0, 0, 0.18),
                  axis="z", cap_start=False, cap_end=False, bone="b", part=2, smooth=True))
  m.merge(revolve([(0.184, -0.028), (0.184, 0.028)], sides=8, center=(0, 0, 0.18),
                  axis="x", cap_start=False, cap_end=False, bone="b", part=2, smooth=True))
  roll = [{"b": (0, i * 36.0, 0)} for i in range(10)]
  return Figure("ball", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True),
                 AnimDef("roll", roll, ticks=3, loop=True)],
                skin_size=64, radius=0.19, height=0.36)


def build_barrel():
  """Hooped wooden mine barrel (~72 tris)."""
  sk = Skeleton()
  m = Mesh()
  prof = [(0.26, 0.0), (0.31, 0.24), (0.33, 0.44), (0.31, 0.64), (0.26, 0.86)]
  m.merge(revolve(prof, sides=8, part=1, smooth=True))
  for hz in (0.16, 0.70):
    m.merge(revolve([(0.325, hz - 0.03), (0.325, hz + 0.03)], sides=8,
                    cap_start=False, cap_end=False, part=2, smooth=True))
  return Figure("barrel", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.33, height=0.86)


def build_crate():
  """Braced wooden mining supply crate (~44 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(box(center=(0, 0, 0.38), size=(0.72, 0.72, 0.72), part=1, smooth=False))
  # Corner iron straps.
  for sx in (-0.34, 0.34):
    for sy in (-0.34, 0.34):
      m.merge(box(center=(sx, sy, 0.38), size=(0.08, 0.08, 0.75), part=2, smooth=True))
  return Figure("crate", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.45, height=0.76)


def build_lantern():
  """Iron-framed mine lantern with `off` and `on` states (~78 tris)."""
  sk = Skeleton()
  sk.add("flame", "root", (0, 0, 0.22))
  m = Mesh()
  # Base, cap, and handle ring.
  m.merge(revolve([(0.12, 0.0), (0.13, 0.06), (0.09, 0.09)], sides=6, part=2, smooth=True))
  m.merge(revolve([(0.13, 0.34), (0.09, 0.42), (0.02, 0.46)], sides=6, part=2, smooth=True))
  # Four vertical iron cage bars.
  for ang in (45, 135, 225, 315):
    r = math.radians(ang)
    cx, cy = math.cos(r) * 0.105, math.sin(r) * 0.105
    m.merge(rod((cx, cy, 0.06), (cx, cy, 0.35), r0=0.012, r1=0.012, sides=4, part=2, smooth=True))
  # Inner glowing oil flame / globe (shrunk inside base when off, bright & full when on!).
  m.merge(stone(center=(0, 0, 0.21), radii=(0.068, 0.068, 0.095), seed=3, npts=8,
                jitter=0.05, bone="flame", part=5, importance=2.4, smooth=True))
  off_p = [{"flame.pos": (0, 0, -0.18), "flame": (0, 0, 0)}]
  on_p = [{"flame.pos": (0, 0, math.sin(2 * math.pi * i / 4) * 0.012)} for i in range(4)]
  return Figure("lantern", m, sk, _paint_mine_prop,
                [AnimDef("off", off_p, ticks=30, loop=True),
                 AnimDef("on", on_p, ticks=6, loop=True)],
                tags=[TagDef("lamp", "flame", (0, 0, 0.22), (0, 0, 1))],
                skin_size=64, radius=0.14, height=0.46)


def build_pick():
  """Miner's iron pickaxe (~40 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(rod((0, 0, 0.0), (0, 0, 0.88), r0=0.026, r1=0.028, sides=5, part=1, smooth=True))
  m.merge(box(center=(0, 0, 0.82), size=(0.12, 0.07, 0.09), part=2, smooth=True))
  m.merge(slab((0.05, 0, 0.82), (0.34, 0, 0.72), w0=0.055, t0=0.045, w1=0.010, t1=0.010, part=2, smooth=True))
  m.merge(slab((-0.05, 0, 0.82), (-0.34, 0, 0.72), w0=0.055, t0=0.045, w1=0.010, t1=0.010, part=2, smooth=True))
  return Figure("pick", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.34, height=0.88)


def build_bucket():
  """Iron-hooped wooden mine bucket with bail handle (~58 tris)."""
  sk = Skeleton()
  m = Mesh()
  m.merge(revolve([(0.15, 0.0), (0.20, 0.34), (0.18, 0.34), (0.14, 0.04)], sides=8,
                  cap_start=True, cap_end=False, part=1, smooth=True))
  m.merge(revolve([(0.205, 0.25), (0.205, 0.30)], sides=8, cap_start=False, cap_end=False, part=2, smooth=True))
  m.merge(rod((0, -0.19, 0.32), (0, -0.12, 0.48), r0=0.012, r1=0.012, sides=4, part=2, smooth=True))
  m.merge(rod((0, -0.12, 0.48), (0, 0.12, 0.48), r0=0.012, r1=0.012, sides=4, part=2, smooth=True))
  m.merge(rod((0, 0.12, 0.48), (0, 0.19, 0.32), r0=0.012, r1=0.012, sides=4, part=2, smooth=True))
  return Figure("bucket", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.21, height=0.49)


def build_bell():
  """Hanging brass mine alarm bell with `rest` and `ring` swinging anims (~64 tris)."""
  sk = Skeleton()
  sk.add("bell", "root", (0, 0, 0.62))
  m = Mesh()
  prof = [(0.24, 0.14), (0.19, 0.26), (0.15, 0.44), (0.09, 0.56), (0.03, 0.62)]
  m.merge(revolve(prof, sides=8, cap_start=False, cap_end=True, bone="bell", part=6, importance=1.8, smooth=True))
  m.merge(stone(center=(0, 0, 0.14), radii=(0.055, 0.055, 0.065), seed=4, npts=7,
                bone="bell", part=2, smooth=True))
  ring = [{"bell": (math.sin(2 * math.pi * i / 8) * 34.0, 0, 0)} for i in range(8)]
  return Figure("bell", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True),
                 AnimDef("ring", ring, ticks=4, loop=True, events=[2, 6])],
                skin_size=64, radius=0.25, height=0.64)


def build_rope_ring():
  """Hanging hemp rope with iron pull-ring (for PULL grapple points, ~68 tris)."""
  sk = Skeleton()
  sk.add("rope", "root", (0, 0, 1.40))
  m = Mesh()
  m.merge(rod((0, 0, 1.40), (0, 0, 0.34), r0=0.028, r1=0.028, sides=5, bone="rope", part=3, smooth=True))
  # Hexagonal iron pull-ring at bottom.
  r = 0.15
  for k in range(6):
    a0 = 2.0 * math.pi * k / 6.0
    a1 = 2.0 * math.pi * (k + 1) / 6.0
    p0 = (0.0, math.cos(a0) * r, 0.20 + math.sin(a0) * r)
    p1 = (0.0, math.cos(a1) * r, 0.20 + math.sin(a1) * r)
    m.merge(rod(p0, p1, r0=0.024, r1=0.024, sides=4, bone="rope", part=2, importance=1.6, smooth=True))
  sway = [{"rope": (math.sin(2 * math.pi * i / 6) * 14.0, 0, 0)} for i in range(6)]
  return Figure("rope_ring", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True),
                 AnimDef("sway", sway, ticks=6, loop=True)],
                tags=[TagDef("core", "rope", (0, 0, 0.20), (1, 0, 0))],
                skin_size=64, radius=0.18, height=1.40)


def build_chest():
  """Iron-banded mine supply chest with hinged lid (`closed`, `open`, `opened`, ~88 tris)."""
  sk = Skeleton()
  sk.add("lid", "root", (-0.28, 0.0, 0.42))
  m = Mesh()
  m.merge(box(center=(0, 0, 0.21), size=(0.56, 0.90, 0.42), part=1, smooth=False))
  # Iron clasp & straps on base.
  m.merge(box(center=(0.29, 0.0, 0.34), size=(0.04, 0.12, 0.16), part=6, importance=1.6, smooth=True))
  for sy in (-0.34, 0.34):
    m.merge(box(center=(0, sy, 0.21), size=(0.59, 0.07, 0.43), part=2, smooth=True))
  # Arched lid hinged at back edge (-0.28, 0, 0.42).
  m.merge(wedge(center=(0, 0, 0.51), size=(0.56, 0.90, 0.18), top_scale=(0.76, 0.96),
                bone="lid", part=1, smooth=False))
  for sy in (-0.34, 0.34):
    m.merge(wedge(center=(0, sy, 0.51), size=(0.59, 0.07, 0.19), top_scale=(0.76, 1.0),
                  bone="lid", part=2, smooth=True))
  open_p = sample_keyframes([(0.0, {"lid": (0, 0, 0)}), (0.5, {"lid": (0, -48, 0)}),
                             (1.0, {"lid": (0, -94, 0)})], 5, loop=False)
  return Figure("chest", m, sk, _paint_mine_prop,
                [AnimDef("closed", [{"lid": (0, 0, 0)}], ticks=30, loop=True),
                 AnimDef("open", open_p, ticks=5, loop=False, events=[3]),
                 AnimDef("opened", [{"lid": (0, -94, 0)}], ticks=30, loop=True)],
                skin_size=64, radius=0.55, height=0.62)


def build_cot():
  """Miner's canvas folding cot bed (save point in the mine, ~76 tris)."""
  sk = Skeleton()
  m = Mesh()
  # Wooden frame & X-legs.
  for sy in (-0.42, 0.42):
    m.merge(box(center=(0, sy, 0.36), size=(1.88, 0.07, 0.07), part=1, smooth=True))
  for sx in (-0.76, 0.0, 0.76):
    m.merge(slab((sx, -0.42, 0.0), (sx, 0.42, 0.36), w0=0.06, t0=0.05, up_hint=(1, 0, 0), part=1, smooth=True))
    m.merge(slab((sx, 0.42, 0.0), (sx, -0.42, 0.36), w0=0.06, t0=0.05, up_hint=(1, 0, 0), part=1, smooth=True))
  # Sagged canvas mattress + folded blanket & pillow.
  m.merge(box(center=(0, 0, 0.42), size=(1.80, 0.78, 0.10), part=3, importance=1.6, smooth=True))
  m.merge(stone(center=(-0.64, 0, 0.51), radii=(0.20, 0.30, 0.08), seed=8, npts=9,
                jitter=0.05, part=3, importance=1.4, smooth=True))
  return Figure("cot", m, sk, _paint_mine_prop,
                [AnimDef("rest", [{}], ticks=30, loop=True)],
                skin_size=64, radius=0.95, height=0.60)
