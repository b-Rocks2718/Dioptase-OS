"""Software preview renderer for SKYFORGE 2 .fig inspection sheets and films.

Renders strictly from the packed .fig binary (via load_fig) using SKYFORGE 2's 320x240
focal length (208 px), 4-bit Bayer dithering, sunlight + sky-above + ground-bounce-below
hemisphere lighting, specular shine on TRI_SHINY surfaces, translucent TRI_GLASS pass,
optional visibility parts, repaintable palette range, and burning lamps.

Backdrops match the environments figures must read against: pale sunlit sand, clear blue
sky, dark shadow slope, and warm late-afternoon dusk for lamp checks.
"""

import math
import numpy as np
from PIL import Image, ImageDraw
from .math3d import normalize
from .pack import load_fig, ANIM_LOOP, FIG_PARTS_EXPLICIT
from .mesh import TRI_BOTH, TRI_CLEAR, TRI_GLASS, TRI_SHINY

FOCAL_320 = 208.0

_BAYER4 = (np.array([
    [0, 8, 2, 10],
    [12, 4, 14, 6],
    [3, 11, 1, 9],
    [15, 7, 13, 5],
], dtype=np.float64) + 0.5) / 16.0 - 0.5

# SKYFORGE 2 lighting presets: one clear sun, sky hemisphere from above, ground bounce below.
_RIGS = {
    "sand": {
        "sun_dir": normalize(np.array([0.48, 0.44, 0.76])),
        "sun_col": np.array([1.22, 1.12, 0.94]),
        "sky_col": np.array([0.34, 0.48, 0.68]),
        "gnd_col": np.array([0.52, 0.44, 0.30]),
        "bg_top": np.array([0.84, 0.77, 0.61]),
        "bg_bot": np.array([0.92, 0.85, 0.68]),
    },
    "sky": {
        "sun_dir": normalize(np.array([0.48, 0.44, 0.76])),
        "sun_col": np.array([1.24, 1.14, 0.96]),
        "sky_col": np.array([0.36, 0.52, 0.76]),
        "gnd_col": np.array([0.44, 0.40, 0.32]),
        "bg_top": np.array([0.24, 0.48, 0.80]),
        "bg_bot": np.array([0.62, 0.78, 0.92]),
    },
    "slope": {
        "sun_dir": normalize(np.array([0.52, 0.40, 0.75])),
        "sun_col": np.array([1.22, 1.10, 0.90]),
        "sky_col": np.array([0.32, 0.44, 0.62]),
        "gnd_col": np.array([0.24, 0.22, 0.20]),
        "bg_top": np.array([0.22, 0.21, 0.20]),
        "bg_bot": np.array([0.30, 0.27, 0.24]),
    },
    "dusk": {
        "sun_dir": normalize(np.array([-0.68, -0.58, 0.44])),
        "sun_col": np.array([1.28, 0.76, 0.42]),
        "sky_col": np.array([0.22, 0.26, 0.44]),
        "gnd_col": np.array([0.26, 0.18, 0.16]),
        "bg_top": np.array([0.16, 0.19, 0.34]),
        "bg_bot": np.array([0.46, 0.29, 0.24]),
    },
}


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
  """Dither float RGB in [0, 1] with 4x4 Bayer matrix to 12-bit 4-bit channels."""
  h, w, _ = rgb_f.shape
  bayer = np.tile(_BAYER4, (h // 4 + 1, w // 4 + 1))[:h, :w, None]
  q = np.clip(np.floor(np.clip(rgb_f, 0.0, 1.0) * 15.0 + 0.5 + bayer), 0, 15).astype(np.uint8)
  return (q * 17).astype(np.uint8)


def all_lamps_mask(fig):
  """Return a bitmask turning on every lamp declared in `fig`."""
  return (1 << fig.get("nlamp", 0)) - 1


def _effective_palette(fig, paint):
  """Apply optional 0x0BGR `paint` override to [paint_first .. paint_first + paint_count)."""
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
  """Resolve optional visibility part bitmask using FIG_PARTS_EXPLICIT semantics."""
  default_p = fig.get("default_parts", 0)
  if parts is None:
    return default_p
  if parts & FIG_PARTS_EXPLICIT:
    return parts & 0x7FFFFFFF
  return default_p | parts


def _fill_backdrop(color_buf, backdrop):
  """Fill a gentle vertical gradient and subtle sand grain for the chosen SKYFORGE 2 backdrop."""
  h, w, _ = color_buf.shape
  rig = _RIGS[backdrop]
  t = np.linspace(0.0, 1.0, h, dtype=np.float64)[:, None, None]
  grad = rig["bg_top"][None, None, :] * (1.0 - t) + rig["bg_bot"][None, None, :] * t
  if backdrop in ("sand", "slope"):
    # Subtle diagonal terrain bands so figure silhouettes test against textured ground.
    ys, xs = np.mgrid[0:h, 0:w]
    wave = 0.025 * np.sin(xs * 0.09 + ys * 0.14) + 0.015 * np.sin(ys * 0.31 - xs * 0.04)
    grad = np.clip(grad + wave[..., None], 0.0, 1.0)
  color_buf[:] = grad


def _add_lamp_glows(color_buf, z_buf, fig, frame_i, eye, right, up, fwd, focal, lamps_mask):
  """Composite additive glows for burning FigLamp entries."""
  lamps = fig.get("lamps", [])
  if not lamps or lamps_mask == 0:
    return
  h, w, _ = color_buf.shape
  tags = fig["tags"][frame_i]

  for i, lp in enumerate(lamps):
    if not (lamps_mask & (1 << i)):
      continue
    pos = tags[i, :3]
    rel = pos - eye
    cz = float(np.dot(rel, fwd))
    if cz <= 0.1:
      continue
    sx = w * 0.5 + float(np.dot(rel, right)) * focal / cz
    sy = h * 0.5 - float(np.dot(rel, up)) * focal / cz
    ix, iy = int(round(sx)), int(round(sy))
    if 0 <= ix < w and 0 <= iy < h:
      if z_buf[iy, ix] < cz - max(0.4, lp["size_m"] * 0.8):
        continue

    rad_px = max(1.4, lp["size_m"] * focal / cz)
    col = lp["rgb"] * 0.95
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
      fall = np.exp(-d2 * 1.7) + 0.55 * np.exp(-d2 * 7.5)
      color_buf[y0 : y1 + 1, x0 : x1 + 1] += fall[..., None] * col[None, None, :]


def render_pose(fig, frame_i, width, height, eye, target, focal=FOCAL_320,
                up_hint=(0.0, 0.0, 1.0), backdrop="sand", silhouette=False,
                dither=True, paint=None, parts=None, lamps=0, shine=220,
                sun_dir_override=None):
  """Rasterize one pose of a packed SKYFORGE 2 .fig into an (H, W, 3) uint8 image."""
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
  lamps_mask = int(lamps) if lamps is not None else 0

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

  color_buf = np.zeros((height, width, 3), dtype=np.float64)
  z_buf = np.full((height, width), 1e9, dtype=np.float64)
  if silhouette:
    color_buf[:] = np.array([0.92, 0.88, 0.78])
  else:
    _fill_backdrop(color_buf, backdrop)

  if not silhouette:
    rig = _RIGS[backdrop]
    sdir = normalize(sun_dir_override) if sun_dir_override is not None else rig["sun_dir"]
    scol = rig["sun_col"]
    sky_c = rig["sky_col"]
    gnd_c = rig["gnd_col"]

    # Hemisphere ambient (sky from above, ground colour from below) + one directional sun.
    hemi_t = np.clip(normals[:, 2] * 0.5 + 0.5, 0.0, 1.0)[:, None]
    hemi = gnd_c[None, :] * (1.0 - hemi_t) + sky_c[None, :] * hemi_t
    ndotl = np.clip(normals @ sdir, 0.0, 1.0)[:, None]
    vlight = np.clip(hemi + ndotl * scol[None, :], 0.0, 31.0 / 16.0)

    # Specular sun highlight + sky/horizon reflection ribbon for TRI_SHINY metal/glass.
    vdir = normalize(-rel)
    hvec = normalize(sdir[None, :] + vdir)
    spec_sun = np.clip(np.sum(normals * hvec, axis=-1), 0.0, 1.0) ** 16.0
    refl = 2.0 * np.sum(normals * vdir, axis=-1, keepdims=True) * normals - vdir
    sky_band = np.exp(-((refl[:, 2] - 0.25) * 4.5) ** 2) * 0.34
    gnd_band = np.exp(-((refl[:, 2] + 0.25) * 4.5) ** 2) * 0.16
    sh_k = float(shine) / 256.0
    vspec = sh_k * (
        spec_sun[:, None] * scol[None, :] * 0.95
        + sky_band[:, None] * (sky_c[None, :] + 0.35)
        + gnd_band[:, None] * gnd_c[None, :]
    )

  a_i = tris[:, 0]
  b_i = tris[:, 1]
  c_i = tris[:, 2]

  z_a, z_b, z_c = cz[a_i], cz[b_i], cz[c_i]
  vis = (z_a > 0.08) & (z_b > 0.08) & (z_c > 0.08)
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
        color_buf[min_y + yy, min_x + xx] = np.array([0.08, 0.08, 0.10])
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
        color_buf[min_y + yy, min_x + xx] = np.array([0.08, 0.08, 0.10])
        continue

      lp_id = int(tri_lamps[ti])
      lamp_on = lp_id > 0 and bool(lamps_mask & (1 << (lp_id - 1)))

      if lamp_on:
        lit = np.full((len(idx), 3), 1.9, dtype=np.float64)
        spec = np.zeros((len(idx), 3), dtype=np.float64)
      else:
        la, lb, lc = vlight[a_i[ti]], vlight[b_i[ti]], vlight[c_i[ti]]
        lit = pw0[:, None] * la + pw1[:, None] * lb + pw2[:, None] * lc
        if flags[ti] & (TRI_SHINY | TRI_GLASS):
          sa, sb, sc = vspec[a_i[ti]], vspec[b_i[ti]], vspec[c_i[ti]]
          spec = pw0[:, None] * sa + pw1[:, None] * sb + pw2[:, None] * sc
        else:
          spec = 0.0

      sh = pal_shine[idx][:, None]
      eff_light = np.maximum(lit, sh)
      tex_c = pal_rgb[idx]
      shaded = np.clip(tex_c * eff_light + spec, 0.0, 1.0)

      if glass_pass:
        dst = color_buf[min_y + yy, min_x + xx]
        color_buf[min_y + yy, min_x + xx] = np.clip(dst * 0.56 + shaded * 0.44 + spec * 0.45, 0.0, 1.0)
      else:
        color_buf[min_y + yy, min_x + xx] = shaded

  raster_pass(opaque_ids, glass_pass=False)
  if len(glass_ids) > 0:
    raster_pass(glass_ids, glass_pass=True)

  if not silhouette:
    _add_lamp_glows(color_buf, z_buf, fig, frame_i, eye_v, right, up, fwd, focal, lamps_mask)

  if silhouette or not dither:
    return np.clip(np.rint(color_buf * 255.0), 0, 255).astype(np.uint8)
  return _dither_4bit(color_buf)


def _draw_tags_overlay(img, fig, frame_i, eye, target, focal, up_hint=(0.0, 0.0, 1.0), scale=1):
  """Draw coloured markers and direction ticks for tags onto a PIL Image."""
  if len(fig["tag_names"]) == 0:
    return
  w, h = img.size
  rw, rh = w // scale, h // scale
  right, up, fwd = _camera_basis(np.asarray(eye, dtype=np.float64),
                                 np.asarray(target, dtype=np.float64), up_hint=up_hint)
  draw = ImageDraw.Draw(img)
  nlamp = fig.get("nlamp", 0)
  for ti, name in enumerate(fig["tag_names"]):
    t = fig["tags"][frame_i, ti]
    p, d = t[:3], t[3:]
    col = (255, 220, 80) if ti < nlamp else (90, 255, 130)

    def proj(pt):
      r = pt - np.asarray(eye, dtype=np.float64)
      z = float(np.dot(r, fwd))
      if z <= 0.05:
        return None
      x = rw * 0.5 + float(np.dot(r, right)) * focal / z
      y = rh * 0.5 - float(np.dot(r, up)) * focal / z
      return (x * scale, y * scale)

    p0 = proj(p)
    tick_len = max(0.3, fig["reach"] * 0.12)
    p1 = proj(p + d * tick_len)
    if p0 is not None:
      draw.ellipse((p0[0] - 2, p0[1] - 2, p0[0] + 2, p0[1] + 2), fill=col, outline=(0, 0, 0))
      if p1 is not None:
        draw.line((p0[0], p0[1], p1[0], p1[1]), fill=col, width=1)


def _render_skin_inset(fig, size=240):
  """Render the figure's packed skin atlas as an RGB PIL Image."""
  skin = fig["skin_idx"]
  pal_rgb = fig["pal_rgb"]
  pal_sh = fig["pal_shine"]
  rgb = pal_rgb[skin]
  boost = np.where(pal_sh[skin] > 0.5, 1.20, 1.0)[..., None]
  arr = np.clip(np.rint(rgb * boost * 255.0), 0, 255).astype(np.uint8)
  arr[skin == 0] = (32, 20, 38)
  return Image.fromarray(arr, mode="RGB").resize((size, size), Image.NEAREST)


def _anim_frame(fig, name, offset=0):
  """Find the global frame index of animation `name` + `offset`, or 0 if absent."""
  for am in fig["anims"]:
    if am["name"] == name:
      return am["frame"] + min(offset, am["count"] - 1)
  return 0


def render_bird_sheet(fig_path, out_png):
  """Render the dedicated inspection sheet for `bird` at exact SKYFORGE 2 game views.

  Shows native 320x240 from 22 m behind and 7 m above against pale sand, blue sky, and
  dark slope; ~45 m chase (~70 px wide); from directly below (reading the underside);
  banking left/right; roll steps; breath glow; belly stages; fins + glass; 300 m; skin.
  """
  fig = load_fig(fig_path)
  mid = np.array([0.0, 0.0, 0.0], dtype=np.float64)
  game_eye = np.array([-22.0, 0.0, 7.0], dtype=np.float64)
  far_eye = np.array([-48.0, 0.0, 14.0], dtype=np.float64)
  below_eye = np.array([-2.0, 0.0, -17.5], dtype=np.float64)
  side_eye = np.array([0.0, 22.0, 2.0], dtype=np.float64)
  front34_eye = np.array([15.5, -13.0, 5.5], dtype=np.float64)
  d300_eye = np.array([-300.0, 35.0, 45.0], dtype=np.float64)
  all_lp = all_lamps_mask(fig)

  f_glide = _anim_frame(fig, "glide")
  f_bank_l = _anim_frame(fig, "bank_l")
  f_bank_r = _anim_frame(fig, "bank_r")
  f_up = _anim_frame(fig, "nose_up")
  f_dn = _anim_frame(fig, "nose_down")
  f_breath = _anim_frame(fig, "breath")

  # Row 1: exact 320x240 game views (22 m behind, 7 m above) against sand, sky, dark slope, + ~48 m (~70px).
  row1 = [
      ("22m behind, 7m up - pale sand (320x240)", Image.fromarray(
          render_pose(fig, f_glide, 320, 240, game_eye, mid, backdrop="sand"), mode="RGB")),
      ("22m behind, 7m up - blue sky (320x240)", Image.fromarray(
          render_pose(fig, f_glide, 320, 240, game_eye, mid, backdrop="sky"), mode="RGB")),
      ("22m behind, 7m up - dark slope (320x240)", Image.fromarray(
          render_pose(fig, f_glide, 320, 240, game_eye, mid, backdrop="slope"), mode="RGB")),
      ("48m behind (~70px wide) - sand (320x240)", Image.fromarray(
          render_pose(fig, f_glide, 320, 240, far_eye, mid, backdrop="sand"), mode="RGB")),
  ]

  # Row 2: from below (underside letters check), side + tags, front 3/4, skin atlas.
  # Light from below slightly when inspecting the underside so the scratched letters are easy to verify.
  below_im = Image.fromarray(render_pose(
      fig, f_glide, 160, 120, below_eye, mid, focal=FOCAL_320 * 0.85,
      up_hint=(1.0, 0.0, 0.0), backdrop="sky",
      sun_dir_override=np.array([0.25, -0.30, -0.92]),
  ), mode="RGB").resize((320, 240), Image.NEAREST)

  side_im = Image.fromarray(render_pose(
      fig, f_glide, 160, 120, side_eye, mid, focal=FOCAL_320 * 0.72, backdrop="sky"
  ), mode="RGB").resize((320, 240), Image.NEAREST)
  _draw_tags_overlay(side_im, fig, f_glide, side_eye, mid, FOCAL_320 * 0.72, scale=2)

  f34_im = Image.fromarray(render_pose(
      fig, f_glide, 160, 120, front34_eye, mid, focal=FOCAL_320 * 0.72, backdrop="sand"
  ), mode="RGB").resize((320, 240), Image.NEAREST)

  skin_im = _render_skin_inset(fig, size=240)

  row2 = [
      ("from below (2x px, underside)", below_im),
      ("side (+y) + tags (2x px)", side_im),
      ("front 3/4 (2x px, sand)", f34_im),
      (f"skin {fig['skin_size']}x{fig['skin_size']}", skin_im),
  ]

  # Row 3: banking left, banking right, breath lamps in dusk, 300 m.
  row3 = [
      ("bank_l - 22m behind, sand", Image.fromarray(
          render_pose(fig, f_bank_l, 320, 240, game_eye, mid, backdrop="sand"), mode="RGB")),
      ("bank_r - 22m behind, sky", Image.fromarray(
          render_pose(fig, f_bank_r, 320, 240, game_eye, mid, backdrop="sky"), mode="RGB")),
      ("breath - all wing-root lamps, dusk", Image.fromarray(
          render_pose(fig, f_breath, 320, 240, game_eye, mid, backdrop="dusk", lamps=all_lp), mode="RGB")),
      ("300m distance (2x px, sky)", Image.fromarray(
          render_pose(fig, f_glide, 160, 120, d300_eye, mid, focal=FOCAL_320, backdrop="sky"),
          mode="RGB").resize((320, 240), Image.NEAREST)),
  ]

  # Row 4: parts (belly 1, 2, 3, fins + glass) & nose poses + roll snapshots.
  part_names = []
  # Infer parts from bit positions via tri_parts max.
  part_tiles = []
  part_specs = [
      ("belly_1 (side/below)", 1 << 0, np.array([-10.0, 16.0, -5.0]), "sky"),
      ("belly_2 (side/below)", 1 << 1, np.array([-10.0, 16.0, -5.0]), "sky"),
      ("belly_3 (side/below)", 1 << 2, np.array([-10.0, 16.0, -5.0]), "sky"),
      ("fins + glass (front 3/4)", (1 << 3) | (1 << 4), np.array([14.0, -11.5, -2.5]), "sand"),
      ("nose_up (side)", 0, np.array([0.0, 22.0, 1.5]), "sky"),
      ("nose_down (side)", 0, np.array([0.0, 22.0, 1.5]), "sky"),
  ]
  for lbl, pmask, eye_p, bd in part_specs:
    fi = f_up if "nose_up" in lbl else (f_dn if "nose_down" in lbl else f_glide)
    arr = render_pose(
        fig, fi, 110, 82, eye_p, mid, focal=FOCAL_320 * 0.50,
        backdrop=bd, parts=pmask,
    )
    part_tiles.append((lbl, Image.fromarray(arr, mode="RGB").resize((220, 164), Image.NEAREST)))

  # Row 5: roll in 8 steps (all 8 frames from game chase camera).
  roll_tiles = []
  for am in fig["anims"]:
    if am["name"] == "roll":
      for k in range(am["count"]):
        arr = render_pose(
            fig, am["frame"] + k, 80, 60, game_eye, mid, focal=FOCAL_320 * 0.25, backdrop="sand"
        )
        roll_tiles.append((f"roll[{k}]", Image.fromarray(arr, mode="RGB").resize((160, 120), Image.NEAREST)))

  pad = 10
  hdr_h = 46
  lbl_h = 18
  row_widths = [
      sum(im.width for _, im in r) + pad * (len(r) + 1)
      for r in (row1, row2, row3, part_tiles, roll_tiles) if r
  ]
  sheet_w = max(row_widths + [1320])
  sheet_h = hdr_h + 3 * (240 + lbl_h + pad) + (164 + lbl_h + pad) + (120 + lbl_h + pad) + pad

  canvas = Image.new("RGB", (sheet_w, sheet_h), (24, 24, 30))
  draw = ImageDraw.Draw(canvas)
  title = (
      f"SKYFORGE 2 BIRD SHEET  |  {fig['nvert']}v {fig['ntri']}t {fig['nframe']}f  |  "
      f"lamps={fig['nlamp']} tags={len(fig['tag_names'])}  |  "
      f"span={(fig['frames'][0][:,1].max() - fig['frames'][0][:,1].min()):.1f}m  "
      f"len={(fig['frames'][0][:,0].max() - fig['frames'][0][:,0].min()):.1f}m"
  )
  draw.rectangle((0, 0, sheet_w, hdr_h - 4), fill=(36, 38, 48))
  draw.text((12, 14), title, fill=(245, 240, 220))

  y = hdr_h + pad
  for row in (row1, row2, row3, part_tiles, roll_tiles):
    if not row:
      continue
    x = pad
    max_h = 0
    for lbl, im in row:
      canvas.paste(im, (x, y))
      draw.rectangle((x, y, x + im.width - 1, y + im.height - 1), outline=(76, 80, 96))
      draw.text((x + 4, y + im.height + 2), lbl, fill=(220, 224, 236))
      x += im.width + pad
      max_h = max(max_h, im.height)
    y += max_h + lbl_h + pad

  canvas.save(out_png)


def render_sheet(fig_path, out_png):
  """Generate a SKYFORGE 2 inspection sheet strictly from a packed .fig file.

  Includes behind-at-game-distance against sand, sky, and dark slope; side with tags;
  front 3/4; 300 m view; skin atlas; dusk/lamps or paint swatches; and animation poses.
  """
  if fig_path.endswith("/bird.fig") or fig_path == "bird.fig":
    render_bird_sheet(fig_path, out_png)
    return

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
  cam_d = max(14.0, extent * 1.35)
  all_lp = all_lamps_mask(fig)

  behind_eye = mid + np.array([-cam_d, 0.0, cam_d * 0.28])
  side_eye = mid + np.array([0.0, cam_d * 1.08, cam_d * 0.12])
  f34_eye = mid + normalize(np.array([0.76, -0.58, 0.30])) * (cam_d * 1.05)
  d300_eye = mid + normalize(np.array([-0.82, 0.44, 0.32])) * max(300.0, extent * 2.5)

  row1 = [
      ("behind - pale sand (320x240)", Image.fromarray(
          render_pose(fig, 0, 320, 240, behind_eye, mid, backdrop="sand", lamps=all_lp), mode="RGB")),
      ("behind - blue sky (320x240)", Image.fromarray(
          render_pose(fig, 0, 320, 240, behind_eye, mid, backdrop="sky", lamps=all_lp), mode="RGB")),
      ("behind - dark slope (320x240)", Image.fromarray(
          render_pose(fig, 0, 320, 240, behind_eye, mid, backdrop="slope", lamps=all_lp), mode="RGB")),
      ("silhouette check (sand)", Image.fromarray(
          render_pose(fig, 0, 160, 120, f34_eye, mid, focal=FOCAL_320 * 0.55, silhouette=True),
          mode="RGB").resize((320, 240), Image.NEAREST)),
  ]

  side_im = Image.fromarray(render_pose(
      fig, 0, 160, 120, side_eye, mid, focal=FOCAL_320 * 0.55, backdrop="sky", lamps=all_lp
  ), mode="RGB").resize((320, 240), Image.NEAREST)
  _draw_tags_overlay(side_im, fig, 0, side_eye, mid, FOCAL_320 * 0.55, scale=2)

  f34_im = Image.fromarray(render_pose(
      fig, 0, 160, 120, f34_eye, mid, focal=FOCAL_320 * 0.55, backdrop="sand", lamps=all_lp
  ), mode="RGB").resize((320, 240), Image.NEAREST)

  d300_im = Image.fromarray(render_pose(
      fig, 0, 160, 120, d300_eye, mid, focal=FOCAL_320, backdrop="sand", lamps=all_lp
  ), mode="RGB").resize((320, 240), Image.NEAREST)

  skin_im = _render_skin_inset(fig, size=240)

  row2 = [
      ("side (+y) + tags (2x px)", side_im),
      ("front 3/4 - sand (2x px)", f34_im),
      (f"{max(300, int(extent * 2.5))}m distance (2x px)", d300_im),
      (f"skin {fig['skin_size']}x{fig['skin_size']}", skin_im),
  ]

  extra_tiles = []
  if fig.get("nlamp", 0) > 0:
    dusk_im = Image.fromarray(render_pose(
        fig, 0, 110, 82, f34_eye, mid, focal=FOCAL_320 * 0.42, backdrop="dusk", lamps=all_lp
    ), mode="RGB").resize((220, 164), Image.NEAREST)
    extra_tiles.append(("dusk + lamps", dusk_im))

  if fig.get("paint_count", 0) > 0:
    for lbl, pcol in (("paint: crimson", 0x023E), ("paint: azure", 0x0E62), ("paint: ochre", 0x02AE)):
      arr = render_pose(
          fig, 0, 110, 82, f34_eye, mid, focal=FOCAL_320 * 0.42,
          backdrop="sky", paint=pcol, lamps=all_lp
      )
      extra_tiles.append((lbl, Image.fromarray(arr, mode="RGB").resize((220, 164), Image.NEAREST)))

  max_part = int(fig["tri_parts"].max()) if len(fig["tri_parts"]) > 0 else 0
  if max_part > 0:
    all_parts_mask = (1 << max_part) - 1
    arr = render_pose(
        fig, 0, 110, 82, f34_eye, mid, focal=FOCAL_320 * 0.42,
        backdrop="sand", parts=all_parts_mask, lamps=all_lp
    )
    extra_tiles.append(("all parts on", Image.fromarray(arr, mode="RGB").resize((220, 164), Image.NEAREST)))

  pose_tiles = []
  p_eye = mid + normalize(np.array([-0.68, 0.62, 0.34])) * (cam_d * 1.12)
  for am in anims:
    cnt = am["count"]
    sample_i = list(range(cnt)) if cnt <= 4 else [0, cnt // 3, (2 * cnt) // 3, cnt - 1]
    for li in sample_i:
      fi = am["frame"] + li
      arr = render_pose(
          fig, fi, 96, 72, p_eye, mid, focal=FOCAL_320 * 0.36, backdrop="sand", lamps=all_lp
      )
      lbl = am["name"] if cnt == 1 else f"{am['name']}[{li}]"
      pose_tiles.append((lbl, Image.fromarray(arr, mode="RGB").resize((192, 144), Image.NEAREST)))

  pad = 10
  hdr_h = 46
  lbl_h = 18
  cols_pose = 6
  pose_rows = (len(pose_tiles) + cols_pose - 1) // cols_pose if pose_tiles else 0
  row1_w = sum(im.width for _, im in row1) + pad * (len(row1) + 1)
  row2_w = sum(im.width for _, im in row2) + pad * (len(row2) + 1)
  extra_w = sum(im.width for _, im in extra_tiles) + pad * (len(extra_tiles) + 1) if extra_tiles else 0
  pose_w = cols_pose * (192 + pad) + pad

  sheet_w = max(row1_w, row2_w, extra_w, pose_w, 1280)
  sheet_h = hdr_h + 2 * (240 + lbl_h + pad) + pad
  if extra_tiles:
    sheet_h += 164 + lbl_h + pad
  sheet_h += pose_rows * (144 + lbl_h + pad) + pad

  canvas = Image.new("RGB", (sheet_w, sheet_h), (24, 24, 30))
  draw = ImageDraw.Draw(canvas)
  dims = all_max - all_min
  title = (
      f"SKYFORGE 2 FIGURE: {fig_path.split('/')[-1]}  |  "
      f"{fig['nvert']}v {fig['ntri']}t {fig['nframe']}f  |  "
      f"size={dims[0]:.1f}x{dims[1]:.1f}x{dims[2]:.1f}m  |  "
      f"lamps={fig['nlamp']} tags={len(fig['tag_names'])} paint={fig['paint_count']}"
  )
  draw.rectangle((0, 0, sheet_w, hdr_h - 4), fill=(36, 38, 48))
  draw.text((12, 14), title, fill=(245, 240, 220))

  y = hdr_h + pad
  for row in (row1, row2):
    x = pad
    max_h = 0
    for lbl, im in row:
      canvas.paste(im, (x, y))
      draw.rectangle((x, y, x + im.width - 1, y + im.height - 1), outline=(76, 80, 96))
      draw.text((x + 4, y + im.height + 2), lbl, fill=(220, 224, 236))
      x += im.width + pad
      max_h = max(max_h, im.height)
    y += max_h + lbl_h + pad

  if extra_tiles:
    x = pad
    for lbl, im in extra_tiles:
      canvas.paste(im, (x, y))
      draw.rectangle((x, y, x + im.width - 1, y + im.height - 1), outline=(96, 88, 114))
      draw.text((x + 4, y + im.height + 2), lbl, fill=(235, 220, 175))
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
      draw.rectangle((x, y, x + im.width - 1, y + im.height - 1), outline=(66, 70, 88))
      draw.text((x + 4, y + im.height + 2), lbl, fill=(200, 206, 224))
      x += im.width + pad
    y += 144 + lbl_h + pad

  canvas.save(out_png)


def render_film(fig_path, move_name, out_gif, scale=2):
  """Render a movement at 60 fps with linear pose gliding into an animated GIF."""
  fig = load_fig(fig_path)
  anim = None
  for am in fig["anims"]:
    if am["name"] == move_name:
      anim = am
      break
  if anim is None:
    raise ValueError(f"Movement '{move_name}' not found in {fig_path}")

  frames = fig["frames"]
  all_min = frames.min(axis=(0, 1))
  all_max = frames.max(axis=(0, 1))
  mid = 0.5 * (all_min + all_max)
  extent = max(float(np.linalg.norm(all_max - all_min)), 1.0)
  eye = mid + normalize(np.array([-0.75, 0.58, 0.30])) * max(16.0, extent * 1.4)
  all_lp = all_lamps_mask(fig)

  cnt = anim["count"]
  base = anim["frame"]
  ticks = max(1, anim["ticks"])
  loop = bool(anim["flags"] & ANIM_LOOP)
  segs = cnt if loop else max(1, cnt - 1)
  step_ticks = max(1, ticks // 2)
  gif_frames = []

  for s in range(segs):
    f0 = base + s
    f1 = base + ((s + 1) % cnt if loop else min(s + 1, cnt - 1))
    for k in range(0, ticks, step_ticks):
      mix = k / float(ticks)
      v_blend = fig["frames"][f0] * (1.0 - mix) + fig["frames"][f1] * mix
      n_blend = normalize(fig["normals"][f0] * (1.0 - mix) + fig["normals"][f1] * mix)
      tmp = dict(fig)
      tmp["frames"] = np.array([v_blend])
      tmp["normals"] = np.array([n_blend])
      tmp["tags"] = np.array([fig["tags"][f0] * (1.0 - mix) + fig["tags"][f1] * mix])
      arr = render_pose(tmp, 0, 160, 120, eye, mid, focal=FOCAL_320 * 0.55,
                        backdrop="sand", lamps=all_lp)
      im = Image.fromarray(arr, mode="RGB")
      if scale > 1:
        im = im.resize((160 * scale, 120 * scale), Image.NEAREST)
      gif_frames.append(im)

  if gif_frames:
    gif_frames[0].save(
        out_gif, save_all=True, append_images=gif_frames[1:],
        duration=int(round(1000.0 * step_ticks / 60.0)), loop=0
    )
