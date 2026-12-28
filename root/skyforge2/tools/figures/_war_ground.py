"""Alien Thorn ground units (`tank` CRAWLER, `truck` CARRIER, `flak` SPIRE, `dish` EYE, `site` POD).

Same figure IDs, sizes, feet at z=0, +x forward, animations, turret mount tags, and paintability
as before — completely resculpted to THE THORN (`theme.md`): curved glossy near-black obsidian
shells (`TRI_SHINY`), sharp specular highlights, glowing violet internal seams and eyes, organic
legs/petals, zero rivets or flat toy boxes:

  `tank`       (`FIG_TANK`)       CRAWLER: low 4-legged curved black spider-walker (roll 4f gait)
  `tank_tower` (`FIG_TANK_TOWER`) CRAWLER CREST: curved black plasma cannon dome (stand, fire 2f)
  `truck`      (`FIG_TRUCK`)      CARRIER: 6-legged black carrier beetle with glowing violet sac
  `flak`       (`FIG_FLAK`)       SPIRE BASE: obsidian pedestal with violet slits (tag `gun`)
  `flak_gun`   (`FIG_FLAK_GUN`)   SPIRE CROWN: 4 opening black petals firing violet plasma bursts
  `dish`       (`FIG_DISH`)       EYE: curved obsidian stalk with sweeping luminous cyclops eye
  `site`       (`FIG_SITE`)       POD: clawed alien pod hatching 3 glowing violet seekers
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_HEAD, LAMP_TAIL, LAMP_BEACON,
    loft, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_SHELL = 1        # glossy near-black obsidian carapace with crisp specular highlight
MAT_PAINT = 2        # repaintable violet/faction carapace seam & trim (is_paint=True)
MAT_GLOW = 3         # searing violet-magenta energy sacs, eyes, internal plasma
MAT_CORE_W = 4       # white-hot violet focal pupil / plasma throat
MAT_DMG = 5          # cracked shell leaking violet energy (`dmg` part)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def paint_thorn_ground(P, N, part, hidden):
  """Alien Thorn ground shader: jet-black obsidian, crisp highlight, luminous violet cracks & eyes."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)
  is_paint = np.zeros(n, dtype=bool)

  g = fbm3(P, scale=0.25, octaves=3, seed=41)
  up_k = smoothstep(-0.25, 0.72, N[:, 2])
  spec = smoothstep(0.54, 0.94, up_k)
  rim = smoothstep(0.55, 0.92, np.abs(N[:, 1]) * 0.65 + np.abs(N[:, 2]) * 0.50)
  vein = _falloff(0.04, 0.13, np.abs(np.sin(P[:, 0] * 0.45 + P[:, 2] * 0.55 + g * 2.0)))

  m_sh = part == MAT_SHELL
  if np.any(m_sh):
    col = np.array([0.02, 0.02, 0.04])[None, :] * (1.0 - spec[m_sh, None] * 0.85) + np.array([0.17, 0.16, 0.24])[None, :] * (spec[m_sh, None] * 0.85)
    col = col + np.array([0.10, 0.08, 0.16])[None, :] * (rim[m_sh, None] * 0.50)
    vk = vein[m_sh] * 0.44
    rgb[m_sh] = (col * (1.0 - vk[:, None]) + np.array([0.78, 0.22, 0.98])[None, :] * vk[:, None]) * (1.0 - hidden[m_sh, None] * 0.22)
    shine[m_sh] = (vk * 24.0).astype(np.uint8)

  m_pt = part == MAT_PAINT
  if np.any(m_pt):
    rgb[m_pt] = np.array([0.82, 0.24, 0.96])[None, :] * (0.84 + 0.22 * up_k[m_pt, None])
    is_paint[m_pt] = True

  m_gl = part == MAT_GLOW
  if np.any(m_gl):
    rgb[m_gl] = np.array([0.92, 0.26, 1.00]) * (0.90 + 0.10 * g[m_gl, None])
    shine[m_gl] = 28

  m_cw = part == MAT_CORE_W
  if np.any(m_cw):
    rgb[m_cw] = np.array([0.98, 0.88, 1.00])
    shine[m_cw] = 31

  m_dm = part == MAT_DMG
  if np.any(m_dm):
    cr = smoothstep(0.35, 0.70, g[m_dm])
    rgb[m_dm] = np.array([0.12, 0.03, 0.16])[None, :] * (1.0 - cr[:, None]) + np.array([1.0, 0.44, 0.98])[None, :] * cr[:, None]
    shine[m_dm] = (cr * 30.0).astype(np.uint8)

  return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint


def _add_spider_leg(m, x_hip, y_hip, z_hip, x_foot, y_foot, bone):
  """Add a sleek 2-segment curved alien arachnid leg from hip down to z=0."""
  xm = 0.5 * (x_hip + x_foot)
  ym = y_hip + (y_foot - y_hip) * 0.75
  zm = z_hip + 1.4
  m.merge(rod((x_hip, y_hip, z_hip), (xm, ym, zm), r0=0.72, r1=0.52, sides=4,
              bone=bone, part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  m.merge(rod((xm, ym, zm), (x_foot, y_foot, 0.0), r0=0.52, r1=0.22, sides=4,
              bone=bone, part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  # Glowing violet knee joint bead.
  m.merge(box((xm, ym, zm), (0.85, 0.85, 0.75), bone=bone, part=MAT_PAINT, smooth=True))


def build_tank():
  """Build `tank` (`FIG_TANK` — CRAWLER): low 4-legged black alien crawler with turret socket (0.4,0,4.5)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("leg_a", "body", (0.0, 0.0, 2.5))
  sk.add("leg_b", "body", (0.0, 0.0, 2.5))
  m = Mesh()

  # Low domed organic obsidian carapace (x = -8.5..+9.5 m, z = 1.6..4.7 m) over glowing violet underside!
  m.merge(revolve([(1.2, -8.5), (3.8, -5.0), (5.0, 0.0), (4.6, 5.5), (2.2, 8.8), (0.4, 9.8)],
                  sides=8, axis="x", center=(0.0, 0.0, 3.0), bone="body",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.4))
  m.merge(revolve([(3.6, 4.2), (3.8, 4.6)], sides=8, axis="z", center=(0.4, 0.0, 0.0),
                  bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  # Twin front glowing alien eyes (`head_l`, `head_r`).
  for sy, ln in ((2.6, "head_l"), (-2.6, "head_r")):
    m.merge(box((7.4, sy, 3.3), (1.3, 1.3, 0.9), bone="body", part=MAT_CORE_W, smooth=True, lamp=ln))

  # Four muscular articulated arachnid legs planted cleanly on z = 0!
  _add_spider_leg(m,  4.2,  3.8, 2.6,  6.2,  6.4, "leg_a")
  _add_spider_leg(m, -4.4, -3.8, 2.6, -6.2, -6.4, "leg_a")
  _add_spider_leg(m,  4.2, -3.8, 2.6,  6.2, -6.4, "leg_b")
  _add_spider_leg(m, -4.4,  3.8, 2.6, -6.2,  6.4, "leg_b")
  m.merge(box((0.0, 2.2, 3.8), (5.0, 3.2, 2.2), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  roll_poses = [
      {"leg_a.pos": (0.8 * math.sin(2.0 * math.pi * k / 4.0), 0.0, max(0.0, 0.8 * math.cos(2.0 * math.pi * k / 4.0))),
       "leg_b.pos": (-0.8 * math.sin(2.0 * math.pi * k / 4.0), 0.0, max(0.0, -0.8 * math.cos(2.0 * math.pi * k / 4.0)))}
      for k in range(4)
  ]
  anims = [AnimDef("roll", roll_poses, ticks=6, loop=True), AnimDef("stand", [{}], ticks=12, loop=True)]
  tags = [
      TagDef("head_l", "body", (8.2, 2.6, 3.3), (1.0, 0.0, 0.0)),
      TagDef("head_r", "body", (8.2, -2.6, 3.3), (1.0, 0.0, 0.0)),
      TagDef("tower", "body", (0.4, 0.0, 4.5), (0.0, 0.0, 1.0)),
      TagDef("center", "body", (0.0, 0.0, 2.8), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("head_l", (0.96, 0.42, 1.00), size_m=1.4, kind=LAMP_HEAD, mirrors=False),
      LampDef("head_r", (0.96, 0.42, 1.00), size_m=1.4, kind=LAMP_HEAD, mirrors=False),
  ]
  return Figure("tank", m, sk, paint_thorn_ground, anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=11.5, height=5.4)


def build_tank_tower():
  """Build `tank_tower` (`FIG_TANK_TOWER`): curved black alien plasma cannon dome mounted on crawler."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("barrel", "body", (2.6, 0.0, 1.4))
  m = Mesh()

  m.merge(revolve([(3.6, 0.0), (3.4, 1.4), (2.2, 2.8), (0.4, 3.2)], sides=8, axis="z",
                  bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  # Twin curved obsidian rail prongs cradling a glowing violet plasma core barrel!
  for sy in (-0.85, 0.85):
    m.merge(rod((2.2, sy, 1.35), (11.8, sy * 0.55, 1.35), r0=0.45, r1=0.22, sides=4,
                bone="barrel", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  m.merge(rod((2.0, 0.0, 1.35), (12.0, 0.0, 1.35), r0=0.42, r1=0.30, sides=5,
              bone="barrel", part=MAT_GLOW, smooth=True, lamp="muzzle"))
  m.merge(box((-0.6, 0.0, 2.9), (2.6, 1.6, 0.8), bone="body", part=MAT_PAINT, smooth=True))

  anims = [
      AnimDef("stand", [{}], ticks=12, loop=True),
      AnimDef("fire", [{"barrel.pos": (-2.0, 0.0, 0.0)}, {"barrel.pos": (-0.6, 0.0, 0.0)}], ticks=4, loop=False),
  ]
  tags = [
      TagDef("muzzle", "barrel", (12.2, 0.0, 1.35), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 1.5), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("muzzle", (1.00, 0.52, 1.00), size_m=2.0, kind=LAMP_HEAD, mirrors=False)]
  return Figure("tank_tower", m, sk, paint_thorn_ground, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=10.0, height=3.6)


def build_truck():
  """Build `truck` (`FIG_TRUCK` — CARRIER BEETLE): 6-legged black beetle carrying a glowing violet sac."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("leg_a", "body", (0.0, 0.0, 2.5))
  sk.add("leg_b", "body", (0.0, 0.0, 2.5))
  m = Mesh()

  # Plump curved obsidian beetle chassis (x = -10.0..+10.5 m) cradling a glowing violet energy sac!
  m.merge(revolve([(0.8, -10.0), (3.6, -6.0), (4.2, 1.0), (3.6, 6.8), (2.2, 9.6), (0.4, 10.6)],
                  sides=8, axis="x", center=(0.0, 0.0, 3.6), bone="body",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  # Big pulsing violet cargo sac nested inside open curved dorsal shell ribs (-7.5..+3.0 m, z = 4.5..8.2 m)!
  m.merge(revolve([(0.6, -7.8), (3.4, -4.5), (3.8, -1.0), (3.0, 2.5), (0.6, 4.2)],
                  sides=8, axis="x", center=(0.0, 0.0, 5.4), bone="body",
                  part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=2.4))
  for sx in (-5.0, -1.5, 1.8):
    m.merge(revolve([(4.1, sx - 0.5), (4.1, sx + 0.5)], sides=8, axis="x", center=(0.0, 0.0, 5.0),
                    bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))
  for sy, ln in ((1.8, "head_l"), (-1.8, "head_r")):
    m.merge(box((9.2, sy, 3.8), (1.1, 1.0, 0.9), bone="body", part=MAT_CORE_W, smooth=True, lamp=ln))

  # Six scuttling beetle legs on z = 0!
  for idx, sx in enumerate((-5.8, 0.0, 5.8)):
    _add_spider_leg(m, sx,  3.4, 2.6, sx + 0.8,  5.2, "leg_a" if idx % 2 == 0 else "leg_b")
    _add_spider_leg(m, sx, -3.4, 2.6, sx + 0.8, -5.2, "leg_b" if idx % 2 == 0 else "leg_a")
  m.merge(box((-2.0, 0.0, 6.6), (6.0, 4.2, 3.2), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  roll_poses = [
      {"leg_a.pos": (0.7 * math.sin(2.0 * math.pi * k / 4.0), 0.0, max(0.0, 0.6 * math.cos(2.0 * math.pi * k / 4.0))),
       "leg_b.pos": (-0.7 * math.sin(2.0 * math.pi * k / 4.0), 0.0, max(0.0, -0.6 * math.cos(2.0 * math.pi * k / 4.0)))}
      for k in range(4)
  ]
  anims = [AnimDef("roll", roll_poses, ticks=5, loop=True), AnimDef("stand", [{}], ticks=12, loop=True)]
  tags = [
      TagDef("head_l", "body", (10.0, 1.8, 3.8), (1.0, 0.0, 0.0)),
      TagDef("head_r", "body", (10.0, -1.8, 3.8), (1.0, 0.0, 0.0)),
      TagDef("tail", "body", (-10.2, 0.0, 4.0), (-1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 4.5), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("head_l", (0.96, 0.44, 1.00), size_m=1.4, kind=LAMP_HEAD, mirrors=False),
      LampDef("head_r", (0.96, 0.44, 1.00), size_m=1.4, kind=LAMP_HEAD, mirrors=False),
      LampDef("tail", (0.90, 0.24, 1.00), size_m=1.6, kind=LAMP_TAIL, mirrors=False),
  ]
  return Figure("truck", m, sk, paint_thorn_ground, anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=11.5, height=9.2)


def build_flak():
  """Build `flak` (`FIG_FLAK` — SPIRE BASE): obsidian claw base with violet slits, gun socket at (0,0,5.0)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  m.merge(revolve([(5.6, 0.0), (4.6, 2.2), (3.8, 4.6), (3.2, 5.2)], sides=8, axis="z",
                  bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.0))
  # Four rooted obsidian anchor claws radiating out to radius 7.0 m + glowing violet center band!
  for k in range(4):
    ang = math.radians(45.0 + k * 90.0)
    cx, cy = math.cos(ang), math.sin(ang)
    m.merge(rod((cx * 3.2, cy * 3.2, 3.8), (cx * 7.0, cy * 7.0, 0.0), r0=1.1, r1=0.45, sides=4,
                bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  m.merge(revolve([(4.5, 2.0), (4.3, 3.2)], sides=8, axis="z", bone="body",
                  part=MAT_PAINT, flags=TRI_SHINY, smooth=True))

  tags = [
      TagDef("gun", "body", (0.0, 0.0, 5.0), (0.0, 0.0, 1.0)),
      TagDef("center", "body", (0.0, 0.0, 2.6), (1.0, 0.0, 0.0)),
  ]
  return Figure("flak", m, sk, paint_thorn_ground, [AnimDef("stand", [{}], ticks=12, loop=True)],
                tags=tags, skin_size=64, radius=7.5, height=5.5)


def build_flak_gun():
  """Build `flak_gun` (`FIG_FLAK_GUN` — SPIRE CROWN): 4 curved black petals opening to launch violet plasma."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Glowing violet plasma heart at the top of the spire!
  m.merge(revolve([(0.3, 0.5), (2.2, 2.5), (2.0, 5.0), (0.3, 6.2)], sides=6, axis="z",
                  bone="body", part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=2.2, lamp="muzzle"))
  # Four tall curved obsidian spire petals that flare open in `fire(4f)`!
  petals = []
  for k in range(4):
    bname = f"p_{k}"
    ang = math.radians(k * 90.0)
    cx, cy = math.cos(ang), math.sin(ang)
    tx, ty = -cy, cx
    sk.add(bname, "body", (cx * 2.2, cy * 2.2, 1.0))
    petals.append((bname, ang))
    pts_a = [
        (cx * 2.4 + tx * 1.1, cy * 2.4 + ty * 1.1, 0.4),
        (cx * 3.4 + tx * 1.4, cy * 3.4 + ty * 1.4, 4.5),
        (cx * 2.6 + tx * 0.4, cy * 2.6 + ty * 0.4, 8.6),
    ]
    pts_b = [
        (cx * 2.4 - tx * 1.1, cy * 2.4 - ty * 1.1, 0.4),
        (cx * 3.4 - tx * 1.4, cy * 3.4 - ty * 1.4, 4.5),
        (cx * 2.6 - tx * 0.4, cy * 2.6 - ty * 0.4, 8.6),
    ]
    pm = quad_strip(pts_a, pts_b, bone=bname, part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=2.0)
    pm.ensure_outward_from((0.0, 0.0, 4.0))
    m.merge(pm)
  m.merge(revolve([(2.8, 0.2), (2.6, 1.2)], sides=6, axis="z", bone="body", part=MAT_PAINT, smooth=True))

  fire_poses = []
  for step in range(4):
    flare = 28.0 if (step % 2 == 0) else 10.0
    p = {}
    for bname, ang in petals:
      # Tilt each petal outward radially!
      p[bname] = (-flare * math.sin(ang), flare * math.cos(ang), 0.0)
    fire_poses.append(p)
  anims = [AnimDef("fire", fire_poses, ticks=4, loop=True), AnimDef("stand", [{}], ticks=12, loop=True)]
  tags = [
      TagDef("muzzle", "body", (0.0, 0.0, 6.8), (1.0, 0.0, 0.6)),
      TagDef("center", "body", (0.0, 0.0, 3.8), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("muzzle", (1.00, 0.46, 1.00), size_m=2.8, kind=LAMP_HEAD, mirrors=False)]
  return Figure("flak_gun", m, sk, paint_thorn_ground, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=7.0, height=9.0)


def build_dish():
  """Build `dish` (`FIG_DISH` — EYE): 22 m curved obsidian stalk holding a huge sweeping violet eye."""
  sk = Skeleton()
  sk.add("base", "root", (0.0, 0.0, 0.0))
  sk.add("head", "base", (0.0, 0.0, 14.5))
  m = Mesh()

  # Sculpted curved organic obsidian stalk rising from z = 0..15 m with 3 anchor roots!
  m.merge(revolve([(5.4, 0.0), (3.4, 3.2), (2.2, 8.5), (2.6, 13.5), (1.6, 15.0)],
                  sides=8, axis="z", bone="base", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.0))
  for k in range(3):
    ang = math.radians(k * 120.0)
    m.merge(rod((math.cos(ang) * 2.4, math.sin(ang) * 2.4, 4.5),
                (math.cos(ang) * 7.2, math.sin(ang) * 7.2, 0.0),
                r0=1.2, r1=0.45, sides=4, bone="base", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))

  # Giant floating black horned cradle holding a blazing white-violet alien EYE aiming +x (`turn` 8f)!
  m.merge(revolve([(0.6, -4.2), (4.6, -2.0), (5.2, 0.5), (3.2, 2.2)], sides=8, axis="x",
                  center=(0.0, 0.0, 15.8), bone="head", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  # Luminous cyclops iris & white-hot pupil gazing forward along +x!
  m.merge(revolve([(0.4, 1.2), (3.8, 2.2), (1.8, 3.6), (0.3, 4.0)], sides=8, axis="x",
                  center=(0.0, 0.0, 15.8), bone="head", part=MAT_CORE_W, smooth=True, importance=2.6, lamp="beacon"))
  # Twin curved obsidian brow horns arching above & below the sweeping eye!
  for sgn in (1.0, -1.0):
    m.merge(rod((-1.0, sgn * 3.8, 16.0), (4.5, sgn * 5.8, 16.0 + sgn * 3.8), r0=0.9, r1=0.25,
                sides=4, bone="head", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))

  anims = [
      AnimDef("turn", [{"head": (0.0, 0.0, k * 45.0)} for k in range(8)], ticks=8, loop=True),
      AnimDef("stand", [{}], ticks=12, loop=True),
  ]
  tags = [
      TagDef("beacon", "head", (4.2, 0.0, 15.8), (1.0, 0.0, 0.0)),
      TagDef("center", "base", (0.0, 0.0, 11.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("beacon", (1.00, 0.42, 1.00), size_m=3.6, kind=LAMP_BEACON, mirrors=True)]
  return Figure("dish", m, sk, paint_thorn_ground, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=9.0, height=22.0)


def build_site():
  """Build `site` (`FIG_SITE` — POD): clawed black alien incubator pod hatching 3 glowing violet seekers."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("pods", "body", (-1.0, 0.0, 4.5))
  m = Mesh()

  # Organic cupped black pod cradle on 4 splayed claw feet (z = 0..5.2 m).
  m.merge(revolve([(5.4, 0.0), (6.4, 2.2), (5.8, 4.8), (3.4, 5.5)], sides=8, axis="z",
                  bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  for k in range(4):
    ang = math.radians(45.0 + k * 90.0)
    m.merge(rod((math.cos(ang) * 4.5, math.sin(ang) * 4.5, 3.2),
                (math.cos(ang) * 8.4, math.sin(ang) * 8.4, 0.0),
                r0=1.2, r1=0.45, sides=4, bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  for sy, ln in ((3.2, "head_l"), (-3.2, "head_r")):
    m.merge(box((6.2, sy, 3.4), (1.2, 1.2, 1.0), bone="body", part=MAT_PAINT, smooth=True, lamp=ln))

  # Three angled glowing violet seeker-missiles poised to hatch at +42 deg!
  for sy in (-2.8, 0.0, 2.8):
    m.merge(rod((-2.2, sy, 4.6), (5.6, sy, 10.6), r0=1.05, r1=0.22, sides=6,
                bone="pods", part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=2.0))
    m.merge(rod((-2.4, sy, 4.4), (1.8, sy, 7.6), r0=1.25, r1=1.08, sides=6,
                bone="pods", part=MAT_PAINT, flags=TRI_SHINY, smooth=True))

  anims = [
      AnimDef("raised", [{}], ticks=12, loop=True),
      AnimDef("launch", [{"pods.pos": (-1.5, 0.0, -1.2)}, {"pods.pos": (-2.8, 0.0, -2.2)}], ticks=6, loop=False),
  ]
  tags = [
      TagDef("head_l", "body", (6.8, 3.2, 3.4), (1.0, 0.0, 0.0)),
      TagDef("head_r", "body", (6.8, -3.2, 3.4), (1.0, 0.0, 0.0)),
      TagDef("launch", "pods", (5.8, 0.0, 10.8), (0.76, 0.0, 0.65)),
  ]
  lamps = [
      LampDef("head_l", (0.96, 0.40, 1.00), size_m=1.5, kind=LAMP_HEAD, mirrors=False),
      LampDef("head_r", (0.96, 0.40, 1.00), size_m=1.5, kind=LAMP_HEAD, mirrors=False),
  ]
  return Figure("site", m, sk, paint_thorn_ground, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=10.5, height=11.5)
