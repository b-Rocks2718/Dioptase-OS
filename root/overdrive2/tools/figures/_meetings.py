"""Meeting characters and props for OVERDRIVE 2 (moped, photographer, people, couple, magnet, stag, dog, lantern).

All figures target 150-380 triangles for crisp night-time silhouettes at 15-40 m while keeping
4-core Dioptase frame rate >= 50 fps. Each figure carries one warm, readable night colour.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, AnimDef, TagDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY, TRI_GLASS,
    LAMP_HEAD, LAMP_TAIL, LAMP_BEACON, LAMP_CABIN,
    box, wedge, slab, rod, revolve, wheel_mesh, quad_strip,
    fbm3, smoothstep,
)

# Shared material part IDs for paint shaders.
M_DARK = 1
M_COAT = 2
M_ACCENT = 3
M_WARM = 4
M_SKIN = 5
M_METAL = 6
M_WHITE = 7
M_TIRE = 8
M_RIM = 9
M_GLASS = 10
M_LAMP_HEAD = 20
M_LAMP_TAIL = 21
M_LAMP_RED = 22
M_LAMP_GLOW = 23


def _lamp_quad(m, p0, p1, p2, p3, bone="root", part=M_LAMP_HEAD, lamp=None,
               flags=0, importance=1.5):
  """Append a single quad (2 triangles) for a lamp lens or flat luminous element."""
  m.merge(quad_strip([p0, p3], [p1, p2], bone=bone, part=part, lamp=lamp,
                     flags=flags, smooth=False, importance=importance))


def build_moped():
  """Build `moped`: Kit (15, oversized racing jacket, bright yellow helmet) on a vintage 50cc moped."""
  sk = Skeleton()
  sk.add("lean", "root", (0.0, 0.0, 0.0))
  sk.add("bike", "lean", (0.0, 0.0, 0.45))
  sk.add("fork", "bike", (0.46, 0.0, 0.66))
  sk.add("rider", "bike", (-0.10, 0.0, 0.74))
  sk.add("torso", "rider", (-0.12, 0.0, 0.82))
  sk.add("head", "torso", (-0.06, 0.0, 1.32))
  sk.add("arm_l", "torso", (-0.08, 0.25, 1.24))
  sk.add("forearm_l", "arm_l", (0.12, 0.27, 1.06))
  sk.add("arm_r", "torso", (-0.08, -0.25, 1.24))
  sk.add("forearm_r", "arm_r", (0.12, -0.27, 1.06))
  sk.add("leg_l", "rider", (-0.10, 0.14, 0.72))
  sk.add("leg_r", "rider", (-0.10, -0.14, 0.72))

  m = Mesh()

  # Compact 14-inch moped wheels (radius 0.27 m, crisp dark rubber tire + alloy hub).
  wr, ww = 0.27, 0.10
  for wx, bname in ((0.60, "fork"), (-0.58, "bike")):
    m.merge(wheel_mesh((wx, 0.0, wr), wr, ww, side_sign=1.0, bone=bname,
                       part_tire=M_TIRE, part_rim=M_RIM, sides=6, rim_ratio=0.50))
    m.merge(wheel_mesh((wx, 0.0, wr), wr, ww * 0.96, side_sign=-1.0, bone=bname,
                       part_tire=M_TIRE, part_rim=M_RIM, sides=6, rim_ratio=0.50))

  # Step-through frame, front apron/leg-shield, slim under-seat motor, rear rack, thin chrome exhaust.
  m.merge(rod((0.46, 0.0, 0.66), (0.60, 0.0, 0.27), r0=0.04, r1=0.035, sides=4,
              bone="fork", part=M_METAL, smooth=True))
  m.merge(wedge((0.44, 0.0, 0.56), (0.14, 0.34, 0.44), top_scale=(0.85, 0.85),
                rot=(0.0, -16.0, 0.0), bone="bike", part=M_WHITE, flags=TRI_SHINY, smooth=True, importance=1.4))
  m.merge(slab((0.36, 0.0, 0.36), (-0.48, 0.0, 0.46), w0=0.14, t0=0.14, w1=0.16, t1=0.20,
               bone="bike", part=M_ACCENT, smooth=True))
  # Long saddle + rear chrome luggage rack + slim exhaust pipe.
  m.merge(box((-0.18, 0.0, 0.73), (0.52, 0.24, 0.12), bone="bike", part=M_DARK, smooth=True))
  m.merge(box((-0.62, 0.0, 0.72), (0.32, 0.24, 0.05), bone="bike", part=M_METAL, smooth=True))
  m.merge(rod((-0.08, -0.14, 0.26), (-0.70, -0.15, 0.34), r0=0.028, r1=0.036, sides=4,
              cap_start=False, bone="bike", part=M_METAL, smooth=True))
  # Handlebars + round vintage headlamp housing!
  m.merge(rod((0.38, -0.34, 0.94), (0.38, 0.34, 0.94), r0=0.022, r1=0.022, sides=4,
              bone="fork", part=M_METAL, smooth=True))
  m.merge(box((0.52, 0.0, 0.88), (0.18, 0.18, 0.18), bone="fork", part=M_WHITE, flags=TRI_SHINY, smooth=True, importance=1.5))

  # Single bright round front headlamp + crisp red rear tail lamp!
  _lamp_quad(m, (0.62, -0.08, 0.80), (0.62, -0.08, 0.96),
             (0.62, 0.08, 0.96), (0.62, 0.08, 0.80),
             bone="fork", part=M_LAMP_HEAD, lamp="head", importance=1.8)
  _lamp_quad(m, (-0.79, 0.06, 0.66), (-0.79, 0.06, 0.76),
             (-0.79, -0.06, 0.76), (-0.79, -0.06, 0.66),
             bone="bike", part=M_LAMP_TAIL, lamp="tail", importance=1.8)

  # Kit (15, slender jeans & sneakers, wearing somebody else's bulky racing jacket with sleeves too long!).
  for sgn, bname in ((1.0, "leg_l"), (-1.0, "leg_r")):
    y = sgn * 0.15
    m.merge(slab((-0.10, y, 0.72), (0.04, y, 0.40), w0=0.12, t0=0.12, w1=0.10, t1=0.10,
                 bone=bname, part=M_DARK, smooth=True))
    m.merge(slab((0.04, y, 0.40), (0.00, y, 0.10), w0=0.10, t0=0.10, w1=0.09, t1=0.09,
                 bone=bname, part=M_DARK, smooth=True))
    m.merge(box((0.05, y, 0.06), (0.22, 0.10, 0.09), bone=bname, part=M_WHITE, smooth=True))

  # Oversized boxy racing jacket torso (broad dropped shoulders + hangs long over hips!).
  m.merge(wedge((-0.11, 0.0, 1.04), (0.28, 0.48, 0.54), top_scale=(1.04, 1.10),
                bone="torso", part=M_COAT, smooth=True, importance=1.8))

  # Oversized sleeves hanging past the wrists right onto the handlebars!
  for sgn, ba, bf in ((1.0, "arm_l", "forearm_l"), (-1.0, "arm_r", "forearm_r")):
    y = sgn * 0.26
    m.merge(slab((-0.08, y, 1.24), (0.12, y + sgn * 0.02, 1.06), w0=0.13, t0=0.13, w1=0.12, t1=0.12,
                 bone=ba, part=M_COAT, smooth=True))
    # Extra-long cuff sleeve extending past hand!
    m.merge(slab((0.12, y + sgn * 0.02, 1.06), (0.37, y + sgn * 0.04, 0.94), w0=0.12, t0=0.12, w1=0.11, t1=0.11,
                 bone=bf, part=M_COAT, smooth=True))
    m.merge(box((0.40, y + sgn * 0.04, 0.93), (0.07, 0.07, 0.07), bone=bf, part=M_SKIN, smooth=True))

  # Unmistakable bright WARM YELLOW full-face helmet (large readable silhouette at 15-40 m at night!).
  m.merge(wedge((-0.04, 0.0, 1.46), (0.30, 0.28, 0.30), top_scale=(0.88, 0.88),
                bone="head", part=M_WARM, flags=TRI_SHINY, smooth=True, importance=2.2))

  tags = [
      TagDef("head", "fork", (0.65, 0.0, 0.88), (1, 0, 0)),
      TagDef("tail", "bike", (-0.82, 0.0, 0.71), (-1, 0, 0)),
      TagDef("eyes", "head", (0.12, 0.0, 1.46), (1, 0, 0)),
  ]
  lamps = [
      LampDef("head", (1.0, 0.94, 0.72), 0.42, LAMP_HEAD, mirrors=True),
      LampDef("tail", (1.0, 0.14, 0.08), 0.30, LAMP_TAIL, mirrors=True),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)

    rgb[part == M_DARK] = np.array([0.14, 0.15, 0.20])
    rgb[part == M_TIRE] = np.array([0.09, 0.09, 0.10])
    rgb[part == M_RIM] = np.array([0.52, 0.54, 0.58])
    rgb[part == M_METAL] = np.array([0.66, 0.68, 0.72])
    rgb[part == M_WHITE] = np.array([0.88, 0.86, 0.80])
    rgb[part == M_ACCENT] = np.array([0.22, 0.46, 0.56])  # vintage teal-blue moped frame
    rgb[part == M_SKIN] = np.array([0.84, 0.68, 0.55])

    # Oversized vintage racing jacket: deep navy with bold white/red racing stripes & pale cuffs!
    is_c = (part == M_COAT)
    if np.any(is_c):
      z = P[is_c, 2]
      stripe_w = np.abs(z - 1.12) < 0.045
      stripe_r = np.abs(z - 1.03) < 0.040
      cuff = P[is_c, 0] > 0.30
      col = np.full((np.sum(is_c), 3), [0.16, 0.20, 0.34])
      col[stripe_w | cuff] = [0.90, 0.89, 0.84]
      col[stripe_r] = [0.84, 0.22, 0.16]
      rgb[is_c] = col
      shine[is_c] = np.where(stripe_w, 6, 0).astype(np.uint8)

    # Bright warm yellow helmet with dark visor across front face (glows faintly so readable at night!).
    is_w = (part == M_WARM)
    if np.any(is_w):
      visor = (N[is_w, 0] > 0.45) & (P[is_w, 2] > 1.38) & (P[is_w, 2] < 1.52)
      rgb[is_w] = np.where(visor[:, None], np.array([0.09, 0.11, 0.15]), np.array([0.98, 0.82, 0.14]))
      shine[is_w] = np.where(visor, 2, 10).astype(np.uint8)

    rgb[part == M_LAMP_HEAD] = np.array([1.0, 0.96, 0.78])
    shine[part == M_LAMP_HEAD] = 31
    rgb[part == M_LAMP_TAIL] = np.array([1.0, 0.16, 0.08])
    shine[part == M_LAMP_TAIL] = 31

    shaded = (part < 20) & (part != M_WARM)
    rgb[shaded] *= (1.0 - 0.18 * hidden[shaded, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # Poses: stand (one foot down), look (looks round), wave (2), ride (2), push (2).
  stand_p = [
      {"lean": (-6.0, 0.0, 0.0), "leg_l": (16.0, 6.0, 0.0), "leg_r": (-8.0, -10.0, 0.0), "torso": (5.0, 0.0, 0.0)},
      {"lean": (-6.0, 0.0, 0.0), "leg_l": (16.0, 6.0, 0.0), "leg_r": (-8.0, -10.0, 0.0), "torso": (5.0, 2.0, 0.0), "head": (0.0, 2.0, 0.0)},
  ]
  look_p = [
      {"lean": (-6.0, 0.0, 0.0), "leg_l": (16.0, 6.0, 0.0), "torso": (6.0, 0.0, 20.0), "head": (0.0, -4.0, 52.0)},
  ]
  wave_p = [
      {"lean": (-5.0, 0.0, 0.0), "leg_l": (16.0, 6.0, 0.0), "torso": (5.0, -4.0, 14.0), "head": (0.0, -4.0, 26.0),
       "arm_r": (-26.0, -108.0, -14.0), "forearm_r": (-14.0, -18.0, 0.0)},
      {"lean": (-5.0, 0.0, 0.0), "leg_l": (16.0, 6.0, 0.0), "torso": (3.0, -4.0, 16.0), "head": (0.0, -4.0, 30.0),
       "arm_r": (-46.0, -118.0, -14.0), "forearm_r": (16.0, -12.0, 0.0)},
  ]
  ride_p = [
      {"torso": (0.0, 12.0, 0.0), "head": (0.0, -8.0, 0.0), "leg_l": (0.0, -16.0, 0.0), "leg_r": (0.0, -16.0, 0.0)},
      {"bike.pos": (0.0, 0.0, 0.02), "torso": (0.0, 14.0, 0.0), "head": (0.0, -10.0, 0.0), "leg_l": (0.0, -16.0, 0.0), "leg_r": (0.0, -16.0, 0.0)},
  ]
  push_p = [
      {"lean": (4.0, 0.0, 0.0), "rider.pos": (-0.08, 0.34, 0.02), "torso": (-8.0, 24.0, -14.0), "head": (0.0, -14.0, -8.0),
       "leg_l": (0.0, -26.0, 0.0), "leg_r": (0.0, 24.0, 0.0)},
      {"lean": (4.0, 0.0, 0.0), "rider.pos": (-0.08, 0.34, 0.00), "torso": (-8.0, 22.0, -12.0), "head": (0.0, -12.0, -6.0),
       "leg_l": (0.0, 24.0, 0.0), "leg_r": (0.0, -26.0, 0.0)},
  ]

  anims = [
      AnimDef("stand", stand_p, ticks=16, loop=True),
      AnimDef("look", look_p, ticks=10, loop=False),
      AnimDef("wave", wave_p, ticks=8, loop=True),
      AnimDef("ride", ride_p, ticks=5, loop=True),
      AnimDef("push", push_p, ticks=8, loop=True),
  ]
  return Figure("moped", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=0.88, height=1.64)


def build_photographer():
  """Build `photographer`: long coat, brimmed hat, tripod press camera, big white flash dish & red light."""
  sk = Skeleton()
  sk.add("body", "root", (-0.36, 0.0, 0.90))
  sk.add("torso", "body", (-0.36, 0.0, 1.02))
  sk.add("head", "torso", (-0.36, 0.0, 1.54))
  sk.add("arm_l", "torso", (-0.34, 0.24, 1.44))
  sk.add("arm_r", "torso", (-0.34, -0.24, 1.44))
  sk.add("tripod", "root", (0.28, 0.0, 0.0))
  sk.add("cam", "tripod", (0.28, 0.0, 1.30))

  m = Mesh()

  # Long flared trench coat + dark boots (crisp silhouette at 15-40 m!).
  for sgn in (1.0, -1.0):
    m.merge(box((-0.34, sgn * 0.12, 0.09), (0.24, 0.11, 0.18), bone="body", part=M_DARK, smooth=True))
  m.merge(wedge((-0.36, 0.0, 0.62), (0.36, 0.50, 0.88), top_scale=(0.76, 0.82),
                bone="body", part=M_COAT, smooth=True, importance=1.8))
  m.merge(wedge((-0.36, 0.0, 1.28), (0.28, 0.46, 0.52), top_scale=(0.94, 1.08),
                bone="torso", part=M_COAT, smooth=True, importance=1.8))

  # Head + classic wide-brimmed press hat!
  m.merge(wedge((-0.35, 0.0, 1.63), (0.20, 0.19, 0.22), top_scale=(0.90, 0.90),
                bone="head", part=M_SKIN, smooth=True, importance=1.6))
  m.merge(wedge((-0.35, 0.0, 1.73), (0.44, 0.42, 0.04), top_scale=(0.96, 0.96),
                bone="head", part=M_DARK, smooth=True, importance=1.6))
  m.merge(wedge((-0.35, 0.0, 1.82), (0.24, 0.22, 0.15), top_scale=(0.78, 0.82),
                bone="head", part=M_DARK, smooth=True, importance=1.5))

  # Arms reaching forward toward the tripod camera.
  for sgn, bname in ((1.0, "arm_l"), (-1.0, "arm_r")):
    y = sgn * 0.24
    m.merge(slab((-0.34, y, 1.44), (-0.02, y * 0.72, 1.26), w0=0.11, t0=0.11, w1=0.09, t1=0.09,
                 bone=bname, part=M_COAT, smooth=True))
    m.merge(box((0.02, y * 0.68, 1.25), (0.09, 0.08, 0.08), bone=bname, part=M_SKIN, smooth=True))

  # Three splayed tripod legs meeting at the central camera head (0.28, 0.0, 1.26)!
  hub = (0.28, 0.0, 1.26)
  for fx, fy in ((0.64, 0.0), (0.04, 0.36), (0.04, -0.36)):
    m.merge(rod(hub, (fx, fy, 0.0), r0=0.024, r1=0.018, sides=4,
                bone="tripod", part=M_METAL, smooth=True, importance=1.4))

  # Vintage press camera box + protruding lens barrel + small blinking red ready light!
  m.merge(box((0.28, 0.0, 1.38), (0.26, 0.26, 0.24), bone="cam", part=M_DARK, smooth=True, importance=1.7))
  m.merge(rod((0.40, 0.0, 1.38), (0.56, 0.0, 1.38), r0=0.075, r1=0.085, sides=6,
              bone="cam", part=M_METAL, smooth=True, importance=1.5))
  # Red ready indicator on top of camera.
  m.merge(box((0.28, 0.0, 1.54), (0.07, 0.07, 0.07), bone="cam", part=M_LAMP_RED, lamp="ready", smooth=True, importance=1.7))

  # Large bright WHITE parabolic flash dish mounted high on the camera's left bracket (unmistakable at 15-40 m!).
  m.merge(rod((0.28, 0.14, 1.40), (0.28, 0.30, 1.62), r0=0.020, r1=0.020, sides=4,
              bone="cam", part=M_METAL, smooth=True))
  # Octagonal shallow flash reflector bowl facing +x, built explicitly around (0.31, 0.30, 1.68).
  r_back, r_front = 0.06, 0.25
  x_back, x_front = 0.23, 0.34
  cy, cz = 0.30, 1.68
  pts_back = []
  pts_front = []
  for i in range(9):
    ang = 2.0 * math.pi * (i % 8) / 8.0
    ca, sa = math.cos(ang), math.sin(ang)
    pts_back.append((x_back, cy + r_back * ca, cz + r_back * sa))
    pts_front.append((x_front, cy + r_front * ca, cz + r_front * sa))
  m.merge(quad_strip(pts_back, pts_front, bone="cam", part=M_WHITE, flags=TRI_BOTH | TRI_SHINY,
                     smooth=True, importance=2.2))
  # Back cap of dish + bright flash bulb face nested inside the dish!
  m.merge(box((0.22, cy, cz), (0.04, 0.14, 0.14), bone="cam", part=M_METAL, smooth=True))
  _lamp_quad(m, (0.33, cy - 0.10, cz - 0.10), (0.33, cy - 0.10, cz + 0.10),
             (0.33, cy + 0.10, cz + 0.10), (0.33, cy + 0.10, cz - 0.10),
             bone="cam", part=M_LAMP_HEAD, lamp="flash", importance=1.9)

  tags = [
      TagDef("ready", "cam", (0.28, 0.0, 1.58), (1, 0, 0)),
      TagDef("flash", "cam", (0.38, 0.30, 1.68), (1, 0, 0)),
      TagDef("lens", "cam", (0.60, 0.0, 1.38), (1, 0, 0)),
  ]
  lamps = [
      LampDef("ready", (1.0, 0.14, 0.10), 0.28, LAMP_BEACON, mirrors=True),
      LampDef("flash", (1.0, 0.98, 0.92), 0.90, LAMP_HEAD, mirrors=True),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n2 = fbm3(P, scale=10.0, octaves=2, seed=71)

    rgb[part == M_COAT] = np.array([0.22, 0.21, 0.24]) + (n2[part == M_COAT, None] - 0.5) * 0.05
    # Warm camel coat collar & hatband accent.
    collar = (part == M_COAT) & (P[:, 2] > 1.44)
    rgb[collar] = np.array([0.52, 0.42, 0.30])
    rgb[part == M_DARK] = np.array([0.11, 0.11, 0.13])
    rgb[part == M_METAL] = np.array([0.62, 0.65, 0.70])
    rgb[part == M_SKIN] = np.array([0.82, 0.66, 0.54])

    # Crisp white flash dish catches night light from 40 m away!
    rgb[part == M_WHITE] = np.array([0.96, 0.95, 0.90])
    shine[part == M_WHITE] = 12
    rgb[part == M_LAMP_RED] = np.array([1.0, 0.14, 0.10])
    shine[part == M_LAMP_RED] = 31
    rgb[part == M_LAMP_HEAD] = np.array([1.0, 0.99, 0.94])
    shine[part == M_LAMP_HEAD] = 31

    shaded = (part < 20) & (part != M_WHITE)
    rgb[shaded] *= (1.0 - 0.20 * hidden[shaded, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # Poses: wait, look, flash, shake (2), wave (2).
  wait_p = [{"arm_r": (-10.0, 14.0, 0.0)}]
  look_p = [{"torso": (0.0, 18.0, 0.0), "head": (0.0, 12.0, 0.0), "arm_l": (0.0, -8.0, 0.0), "arm_r": (0.0, -8.0, 0.0)}]
  flash_p = [{"torso": (0.0, 8.0, 0.0), "head": (0.0, -6.0, 0.0), "arm_r": (-8.0, -18.0, 0.0)}]
  shake_p = [
      {"cam": (0.0, 26.0, 0.0), "torso": (0.0, -4.0, 0.0), "head": (0.0, 6.0, 26.0), "arm_r": (-12.0, 24.0, 0.0)},
      {"cam": (0.0, 26.0, 0.0), "torso": (0.0, -4.0, 0.0), "head": (0.0, 6.0, -26.0), "arm_r": (-12.0, 24.0, 0.0)},
  ]
  wave_p = [
      {"torso": (4.0, -4.0, 0.0), "head": (0.0, -4.0, 8.0), "arm_r": (-32.0, -98.0, -24.0)},
      {"torso": (4.0, -4.0, 0.0), "head": (0.0, -4.0, -6.0), "arm_r": (-56.0, -112.0, -24.0)},
  ]

  anims = [
      AnimDef("wait", wait_p, ticks=12, loop=False),
      AnimDef("look", look_p, ticks=10, loop=False),
      AnimDef("flash", flash_p, ticks=8, loop=False),
      AnimDef("shake", shake_p, ticks=9, loop=True),
      AnimDef("wave", wave_p, ticks=8, loop=True),
  ]
  return Figure("photographer", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=0.72, height=1.92)


def _add_simple_person(m, cx, cy, yaw_deg, bone_torso, bone_head, bone_al, bone_ar,
                       part_coat, part_hat, h_scale=1.0, arms_out=True):
  """Append a crisp low-poly standing person at (cx, cy) facing yaw_deg (~68 tris)."""
  r = math.radians(yaw_deg)
  ca, sa = math.cos(r), math.sin(r)

  def pt(lx, ly, lz):
    return (cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, lz * h_scale)

  # Legs + boots (single solid column split left/right for clean silhouette & low tri count).
  for sgn in (1.0, -1.0):
    m.merge(slab(pt(0.0, sgn * 0.11, 0.88), pt(0.0, sgn * 0.11, 0.04),
                 w0=0.14, t0=0.14, w1=0.11, t1=0.12, bone="root", part=M_DARK, smooth=True))

  # Torso coat.
  m.merge(wedge(pt(0.0, 0.0, 1.18), (0.26, 0.44, 0.56 * h_scale), top_scale=(0.94, 1.08),
                rot=(0.0, 0.0, yaw_deg), bone=bone_torso, part=part_coat, smooth=True, importance=1.6))
  # Head + beanie/cap.
  m.merge(wedge(pt(0.0, 0.0, 1.56), (0.20, 0.19, 0.21 * h_scale), top_scale=(0.90, 0.90),
                rot=(0.0, 0.0, yaw_deg), bone=bone_head, part=M_SKIN, smooth=True, importance=1.5))
  m.merge(wedge(pt(0.0, 0.0, 1.67), (0.22, 0.21, 0.10 * h_scale), top_scale=(0.76, 0.80),
                rot=(0.0, 0.0, yaw_deg), bone=bone_head, part=part_hat, smooth=True, importance=1.3))

  # Two arms reaching out toward the fire drum (+lx).
  for sgn, ba in ((1.0, bone_al), (-1.0, bone_ar)):
    sy = sgn * 0.24
    if arms_out:
      p0 = pt(0.0, sy, 1.38)
      p1 = pt(0.42, sy * 0.55, 1.08)
    else:
      p0 = pt(0.0, sy, 1.38)
      p1 = pt(0.14, sy * 0.95, 0.96)
    m.merge(slab(p0, p1, w0=0.10, t0=0.10, w1=0.08, t1=0.08, bone=ba, part=part_coat, smooth=True))
    m.merge(box(pt(0.46 if arms_out else 0.15, sy * (0.52 if arms_out else 0.95), 1.07 if arms_out else 0.93),
                (0.08, 0.08, 0.08), bone=ba, part=M_SKIN, smooth=True))


def build_people():
  """Build `people`: three workers round a burning oil drum (warm, look, cheer; lamp fire)."""
  sk = Skeleton()
  sk.add("flame_a", "root", (0.0, 0.0, 0.90))
  sk.add("flame_b", "root", (0.0, 0.0, 0.90))
  # Centre worker (at x=-0.88, y=0, facing +x): looks up & throws arms up!
  sk.add("w0_torso", "root", (-0.88, 0.0, 0.94))
  sk.add("w0_head", "w0_torso", (-0.88, 0.0, 1.48))
  sk.add("w0_al", "w0_torso", (-0.88, 0.24, 1.38))
  sk.add("w0_ar", "w0_torso", (-0.88, -0.24, 1.38))
  # Left worker (at x=-0.28, y=0.84, facing drum yaw=-72 deg).
  sk.add("w1_torso", "root", (-0.28, 0.84, 0.94))
  sk.add("w1_head", "w1_torso", (-0.28, 0.84, 1.48))
  sk.add("w1_al", "w1_torso", (-0.05, 0.91, 1.38))
  sk.add("w1_ar", "w1_torso", (-0.51, 0.77, 1.38))
  # Right worker (at x=-0.28, y=-0.84, facing drum yaw=+72 deg).
  sk.add("w2_torso", "root", (-0.28, -0.84, 0.94))
  sk.add("w2_head", "w2_torso", (-0.28, -0.84, 1.48))
  sk.add("w2_al", "w2_torso", (-0.51, -0.77, 1.38))
  sk.add("w2_ar", "w2_torso", (-0.05, -0.91, 1.38))

  m = Mesh()

  # Central burning oil drum (6-sided barrel + crossed flame tongues).
  prof = [(0.29, 0.0), (0.31, 0.30), (0.31, 0.62), (0.29, 0.90)]
  m.merge(revolve(prof, sides=6, axis="z", cap_start=False, cap_end=True,
                  bone="root", part=M_METAL, smooth=True, importance=1.6))
  for ang_deg, bname, h_f, w_f in ((18.0, "flame_a", 0.66, 0.25), (108.0, "flame_b", 0.58, 0.23)):
    r = math.radians(ang_deg)
    ca, sa = math.cos(r), math.sin(r)
    pts_l = [(-ca * w_f, -sa * w_f, 0.88), (-ca * w_f * 0.6, -sa * w_f * 0.6, 0.88 + h_f * 0.55), (0.0, 0.0, 0.88 + h_f)]
    pts_r = [(ca * w_f, sa * w_f, 0.88), (ca * w_f * 0.6, sa * w_f * 0.6, 0.88 + h_f * 0.55), (0.0, 0.0, 0.88 + h_f)]
    m.merge(quad_strip(pts_l, pts_r, bone=bname, part=M_LAMP_GLOW, lamp="fire",
                       flags=TRI_BOTH, smooth=True, importance=2.0))

  # Three workers warming hands around the fire (centre worker wears warm amber-orange hi-vis jacket!).
  _add_simple_person(m, -0.88, 0.0, 0.0, "w0_torso", "w0_head", "w0_al", "w0_ar", M_WARM, M_DARK, h_scale=1.02)
  _add_simple_person(m, -0.28, 0.84, -72.0, "w1_torso", "w1_head", "w1_al", "w1_ar", M_COAT, M_ACCENT, h_scale=0.98)
  _add_simple_person(m, -0.28, -0.84, 72.0, "w2_torso", "w2_head", "w2_al", "w2_ar", M_ACCENT, M_DARK, h_scale=0.96)

  tags = [TagDef("fire", "root", (0.0, 0.0, 1.18), (0, 0, 1))]
  lamps = [LampDef("fire", (1.0, 0.56, 0.14), 0.72, LAMP_CABIN, mirrors=True)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=6.0, octaves=2, seed=91)

    rgb[part == M_DARK] = np.array([0.13, 0.14, 0.17])
    rgb[part == M_COAT] = np.array([0.18, 0.25, 0.38])
    rgb[part == M_ACCENT] = np.array([0.28, 0.34, 0.24])
    rgb[part == M_SKIN] = np.array([0.86, 0.68, 0.54])

    # Rusted oil drum with glowing ember rim on top!
    is_m = (part == M_METAL)
    if np.any(is_m):
      top = N[is_m, 2] > 0.75
      rust = smoothstep(0.35, 0.70, n1[is_m])
      col = np.array([0.24, 0.26, 0.28]) * (1.0 - rust[:, None]) + np.array([0.48, 0.24, 0.14]) * rust[:, None]
      rgb[is_m] = np.where(top[:, None], np.array([1.0, 0.44, 0.08]), col)
      shine[is_m] = np.where(top, 26, 0).astype(np.uint8)

    # Warm orange-amber high-vis worker vest (one warm readable colour at 15-40 m!).
    is_w = (part == M_WARM)
    if np.any(is_w):
      band = np.abs(P[is_w, 2] - 1.18) < 0.05
      rgb[is_w] = np.where(band[:, None], np.array([0.96, 0.94, 0.60]), np.array([0.88, 0.42, 0.12]))
      shine[is_w] = np.where(band, 16, 6).astype(np.uint8)

    # Glowing fire tongues.
    is_f = (part == M_LAMP_GLOW)
    if np.any(is_f):
      t = np.clip((P[is_f, 2] - 0.88) / 0.64, 0.0, 1.0)
      rgb[is_f] = np.array([1.0, 0.94, 0.42]) * (1.0 - t[:, None]) + np.array([1.0, 0.26, 0.06]) * t[:, None]
      shine[is_f] = 31

    shaded = (part < 20) & (part != M_WARM)
    rgb[shaded] *= (1.0 - 0.18 * hidden[shaded, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # Poses: warm (2f hands held out over fire), look (1f centre worker looks up), cheer (2f arms up!).
  warm_p = [
      {"flame_a": (10.0, 8.0, 0.0), "flame_b": (-12.0, 10.0, 0.0),
       "w0_al": (0.0, -8.0, 0.0), "w0_ar": (0.0, -8.0, 0.0), "w1_torso": (0.0, 4.0, 0.0)},
      {"flame_a": (-12.0, -10.0, 16.0), "flame_b": (14.0, -8.0, -14.0),
       "w0_al": (0.0, 4.0, 0.0), "w0_ar": (0.0, 4.0, 0.0), "w2_torso": (0.0, 4.0, 0.0)},
  ]
  look_p = [
      {"flame_a": (8.0, -6.0, 8.0), "flame_b": (-10.0, 12.0, -8.0),
       "w0_torso": (0.0, -8.0, 10.0), "w0_head": (0.0, -14.0, 26.0),
       "w1_head": (0.0, -10.0, 34.0)},
  ]
  cheer_p = [
      {"flame_a": (14.0, 10.0, 12.0), "flame_b": (-14.0, -10.0, -12.0),
       "w0_torso": (0.0, -8.0, 0.0), "w0_head": (0.0, -12.0, 0.0),
       "w0_al": (18.0, -108.0, 0.0), "w0_ar": (-18.0, -108.0, 0.0),
       "w1_al": (0.0, -96.0, 0.0), "w2_ar": (0.0, -96.0, 0.0)},
      {"flame_a": (-14.0, -8.0, -10.0), "flame_b": (12.0, 12.0, 10.0),
       "w0_torso": (0.0, -10.0, 0.0), "w0_head": (0.0, -14.0, 6.0),
       "w0_al": (32.0, -118.0, 0.0), "w0_ar": (-32.0, -118.0, 0.0),
       "w1_al": (0.0, -112.0, 0.0), "w2_ar": (0.0, -112.0, 0.0)},
  ]

  anims = [
      AnimDef("warm", warm_p, ticks=8, loop=True),
      AnimDef("look", look_p, ticks=10, loop=False),
      AnimDef("cheer", cheer_p, ticks=8, loop=True),
  ]
  return Figure("people", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=1.24, height=1.78)


def build_couple():
  """Build `couple`: two old people sitting on a bench with a bright red suitcase (sit, look, back)."""
  sk = Skeleton()
  sk.add("bench", "root", (0.0, 0.0, 0.45))
  sk.add("p1_torso", "bench", (-0.06, 0.40, 0.56))
  sk.add("p1_head", "p1_torso", (-0.04, 0.40, 1.08))
  sk.add("p2_torso", "bench", (-0.06, -0.40, 0.56))
  sk.add("p2_head", "p2_torso", (-0.04, -0.40, 1.08))

  m = Mesh()

  # Bus-stop bench: two iron legs, slatted timber seat, angled backrest.
  for sy in (0.76, -0.76):
    m.merge(box((0.0, sy, 0.24), (0.48, 0.08, 0.48), bone="bench", part=M_DARK, smooth=True))
  m.merge(box((0.02, 0.0, 0.48), (0.50, 1.76, 0.07), bone="bench", part=M_ACCENT, smooth=True, importance=1.5))
  m.merge(box((-0.22, 0.0, 0.86), (0.07, 1.76, 0.42), rot=(0.0, -10.0, 0.0),
              bone="bench", part=M_ACCENT, smooth=True, importance=1.5))

  # Two elderly seated people: thighs forward on seat, shins down to shoes, coats, silver hair!
  for y_off, bt, bh, coat_part, hat_part in (
      (0.40, "p1_torso", "p1_head", M_COAT, M_WHITE),
      (-0.40, "p2_torso", "p2_head", M_DARK, M_METAL),
  ):
    # Seated thighs + lower legs + shoes.
    for sy in (-0.11, 0.11):
      m.merge(slab((-0.02, y_off + sy, 0.56), (0.34, y_off + sy, 0.52),
                   w0=0.14, t0=0.14, w1=0.12, t1=0.12, bone="bench", part=M_DARK, smooth=True))
      m.merge(slab((0.34, y_off + sy, 0.52), (0.36, y_off + sy, 0.08),
                   w0=0.11, t0=0.11, w1=0.09, t1=0.09, bone="bench", part=M_DARK, smooth=True))
      m.merge(box((0.40, y_off + sy, 0.05), (0.20, 0.10, 0.09), bone="bench", part=M_DARK, smooth=True))
    # Seated overcoat torso + folded arms.
    m.merge(wedge((-0.05, y_off, 0.80), (0.28, 0.44, 0.50), top_scale=(0.90, 0.96),
                  bone=bt, part=coat_part, smooth=True, importance=1.7))
    for sy in (-0.21, 0.21):
      m.merge(slab((-0.04, y_off + sy, 0.96), (0.18, y_off + sy * 0.45, 0.66),
                   w0=0.10, t0=0.10, w1=0.08, t1=0.08, bone=bt, part=coat_part, smooth=True))
    # Head + silver hair / flat cap!
    m.merge(wedge((-0.03, y_off, 1.16), (0.20, 0.19, 0.21), top_scale=(0.90, 0.90),
                  bone=bh, part=M_SKIN, smooth=True, importance=1.6))
    m.merge(wedge((-0.04, y_off, 1.26), (0.24, 0.22, 0.11), top_scale=(0.82, 0.84),
                  bone=bh, part=hat_part, smooth=True, importance=1.5))

  # THE WARM COLOUR: bright RED vintage suitcase standing squarely in front of the bench between them!
  m.merge(box((0.42, 0.0, 0.26), (0.24, 0.58, 0.46), bone="bench", part=M_WARM, flags=TRI_SHINY,
              smooth=False, importance=2.2))
  m.merge(box((0.42, 0.0, 0.52), (0.06, 0.20, 0.08), bone="bench", part=M_METAL, smooth=True))

  tags = [TagDef("eyes", "p1_head", (0.10, 0.0, 1.18), (1, 0, 0))]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)

    rgb[part == M_DARK] = np.array([0.16, 0.17, 0.21])
    rgb[part == M_COAT] = np.array([0.36, 0.28, 0.26])  # warm plum-taupe wool coat
    rgb[part == M_ACCENT] = np.array([0.44, 0.30, 0.18])  # wooden bench slats
    rgb[part == M_METAL] = np.array([0.52, 0.50, 0.48])   # flat cap & latches
    rgb[part == M_WHITE] = np.array([0.84, 0.84, 0.86])   # silver hair
    rgb[part == M_SKIN] = np.array([0.86, 0.70, 0.58])

    # Unmistakable bright crimson-red vintage suitcase with brass corner straps!
    is_w = (part == M_WARM)
    if np.any(is_w):
      strap = np.abs(np.abs(P[is_w, 1]) - 0.18) < 0.032
      rgb[is_w] = np.where(strap[:, None], np.array([0.90, 0.76, 0.36]), np.array([0.86, 0.16, 0.14]))
      shine[is_w] = np.where(strap, 12, 8).astype(np.uint8)

    shaded = (part < 20) & (part != M_WARM)
    rgb[shaded] *= (1.0 - 0.18 * hidden[shaded, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # Poses: sit (2f quiet wait), look (1f both lean forward & look up at headlights), back (1f sit back).
  sit_p = [
      {"p1_head": (0.0, 4.0, -6.0), "p2_head": (0.0, 4.0, 6.0)},
      {"p1_torso": (0.0, 2.0, 0.0), "p1_head": (0.0, 6.0, -4.0), "p2_head": (0.0, 2.0, 4.0)},
  ]
  look_p = [
      {"p1_torso": (0.0, 14.0, 0.0), "p1_head": (0.0, -16.0, 0.0),
       "p2_torso": (0.0, 14.0, 0.0), "p2_head": (0.0, -16.0, 0.0)},
  ]
  back_p = [
      {"p1_torso": (0.0, -10.0, 0.0), "p1_head": (0.0, 8.0, -10.0),
       "p2_torso": (0.0, -10.0, 0.0), "p2_head": (0.0, 8.0, 10.0)},
  ]

  anims = [
      AnimDef("sit", sit_p, ticks=18, loop=True),
      AnimDef("look", look_p, ticks=10, loop=False),
      AnimDef("back", back_p, ticks=10, loop=False),
  ]
  return Figure("couple", m, sk, paint, anims, tags=tags, skin_size=128, radius=0.95, height=1.34)


def build_magnet():
  """Build `magnet`: heavy circular harbour electromagnet disc on four chains with turning yellow beacon."""
  sk = Skeleton()
  # Pivot at top master shackle ring (z = 2.30 m) so the whole disc + 4 chains sway like a crane pendulum!
  sk.add("sway", "root", (0.0, 0.0, 2.30))
  sk.add("beacon", "sway", (0.0, 0.0, 0.54))

  m = Mesh()

  # Heavy circular electromagnet disc (radius 1.45 m, stepped iron body + copper-dark bottom contact plate).
  disc_prof = [(0.10, 0.0), (1.42, 0.0), (1.46, 0.14), (1.40, 0.36), (1.16, 0.44), (0.28, 0.46)]
  m.merge(revolve(disc_prof, sides=10, axis="z", cap_start=True, cap_end=True,
                  bone="sway", part=M_COAT, flags=TRI_SHINY, smooth=True, importance=2.0))

  # Four taut heavy steel lifting chains from perimeter lugs up to master hoist shackle at z = 2.30 m!
  top = (0.0, 0.0, 2.30)
  for i in range(4):
    ang = math.radians(45.0 + i * 90.0)
    lx, ly = 1.18 * math.cos(ang), 1.18 * math.sin(ang)
    m.merge(box((lx, ly, 0.46), (0.18, 0.18, 0.16), bone="sway", part=M_DARK, smooth=True))
    m.merge(rod((lx, ly, 0.50), top, r0=0.045, r1=0.040, sides=4,
                bone="sway", part=M_METAL, smooth=True, importance=1.6))
  # Top crane shackle block.
  m.merge(box((0.0, 0.0, 2.36), (0.36, 0.24, 0.34), bone="sway", part=M_DARK, smooth=True, importance=1.5))

  # Prominent turning YELLOW warning lamp dome on top of the electromagnet!
  lamp_prof = [(0.14, 0.46), (0.18, 0.56), (0.16, 0.74), (0.06, 0.80)]
  m.merge(revolve(lamp_prof, sides=6, axis="z", cap_start=False, cap_end=True,
                  bone="beacon", part=M_LAMP_GLOW, lamp="beacon", smooth=True, importance=2.2))

  tags = [
      TagDef("beacon", "beacon", (0.0, 0.0, 0.68), (0, 0, 1)),
      TagDef("bottom", "sway", (0.0, 0.0, 0.0), (0, 0, -1)),
  ]
  lamps = [LampDef("beacon", (1.0, 0.80, 0.10), 0.68, LAMP_BEACON, mirrors=True)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=4.0, octaves=2, seed=107)

    rgb[part == M_DARK] = np.array([0.14, 0.14, 0.16])
    rgb[part == M_METAL] = np.array([0.52, 0.54, 0.58])

    # Industrial dark steel disc with bold yellow/black hazard chevrons around the vertical outer rim!
    is_c = (part == M_COAT)
    if np.any(is_c):
      r_xy = np.hypot(P[is_c, 0], P[is_c, 1])
      rim = (r_xy > 1.28) & (P[is_c, 2] > 0.06) & (P[is_c, 2] < 0.36)
      ang = np.arctan2(P[is_c, 1], P[is_c, 0])
      stripe = rim & (np.sin(ang * 8.0 + P[is_c, 2] * 14.0) > 0.0)
      base = np.array([0.24, 0.27, 0.31]) + (n1[is_c, None] - 0.5) * 0.06
      col = np.where(rim[:, None], np.array([0.10, 0.10, 0.12]), base)
      col = np.where(stripe[:, None], np.array([0.96, 0.78, 0.12]), col)
      rgb[is_c] = col
      shine[is_c] = np.where(stripe, 10, 0).astype(np.uint8)

    rgb[part == M_LAMP_GLOW] = np.array([1.0, 0.86, 0.18])
    shine[part == M_LAMP_GLOW] = 31

    shaded = (part < 20)
    rgb[shaded] *= (1.0 - 0.18 * hidden[shaded, None])
    return np.clip(rgb, 0.0, 1.0), shine

  sway_p = [
      {"sway": (5.0, 2.0, 0.0), "beacon": (0.0, 0.0, 0.0)},
      {"sway": (0.0, -4.0, 0.0), "beacon": (0.0, 0.0, 90.0)},
      {"sway": (-5.0, -2.0, 0.0), "beacon": (0.0, 0.0, 180.0)},
      {"sway": (0.0, 4.0, 0.0), "beacon": (0.0, 0.0, 270.0)},
  ]
  hold_p = [
      {"beacon": (0.0, 0.0, 0.0)},
      {"beacon": (0.0, 0.0, 180.0)},
  ]

  anims = [
      AnimDef("sway", sway_p, ticks=10, loop=True),
      AnimDef("hold", hold_p, ticks=8, loop=True),
  ]
  return Figure("magnet", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=1.50, height=2.55)


def build_stag():
  """Build `stag`: noble highland stag with wide branching ivory antlers (stand, look, bound 4f)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 1.18))
  sk.add("neck", "body", (0.56, 0.0, 1.28))
  sk.add("head", "neck", (0.86, 0.0, 1.66))
  sk.add("fl", "body", (0.48, 0.16, 1.06))
  sk.add("fr", "body", (0.48, -0.16, 1.06))
  sk.add("rl", "body", (-0.52, 0.17, 1.08))
  sk.add("rr", "body", (-0.52, -0.17, 1.08))

  m = Mesh()

  # Deep chest + muscular haunches (warm chestnut coat + pale cream rump patch).
  m.merge(wedge((0.02, 0.0, 1.18), (1.28, 0.44, 0.48), top_scale=(0.94, 0.86),
                bone="body", part=M_WARM, smooth=True, importance=1.9))
  # Pale rump patch & short tail.
  m.merge(wedge((-0.62, 0.0, 1.16), (0.20, 0.34, 0.36), top_scale=(0.82, 0.80),
                bone="body", part=M_WHITE, smooth=True, importance=1.5))

  # Proud arched neck + sculpted muzzle + alert ears!
  m.merge(slab((0.52, 0.0, 1.22), (0.84, 0.0, 1.66), w0=0.28, t0=0.28, w1=0.18, t1=0.20,
               bone="neck", part=M_WARM, smooth=True, importance=1.7))
  m.merge(wedge((0.98, 0.0, 1.68), (0.42, 0.19, 0.22), top_scale=(0.62, 0.72),
                rot=(0.0, 12.0, 0.0), bone="head", part=M_WARM, smooth=True, importance=1.8))
  for sgn in (1.0, -1.0):
    m.merge(slab((0.86, sgn * 0.10, 1.76), (0.82, sgn * 0.24, 1.92),
                 w0=0.05, t0=0.03, w1=0.02, t1=0.02, bone="head", part=M_COAT, smooth=True))

  # Wide branching pale ivory-bone antlers (unmistakable night/snow silhouette!).
  for sgn in (1.0, -1.0):
    base = (0.88, sgn * 0.07, 1.78)
    mid1 = (0.84, sgn * 0.26, 2.02)
    mid2 = (0.76, sgn * 0.44, 2.22)
    tip = (0.84, sgn * 0.50, 2.40)
    m.merge(rod(base, mid1, r0=0.028, r1=0.024, sides=4, bone="head", part=M_WHITE, smooth=True, importance=2.0))
    m.merge(rod(mid1, mid2, r0=0.024, r1=0.018, sides=4, bone="head", part=M_WHITE, smooth=True, importance=2.0))
    m.merge(rod(mid2, tip, r0=0.018, r1=0.010, sides=4, bone="head", part=M_WHITE, smooth=True, importance=1.9))
    # Brow tine forward & upper royal tine!
    m.merge(rod(mid1, (1.04, sgn * 0.28, 2.12), r0=0.018, r1=0.009, sides=4, bone="head", part=M_WHITE, smooth=True, importance=1.8))
    m.merge(rod(mid2, (0.94, sgn * 0.38, 2.38), r0=0.016, r1=0.008, sides=4, bone="head", part=M_WHITE, smooth=True, importance=1.8))

  # Four slender agile legs with dark lower shanks & hooves.
  for bx, by, bname in ((0.48, 0.16, "fl"), (0.48, -0.16, "fr"), (-0.52, 0.17, "rl"), (-0.52, -0.17, "rr")):
    m.merge(slab((bx, by, 1.06), (bx - 0.04, by, 0.52), w0=0.14, t0=0.14, w1=0.09, t1=0.09,
                 bone=bname, part=M_WARM, smooth=True))
    m.merge(slab((bx - 0.04, by, 0.52), (bx, by, 0.04), w0=0.08, t0=0.08, w1=0.06, t1=0.07,
                 bone=bname, part=M_DARK, smooth=True))

  tags = [TagDef("eyes", "head", (1.06, 0.0, 1.72), (1, 0, 0))]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=7.0, octaves=2, seed=131)

    # Warm highland chestnut-russet winter coat + darker mane/chest.
    is_w = (part == M_WARM)
    if np.any(is_w):
      mane = (P[is_w, 0] > 0.36) & (P[is_w, 2] > 1.15) & (P[is_w, 2] < 1.62)
      col = np.array([0.52, 0.32, 0.18]) + (n1[is_w, None] - 0.5) * 0.07
      col[mane] *= 0.72
      rgb[is_w] = col
    rgb[part == M_COAT] = np.array([0.40, 0.24, 0.14])
    rgb[part == M_DARK] = np.array([0.16, 0.12, 0.10])
    # Pale ivory antlers & cream rump patch read sharply in headlights and snow!
    rgb[part == M_WHITE] = np.array([0.92, 0.88, 0.76])
    shine[part == M_WHITE] = 8

    rgb[part != M_WHITE] *= (1.0 - 0.18 * hidden[part != M_WHITE, None])
    return np.clip(rgb, 0.0, 1.0), shine

  stand_p = [{}]
  look_p = [{"neck": (0.0, -4.0, 28.0), "head": (0.0, -6.0, 34.0)}]
  bound_p = [
      # 0: Launch off hind legs, forelegs tucked high.
      {"body": (0.0, -18.0, 0.0), "body.pos": (0.0, 0.0, 0.14), "neck": (0.0, 14.0, 0.0),
       "fl": (0.0, -46.0, 0.0), "fr": (0.0, -38.0, 0.0), "rl": (0.0, 38.0, 0.0), "rr": (0.0, 44.0, 0.0)},
      # 1: Airborne mid-bound stretch!
      {"body": (0.0, -4.0, 0.0), "body.pos": (0.0, 0.0, 0.34), "neck": (0.0, 12.0, 0.0),
       "fl": (0.0, -52.0, 0.0), "fr": (0.0, -48.0, 0.0), "rl": (0.0, 52.0, 0.0), "rr": (0.0, 48.0, 0.0)},
      # 2: Front hooves reaching down for landing.
      {"body": (0.0, 14.0, 0.0), "body.pos": (0.0, 0.0, 0.10), "neck": (0.0, -8.0, 0.0),
       "fl": (0.0, -24.0, 0.0), "fr": (0.0, -30.0, 0.0), "rl": (0.0, 22.0, 0.0), "rr": (0.0, 16.0, 0.0)},
      # 3: Coiled gather under belly.
      {"body": (0.0, 4.0, 0.0), "body.pos": (0.0, 0.0, -0.06), "neck": (0.0, 4.0, 0.0),
       "fl": (0.0, 34.0, 0.0), "fr": (0.0, 28.0, 0.0), "rl": (0.0, -34.0, 0.0), "rr": (0.0, -28.0, 0.0)},
  ]

  anims = [
      AnimDef("stand", stand_p, ticks=12, loop=False),
      AnimDef("look", look_p, ticks=10, loop=False),
      AnimDef("bound", bound_p, ticks=6, loop=True),
  ]
  return Figure("stag", m, sk, paint, anims, tags=tags, skin_size=128, radius=1.05, height=2.42)


def build_dog():
  """Build `dog`: friendly village shepherd dog with warm amber coat and red collar (run 4f, sit, bark 2f)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 0.52))
  sk.add("head", "body", (0.40, 0.0, 0.68))
  sk.add("tail", "body", (-0.42, 0.0, 0.58))
  sk.add("fl", "body", (0.28, 0.12, 0.44))
  sk.add("fr", "body", (0.28, -0.12, 0.44))
  sk.add("rl", "body", (-0.30, 0.12, 0.46))
  sk.add("rr", "body", (-0.30, -0.12, 0.46))

  m = Mesh()

  # Sturdy dog torso + bright red village bandana/collar around neck!
  m.merge(wedge((0.0, 0.0, 0.54), (0.86, 0.30, 0.30), top_scale=(0.92, 0.88),
                bone="body", part=M_WARM, smooth=True, importance=1.9))
  m.merge(wedge((0.36, 0.0, 0.60), (0.14, 0.28, 0.24), top_scale=(0.94, 0.94),
                rot=(0.0, 18.0, 0.0), bone="body", part=M_ACCENT, smooth=True, importance=1.9))

  # Expressive head, pale snout, perked triangular ears!
  m.merge(wedge((0.48, 0.0, 0.74), (0.26, 0.22, 0.22), top_scale=(0.86, 0.86),
                bone="head", part=M_WARM, smooth=True, importance=1.8))
  m.merge(wedge((0.64, 0.0, 0.70), (0.18, 0.13, 0.12), top_scale=(0.76, 0.76),
                bone="head", part=M_WHITE, smooth=True, importance=1.6))
  m.merge(box((0.73, 0.0, 0.72), (0.05, 0.06, 0.05), bone="head", part=M_DARK, smooth=True))
  for sgn in (1.0, -1.0):
    m.merge(slab((0.46, sgn * 0.09, 0.84), (0.44, sgn * 0.12, 0.98),
                 w0=0.07, t0=0.04, w1=0.02, t1=0.02, bone="head", part=M_COAT, smooth=True, importance=1.5))

  # Bushy wagging tail!
  m.merge(slab((-0.42, 0.0, 0.58), (-0.72, 0.0, 0.76), w0=0.09, t0=0.09, w1=0.05, t1=0.05,
               bone="tail", part=M_WARM, smooth=True, importance=1.6))

  # Four sturdy legs & paws.
  for bx, by, bname in ((0.28, 0.12, "fl"), (0.28, -0.12, "fr"), (-0.30, 0.12, "rl"), (-0.30, -0.12, "rr")):
    m.merge(slab((bx, by, 0.46), (bx, by, 0.06), w0=0.11, t0=0.11, w1=0.08, t1=0.08,
                 bone=bname, part=M_WARM, smooth=True))
    m.merge(box((bx + 0.03, by, 0.04), (0.12, 0.09, 0.07), bone=bname, part=M_WHITE, smooth=True))

  tags = [TagDef("eyes", "head", (0.58, 0.0, 0.78), (1, 0, 0))]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)

    # Warm golden-amber coat (reads immediately in headlights at 15-40 m!).
    is_w = (part == M_WARM)
    if np.any(is_w):
      saddle = (P[is_w, 2] > 0.62) & (P[is_w, 0] > -0.30) & (P[is_w, 0] < 0.25)
      rgb[is_w] = np.where(saddle[:, None], np.array([0.42, 0.26, 0.14]), np.array([0.82, 0.56, 0.24]))
      shine[is_w] = 4
    rgb[part == M_COAT] = np.array([0.36, 0.22, 0.12])
    rgb[part == M_WHITE] = np.array([0.92, 0.86, 0.72])
    rgb[part == M_DARK] = np.array([0.08, 0.08, 0.09])
    # Bright crimson-red village collar/bandana!
    rgb[part == M_ACCENT] = np.array([0.92, 0.18, 0.14])
    shine[part == M_ACCENT] = 8

    rgb[part != M_ACCENT] *= (1.0 - 0.16 * hidden[part != M_ACCENT, None])
    return np.clip(rgb, 0.0, 1.0), shine

  run_p = [
      {"body": (0.0, -10.0, 0.0), "body.pos": (0.0, 0.0, 0.08), "tail": (0.0, -12.0, 14.0),
       "fl": (0.0, -42.0, 0.0), "fr": (0.0, -30.0, 0.0), "rl": (0.0, 38.0, 0.0), "rr": (0.0, 44.0, 0.0)},
      {"body": (0.0, 0.0, 0.0), "body.pos": (0.0, 0.0, 0.14), "tail": (0.0, -6.0, -14.0),
       "fl": (0.0, -14.0, 0.0), "fr": (0.0, -24.0, 0.0), "rl": (0.0, 18.0, 0.0), "rr": (0.0, 10.0, 0.0)},
      {"body": (0.0, 10.0, 0.0), "body.pos": (0.0, 0.0, 0.02), "tail": (0.0, 8.0, 14.0),
       "fl": (0.0, 34.0, 0.0), "fr": (0.0, 40.0, 0.0), "rl": (0.0, -34.0, 0.0), "rr": (0.0, -40.0, 0.0)},
      {"body": (0.0, -2.0, 0.0), "body.pos": (0.0, 0.0, -0.02), "tail": (0.0, 4.0, -14.0),
       "fl": (0.0, 12.0, 0.0), "fr": (0.0, 4.0, 0.0), "rl": (0.0, -10.0, 0.0), "rr": (0.0, -18.0, 0.0)},
  ]
  sit_p = [
      {"body": (0.0, -34.0, 0.0), "body.pos": (0.0, 0.0, -0.10), "head": (0.0, 28.0, 10.0),
       "fl": (0.0, 32.0, 0.0), "fr": (0.0, 32.0, 0.0), "rl": (0.0, -54.0, 0.0), "rr": (0.0, -54.0, 0.0),
       "tail": (0.0, 44.0, 18.0)},
  ]
  bark_p = [
      {"body": (0.0, 10.0, 0.0), "body.pos": (0.0, 0.0, -0.03), "head": (0.0, -28.0, 0.0),
       "fl": (0.0, -18.0, 0.0), "fr": (0.0, -18.0, 0.0), "tail": (0.0, -16.0, 26.0)},
      {"body": (0.0, 4.0, 0.0), "body.pos": (0.0, 0.0, 0.02), "head": (0.0, -6.0, 0.0),
       "fl": (0.0, -6.0, 0.0), "fr": (0.0, -6.0, 0.0), "tail": (0.0, -10.0, -26.0)},
  ]

  anims = [
      AnimDef("run", run_p, ticks=5, loop=True),
      AnimDef("sit", sit_p, ticks=12, loop=False),
      AnimDef("bark", bark_p, ticks=7, loop=True),
  ]
  return Figure("dog", m, sk, paint, anims, tags=tags, skin_size=128, radius=0.68, height=1.02)


def build_lantern():
  """Build `lantern`: adult carrying a child on their shoulders holding a glowing paper lantern (stand, wave 2f)."""
  sk = Skeleton()
  sk.add("adult", "root", (0.0, 0.0, 0.96))
  sk.add("a_head", "adult", (0.0, 0.0, 1.54))
  sk.add("child", "adult", (0.0, 0.0, 1.66))
  sk.add("c_arm", "child", (0.0, -0.18, 2.02))

  m = Mesh()

  # Adult in a long dark-teal winter coat, hands raised holding the child's little boots on their chest!
  for sgn in (1.0, -1.0):
    m.merge(slab((0.0, sgn * 0.12, 0.88), (0.0, sgn * 0.12, 0.04),
                 w0=0.14, t0=0.15, w1=0.11, t1=0.11, bone="root", part=M_DARK, smooth=True))
  m.merge(wedge((0.0, 0.0, 1.12), (0.28, 0.46, 0.72), top_scale=(0.94, 1.04),
                bone="adult", part=M_COAT, smooth=True, importance=1.8))
  m.merge(wedge((0.02, 0.0, 1.62), (0.20, 0.19, 0.21), top_scale=(0.90, 0.90),
                bone="a_head", part=M_SKIN, smooth=True, importance=1.5))
  m.merge(wedge((0.02, 0.0, 1.72), (0.22, 0.21, 0.09), top_scale=(0.80, 0.80),
                bone="a_head", part=M_DARK, smooth=True))
  # Adult arms raised up to hold the child's ankles!
  for sgn in (1.0, -1.0):
    m.merge(slab((0.0, sgn * 0.25, 1.42), (0.14, sgn * 0.22, 1.26),
                 w0=0.10, t0=0.10, w1=0.09, t1=0.09, bone="adult", part=M_COAT, smooth=True))

  # Child sitting astride the adult's shoulders (red coat & knit beanie, legs dangling over chest!).
  for sgn in (1.0, -1.0):
    m.merge(slab((0.06, sgn * 0.17, 1.68), (0.15, sgn * 0.19, 1.28),
                 w0=0.09, t0=0.09, w1=0.08, t1=0.08, bone="child", part=M_DARK, smooth=True))
  m.merge(wedge((-0.02, 0.0, 1.90), (0.22, 0.34, 0.38), top_scale=(0.90, 0.96),
                bone="child", part=M_ACCENT, smooth=True, importance=1.8))
  m.merge(wedge((0.0, 0.0, 2.20), (0.17, 0.17, 0.18), top_scale=(0.90, 0.90),
                bone="child", part=M_SKIN, smooth=True, importance=1.6))
  m.merge(wedge((0.0, 0.0, 2.30), (0.19, 0.19, 0.10), top_scale=(0.74, 0.74),
                bone="child", part=M_WARM, smooth=True, importance=1.5))
  # Child's left arm resting on adult's head for balance.
  m.merge(slab((0.0, 0.18, 2.02), (0.04, 0.12, 1.76),
               w0=0.07, t0=0.07, w1=0.06, t1=0.06, bone="child", part=M_ACCENT, smooth=True))

  # Child's right arm reaching out & up holding a stick with a WARM GLOWING PAPER LANTERN!
  m.merge(slab((0.0, -0.18, 2.02), (0.16, -0.44, 2.18),
               w0=0.07, t0=0.07, w1=0.06, t1=0.06, bone="c_arm", part=M_ACCENT, smooth=True))
  m.merge(rod((0.16, -0.44, 2.18), (0.34, -0.58, 2.30), r0=0.015, r1=0.012, sides=4,
              bone="c_arm", part=M_DARK, smooth=True))
  # Hanging cord + glowing round pleated orange-gold paper lantern!
  m.merge(rod((0.34, -0.58, 2.30), (0.34, -0.58, 2.14), r0=0.008, r1=0.008, sides=4,
              bone="c_arm", part=M_DARK, smooth=True))
  lan_prof = [(0.05, 1.82), (0.16, 1.90), (0.18, 2.00), (0.15, 2.10), (0.05, 2.14)]
  lan = revolve(lan_prof, sides=6, axis="z", cap_start=True, cap_end=True,
                bone="c_arm", part=M_LAMP_GLOW, lamp="lantern", smooth=True, importance=2.2)
  # Shift lantern mesh out to (0.34, -0.58, 0).
  lan.verts = [v + np.array([0.34, -0.58, 0.0], dtype=np.float64) for v in lan.verts]
  m.merge(lan)

  tags = [
      TagDef("lantern", "c_arm", (0.34, -0.58, 1.98), (1, 0, 0)),
      TagDef("eyes", "a_head", (0.12, 0.0, 1.64), (1, 0, 0)),
  ]
  lamps = [LampDef("lantern", (1.0, 0.72, 0.24), 0.62, LAMP_CABIN, mirrors=True)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)

    rgb[part == M_DARK] = np.array([0.13, 0.14, 0.18])
    rgb[part == M_COAT] = np.array([0.18, 0.28, 0.34])   # dark slate-teal adult coat
    rgb[part == M_ACCENT] = np.array([0.82, 0.24, 0.18]) # child's warm red parka
    rgb[part == M_WARM] = np.array([0.96, 0.76, 0.22])   # warm golden knit beanie
    rgb[part == M_SKIN] = np.array([0.86, 0.70, 0.56])

    # Warm glowing paper lantern with subtle horizontal rib bands!
    is_l = (part == M_LAMP_GLOW)
    if np.any(is_l):
      rib = np.abs(np.sin(P[is_l, 2] * 38.0)) < 0.18
      rgb[is_l] = np.where(rib[:, None], np.array([0.92, 0.46, 0.12]), np.array([1.0, 0.84, 0.38]))
      shine[is_l] = 31

    shaded = (part < 20) & (part != M_WARM)
    rgb[shaded] *= (1.0 - 0.18 * hidden[shaded, None])
    return np.clip(rgb, 0.0, 1.0), shine

  stand_p = [
      {"adult": (0.0, 0.0, 0.0), "c_arm": (-4.0, 0.0, 0.0)},
      {"adult": (2.0, 0.0, 0.0), "c_arm": (4.0, 0.0, 0.0)},
  ]
  wave_p = [
      {"adult": (3.0, -3.0, 8.0), "child": (4.0, -4.0, 8.0), "c_arm": (10.0, -12.0, -6.0)},
      {"adult": (-2.0, -3.0, -6.0), "child": (-4.0, -4.0, -6.0), "c_arm": (-34.0, -36.0, -14.0)},
  ]

  anims = [
      AnimDef("stand", stand_p, ticks=14, loop=True),
      AnimDef("wave", wave_p, ticks=8, loop=True),
  ]
  return Figure("lantern", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=0.68, height=2.42)


