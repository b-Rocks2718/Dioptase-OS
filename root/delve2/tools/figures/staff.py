"""Sculpt and animate `staff`: the delver's hands and old ash lantern-staff.

Drawn in the eye frame (LOOK_HELD: +x forward, +y left, +z up) in every picture, so the
total mesh stays strictly under 220 triangles:
  - Right forearm in a worn dark wool sleeve with turned cuff
  - Articulated right hand (palm, thumb, index finger, three-finger pad)
  - Delver's old ash staff: darkened worn grip, raised wound cloth band, sculpted notch,
    antique iron lantern collar, four curved iron claws, and faceted emerald dioptase
    crystal with a warm candle-gold heart
  - Mirrored left forearm and articulated left hand for two-handed moments: ledge
    pull-up (`climb`), wall climb (`cling`), swimming (`swim`), shielding the face
    (`shield`), pushing against a hold (`held`), receiving a self-sign (`self`), and
    lying asleep (`asleep`)

When unused in a pose, the left arm (or the staff during bare-hand climbing/swimming)
is tucked behind the renderer's near plane (x = 0.01 m < NEAREST = 0.094 m) so its
triangles are skipped at zero rasterization cost while keeping the figure bounding box
compact for crisp 10-bit vertex precision.
"""

import math
import numpy as np
from sculpt import (
    Mesh, Skeleton, TagDef, AnimDef, Figure,
    loft, loft_path, rod, wedge,
    sample_keyframes, fbm3, smoothstep,
)

PART_SLEEVE = 1
PART_HAND = 2
PART_WOOD = 3
PART_CLOTH = 4
PART_IRON = 5
PART_CRYSTAL = 6


def _tri_claw(p0, p1, p2, r0, r1, up_hint, bone, part):
  """Build one 3-sided curved tapered iron claw ending at a single apex (9 triangles)."""
  m = Mesh()
  pts = [np.asarray(p0, dtype=np.float64),
         np.asarray(p1, dtype=np.float64),
         np.asarray(p2, dtype=np.float64)]
  uh = np.asarray(up_hint, dtype=np.float64)
  uh = uh / max(np.linalg.norm(uh), 1e-8)

  def make_ring(center, tangent, rad):
    """Build a circular cross-section ring orthogonal to `tangent` at `center`."""
    t = tangent / max(np.linalg.norm(tangent), 1e-8)
    u = uh - np.dot(uh, t) * t
    if np.linalg.norm(u) < 1e-6:
      u = np.array([0.0, 0.0, 1.0])
      u = u - np.dot(u, t) * t
    u = u / np.linalg.norm(u)
    v = np.cross(t, u)
    ring = []
    for k in range(3):
      ang = 2.0 * math.pi * k / 3.0
      p = center + rad * (math.cos(ang) * u + math.sin(ang) * v)
      ring.append(m.add_vert(p, bone=bone))
    return ring

  r_a = make_ring(pts[0], pts[1] - pts[0], r0)
  r_b = make_ring(pts[1], pts[2] - pts[0], r1)
  tip = m.add_vert(pts[2], bone=bone)
  for k in range(3):
    kn = (k + 1) % 3
    m.add_quad(r_a[k], r_a[kn], r_b[kn], r_b[k], part=part, importance=1.4)
    m.add_tri(r_b[k], r_b[kn], tip, part=part, importance=1.2)
  mid = (pts[0] + pts[1] + pts[2]) / 3.0
  m.ensure_outward_from(mid)
  return m


def _faceted_crystal(base_p, tip_p, r_mid, r_top, sides=4, bone="crystal", part=PART_CRYSTAL):
  """Build a faceted bipyramid-prism crystal (4 sides -> 16 triangles)."""
  m = Mesh()
  p0 = np.asarray(base_p, dtype=np.float64)
  p3 = np.asarray(tip_p, dtype=np.float64)
  axis = p3 - p0
  t = axis / max(np.linalg.norm(axis), 1e-8)
  ref = np.array([1.0, 0.0, 0.0]) if abs(t[0]) < 0.85 else np.array([0.0, 1.0, 0.0])
  u = ref - np.dot(ref, t) * t
  u = u / np.linalg.norm(u)
  v = np.cross(t, u)

  p1 = p0 + axis * 0.34
  p2 = p0 + axis * 0.72
  bot = m.add_vert(p0, bone=bone)
  top = m.add_vert(p3, bone=bone)
  ring1 = []
  ring2 = []
  for k in range(sides):
    ang = 2.0 * math.pi * k / sides + 0.35
    d = math.cos(ang) * u + math.sin(ang) * v
    ring1.append(m.add_vert(p1 + d * r_mid, bone=bone))
    ring2.append(m.add_vert(p2 + d * r_top, bone=bone))
  for k in range(sides):
    kn = (k + 1) % sides
    m.add_tri(bot, ring1[kn], ring1[k], part=part, importance=3.4)
    m.add_quad(ring1[k], ring1[kn], ring2[kn], ring2[k], part=part, importance=4.0)
    m.add_tri(ring2[k], ring2[kn], top, part=part, importance=3.6)
  m.ensure_outward_from((p0 + p3) * 0.5)
  return m


def _open_box_palm(center, size, rot, bone, part):
  """Build a smoothly tapered anatomical palm (10 triangles, open at wrist back)."""
  w = wedge(center=center, size=size, top_scale=(0.88, 0.90), rot=rot,
            bone=bone, part=part, importance=1.9, smooth=True)
  m = Mesh()
  m.verts = [v.copy() for v in w.verts]
  m.weights = [list(wt) for wt in w.weights]
  c = np.asarray(center, dtype=np.float64)
  for (a, b, cc), fl, pt, imp in zip(w.tris, w.flags, w.parts, w.importance):
    pa, pb, pc = w.verts[a], w.verts[b], w.verts[cc]
    n = np.cross(pc - pa, pb - pa)
    if n[0] < -0.75 * np.linalg.norm(n) and (pa[0] + pb[0] + pc[0]) / 3.0 < c[0]:
      continue
    m.add_tri(a, b, cc, part=pt, flags=fl, importance=imp)
  return m


def _build_arm_and_hand(side_sign=1):
  """Construct the right arm & hand mesh (mirrored across y=0 if side_sign < 0).

  In bind pose, the right hand sits smoothly inside the turned wool cuff and wraps snugly
  around the delver's old ash staff in the lower-right of the 320x236 view.
  """
  m = Mesh()

  # --- Dark wet wool forearm sleeve with turned cuff (4-sided oval, 2 segments = 16 tris) ---
  sleeve_path = [
      (0.24, -0.320, -0.285),
      (0.39, -0.256, -0.204),
      (0.440, -0.244, -0.182),
  ]
  sleeve_profs = [
      (0.042, 0.038, 4),
      (0.044, 0.040, 4),  # turned wool cuff lip
      (0.030, 0.028, 4),  # tucked wrist opening
  ]
  m.merge(loft_path(sleeve_path, sleeve_profs, up_hint=(0, 0, 1),
                    cap_start=False, cap_end=False,
                    bone="r_arm", part=PART_SLEEVE, importance=1.3, smooth=True))

  # --- Anatomical right hand: smooth palm, braced thumb, index finger, 3-finger curl ---
  # Palm aligns cleanly with the forearm/wrist without jutting out past the cuff.
  m.merge(_open_box_palm(center=(0.458, -0.248, -0.174), size=(0.056, 0.030, 0.058),
                         rot=(8, -14, 14), bone="r_wrist", part=PART_HAND))

  # Braced thumb resting cleanly up along the inner-left side of the ash shaft.
  m.merge(rod((0.452, -0.232, -0.156), (0.484, -0.214, -0.128),
              r0=0.0125, r1=0.0085, sides=4, cap_start=False, cap_end=True,
              bone="r_thumb", part=PART_HAND, importance=1.8, smooth=True))

  # Index finger wrapping snugly across the upper-front of the grip.
  m.merge(rod((0.480, -0.238, -0.153), (0.476, -0.207, -0.146),
              r0=0.0105, r1=0.0078, sides=4, cap_start=False, cap_end=True,
              bone="r_idx", part=PART_HAND, importance=1.8, smooth=True))

  # Middle + ring + pinky finger pad wrapping snugly across the lower-front grip.
  m.merge(wedge(center=(0.474, -0.222, -0.176), size=(0.030, 0.040, 0.044),
                top_scale=(0.82, 0.84), rot=(8, -12, 14),
                bone="r_fin", part=PART_HAND, importance=1.9, smooth=True))

  if side_sign < 0:
    bmap = {
        "r_arm": "l_arm",
        "r_wrist": "l_wrist",
        "r_thumb": "l_thumb",
        "r_idx": "l_idx",
        "r_fin": "l_fin",
    }
    return m.mirror_y(bone_map=bmap)
  return m


def _build_staff_mesh():
  """Build the delver's old ash staff: worn grip, cloth band, notch, collar, 4 claws, crystal."""
  m = Mesh()

  # Staff centerline leans gracefully up and inward from bottom-right toward mid-right.
  p_bot = np.array([0.415, -0.285, -0.310])
  p_top = np.array([0.532, -0.210, -0.056])
  axis = p_top - p_bot
  t_dir = axis / np.linalg.norm(axis)
  ref = np.array([0.4, 1.0, 0.0])
  u_dir = ref - np.dot(ref, t_dir) * t_dir
  u_dir = u_dir / np.linalg.norm(u_dir)
  v_dir = np.cross(t_dir, u_dir)

  def shaft_ring(frac, rad, notch=False):
    """Place a 5-vertex staff shaft cross-section at `frac` along the handle, optionally indenting a worn notch."""
    c = p_bot + axis * frac
    ring = []
    for k in range(5):
      ang = 2.0 * math.pi * k / 5.0
      r_k = rad * 0.44 if (notch and k == 0) else rad
      ring.append(c + r_k * (math.cos(ang) * u_dir + math.sin(ang) * v_dir))
    return ring

  r0 = shaft_ring(0.00, 0.014)
  r1 = shaft_ring(0.68, 0.017)   # just above the gripping hand
  r2 = shaft_ring(0.71, 0.0225)  # raised bottom edge of wound cloth band
  r3 = shaft_ring(0.83, 0.0225)  # raised top edge of wound cloth band
  r4 = shaft_ring(0.90, 0.0175, notch=True)   # carved notch on inner-front side
  r5 = shaft_ring(1.00, 0.0205)  # neck entering iron collar

  m.merge(loft([r0, r1], closed_u=True, cap_start=False, cap_end=False,
               bone="staff", part=PART_WOOD, importance=1.6, smooth=True))
  m.merge(loft([r2, r3], closed_u=True, cap_start=False, cap_end=False,
               bone="staff", part=PART_CLOTH, importance=2.2, smooth=True))
  m.merge(loft([r3, r4, r5], closed_u=True, cap_start=False, cap_end=False,
               bone="staff", part=PART_WOOD, importance=2.0, smooth=False))

  # Antique iron lantern collar flaring into crystal seat (4-sided bevel cup, 8 tris).
  p_col0 = p_top - t_dir * 0.004
  p_col1 = p_top + t_dir * 0.024
  m.merge(rod(p_col0, p_col1, r0=0.021, r1=0.031, sides=4,
              cap_start=False, cap_end=False,
              bone="head", part=PART_IRON, importance=1.7, smooth=True))

  # Three curved 3-sided iron lantern claws cradling the crystal (3 * 9 = 27 tris).
  for i, ang_deg in enumerate((30, 150, 270)):
    rad = math.radians(ang_deg)
    radial = math.cos(rad) * u_dir + math.sin(rad) * v_dir
    c0 = p_col1 + radial * 0.026 - t_dir * 0.003
    c1 = p_col1 + radial * 0.045 + t_dir * 0.036
    c2 = p_col1 + radial * 0.022 + t_dir * 0.080
    m.merge(_tri_claw(c0, c1, c2, r0=0.0072, r1=0.0050,
                      up_hint=radial, bone=f"claw_{i}", part=PART_IRON))

  # Faceted emerald dioptase crystal (4-sided bipyramid-prism = 16 tris).
  c_bot = p_col1 + t_dir * 0.004
  c_tip = p_col1 + t_dir * 0.088
  m.merge(_faceted_crystal(c_bot, c_tip, r_mid=0.029, r_top=0.022,
                           sides=4, bone="crystal", part=PART_CRYSTAL))

  return m, p_col1, t_dir, u_dir, v_dir


def build():
  """Construct the first-person hands & staff Figure (216 triangles total)."""
  staff_mesh, p_col1, t_dir, u_dir, v_dir = _build_staff_mesh()
  head_pos = tuple(p_col1)
  crys_pos = tuple(p_col1 + t_dir * 0.044)

  sk = Skeleton()
  sk.add("r_arm", "root", (0.34, -0.28, -0.23))
  sk.add("r_wrist", "r_arm", (0.445, -0.244, -0.180))
  sk.add("r_thumb", "r_wrist", (0.452, -0.232, -0.156))
  sk.add("r_idx", "r_wrist", (0.480, -0.238, -0.153))
  sk.add("r_fin", "r_wrist", (0.476, -0.236, -0.176))

  sk.add("staff", "r_wrist", (0.465, -0.242, -0.170))
  sk.add("head", "staff", head_pos)
  for i, ang_deg in enumerate((30, 150, 270)):
    rad = math.radians(ang_deg)
    radial = math.cos(rad) * u_dir + math.sin(rad) * v_dir
    sk.add(f"claw_{i}", "head", tuple(p_col1 + radial * 0.026))
  sk.add("crystal", "head", crys_pos)

  sk.add("l_arm", "root", (0.34, 0.28, -0.23))
  sk.add("l_wrist", "l_arm", (0.445, 0.244, -0.180))
  sk.add("l_thumb", "l_wrist", (0.452, 0.232, -0.156))
  sk.add("l_idx", "l_wrist", (0.480, 0.238, -0.153))
  sk.add("l_fin", "l_wrist", (0.476, 0.236, -0.176))

  m = Mesh()
  m.merge(_build_arm_and_hand(+1))
  m.merge(_build_arm_and_hand(-1))
  m.merge(staff_mesh)

  tags = [
      TagDef("head", "crystal", crys_pos, (1.0, 0.0, 0.0)),
      TagDef("rhand", "r_wrist", (0.470, -0.228, -0.160), (1.0, 0.0, 0.0)),
      TagDef("lhand", "l_wrist", (0.470, 0.228, -0.160), (1.0, 0.0, 0.0)),
  ]

  notch_p = np.array([0.415, -0.285, -0.310]) + (np.array([0.532, -0.210, -0.056]) - np.array([0.415, -0.285, -0.310])) * 0.90

  def paint(P, N, part, hidden):
    """Shade the weathered wooden staff, cloth wrap, iron claws, crystal, and both hands and sleeves."""
    k = len(P)
    rgb = np.zeros((k, 3), dtype=np.float64)
    shine = np.zeros(k, dtype=np.uint8)
    n1 = fbm3(P, scale=22.0, octaves=3, seed=5)
    n2 = fbm3(P, scale=56.0, octaves=2, seed=19)

    # Dark weathered blue-charcoal wool sleeve with lighter turned cuff trim.
    is_sl = (part == PART_SLEEVE)
    weave = np.sin(P[:, 0] * 185.0) * np.sin(P[:, 2] * 185.0) * 0.03
    cuff_hi = smoothstep(0.37, 0.415, P[:, 0]) * (1.0 - smoothstep(0.422, 0.445, P[:, 0]))
    sl_col = np.array([0.24, 0.27, 0.35]) + (n1[:, None] - 0.5) * 0.08 + weave[:, None]
    sl_col += cuff_hi[:, None] * np.array([0.11, 0.10, 0.08])
    rgb[is_sl] = sl_col[is_sl]

    # Warm human hand skin with subtle knuckle highlights and finger-crease shading.
    is_hd = (part == PART_HAND)
    f_stripe = np.sin(P[:, 2] * 380.0)
    crease = smoothstep(0.55, 0.95, -f_stripe) * smoothstep(0.464, 0.474, P[:, 0]) * (1.0 - smoothstep(-0.156, -0.148, P[:, 2]))
    knuckle = smoothstep(0.35, 0.85, N[:, 2]) * 0.06
    hd_col = np.array([0.74, 0.56, 0.44]) + (n1[:, None] - 0.5) * 0.07 + knuckle[:, None] - crease[:, None] * 0.16
    rgb[is_hd] = hd_col[is_hd]

    # Delver's old ash wood: grain streaks, dark oil-worn grip, and pale freshly-cut notch.
    is_wd = (part == PART_WOOD)
    grain = np.sin((P[:, 0] * 55.0 + P[:, 1] * 45.0) + n1 * 8.0) * 0.06
    grip_wear = 1.0 - smoothstep(0.015, 0.075, np.abs(P[:, 2] + 0.175))
    d_notch = np.linalg.norm(P - notch_p[None, :], axis=1)
    in_notch = 1.0 - smoothstep(0.008, 0.022, d_notch)
    wd_col = np.array([0.54, 0.39, 0.24]) + grain[:, None] + (n2[:, None] - 0.5) * 0.05
    wd_col *= (1.0 - 0.30 * grip_wear[:, None])
    wd_col = wd_col * (1.0 - 0.70 * in_notch[:, None]) + np.array([0.82, 0.70, 0.48]) * (0.70 * in_notch[:, None])
    rgb[is_wd] = wd_col[is_wd]

    # Wound band of pale weathered linen cloth with diagonal wrap seams.
    is_cl = (part == PART_CLOTH)
    wrap_phase = (P[:, 2] * 320.0 + P[:, 1] * 140.0 + P[:, 0] * 140.0)
    wrap_seam = smoothstep(0.55, 0.92, np.sin(wrap_phase))
    cl_col = np.array([0.78, 0.72, 0.58]) + (n2[:, None] - 0.5) * 0.07 - wrap_seam[:, None] * 0.20
    rgb[is_cl] = cl_col[is_cl]

    # Forged dark iron lantern collar & claws with warm rust patina.
    is_ir = (part == PART_IRON)
    rust = smoothstep(0.54, 0.78, n1)
    ir_col = np.array([0.36, 0.38, 0.42]) * (1.0 - 0.42 * rust[:, None]) + np.array([0.52, 0.28, 0.15]) * (0.42 * rust[:, None])
    rgb[is_ir] = ir_col[is_ir] + (n2[is_ir, None] - 0.5) * 0.06

    # Faceted dioptase emerald green crystal with warm candle-gold inner heart.
    is_cr = (part == PART_CRYSTAL)
    facet = np.abs(N[:, 0] * 0.45 + N[:, 1] * 0.55 + N[:, 2] * 0.65)
    d_core = np.linalg.norm(P - np.asarray(crys_pos)[None, :], axis=1)
    heart = 1.0 - smoothstep(0.015, 0.036, d_core)
    cr_col = np.array([0.10, 0.76, 0.34]) + facet[:, None] * np.array([0.14, 0.20, 0.12]) + (n2[:, None] - 0.5) * 0.06
    cr_col = cr_col * (1.0 - 0.55 * heart[:, None]) + np.array([0.92, 0.96, 0.52]) * (0.55 * heart[:, None])
    rgb[is_cr] = cr_col[is_cr]
    shine[is_cr] = np.where(heart[is_cr] > 0.45, 31, 26).astype(np.uint8)

    non_glow = ~is_cr
    rgb[non_glow] *= (1.0 - 0.22 * hidden[non_glow, None])
    return np.clip(rgb, 0.0, 1.0), shine

  # --- Pose helper builders ---
  left_bones = {"l_arm", "l_wrist", "l_thumb", "l_idx", "l_fin"}
  staff_bones = {"staff", "head", "crystal", "claw_0", "claw_1", "claw_2"}
  left_vidx = [i for i, wl in enumerate(m.weights) if any(b in left_bones for b, _ in wl)]
  staff_vidx = [i for i, wl in enumerate(m.weights) if any(b in staff_bones for b, _ in wl)]
  crystal_vidx = [i for i, wl in enumerate(m.weights) if any(b == "crystal" for b, _ in wl)]

  def _tuck_left(verts, _pose):
    """Collapse left-hand vertices out of the camera frustum during right-hand-only poses."""
    verts = verts.copy()
    verts[left_vidx] = np.array([0.01, 0.22, -0.24])
    return verts

  def _tuck_staff(verts, _pose):
    """Collapse staff and right-hand vertices off-screen during left-hand-only poses."""
    verts = verts.copy()
    verts[staff_vidx] = np.array([0.01, -0.22, -0.24])
    return verts

  def _tuck_left_and_crystal(verts, _pose):
    """Hide both the left hand and the staff crystal for bare-staff poses."""
    verts = verts.copy()
    verts[left_vidx] = np.array([0.01, 0.22, -0.24])
    verts[crystal_vidx] = np.array([0.01, -0.22, -0.24])
    return verts

  def _tuck_crystal(verts, _pose):
    """Collapse only the crystal vertices off-screen when the bare staff is shown alongside the left hand."""
    verts = verts.copy()
    verts[crystal_vidx] = np.array([0.01, -0.22, -0.24])
    return verts

  HIDE_L = {"l_arm.pos": (-0.34, 0.0, -0.06), "deform": _tuck_left}
  HIDE_STAFF = {"staff.pos": (-0.42, 0.0, -0.10), "deform": _tuck_staff}
  HIDE_L_AND_CRYS = {"l_arm.pos": (-0.34, 0.0, -0.06), "deform": _tuck_left_and_crystal}
  HIDE_CRYS = {"deform": _tuck_crystal}
  OPEN_R = {"r_thumb": (0, -14, -18), "r_idx": (0, -8, -58), "r_fin": (0, -10, -56)}
  OPEN_L = {"l_thumb": (0, -14, 18), "l_idx": (0, -8, 58), "l_fin": (0, -10, 56)}

  def claws_open(deg):
    """Return outward rotation triples for the three staff claws spread by `deg` degrees."""
    out = {}
    for i, ang in enumerate((30, 150, 270)):
      rad = math.radians(ang)
      out[f"claw_{i}"] = (-math.sin(rad) * deg, math.cos(rad) * deg, 0.0)
    return out

  def mp(*ds):
    """Merge multiple pose dictionaries into one combined keyframe."""
    out = {}
    for d in ds:
      out.update(d)
    return out

  # 0. REST: calm slow breathing in the lower-right.
  rest_poses = []
  for i in range(4):
    ph = 2.0 * math.pi * i / 4.0
    rest_poses.append(mp(HIDE_L, {
        "r_arm.pos": (0.0, 0.0, math.sin(ph) * 0.007),
        "r_wrist": (0, math.sin(ph) * 1.8, 0),
        "crystal": (0, 0, i * 12.0),
    }))

  # 1. WALK: natural arm swing with stride (combined with pl.stride bob in player.c).
  walk_poses = []
  for i in range(6):
    ph = 2.0 * math.pi * i / 6.0
    walk_poses.append(mp(HIDE_L, {
        "r_arm.pos": (math.cos(ph) * 0.012, math.sin(ph) * 0.014, -abs(math.sin(ph)) * 0.014),
        "r_arm": (math.sin(ph) * 3.5, math.cos(ph) * 3.0, math.sin(ph) * 2.5),
        "r_wrist": (0, math.sin(ph * 2.0) * 3.0, 0),
    }))

  # 2. SPARK: quick crisp flick forward.
  spark_poses = [
      mp(HIDE_L, {"r_arm.pos": (-0.02, 0.0, 0.01), "r_wrist": (0, -10, 0)}, claws_open(10)),
      mp(HIDE_L, {"r_arm.pos": (0.07, 0.03, 0.025), "r_wrist": (0, 18, 6)}, claws_open(22)),
      mp(HIDE_L, {"r_arm.pos": (0.01, 0.01, 0.0), "r_wrist": (0, 2, 0)}, claws_open(4)),
  ]

  # 3. WRITE: poised stylus pose placing the crystal head dead-center on the drawing nib plane.
  write_poses = [
      mp(HIDE_L, {
          "r_arm.pos": (0.07, 0.16, -0.008),
          "r_arm": (-4, -4, 14),
          "r_wrist": (0, 12, 6),
      }, claws_open(18)),
  ]

  # 4. HOLD (loaded sign): arm raised gently, claws bloomed open, crystal rotating softly.
  hold_poses = []
  for i in range(4):
    ph = 2.0 * math.pi * i / 4.0
    hold_poses.append(mp(HIDE_L, {
        "r_arm.pos": (0.03, 0.035, 0.045 + math.sin(ph) * 0.007),
        "r_arm": (0, -5, 4),
        "r_wrist": (0, -4, 4),
        "crystal": (0, 0, i * 20.0),
    }, claws_open(26.0 + math.sin(ph) * 4.0)))

  # 5. SEND (12 beats = 4 poses @ 3 ticks): throws the sign forward straight down the sightline!
  send_poses = [
      mp(HIDE_L, {"r_arm.pos": (-0.07, 0.02, 0.05), "r_arm": (0, -16, 4), "r_wrist": (0, -16, 4)}, claws_open(26)),
      mp(HIDE_L, {"r_arm.pos": (0.05, 0.09, 0.05), "r_arm": (4, 8, 10), "r_wrist": (0, 14, 6)}, claws_open(36)),
      mp(HIDE_L, {"r_arm.pos": (0.16, 0.13, 0.03), "r_arm": (6, 22, 12), "r_wrist": (0, 26, 8)}, claws_open(42)),
      mp(HIDE_L, {"r_arm.pos": (0.03, 0.03, 0.01), "r_arm": (0, 4, 2), "r_wrist": (0, 4, 0)}, claws_open(8)),
  ]

  # 6. SELF (15 beats = 5 poses @ 3 ticks): draws the head inward/down to the chest while the
  # left hand rises gently from below to receive the rising light wash.
  self_poses = [
      mp({"r_arm.pos": (0.02, 0.08, 0.03), "r_arm": (8, -10, 16), "r_wrist": (4, -14, 14),
          "l_arm.pos": (-0.12, -0.02, -0.06), "l_arm": (-8, 10, -14)}, OPEN_L, claws_open(24)),
      mp({"r_arm.pos": (-0.07, 0.18, -0.05), "r_arm": (20, -24, 28), "r_wrist": (12, -26, 24),
          "l_arm.pos": (0.00, -0.05, 0.04), "l_arm": (-14, -10, -24), "l_wrist": (-10, -12, -12)}, OPEN_L, claws_open(34)),
      mp({"r_arm.pos": (-0.10, 0.21, -0.09), "r_arm": (26, -28, 32), "r_wrist": (16, -30, 26),
          "l_arm.pos": (0.02, -0.06, 0.06), "l_arm": (-16, -14, -26), "l_wrist": (-12, -14, -14)}, OPEN_L, claws_open(36)),
      mp({"r_arm.pos": (-0.04, 0.10, -0.03), "r_arm": (10, -12, 14), "r_wrist": (4, -12, 10),
          "l_arm.pos": (-0.14, -0.02, -0.05), "l_arm": (-6, 16, -10)}, OPEN_L, claws_open(16)),
      mp({"r_arm.pos": (0.0, 0.0, 0.0),
          "l_arm.pos": (-0.26, 0.0, -0.18), "l_arm": (0, 32, 0)}, OPEN_L, claws_open(0)),
  ]

  # 7. SET_DOWN (12 beats = 4 poses @ 3 ticks): raises high then strikes firmly DOWN onto floor!
  set_down_poses = [
      mp(HIDE_L, {"r_arm.pos": (0.02, 0.06, 0.11), "r_arm": (0, -16, 6), "r_wrist": (0, -14, 4)}, claws_open(24)),
      mp(HIDE_L, {"r_arm.pos": (0.05, 0.07, -0.04), "r_arm": (0, 10, 6), "r_wrist": (0, 12, 2)}, claws_open(32)),
      mp(HIDE_L, {"r_arm.pos": (0.06, 0.08, -0.16), "r_arm": (0, 26, 6), "r_wrist": (0, 22, 0)}, claws_open(36)),
      mp(HIDE_L, {"r_arm.pos": (0.01, 0.02, -0.02), "r_arm": (0, 4, 2), "r_wrist": (0, 4, 0)}, claws_open(6)),
  ]

  # 8. HURT (flinch when struck from behind/side): sharp downward-right jolt.
  hurt_poses = [
      mp(HIDE_L, {"r_arm.pos": (-0.05, -0.05, -0.10), "r_arm": (-18, -14, -12), "r_wrist": (-10, -16, 0)}),
      mp(HIDE_L, {"r_arm.pos": (-0.03, -0.02, -0.05), "r_arm": (-8, -6, -6)}),
      mp(HIDE_L, {"r_arm.pos": (0.0, 0.0, 0.0)}),
  ]

  # 9. ASLEEP: both hands gently lower and rest visibly at the bottom of the view.
  asleep_poses = [
      mp({"r_arm.pos": (0.0, 0.0, -0.02), "r_arm": (-6, 8, 0),
          "l_arm.pos": (-0.10, -0.02, -0.02), "l_arm": (6, 20, 0)}, OPEN_L),
      mp({"r_arm.pos": (-0.01, 0.04, -0.04), "r_arm": (-12, 16, 8), "staff": (18, 22, 16),
          "l_arm.pos": (0.03, -0.07, 0.03), "l_arm": (18, 12, -16), "l_wrist": (32, 6, -12)}, OPEN_L),
      mp({"r_arm.pos": (-0.01, 0.05, -0.05), "r_arm": (-16, 20, 10), "staff": (24, 28, 20),
          "l_arm.pos": (0.04, -0.08, 0.04), "l_arm": (22, 16, -18), "l_wrist": (36, 8, -14)}, OPEN_L),
  ]

  # 10. CLIMB (24 ticks = 6 poses @ 4 ticks): BOTH hands grab the ledge ahead (within player
  # radius so they stay in front of the wall) and haul up cleanly!
  climb_poses = sample_keyframes([
      (0.00, mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (-0.06, 0.10, 0.17), "r_arm": (-36, -16, 12), "r_wrist": (-42, 18, 0),
          "r_idx": (0, 20, -14), "r_fin": (0, 22, -14),
          "l_arm.pos": (-0.06, -0.10, 0.17), "l_arm": (36, -16, -12), "l_wrist": (42, 18, 0),
          "l_idx": (0, 20, 14), "l_fin": (0, 22, 14),
      })),
      (0.25, mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (-0.04, 0.11, 0.20), "r_arm": (-44, -8, 14), "r_wrist": (-48, 28, 0),
          "r_idx": (0, 30, -8), "r_fin": (0, 32, -8),
          "l_arm.pos": (-0.04, -0.11, 0.20), "l_arm": (44, -8, -14), "l_wrist": (48, 28, 0),
          "l_idx": (0, 30, 8), "l_fin": (0, 32, 8),
      })),
      (0.65, mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (-0.08, 0.08, 0.04), "r_arm": (-32, 18, 10), "r_wrist": (-36, 32, 0),
          "r_idx": (0, 24, -12), "r_fin": (0, 26, -12),
          "l_arm.pos": (-0.08, -0.08, 0.04), "l_arm": (32, 18, -10), "l_wrist": (36, 32, 0),
          "l_idx": (0, 24, 12), "l_fin": (0, 26, 12),
      })),
      (1.00, mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (-0.11, 0.04, -0.06), "r_arm": (-18, 26, 4), "r_wrist": (-22, 22, 0),
          "l_arm.pos": (-0.11, -0.04, -0.06), "l_arm": (18, 26, -4), "l_wrist": (22, 22, 0),
      })),
  ], 6, loop=False)

  # 11. CLING (8 looping poses): clear hand-over-hand wall climb kept inside player radius!
  cling_poses = []
  for i in range(8):
    ph = 2.0 * math.pi * i / 8.0
    s = math.sin(ph)
    c = math.cos(ph)
    lz = 0.15 + s * 0.095
    rz = 0.15 - s * 0.095
    lx = -0.11 - max(0.0, c) * 0.030
    rx = -0.11 - max(0.0, -c) * 0.030
    cling_poses.append(mp(HIDE_STAFF, OPEN_R, OPEN_L, {
        "r_arm.pos": (rx, 0.11, rz),
        "r_arm": (-26, -24 + s * 14, 14),
        "r_wrist": (-24, -34 + s * 10, 12),
        "r_idx": (0, 24, -12),
        "r_fin": (0, 26, -12),
        "l_arm.pos": (lx, -0.11, lz),
        "l_arm": (26, -24 - s * 14, -14),
        "l_wrist": (24, -34 - s * 10, -12),
        "l_idx": (0, 24, 12),
        "l_fin": (0, 26, 12),
    }))

  # 12. SWIM (8 looping poses): clear breaststroke with both open hands visible above bottom edge!
  swim_poses = sample_keyframes([
      # Glide both open hands forward together ahead of chest
      (0.00, mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (0.11, 0.18, 0.15), "r_arm": (-26, -4, 24), "r_wrist": (-24, 4, 20),
          "l_arm.pos": (0.11, -0.18, 0.15), "l_arm": (26, -4, -24), "l_wrist": (24, 4, -20),
      })),
      # Sweep wide outward pushing water aside
      (0.32, mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (0.05, 0.02, 0.12), "r_arm": (-36, 4, -14), "r_wrist": (-18, 12, -26),
          "l_arm.pos": (0.05, -0.02, 0.12), "l_arm": (36, 4, 14), "l_wrist": (18, 12, 26),
      })),
      # Pull back wide & slightly lower
      (0.58, mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (-0.02, -0.03, 0.05), "r_arm": (-28, 16, -22), "r_wrist": (-14, 18, -18),
          "l_arm.pos": (-0.02, 0.03, 0.05), "l_arm": (28, 16, 22), "l_wrist": (14, 18, 18),
      })),
      # Scoop hands inward beneath chin to glide forward again
      (0.80, mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (0.02, 0.15, 0.08), "r_arm": (-18, 10, 20), "r_wrist": (-16, 6, 18),
          "l_arm.pos": (0.02, -0.15, 0.08), "l_arm": (18, 10, -20), "l_wrist": (16, 6, -18),
      })),
  ], 8, loop=True)

  # 13. SHIELD (hurt from the front): BOTH forearms & open palms thrown up before the face!
  shield_poses = [
      mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (-0.02, 0.14, 0.19), "r_arm": (40, -18, 30), "r_wrist": (22, -26, 26),
          "l_arm.pos": (-0.02, -0.14, 0.17), "l_arm": (-40, -18, -30), "l_wrist": (-22, -26, -26),
      }),
      mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (-0.04, 0.16, 0.22), "r_arm": (46, -22, 34), "r_wrist": (26, -28, 28),
          "l_arm.pos": (-0.04, -0.16, 0.20), "l_arm": (-46, -22, -34), "l_wrist": (-26, -28, -28),
      }),
      mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (-0.01, 0.11, 0.13), "r_arm": (24, -10, 20), "r_wrist": (12, -14, 16),
          "l_arm.pos": (-0.01, -0.11, 0.12), "l_arm": (-24, -10, -20), "l_wrist": (-12, -14, -16),
      }),
      mp(HIDE_STAFF, OPEN_R, OPEN_L, {
          "r_arm.pos": (0.0, 0.03, 0.01), "r_arm": (8, 4, 4),
          "l_arm.pos": (-0.12, -0.02, -0.02), "l_arm": (-8, 16, -4),
      }),
  ]

  # 14. HELD (6 looping poses): both open palms flexed upright shoving hard against what holds one!
  held_poses = []
  for i in range(6):
    ph = 2.0 * math.pi * i / 6.0
    s = math.sin(ph)
    c = math.cos(ph)
    held_poses.append(mp(HIDE_STAFF, OPEN_R, OPEN_L, {
        "r_arm.pos": (0.04 + s * 0.038, 0.11 - s * 0.022, 0.15 + c * 0.020),
        "r_arm": (-10, -16, 16),
        "r_wrist": (-10, -52 - s * 10, 14),
        "l_arm.pos": (0.04 - s * 0.038, -0.11 - s * 0.022, 0.15 - c * 0.020),
        "l_arm": (10, -16, -16),
        "l_wrist": (10, -52 + s * 10, -14),
    }))

  # 15. SET_WALL (12 beats = 4 poses @ 3 ticks): presses the staff head squarely onto a wall!
  set_wall_poses = [
      mp(HIDE_L, {"r_arm.pos": (-0.02, 0.08, 0.06), "r_arm": (10, -6, 16), "r_wrist": (8, -6, 12)}, claws_open(24)),
      mp(HIDE_L, {"r_arm.pos": (0.14, 0.16, 0.07), "r_arm": (18, 12, 24), "r_wrist": (16, 18, 18)}, claws_open(36)),
      mp(HIDE_L, {"r_arm.pos": (0.15, 0.16, 0.06), "r_arm": (18, 14, 24), "r_wrist": (16, 20, 18)}, claws_open(36)),
      mp(HIDE_L, {"r_arm.pos": (0.02, 0.03, 0.01), "r_arm": (2, 2, 4), "r_wrist": (2, 2, 2)}, claws_open(8)),
  ]

  # 16. BARE: the old staff with its three iron claws empty (crystal gone at the end).
  bare_poses = []
  for i in range(4):
    ph = 2.0 * math.pi * i / 4.0
    bare_poses.append(mp(HIDE_L_AND_CRYS, {
        "r_arm.pos": (0.0, 0.0, math.sin(ph) * 0.007),
        "r_wrist": (0, math.sin(ph) * 1.8, 0),
    }, claws_open(6)))

  # 17. BARE_WRITE: empty staff lowered slightly while the fingers draw light from the fingertips.
  bare_write_poses = [
      mp(HIDE_L_AND_CRYS, {
          "r_arm.pos": (0.04, 0.14, 0.095),
          "r_arm": (-8, -10, 18),
          "r_wrist": (-8, 6, 10),
          "r_idx": (0, -12, -52),
          "staff": (6, 12, 8),
      }, claws_open(10)),
  ]

  # 18. FEEL: walking crouched in a tight passage — left hand reaches cleanly out to brush
  # along the left wall while the right hand keeps the staff low!
  feel_poses = sample_keyframes([
      (0.00, mp(OPEN_L, {
          "r_arm.pos": (-0.01, -0.02, -0.04), "r_arm": (0, 8, 0),
          "l_arm.pos": (-0.14, 0.00, -0.06), "l_arm": (10, 18, -6),
      })),
      (0.22, mp(OPEN_L, {
          "r_arm.pos": (-0.01, -0.02, -0.05), "r_arm": (0, 10, 0),
          "l_arm.pos": (-0.06, 0.04, 0.15), "l_arm": (24, -14, 24), "l_wrist": (32, -22, 24),
          "l_idx": (0, 12, 34), "l_fin": (0, 14, 32),
      })),
      (0.68, mp(OPEN_L, {
          "r_arm.pos": (0.00, -0.02, -0.04), "r_arm": (0, 8, 0),
          "l_arm.pos": (-0.12, 0.05, 0.14), "l_arm": (26, -6, 28), "l_wrist": (34, -14, 26),
          "l_idx": (0, 14, 32), "l_fin": (0, 16, 30),
      })),
      (1.00, mp(OPEN_L, {
          "r_arm.pos": (-0.01, -0.02, -0.04), "r_arm": (0, 8, 0),
          "l_arm.pos": (-0.14, 0.00, -0.06), "l_arm": (10, 18, -6),
      })),
  ], 8, loop=False)

  # 19. BARE_FEEL: same crouched wall-feeling gesture when the staff has no crystal.
  bare_feel_poses = [mp(p, HIDE_CRYS, claws_open(6)) for p in feel_poses]

  anims = [
      AnimDef("rest", rest_poses, ticks=14, loop=True),
      AnimDef("walk", walk_poses, ticks=7, loop=True),
      AnimDef("spark", spark_poses, ticks=3, loop=False, events=[1]),
      AnimDef("write", write_poses, ticks=10, loop=True),
      AnimDef("hold", hold_poses, ticks=8, loop=True),
      AnimDef("send", send_poses, ticks=3, loop=False, events=[2]),
      AnimDef("self", self_poses, ticks=3, loop=False, events=[2]),
      AnimDef("set_down", set_down_poses, ticks=3, loop=False, events=[2]),
      AnimDef("hurt", hurt_poses, ticks=4, loop=False),
      AnimDef("asleep", asleep_poses, ticks=8, loop=False),
      AnimDef("climb", climb_poses, ticks=4, loop=False, events=[1]),
      AnimDef("cling", cling_poses, ticks=6, loop=True),
      AnimDef("swim", swim_poses, ticks=6, loop=True),
      AnimDef("shield", shield_poses, ticks=4, loop=False),
      AnimDef("held", held_poses, ticks=5, loop=True),
      AnimDef("set_wall", set_wall_poses, ticks=3, loop=False, events=[1]),
      AnimDef("bare", bare_poses, ticks=14, loop=True),
      AnimDef("bare_write", bare_write_poses, ticks=10, loop=True),
      AnimDef("feel", feel_poses, ticks=8, loop=False),
      AnimDef("bare_feel", bare_feel_poses, ticks=8, loop=False),
  ]

  return Figure(
      name="staff",
      mesh=m,
      skeleton=sk,
      paint_fn=paint,
      anims=anims,
      tags=tags,
      skin_size=128,
      radius=0.35,
      height=0.65,
  )
