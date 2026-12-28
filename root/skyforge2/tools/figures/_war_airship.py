"""Alien Thorn Hive Ship (`airship`, 260 m) and shared Eye Turret (`turret`, 13x13x8 m).

Same figure IDs, exact 260 m / 13 m dimensions, `cell_0..2` / `burn_0..2` parts, and exact
turret/bridge/cell tag coordinates as before — completely resculpted to THE THORN (`theme.md`):
  `turret`  (`FIG_TURRET`)  EYE TURRET: curved glossy-black alien shell housing a blazing violet
                            eye-cannon (`stand`, `fire` 2f pulsing recoil), mountable on Hive Ship,
                            Mantas, Centipede, and Crown.
  `airship` (`FIG_AIRSHIP`) HIVE SHIP: 260 m colossal alien whale of overlapping curved obsidian
                            shells, exposed sweeping ribs, pulsing glowing violet ventral energy sacs,
                            floating side scythe flukes, blazing forward jaw-maw, and three
                            independently burnable hull shell segments (`cell_0..2` / `burn_0..2`).
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_HEAD, LAMP_CABIN, LAMP_TAIL,
    loft, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_SHELL = 1        # glossy near-black obsidian whale shell with sharp highlight & violet seams
MAT_PAINT = 2        # repaintable violet/faction carapace rim (is_paint=True on turret)
MAT_GLOW = 3         # searing violet-magenta pulsing internal sacs & eyes
MAT_CORE_W = 4       # white-hot violet focal eye / energy throat
MAT_BURNT = 5        # scorched dying violet-ash ribcage (`burn_0..2` parts)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _make_hive_shader(paintable=False):
  """Alien Hive Ship & Eye Turret shader: near-black obsidian shells, violet glowing ribs & sacs."""
  def _paint(P, N, part, hidden):
    n = len(P)
    rgb = np.zeros((n, 3), dtype=np.float64)
    shine = np.zeros(n, dtype=np.uint8)
    opaque = np.ones(n, dtype=bool)
    is_paint = np.zeros(n, dtype=bool)

    g = fbm3(P, scale=0.05, octaves=3, seed=71)
    up_k = smoothstep(-0.25, 0.72, N[:, 2])
    spec = smoothstep(0.54, 0.94, up_k)
    vein = _falloff(0.05, 0.14, np.abs(np.sin(P[:, 0] * 0.14 + g * 2.2)))

    m_sh = part == MAT_SHELL
    if np.any(m_sh):
      col = np.array([0.02, 0.02, 0.04])[None, :] * (1.0 - spec[m_sh, None] * 0.85) + np.array([0.18, 0.17, 0.25])[None, :] * (spec[m_sh, None] * 0.85)
      vk = vein[m_sh] * 0.42
      rgb[m_sh] = (col * (1.0 - vk[:, None]) + np.array([0.48, 0.08, 0.58])[None, :] * vk[:, None]) * (1.0 - hidden[m_sh, None] * 0.22)
      shine[m_sh] = (vk * 16.0).astype(np.uint8)

    m_pt = part == MAT_PAINT
    if np.any(m_pt):
      rgb[m_pt] = np.array([0.56, 0.12, 0.68])[None, :] * (0.85 + 0.20 * up_k[m_pt, None])
      if paintable:
        is_paint[m_pt] = True

    # Deep violet alien flesh (0x8_1_9 family) with brighter vein web & white-hot core in the middle.
    m_gl = part == MAT_GLOW
    if np.any(m_gl):
      pg = P[m_gl]
      v_web = smoothstep(0.70, 0.94, np.abs(np.sin(pg[:, 0] * 0.18 + pg[:, 1] * 0.22 + g[m_gl] * 2.4)))
      # Local cell core hotspots along the ventral sacs (near y=0, x in -60..+60).
      c_hot = _falloff(4.0, 12.0, np.abs(pg[:, 1])) * smoothstep(0.72, 0.96, np.abs(np.cos(pg[:, 0] * 0.05)))
      c_deep = np.array([0.36, 0.06, 0.46])
      c_vein = np.array([0.74, 0.22, 0.88])
      c_core = np.array([0.98, 0.84, 1.00])
      col = c_deep[None, :] * (1.0 - v_web[:, None] * 0.72) + c_vein[None, :] * (v_web[:, None] * 0.72)
      col = col * (1.0 - c_hot[:, None] * 0.88) + c_core[None, :] * (c_hot[:, None] * 0.88)
      rgb[m_gl] = col * (0.88 + 0.16 * g[m_gl, None])
      shine[m_gl] = np.where(c_hot > 0.45, 30, np.where(v_web > 0.45, 22, 12)).astype(np.uint8)

    m_cw = part == MAT_CORE_W
    if np.any(m_cw):
      rgb[m_cw] = np.array([0.98, 0.88, 1.00])
      shine[m_cw] = 31

    m_bu = part == MAT_BURNT
    if np.any(m_bu):
      emb = smoothstep(0.58, 0.86, g[m_bu])
      rgb[m_bu] = np.array([0.07, 0.04, 0.09])[None, :] * (1.0 - emb[:, None]) + np.array([0.62, 0.14, 0.74])[None, :] * emb[:, None]
      shine[m_bu] = (emb * 22.0).astype(np.uint8)

    if paintable:
      return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint
    return np.clip(rgb, 0.0, 1.0), shine, opaque

  return _paint


def build_turret():
  """Build `turret` (`FIG_TURRET` — EYE TURRET): 13x13x8 m black alien eye-turret on z=0."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("eye", "body", (3.2, 0.0, 4.6))
  m = Mesh()

  # Curved glossy obsidian base ring & hooded brow carapace on z = 0..8.0 m.
  m.merge(revolve([(5.8, 0.0), (5.2, 1.8), (4.6, 5.2), (2.4, 7.6), (0.4, 8.2)], sides=8, axis="z",
                  bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  m.merge(revolve([(5.5, 0.8), (5.3, 1.8)], sides=8, axis="z", bone="body",
                  part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  # Twin curved forward pincer rails flanking a blazing violet-white eye cannon!
  for sy in (-1.8, 1.8):
    m.merge(rod((3.2, sy, 4.6), (12.8, sy * 0.55, 4.6), r0=0.95, r1=0.35, sides=4,
                bone="eye", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  m.merge(revolve([(0.4, 2.0), (2.8, 4.2), (1.4, 6.2), (0.4, 12.6)], sides=6, axis="x",
                  center=(0.0, 0.0, 4.6), bone="eye", part=MAT_CORE_W, smooth=True, lamp="muzzle"))

  anims = [
      AnimDef("stand", [{}], ticks=12, loop=True),
      AnimDef("fire", [{"eye.pos": (-2.2, 0.0, 0.0)}, {"eye.pos": (0.6, 0.0, 0.0)}], ticks=4, loop=True),
  ]
  tags = [
      TagDef("muzzle", "eye", (13.4, 0.0, 4.6), (1.0, 0.0, 0.0)),
      TagDef("muzzle_l", "eye", (13.4, 1.4, 4.6), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "eye", (13.4, -1.4, 4.6), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 4.2), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("muzzle", (1.00, 0.48, 1.00), size_m=3.0, kind=LAMP_HEAD, mirrors=False)]
  return Figure("turret", m, sk, _make_hive_shader(True), anims, tags=tags, lamps=lamps,
                skin_size=64, radius=11.0, height=8.2)


def _whale_rings(stations, sides=10):
  """Organic curved alien whale hull rings along +x (slightly flattened dorsal/ventral rib profile)."""
  rings = []
  for x, ry, rz in stations:
    rings.append([
        (x, math.cos(2.0 * math.pi * k / sides) * ry, math.sin(2.0 * math.pi * k / sides) * rz)
        for k in range(sides)
    ])
  return rings


def _add_burnt_ribs(m, x0, x1, r_mid, bone, vis_name):
  """Charred exposed alien ribcage when a Hive Ship hull segment burns out."""
  for rx in (x0 + (x1 - x0) * 0.30, x0 + (x1 - x0) * 0.70):
    ring_a = [(rx - 2.0, math.cos(2.0 * math.pi * k / 8) * r_mid * 0.85, math.sin(2.0 * math.pi * k / 8) * r_mid * 0.82) for k in range(8)]
    ring_b = [(rx + 2.0, math.cos(2.0 * math.pi * k / 8) * r_mid * 0.74, math.sin(2.0 * math.pi * k / 8) * r_mid * 0.70) for k in range(8)]
    m.merge(loft([ring_a, ring_b], cap_start=False, cap_end=False, bone=bone,
                 part=MAT_BURNT, flags=TRI_BOTH, smooth=True, vis=vis_name))
  for deg in (40.0, 140.0, 220.0, 320.0):
    rad = math.radians(deg)
    m.merge(rod((x0 + 2.0, math.cos(rad) * r_mid * 0.78, math.sin(rad) * r_mid * 0.74),
                (x1 - 2.0, math.cos(rad) * r_mid * 0.72, math.sin(rad) * r_mid * 0.68),
                r0=1.8, r1=1.4, sides=3, cap_start=False, cap_end=False,
                bone=bone, part=MAT_BURNT, smooth=True, vis=vis_name))


def build_airship():
  """Build `airship` (`FIG_AIRSHIP` — HIVE SHIP): 260 m alien whale of shells, ribs, and glowing sacs."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("cell_0", "body", (82.0, 0.0, 0.0))
  sk.add("cell_1", "body", (0.0, 0.0, 0.0))
  sk.add("cell_2", "body", (-82.0, 0.0, 0.0))
  sk.add("fin_l", "body", (8.0, 36.0, -14.0))
  sk.add("fin_r", "body", (8.0, -36.0, -14.0))
  m = Mesh()

  # Glowing violet internal energy spine visible through rib gaps!
  m.merge(revolve([(6.0, -110.0), (18.0, -40.0), (22.0, 20.0), (16.0, 95.0), (4.0, 122.0)],
                  sides=8, axis="x", bone="body", part=MAT_GLOW, smooth=True, importance=1.6))

  # 3 overlapping curved glossy-black whale shell segments (`cell_0..2` default ON; `burn_0..2` OFF)!
  bow = loft(_whale_rings([(40.0, 34.0, 31.0), (74.0, 31.5, 29.0), (104.0, 22.0, 21.0), (124.0, 10.0, 10.0), (132.0, 1.5, 1.5)]),
             cap_start=True, cap_end=True, bone="cell_0", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.8, vis="cell_0")
  m.merge(bow)
  _add_burnt_ribs(m, 44.0, 118.0, 26.0, "cell_0", "burn_0")

  mid = loft(_whale_rings([(-42.0, 33.5, 31.0), (-12.0, 36.0, 33.5), (14.0, 36.0, 33.5), (42.0, 33.5, 31.0)]),
             cap_start=True, cap_end=True, bone="cell_1", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.4, vis="cell_1")
  m.merge(mid)
  _add_burnt_ribs(m, -40.0, 40.0, 32.0, "cell_1", "burn_1")

  stern = loft(_whale_rings([(-130.0, 1.5, 1.5), (-112.0, 13.0, 12.0), (-86.0, 24.0, 22.5), (-62.0, 30.5, 28.5), (-40.0, 33.5, 31.0)]),
               cap_start=True, cap_end=True, bone="cell_2", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2, vis="cell_2")
  m.merge(stern)
  _add_burnt_ribs(m, -116.0, -44.0, 25.0, "cell_2", "burn_2")

  # Underslung glowing violet spore-sac gondola & glaring command eye at exact `bridge` (36, 0, -31)!
  m.merge(revolve([(4.0, -48.0), (14.0, -18.0), (16.0, 14.0), (11.0, 36.0), (2.0, 44.0)],
                  sides=8, axis="x", center=(0.0, 0.0, -30.0), bone="body",
                  part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=2.2))
  m.merge(box((35.0, 0.0, -31.0), (10.0, 12.0, 7.0), bone="body", part=MAT_CORE_W, smooth=True, lamp="bridge"))

  # Sweeping alien manta tail flukes + floating detached side scythe paddles (`fin_l`, `fin_r`)!
  for sgn, fbone, elamp in ((1.0, "fin_l", "engine_l"), (-1.0, "fin_r", "engine_r")):
    # Floating curved side scythe fluke hovering cleanly off the flanks (y = +/-36..+/-62 m)!
    fm = quad_strip([(28.0, sgn * 36.0, -12.0), (-26.0, sgn * 34.0, -16.0)],
                    [( 4.0, sgn * 62.0, -24.0), (-42.0, sgn * 56.0, -26.0)],
                    bone=fbone, part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=1.8)
    fm.ensure_outward_from((0.0, sgn * 48.0, -60.0))
    m.merge(fm)
    m.merge(revolve([(1.5, -18.0), (5.0, -8.0), (2.5, 8.0)], sides=6, axis="x",
                    center=(0.0, sgn * 38.0, -18.0), bone=fbone, part=MAT_CORE_W, smooth=True, lamp=elamp))
    # Horizontal & vertical crescent tail flukes.
    tf = quad_strip([(-72.0, sgn * 18.0, 0.0), (-120.0, sgn * 6.0, 0.0)],
                    [(-98.0, sgn * 48.0, 4.0), (-128.0, sgn * 38.0, 2.0)],
                    bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=1.4)
    tf.ensure_outward_from((-100.0, sgn * 25.0, -40.0))
    m.merge(tf)
    m.merge(quad_strip([(-74.0, 0.0, sgn * 18.0), (-118.0, 0.0, sgn * 8.0)],
                       [(-98.0, 0.0, sgn * 46.0), (-126.0, 0.0, sgn * 38.0)],
                       bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=1.4))

  fly_poses = [
      {"fin_l": (8.0 * math.sin(2.0 * math.pi * k / 4.0), 0.0, 0.0),
       "fin_r": (-8.0 * math.sin(2.0 * math.pi * k / 4.0), 0.0, 0.0)}
      for k in range(4)
  ]
  anims = [
      AnimDef("fly", fly_poses, ticks=7, loop=True),
      AnimDef("burnt", [{"cell_0": (0.0, 7.0, 0.0), "cell_2": (0.0, -7.0, 0.0)}], ticks=12, loop=True),
  ]
  # EXACT same tag positions as before so A5/A2/Missions need zero code changes!
  tags = [
      TagDef("bridge", "body", (36.0, 0.0, -31.0), (1.0, 0.0, 0.0)),
      TagDef("engine_l", "fin_l", (-10.0, 38.0, -18.0), (-1.0, 0.0, 0.0)),
      TagDef("engine_r", "fin_r", (-10.0, -38.0, -18.0), (-1.0, 0.0, 0.0)),
      TagDef("turret_f", "body", (52.0, 0.0, 32.0), (0.0, 0.0, 1.0)),
      TagDef("turret_a", "body", (-52.0, 0.0, 32.0), (0.0, 0.0, 1.0)),
      TagDef("turret_b", "body", (-20.0, 0.0, -38.2), (0.0, 0.0, -1.0)),
      TagDef("cell_0", "cell_0", (82.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("cell_1", "cell_1", (0.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
      TagDef("cell_2", "cell_2", (-82.0, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("bow", "body", (124.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("stern", "body", (-124.0, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("bridge", (1.00, 0.46, 1.00), size_m=7.5, kind=LAMP_CABIN, mirrors=True),
      LampDef("engine_l", (0.88, 0.28, 1.00), size_m=5.0, kind=LAMP_TAIL, mirrors=False),
      LampDef("engine_r", (0.88, 0.28, 1.00), size_m=5.0, kind=LAMP_TAIL, mirrors=False),
  ]
  parts = [
      PartDef("cell_0", default_on=True), PartDef("cell_1", default_on=True), PartDef("cell_2", default_on=True),
      PartDef("burn_0", default_on=False), PartDef("burn_1", default_on=False), PartDef("burn_2", default_on=False),
  ]
  return Figure("airship", m, sk, _make_hive_shader(False), anims, tags=tags, lamps=lamps,
                parts=parts, skin_size=128, radius=132.0, height=96.0)
