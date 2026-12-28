"""Colony & Thorn mission props (`theme.md`) plus O1's `drill` (`FIG_DRILL`) & `nest_base` (`FIG_NEST_BASE`).

Same IDs, tags, lamps, and parts for all 8 existing props, resculpted to Dioptase colony & Thorn:
  `balloon`    (`FIG_BALLOON`)    Colony white/graphite hovering SUPPLY DRONE w/ green beacon & crate
  `ring_green` (`FIG_RING_GREEN`) Colony emerald-green glowing energy repair ring
  `mine`       (`FIG_MINE`)       Thorn floating black obsidian pylon/mine w/ violet core & shard ring
                                  (also used scaled as the Leviathan's 4 circling shield pylons!)
  `light`      (`FIG_LIGHT`)      Thorn WATCHER: obsidian stalk w/ sweeping violet beam eye (`turn` 8f)
  `depot`      (`FIG_DEPOT`)      Thorn CLUTCH: cluster of glossy black alien eggs glowing violet between shells
  `hangar`     (`FIG_HANGAR`)     Colony pale-concrete & dark-glass arched hangar w/ cyan landing bay
  `radio_mast` (`FIG_RADIO_MAST`) Colony sleek white/graphite crystal relay spire w/ emerald-cyan beacon
  `crate`      (`FIG_CRATE`)      Colony composite supply pod w/ emerald stripe & optional hover ring

New Mission 13 & 15 Thorn figures for O1:
  `drill`      (`FIG_DRILL`)      40x24 m spiraling obsidian claw borer round a violet core (`turn` 8f,
                                  tag `core`, part `dmg` with bright violet cracks)
  `nest_base`  (`FIG_NEST_BASE`)  90x45 m rim base: three massive leaning black shells w/ searing violet
                                  light in the clefts (`stand` whole, `burnt` shattered & dimmed)
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_HEAD, LAMP_CABIN, LAMP_BEACON,
    loft, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_SHELL = 1        # glossy near-black alien obsidian carapace
MAT_PAINT = 2        # paintable accent (violet on Thorn; colony orange/blue on colony structures)
MAT_VIOLET = 3       # searing violet-magenta Thorn core / cleft glow
MAT_CORE_W = 4       # white-hot violet focus
MAT_WHITE = 5        # colony pale concrete / aerospace composite white
MAT_GRAPHITE = 6     # colony dark stealth graphite
MAT_GREEN = 7        # dioptase emerald repair / supply crystal glow
MAT_CYAN = 8         # colony cyan landing bay / beacon glow
MAT_DMG = 9          # cracked leaking damage (`dmg` part)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _make_prop_shader(paintable=False, colony=False):
  """Unified Dioptase Colony + Alien Thorn shader for mission props."""
  def _paint(P, N, part, hidden):
    n = len(P)
    rgb = np.zeros((n, 3), dtype=np.float64)
    shine = np.zeros(n, dtype=np.uint8)
    opaque = np.ones(n, dtype=bool)
    is_paint = np.zeros(n, dtype=bool)

    g = fbm3(P, scale=0.14, octaves=3, seed=73)
    up_k = smoothstep(-0.25, 0.72, N[:, 2])
    spec = smoothstep(0.54, 0.94, up_k)
    vein = _falloff(0.05, 0.14, np.abs(np.sin(P[:, 0] * 0.28 + P[:, 2] * 0.28 + g * 2.0)))

    m_sh = part == MAT_SHELL
    if np.any(m_sh):
      col = np.array([0.02, 0.02, 0.04])[None, :] * (1.0 - spec[m_sh, None] * 0.85) + np.array([0.17, 0.16, 0.24])[None, :] * (spec[m_sh, None] * 0.85)
      vk = vein[m_sh] * 0.42
      rgb[m_sh] = (col * (1.0 - vk[:, None]) + np.array([0.80, 0.24, 0.98])[None, :] * vk[:, None]) * (1.0 - hidden[m_sh, None] * 0.22)
      shine[m_sh] = (vk * 24.0).astype(np.uint8)

    m_p = part == MAT_PAINT
    if np.any(m_p):
      base = np.array([0.96, 0.46, 0.12]) if colony else np.array([0.84, 0.24, 0.98])
      rgb[m_p] = base[None, :] * (0.86 + 0.18 * up_k[m_p, None])
      if paintable:
        is_paint[m_p] = True

    m_v = part == MAT_VIOLET
    if np.any(m_v):
      rgb[m_v] = np.array([0.94, 0.26, 1.00]) * (0.88 + 0.12 * g[m_v, None])
      shine[m_v] = 29

    m_cw = part == MAT_CORE_W
    if np.any(m_cw):
      rgb[m_cw] = np.array([0.98, 0.88, 1.00])
      shine[m_cw] = 31

    m_w = part == MAT_WHITE
    if np.any(m_w):
      rgb[m_w] = (np.array([0.62, 0.68, 0.76])[None, :] * (1.0 - up_k[m_w, None]) + np.array([0.94, 0.96, 0.98])[None, :] * up_k[m_w, None]) * (1.0 - hidden[m_w, None] * 0.22)

    m_gr = part == MAT_GRAPHITE
    if np.any(m_gr):
      rgb[m_gr] = (np.array([0.10, 0.12, 0.16])[None, :] * (1.0 - up_k[m_gr, None]) + np.array([0.28, 0.32, 0.40])[None, :] * up_k[m_gr, None]) * (1.0 - hidden[m_gr, None] * 0.22)

    m_gn = part == MAT_GREEN
    if np.any(m_gn):
      rgb[m_gn] = np.array([0.20, 0.98, 0.52])
      shine[m_gn] = 28

    m_cy = part == MAT_CYAN
    if np.any(m_cy):
      rgb[m_cy] = np.array([0.46, 0.90, 1.00])
      shine[m_cy] = 28

    m_dm = part == MAT_DMG
    if np.any(m_dm):
      cr = smoothstep(0.35, 0.70, g[m_dm])
      c_hi = np.array([1.0, 0.52, 0.16]) if colony else np.array([1.0, 0.44, 0.98])
      rgb[m_dm] = np.array([0.10, 0.06, 0.10])[None, :] * (1.0 - cr[:, None]) + c_hi[None, :] * cr[:, None]
      shine[m_dm] = (cr * 30.0).astype(np.uint8)

    if paintable:
      return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint
    return np.clip(rgb, 0.0, 1.0), shine, opaque

  return _paint


def build_balloon():
  """Build `balloon` (`FIG_BALLOON` — COLONY SUPPLY DRONE): hovering white/graphite drone w/ green core & crate."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("sling", "body", (0.0, 0.0, -3.5))
  m = Mesh()

  # Sleek domed colony quad-rotor drone hull (z = 1..9 m) with glowing emerald underside ring!
  m.merge(revolve([(2.8, 1.0), (7.6, 3.2), (8.2, 5.2), (6.0, 7.6), (1.4, 9.0)], sides=8, axis="z",
                  bone="body", part=MAT_WHITE, flags=TRI_SHINY, smooth=True, importance=2.2))
  m.merge(revolve([(8.4, 4.2), (8.4, 5.2)], sides=8, axis="z", bone="body", part=MAT_GRAPHITE, flags=TRI_SHINY, smooth=True))
  m.merge(revolve([(3.6, 0.4), (3.4, 1.4)], sides=8, axis="z", bone="body", part=MAT_GREEN, smooth=True, lamp="beacon"))
  # Four angled hover-thruster pods around the rim.
  for k in range(4):
    ang = math.radians(45.0 + k * 90.0)
    cx, cy = math.cos(ang) * 9.2, math.sin(ang) * 9.2
    m.merge(revolve([(1.8, 3.4), (2.0, 5.6)], sides=6, axis="z", center=(cx, cy, 0.0),
                    bone="body", part=MAT_GRAPHITE, flags=TRI_SHINY, smooth=True))
  # Slung composite supply pod below (`crate` part, default ON).
  m.merge(rod((0.0, 0.0, 0.4), (0.0, 0.0, -7.2), r0=0.45, r1=0.45, sides=4,
              bone="sling", part=MAT_GRAPHITE, smooth=True, vis="crate"))
  m.merge(box((0.0, 0.0, -9.8), (5.2, 5.2, 5.0), bone="sling", part=MAT_WHITE,
              flags=TRI_SHINY, smooth=True, vis="crate"))
  m.merge(box((0.0, 0.0, -9.8), (5.4, 5.4, 1.3), bone="sling", part=MAT_GREEN, smooth=True, vis="crate"))

  sway_poses = [{"sling": (4.0 * math.sin(2.0 * math.pi * k / 4.0), 3.0 * math.cos(2.0 * math.pi * k / 4.0), 0.0)} for k in range(4)]
  tags = [
      TagDef("beacon", "body", (0.0, 0.0, 0.2), (0.0, 0.0, -1.0)),
      TagDef("crate", "sling", (0.0, 0.0, -9.8), (0.0, 0.0, -1.0)),
      TagDef("center", "body", (0.0, 0.0, 4.5), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("beacon", (0.24, 1.00, 0.54), size_m=4.0, kind=LAMP_BEACON, mirrors=True)]
  return Figure("balloon", m, sk, _make_prop_shader(False, True), [AnimDef("float", sway_poses, ticks=12, loop=True)],
                tags=tags, lamps=lamps, parts=[PartDef("crate", default_on=True)],
                skin_size=64, radius=13.0, height=22.0)


def build_mine():
  """Build `mine` (`FIG_MINE` — THORN PYLON / MINE): floating black obsidian pylon w/ violet core & shard ring."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("ring", "body", (0.0, 0.0, 0.0))
  m = Mesh()

  # Blazing violet-white alien crystal core suspended between two floating curved obsidian prongs!
  m.merge(revolve([(0.2, -4.4), (2.4, -1.6), (2.8, 0.0), (2.4, 1.6), (0.2, 4.4)],
                  sides=6, axis="z", bone="body", part=MAT_CORE_W, smooth=True, importance=2.4, lamp="beacon"))
  # Four detached floating curved black obsidian pylon shards orbiting the glowing core!
  for k in range(4):
    ang = math.radians(k * 90.0)
    cx, cy = math.cos(ang), math.sin(ang)
    m.merge(rod((cx * 4.4, cy * 4.4, -4.8), (cx * 5.2, cy * 5.2, 0.0), r0=0.45, r1=1.25,
                sides=4, bone="ring", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
    m.merge(rod((cx * 5.2, cy * 5.2, 0.0), (cx * 4.4, cy * 4.4, 4.8), r0=1.25, r1=0.45,
                sides=4, bone="ring", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))

  spin_poses = [{"ring": (0.0, 0.0, k * 45.0), "body.pos": (0.0, 0.0, 0.8 * math.sin(2.0 * math.pi * k / 4.0))} for k in range(4)]
  tags = [TagDef("beacon", "body", (0.0, 0.0, 0.0), (0.0, 0.0, 1.0)), TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0))]
  lamps = [LampDef("beacon", (0.98, 0.44, 1.00), size_m=3.6, kind=LAMP_BEACON, mirrors=True)]
  return Figure("mine", m, sk, _make_prop_shader(False, False), [AnimDef("float", spin_poses, ticks=8, loop=True)],
                tags=tags, lamps=lamps, skin_size=64, radius=7.5, height=11.0)


def build_light():
  """Build `light` (`FIG_LIGHT` — WATCHER): 14 m curved obsidian stalk w/ sweeping violet watching beam."""
  sk = Skeleton()
  sk.add("base", "root", (0.0, 0.0, 0.0))
  sk.add("head", "base", (0.0, 0.0, 8.6))
  m = Mesh()

  m.merge(revolve([(4.8, 0.0), (3.4, 3.0), (2.2, 8.4)], sides=8, axis="z",
                  bone="base", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=1.8))
  m.merge(revolve([(3.8, 1.8), (3.6, 2.8)], sides=8, axis="z", bone="base", part=MAT_PAINT, smooth=True))
  # Tilted black horned eye-socket aiming upward at +35 deg along +x!
  ang = math.radians(35.0)
  ca, sa = math.cos(ang), math.sin(ang)
  m.merge(rod((-2.0 * ca, 0.0, 9.2 - 2.0 * sa), (2.2 * ca, 0.0, 9.2 + 2.2 * sa), r0=2.4, r1=3.0,
              sides=6, bone="head", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  m.merge(rod((1.8 * ca, 0.0, 9.2 + 1.8 * sa), (3.4 * ca, 0.0, 9.2 + 3.4 * sa), r0=2.4, r1=0.6,
              sides=6, bone="head", part=MAT_CORE_W, smooth=True, lamp="beam"))

  anims = [
      AnimDef("turn", [{"head": (0.0, 0.0, k * 45.0)} for k in range(8)], ticks=8, loop=True),
      AnimDef("stand", [{}], ticks=12, loop=True),
  ]
  tags = [TagDef("beam", "head", (3.2 * ca, 0.0, 9.2 + 3.2 * sa), (ca, 0.0, sa)),
          TagDef("center", "base", (0.0, 0.0, 6.0), (1.0, 0.0, 0.0))]
  lamps = [LampDef("beam", (1.00, 0.46, 1.00), size_m=5.8, kind=LAMP_HEAD, mirrors=True)]
  return Figure("light", m, sk, _make_prop_shader(True, False), anims, tags=tags, lamps=lamps,
                skin_size=64, radius=7.5, height=14.0)


def build_depot():
  """Build `depot` (`FIG_DEPOT` — CLUTCH): 32 m cluster of glossy black alien egg-pods glowing violet."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Central glowing violet hive nursery mound on z = 0 surrounded by 5 leaning glossy obsidian egg-shells!
  m.merge(revolve([(12.5, 0.0), (11.2, 4.5), (7.5, 9.5), (1.5, 11.8)], sides=8, axis="z",
                  bone="body", part=MAT_VIOLET, flags=TRI_SHINY, smooth=True, importance=2.2, lamp="door"))
  eggs = [
      (0.0, 0.0, 15.8, 7.2), (10.5, 5.5, 11.2, 5.4), (10.5, -5.5, 10.6, 5.2),
      (-10.0, 6.0, 12.0, 5.6), (-10.0, -6.0, 11.4, 5.4),
  ]
  for ex, ey, eh, er in eggs:
    m.merge(revolve([(er * 0.85, 0.0), (er, eh * 0.45), (er * 0.65, eh * 0.82), (0.5, eh)],
                    sides=6, axis="z", center=(ex, ey, 0.0), bone="body",
                    part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.0))
  m.merge(revolve([(13.0, 0.4), (12.6, 2.0)], sides=8, axis="z", bone="body", part=MAT_PAINT, smooth=True))
  m.merge(box((0.0, 0.0, 11.5), (14.0, 12.0, 6.5), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  tags = [TagDef("door", "body", (12.0, 0.0, 5.5), (1.0, 0.0, 0.0)), TagDef("center", "body", (0.0, 0.0, 7.5), (1.0, 0.0, 0.0))]
  lamps = [LampDef("door", (0.94, 0.28, 1.00), size_m=5.2, kind=LAMP_CABIN, mirrors=False)]
  return Figure("depot", m, sk, _make_prop_shader(True, False), [AnimDef("stand", [{}], ticks=12, loop=True)],
                tags=tags, lamps=lamps, parts=[PartDef("dmg", default_on=False)],
                skin_size=128, radius=21.0, height=16.5)


def build_hangar():
  """Build `hangar` (`FIG_HANGAR` — COLONY ARCH HANGAR): pale-concrete & dark-glass futuristic bay on z=0."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Faceted futuristic arched concrete/composite hangar vault (44x34x19 m) with lit cyan landing bay!
  n_arc = 7
  arch = [(math.cos(math.pi * k / (n_arc - 1)) * 17.0, math.sin(math.pi * k / (n_arc - 1)) * 18.5) for k in range(n_arc)]
  rings = [[(x, y, z) for (y, z) in arch] + [(x, -17.0, 0.0), (x, 17.0, 0.0)] for x in (-22.0, 0.0, 22.0)]
  m.merge(loft(rings, cap_start=True, cap_end=False, bone="body",
               part=MAT_WHITE, flags=TRI_SHINY | TRI_BOTH, smooth=True, importance=2.4))
  for sx in (-12.0, 0.0, 12.0):
    m.merge(box((sx, 0.0, 18.2), (2.2, 16.0, 1.4), bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  for sy in (-15.0, 15.0):
    m.merge(box((22.2, sy, 6.2), (1.6, 5.0, 12.4), bone="body", part=MAT_GRAPHITE, flags=TRI_SHINY, smooth=True))
  m.merge(box((14.0, 0.0, 6.8), (1.6, 22.0, 12.5), bone="body", part=MAT_CYAN, smooth=True, lamp="bay"))
  # Colony landing beacon spire beside bay!
  m.merge(rod((20.0, 19.5, 0.0), (20.0, 19.5, 22.0), r0=0.6, r1=0.3, sides=4, bone="body", part=MAT_GRAPHITE, smooth=True))
  m.merge(box((20.0, 19.5, 22.2), (2.0, 2.0, 2.0), bone="body", part=MAT_GREEN, smooth=True))
  m.merge(box((0.0, 0.0, 14.0), (20.0, 18.0, 8.0), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  tags = [TagDef("bay", "body", (22.5, 0.0, 7.5), (1.0, 0.0, 0.0)), TagDef("center", "body", (0.0, 0.0, 9.5), (1.0, 0.0, 0.0))]
  lamps = [LampDef("bay", (0.46, 0.90, 1.00), size_m=8.5, kind=LAMP_CABIN, mirrors=True)]
  return Figure("hangar", m, sk, _make_prop_shader(True, True), [AnimDef("stand", [{}], ticks=12, loop=True)],
                tags=tags, lamps=lamps, parts=[PartDef("dmg", default_on=False)],
                skin_size=128, radius=29.0, height=23.5)


def build_radio_mast():
  """Build `radio_mast` (`FIG_RADIO_MAST` — COLONY RELAY SPIRE): 54 m sleek sci-fi crystal relay tower."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  m.merge(revolve([(6.2, 0.0), (3.8, 12.0), (2.2, 32.0), (1.0, 50.0), (0.3, 53.0)], sides=6, axis="z",
                  bone="body", part=MAT_WHITE, flags=TRI_SHINY, smooth=True, importance=2.0))
  for az, r in ((18.0, 6.2), (34.0, 4.8), (46.0, 3.4)):
    m.merge(revolve([(r, az - 0.8), (r, az + 0.8)], sides=6, axis="z", bone="body",
                    part=MAT_GRAPHITE, flags=TRI_SHINY, smooth=True))
  m.merge(revolve([(0.3, 51.5), (2.2, 53.5), (0.3, 55.8)], sides=6, axis="z",
                  bone="body", part=MAT_CYAN, smooth=True, lamp="beacon"))

  tags = [TagDef("beacon", "body", (0.0, 0.0, 54.0), (0.0, 0.0, 1.0)), TagDef("center", "body", (0.0, 0.0, 26.0), (1.0, 0.0, 0.0))]
  lamps = [LampDef("beacon", (0.42, 0.94, 1.00), size_m=5.5, kind=LAMP_BEACON, mirrors=True)]
  return Figure("radio_mast", m, sk, _make_prop_shader(False, True), [AnimDef("stand", [{}], ticks=12, loop=True)],
                tags=tags, lamps=lamps, skin_size=64, radius=29.0, height=56.0)


def build_drill():
  """Build `drill` (`FIG_DRILL` for O1 Mission 15): 40x24 m spiraling black claw borer round a violet core."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("auger", "body", (0.0, 0.0, 0.0))
  m = Mesh()

  # Blazing violet crystal core running full length along +x (-18..+18 m)!
  m.merge(revolve([(2.2, -19.0), (5.4, -10.0), (5.8, 0.0), (4.6, 10.0), (0.6, 20.0)],
                  sides=8, axis="x", bone="body", part=MAT_VIOLET, flags=TRI_SHINY, smooth=True, importance=2.4, lamp="core"))

  # Three colossal helical curved obsidian claw-blades spiraling around the violet core (diameter 24 m)!
  for k in range(3):
    base_ang = k * (2.0 * math.pi / 3.0)
    pts_in, pts_out = [], []
    for s in range(7):
      t = s / 6.0
      x = -19.0 + t * 38.0
      ang = base_ang + t * 1.45 * math.pi
      r_base = (5.2 if t < 0.75 else 5.2 * (1.0 - (t - 0.75) / 0.28))
      r_tip = (12.0 if t < 0.70 else 12.0 * max(0.08, 1.0 - (t - 0.70) / 0.32))
      pts_in.append((x, math.cos(ang) * r_base, math.sin(ang) * r_base))
      pts_out.append((x + 1.5, math.cos(ang + 0.25) * r_tip, math.sin(ang + 0.25) * r_tip))
    sm = quad_strip(pts_in, pts_out, bone="auger", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=2.4)
    m.merge(sm)

  # Optional `dmg` part: bright glowing violet fissure shards bursting from core!
  m.merge(revolve([(7.2, -8.0), (8.4, 0.0), (7.2, 8.0)], sides=6, axis="x",
                  bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  turn_poses = [{"auger": (k * 45.0, 0.0, 0.0)} for k in range(8)]
  tags = [
      TagDef("core", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("nose", "body", (20.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("core", (0.98, 0.40, 1.00), size_m=8.0, kind=LAMP_BEACON, mirrors=True)]
  return Figure("drill", m, sk, _make_prop_shader(False, False), [AnimDef("turn", turn_poses, ticks=4, loop=True)],
                tags=tags, lamps=lamps, parts=[PartDef("dmg", default_on=False)],
                skin_size=128, radius=22.0, height=25.0)


def build_nest_base():
  """Build `nest_base` (`FIG_NEST_BASE` for O1 Mission 13): 90x45 m rim base of 3 leaning obsidian shells."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("shell_0", "body", (24.0, 0.0, 0.0))
  sk.add("shell_1", "body", (-12.0, 21.0, 0.0))
  sk.add("shell_2", "body", (-12.0, -21.0, 0.0))
  sk.add("core", "body", (0.0, 0.0, 0.0))
  m = Mesh()

  # Blazing violet central energy spire pouring light through the clefts between the 3 giant leaning shells!
  m.merge(revolve([(26.0, 0.0), (22.0, 14.0), (14.0, 28.0), (4.0, 36.0)], sides=8, axis="z",
                  bone="core", part=MAT_VIOLET, flags=TRI_SHINY, smooth=True, importance=2.4, lamp="core"))

  # Three colossal 45 m curved black obsidian monolith shells leaning inward over the glowing violet clefts!
  for k, (bname, ang_deg) in enumerate((("shell_0", 0.0), ("shell_1", 120.0), ("shell_2", 240.0))):
    rad = math.radians(ang_deg)
    cx, cy = math.cos(rad), math.sin(rad)
    tx, ty = -cy, cx
    # Wide vaulted curved obsidian wall leaning from outer footprint (r=44 m, z=0) inward to crown (r=12 m, z=45 m)!
    stations = [
        (0.0,  44.0, 26.0, 7.0),
        (16.0, 38.0, 24.0, 6.5),
        (32.0, 24.0, 17.0, 5.2),
        (45.0, 10.0,  6.0, 2.5),
    ]
    rings = []
    for z, r, hw, th in stations:
      # 4-corner curved shell slab section (outer face & inner face).
      rings.append([
          (cx * (r + th) + tx * hw, cy * (r + th) + ty * hw, z),
          (cx * (r + th) - tx * hw, cy * (r + th) - ty * hw, z),
          (cx * (r - th) - tx * hw * 0.85, cy * (r - th) - ty * hw * 0.85, z),
          (cx * (r - th) + tx * hw * 0.85, cy * (r - th) + ty * hw * 0.85, z),
      ])
    m.merge(loft(rings, cap_start=True, cap_end=True, bone=bname,
                 part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.4))

  # Pose 0: `stand` (whole, proud leaning obsidian triad); Pose 1: `burnt` (shells blown outward, core collapsed!).
  p_burnt = {
      "shell_0": (0.0, 28.0, 0.0),
      "shell_1": (-24.0, -14.0, 0.0),
      "shell_2": (24.0, -14.0, 0.0),
      "core.pos": (0.0, 0.0, -26.0),
  }
  anims = [
      AnimDef("stand", [{}], ticks=12, loop=True),
      AnimDef("burnt", [p_burnt], ticks=12, loop=True),
  ]
  tags = [
      TagDef("core", "core", (0.0, 0.0, 22.0), (0.0, 0.0, 1.0)),
      TagDef("center", "body", (0.0, 0.0, 20.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("core", (0.98, 0.36, 1.00), size_m=12.0, kind=LAMP_BEACON, mirrors=True)]
  return Figure("nest_base", m, sk, _make_prop_shader(False, False), anims, tags=tags, lamps=lamps,
                skin_size=128, radius=48.0, height=46.0)
