"""Software preview renderer for OVERDRIVE 2 .fig inspection sheets and films.

Renders strictly from the packed .fig binary (via load_fig) using the game's 320x240
focal scale (190 px), 4-bit Bayer dithering, Gouraud lighting, specular shine on
TRI_SHINY panels, second-pass translucent TRI_GLASS over interiors, optional visibility
parts, repaintable palette range, and burning lamp lenses + glows + wet-road streaks.
"""

import math
import numpy as np
from PIL import Image, ImageDraw
from .math3d import normalize
from .pack import (
    load_fig, ANIM_LOOP, FIG_PARTS_EXPLICIT,
    LAMP_HEAD, LAMP_FOG, LAMP_ROOF, LAMP_TAIL, LAMP_BRAKE,
    LAMP_BLINK, LAMP_REVERSE, LAMP_BEACON, LAMP_CABIN,
)
from .mesh import TRI_BOTH, TRI_CLEAR, TRI_GLASS, TRI_SHINY

_BAYER4 = (np.array([
    [0, 8, 2, 10],
    [12, 4, 14, 6],
    [3, 11, 1, 9],
    [15, 7, 13, 5],
], dtype=np.float64) + 0.5) / 16.0 - 0.5

# OVERDRIVE 2 dusk/night inspection rig: cool indigo sky, warm sodium lamp above-left,
# apricot/rose horizon rim behind-right.
_NIGHT_AMB = np.array([0.14, 0.16, 0.28], dtype=np.float64)
_NIGHT_L1_DIR = normalize(np.array([0.45, 0.55, 0.70]))
_NIGHT_L1_COL = np.array([1.25, 0.96, 0.62], dtype=np.float64)
_NIGHT_L2_DIR = normalize(np.array([-0.60, -0.55, 0.42]))
_NIGHT_L2_COL = np.array([0.55, 0.68, 1.05], dtype=np.float64)

# Daylight / studio rig for clear shape inspection.
_DAY_AMB = np.array([0.36, 0.39, 0.48], dtype=np.float64)
_DAY_L1_DIR = normalize(np.array([0.55, 0.55, 0.62]))
_DAY_L1_COL = np.array([1.15, 1.05, 0.90], dtype=np.float64)
_DAY_L2_DIR = normalize(np.array([-0.65, -0.50, 0.45]))
_DAY_L2_COL = np.array([0.42, 0.52, 0.72], dtype=np.float64)

FOCAL_320 = 190.0


def _camera_basis(eye, target, up_hint=(0.0, 0.0, 1.0)):
  """Compute camera (right, up, forward) unit vectors looking from eye to target."""
  fwd = normalize(target - eye)
  uh = np.asarray(up_hint, dtype=np.float64)
  if abs(float(np.dot(fwd, normalize(uh)))) > 0.98:
    uh = np.array([1.0, 0.0, 0.0], dtype=np.float64)
  right = normalize(np.cross(fwd, uh))
  up = normalize(np.cross(right, fwd))
  return right, up, fwd


def _dither_4bit(rgb_f):
  """Dither float RGB in [0, 1] with 4x4 Bayer matrix to 16 steps (0..15 -> 0..255)."""
  h, w, _ = rgb_f.shape
  bayer = np.tile(_BAYER4, (h // 4 + 1, w // 4 + 1))[:h, :w, None]
  q = np.clip(np.floor(np.clip(rgb_f, 0.0, 1.0) * 15.0 + 0.5 + bayer), 0, 15).astype(np.uint8)
  return (q * 17).astype(np.uint8)


def default_driving_lamps(fig):
  """Return a bitmask turning on standard night driving lamps (head, tail, cabin, beacon)."""
  mask = 0
  for i, lp in enumerate(fig.get("lamps", [])):
    if lp["kind"] in (LAMP_HEAD, LAMP_FOG, LAMP_TAIL, LAMP_CABIN, LAMP_BEACON):
      mask |= (1 << i)
  return mask


def all_lamps_mask(fig):
  """Return a bitmask with every lamp on."""
  return (1 << fig.get("nlamp", 0)) - 1


def _effective_palette(fig, paint):
  """Return (256, 3) float palette with FigureDraw.paint applied to [paint_first..+paint_count)."""
  pal = fig["pal_rgb"].copy()
  if paint is None or paint < 0:
    return pal
  p0 = fig.get("paint_first", 0)
  pc = fig.get("paint_count", 0)
  if p0 <= 0 or pc <= 0:
    return pal
  pr = (paint & 15) / 15.0
  pg = ((paint >> 4) & 15) / 15.0
  pb = ((paint >> 8) & 15) / 15.0
  pcol = np.array([pr, pg, pb], dtype=np.float64)
  sl = pal[p0 : p0 + pc]
  val = np.max(sl, axis=1, keepdims=True)
  pal[p0 : p0 + pc] = val * pcol[None, :]
  return pal


def _effective_parts(fig, parts):
  """Resolve optional visibility part mask using the FIG_PARTS_EXPLICIT contract."""
  default_p = fig.get("default_parts", 0)
  if parts is None:
    return default_p
  if parts & FIG_PARTS_EXPLICIT:
    return parts & 0x7FFFFFFF
  return default_p | parts


def _draw_wet_road_bg(color_buf, z_buf, eye, right, up, fwd, focal, night=True):
  """Fill a horizon gradient and dark wet road plane at z = 0 into the buffer."""
  h, w, _ = color_buf.shape
  xs = (np.arange(w, dtype=np.float64) + 0.5 - w * 0.5) / focal
  ys = (h * 0.5 - (np.arange(h, dtype=np.float64) + 0.5)) / focal
  gx, gy = np.meshgrid(xs, ys)
  dirs = (
      gx[..., None] * right[None, None, :]
      + gy[..., None] * up[None, None, :]
      + fwd[None, None, :]
  )
  dz = dirs[..., 2]

  # Sky gradient above horizon.
  sky_t = np.clip(dz * 2.4, 0.0, 1.0)
  if night:
    hor = np.array([0.14, 0.10, 0.22])
    zen = np.array([0.03, 0.04, 0.09])
  else:
    hor = np.array([0.52, 0.36, 0.34])
    zen = np.array([0.14, 0.18, 0.34])
  sky = hor[None, None, :] * (1.0 - sky_t[..., None]) + zen[None, None, :] * sky_t[..., None]
  color_buf[:] = sky

  # Ground plane z = 0 intersection.
  if eye[2] > 0.02:
    hit = dz < -1e-4
    t = np.where(hit, -eye[2] / np.where(hit, dz, -1.0), 1e9)
    px = eye[0] + t * dirs[..., 0]
    py = eye[1] + t * dirs[..., 1]
    # Wet asphalt base with subtle dashed lane lines at y = +/- 2.0 m.
    fade = np.exp(-np.clip(t, 0.0, 250.0) / 85.0)
    road_c = np.array([0.06, 0.07, 0.11]) if night else np.array([0.16, 0.16, 0.21])
    stripe = (np.abs(np.abs(py) - 2.0) < 0.09) & ((np.floor(px / 3.0).astype(np.int32) & 1) == 0)
    col = road_c[None, None, :] + stripe[..., None] * (0.16 if night else 0.25)
    col = col * fade[..., None] + hor[None, None, :] * (1.0 - fade[..., None])
    # Depth along camera forward axis (dir already has fwd-component = 1.0).
    color_buf[hit] = col[hit]
    # Keep ground behind figure slightly (small epsilon so wheels sit cleanly).
    z_buf[hit] = t[hit] + 0.04


def _add_lamp_glows(color_buf, z_buf, fig, frame_i, eye, right, up, fwd, focal,
                    lamps_mask, wet_ground=True, dark_only=False):
  """Composite additive glows and wet-road reflection streaks for burning FigLamp entries."""
  lamps = fig.get("lamps", [])
  if not lamps or lamps_mask == 0:
    return
  h, w, _ = color_buf.shape
  tags = fig["tags"][frame_i]

  for i, lp in enumerate(lamps):
    if not (lamps_mask & (1 << i)):
      continue
    pos = tags[i, :3]
    ldir = tags[i, 3:]
    rel = pos - eye
    cz = float(np.dot(rel, fwd))
    if cz <= 0.1:
      continue
    # Slight directional falloff: a rear lamp seen from straight ahead is dimmer unless beacon/cabin.
    view_dir = -rel / max(float(np.linalg.norm(rel)), 1e-6)
    facing = float(np.dot(ldir, view_dir))
    if lp["kind"] in (LAMP_BEACON, LAMP_CABIN):
      dir_gain = 1.0
    else:
      if facing < -0.15:
        continue
      dir_gain = np.clip((facing + 0.25) / 0.85, 0.25, 1.0)

    sx = w * 0.5 + float(np.dot(rel, right)) * focal / cz
    sy = h * 0.5 - float(np.dot(rel, up)) * focal / cz
    ix, iy = int(round(sx)), int(round(sy))
    # Depth check at lamp center (allow small forward offset so lens doesn't occlude its own glow).
    if 0 <= ix < w and 0 <= iy < h:
      if not dark_only and z_buf[iy, ix] < cz - 0.35:
        continue

    rad_px = max(0.85 if dark_only else 1.8, lp["size_m"] * focal / cz)
    col = lp["rgb"] * dir_gain * (1.25 if dark_only else 0.92)

    r_box = int(math.ceil(rad_px * 2.2))
    x0 = max(0, ix - r_box)
    x1 = min(w - 1, ix + r_box)
    y0 = max(0, iy - r_box)
    y1 = min(h - 1, iy + r_box)
    if x1 >= x0 and y1 >= y0:
      px = np.arange(x0, x1 + 1, dtype=np.float64) + 0.5 - sx
      py = np.arange(y0, y1 + 1, dtype=np.float64) + 0.5 - sy
      gx, gy = np.meshgrid(px, py)
      d2 = (gx * gx + gy * gy) / max(rad_px * rad_px, 0.5)
      fall = np.exp(-d2 * 1.65) + 0.55 * np.exp(-d2 * 8.0)
      color_buf[y0 : y1 + 1, x0 : x1 + 1] += fall[..., None] * col[None, None, :]

    # Wet-road vertical reflection streak below the lamp down toward the viewer.
    if wet_ground and lp["mirrors"] and pos[2] > 0.05:
      # Project reflection start on road directly beneath the lamp (x, y, 0).
      g_rel = np.array([pos[0], pos[1], 0.0]) - eye
      gz = float(np.dot(g_rel, fwd))
      if gz > 0.2:
        gsx = w * 0.5 + float(np.dot(g_rel, right)) * focal / gz
        gsy = h * 0.5 - float(np.dot(g_rel, up)) * focal / gz
        streak_len = max(4.0, min(h * 0.42, (1.4 * pos[2] + 0.6) * focal / gz))
        sw = max(1.2, rad_px * 0.65)
        sx0 = max(0, int(math.floor(gsx - sw * 2)))
        sx1 = min(w - 1, int(math.ceil(gsx + sw * 2)))
        sy0 = max(0, int(math.floor(gsy)))
        sy1 = min(h - 1, int(math.ceil(gsy + streak_len)))
        if sx1 >= sx0 and sy1 >= sy0:
          px = np.arange(sx0, sx1 + 1, dtype=np.float64) + 0.5 - gsx
          py = np.arange(sy0, sy1 + 1, dtype=np.float64) + 0.5 - gsy
          gx, gy = np.meshgrid(px, py)
          tx = np.exp(-(gx * gx) / max(sw * sw * 0.8, 0.5))
          ty = np.clip(1.0 - gy / max(streak_len, 1.0), 0.0, 1.0) ** 1.4
          # Break up streak with fine asphalt grain.
          grain = 0.65 + 0.35 * np.sin((sy0 + gy) * 1.9 + (sx0 + gx) * 0.7)
          color_buf[sy0 : sy1 + 1, sx0 : sx1 + 1] += (tx * ty * grain)[..., None] * col[None, None, :] * 0.32


def render_pose(fig, frame_i, width, height, eye, target, focal=FOCAL_320,
                up_hint=(0.0, 0.0, 1.0), bg=(10, 10, 18), silhouette=False,
                dither=True, paint=None, parts=None, lamps=None, shine=180,
                night=True, wet_ground=False, dark_only=False):
  """Rasterize one pose of a loaded OVERDRIVE 2 .fig into an (H, W, 3) uint8 image."""
  verts = fig["frames"][frame_i]
  normals = fig["normals"][frame_i]
  tris = fig["tris"]
  flags = fig["tri_flags"]
  uvs = fig["tri_uvs"]
  tri_parts = fig["tri_parts"]
  tri_lamps = fig["tri_lamps"]
  skin = fig["skin_idx"]
  pal_rgb = _effective_palette(fig, paint)
  pal_shine = fig["pal_shine"]
  tex_s = fig["skin_size"]

  part_mask = _effective_parts(fig, parts)
  if lamps is None:
    lamps_mask = default_driving_lamps(fig)
  else:
    lamps_mask = int(lamps)

  eye_v = np.asarray(eye, dtype=np.float64)
  target_v = np.asarray(target, dtype=np.float64)
  right, up, fwd = _camera_basis(eye_v, target_v, up_hint=up_hint)

  rel = verts - eye_v[None, :]
  cx = rel @ right
  cy = rel @ up
  cz = rel @ fwd

  inv_z = np.where(cz > 0.05, 1.0 / np.maximum(cz, 0.05), 0.0)
  sx = width * 0.5 + cx * focal * inv_z
  sy = height * 0.5 - cy * focal * inv_z

  if dark_only:
    color_buf = np.full((height, width, 3), np.array([0.012, 0.015, 0.032]), dtype=np.float64)
    z_buf = np.full((height, width), 1e9, dtype=np.float64)
    if wet_ground:
      _draw_wet_road_bg(color_buf, z_buf, eye_v, right, up, fwd, focal, night=True)
      color_buf *= 0.25
  else:
    bg_f = np.array(bg, dtype=np.float64) / 255.0
    color_buf = np.broadcast_to(bg_f, (height, width, 3)).copy()
    z_buf = np.full((height, width), 1e9, dtype=np.float64)
    if wet_ground and not silhouette:
      _draw_wet_road_bg(color_buf, z_buf, eye_v, right, up, fwd, focal, night=night)

  # Per-vertex diffuse light and specular highlight for TRI_SHINY.
  if not silhouette:
    amb = _NIGHT_AMB if night else _DAY_AMB
    l1_d, l1_c = (_NIGHT_L1_DIR, _NIGHT_L1_COL) if night else (_DAY_L1_DIR, _DAY_L1_COL)
    l2_d, l2_c = (_NIGHT_L2_DIR, _NIGHT_L2_COL) if night else (_DAY_L2_DIR, _DAY_L2_COL)
    if dark_only:
      vlight = np.full((len(verts), 3), 0.04, dtype=np.float64)
      vspec = np.zeros((len(verts), 3), dtype=np.float64)
    else:
      d1 = np.clip(normals @ l1_d, 0.0, 1.0)
      d2 = np.clip(normals @ l2_d, 0.0, 1.0)
      w1 = 0.28 * np.clip(normals @ l1_d + 0.32, 0.0, 1.0) + 0.72 * d1
      vlight = amb[None, :] + w1[:, None] * l1_c[None, :] + d2[:, None] * l2_c[None, :]
      vlight = np.clip(vlight, 0.0, 31.0 / 16.0)

      # Specular paint shine along normals (sky/horizon band + overhead sodium lamp).
      vdir = normalize(-rel)
      h1 = normalize(l1_d[None, :] + vdir)
      h2 = normalize(l2_d[None, :] + vdir)
      s1 = np.clip(np.sum(normals * h1, axis=-1), 0.0, 1.0) ** 18.0
      s2 = np.clip(np.sum(normals * h2, axis=-1), 0.0, 1.0) ** 14.0
      # Horizon reflection ribbon along waistline normals near horizontal/slightly upward.
      refl = 2.0 * np.sum(normals * vdir, axis=-1, keepdims=True) * normals - vdir
      hor_band = np.exp(-((refl[:, 2] - 0.18) * 6.5) ** 2) * 0.35
      sh_k = float(shine) / 256.0
      vspec = sh_k * (
          s1[:, None] * l1_c[None, :] * 0.85
          + s2[:, None] * l2_c[None, :] * 0.55
          + hor_band[:, None] * np.array([0.85, 0.68, 0.55])[None, :]
      )

  a_i = tris[:, 0]
  b_i = tris[:, 1]
  c_i = tris[:, 2]

  z_a, z_b, z_c = cz[a_i], cz[b_i], cz[c_i]
  vis = (z_a > 0.08) & (z_b > 0.08) & (z_c > 0.08)

  # Optional visibility parts filter (part 0 always shown; part p shown if bit (p-1) set).
  vis &= (tri_parts == 0) | (((part_mask >> np.maximum(tri_parts.astype(np.int32) - 1, 0)) & 1) != 0)

  x_a, y_a = sx[a_i], sy[a_i]
  x_b, y_b = sx[b_i], sy[b_i]
  x_c, y_c = sx[c_i], sy[c_i]

  area2 = (x_b - x_a) * (y_c - y_a) - (y_b - y_a) * (x_c - x_a)
  both = (flags & TRI_BOTH) != 0
  vis &= (area2 > 1e-4) | (both & (np.abs(area2) > 1e-4))

  is_glass = (flags & TRI_GLASS) != 0
  opaque_ids = np.where(vis & (~is_glass))[0]
  glass_ids = np.where(vis & is_glass)[0]

  def raster_pass(tri_list, glass_pass=False):
    for ti in tri_list:
      xa, ya, za = x_a[ti], y_a[ti], z_a[ti]
      xb, yb, zb = x_b[ti], y_b[ti], z_b[ti]
      xc, yc, zc = x_c[ti], y_c[ti], z_c[ti]
      ar = area2[ti]

      min_x = max(0, int(math.floor(min(xa, xb, xc))))
      max_x = min(width - 1, int(math.ceil(max(xa, xb, xc))))
      min_y = max(0, int(math.floor(min(ya, yb, yc))))
      max_y = min(height - 1, int(math.ceil(max(ya, yb, yc))))
      if max_x < min_x or max_y < min_y:
        continue

      px = np.arange(min_x, max_x + 1, dtype=np.float64) + 0.5
      py = np.arange(min_y, max_y + 1, dtype=np.float64) + 0.5
      gx, gy = np.meshgrid(px, py)

      inv_ar = 1.0 / ar
      w0 = ((xb - gx) * (yc - gy) - (yb - gy) * (xc - gx)) * inv_ar
      w1 = ((xc - gx) * (ya - gy) - (yc - gy) * (xa - gx)) * inv_ar
      w2 = 1.0 - w0 - w1

      inside = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
      if not np.any(inside):
        continue

      iz_a, iz_b, iz_c = 1.0 / za, 1.0 / zb, 1.0 / zc
      iz = w0 * iz_a + w1 * iz_b + w2 * iz_c
      depth = 1.0 / np.maximum(iz, 1e-9)

      z_slice = z_buf[min_y : max_y + 1, min_x : max_x + 1]
      hit = inside & (depth < z_slice)
      if not np.any(hit):
        continue

      pw0 = (w0[hit] * iz_a) * depth[hit]
      pw1 = (w1[hit] * iz_b) * depth[hit]
      pw2 = (w2[hit] * iz_c) * depth[hit]

      clear = (flags[ti] & TRI_CLEAR) != 0
      if silhouette and not clear:
        yy, xx = np.where(hit)
        if not glass_pass:
          z_buf[min_y + yy, min_x + xx] = depth[hit]
        color_buf[min_y + yy, min_x + xx] = np.array([0.04, 0.04, 0.06])
        continue

      u = pw0 * uvs[ti, 0, 0] + pw1 * uvs[ti, 1, 0] + pw2 * uvs[ti, 2, 0]
      v = pw0 * uvs[ti, 0, 1] + pw1 * uvs[ti, 1, 1] + pw2 * uvs[ti, 2, 1]
      ui = np.clip(np.rint(u).astype(np.int32), 0, tex_s - 1)
      vi = np.clip(np.rint(v).astype(np.int32), 0, tex_s - 1)
      idx = skin[vi, ui]

      yy, xx = np.where(hit)
      if clear:
        keep = idx != 0
        if not np.any(keep):
          continue
        yy, xx, idx = yy[keep], xx[keep], idx[keep]
        pw0, pw1, pw2 = pw0[keep], pw1[keep], pw2[keep]
        d_kept = depth[hit][keep]
      else:
        d_kept = depth[hit]

      if not glass_pass:
        z_buf[min_y + yy, min_x + xx] = d_kept

      if silhouette:
        color_buf[min_y + yy, min_x + xx] = np.array([0.04, 0.04, 0.06])
        continue

      lp_id = int(tri_lamps[ti])
      lamp_on = lp_id > 0 and bool(lamps_mask & (1 << (lp_id - 1)))

      if lamp_on:
        lit = np.full((len(idx), 3), 1.9, dtype=np.float64)
        spec = np.zeros((len(idx), 3), dtype=np.float64)
      else:
        la, lb, lc = vlight[a_i[ti]], vlight[b_i[ti]], vlight[c_i[ti]]
        lit = pw0[:, None] * la + pw1[:, None] * lb + pw2[:, None] * lc
        if (flags[ti] & (TRI_SHINY | TRI_GLASS)) and not dark_only:
          sa, sb, sc = vspec[a_i[ti]], vspec[b_i[ti]], vspec[c_i[ti]]
          spec = pw0[:, None] * sa + pw1[:, None] * sb + pw2[:, None] * sc
        else:
          spec = 0.0

      sh = pal_shine[idx][:, None]
      eff_light = np.maximum(lit, sh)
      tex_c = pal_rgb[idx]
      shaded = np.clip(tex_c * eff_light + spec, 0.0, 1.0)

      if glass_pass:
        # Blend 40% glass tint/reflection over 60% background so interiors stay readable.
        dst = color_buf[min_y + yy, min_x + xx]
        color_buf[min_y + yy, min_x + xx] = np.clip(dst * 0.62 + shaded * 0.42 + spec * 0.55, 0.0, 1.0)
      else:
        color_buf[min_y + yy, min_x + xx] = shaded

  raster_pass(opaque_ids, glass_pass=False)
  if len(glass_ids) > 0:
    raster_pass(glass_ids, glass_pass=True)

  if not silhouette:
    _add_lamp_glows(color_buf, z_buf, fig, frame_i, eye_v, right, up, fwd, focal,
                    lamps_mask, wet_ground=wet_ground, dark_only=dark_only)

  if silhouette or not dither:
    return np.clip(np.rint(color_buf * 255.0), 0, 255).astype(np.uint8)
  return _dither_4bit(color_buf)


def _draw_tags_overlay(img, fig, frame_i, eye, target, focal, up_hint=(0.0, 0.0, 1.0), scale=1):
  """Draw colored dots and direction ticks for tags onto a PIL Image."""
  if len(fig["tag_names"]) == 0:
    return
  w, h = img.size
  rw, rh = w // scale, h // scale
  right, up, fwd = _camera_basis(np.asarray(eye, dtype=np.float64),
                                 np.asarray(target, dtype=np.float64), up_hint=up_hint)
  draw = ImageDraw.Draw(img)
  for ti, name in enumerate(fig["tag_names"]):
    t = fig["tags"][frame_i, ti]
    p, d = t[:3], t[3:]
    if name.startswith("head") or name.startswith("fog") or name.startswith("roof"):
      col = (255, 250, 170)
    elif name.startswith("tail") or name.startswith("brake"):
      col = (255, 70, 70)
    elif name.startswith("blink"):
      col = (255, 175, 40)
    elif name.startswith("wheel"):
      col = (100, 220, 255)
    elif name.startswith("exhaust"):
      col = (180, 140, 255)
    elif name.startswith("beacon"):
      col = (80, 160, 255)
    else:
      col = (120, 255, 140)

    def proj(pt):
      r = pt - np.asarray(eye, dtype=np.float64)
      z = float(np.dot(r, fwd))
      if z <= 0.05:
        return None
      x = rw * 0.5 + float(np.dot(r, right)) * focal / z
      y = rh * 0.5 - float(np.dot(r, up)) * focal / z
      return (x * scale, y * scale)

    p0 = proj(p)
    p1 = proj(p + d * 0.28)
    if p0 is not None:
      draw.ellipse((p0[0] - 2, p0[1] - 2, p0[0] + 2, p0[1] + 2), fill=col, outline=(0, 0, 0))
      if p1 is not None:
        draw.line((p0[0], p0[1], p1[0], p1[1]), fill=col, width=1)


def _render_skin_inset(fig, size=180):
  """Render the figure's packed skin atlas as an RGB PIL Image."""
  skin = fig["skin_idx"]
  pal_rgb = fig["pal_rgb"]
  pal_sh = fig["pal_shine"]
  rgb = pal_rgb[skin]
  boost = np.where(pal_sh[skin] > 0.5, 1.22, 1.0)[..., None]
  arr = np.clip(np.rint(rgb * boost * 255.0), 0, 255).astype(np.uint8)
  arr[skin == 0] = (28, 16, 34)
  return Image.fromarray(arr, mode="RGB").resize((size, size), Image.NEAREST)


def render_sheet(fig_path, out_png, show_all_parts=False):
  """Generate an OVERDRIVE 2 contact sheet strictly from a packed .fig file.

  Includes:
  - 320x240 chase view from behind at 7 m (wet night road, burning lamps)
  - Side profile with tags, front 3/4 (glass/interior check), rear 3/4 (paint shine)
  - 40 m night view (actual 320x240 pixel scale, zoomed 2x)
  - 200 m in the dark with only its lamps (actual 320x240 + 4x lamp crop)
  - Skin atlas, alternate paint swatches, optional parts check, and all poses/animations
  """
  fig = load_fig(fig_path)
  frames = fig["frames"]
  anims = fig["anims"]
  v0 = frames[0]
  all_min = frames.min(axis=(0, 1))
  all_max = frames.max(axis=(0, 1))
  mid = np.array([
      0.5 * (float(v0[:, 0].min()) + float(v0[:, 0].max())),
      0.5 * (float(v0[:, 1].min()) + float(v0[:, 1].max())),
      0.5 * (float(all_min[2]) + float(all_max[2])),
  ], dtype=np.float64)
  extent = max(float(np.linalg.norm(all_max - all_min)), 1.0)
  is_vehicle = (fig["nlamp"] > 0) or (extent > 2.2)

  # 1) Main 320x240 behind at 7 m (scaled 1.5x -> 480x360, or 320x240 native).
  # Brief: "320 x 240, from behind at 7 m, from the side, at 40 m, at 200 m with only its lamps"
  chase_dist = max(7.0, extent * 1.45) if is_vehicle else max(3.5, extent * 1.8)
  chase_eye = np.array([-chase_dist, 0.0, max(1.9, mid[2] + 1.25)])
  chase_tgt = np.array([0.0, 0.0, max(0.55, mid[2] * 0.85)])
  lamps_drv = default_driving_lamps(fig)

  chase_arr = render_pose(
      fig, 0, 320, 240, chase_eye, chase_tgt, focal=FOCAL_320,
      lamps=lamps_drv, night=True, wet_ground=True, shine=200
  )
  chase_im = Image.fromarray(chase_arr, mode="RGB")

  # 2) Inspection hero views (160x120 native scaled 2x -> 320x240).
  hero_dist = max(5.2, extent * 1.22) if is_vehicle else max(2.2, extent * 1.35)
  hero_rw, hero_rh = 160, 120
  hero_focal = FOCAL_320 * 0.72
  views = [
      ("side (+y) + tags", mid + np.array([0.0, hero_dist, 0.08 * hero_dist]), True, False, False),
      ("front 3/4 (-y right/glass)", mid + normalize(np.array([0.78, -0.56, 0.26])) * hero_dist, False, False, True),
      ("rear 3/4 (+y left/night)", mid + normalize(np.array([-0.78, 0.56, 0.28])) * hero_dist, False, True, True),
  ]
  hero_imgs = []
  for label, eye, draw_tags, is_night, wet in views:
    arr = render_pose(
        fig, 0, hero_rw, hero_rh, eye, mid, focal=hero_focal,
        lamps=lamps_drv, night=is_night, wet_ground=wet, shine=210
    )
    im = Image.fromarray(arr, mode="RGB").resize((hero_rw * 2, hero_rh * 2), Image.NEAREST)
    if draw_tags:
      _draw_tags_overlay(im, fig, 0, eye, mid, hero_focal, scale=2)
    hero_imgs.append((label, im))

  # 3) Distance views at true 320x240 focal length: 40 m & 200 m dark lamps.
  d40_eye = np.array([-40.0, 3.2, 2.4])
  d40_arr = render_pose(
      fig, 0, 160, 120, d40_eye, mid, focal=FOCAL_320,
      lamps=lamps_drv, night=True, wet_ground=True, shine=180
  )
  d40_im = Image.fromarray(d40_arr, mode="RGB").resize((320, 240), Image.NEAREST)

  # 200 m dark lamps (true 320x240 crop centered on vehicle, plus 60 m dark lamps for detail).
  d200_eye = np.array([-200.0, 0.0, 1.8])
  d200_arr = render_pose(
      fig, 0, 80, 60, d200_eye, mid, focal=FOCAL_320,
      lamps=lamps_drv, night=True, wet_ground=True, dark_only=True
  )
  d200_im = Image.fromarray(d200_arr, mode="RGB").resize((320, 240), Image.NEAREST)

  d60_eye = np.array([-60.0, 0.0, 1.8])
  d60_arr = render_pose(
      fig, 0, 160, 120, d60_eye, mid, focal=FOCAL_320,
      lamps=lamps_drv, night=True, wet_ground=True, dark_only=True
  )
  d60_im = Image.fromarray(d60_arr, mode="RGB").resize((320, 240), Image.NEAREST)

  skin_im = _render_skin_inset(fig, size=240)

  # 4) Paint swaps & optional parts row (if paintable or has optional parts).
  extra_tiles = []
  if fig.get("paint_count", 0) > 0:
    swatches = [
        ("paint: cobalt", 0x0E73),
        ("paint: ochre", 0x02AE),
        ("paint: moss", 0x0493),
    ]
    sw_eye = mid + normalize(np.array([-0.74, 0.62, 0.28])) * hero_dist
    for lbl, pcol in swatches:
      arr = render_pose(
          fig, 0, 110, 82, sw_eye, mid, focal=FOCAL_320 * 0.50,
          paint=pcol, lamps=lamps_drv, night=False, wet_ground=False, shine=200
      )
      extra_tiles.append((lbl, Image.fromarray(arr, mode="RGB").resize((220, 164), Image.NEAREST)))

  # If figure has optional hidden parts, render a tile with all optional parts enabled.
  max_part = int(fig["tri_parts"].max()) if len(fig["tri_parts"]) > 0 else 0
  if max_part > 0:
    all_parts_mask = ((1 << max_part) - 1)
    up_eye = mid + normalize(np.array([-0.72, 0.64, 0.30])) * (hero_dist * 1.08)
    arr_up = render_pose(
        fig, 0, 110, 82, up_eye, mid, focal=FOCAL_320 * 0.50,
        parts=all_parts_mask, lamps=all_lamps_mask(fig),
        night=True, wet_ground=True, shine=220
    )
    extra_tiles.append(("all parts + lamps", Image.fromarray(arr_up, mode="RGB").resize((220, 164), Image.NEAREST)))

    up_front = mid + normalize(np.array([0.74, 0.60, 0.28])) * (hero_dist * 1.08)
    arr_upf = render_pose(
        fig, 0, 110, 82, up_front, mid, focal=FOCAL_320 * 0.50,
        parts=all_parts_mask, lamps=all_lamps_mask(fig),
        night=True, wet_ground=True, shine=220
    )
    extra_tiles.append(("all parts front", Image.fromarray(arr_upf, mode="RGB").resize((220, 164), Image.NEAREST)))

  # 5) Poses / animations grid (up to 8 tiles per row).
  pose_tiles = []
  p_eye = mid + normalize(np.array([-0.76, 0.58, 0.26])) * (hero_dist * 1.05)
  for am in anims:
    cnt = am["count"]
    if cnt <= 4:
      sample_i = list(range(cnt))
    else:
      sample_i = [0, cnt // 3, (2 * cnt) // 3, cnt - 1]
    for li in sample_i:
      fi = am["frame"] + li
      # Light brake/reverse/blinkers in corresponding poses for clear inspection.
      lm = lamps_drv
      an = am["name"]
      for idx, lp in enumerate(fig["lamps"]):
        if an == "brake" and lp["kind"] == LAMP_BRAKE:
          lm |= (1 << idx)
        elif an == "drift_l" and lp["tag"].endswith("l") and lp["kind"] == LAMP_BLINK:
          lm |= (1 << idx)
        elif an == "drift_r" and lp["tag"].endswith("r") and lp["kind"] == LAMP_BLINK:
          lm |= (1 << idx)
      pm = None
      if ("wing" in an or "driven" in an) and max_part > 0:
        pm = (1 << max_part) - 1
      arr = render_pose(
          fig, fi, 96, 72, p_eye, mid, focal=FOCAL_320 * 0.44,
          parts=pm, lamps=lm, night=False, wet_ground=False, shine=180
      )
      lbl = f"{am['name']}" if cnt == 1 else f"{am['name']}[{li}]"
      pose_tiles.append((lbl, Image.fromarray(arr, mode="RGB").resize((192, 144), Image.NEAREST)))

  # Compose sheet layout.
  pad = 10
  hdr_h = 46
  lbl_h = 18
  row1_items = [("behind 7m (320x240 native)", chase_im)] + hero_imgs
  row2_items = [
      ("40m night (2x px)", d40_im),
      ("60m dark lamps (2x px)", d60_im),
      ("200m dark lamps (4x px)", d200_im),
      (f"skin {fig['skin_size']}x{fig['skin_size']}", skin_im),
  ]

  row1_w = sum(im.width for _, im in row1_items) + pad * (len(row1_items) + 1)
  row2_w = sum(im.width for _, im in row2_items) + pad * (len(row2_items) + 1)
  extra_w = sum(im.width for _, im in extra_tiles) + pad * (len(extra_tiles) + 1) if extra_tiles else 0
  cols_pose = 6
  pose_rows = (len(pose_tiles) + cols_pose - 1) // cols_pose if pose_tiles else 0
  pose_w = cols_pose * (192 + pad) + pad

  sheet_w = max(row1_w, row2_w, extra_w, pose_w, 1280)
  sheet_h = hdr_h + (240 + lbl_h + pad) * 2 + pad
  if extra_tiles:
    sheet_h += 164 + lbl_h + pad
  sheet_h += pose_rows * (144 + lbl_h + pad) + pad

  canvas = Image.new("RGB", (sheet_w, sheet_h), (20, 20, 30))
  draw = ImageDraw.Draw(canvas)

  title = (
      f"OVERDRIVE 2 FIGURE: {fig_path.split('/')[-1]}  |  "
      f"{fig['nvert']}v {fig['ntri']}t {fig['nframe']}f  |  "
      f"lamps={fig['nlamp']} paint={fig['paint_first']}..+{fig['paint_count']}  |  "
      f"tags={len(fig['tag_names'])}  r={fig['radius']:.2f}m h={fig['height']:.2f}m"
  )
  draw.rectangle((0, 0, sheet_w, hdr_h - 4), fill=(32, 32, 46))
  draw.text((12, 13), title, fill=(240, 236, 215))

  y = hdr_h + pad
  for row in (row1_items, row2_items):
    x = pad
    max_h = 0
    for lbl, im in row:
      canvas.paste(im, (x, y))
      draw.rectangle((x, y, x + im.width - 1, y + im.height - 1), outline=(72, 76, 98))
      draw.text((x + 4, y + im.height + 2), lbl, fill=(215, 218, 235))
      x += im.width + pad
      max_h = max(max_h, im.height)
    y += max_h + lbl_h + pad

  if extra_tiles:
    x = pad
    for lbl, im in extra_tiles:
      canvas.paste(im, (x, y))
      draw.rectangle((x, y, x + im.width - 1, y + im.height - 1), outline=(92, 84, 118))
      draw.text((x + 4, y + im.height + 2), lbl, fill=(235, 218, 175))
      x += im.width + pad
    y += 164 + lbl_h + pad

  for r in range(pose_rows):
    x = pad
    for c in range(cols_pose):
      idx = r * cols_pose + c
      if idx >= len(pose_tiles):
        break
      lbl, im = pose_tiles[idx]
      canvas.paste(im, (x, y))
      draw.rectangle((x, y, x + im.width - 1, y + im.height - 1), outline=(62, 66, 86))
      draw.text((x + 4, y + im.height + 2), lbl, fill=(195, 200, 220))
      x += im.width + pad
    y += 144 + lbl_h + pad

  canvas.save(out_png)


def render_comparison_sheet(fig_paths, labels, out_png):
  """Render a side-by-side comparison sheet for concept sketches (behind, side, front 3/4, dark lamps)."""
  figs = [load_fig(p) for p in fig_paths]
  n = len(figs)
  col_w = 320
  row_h = 240
  pad = 12
  hdr_h = 44
  lbl_h = 20

  rows = [
      "behind at 7m (320x240 chase)",
      "side profile",
      "front 3/4 (headlamps & glass)",
      "tail lamps in the dark (45m / 180m)",
  ]
  sheet_w = pad + n * (col_w + pad)
  sheet_h = hdr_h + len(rows) * (row_h + lbl_h + pad) + pad
  canvas = Image.new("RGB", (sheet_w, sheet_h), (18, 18, 26))
  draw = ImageDraw.Draw(canvas)
  draw.rectangle((0, 0, sheet_w, hdr_h - 4), fill=(30, 32, 46))
  draw.text((12, 13), "OVERDRIVE 2 — SEVEN CONCEPT COMPARISON", fill=(245, 236, 200))

  for ci, (fig, lbl) in enumerate(zip(figs, labels)):
    x = pad + ci * (col_w + pad)
    v0 = fig["frames"][0]
    mid = np.array([
        0.5 * (float(v0[:, 0].min()) + float(v0[:, 0].max())),
        0.5 * (float(v0[:, 1].min()) + float(v0[:, 1].max())),
        0.5 * (float(v0[:, 2].min()) + float(v0[:, 2].max())),
    ], dtype=np.float64)
    lamps_drv = default_driving_lamps(fig)

    # Row 0: behind 7m native 320x240.
    im0 = Image.fromarray(render_pose(
        fig, 0, 320, 240, np.array([-7.0, 0.0, 2.05]), np.array([0.0, 0.0, 0.62]),
        focal=FOCAL_320, lamps=lamps_drv, night=True, wet_ground=True, shine=220
    ), mode="RGB")

    # Row 1: side profile.
    im1 = Image.fromarray(render_pose(
        fig, 0, 160, 120, mid + np.array([0.0, 5.6, 0.35]), mid,
        focal=FOCAL_320 * 0.72, lamps=lamps_drv, night=False, wet_ground=False, shine=190
    ), mode="RGB").resize((320, 240), Image.NEAREST)

    # Row 2: front 3/4.
    im2 = Image.fromarray(render_pose(
        fig, 0, 160, 120, mid + normalize(np.array([0.78, 0.56, 0.25])) * 5.4, mid,
        focal=FOCAL_320 * 0.72, lamps=lamps_drv, night=False, wet_ground=True, shine=220
    ), mode="RGB").resize((320, 240), Image.NEAREST)

    # Row 3: split dark lamps (top half 45m, bottom half 180m 4x zoom).
    im3_top = Image.fromarray(render_pose(
        fig, 0, 160, 60, np.array([-45.0, 0.0, 1.6]), mid,
        focal=FOCAL_320, lamps=lamps_drv, night=True, wet_ground=True, dark_only=True
    ), mode="RGB").resize((320, 120), Image.NEAREST)
    im3_bot = Image.fromarray(render_pose(
        fig, 0, 80, 30, np.array([-180.0, 0.0, 1.6]), mid,
        focal=FOCAL_320, lamps=lamps_drv, night=True, wet_ground=True, dark_only=True
    ), mode="RGB").resize((320, 120), Image.NEAREST)
    im3 = Image.new("RGB", (320, 240), (0, 0, 0))
    im3.paste(im3_top, (0, 0))
    im3.paste(im3_bot, (0, 120))

    col_imgs = [im0, im1, im2, im3]
    for ri, im in enumerate(col_imgs):
      y = hdr_h + pad + ri * (row_h + lbl_h + pad)
      canvas.paste(im, (x, y))
      draw.rectangle((x, y, x + col_w - 1, y + row_h - 1), outline=(80, 84, 108))
      caption = f"{lbl} ({fig['ntri']}t) — {rows[ri]}" if ri == 0 else rows[ri]
      draw.text((x + 4, y + row_h + 3), caption, fill=(225, 224, 210))

  canvas.save(out_png)


def render_film(fig_path, move_name, out_gif, scale=2):
  """Render a movement at 60 fps with linear pose/normal gliding into an animated GIF."""
  fig = load_fig(fig_path)
  anim = None
  for am in fig["anims"]:
    if am["name"] == move_name:
      anim = am
      break
  if anim is None:
    avail = ", ".join(a["name"] for a in fig["anims"])
    raise ValueError(f"Unknown movement '{move_name}'. Available: {avail}")

  v0 = fig["frames"][anim["frame"]]
  extent = max(float(np.linalg.norm(v0.max(axis=0) - v0.min(axis=0))), 0.8)
  mid = np.array([
      0.5 * (float(v0[:, 0].min()) + float(v0[:, 0].max())),
      0.5 * (float(v0[:, 1].min()) + float(v0[:, 1].max())),
      0.5 * (float(v0[:, 2].min()) + float(v0[:, 2].max())),
  ], dtype=np.float64)
  dist = max(4.8, extent * 1.4)
  eye = mid + normalize(np.array([-0.75, 0.62, 0.25])) * dist

  rw, rh = 160, 120
  cnt = anim["count"]
  ticks = max(1, anim["ticks"])
  loop = (anim["flags"] & ANIM_LOOP) != 0
  total_ticks = cnt * ticks if loop else max(1, (cnt - 1) * ticks + ticks)
  step = 1 if total_ticks <= 90 else 2
  lamps_drv = default_driving_lamps(fig)

  gif_frames = []
  for tk in range(0, total_ticks, step):
    pos = tk / float(ticks)
    i0 = int(math.floor(pos))
    frac = pos - i0
    if loop:
      i0 = i0 % cnt
      i1 = (i0 + 1) % cnt
    else:
      i0 = min(i0, cnt - 1)
      i1 = min(i0 + 1, cnt - 1)
    f0 = anim["frame"] + i0
    f1 = anim["frame"] + i1
    # Temporarily blend frame into a shallow copy of fig for render_pose.
    tmp = dict(fig)
    vp = fig["frames"][f0] * (1.0 - frac) + fig["frames"][f1] * frac
    vn = normalize(fig["normals"][f0] * (1.0 - frac) + fig["normals"][f1] * frac)
    vt = fig["tags"][f0] * (1.0 - frac) + fig["tags"][f1] * frac
    tmp["frames"] = vp[None, ...]
    tmp["normals"] = vn[None, ...]
    tmp["tags"] = vt[None, ...]
    arr = render_pose(tmp, 0, rw, rh, eye, mid, focal=FOCAL_320 * 0.72,
                      lamps=lamps_drv, night=True, wet_ground=True)
    im = Image.fromarray(arr, mode="RGB").resize((rw * scale, rh * scale), Image.NEAREST)
    gif_frames.append(im)

  dur_ms = int(round(1000.0 * step / 60.0))
  gif_frames[0].save(
      out_gif,
      save_all=True,
      append_images=gif_frames[1:],
      duration=dur_ms,
      loop=0,
  )
