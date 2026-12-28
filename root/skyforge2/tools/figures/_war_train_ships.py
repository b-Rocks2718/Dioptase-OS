"""Alien Thorn Centipede (`engine`, `wagon_a..c`, 40 m) and Ocean Mantas (`ship_a..c`, 90/160/240 m).

Same figure IDs, exact 40 m coupler offsets (`coupler_a=-20`, `coupler_b=+20`, `z=2.8`),
exact waterline `z=0` origin & turret mount tags (`turret`, `turret_f/m/a`), paintability, and
animations (`roll`/`stand`, `float`/`dry`) as before — completely resculpted to THE THORN (`theme.md`):

  `engine`  (`FIG_ENGINE`)  CENTIPEDE HEAD: 40 m armoured obsidian mandible head w/ glowing eyes & scuttling legs.
  `wagon_a` (`FIG_WAGON_A`) CENTIPEDE GUN SEGMENT: 40 m curved black shell w/ eye-turret socket `(0, 0, 8.6)`.
  `wagon_b` (`FIG_WAGON_B`) CENTIPEDE ENERGY SAC: 40 m blazing violet sac cradled in curved obsidian ribs.
  `wagon_c` (`FIG_WAGON_C`) CENTIPEDE BROOD CARAPACE: 40 m tall arched obsidian segment w/ glowing violet gills.
  `ship_a`  (`FIG_SHIP_A`)  SMALL MANTA (90 m): sleek black ocean manta w/ violet gills & 1 turret mount.
  `ship_b`  (`FIG_SHIP_B`)  CRUISER MANTA (160 m): broad sweeping ocean manta w/ dorsal crest & 2 turret mounts.
  `ship_c`  (`FIG_SHIP_C`)  DREADNOUGHT MANTA (240 m): colossal ray w/ floating side-fin thorns & 3 turret mounts.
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

MAT_SHELL = 1        # glossy near-black obsidian carapace with crisp specular highlight
MAT_PAINT = 2        # repaintable violet/faction carapace seam & crest (is_paint=True)
MAT_GLOW = 3         # searing violet-magenta gills, energy sacs, undersides
MAT_CORE_W = 4       # white-hot violet focal eyes
MAT_DMG = 5          # cracked shell leaking violet energy (`dmg` part)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def paint_thorn_big(P, N, part, hidden):
  """Alien Thorn shader for Centipede segments and ocean Mantas."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)
  is_paint = np.zeros(n, dtype=bool)

  g = fbm3(P, scale=0.07, octaves=3, seed=67)
  up_k = smoothstep(-0.25, 0.72, N[:, 2])
  spec = smoothstep(0.54, 0.94, up_k)
  vein = _falloff(0.05, 0.14, np.abs(np.sin(P[:, 0] * 0.16 + g * 2.1)))

  m_sh = part == MAT_SHELL
  if np.any(m_sh):
    col = np.array([0.02, 0.02, 0.04])[None, :] * (1.0 - spec[m_sh, None] * 0.85) + np.array([0.18, 0.17, 0.25])[None, :] * (spec[m_sh, None] * 0.85)
    vk = vein[m_sh] * 0.38
    rgb[m_sh] = (col * (1.0 - vk[:, None]) + np.array([0.48, 0.08, 0.58])[None, :] * vk[:, None]) * (1.0 - hidden[m_sh, None] * 0.22)
    shine[m_sh] = (vk * 16.0).astype(np.uint8)

  m_pt = part == MAT_PAINT
  if np.any(m_pt):
    rgb[m_pt] = np.array([0.56, 0.12, 0.68])[None, :] * (0.84 + 0.22 * up_k[m_pt, None])
    is_paint[m_pt] = True

  # Deep violet alien energy flesh (0x8_1_9 family) with pulsing vein web & tight white-hot center.
  m_gl = part == MAT_GLOW
  if np.any(m_gl):
    pg = P[m_gl]
    v_web = smoothstep(0.70, 0.94, np.abs(np.sin(pg[:, 0] * 0.32 + pg[:, 2] * 0.45 + g[m_gl] * 2.2)))
    c_hot = _falloff(2.2, 6.2, np.hypot(pg[:, 0], pg[:, 2] - 7.5))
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

  m_dm = part == MAT_DMG
  if np.any(m_dm):
    cr = smoothstep(0.42, 0.76, g[m_dm])
    rgb[m_dm] = np.array([0.10, 0.03, 0.14])[None, :] * (1.0 - cr[:, None]) + np.array([0.84, 0.28, 0.96])[None, :] * cr[:, None]
    shine[m_dm] = (cr * 26.0).astype(np.uint8)

  return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint


def _add_centipede_legs(m, sk, xs):
  """Add 40 m armored centipede belly spine, couplers (+/-20 m), and alternating scuttling legs on z=0."""
  sk.add("leg_a", "body", (0.0, 0.0, 3.0))
  sk.add("leg_b", "body", (0.0, 0.0, 3.0))
  # Glowing violet tendon joints reaching exact x = +/-20.0 m at z = 2.8 m.
  for sgn in (1.0, -1.0):
    m.merge(box((sgn * 19.3, 0.0, 2.8), (1.6, 3.2, 2.0), bone="body", part=MAT_GLOW, smooth=True))
  for idx, lx in enumerate(xs):
    for sgn in (1.0, -1.0):
      bn = "leg_a" if ((idx + (0 if sgn > 0 else 1)) % 2 == 0) else "leg_b"
      m.merge(rod((lx, sgn * 4.4, 3.8), (lx + 0.6, sgn * 7.2, 5.0), r0=0.85, r1=0.62, sides=4,
                  bone=bn, part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
      m.merge(rod((lx + 0.6, sgn * 7.2, 5.0), (lx + 1.2, sgn * 6.8, 0.0), r0=0.62, r1=0.25, sides=4,
                  bone=bn, part=MAT_SHELL, flags=TRI_SHINY, smooth=True))


def _centipede_anims():
  """4-frame scuttling centipede gait (`roll`) + `stand`."""
  roll_poses = [
      {"leg_a.pos": (1.2 * math.sin(2.0 * math.pi * k / 4.0), 0.0, max(0.0, 1.0 * math.cos(2.0 * math.pi * k / 4.0))),
       "leg_b.pos": (-1.2 * math.sin(2.0 * math.pi * k / 4.0), 0.0, max(0.0, -1.0 * math.cos(2.0 * math.pi * k / 4.0)))}
      for k in range(4)
  ]
  return [AnimDef("roll", roll_poses, ticks=5, loop=True), AnimDef("stand", [{}], ticks=12, loop=True)]


def build_engine():
  """Build `engine` (`FIG_ENGINE` — CENTIPEDE HEAD): 40 m mandible head w/ blazing eyes & scuttling legs."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()
  _add_centipede_legs(m, sk, [-13.5, -5.0, 3.5, 11.5])

  # Massive curved glossy-black centipede head carapace (x = -19..+17 m, z = 2.0..15.0 m).
  m.merge(revolve([(3.6, -19.0), (5.8, -12.0), (6.4, -2.0), (6.0, 8.0), (4.2, 15.0), (1.4, 17.5)],
                  sides=8, axis="x", center=(0.0, 0.0, 7.6), bone="body",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.4))
  # Twin huge curved forward obsidian pincer mandibles reaching +20.2 m!
  for sgn in (1.0, -1.0):
    m.merge(rod((13.0, sgn * 3.8, 5.6), (18.5, sgn * 5.2, 4.6), r0=1.5, r1=1.0, sides=5,
                bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
    m.merge(rod((18.5, sgn * 5.2, 4.6), (20.2, sgn * 1.6, 3.8), r0=1.0, r1=0.3, sides=4,
                bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
    # Dorsal horn crest sweeping back over head!
    m.merge(rod((2.0, sgn * 2.4, 13.0), (-14.0, sgn * 3.6, 17.5), r0=1.1, r1=0.35, sides=4,
                bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  # Blazing cyclops brow eye (`head`) + glowing throat gills (`cab`)!
  m.merge(box((15.2, 0.0, 10.6), (2.4, 5.2, 2.6), bone="body", part=MAT_CORE_W, smooth=True, lamp="head"))
  m.merge(box((-8.0, 0.0, 11.2), (9.0, 12.6, 2.2), bone="body", part=MAT_GLOW, smooth=True, lamp="cab"))
  m.merge(box((2.0, 2.5, 10.0), (8.0, 5.0, 4.5), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  tags = [
      TagDef("head", "body", (16.8, 0.0, 10.6), (1.0, 0.0, 0.0)),
      TagDef("cab", "body", (-8.0, 0.0, 11.2), (0.0, 0.0, 1.0)),
      TagDef("stack", "body", (4.0, 0.0, 15.0), (0.0, 0.0, 1.0)),
      TagDef("coupler_a", "body", (-20.0, 0.0, 2.8), (-1.0, 0.0, 0.0)),
      TagDef("coupler_b", "body", (20.0, 0.0, 2.8), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 7.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("head", (1.00, 0.44, 1.00), size_m=4.0, kind=LAMP_HEAD, mirrors=True),
      LampDef("cab", (0.90, 0.26, 1.00), size_m=2.8, kind=LAMP_CABIN, mirrors=False),
  ]
  return Figure("engine", m, sk, paint_thorn_big, _centipede_anims(), tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=21.0, height=18.5)


def build_wagon_a():
  """Build `wagon_a` (`FIG_WAGON_A` — CENTIPEDE GUN SEGMENT): 40 m shell w/ eye-turret socket (0,0,8.6)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()
  _add_centipede_legs(m, sk, [-13.5, -5.0, 5.0, 13.5])

  # Broad flat-backed armoured obsidian centipede plate (z = 2.4..8.4 m).
  m.merge(revolve([(3.6, -18.8), (5.8, -12.0), (6.0, 0.0), (5.8, 12.0), (3.6, 18.8)],
                  sides=8, axis="x", center=(0.0, 0.0, 5.4), bone="body",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  # Glowing turret ring pedestal at exact (0, 0, 8.6) for FIG_TURRET!
  m.merge(revolve([(5.8, 7.6), (5.6, 8.6)], sides=8, axis="z", bone="body",
                  part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  m.merge(box((0.0, 0.0, 8.6), (9.0, 6.0, 3.5), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  tags = [
      TagDef("turret", "body", (0.0, 0.0, 8.6), (0.0, 0.0, 1.0)),
      TagDef("coupler_a", "body", (-20.0, 0.0, 2.8), (-1.0, 0.0, 0.0)),
      TagDef("coupler_b", "body", (20.0, 0.0, 2.8), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 5.5), (1.0, 0.0, 0.0)),
  ]
  return Figure("wagon_a", m, sk, paint_thorn_big, _centipede_anims(), tags=tags,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=21.0, height=10.5)


def build_wagon_b():
  """Build `wagon_b` (`FIG_WAGON_B` — CENTIPEDE ENERGY SAC): 40 m pulsing violet plasma sac in black ribs."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()
  _add_centipede_legs(m, sk, [-13.5, -5.0, 5.0, 13.5])

  # Huge glowing violet volatile energy sac (x = -17..+17 m, r = 5.4 m) caged by 4 black obsidian ribs!
  m.merge(revolve([(2.0, -17.8), (5.4, -12.0), (5.8, 0.0), (5.4, 12.0), (2.0, 17.8)],
                  sides=8, axis="x", center=(0.0, 0.0, 8.0), bone="body",
                  part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=2.6))
  for sx in (-12.5, -4.2, 4.2, 12.5):
    m.merge(revolve([(6.1, sx - 1.2), (6.1, sx + 1.2)], sides=8, axis="x", center=(0.0, 0.0, 8.0),
                    bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  m.merge(revolve([(6.2, -1.6), (6.2, 1.6)], sides=8, axis="x", center=(0.0, 0.0, 8.0),
                  bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  m.merge(box((0.0, 0.0, 9.2), (10.0, 8.0, 5.0), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  tags = [
      TagDef("coupler_a", "body", (-20.0, 0.0, 2.8), (-1.0, 0.0, 0.0)),
      TagDef("coupler_b", "body", (20.0, 0.0, 2.8), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 8.2), (1.0, 0.0, 0.0)),
  ]
  return Figure("wagon_b", m, sk, paint_thorn_big, _centipede_anims(), tags=tags,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=21.0, height=14.5)


def build_wagon_c():
  """Build `wagon_c` (`FIG_WAGON_C` — CENTIPEDE BROOD SEGMENT): 40 m high arched carapace w/ violet gills."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()
  _add_centipede_legs(m, sk, [-13.5, -5.0, 5.0, 13.5])

  m.merge(revolve([(3.6, -18.8), (6.4, -12.0), (6.8, 0.0), (6.4, 12.0), (3.6, 18.8)],
                  sides=8, axis="x", center=(0.0, 0.0, 8.2), bone="body",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.4))
  for sx in (-10.0, 0.0, 10.0):
    m.merge(box((sx, 0.0, 9.4), (5.0, 13.2, 1.8), bone="body", part=MAT_GLOW, smooth=True, lamp="cabin"))
  m.merge(revolve([(6.9, -3.0), (6.9, 3.0)], sides=8, axis="x", center=(0.0, 0.0, 8.2),
                  bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  m.merge(box((2.0, 0.0, 11.5), (10.0, 8.0, 4.0), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  tags = [
      TagDef("cabin", "body", (0.0, 0.0, 9.4), (0.0, 0.0, 1.0)),
      TagDef("coupler_a", "body", (-20.0, 0.0, 2.8), (-1.0, 0.0, 0.0)),
      TagDef("coupler_b", "body", (20.0, 0.0, 2.8), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 8.2), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("cabin", (0.94, 0.30, 1.00), size_m=3.2, kind=LAMP_CABIN, mirrors=False)]
  return Figure("wagon_c", m, sk, paint_thorn_big, _centipede_anims(), tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=21.0, height=15.5)


def _manta_body(length, span, height_top, draft, bone="body"):
  """Sculpt a sleek wide glossy-black alien ocean Manta lying on the waterline (z=0), glowing violet below."""
  hl = length * 0.5
  hs = span * 0.5
  # Wide sweeping manta ray body loft along +x: whip tail (-hl) -> broad swept wings -> twin cephalic horns (+hl)!
  specs = [
      (-hl,         hs * 0.06,  height_top * 0.25, -draft * 0.20),
      (-hl * 0.55,  hs * 0.38,  height_top * 0.65, -draft * 0.65),
      (-hl * 0.05,  hs * 1.00,  height_top * 1.00, -draft * 1.00),
      ( hl * 0.40,  hs * 0.72,  height_top * 0.90, -draft * 0.85),
      ( hl * 0.82,  hs * 0.30,  height_top * 0.52, -draft * 0.45),
      ( hl,         hs * 0.05,  height_top * 0.20, -draft * 0.10),
  ]
  rings = []
  for x, w, zt, zb in specs:
    rings.append([
        (x,  w,        0.5),
        (x,  w * 0.42, zt),
        (x, -w * 0.42, zt),
        (x, -w,        0.5),
        (x, -w * 0.45, zb),
        (x,  w * 0.45, zb),
    ])
  m = loft(rings, cap_start=True, cap_end=True, bone=bone,
           part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.6)
  # Luminous glowing violet belly underneath (exposed dramatically when raised dry out of the sea!)
  # + paintable dorsal wing-edge gill accent!
  for ti, (a, b, c) in enumerate(m.tris):
    mid = (m.verts[a] + m.verts[b] + m.verts[c]) / 3.0
    if mid[2] < -draft * 0.30:
      m.parts[ti] = MAT_GLOW
    elif abs(mid[1]) > hs * 0.65 and mid[2] >= 0.0:
      m.parts[ti] = MAT_PAINT
  # Twin curved cephalic manta horns projecting forward at prow!
  for sgn in (1.0, -1.0):
    m.merge(rod((hl * 0.65, sgn * hs * 0.22, height_top * 0.35),
                (hl * 1.04, sgn * hs * 0.34, height_top * 0.50),
                r0=height_top * 0.24, r1=height_top * 0.08, sides=4,
                bone=bone, part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  return m


def build_ship_a():
  """Build `ship_a` (`FIG_SHIP_A` — SMALL MANTA, 90 m): 1 eye-turret mount `turret_f (18,0,8.6)`."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = _manta_body(length=90.0, span=54.0, height_top=8.4, draft=5.5)

  # Sweeping obsidian dorsal command crest aft + blazing eye (`bridge`) + turret socket (`turret_f`)!
  m.merge(quad_strip([(-2.0, 0.0, 8.2), (-32.0, 0.0, 5.2)],
                     [(-14.0, 0.0, 22.0), (-38.0, 0.0, 16.0)],
                     bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=1.8))
  m.merge(box((-6.0, 0.0, 14.0), (7.5, 6.5, 3.2), bone="body", part=MAT_CORE_W, smooth=True, lamp="bridge"))
  m.merge(revolve([(5.8, 7.6), (5.8, 8.6)], sides=8, axis="z", center=(18.0, 0.0, 0.0),
                  bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  m.merge(box((4.0, 0.0, 9.5), (16.0, 12.0, 6.0), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  anims = [
      AnimDef("float", [{"body": (2.0, 0.0, 0.0)}, {"body": (-2.0, 0.0, 0.0)}], ticks=16, loop=True),
      AnimDef("dry", [{"body": (24.0, 0.0, 0.0), "body.pos": (0.0, 0.0, 3.0)}], ticks=12, loop=True),
  ]
  tags = [
      TagDef("bridge", "body", (-6.0, 0.0, 14.0), (1.0, 0.0, 0.0)),
      TagDef("turret_f", "body", (18.0, 0.0, 8.6), (0.0, 0.0, 1.0)),
      TagDef("bow", "body", (45.0, 0.0, 4.0), (1.0, 0.0, 0.0)),
      TagDef("stern", "body", (-45.0, 0.0, 3.0), (-1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 5.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("bridge", (1.00, 0.44, 1.00), size_m=4.2, kind=LAMP_CABIN, mirrors=True)]
  return Figure("ship_a", m, sk, paint_thorn_big, anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=50.0, height=28.0)


def build_ship_b():
  """Build `ship_b` (`FIG_SHIP_B` — CRUISER MANTA, 160 m): twin crests & 2 turret mounts (`turret_f/a`)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = _manta_body(length=160.0, span=92.0, height_top=10.8, draft=7.5)

  for sgn in (1.0, -1.0):
    m.merge(quad_strip([(26.0, sgn * 8.0, 10.5), (-32.0, sgn * 8.0, 8.0)],
                       [(8.0, sgn * 16.0, 30.0), (-44.0, sgn * 14.0, 24.0)],
                       bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=1.8))
  m.merge(box((21.0, 0.0, 22.0), (9.0, 12.0, 4.6), bone="body", part=MAT_CORE_W, smooth=True, lamp="bridge"))
  m.merge(box((-74.0, 0.0, 8.0), (6.0, 6.0, 4.0), bone="body", part=MAT_GLOW, smooth=True, lamp="stern_lamp"))
  for tx, tz in ((46.0, 11.2), (-46.0, 10.6)):
    m.merge(revolve([(6.2, tz - 1.2), (6.2, tz)], sides=8, axis="z", center=(tx, 0.0, 0.0),
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  m.merge(box((0.0, 0.0, 14.0), (26.0, 18.0, 9.0), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  anims = [
      AnimDef("float", [{"body": (1.8, 0.0, 0.0)}, {"body": (-1.8, 0.0, 0.0)}], ticks=18, loop=True),
      AnimDef("dry", [{"body": (22.0, 0.0, 0.0), "body.pos": (0.0, 0.0, 4.0)}], ticks=12, loop=True),
  ]
  tags = [
      TagDef("bridge", "body", (22.0, 0.0, 22.0), (1.0, 0.0, 0.0)),
      TagDef("stern_lamp", "body", (-76.0, 0.0, 8.0), (-1.0, 0.0, 0.0)),
      TagDef("turret_f", "body", (46.0, 0.0, 11.2), (0.0, 0.0, 1.0)),
      TagDef("turret_a", "body", (-46.0, 0.0, 10.6), (0.0, 0.0, 1.0)),
      TagDef("bow", "body", (80.0, 0.0, 6.0), (1.0, 0.0, 0.0)),
      TagDef("stern", "body", (-80.0, 0.0, 4.0), (-1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 8.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("bridge", (1.00, 0.44, 1.00), size_m=5.5, kind=LAMP_CABIN, mirrors=True),
      LampDef("stern_lamp", (0.90, 0.26, 1.00), size_m=4.0, kind=LAMP_TAIL, mirrors=False),
  ]
  return Figure("ship_b", m, sk, paint_thorn_big, anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=88.0, height=40.0)


def build_ship_c():
  """Build `ship_c` (`FIG_SHIP_C` — DREADNOUGHT MANTA, 240 m): floating thorns & 3 turret mounts."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("rotor", "body", (-96.0, 0.0, 16.0))
  m = _manta_body(length=240.0, span=140.0, height_top=14.0, draft=9.5)

  # Towering twin curved obsidian cathedral spires + blazing command citadel + superfiring platform!
  for sgn in (1.0, -1.0):
    m.merge(quad_strip([(40.0, sgn * 12.0, 14.0), (-45.0, sgn * 12.0, 12.0)],
                       [(14.0, sgn * 24.0, 46.0), (-58.0, sgn * 20.0, 38.0)],
                       bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=2.0))
    # Floating detached razor wing-tip scythe hovering beside each giant manta wing!
    fw = quad_strip([(22.0, sgn * 74.0, 4.0), (-44.0, sgn * 72.0, 3.0)],
                    [(-10.0, sgn * 96.0, 10.0), (-68.0, sgn * 90.0, 8.0)],
                    bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=1.6)
    fw.ensure_outward_from((-20.0, sgn * 84.0, -40.0))
    m.merge(fw)
  m.merge(box((28.0, 0.0, 32.0), (14.0, 18.0, 7.0), bone="body", part=MAT_CORE_W, smooth=True, lamp="bridge"))
  m.merge(revolve([(7.2, 13.5), (7.0, 19.2)], sides=8, axis="z", center=(46.0, 0.0, 0.0),
                  bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  for tx, tz in ((76.0, 14.5), (46.0, 19.2), (-68.0, 13.8)):
    m.merge(revolve([(6.6, tz - 1.2), (6.6, tz)], sides=8, axis="z", center=(tx, 0.0, 0.0),
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  # Spinning floating violet energy halo at the stern!
  for k in range(3):
    ang = math.radians(k * 120.0)
    m.merge(box((-96.0, math.cos(ang) * 14.0, 16.0 + math.sin(ang) * 14.0), (4.0, 6.0, 6.0),
                bone="rotor", part=MAT_GLOW, smooth=True))
  m.merge(box((-8.0, 0.0, 22.0), (36.0, 24.0, 12.0), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  float_poses = [
      {"body": (1.5 * math.sin(2.0 * math.pi * k / 4.0), 0.0, 0.0), "rotor": (k * 90.0, 0.0, 0.0)}
      for k in range(4)
  ]
  anims = [
      AnimDef("float", float_poses, ticks=10, loop=True),
      AnimDef("dry", [{"body": (20.0, 0.0, 0.0), "body.pos": (0.0, 0.0, 5.5)}], ticks=12, loop=True),
  ]
  tags = [
      TagDef("bridge", "body", (31.0, 0.0, 32.0), (1.0, 0.0, 0.0)),
      TagDef("stern_lamp", "body", (-112.0, 0.0, 14.0), (-1.0, 0.0, 0.0)),
      TagDef("turret_f", "body", (76.0, 0.0, 14.5), (0.0, 0.0, 1.0)),
      TagDef("turret_m", "body", (46.0, 0.0, 19.2), (0.0, 0.0, 1.0)),
      TagDef("turret_a", "body", (-68.0, 0.0, 13.8), (0.0, 0.0, 1.0)),
      TagDef("bow", "body", (120.0, 0.0, 10.0), (1.0, 0.0, 0.0)),
      TagDef("stern", "body", (-120.0, 0.0, 8.0), (-1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 12.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("bridge", (1.00, 0.44, 1.00), size_m=7.5, kind=LAMP_CABIN, mirrors=True),
      LampDef("stern_lamp", (0.90, 0.26, 1.00), size_m=5.0, kind=LAMP_TAIL, mirrors=False),
  ]
  return Figure("ship_c", m, sk, paint_thorn_big, anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=128.0, height=58.0)
