"""Shared builders for SKYFORGE 2's four boats (14 to 26 m long).

Each boat stands on z = 0 with bow pointing along +x, +y to port, and +z up.
All four share uniform poses:
  dry     tilted on dry sand with sails furled
  furled  afloat upright with sails furled
  set     afloat upright with sails hung flat/taut
  full    afloat upright, two-frame billowing wind cycle
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, LampDef, Figure,
    TRI_BOTH, TRI_SHINY,
    LAMP_CABIN, LAMP_HEAD,
    loft, rod, box, wedge, cloth_grid,
    fbm3, smoothstep,
)

# Shared material IDs across the boat fleet.
MAT_HULL = 1
MAT_INTERIOR = 2
MAT_WOOD = 3
MAT_SAIL = 4
MAT_LEAF_SAIL = 5
MAT_HOUSE = 6
MAT_ROOF = 7
MAT_LAMP = 8
MAT_ROPE = 9


def _add_lantern(m, pos, bone="hull", lamp="lamp", size=0.65):
  """Add a visible glowing lantern housing (octahedral cage) bound to `lamp`."""
  cx, cy, cz = pos
  lm = Mesh()
  vt = lm.add_vert((cx, cy, cz + size), bone=bone)
  vb = lm.add_vert((cx, cy, cz - size), bone=bone)
  ring = [
      lm.add_vert((cx + size * 0.75, cy, cz), bone=bone),
      lm.add_vert((cx, cy + size * 0.75, cz), bone=bone),
      lm.add_vert((cx - size * 0.75, cy, cz), bone=bone),
      lm.add_vert((cx, cy - size * 0.75, cz), bone=bone),
  ]
  for k in range(4):
    k2 = (k + 1) % 4
    lm.add_tri(ring[k], vt, ring[k2], part=MAT_LAMP, importance=1.0, lamp=lamp)
    lm.add_tri(ring[k2], vb, ring[k], part=MAT_LAMP, importance=1.0, lamp=lamp)
  m.merge(lm)


def _make_sail_deformer(sail_specs):
  """Return a pose deform_fn(verts, pose) that morphs sails between furled, set, and full.

  Each entry in `sail_specs` is a dict with keys:
    indices   list of vertex indices belonging to this sail grid (rows x cols)
    nrows, ncols
    yard_z    z coordinate of the top spar where the sail furls up to
    mast_x    x coordinate of the mast/spar line
    billow    max forward (+x) belly displacement in metres when full
    kind      "square", "gaff", or "leaf"
  """
  def deform_fn(verts, pose):
    state = pose.get("sail_state", "set")
    gust = float(pose.get("sail_gust", 0.0))
    out = verts.copy()
    for sp in sail_specs:
      idxs = sp["indices"]
      nr, nc = sp["nrows"], sp["ncols"]
      kind = sp["kind"]
      billow = sp["billow"]
      grid_v = out[idxs].reshape(nr, nc, 3)
      top_row = grid_v[0].copy()

      if state == "furled":
        if kind == "square":
          # Gather cloth neatly up onto the top yardarm.
          for r in range(nr):
            t = r / max(nr - 1, 1)
            grid_v[r, :, 0] = top_row[:, 0] + 0.25 * math.sin(t * math.pi)
            grid_v[r, :, 1] = top_row[:, 1] * (1.0 - 0.10 * t)
            grid_v[r, :, 2] = top_row[:, 2] - 0.55 * t
        else:
          # Fold gaff or leaf sail tightly along the mast/leading edge (col 0).
          luff = grid_v[:, 0, :].copy()
          for c in range(nc):
            u = c / max(nc - 1, 1)
            grid_v[:, c, 0] = luff[:, 0] - 0.45 * u
            grid_v[:, c, 1] = luff[:, 1] + 0.18 * math.sin(u * math.pi)
            grid_v[:, c, 2] = luff[:, 2] - 0.30 * u
      elif state == "full":
        # Belly the sail smoothly outward in the wind (+x for square, +y/+x for fore-and-aft).
        for r in range(nr):
          v = r / max(nr - 1, 1)
          sv = math.sin(v * math.pi)
          for c in range(nc):
            u = c / max(nc - 1, 1)
            su = math.sin(u * math.pi)
            belly = sv * (0.35 + 0.65 * su) * billow * (1.0 + 0.16 * gust)
            if kind == "square":
              grid_v[r, c, 0] += belly
              grid_v[r, c, 2] += 0.35 * v * (1.0 + 0.1 * gust)
            elif kind == "gaff":
              grid_v[r, c, 1] += belly
              grid_v[r, c, 0] += 0.28 * belly
            else:
              # Leaf sail arches gracefully forward and slightly to leeward.
              grid_v[r, c, 0] += belly * 0.85
              grid_v[r, c, 1] += belly * 0.55
      out[idxs] = grid_v.reshape(-1, 3)
    return out
  return deform_fn


def _hull_cloth(grid, part, importance=1.8):
  """Build a double-sided cloth_grid bound to the boat's `hull` bone."""
  nr = len(grid)
  nc = len(grid[0])
  gb = [["hull"] * nc for _ in range(nr)]
  return cloth_grid(grid, grid_bones=gb, both_sides=True, part=part, importance=importance)


def _standard_boat_anims(deform_fn, dry_roll_deg=26.0, dry_pitch_deg=-3.0):
  """Build uniform set/furled/full/dry animations for any boat figure."""
  p_set = {
      "hull": (0.0, 0.0, 0.0),
      "sail_state": "set",
      "deform": deform_fn,
  }
  p_furled = {
      "hull": (0.0, 0.0, 0.0),
      "sail_state": "furled",
      "deform": deform_fn,
  }
  p_full_0 = {
      "hull": (4.0, -2.5, 0.0),
      "sail_state": "full",
      "sail_gust": 0.0,
      "deform": deform_fn,
  }
  p_full_1 = {
      "hull": (6.5, -4.0, 0.0),
      "sail_state": "full",
      "sail_gust": 1.0,
      "deform": deform_fn,
  }
  p_dry = {
      "hull": (dry_roll_deg, dry_pitch_deg, 0.0),
      "sail_state": "furled",
      "deform": deform_fn,
      "ground_z": 0.0,
  }
  return [
      AnimDef("set", [p_set], ticks=12, loop=True),
      AnimDef("furled", [p_furled], ticks=12, loop=True),
      AnimDef("full", [p_full_0, p_full_1], ticks=12, loop=True),
      AnimDef("dry", [p_dry], ticks=12, loop=False),
  ]


def _make_boat_paint(hull_base, hull_hi, interior_col, sail_col, leaf_col=None):
  """Create a Dioptase Colony hover-barge shader with lit cabin windows and paintable wing-sails."""
  def paint_fn(P, N, part, hidden):
    n = len(P)
    rgb = np.zeros((n, 3), dtype=np.float64)
    shine = np.zeros(n, dtype=np.uint8)
    opaque = np.ones(n, dtype=bool)
    is_paint = np.zeros(n, dtype=bool)

    g = fbm3(P, scale=0.22, octaves=3, seed=17)
    fine = fbm3(P, scale=0.95, octaves=2, seed=29)

    # Sleek pearl-white & graphite colony hover-barge hull with glowing cyan hover-skirt trim!
    m_hull = part == MAT_HULL
    if np.any(m_hull):
      ph = P[m_hull]
      skirt = 1.0 - smoothstep(0.6, 1.35, ph[:, 2])
      stripe = 1.0 - smoothstep(0.25, 0.70, np.abs(ph[:, 2] - 2.6))
      c_lo = np.array([0.20, 0.24, 0.30])
      c_hi = np.array([0.88, 0.90, 0.94])
      up = smoothstep(-0.15, 0.45, N[m_hull, 2])
      col = c_lo[None, :] * (1.0 - up[:, None] * 0.75) + c_hi[None, :] * (up[:, None] * 0.75)
      col = col * (1.0 - stripe[:, None] * 0.85) + np.array([0.94, 0.42, 0.08])[None, :] * (stripe[:, None] * 0.85)
      col = col * (1.0 - skirt[:, None] * 0.80) + np.array([0.36, 0.88, 1.00])[None, :] * (skirt[:, None] * 0.80)
      rgb[m_hull] = col * (1.0 - hidden[m_hull, None] * 0.28)
      shine[m_hull] = np.where(skirt > 0.45, 22, 0).astype(np.uint8)

    m_int = part == MAT_INTERIOR
    if np.any(m_int):
      rgb[m_int] = np.array([0.24, 0.28, 0.34])[None, :] * (0.88 + 0.18 * g[m_int, None]) * (1.0 - hidden[m_int, None] * 0.30)

    # Titanium-grey colony mast & deck spars.
    m_wood = part == MAT_WOOD
    if np.any(m_wood):
      rgb[m_wood] = np.array([0.48, 0.52, 0.58])[None, :] * (0.88 + 0.20 * fine[m_wood, None])

    m_rope = part == MAT_ROPE
    if np.any(m_rope):
      rgb[m_rope] = np.array([0.30, 0.34, 0.40])[None, :] * (0.88 + 0.18 * fine[m_rope, None])

    # Paintable solar/aerofoil wing-sail (shine=0 so paint palette packs cleanly!).
    m_sail = part == MAT_SAIL
    if np.any(m_sail):
      ps = P[m_sail]
      stripe = smoothstep(0.75, 0.90, np.abs(np.sin(ps[:, 2] * 0.55)))
      sc = np.array([0.94, 0.44, 0.10])[None, :] * (0.92 + 0.12 * fine[m_sail, None])
      sc = sc * (1.0 - 0.18 * stripe[:, None])
      rgb[m_sail] = sc
      is_paint[m_sail] = True

    # Colony cyan-teal solar collector wing-sail on barge variants.
    m_leaf = part == MAT_LEAF_SAIL
    if np.any(m_leaf):
      pl = P[m_leaf]
      cell = smoothstep(0.80, 0.95, np.abs(np.sin(pl[:, 2] * 1.25)))
      c0 = np.array([0.14, 0.44, 0.62])
      c1 = np.array([0.36, 0.84, 0.92])
      rgb[m_leaf] = c0[None, :] * (1.0 - cell[:, None] * 0.72) + c1[None, :] * (cell[:, None] * 0.72)

    # Pearl-white colony ferry deckhouse with rows of warm glowing passenger cabin windows!
    m_house = part == MAT_HOUSE
    if np.any(m_house):
      ph = P[m_house]
      side = 1.0 - smoothstep(0.50, 0.80, np.abs(N[m_house, 2]))
      win_z = 1.0 - smoothstep(0.35, 0.75, np.abs(np.sin(ph[:, 2] * 1.4)))
      win_x = smoothstep(0.55, 0.82, np.cos(ph[:, 0] * 1.8))
      win = side * win_z * win_x
      base = np.array([0.88, 0.90, 0.94])[None, :] * (0.90 + 0.14 * g[m_house, None])
      rgb[m_house] = base * (1.0 - win[:, None] * 0.92) + np.array([1.0, 0.86, 0.48])[None, :] * (win[:, None] * 0.92)
      shine[m_house] = np.where(win > 0.45, 26, 0).astype(np.uint8)

    # Colony safety-orange cabin roof.
    m_roof = part == MAT_ROOF
    if np.any(m_roof):
      rgb[m_roof] = np.array([0.92, 0.40, 0.08])[None, :] * (0.88 + 0.18 * fine[m_roof, None])

    m_lamp = part == MAT_LAMP
    if np.any(m_lamp):
      rgb[m_lamp] = np.array([0.84, 0.96, 1.00])
      shine[m_lamp] = 30

    return np.clip(rgb, 0.0, 1.0), shine, opaque, is_paint
  return paint_fn


def build_boat_nut():
  """Build `boat_nut`: 16 m half-nutshell hull, one mast, square sail, warm bow lantern."""
  sk = Skeleton()
  sk.add("hull", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Plump rounded half-walnut shell bowl (16 m long, 10.2 m wide, 3.8 m deep).
  # Outer bowl + inner rim built via open cross-section arcs lofted along X.
  xs = [-8.0, -5.8, -2.5, 1.0, 4.8, 7.2, 8.0]
  ws = [0.6, 3.6, 5.0, 5.1, 4.1, 2.2, 0.35]
  z_bots = [2.0, 0.55, 0.05, 0.0, 0.35, 1.15, 2.35]
  z_rims = [3.6, 3.35, 3.15, 3.15, 3.35, 3.65, 3.85]

  rings_out = []
  for x, w, zb, zr in zip(xs, ws, z_bots, z_rims):
    ring = []
    # 7 points round the bottom U-curve from port rim (-y -> +y).
    for k in range(7):
      th = -math.pi * 0.5 + math.pi * k / 6.0  # -pi/2 (right) .. 0 (keel) .. +pi/2 (left)
      y = math.sin(th) * w
      # Fluted walnut-shell curve.
      z = zb + (zr - zb) * (1.0 - math.cos(th))
      ring.append((x, y, z))
    rings_out.append(ring)

  hull_out = loft(rings_out, closed_u=False, cap_start=False, cap_end=False,
                  bone="hull", part=MAT_HULL, flags=TRI_BOTH, importance=1.6, smooth=True)
  m.merge(hull_out)

  # Deck / cross-thwart planks inside the nutshell.
  m.merge(box((-0.2, 0.0, 2.65), (10.5, 7.2, 0.45), bone="hull", part=MAT_INTERIOR, importance=0.9))
  # Sturdy wooden mast (15.2 m tall) + horizontal yardarm at z = 13.4 m.
  m.merge(rod((0.4, 0.0, 2.4), (0.4, 0.0, 15.2), r0=0.42, r1=0.24, sides=5,
              bone="hull", part=MAT_WOOD, importance=0.8))
  m.merge(rod((0.8, -5.4, 13.4), (0.8, 5.4, 13.4), r0=0.22, r1=0.22, sides=4,
              bone="hull", part=MAT_WOOD, importance=0.6))

  # Square sail grid (4 rows x 4 cols) hanging from yardarm (z = 13.4 down to z = 5.4).
  grid = []
  for r in range(4):
    v = r / 3.0
    z = 13.4 - v * 8.0
    row = []
    for c in range(4):
      u = c / 3.0
      y = -5.0 + u * 10.0
      x = 1.05 + 0.35 * math.sin(v * math.pi)
      row.append((x, y, z))
    grid.append(row)
  v_start = len(m.verts)
  m.merge(_hull_cloth(grid, part=MAT_SAIL, importance=2.0))
  sail_indices = list(range(v_start, v_start + 16))

  # Hanging bow lantern.
  lamp_pos = (7.9, 0.0, 4.6)
  m.merge(rod((6.2, 0.0, 3.6), (8.0, 0.0, 5.1), r0=0.14, r1=0.10, sides=4, bone="hull", part=MAT_WOOD))
  _add_lantern(m, lamp_pos, bone="hull", lamp="lamp", size=0.68)

  deform_fn = _make_sail_deformer([{
      "indices": sail_indices, "nrows": 4, "ncols": 4,
      "yard_z": 13.4, "mast_x": 0.8, "billow": 3.4, "kind": "square",
  }])
  anims = _standard_boat_anims(deform_fn, dry_roll_deg=28.0)

  tags = [
      TagDef("lamp", "hull", lamp_pos, (1.0, 0.0, 0.0)),
      TagDef("mast", "hull", (0.4, 0.0, 15.2), (0.0, 0.0, 1.0)),
      TagDef("bow", "hull", (8.0, 0.0, 3.8), (1.0, 0.0, 0.0)),
      TagDef("stern", "hull", (-8.0, 0.0, 3.6), (-1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("lamp", (1.0, 0.78, 0.32), size_m=2.1, kind=LAMP_HEAD, mirrors=True)]
  paint_fn = _make_boat_paint(
      hull_base=np.array([0.36, 0.21, 0.11]),
      hull_hi=np.array([0.62, 0.42, 0.24]),
      interior_col=np.array([0.74, 0.58, 0.38]),
      sail_col=np.array([0.92, 0.84, 0.66]),
  )
  return Figure("boat_nut", m, sk, paint_fn, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=8.2, height=15.4)


def build_boat_shell():
  """Build `boat_shell`: 26 m sleek blue-black mussel-shell hull, two masts, bow lantern."""
  sk = Skeleton()
  sk.add("hull", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Long graceful dark blue-black shell hull (26 m long, 7.4 m wide, soaring prow).
  xs = [-12.8, -9.0, -4.0, 1.5, 6.8, 10.8, 13.2]
  ws = [0.35, 2.7, 3.7, 3.5, 2.6, 1.3, 0.18]
  z_bots = [2.2, 0.45, 0.0, 0.05, 0.55, 1.85, 4.2]
  z_rims = [3.9, 3.2, 2.85, 2.90, 3.35, 4.15, 5.1]

  rings_out = []
  for x, w, zb, zr in zip(xs, ws, z_bots, z_rims):
    ring = []
    for k in range(7):
      th = -math.pi * 0.5 + math.pi * k / 6.0
      y = math.sin(th) * w
      z = zb + (zr - zb) * (1.0 - math.cos(th)) ** 0.85
      ring.append((x, y, z))
    rings_out.append(ring)

  hull_out = loft(rings_out, closed_u=False, cap_start=False, cap_end=False,
                  bone="hull", part=MAT_HULL, flags=TRI_BOTH | TRI_SHINY, importance=1.7, smooth=True)
  m.merge(hull_out)

  # Pale nacre deck inside the long shell.
  m.merge(wedge((-0.4, 0.0, 2.2), (17.5, 5.4, 0.55), top_scale=(0.88, 0.86),
                bone="hull", part=MAT_INTERIOR, flags=TRI_SHINY, importance=0.8))

  # Two masts: main mast at x = -2.2 (height 16.5 m) and foremast at x = +4.8 (height 13.5 m).
  masts = [(-2.2, 16.5, 7.6, 9.8), (4.8, 13.5, 6.0, 7.8)]
  sail_specs = []
  for mx, mh, foot_len, sail_h in masts:
    m.merge(rod((mx, 0.0, 2.2), (mx, 0.0, mh), r0=0.34, r1=0.18, sides=5,
                bone="hull", part=MAT_WOOD, importance=0.7))
    # Gaff / triangular lateen-style sail stretching aft from mast.
    grid = []
    z_top = mh - 0.6
    z_bot = z_top - sail_h
    for r in range(4):
      v = r / 3.0
      z = z_top - v * sail_h
      span_x = foot_len * (0.28 + 0.72 * v)
      row = []
      for c in range(3):
        u = c / 2.0
        x = mx - 0.25 - u * span_x
        y = 0.25 * math.sin(u * math.pi)
        row.append((x, y, z))
      grid.append(row)
    v_start = len(m.verts)
    m.merge(_hull_cloth(grid, part=MAT_SAIL, importance=1.8))
    sail_specs.append({
        "indices": list(range(v_start, v_start + 12)),
        "nrows": 4, "ncols": 3, "yard_z": z_top, "mast_x": mx,
        "billow": 2.6, "kind": "gaff",
    })

  lamp_pos = (13.2, 0.0, 5.6)
  _add_lantern(m, lamp_pos, bone="hull", lamp="lamp", size=0.65)

  deform_fn = _make_sail_deformer(sail_specs)
  anims = _standard_boat_anims(deform_fn, dry_roll_deg=32.0)

  tags = [
      TagDef("lamp", "hull", lamp_pos, (1.0, 0.0, 0.0)),
      TagDef("mast", "hull", (-2.2, 0.0, 16.5), (0.0, 0.0, 1.0)),
      TagDef("bow", "hull", (13.2, 0.0, 5.1), (1.0, 0.0, 0.0)),
      TagDef("stern", "hull", (-12.8, 0.0, 3.9), (-1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("lamp", (1.0, 0.82, 0.36), size_m=2.2, kind=LAMP_HEAD, mirrors=True)]
  paint_fn = _make_boat_paint(
      hull_base=np.array([0.09, 0.11, 0.20]),
      hull_hi=np.array([0.22, 0.28, 0.44]),
      interior_col=np.array([0.72, 0.74, 0.80]),
      sail_col=np.array([0.90, 0.88, 0.80]),
  )
  return Figure("boat_shell", m, sk, paint_fn, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=13.2, height=16.8)


def build_boat_seed():
  """Build `boat_seed`: 14.5 m light narrow seed-pod skiff with one leaf for a sail."""
  sk = Skeleton()
  sk.add("hull", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Slender tapered seed pod (14.5 m long, 4.8 m wide, upturned tips).
  xs = [-7.2, -4.8, -1.5, 1.8, 4.8, 7.3]
  ws = [0.22, 1.65, 2.40, 2.30, 1.45, 0.18]
  z_bots = [2.1, 0.42, 0.0, 0.05, 0.50, 2.4]
  z_rims = [3.1, 2.35, 2.05, 2.10, 2.45, 3.4]

  rings_out = []
  for x, w, zb, zr in zip(xs, ws, z_bots, z_rims):
    ring = []
    for k in range(5):
      th = -math.pi * 0.5 + math.pi * k / 4.0
      y = math.sin(th) * w
      z = zb + (zr - zb) * (1.0 - math.cos(th))
      ring.append((x, y, z))
    rings_out.append(ring)
  m.merge(loft(rings_out, closed_u=False, cap_start=False, cap_end=False,
               bone="hull", part=MAT_HULL, flags=TRI_BOTH, importance=1.5, smooth=True))

  m.merge(box((0.0, 0.0, 1.55), (8.2, 3.0, 0.32), bone="hull", part=MAT_INTERIOR, importance=0.6))

  # Gently arched slender twig mast rising from mid-forward hull.
  m.merge(rod((0.8, 0.0, 1.5), (1.3, 0.0, 8.0), r0=0.24, r1=0.18, sides=4, bone="hull", part=MAT_WOOD))
  m.merge(rod((1.3, 0.0, 8.0), (0.3, 0.0, 13.6), r0=0.18, r1=0.10, sides=4, bone="hull", part=MAT_WOOD))

  # Single broad organic leaf sail (5 rows x 3 cols) tapering to a pointed tip at the top.
  grid = []
  for r in range(5):
    v = r / 4.0  # 0 at tip, 1 at base near hull
    z = 13.4 - v * 9.8
    # Leaf width profile: pointed apex, generous middle blade, tapering at stem base.
    width_leaf = 7.6 * math.sin(math.pi * (0.12 + 0.78 * v))
    x_spine = 0.4 + 1.1 * math.sin(v * math.pi)
    row = []
    for c in range(3):
      u = c / 2.0  # 0..1 across leaf blade (luff at 0, trailing edge at 1)
      x = x_spine - u * width_leaf * 0.72
      y = (u - 0.5) * width_leaf * 0.56
      row.append((x, y, z))
    grid.append(row)
  v_start = len(m.verts)
  m.merge(_hull_cloth(grid, part=MAT_LEAF_SAIL, importance=2.4))

  lamp_pos = (6.8, 0.0, 4.0)
  _add_lantern(m, lamp_pos, bone="hull", lamp="lamp", size=0.58)

  deform_fn = _make_sail_deformer([{
      "indices": list(range(v_start, v_start + 15)),
      "nrows": 5, "ncols": 3, "yard_z": 13.4, "mast_x": 0.9,
      "billow": 2.4, "kind": "leaf",
  }])
  anims = _standard_boat_anims(deform_fn, dry_roll_deg=34.0)

  tags = [
      TagDef("lamp", "hull", lamp_pos, (1.0, 0.0, 0.0)),
      TagDef("mast", "hull", (0.3, 0.0, 13.6), (0.0, 0.0, 1.0)),
      TagDef("bow", "hull", (7.3, 0.0, 3.4), (1.0, 0.0, 0.0)),
      TagDef("stern", "hull", (-7.2, 0.0, 3.1), (-1.0, 0.0, 0.0)),
  ]
  lamps = [LampDef("lamp", (1.0, 0.84, 0.38), size_m=1.9, kind=LAMP_HEAD, mirrors=True)]
  paint_fn = _make_boat_paint(
      hull_base=np.array([0.52, 0.38, 0.20]),
      hull_hi=np.array([0.78, 0.64, 0.40]),
      interior_col=np.array([0.84, 0.74, 0.54]),
      sail_col=np.array([0.40, 0.64, 0.28]),
      leaf_col=np.array([0.24, 0.54, 0.24]),
  )
  return Figure("boat_seed", m, sk, paint_fn, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=7.5, height=13.8)


def build_boat_cork():
  """Build `boat_cork`: 22 m broad cork barge with a peaked house on deck, sail, and lamps."""
  sk = Skeleton()
  sk.add("hull", "root", (0.0, 0.0, 0.0))
  m = Mesh()

  # Broad stout cork barge hull (22 m long, 11.6 m wide, 3.6 m thick with beveled bow/stern).
  m.merge(wedge((0.0, 0.0, 1.85), (22.0, 11.6, 3.7), top_scale=(0.94, 0.96),
                bone="hull", part=MAT_HULL, importance=1.6))
  # Dark lashed timber strakes / rope bands wrapping the cork deck.
  for bx in (-7.2, -1.2, 5.0):
    m.merge(box((bx, 0.0, 1.90), (0.65, 11.9, 3.85), bone="hull", part=MAT_ROPE, importance=0.4))

  # Cozy cabin house set aft on the broad cork deck (9.0 x 7.4 x 5.2 m + pitched roof).
  m.merge(box((-3.2, 0.0, 6.0), (8.8, 7.2, 4.8), bone="hull", part=MAT_HOUSE, importance=1.6))
  # Pitched roof prism with bold eaves.
  roof_l = [(-8.2, 0.0, 10.9), (1.8, 0.0, 10.9)]
  roof_eave_l = [(-8.2, 4.3, 8.2), (1.8, 4.3, 8.2)]
  roof_eave_r = [(-8.2, -4.3, 8.2), (1.8, -4.3, 8.2)]
  m.merge(wedge((-3.2, 0.0, 9.75), (9.8, 8.6, 2.9), top_scale=(0.96, 0.08),
                bone="hull", part=MAT_ROOF, importance=1.5))
  # Little chimney stack on the house roof.
  m.merge(box((-5.8, 1.6, 11.4), (1.3, 1.3, 2.2), bone="hull", part=MAT_WOOD, importance=0.5))

  # Forward mast + broad lug/square sail ahead of the house.
  m.merge(rod((5.6, 0.0, 3.5), (5.6, 0.0, 15.8), r0=0.42, r1=0.25, sides=5,
              bone="hull", part=MAT_WOOD, importance=0.7))
  m.merge(rod((6.0, -4.6, 14.4), (6.0, 4.6, 14.4), r0=0.22, r1=0.22, sides=4,
              bone="hull", part=MAT_WOOD, importance=0.5))

  grid = []
  for r in range(4):
    v = r / 3.0
    z = 14.4 - v * 7.8
    row = []
    for c in range(4):
      u = c / 3.0
      y = -4.4 + u * 8.8
      x = 6.2 + 0.30 * math.sin(v * math.pi)
      row.append((x, y, z))
    grid.append(row)
  v_start = len(m.verts)
  m.merge(_hull_cloth(grid, part=MAT_SAIL, importance=1.8))

  # Three warm lamps: bow lantern + port and starboard warm house windows/porch lamps.
  lamp_bow = (10.8, 0.0, 4.8)
  lamp_l = (-2.6, 3.85, 6.4)
  lamp_r = (-2.6, -3.85, 6.4)
  _add_lantern(m, lamp_bow, bone="hull", lamp="lamp", size=0.72)
  _add_lantern(m, lamp_l, bone="hull", lamp="lamp_l", size=0.65)
  _add_lantern(m, lamp_r, bone="hull", lamp="lamp_r", size=0.65)

  deform_fn = _make_sail_deformer([{
      "indices": list(range(v_start, v_start + 16)),
      "nrows": 4, "ncols": 4, "yard_z": 14.4, "mast_x": 6.0,
      "billow": 3.0, "kind": "square",
  }])
  anims = _standard_boat_anims(deform_fn, dry_roll_deg=18.0)

  tags = [
      TagDef("lamp", "hull", lamp_bow, (1.0, 0.0, 0.0)),
      TagDef("lamp_l", "hull", lamp_l, (0.0, 1.0, 0.0)),
      TagDef("lamp_r", "hull", lamp_r, (0.0, -1.0, 0.0)),
      TagDef("mast", "hull", (5.6, 0.0, 15.8), (0.0, 0.0, 1.0)),
      TagDef("bow", "hull", (11.0, 0.0, 3.7), (1.0, 0.0, 0.0)),
      TagDef("stern", "hull", (-11.0, 0.0, 3.7), (-1.0, 0.0, 0.0)),
  ]
  lamps = [
      LampDef("lamp", (1.0, 0.78, 0.30), size_m=2.3, kind=LAMP_HEAD, mirrors=True),
      LampDef("lamp_l", (1.0, 0.76, 0.32), size_m=2.0, kind=LAMP_CABIN, mirrors=True),
      LampDef("lamp_r", (1.0, 0.76, 0.32), size_m=2.0, kind=LAMP_CABIN, mirrors=True),
  ]
  paint_fn = _make_boat_paint(
      hull_base=np.array([0.62, 0.45, 0.25]),
      hull_hi=np.array([0.82, 0.66, 0.42]),
      interior_col=np.array([0.74, 0.60, 0.42]),
      sail_col=np.array([0.92, 0.80, 0.56]),
  )
  return Figure("boat_cork", m, sk, paint_fn, anims, tags=tags, lamps=lamps,
                skin_size=64, radius=11.5, height=16.0)
