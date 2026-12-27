"""Software renderer for DELVE 2 .fig inspection sheets and 60 fps gliding GIFs.

Renders strictly from the packed .fig binary (via load_fig) using the game's lighting
model: Gouraud vertex lighting in RGB, texel least-light shine floors, 4x4 Bayer
dithering to 16 steps per channel, clockwise backface culling, and 320x240 pixel scale
(focal length 190 px).
"""

import math
import numpy as np
from PIL import Image, ImageDraw
from .math3d import normalize
from .pack import load_fig, ANIM_LOOP
from .mesh import TRI_BOTH, TRI_CLEAR

# 4x4 Bayer threshold matrix in [-0.5, +0.5) for 4-bit (0..15) dithering.
_BAYER4 = (np.array([
    [0, 8, 2, 10],
    [12, 4, 14, 6],
    [3, 11, 1, 9],
    [15, 7, 13, 5],
], dtype=np.float64) + 0.5) / 16.0 - 0.5

# Standard DELVE 2 inspection lighting rig from figures-brief.md:
# weak indigo everywhere, warm lamp left-front, green light right-behind.
_AMBIENT_RGB = np.array([0.16, 0.18, 0.34], dtype=np.float64)
_LIGHT_WARM_DIR = normalize(np.array([0.65, 0.65, 0.45]))   # front-left-above
_LIGHT_WARM_COL = np.array([1.35, 0.96, 0.54], dtype=np.float64)
_LIGHT_GREEN_DIR = normalize(np.array([-0.55, -0.75, 0.38]))  # back-right-above
_LIGHT_GREEN_COL = np.array([0.22, 1.25, 0.48], dtype=np.float64)

FOCAL_320 = 190.0  # focal length in 320x240 pixels (region-compiler-brief.md)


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


def render_pose(fig, verts, normals, width, height, eye, target, focal=FOCAL_320,
                up_hint=(0.0, 0.0, 1.0), bg=(14, 14, 24), silhouette=False,
                dither=True, light_yaw=0.0):
  """Rasterize one pose of a loaded .fig into an (H, W, 3) uint8 image."""
  tris = fig["tris"]
  flags = fig["tri_flags"]
  uvs = fig["tri_uvs"]
  skin = fig["skin_idx"]
  pal_rgb = fig["pal_rgb"]
  pal_shine = fig["pal_shine"]
  tex_s = fig["skin_size"]

  right, up, fwd = _camera_basis(np.asarray(eye, dtype=np.float64),
                                 np.asarray(target, dtype=np.float64), up_hint=up_hint)

  # Transform vertices to camera space.
  rel = verts - np.asarray(eye, dtype=np.float64)[None, :]
  cx = rel @ right
  cy = rel @ up
  cz = rel @ fwd

  # Project to screen coordinates (origin top-left).
  inv_z = np.where(cz > 0.05, 1.0 / np.maximum(cz, 0.05), 0.0)
  sx = width * 0.5 + cx * focal * inv_z
  sy = height * 0.5 - cy * focal * inv_z

  # Compute per-vertex Gouraud light in light units (1.0 = light 8/15 "as painted").
  if not silhouette:
    # Keep lighting attached to the camera-world convention or rotated around z.
    if abs(light_yaw) > 1e-6:
      c_y, s_y = math.cos(light_yaw), math.sin(light_yaw)
      rz = np.array([[c_y, -s_y, 0.0], [s_y, c_y, 0.0], [0.0, 0.0, 1.0]])
      ld1 = rz @ _LIGHT_WARM_DIR
      ld2 = rz @ _LIGHT_GREEN_DIR
    else:
      ld1 = _LIGHT_WARM_DIR
      ld2 = _LIGHT_GREEN_DIR
    d1 = np.clip(normals @ ld1, 0.0, 1.0)
    d2 = np.clip(normals @ ld2, 0.0, 1.0)
    # Soft wrap on warm lamp matches half-lambert feel while keeping strong form shading.
    w1 = 0.25 * np.clip(normals @ ld1 + 0.35, 0.0, 1.0) + 0.75 * d1
    vlight = _AMBIENT_RGB[None, :] + w1[:, None] * _LIGHT_WARM_COL[None, :] + d2[:, None] * _LIGHT_GREEN_COL[None, :]
    vlight = np.clip(vlight, 0.0, 31.0 / 16.0)

  bg_f = np.array(bg, dtype=np.float64) / 255.0
  color_buf = np.broadcast_to(bg_f, (height, width, 3)).copy()
  z_buf = np.full((height, width), 1e9, dtype=np.float64)

  # Pre-fetch triangle vertex indices.
  a_i = tris[:, 0]
  b_i = tris[:, 1]
  c_i = tris[:, 2]

  # Cull triangles behind near plane.
  z_a, z_b, z_c = cz[a_i], cz[b_i], cz[c_i]
  vis = (z_a > 0.08) & (z_b > 0.08) & (z_c > 0.08)

  x_a, y_a = sx[a_i], sy[a_i]
  x_b, y_b = sx[b_i], sy[b_i]
  x_c, y_c = sx[c_i], sy[c_i]

  # Screen-space signed area (y points down).
  # In y-down screen space, clockwise a->b->c has (xb - xa)*(yc - ya) - (yb - ya)*(xc - xa) > 0.
  area2 = (x_b - x_a) * (y_c - y_a) - (y_b - y_a) * (x_c - x_a)
  both = (flags & TRI_BOTH) != 0
  vis &= (area2 > 1e-4) | (both & (np.abs(area2) > 1e-4))

  active = np.where(vis)[0]
  for ti in active:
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

    # Perspective-correct weights for UV and Gouraud lighting.
    pw0 = (w0[hit] * iz_a) * depth[hit]
    pw1 = (w1[hit] * iz_b) * depth[hit]
    pw2 = (w2[hit] * iz_c) * depth[hit]

    clear = (flags[ti] & TRI_CLEAR) != 0
    if silhouette and not clear:
      yy, xx = np.where(hit)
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

    z_buf[min_y + yy, min_x + xx] = d_kept
    if silhouette:
      color_buf[min_y + yy, min_x + xx] = np.array([0.04, 0.04, 0.06])
    else:
      la = vlight[a_i[ti]]
      lb = vlight[b_i[ti]]
      lc = vlight[c_i[ti]]
      lit = pw0[:, None] * la + pw1[:, None] * lb + pw2[:, None] * lc
      sh = pal_shine[idx][:, None]
      eff_light = np.maximum(lit, sh)
      tex_c = pal_rgb[idx]
      color_buf[min_y + yy, min_x + xx] = np.clip(tex_c * eff_light, 0.0, 1.0)

  if silhouette or not dither:
    return np.clip(np.rint(color_buf * 255.0), 0, 255).astype(np.uint8)
  return _dither_4bit(color_buf)


def _draw_tags_overlay(img, fig, frame_i, eye, target, focal, up_hint=(0.0, 0.0, 1.0), scale=1):
  """Draw small colored markers and arrows for figure tags onto a PIL Image."""
  if len(fig["tag_names"]) == 0:
    return
  w, h = img.size
  rw, rh = w // scale, h // scale
  right, up, fwd = _camera_basis(np.asarray(eye, dtype=np.float64),
                                 np.asarray(target, dtype=np.float64), up_hint=up_hint)
  draw = ImageDraw.Draw(img)
  tag_colors = {
      "eyes": (80, 240, 255),
      "mouth": (255, 80, 90),
      "core": (70, 255, 110),
      "sign": (255, 215, 70),
      "hand_l": (255, 190, 80),
      "hand_r": (255, 140, 60),
      "head": (90, 255, 140),
      "ride": (220, 120, 255),
  }
  for ti, name in enumerate(fig["tag_names"]):
    t = fig["tags"][frame_i, ti]
    p = t[:3]
    d = t[3:]
    col = tag_colors.get(name, (240, 240, 240))

    def proj(pt):
      """Project 3D point `pt` to software-preview screen pixels, or None if behind the near plane."""
      r = pt - np.asarray(eye, dtype=np.float64)
      z = float(np.dot(r, fwd))
      if z <= 0.05:
        return None
      x = rw * 0.5 + float(np.dot(r, right)) * focal / z
      y = rh * 0.5 - float(np.dot(r, up)) * focal / z
      return (x * scale, y * scale)

    p0 = proj(p)
    p1 = proj(p + d * 0.25)
    if p0 is not None:
      r0 = 3
      draw.ellipse((p0[0] - r0, p0[1] - r0, p0[0] + r0, p0[1] + r0), fill=col, outline=(0, 0, 0))
      if p1 is not None:
        draw.line((p0[0], p0[1], p1[0], p1[1]), fill=col, width=2)


def _render_skin_inset(fig, size=180):
  """Render the figure's packed skin atlas (with shine outline) as an RGB PIL Image."""
  skin = fig["skin_idx"]
  pal_rgb = fig["pal_rgb"]
  pal_sh = fig["pal_shine"]
  rgb = pal_rgb[skin]
  # Highlight shining texels slightly brighter so they stand out in the atlas view.
  boost = np.where(pal_sh[skin] > 0.5, 1.25, 1.0)[..., None]
  arr = np.clip(np.rint(rgb * boost * 255.0), 0, 255).astype(np.uint8)
  # Mark index-0 holes in dark magenta-gray.
  arr[skin == 0] = (32, 16, 36)
  im = Image.fromarray(arr, mode="RGB").resize((size, size), Image.NEAREST)
  return im


def render_sheet(fig_path, out_png):
  """Generate a full inspection contact sheet PNG strictly from a packed .fig file."""
  fig = load_fig(fig_path)
  frames = fig["frames"]
  normals = fig["normals"]
  anims = fig["anims"]

  # Compute midpoint & bounding extent across all poses so standing anims are never cropped
  # when anim 0 happens to be a seated or crouching pose.
  v0 = frames[0]
  all_min = frames.min(axis=(0, 1))
  all_max = frames.max(axis=(0, 1))
  z_min = float(all_min[2])
  z_max = float(all_max[2])
  extent = max(float(np.linalg.norm(all_max - all_min)) * 0.78, float(np.linalg.norm(v0.max(axis=0) - v0.min(axis=0))), 0.4)
  mid = np.array([
      0.5 * (float(v0[:, 0].min()) + float(v0[:, 0].max())),
      0.5 * (float(v0[:, 1].min()) + float(v0[:, 1].max())),
      0.5 * (z_min + z_max),
  ], dtype=np.float64)

  # Hero distance: 1.5 m for normal figures, scaled out only for giants so they fit cleanly.
  hero_dist = max(1.5, extent * 1.15)
  tile4_dist = max(4.0, extent * 2.2)

  # 1) Hero views: front, side, behind, below (rendered at native pixel res, scaled 2x crisp).
  hero_rw, hero_rh = 120, 120
  hero_scale = 2
  hero_w, hero_h = hero_rw * hero_scale, hero_rh * hero_scale
  hero_views = [
      ("front", mid + np.array([hero_dist, 0.0, 0.10 * hero_dist]), (0, 0, 1)),
      ("side (+y)", mid + np.array([0.0, hero_dist, 0.08 * hero_dist]), (0, 0, 1)),
      ("behind", mid + np.array([-hero_dist, 0.0, 0.10 * hero_dist]), (0, 0, 1)),
      ("below", mid + np.array([0.35 * hero_dist, 0.25 * hero_dist, -hero_dist]), (0, 0, 1)),
  ]
  hero_imgs = []
  for label, eye, uph in hero_views:
    arr = render_pose(fig, frames[0], normals[0], hero_rw, hero_rh, eye, mid,
                      focal=FOCAL_320 * (hero_rw / 160.0), up_hint=uph, bg=(16, 15, 28))
    im = Image.fromarray(arr, mode="RGB").resize((hero_w, hero_h), Image.NEAREST)
    if label == "side (+y)":
      _draw_tags_overlay(im, fig, 0, eye, mid, FOCAL_320 * (hero_rw / 160.0), up_hint=uph, scale=hero_scale)
    hero_imgs.append((f"{label} ({hero_dist:.1f}m)", im))

  skin_im = _render_skin_inset(fig, size=hero_h)

  # 2) Silhouette row at 12 m (actual 320x240 focal length 190 px, zoomed 2x for inspection).
  sil_rw, sil_rh = 72, 72
  sil_scale = 2
  sil_w, sil_h = sil_rw * sil_scale, sil_rh * sil_scale
  sil_dist = max(12.0, extent * 3.5)
  # Pick up to 8 representative poses across movements for silhouette test.
  sil_specs = [
      ("3/4", 0, np.array([0.75, 0.65, 0.14])),
      ("side", 0, np.array([0.0, 1.0, 0.08])),
      ("front", 0, np.array([1.0, 0.0, 0.08])),
  ]
  for am in anims[1:]:
    if len(sil_specs) >= 9:
      break
    mid_f = am["frame"] + am["count"] // 2
    sil_specs.append((am["name"][:10], mid_f, np.array([0.72, 0.68, 0.14])))
  sil_imgs = []
  for label, fi, dvec in sil_specs:
    eye = mid + normalize(dvec) * sil_dist
    arr = render_pose(fig, frames[fi], normals[fi], sil_rw, sil_rh, eye, mid,
                      focal=FOCAL_320, bg=(210, 214, 224), silhouette=True, dither=False)
    im = Image.fromarray(arr, mode="RGB").resize((sil_w, sil_h), Image.NEAREST)
    sil_imgs.append((label, im))

  # 3) Movement rows: each anim as a row of poses at 4 m from 3/4 front.
  pose_rw, pose_rh = 84, 84
  pose_scale = 2
  pose_w, pose_h = pose_rw * pose_scale, pose_rh * pose_scale
  max_cols = 8
  q3_dir = normalize(np.array([0.76, 0.62, 0.22]))
  anim_rows = []
  for am in anims:
    cnt = am["count"]
    if cnt <= max_cols:
      indices = list(range(cnt))
    else:
      indices = [int(round(i * (cnt - 1) / (max_cols - 1))) for i in range(max_cols)]
    row_imgs = []
    for local_i in indices:
      fi = am["frame"] + local_i
      eye = mid + q3_dir * tile4_dist
      arr = render_pose(fig, frames[fi], normals[fi], pose_rw, pose_rh, eye, mid,
                        focal=FOCAL_320, bg=(14, 14, 24))
      im = Image.fromarray(arr, mode="RGB").resize((pose_w, pose_h), Image.NEAREST)
      is_ev = local_i in am["events"]
      row_imgs.append((local_i, is_ev, im))
    anim_rows.append((am, row_imgs))

  # Compose final contact sheet.
  pad = 10
  header_h = 46
  label_h = 18
  left_col = 140
  hero_row_w = len(hero_imgs) * (hero_w + pad) + hero_h + pad * 2
  anim_row_w = left_col + max((len(r) for _, r in anim_rows), default=1) * (pose_w + 4) + pad * 2
  sil_row_w = left_col + len(sil_imgs) * (sil_w + 4) + pad * 2
  sheet_w = max(hero_row_w, anim_row_w, sil_row_w, 1280)

  sheet_h = (
      header_h
      + hero_h + label_h + pad * 2
      + sil_h + label_h + pad * 2
      + len(anim_rows) * (pose_h + label_h + 8) + pad * 2
  )

  canvas = Image.new("RGB", (sheet_w, sheet_h), (24, 24, 34))
  draw = ImageDraw.Draw(canvas)

  # Title & metrics header.
  title = (
      f"DELVE 2 FIGURE: {fig_path.split('/')[-1]}  |  "
      f"{fig['nvert']} verts, {fig['ntri']} tris, {fig['nframe']} frames, "
      f"{len(anims)} anims, {len(fig['tag_names'])} tags ({', '.join(fig['tag_names'])})  |  "
      f"skin {fig['skin_size']}x{fig['skin_size']}  |  "
      f"r={fig['radius']:.2f}m h={fig['height']:.2f}m reach={fig['reach']:.2f}m"
  )
  draw.rectangle((0, 0, sheet_w, header_h - 4), fill=(34, 34, 48))
  draw.text((12, 12), title, fill=(235, 240, 220))

  # Draw Hero Row.
  y = header_h + pad
  x = pad
  for label, im in hero_imgs:
    canvas.paste(im, (x, y))
    draw.rectangle((x, y, x + hero_w - 1, y + hero_h - 1), outline=(70, 74, 96))
    draw.text((x + 4, y + hero_h + 2), label, fill=(210, 214, 230))
    x += hero_w + pad
  canvas.paste(skin_im, (x, y))
  draw.rectangle((x, y, x + hero_h - 1, y + hero_h - 1), outline=(70, 74, 96))
  draw.text((x + 4, y + hero_h + 2), f"skin {fig['skin_size']}x{fig['skin_size']}", fill=(210, 214, 230))

  # Draw Silhouette Row at 12 m.
  y += hero_h + label_h + pad
  draw.text((pad, y + 6), f"silhouettes\nat {sil_dist:.0f} m\n(2x px)", fill=(200, 210, 225))
  x = left_col
  for label, im in sil_imgs:
    canvas.paste(im, (x, y))
    draw.rectangle((x, y, x + sil_w - 1, y + sil_h - 1), outline=(90, 95, 110))
    draw.text((x + 2, y + sil_h + 2), label, fill=(190, 198, 212))
    x += sil_w + 4

  # Draw Movement Rows.
  y += sil_h + label_h + pad
  for am, row_imgs in anim_rows:
    loop_ch = "°" if (am["flags"] & ANIM_LOOP) else ""
    dur = am["count"] * am["ticks"] / 60.0
    evs = [e for e in am["events"] if e >= 0]
    ev_txt = f"\nev={evs}" if evs else ""
    info = f"{am['name']}{loop_ch}\n{am['count']}f @ {am['ticks']}t\n({dur:.2f}s){ev_txt}"
    draw.text((pad, y + 6), info, fill=(220, 226, 236))
    x = left_col
    for local_i, is_ev, im in row_imgs:
      canvas.paste(im, (x, y))
      border = (255, 190, 60) if is_ev else (58, 62, 80)
      draw.rectangle((x, y, x + pose_w - 1, y + pose_h - 1), outline=border)
      tag_txt = f"f{local_i}*" if is_ev else f"f{local_i}"
      draw.text((x + 3, y + pose_h + 2), tag_txt, fill=(255, 210, 90) if is_ev else (165, 170, 188))
      x += pose_w + 4
    y += pose_h + label_h + 8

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

  frames = fig["frames"]
  normals = fig["normals"]
  v0 = frames[anim["frame"]]
  extent = max(float(np.linalg.norm(v0.max(axis=0) - v0.min(axis=0))), 0.4)
  mid = np.array([
      0.5 * (float(v0[:, 0].min()) + float(v0[:, 0].max())),
      0.5 * (float(v0[:, 1].min()) + float(v0[:, 1].max())),
      0.5 * (float(v0[:, 2].min()) + float(v0[:, 2].max())),
  ], dtype=np.float64)
  dist = max(3.2, extent * 1.8)
  eye = mid + normalize(np.array([0.75, 0.62, 0.24])) * dist

  rw, rh = 128, 128
  cnt = anim["count"]
  ticks = max(1, anim["ticks"])
  loop = (anim["flags"] & ANIM_LOOP) != 0
  total_ticks = cnt * ticks if loop else max(1, (cnt - 1) * ticks + ticks)
  # Sample at 30 fps (every 2 ticks) for smooth compact GIF, or 60 fps if short.
  step = 1 if total_ticks <= 90 else 2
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
    vp = frames[f0] * (1.0 - frac) + frames[f1] * frac
    vn = normalize(normals[f0] * (1.0 - frac) + normals[f1] * frac)
    arr = render_pose(fig, vp, vn, rw, rh, eye, mid, focal=FOCAL_320, bg=(14, 14, 24))
    im = Image.fromarray(arr, mode="RGB").resize((rw * scale, rh * scale), Image.NEAREST)
    gif_frames.append(im)

  # Pillow GIF duration in ms (16.7ms for 60fps, 33.3ms for 30fps).
  dur_ms = int(round(1000.0 * step / 60.0))
  gif_frames[0].save(
      out_gif,
      save_all=True,
      append_images=gif_frames[1:],
      duration=dur_ms,
      loop=0,
  )
