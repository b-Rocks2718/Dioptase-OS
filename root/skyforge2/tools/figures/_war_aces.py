"""Alien Thorn Ace aircraft (`ace_twin` SHARDS, `ace_pewter` NOCTURNE, `ace_king` WARDEN CRAFT).

Built on the 3-bladed radial Thorn spindle architecture chosen by Lead (`theme.md`):
  `ace_twin`   (`FIG_ACE_TWIN`)   SHARD A / SHARD B: mirrored asymmetric half of a 3-bladed
                                  alien ship with floating violet coupling prisms along its -y
                                  center seam (paintable for twin accents).
  `ace_pewter` (`FIG_ACE_PEWTER`) NOCTURNE: long, razor-thin, gleaming silver-black 3-bladed
                                  predator with pale ice-violet spine slits.
  `ace_king`   (`FIG_ACE_KING`)   WARDEN'S CRAFT: regal glossy-black & crimson-violet 3-bladed
                                  dread-vessel with a giant spinning glowing violet energy rotor
                                  behind its crown.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_TAIL,
    revolve, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_SHELL = 1        # glossy near-black obsidian carapace with crisp specular highlight
MAT_SILVER = 2       # silver-black metallic carapace for Nocturne
MAT_PAINT = 3        # paintable violet/crimson inner blade edge (is_paint=True on ace_twin)
MAT_GLOW = 4         # searing violet-magenta energy core & coupling prisms
MAT_CORE_W = 5       # white-hot violet focal core
MAT_CRIMSON = 6      # blood-violet / crimson royal accent for Warden Craft
MAT_DMG = 7          # cracked violet energy leak (`dmg` part)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def _make_thorn_ace_shader(paintable=False):
  """Alien Thorn Ace shader: jet-black obsidian, silver-black Nocturne alloy, luminous violet cores."""
  def _paint(P, N, part, hidden):
    n = len(P)
    rgb = np.zeros((n, 3), dtype=np.float64)
    shine = np.zeros(n, dtype=np.uint8)
    opaque = np.ones(n, dtype=bool)
    is_paint = np.zeros(n, dtype=bool)

    g = fbm3(P, scale=0.30, octaves=3, seed=53)
    up_k = smoothstep(-0.25, 0.72, N[:, 2])
    spec = smoothstep(0.55, 0.94, up_k)
    vein = _falloff(0.04, 0.13, np.abs(np.sin(P[:, 0] * 0.65 + g * 2.0)))

    m_sh = part == MAT_SHELL
    if np.any(m_sh):
      col = np.array([0.02, 0.02, 0.04])[None, :] * (1.0 - spec[m_sh, None] * 0.85) + np.array([0.16, 0.15, 0.22])[None, :] * (spec[m_sh, None] * 0.85)
      vk = vein[m_sh] * 0.40
      rgb[m_sh] = (col * (1.0 - vk[:, None]) + np.array([0.82, 0.24, 0.98])[None, :] * vk[:, None]) * (1.0 - hidden[m_sh, None] * 0.20)
      shine[m_sh] = (vk * 24.0).astype(np.uint8)

    m_sv = part == MAT_SILVER
    if np.any(m_sv):
      col = np.array([0.06, 0.07, 0.10])[None, :] * (1.0 - up_k[m_sv, None] * 0.78) + np.array([0.52, 0.56, 0.66])[None, :] * (up_k[m_sv, None] * 0.78)
      rgb[m_sv] = col * (1.0 - hidden[m_sv, None] * 0.18)

    m_pt = part == MAT_PAINT
    if np.any(m_pt):
      rgb[m_pt] = np.array([0.86, 0.22, 0.98])[None, :] * (0.85 + 0.20 * up_k[m_pt, None])
      if paintable:
        is_paint[m_pt] = True
      else:
        shine[m_pt] = 22

    m_gl = part == MAT_GLOW
    if np.any(m_gl):
      rgb[m_gl] = np.array([0.94, 0.28, 1.00])
      shine[m_gl] = 29

    m_cw = part == MAT_CORE_W
    if np.any(m_cw):
      rgb[m_cw] = np.array([0.98, 0.88, 1.00])
      shine[m_cw] = 31

    m_cr = part == MAT_CRIMSON
    if np.any(m_cr):
      rgb[m_cr] = np.array([0.86, 0.10, 0.44])[None, :] * (0.85 + 0.22 * up_k[m_cr, None])
      shine[m_cr] = 24

    m_dm = part == MAT_DMG
    if np.any(m_dm):
      cr = smoothstep(0.35, 0.70, g[m_dm])
      rgb[m_dm] = np.array([0.12, 0.03, 0.16])[None, :] * (1.0 - cr[:, None]) + np.array([1.0, 0.46, 0.98])[None, :] * cr[:, None]
      shine[m_dm] = (cr * 30.0).astype(np.uint8)

    if paintable:
      return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint
    return np.clip(rgb, 0.0, 1.0), shine, opaque

  return _paint


def _radial_petal(m, bone, ang_deg, reach, x_f, x_b, width, mat_shell=MAT_SHELL, mat_edge=MAT_PAINT):
  """Add one detached curved radial alien sickle blade orbiting the central spindle."""
  rad = math.radians(ang_deg)
  sy, sz = math.sin(rad), math.cos(rad)
  ty, tz = math.cos(rad), -math.sin(rad)
  pts_a = [
      (x_b,                  sy * 2.2 + ty * width * 0.55, sz * 2.2 + tz * width * 0.55),
      (0.45 * x_b + 0.55 * x_f, sy * (reach * 0.60) + ty * width, sz * (reach * 0.60) + tz * width),
      (x_f,                  sy * reach + ty * width * 0.18, sz * reach + tz * width * 0.18),
  ]
  pts_b = [
      (x_b,                  sy * 2.2 - ty * width * 0.55, sz * 2.2 - tz * width * 0.55),
      (0.45 * x_b + 0.55 * x_f, sy * (reach * 0.60) - ty * width, sz * (reach * 0.60) - tz * width),
      (x_f,                  sy * reach - ty * width * 0.18, sz * reach - tz * width * 0.18),
  ]
  pm = quad_strip(pts_a, pts_b, bone=bone, part=mat_shell, flags=TRI_SHINY | TRI_BOTH, importance=2.4)
  pm.ensure_outward_from((0.0, 0.0, 0.0))
  m.merge(pm)
  gm = quad_strip([(x_b * 0.85, sy * 2.0, sz * 2.0), (x_f * 0.78, sy * (reach * 0.82), sz * (reach * 0.82))],
                  [(x_b * 0.85, sy * 2.8, sz * 2.8), (x_f * 0.78, sy * (reach * 0.90), sz * (reach * 0.90))],
                  bone=bone, part=mat_edge, flags=TRI_SHINY | TRI_BOTH, importance=1.6)
  m.merge(gm)


def build_ace_twin():
  """Build `ace_twin` (`FIG_ACE_TWIN` — SHARD A / SHARD B): asymmetric half of a 3-bladed ace ship."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("blade", "body", (0.0, 2.2, 0.0))
  m = Mesh()

  # Offset curved obsidian half-spindle (y = +2.2 m) with glowing violet crystal seam along -y!
  m.merge(revolve([(0.14, -7.2), (1.35, -3.5), (1.65, 0.6), (1.15, 4.6), (0.12, 7.6)],
                  sides=6, axis="x", center=(0.0, 2.2, 0.0), bone="body",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  m.merge(revolve([(0.12, -8.0), (0.98, -6.2)], sides=6, axis="x", center=(0.0, 2.2, 0.0),
                  bone="body", part=MAT_CORE_W, smooth=True, lamp="engine"))
  # Asymmetric pair of curved radial blades on the +y outer side (upper-left & lower-left)!
  _radial_petal(m, "blade", ang_deg=55.0,  reach=9.2, x_f=7.0, x_b=-5.4, width=1.45, mat_shell=MAT_SHELL, mat_edge=MAT_PAINT)
  _radial_petal(m, "blade", ang_deg=128.0, reach=8.6, x_f=5.8, x_b=-5.0, width=1.35, mat_shell=MAT_SHELL, mat_edge=MAT_PAINT)
  # Floating luminous violet coupling prisms along the sheared -y inner face (lock with twin half!).
  for sx in (-3.2, 0.2, 3.4):
    m.merge(wedge((sx, -1.8, 0.0), (1.6, 1.4, 0.9), top_scale=(0.35, 0.35),
                  bone="body", part=MAT_GLOW, flags=TRI_SHINY, smooth=True))
  m.merge(box((0.5, 4.5, 0.4), (2.8, 2.6, 1.2), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  fly_poses = [{"blade.pos": (0.0, 0.25 * math.sin(2.0 * math.pi * k / 8.0), 0.18 * math.sin(2.0 * math.pi * k / 8.0))} for k in range(8)]
  anims = [
      AnimDef("fly", fly_poses, ticks=4, loop=True),
      AnimDef("bank_l", [{"body": (-32.0, 0.0, 0.0)}], ticks=12, loop=False),
      AnimDef("bank_r", [{"body": (32.0, 0.0, 0.0)}], ticks=12, loop=False),
  ]
  tags = [
      TagDef("muzzle_l", "blade", (6.8, 7.2, 2.4), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "body", (5.0, -1.5, 0.0), (1.0, 0.0, 0.0)),
      TagDef("engine", "body", (-7.6, 2.2, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("tail", "body", (-7.4, 2.2, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "blade", (6.0, 9.8, 3.0), (0.0, 1.0, 0.0)),
      TagDef("tip_r", "body", (0.0, -2.5, 0.0), (0.0, -1.0, 0.0)),
      TagDef("center", "body", (0.0, 1.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("muzzle_l", (1.00, 0.65, 1.00), size_m=1.2, kind=LAMP_HEAD, mirrors=False),
      LampDef("muzzle_r", (1.00, 0.65, 1.00), size_m=1.2, kind=LAMP_HEAD, mirrors=False),
      LampDef("engine", (0.92, 0.40, 1.00), size_m=1.5, kind=LAMP_TAIL, mirrors=True),
  ]
  return Figure("ace_twin", m, sk, _make_thorn_ace_shader(True), anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=11.0, height=7.2)


def build_ace_pewter():
  """Build `ace_pewter` (`FIG_ACE_PEWTER` — NOCTURNE): long, razor-thin silver-black 3-bladed ace."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Long razor-thin silver-black needle spindle (23 m long: x = -10.5..+12.5 m!).
  m.merge(revolve([(0.12, -10.5), (0.95, -5.0), (1.28, 0.8), (0.92, 6.2), (0.45, 10.2), (0.06, 12.5)],
                  sides=6, axis="x", bone="body", part=MAT_SILVER, flags=TRI_SHINY, smooth=True, importance=2.4))
  m.merge(revolve([(0.10, -11.4), (0.86, -9.6)], sides=6, axis="x", bone="body",
                  part=MAT_CORE_W, smooth=True, lamp="engine"))
  # Three ultra-slender silver-black sweeping radial blades (0, +110, -110 deg, 18.6 m wide)!
  _radial_petal(m, "body", ang_deg=0.0,    reach=6.2, x_f=7.2, x_b=-9.2, width=0.95, mat_shell=MAT_SILVER, mat_edge=MAT_GLOW)
  _radial_petal(m, "body", ang_deg=108.0,  reach=9.6, x_f=5.4, x_b=-8.8, width=1.10, mat_shell=MAT_SILVER, mat_edge=MAT_GLOW)
  _radial_petal(m, "body", ang_deg=-108.0, reach=9.6, x_f=5.4, x_b=-8.8, width=1.10, mat_shell=MAT_SILVER, mat_edge=MAT_GLOW)
  m.merge(box((-0.5, -5.0, 0.2), (2.8, 3.0, 0.8), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  anims = [
      AnimDef("fly", [{}], ticks=12, loop=True),
      AnimDef("bank_l", [{"body": (-34.0, 0.0, 0.0)}], ticks=12, loop=False),
      AnimDef("bank_r", [{"body": (34.0, 0.0, 0.0)}], ticks=12, loop=False),
      AnimDef("roll", [{"body": (k * 45.0, 0.0, 0.0)} for k in range(8)], ticks=4, loop=True),
  ]
  tags = [
      TagDef("muzzle_l", "body", (6.5, 4.0, -0.6), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "body", (6.5, -4.0, -0.6), (1.0, 0.0, 0.0)),
      TagDef("engine", "body", (-10.8, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("tail", "body", (-10.5, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "body", (4.5, 9.4, -2.5), (0.0, 1.0, 0.0)),
      TagDef("tip_r", "body", (4.5, -9.4, -2.5), (0.0, -1.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("muzzle_l", (0.96, 0.78, 1.00), size_m=1.2, kind=LAMP_HEAD, mirrors=False),
      LampDef("muzzle_r", (0.96, 0.78, 1.00), size_m=1.2, kind=LAMP_HEAD, mirrors=False),
      LampDef("engine", (0.86, 0.62, 1.00), size_m=1.6, kind=LAMP_TAIL, mirrors=True),
  ]
  return Figure("ace_pewter", m, sk, _make_thorn_ace_shader(False), anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=12.5, height=9.5)


def build_ace_king():
  """Build `ace_king` (`FIG_ACE_KING` — WARDEN'S CRAFT): regal black & blood-violet dread-craft w/ spinning rotor."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("key", "body", (-4.8, 0.0, 0.4))
  m = Mesh()

  # Crowned glossy-black sovereign dread-hull with blazing blood-violet inner core!
  m.merge(revolve([(0.4, -5.2), (2.2, -2.4), (2.6, 1.5), (1.8, 5.6), (0.3, 8.2)],
                  sides=6, axis="x", bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.4))
  # Three towering sovereign radial crest blades (crimson-violet inner seams)!
  _radial_petal(m, "body", ang_deg=0.0,    reach=7.8, x_f=6.2, x_b=-5.0, width=1.7, mat_shell=MAT_SHELL, mat_edge=MAT_CRIMSON)
  _radial_petal(m, "body", ang_deg=110.0,  reach=9.2, x_f=5.4, x_b=-5.0, width=1.8, mat_shell=MAT_SHELL, mat_edge=MAT_CRIMSON)
  _radial_petal(m, "body", ang_deg=-110.0, reach=9.2, x_f=5.4, x_b=-5.0, width=1.8, mat_shell=MAT_SHELL, mat_edge=MAT_CRIMSON)

  # Giant 16 m spinning luminous violet-white ENERGY ROTOR behind the Warden's craft (8 steps)!
  m.merge(revolve([(0.8, -6.2), (1.3, -4.8), (0.8, -3.6)], sides=6, axis="x",
                  bone="key", part=MAT_CORE_W, smooth=True, lamp="engine"))
  for k in range(3):
    ang = math.radians(k * 120.0)
    sy, sz = math.sin(ang), math.cos(ang)
    ty, tz = math.cos(ang), -math.sin(ang)
    rm = quad_strip(
        [(-5.2, sy * 1.4 + ty * 1.1, 0.4 + sz * 1.4 + tz * 1.1), (-5.2, sy * 8.2 + ty * 0.4, 0.4 + sz * 8.2 + tz * 0.4)],
        [(-5.2, sy * 1.4 - ty * 1.1, 0.4 + sz * 1.4 - tz * 1.1), (-5.2, sy * 8.2 - ty * 0.4, 0.4 + sz * 8.2 - tz * 0.4)],
        bone="key", part=MAT_CRIMSON, flags=TRI_SHINY | TRI_BOTH, importance=2.0,
    )
    m.merge(rm)
  m.merge(box((1.2, 3.8, 0.4), (3.2, 3.2, 1.8), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  fly_poses = [{"key": (k * 45.0, 0.0, 0.0)} for k in range(8)]
  anims = [
      AnimDef("fly", fly_poses, ticks=4, loop=True),
      AnimDef("bank_l", [{"body": (-28.0, 0.0, 0.0), "key": (45.0, 0.0, 0.0)}], ticks=12, loop=False),
      AnimDef("bank_r", [{"body": (28.0, 0.0, 0.0), "key": (45.0, 0.0, 0.0)}], ticks=12, loop=False),
  ]
  tags = [
      TagDef("muzzle_l", "body", (6.4, 4.5, -1.0), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "body", (6.4, -4.5, -1.0), (1.0, 0.0, 0.0)),
      TagDef("engine", "body", (-6.2, 0.0, 0.4), (-1.0, 0.0, 0.0)),
      TagDef("tail", "body", (-6.2, 0.0, 0.4), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "body", (4.0, 9.0, -2.5), (0.0, 1.0, 0.0)),
      TagDef("tip_r", "body", (4.0, -9.0, -2.5), (0.0, -1.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.4), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("muzzle_l", (1.00, 0.36, 0.72), size_m=1.5, kind=LAMP_HEAD, mirrors=False),
      LampDef("muzzle_r", (1.00, 0.36, 0.72), size_m=1.5, kind=LAMP_HEAD, mirrors=False),
      LampDef("engine", (1.00, 0.42, 0.94), size_m=2.0, kind=LAMP_TAIL, mirrors=True),
  ]
  return Figure("ace_king", m, sk, _make_thorn_ace_shader(False), anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=11.0, height=13.5)
