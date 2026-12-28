"""Alien Thorn aircraft & ordnance figures for SKYFORGE 2 (`theme.md` Step 3).

Same figure IDs, sizes, tags, lamps, and parts as before, completely resculpted to THE THORN:
glossy curved jet-black obsidian shells (`TRI_SHINY`), pale lavender-silver rim edge highlights
for dark-ground readability, floating detached blades/petals hovering beside each core, glowing
violet-magenta internal seams/eyes (`shine=28..30`), and leaking violet damage parts (`dmg`):

  `sparrow` (`FIG_SPARROW`) THORNLING: 16 m black claw fighter with two floating curved scythe
                            blades (`fly` 8f, `bank_l`, `bank_r`, `open` blades splayed wide;
                            `wing_l` detachable part for Razor!).
  `dart`    (`FIG_DART`)    NEEDLE: 19 m razor-flat black splinter with detached floating side
                            thorns & violet plasma tail.
  `kettle`  (`FIG_KETTLE`)  BLOOM: 36 m alien lotus bomber (6 curved black petals around a
                            blazing violet spore belly; `fly` 4f, `sweep_l`, `sweep_r`, `open`
                            blossoming petals wide open; articulated sweeping tail eye!).
  `missile` (`FIG_MISSILE`) Paintable sleek plasma seeker (blue-white ours / violet Thorn).
  `bomb`    (`FIG_BOMB`)    Pulsing violet spore-plasma bomb caged in curved black thorns.
  `rocket`  (`FIG_ROCKET`)  Razor glowing plasma bolt dart.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, PartDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_TAIL,
    loft, revolve, rod, box, wedge, quad_strip,
    fbm3, smoothstep,
)

MAT_SHELL = 1        # glossy jet-black alien carapace with crisp pale-lavender rim highlight
MAT_PAINT = 2        # repaintable alien carapace accent (violet default; crimson for Razor!)
MAT_GLOW = 3         # searing violet-magenta inner energy seam / eye / plasma core
MAT_CORE_W = 4       # white-hot violet core center (turns bright white before firing!)
MAT_SHARD = 5        # semi-translucent dark-violet floating energy fin (TRI_GLASS)
MAT_DMG = 6          # cracked shell leaking searing magenta-violet energy (`dmg` part)


def _falloff(lo, hi, x):
  """Return 1.0 when x <= lo, smoothly falling to 0.0 when x >= hi."""
  return 1.0 - smoothstep(lo, hi, x)


def paint_thorn_air(P, N, part, hidden):
  """3D shader for THE THORN: glossy obsidian carapace, bright rim seams, glowing violet cores."""
  n = len(P)
  rgb = np.zeros((n, 3), dtype=np.float64)
  shine = np.zeros(n, dtype=np.uint8)
  opaque = np.ones(n, dtype=bool)
  is_paint = np.zeros(n, dtype=bool)

  g = fbm3(P, scale=0.28, octaves=3, seed=31)
  up_k = smoothstep(-0.25, 0.70, N[:, 2])
  # Crisp glowing violet/lavender contour rim lines so black shells ALWAYS read over dark basalt/void!
  edge_rim = smoothstep(0.55, 0.92, np.abs(N[:, 1]) * 0.7 + np.abs(N[:, 2]) * 0.5)
  vein = _falloff(0.04, 0.14, np.abs(np.sin(P[:, 0] * 0.65 + g * 2.2)))

  # 1. Glossy near-black obsidian carapace with crisp tight specular highlight
  #    and razor-thin deep-violet contour veins for dark-ground readability.
  m_sh = part == MAT_SHELL
  if np.any(m_sh):
    c_dk = np.array([0.02, 0.02, 0.04])
    c_hi = np.array([0.16, 0.15, 0.22])
    c_vein = np.array([0.50, 0.09, 0.62])
    spec = smoothstep(0.55, 0.94, up_k[m_sh])
    col = c_dk[None, :] * (1.0 - spec[:, None] * 0.85) + c_hi[None, :] * (spec[:, None] * 0.85)
    col = col + np.array([0.10, 0.08, 0.16])[None, :] * (edge_rim[m_sh, None] * 0.50)
    vk = vein[m_sh] * 0.36
    col = col * (1.0 - vk[:, None]) + c_vein[None, :] * vk[:, None]
    rgb[m_sh] = col * (1.0 - hidden[m_sh, None] * 0.20)
    shine[m_sh] = (vk * 16.0).astype(np.uint8)

  # 2. Repaintable alien trim / ace accent (shine=0 so skin.py packs into paint palette range!).
  m_pt = part == MAT_PAINT
  if np.any(m_pt):
    col = np.array([0.62, 0.14, 0.76])[None, :] * (0.86 + 0.18 * up_k[m_pt, None])
    rgb[m_pt] = col * (1.0 - hidden[m_pt, None] * 0.18)
    is_paint[m_pt] = True

  # 3. Deep violet alien flesh (0x8_1_9 family) with brighter vein web & white-hot center core.
  m_gl = part == MAT_GLOW
  if np.any(m_gl):
    pg = P[m_gl]
    v_web = smoothstep(0.70, 0.94, np.abs(np.sin(pg[:, 0] * 0.55 + pg[:, 1] * 0.55 + g[m_gl] * 2.2)))
    c_hot = _falloff(1.6, 4.8, np.hypot(pg[:, 0], pg[:, 1]))
    c_deep = np.array([0.36, 0.06, 0.46])
    c_vein = np.array([0.74, 0.22, 0.88])
    c_core = np.array([0.98, 0.84, 1.00])
    col = c_deep[None, :] * (1.0 - v_web[:, None] * 0.72) + c_vein[None, :] * (v_web[:, None] * 0.72)
    col = col * (1.0 - c_hot[:, None] * 0.88) + c_core[None, :] * (c_hot[:, None] * 0.88)
    rgb[m_gl] = col * (0.88 + 0.16 * g[m_gl, None])
    shine[m_gl] = np.where(c_hot > 0.45, 30, np.where(v_web > 0.45, 22, 12)).astype(np.uint8)

  # 4. White-hot magenta energy focus (eyes, plasma throats).
  m_cw = part == MAT_CORE_W
  if np.any(m_cw):
    rgb[m_cw] = np.array([0.98, 0.84, 1.00])
    shine[m_cw] = 31

  # 5. Translucent violet floating energy vanes.
  m_sd = part == MAT_SHARD
  if np.any(m_sd):
    rgb[m_sd] = np.array([0.76, 0.28, 0.98])
    shine[m_sd] = 22

  # 6. Cracked damage leaking intense white-magenta fire (`dmg` part).
  m_dm = part == MAT_DMG
  if np.any(m_dm):
    crack = smoothstep(0.35, 0.72, g[m_dm])
    col = np.array([0.14, 0.04, 0.18])[None, :] * (1.0 - crack[:, None]) + np.array([1.0, 0.42, 0.96])[None, :] * crack[:, None]
    rgb[m_dm] = col
    shine[m_dm] = (crack * 30.0).astype(np.uint8)

  return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint


def _curved_blade(m, sgn, bone, x_fwd, x_aft, y_in, y_out, z_mid, arch_z, vis=None):
  """Sculpt a sleek curved glossy-black alien scythe blade with glowing violet inner seam."""
  # Tapered 4-station curved talon sweeping forward and slightly inward like a crab claw / thorn!
  pts_l = [
      (x_aft,           sgn * y_in,                  z_mid - 0.15),
      (0.35 * x_aft + 0.65 * x_fwd, sgn * (y_in * 0.45 + y_out * 0.55), z_mid + arch_z),
      (x_fwd * 0.92,    sgn * (y_out * 0.92),        z_mid + arch_z * 0.45),
      (x_fwd + 1.4,     sgn * (y_out * 0.78),        z_mid - 0.10),
  ]
  pts_t = [
      (x_aft - 1.8,     sgn * (y_in + 0.6),          z_mid - 0.20),
      (0.55 * x_aft + 0.45 * x_fwd, sgn * (y_in * 0.25 + y_out * 0.75), z_mid + arch_z * 0.75),
      (x_fwd * 0.55,    sgn * (y_out * 1.02),        z_mid + arch_z * 0.25),
      (x_fwd + 1.4,     sgn * (y_out * 0.78),        z_mid - 0.10),
  ]
  bm = quad_strip(pts_l, pts_t, bone=bone, part=MAT_SHELL,
                  flags=TRI_SHINY | TRI_BOTH, importance=2.2, vis=vis)
  bm.ensure_outward_from((0.0, sgn * 0.5 * (y_in + y_out), -25.0))
  m.merge(bm)
  # Crisp glowing inner seam edge running along the curved inner face of the blade!
  gm = quad_strip(
      [pts_l[0], pts_l[1], pts_l[2]],
      [(p[0] - 0.4, p[1] - sgn * 0.35, p[2] - 0.25) for p in (pts_l[0], pts_l[1], pts_l[2])],
      bone=bone, part=MAT_PAINT, flags=TRI_SHINY | TRI_BOTH, importance=1.6, vis=vis,
  )
  gm.ensure_outward_from((0.0, 0.0, 0.0))
  m.merge(gm)


def build_sparrow():
  """Build `sparrow` (`FIG_SPARROW` — THORNLING): 16 m glossy-black claw fighter with opening blades."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("blade_l", "body", (0.0, 2.6, 0.0))
  sk.add("blade_r", "body", (0.0, -2.6, 0.0))
  sk.add("core", "body", (0.0, 0.0, 0.0))
  m = Mesh()

  # Curved organic black teardrop carapace core (x = -5.6..+4.6 m) cradling a glowing violet eye!
  m.merge(revolve([
      (0.15, -5.6), (1.05, -3.2), (1.65, -0.4), (1.58, 2.2), (0.95, 4.0), (0.18, 4.6),
  ], sides=6, axis="x", bone="body", part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.2))
  # Glowing central alien cyclops eye / weapon focus at front & glowing engine vent at rear!
  m.merge(revolve([(0.12, 3.2), (0.82, 4.2), (0.18, 5.1)], sides=6, axis="x",
                  bone="core", part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=1.8))
  m.merge(revolve([(0.08, -7.2), (0.92, -5.2), (0.25, -4.4)], sides=6, axis="x",
                  bone="core", part=MAT_CORE_W, smooth=True, lamp="engine"))
  # Curved dorsal obsidian spine crest arching cleanly backward!
  m.merge(quad_strip([(-0.4, 0.0, 1.4), (-5.8, 0.0, 0.6)],
                     [(-2.2, 0.0, 3.3), (-6.8, 0.0, 2.2)],
                     bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=1.4))

  # TWO FLOATING DETACHED CURVED SCYTHE CLAW BLADES (extended 20% longer for clear grabbing-claw
  # silhouette from behind at 150 m; left blade on `wing_l` so Razor can lose his left blade!).
  _curved_blade(m,  1.0, "blade_l", x_fwd=7.4, x_aft=-5.0, y_in=3.1, y_out=9.4, z_mid=0.15, arch_z=1.15, vis="wing_l")
  _curved_blade(m, -1.0, "blade_r", x_fwd=7.4, x_aft=-5.0, y_in=3.1, y_out=9.4, z_mid=0.15, arch_z=1.15, vis=None)
  # Lower floating ventral fang under each blade for unmistakable open-claw silhouette!
  for sgn, bname, vname in ((1.0, "blade_l", "wing_l"), (-1.0, "blade_r", None)):
    _curved_blade(m, sgn, bname, x_fwd=4.8, x_aft=-4.2, y_in=2.8, y_out=6.6, z_mid=-1.35, arch_z=-0.78, vis=vname)

  # Optional damage part (`dmg`): cracked violet energy leak & floating scorched splinters!
  m.merge(wedge((0.6, 1.8, 0.4), (3.4, 1.8, 1.6), top_scale=(0.45, 0.45),
                bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  # Animations:
  #   0: fly (8f subtle pulsing float of detached claw blades + pulsing core!)
  #   1: bank_l
  #   2: bank_r
  #   3: open (ATTACK! Twin claw blades splay dramatically wide open & pitch forward!)
  fly_poses = []
  for k in range(8):
    s = math.sin(2.0 * math.pi * k / 8.0)
    fly_poses.append({
        "blade_l.pos": (0.0, 0.25 * s, 0.18 * s),
        "blade_r.pos": (0.0, -0.25 * s, 0.18 * s),
        "blade_l": (4.0 * s, 0.0, 3.0 * s),
        "blade_r": (-4.0 * s, 0.0, -3.0 * s),
    })
  p_open = {
      "blade_l.pos": (0.6, 1.4, 0.35),
      "blade_r.pos": (0.6, -1.4, 0.35),
      "blade_l": (16.0, 0.0, 22.0),
      "blade_r": (-16.0, 0.0, -22.0),
  }
  anims = [
      AnimDef("fly", fly_poses, ticks=4, loop=True),
      AnimDef("bank_l", [{"body": (-30.0, 0.0, 0.0)}], ticks=12, loop=False),
      AnimDef("bank_r", [{"body": (30.0, 0.0, 0.0)}], ticks=12, loop=False),
      AnimDef("open", [p_open], ticks=12, loop=False),
  ]
  tags = [
      TagDef("muzzle_l", "blade_l", (8.2, 6.2, 0.15), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "blade_r", (8.2, -6.2, 0.15), (1.0, 0.0, 0.0)),
      TagDef("engine", "core", (-6.2, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("tail", "body", (-6.0, 0.0, 0.2), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "blade_l", (6.8, 9.4, 0.35), (0.0, 1.0, 0.0)),
      TagDef("tip_r", "blade_r", (6.8, -9.4, 0.35), (0.0, -1.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  # Tighter (1/3 smaller) intense white-violet core lamps so the black claw silhouette stays crisp!
  lamps = [
      LampDef("muzzle_l", (1.00, 0.72, 1.00), size_m=1.15, kind=LAMP_HEAD, mirrors=False),
      LampDef("muzzle_r", (1.00, 0.72, 1.00), size_m=1.15, kind=LAMP_HEAD, mirrors=False),
      LampDef("engine", (0.98, 0.56, 1.00), size_m=1.35, kind=LAMP_TAIL, mirrors=True),
  ]
  parts = [PartDef("dmg", default_on=False), PartDef("wing_l", default_on=True)]
  return Figure("sparrow", m, sk, paint_thorn_air, anims, tags=tags, lamps=lamps,
                parts=parts, skin_size=128, radius=9.2, height=5.4)


def build_dart():
  """Build `dart` (`FIG_DART` — NEEDLE): 19 m razor-flat black alien splinter with floating side thorns."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("flame", "body", (-8.0, 0.0, 0.0))
  m = Mesh()

  # Ultra-long razor-flat obsidian diamond splinter (x = -8.2..+11.2 m -> 19.4 m long!).
  splinter_specs = [
      (-8.2, 1.6, 0.45),
      (-3.0, 2.4, 0.65),
      ( 3.0, 1.8, 0.55),
      ( 8.2, 0.7, 0.28),
      (11.2, 0.06, 0.06),
  ]
  rings = [
      [(x, ry, 0.0), (x, 0.0, rz), (x, -ry, 0.0), (x, 0.0, -rz * 0.8)]
      for (x, ry, rz) in splinter_specs
  ]
  m.merge(loft(rings, cap_start=True, cap_end=True, bone="body",
               part=MAT_SHELL, flags=TRI_SHINY, smooth=True, importance=2.4))
  # Glowing violet dorsal seam running down the entire flat splinter spine!
  m.merge(quad_strip([(-7.2, 0.35, 0.58), (8.2, 0.14, 0.34)],
                     [(-7.2, -0.35, 0.58), (8.2, -0.14, 0.34)],
                     bone="body", part=MAT_GLOW, flags=TRI_BOTH, importance=1.8))

  # Two razor-thin detached floating swept wing splinters hovering outside the core (15.0 m span)!
  for sgn in (1.0, -1.0):
    sm = quad_strip(
        [(3.2, sgn * 3.1, 0.05), (-7.2, sgn * 3.2, 0.05)],
        [(-3.6, sgn * 7.5, 0.25), (-8.4, sgn * 7.4, 0.20)],
        bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH, importance=2.2,
    )
    sm.ensure_outward_from((-2.5, sgn * 5.0, -25.0))
    m.merge(sm)
    # Floating violet plasma membrane bridging the air gap!
    gm = quad_strip(
        [(1.8, sgn * 2.1, 0.05), (-6.4, sgn * 2.0, 0.05)],
        [(1.8, sgn * 3.0, 0.05), (-6.4, sgn * 3.1, 0.05)],
        bone="body", part=MAT_SHARD, flags=TRI_GLASS | TRI_BOTH,
    )
    gm.ensure_outward_from((-2.0, sgn * 2.5, -25.0))
    m.merge(gm)

  # Blazing violet-white lance tail exhaust!
  m.merge(revolve([(0.05, -13.6), (0.82, -9.8), (1.05, -8.0)], sides=5, axis="x",
                  bone="flame", part=MAT_CORE_W, smooth=True, lamp="engine"))
  m.merge(box((0.5, 3.8, 0.1), (3.0, 2.8, 0.8), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  fly_poses = [
      {"flame.pos": (0.0 if (k % 2 == 0) else -1.3, 0.0, 0.0), "flame": (k * 45.0, 0.0, 0.0)}
      for k in range(4)
  ]
  anims = [
      AnimDef("fly", fly_poses, ticks=3, loop=True),
      AnimDef("bank_l", [{"body": (-34.0, 0.0, 0.0)}], ticks=12, loop=False),
      AnimDef("bank_r", [{"body": (34.0, 0.0, 0.0)}], ticks=12, loop=False),
  ]
  tags = [
      TagDef("muzzle_l", "body", (7.0, 1.4, 0.0), (1.0, 0.0, 0.0)),
      TagDef("muzzle_r", "body", (7.0, -1.4, 0.0), (1.0, 0.0, 0.0)),
      TagDef("engine", "flame", (-9.0, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("tail", "body", (-8.2, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "body", (-5.5, 7.5, 0.2), (0.0, 1.0, 0.0)),
      TagDef("tip_r", "body", (-5.5, -7.5, 0.2), (0.0, -1.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("muzzle_l", (0.98, 0.48, 1.00), size_m=1.8, kind=LAMP_HEAD, mirrors=False),
      LampDef("muzzle_r", (0.98, 0.48, 1.00), size_m=1.8, kind=LAMP_HEAD, mirrors=False),
      LampDef("engine", (0.88, 0.28, 1.00), size_m=2.8, kind=LAMP_TAIL, mirrors=True),
  ]
  return Figure("dart", m, sk, paint_thorn_air, anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=11.0, height=3.2)


def build_kettle():
  """Build `kettle` (`FIG_KETTLE` — BLOOM): 36 m alien lotus bomber with opening petals & tail eye."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("turret", "body", (-13.5, 0.0, 0.8))
  sk.add("petals_u", "body", (4.0, 0.0, 3.2))
  sk.add("petals_l", "body", (2.0, 3.6, 0.0))
  sk.add("petals_r", "body", (2.0, -3.6, 0.0))
  sk.add("petals_d", "body", (2.0, 0.0, -3.2))
  m = Mesh()

  # Glowing violet spore-sac core suspended inside the obsidian petals!
  m.merge(revolve([
      (0.8, -11.0), (2.4, -6.0), (3.8, 0.0), (4.2, 5.0), (3.2, 9.5), (0.6, 12.2),
  ], sides=8, axis="x", bone="body", part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=2.4))

  # Six huge curved glossy-black lotus petals enveloping the glowing core (opening wide in `open`!)
  # Upper & lower petals + 2 left & 2 right sweeping wing-petals (36 m span)!
  petal_specs = [
      ("petals_u", 0.0,    5.2, 13.5, -10.0, 3.5),
      ("petals_d", 180.0,  5.2, 13.0,  -9.5, 3.5),
      ("petals_l", 75.0,  16.8, 10.5,  -8.5, 4.8),
      ("petals_l", 118.0, 14.5,  7.0, -11.5, 4.2),
      ("petals_r", -75.0, 16.8, 10.5,  -8.5, 4.8),
      ("petals_r", -118.0,14.5,  7.0, -11.5, 4.2),
  ]
  for bname, ang_deg, reach, x_f, x_b, w in petal_specs:
    rad = math.radians(ang_deg)
    sy, sz = math.sin(rad), math.cos(rad)
    ty, tz = math.cos(rad), -math.sin(rad)
    # Curved cupped petal arching forward from x_b to x_f and outward to `reach`.
    p0 = (x_b, sy * 2.8, sz * 2.8)
    p1 = (0.35 * x_b + 0.65 * x_f, sy * (reach * 0.58), sz * (reach * 0.58))
    p2 = (x_f, sy * reach, sz * reach)
    pts_a = [
        (p0[0], p0[1] + ty * w * 0.45, p0[2] + tz * w * 0.45),
        (p1[0], p1[1] + ty * w,        p1[2] + tz * w),
        (p2[0], p2[1] + ty * w * 0.25, p2[2] + tz * w * 0.25),
    ]
    pts_b = [
        (p0[0], p0[1] - ty * w * 0.45, p0[2] - tz * w * 0.45),
        (p1[0], p1[1] - ty * w,        p1[2] - tz * w),
        (p2[0], p2[1] - ty * w * 0.25, p2[2] - tz * w * 0.25),
    ]
    pm = quad_strip(pts_a, pts_b, bone=bname, part=MAT_SHELL,
                    flags=TRI_SHINY | TRI_BOTH, importance=2.2)
    pm.ensure_outward_from((0.0, 0.0, 0.0))
    m.merge(pm)

  # Four detached floating glowing thruster pods orbiting beside the wing petals!
  for sy, sz in ((-11.0, 1.5), (11.0, 1.5), (-6.5, -2.5), (6.5, -2.5)):
    m.merge(revolve([(0.15, -4.5), (1.35, -1.0), (0.85, 3.8), (0.15, 5.2)],
                    sides=5, axis="x", center=(0.0, sy, sz), bone="body",
                    part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
    m.merge(revolve([(0.15, -6.5), (0.95, -4.2)], sides=5, axis="x", center=(0.0, sy, sz),
                    bone="body", part=MAT_CORE_W, smooth=True,
                    lamp="engine_l" if sy > 0 else "engine_r"))

  # Articulated glowing alien TAIL EYE (`turret` bone) at rear (-13.5..-17.5 m) that sweeps & shoots!
  m.merge(revolve([(0.2, -16.8), (2.2, -15.2), (2.4, -13.2), (1.2, -12.0)],
                  sides=6, axis="x", center=(0.0, 0.0, 0.8), bone="turret",
                  part=MAT_SHELL, flags=TRI_SHINY, smooth=True))
  m.merge(revolve([(0.2, -17.6), (1.35, -16.6), (0.5, -15.6)],
                  sides=6, axis="x", center=(0.0, 0.0, 0.8), bone="turret",
                  part=MAT_CORE_W, smooth=True, lamp="muzzle"))

  m.merge(box((2.0, 4.5, 1.5), (5.5, 4.0, 3.0), bone="body", part=MAT_DMG, smooth=True, vis="dmg"))

  # Animations:
  #   0: fly (4f closed pulsing flower + sweeping tail eye)
  #   1: sweep_l
  #   2: sweep_r
  #   3: open (petals blossom dramatically open to release spore bombs!)
  fly_poses = []
  for k in range(4):
    s = math.sin(2.0 * math.pi * k / 4.0)
    fly_poses.append({
        "turret": (0.0, 0.0, 22.0 * s),
        "petals_u": (0.0, -5.0 * s, 0.0),
        "petals_d": (0.0,  5.0 * s, 0.0),
        "petals_l": (5.0 * s, 0.0, 0.0),
        "petals_r": (-5.0 * s, 0.0, 0.0),
    })
  p_open = {
      "petals_u": (0.0, -34.0, 0.0),
      "petals_d": (0.0,  38.0, 0.0),
      "petals_l": (30.0, 0.0, -14.0),
      "petals_r": (-30.0, 0.0, 14.0),
  }
  anims = [
      AnimDef("fly", fly_poses, ticks=6, loop=True),
      AnimDef("sweep_l", [{"turret": (0.0, 0.0, 38.0)}], ticks=12, loop=False),
      AnimDef("sweep_r", [{"turret": (0.0, 0.0, -38.0)}], ticks=12, loop=False),
      AnimDef("open", [p_open], ticks=12, loop=False),
  ]
  tags = [
      TagDef("muzzle", "turret", (-17.6, 0.0, 0.8), (-1.0, 0.0, 0.0)),
      TagDef("engine_l", "body", (-6.0, 11.0, 1.5), (-1.0, 0.0, 0.0)),
      TagDef("engine_r", "body", (-6.0, -11.0, 1.5), (-1.0, 0.0, 0.0)),
      TagDef("bomb_bay", "body", (2.5, 0.0, -4.4), (0.0, 0.0, -1.0)),
      TagDef("turret", "turret", (-13.5, 0.0, 0.8), (-1.0, 0.0, 0.0)),
      TagDef("tail", "body", (-13.5, 0.0, 0.8), (-1.0, 0.0, 0.0)),
      TagDef("tip_l", "petals_l", (2.0, 17.0, 2.0), (0.0, 1.0, 0.0)),
      TagDef("tip_r", "petals_r", (2.0, -17.0, 2.0), (0.0, -1.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("muzzle", (1.00, 0.42, 0.96), size_m=2.8, kind=LAMP_HEAD, mirrors=False),
      LampDef("engine_l", (0.86, 0.24, 1.00), size_m=2.6, kind=LAMP_TAIL, mirrors=False),
      LampDef("engine_r", (0.86, 0.24, 1.00), size_m=2.6, kind=LAMP_TAIL, mirrors=False),
  ]
  return Figure("kettle", m, sk, paint_thorn_air, anims, tags=tags, lamps=lamps,
                parts=[PartDef("dmg", default_on=False)], skin_size=128, radius=19.0, height=11.0)


def build_missile():
  """Build `missile` (`FIG_MISSILE`): 6 m paintable plasma seeker (cyan-white ours / violet Thorn)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("flame", "body", (-3.0, 0.0, 0.0))
  m = Mesh()

  m.merge(revolve([(0.48, -3.0), (0.56, 1.6), (0.05, 3.4)], sides=6, axis="x",
                  bone="body", part=MAT_PAINT, flags=TRI_SHINY, smooth=True, importance=2.2))
  for ang in (0.0, math.pi * 0.5):
    ca, sa = math.cos(ang), math.sin(ang)
    m.merge(quad_strip(
        [(-0.8, ca * 0.48, sa * 0.48), (-3.0, ca * 1.45, sa * 1.45)],
        [(-0.8, -ca * 0.48, -sa * 0.48), (-3.0, -ca * 1.45, -sa * 1.45)],
        bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH,
    ))
  m.merge(revolve([(0.05, -6.2), (0.48, -3.0)], sides=5, axis="x",
                  bone="flame", part=MAT_CORE_W, smooth=True, lamp="engine"))

  fly_poses = [{"flame.pos": (0.0, 0.0, 0.0)}, {"flame.pos": (-0.8, 0.0, 0.0)}]
  tags = [
      TagDef("engine", "flame", (-3.6, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("nose", "body", (3.4, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("engine", (0.86, 0.36, 1.00), size_m=2.2, kind=LAMP_TAIL, mirrors=True)]
  return Figure("missile", m, sk, paint_thorn_air, [AnimDef("fly", fly_poses, ticks=3, loop=True)],
                tags=tags, lamps=lamps, skin_size=64, radius=4.2, height=3.0)


def build_bomb():
  """Build `bomb` (`FIG_BOMB`): glowing violet-orange spore/plasma bomb caged in obsidian claws."""
  sk = Skeleton()
  m = Mesh()

  m.merge(revolve([(0.25, -2.2), (1.15, -1.0), (1.35, 0.2), (1.05, 1.4), (0.15, 2.3)],
                  sides=6, axis="x", part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=2.2))
  for ang in (0.0, math.pi * 0.5):
    ca, sa = math.cos(ang), math.sin(ang)
    m.merge(quad_strip(
        [(1.8, ca * 0.4, sa * 0.4), (-2.5, ca * 1.55, sa * 1.55)],
        [(1.8, -ca * 0.4, -sa * 0.4), (-2.5, -ca * 1.55, -sa * 1.55)],
        part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH,
    ))
  tags = [
      TagDef("nose", "root", (2.3, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("center", "root", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  return Figure("bomb", m, sk, paint_thorn_air, [AnimDef("fall", [{}], ticks=12, loop=True)],
                tags=tags, skin_size=64, radius=2.8, height=2.8)


def build_rocket():
  """Build `rocket` (`FIG_ROCKET`): 5 m glowing plasma bolt with obsidian tail blades."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.0))
  sk.add("flame", "body", (-2.4, 0.0, 0.0))
  m = Mesh()

  m.merge(revolve([(0.38, -2.4), (0.46, 1.4), (0.05, 2.9)], sides=6, axis="x",
                  bone="body", part=MAT_GLOW, flags=TRI_SHINY, smooth=True, importance=2.0))
  for ang in (0.0, math.pi * 0.5):
    ca, sa = math.cos(ang), math.sin(ang)
    m.merge(quad_strip(
        [(-0.9, ca * 0.4, sa * 0.4), (-2.5, ca * 1.2, sa * 1.2)],
        [(-0.9, -ca * 0.4, -sa * 0.4), (-2.5, -ca * 1.2, -sa * 1.2)],
        bone="body", part=MAT_SHELL, flags=TRI_SHINY | TRI_BOTH,
    ))
  m.merge(revolve([(0.05, -5.0), (0.38, -2.4)], sides=5, axis="x",
                  bone="flame", part=MAT_CORE_W, smooth=True, lamp="engine"))

  fly_poses = [{"flame.pos": (0.0, 0.0, 0.0)}, {"flame.pos": (-0.7, 0.0, 0.0)}]
  tags = [
      TagDef("engine", "flame", (-3.0, 0.0, 0.0), (-1.0, 0.0, 0.0)),
      TagDef("nose", "body", (2.9, 0.0, 0.0), (1.0, 0.0, 0.0)),
      TagDef("center", "body", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("engine", (0.86, 0.40, 1.00), size_m=1.8, kind=LAMP_TAIL, mirrors=True)]
  return Figure("rocket", m, sk, paint_thorn_air, [AnimDef("fly", fly_poses, ticks=3, loop=True)],
                tags=tags, lamps=lamps, skin_size=64, radius=3.6, height=2.4)
