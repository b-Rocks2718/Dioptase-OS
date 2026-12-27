"""Shared builders for Wave 2C set-piece vehicles and harbour/pass structures.

Builds `loco`, `coach` (lit windows), `ferry`, `helicopter` (spinning rotors + searchlight),
`gondola` (alpine cable car), `crane_hook`, and `container` (repaintable corrugated box).
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_GLASS, TRI_SHINY,
    LAMP_HEAD, LAMP_TAIL, LAMP_BEACON, LAMP_CABIN,
    box, wedge, slab, rod, quad_strip,
    fbm3, smoothstep,
)

W_BODY = 1
W_TRIM = 2
W_GLASS = 3
W_ROOF = 4
W_HULL = 5
W_LAMP_W = 20
W_LAMP_R = 21
W_LAMP_A = 22
W_LAMP_B = 23


def build_loco():
  """Build `loco`: coastal evening locomotive with blazing cyclops headlamp and lit cab (~160 tris)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 1.80))
  m = Mesh()

  # Heavy twin rail bogies & steel underframe (12.0 m long, 2.9 m wide, 3.9 m tall).
  m.merge(box((0.0, 0.0, 0.62), (11.6, 2.74, 0.56), bone="body", part=W_TRIM, smooth=True))
  for bx in (-3.6, 3.6):
    m.merge(box((bx, 0.0, 0.42), (2.8, 2.50, 0.84), bone="body", part=W_TRIM, smooth=True))
  # Streamlined long engine body + raked front cab nose.
  m.merge(wedge((-0.50, 0.0, 2.38), (10.4, 2.90, 2.96), top_scale=(0.96, 0.90),
                bone="body", part=W_BODY, flags=TRI_SHINY, smooth=False, importance=2.2))
  m.merge(wedge((5.20, 0.0, 2.26), (1.40, 2.76, 2.72), top_scale=(0.55, 0.88), top_shift=(-0.22, 0.0),
                bone="body", part=W_BODY, flags=TRI_SHINY, smooth=False, importance=1.8))
  # Roof exhaust housing.
  m.merge(box((-0.6, 0.0, 3.98), (5.8, 1.56, 0.28), bone="body", part=W_TRIM, smooth=True))

  # Blazing upper cyclops headlamp + lower twin headlamps!
  m.merge(box((5.72, 0.0, 3.18), (0.18, 0.42, 0.34), bone="body", part=W_LAMP_W, lamp="head_c", smooth=True))
  for sgn, hl in ((1.0, "head_l"), (-1.0, "head_r")):
    m.merge(box((5.88, sgn * 0.88, 1.24), (0.14, 0.34, 0.28), bone="body", part=W_LAMP_W, lamp=hl, smooth=True))

  tags = [
      TagDef("head_c", "body", (5.85, 0.0, 3.18), (1, 0, 0)),
      TagDef("head_l", "body", (5.98, 0.88, 1.24), (1, 0, 0)),
      TagDef("head_r", "body", (5.98, -0.88, 1.24), (1, 0, 0)),
      TagDef("hitch", "body", (-6.0, 0.0, 1.00), (-1, 0, 0)),
  ]
  lamps = [
      LampDef("head_c", (1.0, 0.96, 0.82), 0.72, LAMP_HEAD),
      LampDef("head_l", (1.0, 0.94, 0.76), 0.48, LAMP_HEAD),
      LampDef("head_r", (1.0, 0.94, 0.76), 0.48, LAMP_HEAD),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    rgb[part == W_TRIM] = np.array([0.14, 0.14, 0.17])
    rgb[part == W_LAMP_W] = np.array([1.0, 0.95, 0.80])

    is_b = (part == W_BODY)
    if np.any(is_b):
      x, y, z = P[is_b, 0], P[is_b, 1], P[is_b, 2]
      stripe = np.abs(z - 1.72) < 0.16
      # Glowing warm cab windows along front and sides of nose!
      cab_w = (x > 3.5) & (z > 2.40) & (z < 3.10) & ((np.abs(N[is_b, 1]) > 0.4) | (N[is_b, 0] > 0.4))
      vent = (x > -3.8) & (x < 2.2) & (z > 2.30) & (z < 3.15) & (np.abs(N[is_b, 1]) > 0.5) & (np.sin(x * 12.0) > 0.4)
      base = np.array([0.58, 0.18, 0.16])
      c = np.where(stripe[:, None], np.array([0.92, 0.84, 0.60]), base)
      c = np.where(vent[:, None], np.array([0.22, 0.22, 0.25]), c)
      c = np.where(cab_w[:, None], np.array([1.0, 0.82, 0.42]), c)
      rgb[is_b] = c
      shine[is_b] = np.where(cab_w, 24, 0).astype(np.uint8)
      is_paint[is_b] = (~stripe) & (~cab_w) & (~vent)

    rgb[part != W_LAMP_W] *= (1.0 - 0.18 * hidden[part != W_LAMP_W, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("loco", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=3.5, height=4.12)


def build_coach():
  """Build `coach`: evening passenger train carriage with warm glowing windows (~96 tris)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 1.80))
  m = Mesh()

  # Underframe & bogies (12.4 m long, 2.88 m wide, 3.85 m tall).
  m.merge(box((0.0, 0.0, 0.58), (12.0, 2.68, 0.52), bone="body", part=W_TRIM, smooth=True))
  for bx in (-4.0, 4.0):
    m.merge(box((bx, 0.0, 0.40), (2.5, 2.46, 0.80), bone="body", part=W_TRIM, smooth=True))
  # Long passenger coach shell with arched dark roof.
  m.merge(wedge((0.0, 0.0, 2.28), (12.2, 2.88, 2.86), top_scale=(0.99, 0.94),
                bone="body", part=W_BODY, flags=TRI_SHINY, smooth=False, importance=2.4))
  m.merge(wedge((0.0, 0.0, 3.82), (12.1, 2.70, 0.28), top_scale=(0.98, 0.80),
                bone="body", part=W_ROOF, smooth=True, importance=0.8))

  # Twin rear red end-of-train marker lamps!
  for sgn, tl in ((1.0, "tail_l"), (-1.0, "tail_r")):
    m.merge(box((-6.14, sgn * 1.06, 1.48), (0.10, 0.24, 0.24), bone="body",
                part=W_LAMP_R, lamp=tl, smooth=True))

  tags = [
      TagDef("tail_l", "body", (-6.20, 1.06, 1.48), (-1, 0, 0)),
      TagDef("tail_r", "body", (-6.20, -1.06, 1.48), (-1, 0, 0)),
      TagDef("hitch", "body", (-6.20, 0.0, 1.00), (-1, 0, 0)),
  ]
  lamps = [
      LampDef("tail_l", (1.0, 0.14, 0.08), 0.42, LAMP_TAIL),
      LampDef("tail_r", (1.0, 0.14, 0.08), 0.42, LAMP_TAIL),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    rgb[part == W_TRIM] = np.array([0.14, 0.14, 0.17])
    rgb[part == W_ROOF] = np.array([0.34, 0.36, 0.40])
    rgb[part == W_LAMP_R] = np.array([1.0, 0.16, 0.10])

    is_b = (part == W_BODY)
    if np.any(is_b):
      x, z = P[is_b, 0], P[is_b, 2]
      side = np.abs(N[is_b, 1]) > 0.5
      # Cream upper band + 8 warm glowing amber-gold train windows along both sides!
      upper = z > 1.80
      win_band = side & (z > 1.96) & (z < 2.98) & (np.abs(x) < 5.60)
      mullion = np.abs(((x + 5.7) % 1.42) - 0.14) < 0.16
      lit = win_band & (~mullion)
      base = np.where(upper[:, None], np.array([0.88, 0.84, 0.74]), np.array([0.18, 0.34, 0.46]))
      c = np.where(lit[:, None], np.array([1.0, 0.82, 0.40]), base)
      rgb[is_b] = c
      shine[is_b] = np.where(lit, 28, 0).astype(np.uint8)
      is_paint[is_b] = (~upper) & (~lit)

    rgb[part != W_LAMP_R] *= (1.0 - 0.16 * hidden[part != W_LAMP_R, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("coach", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=3.5, height=3.98)


def build_ferry():
  """Build `ferry`: coastal night car-ferry with lit cabin decks, funnel, and nav lights (~160 tris)."""
  sk = Skeleton()
  sk.add("ship", "root", (0.0, 0.0, 2.0))
  m = Mesh()

  # Deep dark hull with flared bow (16.0 m long, 5.4 m beam, 7.6 m tall — grand harbour silhouette!).
  m.merge(wedge((0.0, 0.0, 1.25), (14.6, 5.2, 2.50), top_scale=(1.08, 1.08),
                bone="ship", part=W_HULL, flags=TRI_SHINY, smooth=False, importance=2.0))
  m.merge(wedge((8.10, 0.0, 1.45), (2.2, 4.6, 2.90), top_scale=(0.35, 0.12), top_shift=(0.40, 0.0),
                bone="ship", part=W_HULL, flags=TRI_SHINY, smooth=False, importance=1.4))
  # Two-tier white passenger deckhouse + top bridge!
  m.merge(wedge((-0.4, 0.0, 3.60), (11.6, 4.8, 2.20), top_scale=(0.94, 0.94),
                bone="ship", part=W_BODY, flags=TRI_SHINY, smooth=False, importance=2.4))
  m.merge(wedge((1.2, 0.0, 5.30), (6.4, 4.2, 1.30), top_scale=(0.88, 0.90),
                bone="ship", part=W_BODY, flags=TRI_SHINY, smooth=False, importance=1.8))
  # Tall raked coastal ferry funnel stack!
  m.merge(wedge((-1.8, 0.0, 6.20), (2.2, 1.6, 2.60), top_scale=(0.76, 0.80), top_shift=(-0.35, 0.0),
                bone="ship", part=W_ROOF, flags=TRI_SHINY, smooth=True, importance=1.5))
  # Mast & glowing masthead lantern.
  m.merge(rod((2.6, 0.0, 5.95), (2.2, 0.0, 7.90), r0=0.09, r1=0.05, sides=4, bone="ship", part=W_TRIM, smooth=True))

  tags = [
      TagDef("mast", "ship", (2.2, 0.0, 7.95), (0, 0, 1)),
      TagDef("port", "ship", (2.8, 2.25, 5.45), (0, 1, 0)),
      TagDef("starboard", "ship", (2.8, -2.25, 5.45), (0, -1, 0)),
      TagDef("stern", "ship", (-7.6, 0.0, 2.90), (-1, 0, 0)),
  ]
  lamps = [
      LampDef("mast", (1.0, 0.94, 0.70), 0.75, LAMP_CABIN, mirrors=True),
      LampDef("port", (1.0, 0.16, 0.10), 0.55, LAMP_TAIL, mirrors=True),
      LampDef("starboard", (0.20, 0.96, 0.42), 0.55, LAMP_CABIN, mirrors=True),
      LampDef("stern", (1.0, 0.86, 0.48), 0.65, LAMP_CABIN, mirrors=True),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    is_h = (part == W_HULL)
    if np.any(is_h):
      wl = P[is_h, 2] < 0.72
      rgb[is_h] = np.where(wl[:, None], np.array([0.62, 0.18, 0.16]), np.array([0.14, 0.22, 0.34]))
    is_r = (part == W_ROOF)
    if np.any(is_r):
      cap = P[is_r, 2] > 6.95
      band = (P[is_r, 2] > 5.80) & (P[is_r, 2] < 6.30)
      c = np.where(band[:, None], np.array([0.94, 0.90, 0.78]), np.array([0.82, 0.22, 0.16]))
      c = np.where(cap[:, None], np.array([0.14, 0.14, 0.16]), c)
      rgb[is_r] = c
      is_paint[is_r] = (~cap) & (~band)

    is_b = (part == W_BODY)
    if np.any(is_b):
      x, z = P[is_b, 0], P[is_b, 2]
      # Rows of warm glowing cabin portholes and bridge windows!
      row1 = (z > 3.20) & (z < 3.95) & (np.sin(x * 4.4) > 0.05) & (np.abs(x) < 5.2)
      row2 = (z > 5.05) & (z < 5.65) & (np.sin(x * 3.8) > -0.15) & (x > -1.4) & (x < 4.2)
      lit = (row1 | row2) & ((np.abs(N[is_b, 1]) > 0.4) | (N[is_b, 0] > 0.4))
      rgb[is_b] = np.where(lit[:, None], np.array([1.0, 0.84, 0.44]), np.array([0.92, 0.91, 0.86]))
      shine[is_b] = np.where(lit, 28, 0).astype(np.uint8)

    rgb[part == W_TRIM] = np.array([0.28, 0.30, 0.34])
    rgb *= (1.0 - 0.16 * hidden[:, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("ferry", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=5.6, height=7.95)


def build_helicopter():
  """Build `helicopter`: city patrol chopper with spinning rotors, blue beacon, and searchlight (~180 tris)."""
  sk = Skeleton()
  sk.add("body", "root", (0.0, 0.0, 1.40))
  sk.add("rotor", "body", (0.20, 0.0, 2.55))
  sk.add("trotor", "body", (-4.45, 0.24, 1.86))
  m = Mesh()

  # Rounded patrol fuselage + glazed front nose cockpit!
  m.merge(wedge((0.20, 0.0, 1.38), (3.40, 1.72, 1.44), top_scale=(0.82, 0.84),
                bone="body", part=W_BODY, flags=TRI_SHINY, smooth=True, importance=2.0))
  m.merge(wedge((2.10, 0.0, 1.24), (1.20, 1.44, 1.12), top_scale=(0.48, 0.72), top_shift=(-0.22, 0.0),
                bone="body", part=W_GLASS, flags=TRI_GLASS | TRI_SHINY, smooth=True, importance=1.6))
  # Slender tapered tail boom + vertical tail fin!
  m.merge(slab((-1.35, 0.0, 1.56), (-4.55, 0.0, 1.84), w0=0.46, t0=0.42, w1=0.16, t1=0.18,
               up_hint=(0, 0, 1), bone="body", part=W_BODY, flags=TRI_SHINY, smooth=True, importance=1.2))
  m.merge(wedge((-4.42, 0.0, 2.18), (0.64, 0.10, 1.05), top_scale=(0.55, 0.8), top_shift=(-0.18, 0.0),
                bone="body", part=W_BODY, flags=TRI_SHINY, smooth=True))
  # Landing skids & struts.
  for sgn in (1.0, -1.0):
    m.merge(rod((-1.10, sgn * 0.88, 0.10), (1.85, sgn * 0.88, 0.16), r0=0.055, r1=0.055,
                sides=4, bone="body", part=W_TRIM, smooth=True))
    for sx in (-0.45, 0.95):
      m.merge(rod((sx, sgn * 0.56, 0.72), (sx, sgn * 0.88, 0.14), r0=0.04, r1=0.04,
                  sides=4, bone="body", part=W_TRIM, smooth=True))
  # Nose searchlight pod + belly blue patrol strobe!
  m.merge(box((2.28, 0.0, 0.66), (0.34, 0.36, 0.28), bone="body", part=W_LAMP_W, lamp="searchlight", smooth=True))
  m.merge(box((-0.20, 0.0, 0.64), (0.24, 0.24, 0.16), bone="body", part=W_LAMP_B, lamp="beacon", smooth=True))

  # Main rotor hub + 4 long dark rotor blades (on `rotor` bone!).
  m.merge(rod((0.20, 0.0, 2.08), (0.20, 0.0, 2.62), r0=0.12, r1=0.10, sides=5, bone="rotor", part=W_TRIM, smooth=True))
  for ang in (0.0, 90.0):
    r = math.radians(ang)
    dx, dy = math.cos(r) * 3.85, math.sin(r) * 3.85
    px, py = -math.sin(r) * 0.14, math.cos(r) * 0.14
    m.merge(quad_strip([(0.20 - dx - px, -dy - py, 2.58), (0.20 + dx - px, dy - py, 2.58)],
                       [(0.20 - dx + px, -dy + py, 2.58), (0.20 + dx + px, dy + py, 2.58)],
                       bone="rotor", part=W_TRIM, flags=TRI_BOTH))
  # Tail rotor cross blades (on `trotor` bone!).
  m.merge(quad_strip([(-4.45, 0.24, 1.32), (-4.45, 0.24, 2.40)],
                     [(-4.35, 0.24, 1.32), (-4.35, 0.24, 2.40)],
                     bone="trotor", part=W_TRIM, flags=TRI_BOTH))

  tags = [
      TagDef("searchlight", "body", (2.48, 0.0, 0.64), (0.70, 0.0, -0.71)),
      TagDef("beacon", "body", (-0.20, 0.0, 0.58), (0, 0, -1)),
      TagDef("tail", "body", (-4.72, 0.0, 2.62), (-1, 0, 0)),
  ]
  lamps = [
      LampDef("searchlight", (1.0, 0.98, 0.88), 0.70, LAMP_HEAD),
      LampDef("beacon", (0.18, 0.56, 1.0), 0.54, LAMP_BEACON, mirrors=False),
      LampDef("tail", (1.0, 0.16, 0.10), 0.34, LAMP_TAIL, mirrors=False),
  ]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    is_b = (part == W_BODY)
    stripe = np.abs(P[is_b, 2] - 1.34) < 0.12
    rgb[is_b] = np.where(stripe[:, None], np.array([0.92, 0.93, 0.95]), np.array([0.14, 0.19, 0.32]))
    is_paint[is_b] = ~stripe
    rgb[part == W_TRIM] = np.array([0.16, 0.16, 0.20])
    rgb[part == W_GLASS] = np.array([0.28, 0.40, 0.52])
    rgb[part == W_LAMP_W] = np.array([1.0, 0.98, 0.88])
    rgb[part == W_LAMP_B] = np.array([0.20, 0.58, 1.0])
    rgb[part < 20] *= (1.0 - 0.18 * hidden[part < 20, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  # 4-frame looping spin for both main and tail rotors!
  fly_poses = [{"rotor": (0.0, 0.0, k * 22.5), "trotor": (0.0, k * 45.0, 0.0)} for k in range(4)]
  anims = [
      AnimDef("stand", fly_poses, ticks=2, loop=True),
      AnimDef("pitch_fwd", [{"body": (0.0, 14.0, 0.0), "rotor": (0.0, 0.0, 45.0)}], ticks=4),
  ]
  return Figure("helicopter", m, sk, paint, anims, tags=tags, lamps=lamps,
                skin_size=128, radius=2.6, height=2.75)


def build_gondola():
  """Build `gondola`: alpine pass cable-car cabin with warm glowing windows and gentle sway (~116 tris)."""
  sk = Skeleton()
  # Pivot at top cable hanger z = 3.45 so the gondola swings naturally under the wire!
  sk.add("hang", "root", (0.0, 0.0, 3.45))
  m = Mesh()

  # Cable bogie clamp & steel hanger arm.
  m.merge(box((0.0, 0.0, 3.48), (1.10, 0.22, 0.20), bone="hang", part=W_TRIM, smooth=True))
  m.merge(slab((0.0, 0.0, 3.40), (0.0, 0.0, 2.24), w0=0.14, t0=0.10, bone="hang", part=W_TRIM, smooth=True))
  # Bright alpine-red lower cabin hull + roof cap + glazed glowing panoramic middle!
  m.merge(wedge((0.0, 0.0, 0.56), (2.40, 1.88, 1.12), top_scale=(1.08, 1.06),
                bone="hang", part=W_BODY, flags=TRI_SHINY, smooth=False, importance=2.0))
  m.merge(wedge((0.0, 0.0, 2.16), (2.48, 1.94, 0.26), top_scale=(0.88, 0.88),
                bone="hang", part=W_ROOF, flags=TRI_SHINY, smooth=True, importance=1.2))
  # Warm lit panoramic cabin window box!
  m.merge(box((0.0, 0.0, 1.58), (2.46, 1.92, 0.92), bone="hang", part=W_LAMP_A,
              lamp="cabin", smooth=False, importance=2.0))

  tags = [
      TagDef("cabin", "hang", (0.0, 0.0, 1.58), (0, 0, -1)),
      TagDef("hitch", "hang", (0.0, 0.0, 3.55), (0, 0, 1)),
  ]
  lamps = [LampDef("cabin", (1.0, 0.82, 0.38), 0.72, LAMP_CABIN, mirrors=False)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.zeros(k, dtype=bool)

    rgb[part == W_BODY] = np.array([0.82, 0.16, 0.14])
    is_paint[part == W_BODY] = True
    rgb[part == W_ROOF] = np.array([0.92, 0.91, 0.86])
    rgb[part == W_TRIM] = np.array([0.22, 0.24, 0.28])

    # Warm amber interior windows divided by crisp dark steel corner & center mullions!
    is_c = (part == W_LAMP_A)
    if np.any(is_c):
      x, y, z = P[is_c, 0], P[is_c, 1], P[is_c, 2]
      nx, ny = np.abs(N[is_c, 0]), np.abs(N[is_c, 1])
      side_mull = (ny > 0.5) & ((np.abs(x) < 0.07) | (np.abs(x) > 1.12))
      end_mull = (nx > 0.5) & ((np.abs(y) < 0.07) | (np.abs(y) > 0.84))
      z_mull = (z < 1.18) | (z > 1.98)
      mull = side_mull | end_mull | z_mull
      rgb[is_c] = np.where(mull[:, None], np.array([0.16, 0.16, 0.20]), np.array([1.0, 0.82, 0.36]))
      shine[is_c] = np.where(~mull, 28, 0).astype(np.uint8)

    rgb[part != W_LAMP_A] *= (1.0 - 0.18 * hidden[part != W_LAMP_A, None])
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  sway_poses = [{"hang": (math.sin(2.0 * math.pi * k / 4.0) * 6.5, 0.0, 0.0)} for k in range(4)]
  return Figure("gondola", m, sk, paint, [AnimDef("stand", sway_poses, ticks=10, loop=True)],
                tags=tags, lamps=lamps, skin_size=128, radius=1.35, height=3.58)


def build_crane_hook():
  """Build `crane_hook`: harbour gantry spreader & hazard-striped hook block with beacon (~84 tris)."""
  sk = Skeleton()
  sk.add("hook", "root", (0.0, 0.0, 1.50))
  m = Mesh()

  # Heavy hazard-striped steel pulley block + twin vertical suspension cables + curved steel J-hook!
  m.merge(box((0.0, 0.0, 1.55), (0.96, 1.85, 0.92), bone="hook", part=W_BODY,
              flags=TRI_SHINY, smooth=False, importance=2.2))
  for sgn in (1.0, -1.0):
    m.merge(rod((0.0, sgn * 0.65, 2.00), (0.0, sgn * 0.65, 4.20), r0=0.05, r1=0.05,
                sides=4, bone="hook", part=W_TRIM, smooth=True))
  # Big forged steel crane hook hanging beneath the block!
  m.merge(slab((0.0, 0.0, 1.10), (0.0, 0.0, 0.36), w0=0.22, t0=0.18, bone="hook", part=W_TRIM, smooth=True))
  m.merge(slab((0.0, 0.0, 0.38), (0.48, 0.0, 0.14), w0=0.20, t0=0.16, bone="hook", part=W_TRIM, smooth=True))
  m.merge(slab((0.46, 0.0, 0.16), (0.64, 0.0, 0.56), w0=0.16, t0=0.14, bone="hook", part=W_TRIM, smooth=True))
  # Amber warning strobe mounted on side of block!
  m.merge(box((0.0, 0.0, 2.10), (0.28, 0.28, 0.22), bone="hook", part=W_LAMP_A, lamp="beacon", smooth=True))

  tags = [
      TagDef("beacon", "hook", (0.0, 0.0, 2.16), (0, 0, 1)),
      TagDef("hitch", "hook", (0.22, 0.0, 0.28), (0, 0, -1)),
  ]
  lamps = [LampDef("beacon", (1.0, 0.62, 0.10), 0.52, LAMP_BEACON, mirrors=False)]

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    rgb[part == W_TRIM] = np.array([0.24, 0.26, 0.30])
    rgb[part == W_LAMP_A] = np.array([1.0, 0.66, 0.12])
    is_b = (part == W_BODY)
    if np.any(is_b):
      stripe = np.sin((P[is_b, 1] + P[is_b, 2]) * 9.0) > 0.0
      rgb[is_b] = np.where(stripe[:, None], np.array([0.96, 0.74, 0.12]), np.array([0.14, 0.14, 0.16]))
    rgb[part != W_LAMP_A] *= (1.0 - 0.18 * hidden[part != W_LAMP_A, None])
    return np.clip(rgb, 0.0, 1.0), shine

  return Figure("crane_hook", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                tags=tags, lamps=lamps, skin_size=128, radius=1.05, height=4.20)


def build_container():
  """Build `container`: corrugated steel harbour shipping container, repaintable (~12 tris)."""
  sk = Skeleton()
  sk.add("box", "root", (0.0, 0.0, 1.30))
  m = Mesh()
  # Standard 20-ft container (6.06 m x 2.44 m x 2.60 m) — ultra-cheap 12 tris so dozens can stack!
  m.merge(box((0.0, 0.0, 1.30), (6.06, 2.44, 2.60), bone="box", part=W_BODY,
              flags=TRI_SHINY, smooth=False, importance=2.2))

  def paint(P, N, part, hidden):
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    opaque = np.ones(k, dtype=bool)
    is_paint = np.ones(k, dtype=bool)

    n1 = fbm3(P, scale=2.2, octaves=2, seed=61)
    # Crisp vertical corrugated steel ribs + corner steel casting frames + stencilled white number block!
    rib = np.sin(P[:, 0] * 18.0) * 0.10
    frame = (np.abs(P[:, 0]) > 2.86) | (P[:, 2] < 0.16) | (P[:, 2] > 2.44)
    rust = smoothstep(0.58, 0.80, n1) * 0.25
    base = np.array([0.22, 0.48, 0.44])  # harbour sea-green default (repaintable!)
    c = base[None, :] * (1.0 + rib[:, None] - rust[:, None])
    c[frame] *= 0.72
    # White stencilled container ID block on upper right of each side wall.
    id_blk = (np.abs(N[:, 1]) > 0.5) & (P[:, 0] > 1.2) & (P[:, 0] < 2.5) & (P[:, 2] > 1.85) & (P[:, 2] < 2.22)
    c[id_blk] = np.array([0.92, 0.92, 0.88])
    is_paint[id_blk] = False
    rgb[:] = c
    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint

  return Figure("container", m, sk, paint, [AnimDef("stand", [{}], ticks=8)],
                skin_size=128, radius=3.20, height=2.60)
