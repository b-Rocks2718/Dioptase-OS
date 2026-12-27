"""2.5D sculptural cinema renderer, 8mm film treatment, and .flm binary encoder.

Renders high-contrast, woodcut-like 8mm film frames at 2x supersampling (256x144)
using analytic signed-distance relief shading (smooth unions, soft shadows, rim light,
and 2-bone IK limbs), applies restrained 8mm grain/flicker/leader effects, box-averages
in linear light to 128x72, 64x36, and 32x18 BEFORE quantizing to a 16-colour 0x0BGR
palette, and packs G/data/filmN.flm matching G/film_format.h.
"""

import math
import struct
import numpy as np
from PIL import Image, ImageDraw

FILM_MAGIC = 0x4D4C4946
FILM_VERSION = 1
FILM_W = 128
FILM_H = 72
FILM_TICKS = 5
FILM_HEADER_BYTES = 80
FILM_LEVEL0_BYTES = 4608
FILM_LEVEL1_BYTES = 1152
FILM_LEVEL2_BYTES = 288
FILM_FRAME_BYTES = FILM_LEVEL0_BYTES + FILM_LEVEL1_BYTES + FILM_LEVEL2_BYTES

# Supersampled render resolution (exact 2x of 128x72 for clean 2x2 / 4x4 / 8x8 downsampling).
RENDER_W = 256
RENDER_H = 144

# Curated 16-colour 0x0BGR palettes (dark index 0 -> light index 15).
# Sepia (warm golden 8mm memories: films 1 and 5).
PAL_SEPIA = [
    0x0012, 0x0123, 0x0124, 0x0235,
    0x0246, 0x0357, 0x0468, 0x0579,
    0x068A, 0x079B, 0x08AC, 0x09BD,
    0x0ACE, 0x0BDF, 0x0CEF, 0x0EFF,
]

# Deep night sepia (rich umber shadows + warm bright floodlights: film 2).
PAL_SEPIA_NIGHT = [
    0x0001, 0x0112, 0x0123, 0x0224,
    0x0235, 0x0346, 0x0457, 0x0569,
    0x067A, 0x078B, 0x089C, 0x09AD,
    0x0ABE, 0x0BCF, 0x0DDF, 0x0EFF,
]

# Crisp silver-gelatin black & white (film 3).
PAL_BW = [
    0x0000, 0x0111, 0x0222, 0x0333,
    0x0444, 0x0555, 0x0666, 0x0777,
    0x0888, 0x0999, 0x0AAA, 0x0BBB,
    0x0CCC, 0x0DDD, 0x0EEE, 0x0FFF,
]

# Blue-black night cinema (indigo-black shadows -> cold silver-blue -> warm lamp wash: films 4 & 6).
PAL_BLUEBLACK = [
    0x0100, 0x0210, 0x0311, 0x0421,
    0x0532, 0x0643, 0x0754, 0x0865,
    0x0976, 0x0A87, 0x0B98, 0x0CAA,
    0x0DBB, 0x0DCC, 0x0DDE, 0x0EFF,
]

# Muted dawn morning colour (film 7 ONLY: dark slate, sea, grass, red car, dawn sky, cream).
PAL_MORNING = [
    0x0211,  # 0: deep slate shadow
    0x0322,  # 1: dark coat / tyre
    0x0432,  # 2: asphalt shadow
    0x0543,  # 3: pewter tarmac / dark sea
    0x0654,  # 4: slate grey
    0x0342,  # 5: muted morning grass dark
    0x0463,  # 6: muted morning grass mid
    0x0227,  # 7: faded oxide red dark
    0x033A,  # 8: faded oxide red bright
    0x0865,  # 9: coastal sea blue-grey
    0x0679,  # 10: warm skin / blanket tan
    0x088A,  # 11: pale road / cliff highlight
    0x099C,  # 12: soft dawn rose-peach
    0x0ABE,  # 13: warm pale dawn gold
    0x0BDF,  # 14: bright morning mist / lamp glow
    0x0EFF,  # 15: morning sky white
]

_BAYER2 = np.array([[0.0, 0.5], [0.75, 0.25]], dtype=np.float64) - 0.375


def palette_to_rgb(pal_0bgr):
  """Convert a 16-entry 0x0BGR palette into (16, 3) float64 RGB in [0, 1]."""
  out = np.zeros((16, 3), dtype=np.float64)
  for i, c in enumerate(pal_0bgr):
    out[i, 0] = (c & 15) / 15.0
    out[i, 1] = ((c >> 4) & 15) / 15.0
    out[i, 2] = ((c >> 8) & 15) / 15.0
  return out


def make_grid(w=RENDER_W, h=RENDER_H, cam_x=0.0, cam_y=0.0, zoom=1.0, tilt_deg=0.0):
  """Return (X, Y) coordinate grids for an aspect-correct 16:9 frame (Y up in [-1, 1])."""
  aspect = float(w) / float(h)
  xs = (np.arange(w, dtype=np.float64) + 0.5) / w * 2.0 - 1.0
  ys = 1.0 - (np.arange(h, dtype=np.float64) + 0.5) / h * 2.0
  gx, gy = np.meshgrid(xs * aspect, ys)
  gx /= max(zoom, 1e-4)
  gy /= max(zoom, 1e-4)
  if abs(tilt_deg) > 1e-5:
    r = math.radians(tilt_deg)
    c, s = math.cos(r), math.sin(r)
    rx = gx * c - gy * s
    ry = gx * s + gy * c
    gx, gy = rx, ry
  return gx + cam_x, gy + cam_y


# --- Easing, timing, and natural human motion helpers ---

def clamp01(t):
  """Clamp scalar or array to [0, 1]."""
  return max(0.0, min(1.0, float(t)))


def smoothstep_s(a, b, x):
  """Scalar Hermite smoothstep from a to b."""
  t = clamp01((x - a) / max(b - a, 1e-9))
  return t * t * (3.0 - 2.0 * t)


def smootherstep_s(a, b, x):
  """Quintic ease-in-out for weighty human motion."""
  t = clamp01((x - a) / max(b - a, 1e-9))
  return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def ease_out_back_s(a, b, x, overshoot=1.15):
  """Ease-out with slight physical overshoot and settle."""
  t = clamp01((x - a) / max(b - a, 1e-9))
  u = t - 1.0
  return 1.0 + (overshoot + 1.0) * u * u * u + overshoot * u * u


def lerp(a, b, t):
  """Linear interpolation between a and b."""
  return a + (b - a) * t


def handheld_cam(fi, seed=11, amp=0.014, tilt=0.45):
  """Return gentle, loving handheld 8mm camera (dx, dy, tilt_deg) for frame index fi."""
  t = fi * 0.17 + seed * 3.1
  dx = (math.sin(t * 0.73) * 0.6 + math.sin(t * 1.91 + 1.2) * 0.4) * amp
  dy = (math.cos(t * 0.61 + 0.5) * 0.65 + math.sin(t * 1.57) * 0.35) * amp * 0.8
  ang = (math.sin(t * 0.53 + 2.0) * 0.7 + math.cos(t * 1.37) * 0.3) * tilt
  return dx, dy, ang


def solve_ik2(x0, y0, tx, ty, l1, l2, bend=1.0):
  """Analytic 2-bone 2D IK returning elbow/knee joint (mx, my) and clamped end (ex, ey)."""
  dx, dy = tx - x0, ty - y0
  d = math.hypot(dx, dy)
  max_d = max(l1 + l2 - 1e-4, 1e-4)
  min_d = abs(l1 - l2) + 1e-4
  d_cl = max(min_d, min(max_d, d))
  ang_base = math.atan2(dy, dx)
  cos_a = max(-1.0, min(1.0, (l1 * l1 + d_cl * d_cl - l2 * l2) / max(2.0 * l1 * d_cl, 1e-9)))
  a = math.acos(cos_a) * (1.0 if bend >= 0 else -1.0)
  mx = x0 + math.cos(ang_base + a) * l1
  my = y0 + math.sin(ang_base + a) * l1
  if d > max_d and d > 1e-9:
    ex = x0 + dx * (max_d / d)
    ey = y0 + dy * (max_d / d)
  else:
    ex, ey = tx, ty
  return (mx, my), (ex, ey)


# --- 2D Signed Distance Primitives & Smooth Booleans ---

def smin(a, b, k=0.05):
  """Polynomial smooth minimum (organic union of shapes)."""
  h = np.clip(0.5 + 0.5 * (b - a) / max(k, 1e-6), 0.0, 1.0)
  return b * (1.0 - h) + a * h - k * h * (1.0 - h)


def smax(a, b, k=0.04):
  """Polynomial smooth maximum (organic intersection)."""
  return -smin(-a, -b, k)


def sd_circle(X, Y, cx, cy, r):
  """Signed distance to a circle centered at (cx, cy) of radius r."""
  return np.hypot(X - cx, Y - cy) - r


def sd_ellipse(X, Y, cx, cy, rx, ry, ang=0.0):
  """Approximate signed distance to a rotated ellipse."""
  dx = X - cx
  dy = Y - cy
  if abs(ang) > 1e-6:
    c, s = math.cos(-ang), math.sin(-ang)
    lx = dx * c - dy * s
    ly = dx * s + dy * c
  else:
    lx, ly = dx, dy
  k0 = np.hypot(lx / max(rx, 1e-5), ly / max(ry, 1e-5))
  k1 = np.hypot(lx / max(rx * rx, 1e-7), ly / max(ry * ry, 1e-7))
  return np.where(k1 > 1e-7, k0 * (k0 - 1.0) / np.maximum(k1, 1e-7), -min(rx, ry))


def sd_capsule(X, Y, x0, y0, x1, y1, r0, r1=None):
  """Signed distance to a tapered capsule from (x0, y0) to (x1, y1)."""
  if r1 is None:
    r1 = r0
  pax, pay = X - x0, Y - y0
  bax, bay = x1 - x0, y1 - y0
  b2 = bax * bax + bay * bay
  if b2 < 1e-10:
    return np.hypot(pax, pay) - max(r0, r1)
  h = np.clip((pax * bax + pay * bay) / b2, 0.0, 1.0)
  d = np.hypot(pax - bax * h, pay - bay * h)
  return d - (r0 + (r1 - r0) * h)


def sd_rbox(X, Y, cx, cy, hx, hy, rad=0.02, ang=0.0):
  """Signed distance to a rotated rounded rectangle of half-extents (hx, hy)."""
  dx = X - cx
  dy = Y - cy
  if abs(ang) > 1e-6:
    c, s = math.cos(-ang), math.sin(-ang)
    lx = dx * c - dy * s
    ly = dx * s + dy * c
  else:
    lx, ly = dx, dy
  qx = np.abs(lx) - max(hx - rad, 1e-5)
  qy = np.abs(ly) - max(hy - rad, 1e-5)
  outside = np.hypot(np.maximum(qx, 0.0), np.maximum(qy, 0.0))
  inside = np.minimum(np.maximum(qx, qy), 0.0)
  return outside + inside - rad


def sd_stroke_polyline(X, Y, pts, r0, r1=None):
  """Signed distance to a chained polyline of tapered capsules."""
  if r1 is None:
    r1 = r0
  n = len(pts) - 1
  d = np.full_like(X, 1e9)
  for i in range(n):
    t0 = i / max(n, 1)
    t1 = (i + 1) / max(n, 1)
    ra = r0 + (r1 - r0) * t0
    rb = r0 + (r1 - r0) * t1
    d = np.minimum(d, sd_capsule(X, Y, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], ra, rb))
  return d


def paint_layer(buf, d, base_col, light_dir=(-0.55, 0.65, 0.52),
                thickness=0.14, ambient=0.28, diffuse=0.72, rim=0.22,
                rim_col=None, shadow_offset=None, shadow_strength=0.35,
                shadow_blur=0.06, outline=0.0, outline_col=None):
  """Composite a volumetric, relief-shaded SDF shape onto float RGB/luma buffer `buf` (H, W, 3).

  Computes smooth pillowed 3D normals from the SDF gradient so round heads, coats,
  arms, and car curves catch soft cinema light, rim glow, and cast soft shadows onto
  layers underneath!
  """
  # Optional soft cast shadow onto background before painting the foreground shape.
  if shadow_offset is not None and shadow_strength > 0.0:
    sx, sy = shadow_offset
    # Approximate shifted distance in pixel space.
    h, w = d.shape
    px_shift = int(round(sx * w * 0.28))
    py_shift = int(round(-sy * h * 0.5))
    ds = np.roll(np.roll(d, py_shift, axis=0), px_shift, axis=1)
    sh = np.clip(0.5 - ds / max(shadow_blur, 0.01), 0.0, 1.0)
    sh = sh * sh * (3.0 - 2.0 * sh)
    buf *= (1.0 - shadow_strength * sh[..., None])

  # Anti-aliased coverage mask (width ~1.2 px in world coords).
  aa = 0.012
  cov = np.clip(0.5 - d / aa, 0.0, 1.0)
  if not np.any(cov > 1e-4):
    return

  # Compute smooth 3D relief normal from SDF spatial gradient!
  gy, gx = np.gradient(d)
  # Note: grid Y increases upward, array row increases downward -> flip gy sign.
  gy = -gy
  glen = np.hypot(gx, gy)
  nx_2 = np.where(glen > 1e-6, gx / np.maximum(glen, 1e-6), 0.0)
  ny_2 = np.where(glen > 1e-6, gy / np.maximum(glen, 1e-6), 0.0)

  # Map interior depth (-d / thickness) to a smooth rounded dome slope.
  t = np.clip(-d / max(thickness, 0.015), 0.0, 1.0)
  slope = (1.0 - t) ** 0.72
  nz = np.sqrt(np.clip(1.0 - slope * slope * 0.88, 0.08, 1.0))
  nx = nx_2 * slope * 0.94
  ny = ny_2 * slope * 0.94

  ld = np.asarray(light_dir, dtype=np.float64)
  ld = ld / max(np.linalg.norm(ld), 1e-6)
  ndotl = np.clip(nx * ld[0] + ny * ld[1] + nz * ld[2], 0.0, 1.0)
  # Wrap-around cinema soft diffuse.
  ndotl_soft = 0.30 * np.clip((nx * ld[0] + ny * ld[1] + nz * ld[2] + 0.45) / 1.45, 0.0, 1.0) + 0.70 * ndotl
  # Rim light along grazing edge facing key light side.
  rim_v = ((1.0 - nz) ** 1.6) * np.clip(0.55 + 0.45 * (nx * ld[0] + ny * ld[1]), 0.0, 1.0)

  col = np.asarray(base_col, dtype=np.float64)
  if col.ndim == 0:
    col = np.array([col, col, col], dtype=np.float64)
  elif col.shape == (3,):
    col = col[None, None, :]

  shaded = col * (ambient + diffuse * ndotl_soft)[..., None]
  if rim > 0.0:
    rc = np.array([1.0, 1.0, 1.0]) if rim_col is None else np.asarray(rim_col, dtype=np.float64)
    shaded = shaded + (rim * rim_v)[..., None] * rc[None, None, :]

  if outline > 0.0:
    oc = np.array([0.04, 0.04, 0.05]) if outline_col is None else np.asarray(outline_col, dtype=np.float64)
    edge = np.clip(1.0 - np.abs(d) / outline, 0.0, 1.0)
    shaded = shaded * (1.0 - edge[..., None] * 0.75) + oc[None, None, :] * (edge[..., None] * 0.75)

  shaded = np.clip(shaded, 0.0, 1.0)
  buf[:] = buf * (1.0 - cov[..., None]) + shaded * cov[..., None]


def paint_flat(buf, d, col, alpha=1.0, blur=0.012):
  """Composite a flat crisp silhouette or painted stroke (e.g. brush mark, eyes, letters)."""
  cov = np.clip(0.5 - d / max(blur, 0.004), 0.0, 1.0) * alpha
  c = np.asarray(col, dtype=np.float64)
  if c.ndim == 0:
    c = np.array([c, c, c], dtype=np.float64)
  buf[:] = buf * (1.0 - cov[..., None]) + c[None, None, :] * cov[..., None]


def add_glow(buf, X, Y, cx, cy, rad, col, strength=0.65):
  """Add a soft radial light wash / lamp flare onto `buf`."""
  r2 = ((X - cx) ** 2 + (Y - cy) ** 2) / max(rad * rad, 1e-5)
  g = np.exp(-r2 * 1.6) * strength
  c = np.asarray(col, dtype=np.float64)
  if c.ndim == 0:
    c = np.array([c, c, c], dtype=np.float64)
  buf[:] = np.clip(buf + g[..., None] * c[None, None, :], 0.0, 1.0)


def paint_simple_face(buf, X, Y, hx, hy, r, look_x=0.0, look_y=0.0,
                      eyes_closed=False, smile=0.0, surprise=0.0,
                      ink=(0.10, 0.10, 0.12), brow_lift=0.0):
  """Paint minimalist woodcut facial strokes (brow, nose hint, eyes, mouth) on a head."""
  ex = hx + look_x * r * 0.42
  ey = hy + look_y * r * 0.20 + r * 0.06
  sep = r * 0.30 * (1.0 - 0.30 * abs(look_x))

  # Eyes (small dots when open, serene curved strokes when shut!).
  for sgn in (-1.0, 1.0):
    px = ex + sgn * sep
    if eyes_closed:
      d_e = sd_capsule(X, Y, px - r * 0.13, ey + r * 0.02, px + r * 0.13, ey - r * 0.02, r * 0.038)
      paint_flat(buf, d_e, ink, alpha=0.88)
    else:
      d_e = sd_circle(X, Y, px, ey, r * (0.075 + 0.025 * surprise))
      paint_flat(buf, d_e, ink, alpha=0.90)
    # Brow stroke above eye.
    by = ey + r * (0.19 + 0.07 * brow_lift + 0.06 * surprise)
    d_b = sd_capsule(X, Y, px - r * 0.13, by, px + r * 0.13, by + r * 0.02 * sgn, r * 0.032)
    paint_flat(buf, d_b, ink, alpha=0.65)

  # Small nose shadow stroke.
  nx = hx + look_x * r * 0.50
  ny = hy - r * 0.10 + look_y * r * 0.15
  d_n = sd_capsule(X, Y, nx, ny + r * 0.08, nx + look_x * r * 0.08, ny - r * 0.06, r * 0.032)
  paint_flat(buf, d_n, ink, alpha=0.50)

  # Mouth stroke: gentle curve for smile, small O for surprise, calm line otherwise.
  mx = hx + look_x * r * 0.38
  my = hy - r * 0.36 + look_y * r * 0.12
  if surprise > 0.45:
    d_m = sd_circle(X, Y, mx, my, r * 0.095)
    paint_flat(buf, d_m, ink, alpha=0.85)
  elif smile > 0.15:
    mw = r * (0.20 + 0.12 * smile)
    pts = [
        (mx - mw, my + r * 0.06 * smile),
        (mx, my - r * 0.08 * smile),
        (mx + mw, my + r * 0.06 * smile),
    ]
    paint_flat(buf, sd_stroke_polyline(X, Y, pts, r * 0.042), ink, alpha=0.85)
  else:
    d_m = sd_capsule(X, Y, mx - r * 0.14, my, mx + r * 0.14, my, r * 0.032)
    paint_flat(buf, d_m, ink, alpha=0.72)


# --- 8mm Film Leader, Grain, Scratches, and Quantized Encoding ---

def _draw_leader_frame(fi, n_leader, seed):
  """Render one frame of classic 8mm leader (countdown number, crosshair, splice flash)."""
  buf = np.full((RENDER_H, RENDER_W, 3), 0.10, dtype=np.float64)
  X, Y = make_grid(RENDER_W, RENDER_H)
  # Subtle gate border and crosshairs.
  cross = np.minimum(np.abs(X), np.abs(Y)) - 0.012
  ring = np.abs(np.hypot(X, Y) - 0.56) - 0.022
  paint_flat(buf, np.minimum(cross, ring), 0.55, alpha=0.55)
  if fi < n_leader // 2:
    # Digit "3" or "2" as bold clean strokes.
    num_pts = [(-0.18, 0.28), (0.18, 0.28), (0.18, 0.0), (-0.12, 0.0), (0.18, 0.0), (0.18, -0.28), (-0.18, -0.28)]
    paint_flat(buf, sd_stroke_polyline(X, Y, num_pts, 0.055), 0.85, alpha=0.85)
  elif fi < n_leader - 2:
    # Dark film blank with tiny frame line.
    buf[:] = 0.06
    paint_flat(buf, np.abs(Y - 0.86) - 0.025, 0.35, alpha=0.6)
  else:
    # Warm 8mm light-leak splice flare right before the scene opens!
    flare = 0.72 + 0.25 * ((fi - (n_leader - 2)) / 2.0)
    buf[:] = np.clip(flare - np.hypot(X - 0.4, Y) * 0.28, 0.15, 1.0)[..., None]
  return buf


def apply_8mm_treatment(buf, fi, total_frames, seed=1, grain=0.035,
                        flicker=0.03, light_leak_frames=8, tail_white=4,
                        hair_pos=None):
  """Apply subtle 8mm gate vignette, flicker, fine grain, occasional scratch, and light leak."""
  rng = np.random.default_rng(seed * 1009 + fi * 37)
  h, w, _ = buf.shape
  X, Y = make_grid(w, h)

  # Subtle projector lamp falloff toward corners (keeps center bright and focused!).
  r2 = (X / 1.95) ** 2 + (Y / 1.25) ** 2
  vig = np.clip(1.0 - 0.22 * r2, 0.68, 1.0)
  out = buf * vig[..., None]

  # Gentle gate brightness flicker (+/- 3%).
  fl = 1.0 + rng.uniform(-flicker, flicker)
  out *= fl

  # Fine film grain.
  if grain > 0.0:
    g = rng.normal(0.0, grain, size=(h, w, 1))
    out += g

  # Opening warm light leak fading gently over the first few scene frames.
  if fi < light_leak_frames:
    k = (1.0 - fi / float(max(light_leak_frames, 1))) ** 1.6
    leak = np.clip(1.0 - np.hypot(X - 1.35, Y - 0.25) * 0.65, 0.0, 1.0)
    out += (leak * k * 0.65)[..., None] * np.array([1.0, 0.82, 0.55])[None, None, :]

  # Occasional thin vertical emulsion scratch (~12% of frames, faint).
  if rng.random() < 0.12:
    sx = rng.uniform(-1.3, 1.3)
    sc = np.abs(X - sx) < 0.011
    sc_col = 0.85 if rng.random() < 0.5 else 0.08
    out[sc] = out[sc] * 0.55 + sc_col * 0.45

  # Tiny static dust hair in one corner of the gate if configured.
  if hair_pos is not None:
    hx, hy = hair_pos
    hd = sd_stroke_polyline(X, Y, [(hx, hy), (hx + 0.06, hy - 0.05), (hx + 0.03, hy - 0.12)], 0.008)
    paint_flat(out, hd, 0.04, alpha=0.55, blur=0.006)

  # Closing projector white fade/flash at the very end of the reel!
  if tail_white > 0 and fi >= total_frames - tail_white:
    u = (fi - (total_frames - tail_white) + 1) / float(tail_white)
    out = out * (1.0 - u * u) + 0.96 * (u * u)

  # Rounded 8mm projector aperture corners (2-3 px dark gate edge).
  gate = sd_rbox(X, Y, 0.0, 0.0, 1.76, 0.98, rad=0.10)
  out[gate > 0.0] *= 0.12

  return np.clip(out, 0.0, 1.0)


def _downsample_linear(img, factor):
  """Box-average (H, W, 3) image by `factor` in approximate linear light (gamma 2.0)."""
  h, w, _ = img.shape
  nh, nw = h // factor, w // factor
  lin = img * img
  avg = lin.reshape(nh, factor, nw, factor, 3).mean(axis=(1, 3))
  return np.sqrt(np.clip(avg, 0.0, 1.0))


def _quantize_4bit(img, pal_rgb, monochrome=True):
  """Quantize (H, W, 3) float image to 4-bit palette indices with gentle 2x2 Bayer dither."""
  h, w, _ = img.shape
  bayer = np.tile(_BAYER2, (h // 2 + 1, w // 2 + 1))[:h, :w]

  if monochrome:
    # Map luminance directly onto the ordered 0..15 monochrome/sepia/blue-black ramp!
    lum = img[..., 0] * 0.30 + img[..., 1] * 0.55 + img[..., 2] * 0.15
    pal_lum = pal_rgb[:, 0] * 0.30 + pal_rgb[:, 1] * 0.55 + pal_rgb[:, 2] * 0.15
    # Normalize against palette luminance span for crisp full-range tones.
    t = np.clip(lum, 0.0, 1.0) * 15.0 + bayer * 0.72
    idx = np.clip(np.rint(t), 0, 15).astype(np.uint8)
    # Also respect palette ramp order cleanly.
    _ = pal_lum
    return idx

  # Colour palette quantization (film 7): perceptual RGB distance with subtle ordered dither.
  d_img = np.clip(img + bayer[..., None] * 0.045, 0.0, 1.0)
  pts = d_img.reshape(-1, 3)
  diff = pts[:, None, :] - pal_rgb[None, :, :]
  dist = diff[..., 0] ** 2 * 3.0 + diff[..., 1] ** 2 * 4.0 + diff[..., 2] ** 2 * 2.0
  return np.argmin(dist, axis=1).astype(np.uint8).reshape(h, w)


def _pack_nibbles(idx_2d):
  """Pack (H, W) uint8 indices in 0..15 into bytes (even x low nibble, odd x high nibble)."""
  lo = idx_2d[:, 0::2] & 0x0F
  hi = (idx_2d[:, 1::2] & 0x0F) << 4
  return (lo | hi).astype(np.uint8).tobytes()


def encode_film(frames_rgb, palette_0bgr, out_path, ticks=FILM_TICKS,
                monochrome=True, add_leader=True, leader_frames=10,
                seed=1, grain=0.032, flicker=0.028, tail_white=4,
                hair_pos=None):
  """Treat, downsample, quantize, and pack a sequence of (256, 144, 3) frames into a .flm file."""
  pal_rgb = palette_to_rgb(palette_0bgr)
  all_frames = []

  if add_leader and leader_frames > 0:
    for li in range(leader_frames):
      lf = _draw_leader_frame(li, leader_frames, seed)
      lf = apply_8mm_treatment(lf, li, leader_frames + 10, seed=seed + 77,
                               grain=grain * 1.4, flicker=flicker * 1.6,
                               light_leak_frames=0, tail_white=0)
      all_frames.append(lf)

  n_scene = len(frames_rgb)
  for i, fr in enumerate(frames_rgb):
    treated = apply_8mm_treatment(
        fr, i, n_scene, seed=seed, grain=grain, flicker=flicker,
        light_leak_frames=7 if add_leader else 0, tail_white=tail_white,
        hair_pos=hair_pos,
    )
    all_frames.append(treated)

  n_total = len(all_frames)
  body = bytearray()
  for fr in all_frames:
    # Average in linear light BEFORE palette quantization so mips never shimmer!
    l0 = _downsample_linear(fr, 2)  # 128 x 72
    l1 = _downsample_linear(fr, 4)  # 64 x 36
    l2 = _downsample_linear(fr, 8)  # 32 x 18
    p0 = _pack_nibbles(_quantize_4bit(l0, pal_rgb, monochrome=monochrome))
    p1 = _pack_nibbles(_quantize_4bit(l1, pal_rgb, monochrome=monochrome))
    p2 = _pack_nibbles(_quantize_4bit(l2, pal_rgb, monochrome=monochrome))
    assert len(p0) == FILM_LEVEL0_BYTES
    assert len(p1) == FILM_LEVEL1_BYTES
    assert len(p2) == FILM_LEVEL2_BYTES
    body.extend(p0)
    body.extend(p1)
    body.extend(p2)

  total_bytes = FILM_HEADER_BYTES + len(body)
  header = struct.pack(
      "<9i16H3i",
      FILM_MAGIC, FILM_VERSION, total_bytes,
      FILM_W, FILM_H, n_total, int(ticks),
      FILM_HEADER_BYTES, FILM_FRAME_BYTES,
      *[int(c) & 0x0FFF for c in palette_0bgr],
      0, 0, 0,
  )
  assert len(header) == FILM_HEADER_BYTES

  with open(out_path, "wb") as f:
    f.write(header)
    f.write(body)

  return {
      "frames": n_total,
      "ticks": ticks,
      "seconds": n_total * ticks / 60.0,
      "bytes": total_bytes,
  }


def load_film(path):
  """Read a packed .flm binary file back into header metadata and decoded RGB level arrays."""
  with open(path, "rb") as f:
    data = f.read()

  hdr = struct.unpack_from("<9i16H3i", data, 0)
  magic, ver, total_bytes, w, h, nframe, ticks, at_frames, frame_bytes = hdr[:9]
  pal_0bgr = list(hdr[9:25])
  assert magic == FILM_MAGIC, f"Bad magic in {path}: {magic:#x}"
  assert ver == FILM_VERSION
  assert total_bytes == len(data)
  assert w == FILM_W and h == FILM_H
  assert frame_bytes == FILM_FRAME_BYTES

  pal_u8 = np.zeros((16, 3), dtype=np.uint8)
  for i, c in enumerate(pal_0bgr):
    pal_u8[i, 0] = (c & 15) * 17
    pal_u8[i, 1] = ((c >> 4) & 15) * 17
    pal_u8[i, 2] = ((c >> 8) & 15) * 17

  def unpack(raw, lw, lh):
    arr = np.frombuffer(raw, dtype=np.uint8).reshape(lh, lw // 2)
    idx = np.empty((lh, lw), dtype=np.uint8)
    idx[:, 0::2] = arr & 0x0F
    idx[:, 1::2] = arr >> 4
    return pal_u8[idx]

  l0_list, l1_list, l2_list = [], [], []
  for i in range(nframe):
    off = at_frames + i * frame_bytes
    l0_list.append(unpack(data[off : off + FILM_LEVEL0_BYTES], 128, 72))
    l1_list.append(unpack(data[off + FILM_LEVEL0_BYTES : off + FILM_LEVEL0_BYTES + FILM_LEVEL1_BYTES], 64, 36))
    l2_list.append(unpack(data[off + FILM_LEVEL0_BYTES + FILM_LEVEL1_BYTES : off + frame_bytes], 32, 18))

  return {
      "width": w,
      "height": h,
      "frames": nframe,
      "ticks": ticks,
      "palette": pal_0bgr,
      "pal_u8": pal_u8,
      "l0": l0_list,
      "l1": l1_list,
      "l2": l2_list,
  }


def render_film_strip(flm_path, out_png, step=8):
  """Render an inspection strip strictly from the packed .flm file: large tiles + 40x22 distant wall row."""
  flm = load_film(flm_path)
  n = flm["frames"]
  # Sample ~12 evenly spaced frames across the film (skipping only first dark leader frames if needed).
  indices = list(range(0, n, max(1, step)))
  if indices[-1] != n - 1:
    indices.append(n - 1)
  if len(indices) > 15:
    indices = [int(round(i * (n - 1) / 14.0)) for i in range(15)]

  cols = 5
  rows = (len(indices) + cols - 1) // cols
  tw, th = 256, 144  # 2x crisp of 128x72
  pad = 10
  lbl_h = 18
  hdr_h = 46

  # Bottom strip: exact 40x22 distant-wall view (from level 1/2, native 1x + 2x crisp).
  small_w, small_h = 40, 22
  small_row_h = small_h * 2 + small_h + lbl_h + 24

  sheet_w = max(cols * (tw + pad) + pad, len(indices) * (small_w * 2 + 6) + pad * 2)
  sheet_h = hdr_h + rows * (th + lbl_h + pad) + small_row_h + 44

  canvas = Image.new("RGB", (sheet_w, sheet_h), (18, 18, 24))
  draw = ImageDraw.Draw(canvas)
  draw.rectangle((0, 0, sheet_w, hdr_h - 4), fill=(30, 30, 42))
  dur = n * flm["ticks"] / 60.0
  title = f"OVERDRIVE 2 FILM: {flm_path.split('/')[-1]}  |  128x72 + 64x36 + 32x18  |  {n} frames @ {flm['ticks']}t ({dur:.1f}s)"
  draw.text((12, 14), title, fill=(238, 232, 210))

  # Palette swatches on header right.
  px0 = sheet_w - 16 * 16 - 16
  for i in range(16):
    c = tuple(int(v) for v in flm["pal_u8"][i])
    draw.rectangle((px0 + i * 16, 10, px0 + i * 16 + 14, 32), fill=c, outline=(70, 70, 82))

  # Large 2x tiles (from level 0: 128x72).
  y = hdr_h + pad
  for r in range(rows):
    x = pad
    for c in range(cols):
      k = r * cols + c
      if k >= len(indices):
        break
      fi = indices[k]
      im = Image.fromarray(flm["l0"][fi], mode="RGB").resize((tw, th), Image.NEAREST)
      canvas.paste(im, (x, y))
      draw.rectangle((x, y, x + tw - 1, y + th - 1), outline=(72, 74, 90))
      draw.text((x + 4, y + th + 2), f"f{fi:03d} ({fi * flm['ticks'] / 60.0:.1f}s)", fill=(205, 208, 224))
      x += tw + pad
    y += th + lbl_h + pad

  # Distant-wall readability strip at 40 x 22 (sampled from level 1 = 64x36, box-scaled to 40x22).
  draw.text((pad, y + 2), "40x22 distant-wall readability (top: native 40x22; bottom: 2x crisp):", fill=(225, 212, 175))
  y += 22
  x = pad
  for fi in indices:
    im_s = Image.fromarray(flm["l1"][fi], mode="RGB").resize((small_w, small_h), Image.BILINEAR)
    canvas.paste(im_s, (x, y))
    draw.rectangle((x, y, x + small_w - 1, y + small_h - 1), outline=(70, 70, 85))
    im_2x = im_s.resize((small_w * 2, small_h * 2), Image.NEAREST)
    canvas.paste(im_2x, (x, y + small_h + 6))
    draw.rectangle((x, y + small_h + 6, x + small_w * 2 - 1, y + small_h * 3 + 5), outline=(70, 70, 85))
    x += small_w * 2 + 6

  canvas.save(out_png)


def render_film_gif(flm_path, out_gif, scale=2):
  """Export a packed .flm file as an animated 12 fps GIF for motion inspection."""
  flm = load_film(flm_path)
  dur_ms = int(round(1000.0 * flm["ticks"] / 60.0))
  imgs = [
      Image.fromarray(fr, mode="RGB").resize((128 * scale, 72 * scale), Image.NEAREST)
      for fr in flm["l0"]
  ]
  imgs[0].save(out_gif, save_all=True, append_images=imgs[1:], duration=dur_ms, loop=0)
