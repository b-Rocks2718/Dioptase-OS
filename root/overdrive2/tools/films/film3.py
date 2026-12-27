"""Build wall film 3 (stark black-and-white, 98 frames @ 12 fps)."""

import math
import numpy as np
from _cine import (
    RENDER_W, RENDER_H, PAL_BW,
    make_grid, smoothstep_s, smootherstep_s, lerp,
    handheld_cam,
    smin, sd_circle, sd_ellipse, sd_capsule, sd_rbox,
    paint_layer, paint_flat, add_glow, encode_film,
)


def _sd_letter(X, Y, ch, cx, cy, s):
  """Clean crisp block Snellen-style letter SDF centered at (cx, cy) of half-height s."""
  t = s * 0.24
  lx = X - cx
  ly = Y - cy
  w = s * 0.72
  if ch == "E":
    d = sd_capsule(lx, ly, -w, -s, -w, s, t)
    d = np.minimum(d, sd_capsule(lx, ly, -w, s, w, s, t))
    d = np.minimum(d, sd_capsule(lx, ly, -w, 0.0, w * 0.82, 0.0, t))
    d = np.minimum(d, sd_capsule(lx, ly, -w, -s, w, -s, t))
    return d
  if ch == "F":
    d = sd_capsule(lx, ly, -w, -s, -w, s, t)
    d = np.minimum(d, sd_capsule(lx, ly, -w, s, w, s, t))
    d = np.minimum(d, sd_capsule(lx, ly, -w, 0.05 * s, w * 0.75, 0.05 * s, t))
    return d
  if ch == "P":
    d = sd_capsule(lx, ly, -w, -s, -w, s, t)
    d = np.minimum(d, sd_capsule(lx, ly, -w, s, w * 0.7, s, t))
    d = np.minimum(d, sd_capsule(lx, ly, -w, 0.0, w * 0.7, 0.0, t))
    d = np.minimum(d, sd_capsule(lx, ly, w * 0.7, 0.0, w * 0.7, s, t))
    return d
  if ch == "T":
    d = sd_capsule(lx, ly, -w, s, w, s, t)
    d = np.minimum(d, sd_capsule(lx, ly, 0.0, -s, 0.0, s, t))
    return d
  if ch == "O":
    return np.abs(sd_rbox(lx, ly, 0.0, 0.0, w, s, rad=w * 0.65)) - t
  if ch == "Z":
    d = sd_capsule(lx, ly, -w, s, w, s, t)
    d = np.minimum(d, sd_capsule(lx, ly, w, s, -w, -s, t))
    d = np.minimum(d, sd_capsule(lx, ly, -w, -s, w, -s, t))
    return d
  if ch == "L":
    d = sd_capsule(lx, ly, -w, -s, -w, s, t)
    d = np.minimum(d, sd_capsule(lx, ly, -w, -s, w, -s, t))
    return d
  # D
  d = sd_capsule(lx, ly, -w, -s, -w, s, t)
  d = np.minimum(d, sd_capsule(lx, ly, -w, s, w * 0.4, s, t))
  d = np.minimum(d, sd_capsule(lx, ly, -w, -s, w * 0.4, -s, t))
  d = np.minimum(d, sd_capsule(lx, ly, w * 0.4, s, w * 0.85, 0.45 * s, t))
  d = np.minimum(d, sd_capsule(lx, ly, w * 0.85, 0.45 * s, w * 0.85, -0.45 * s, t))
  d = np.minimum(d, sd_capsule(lx, ly, w * 0.85, -0.45 * s, w * 0.4, -s, t))
  return d


def _render_frame(fi, n_scene):
  """Render one 256x144 stark B&W frame of film 3."""
  cx, cy, tilt = handheld_cam(fi, seed=303, amp=0.008, tilt=0.25)
  X, Y = make_grid(RENDER_W, RENDER_H, cam_x=cx, cam_y=cy, zoom=1.0, tilt_deg=tilt)

  # Dark quiet room surrounding the backlit white letter chart!
  buf = np.full((RENDER_H, RENDER_W, 3), 0.06, dtype=np.float64)

  # Four rows of letters (row 0 = huge E, row 1 = F P, row 2 = T O Z, row 3 = L P E D).
  # Dim timings: bottom row goes dark first, then next, then next, long hold on E, then E closes inward!
  dim_r3 = smootherstep_s(17, 23, fi)
  dim_r2 = smootherstep_s(31, 37, fi)
  dim_r1 = smootherstep_s(45, 51, fi)
  # Long still hold on the lone giant E from f 51..67, then edges close smoothly inward f 67..81, dark beat f 81..86!
  close_e = smootherstep_s(67, 81, fi)

  # Backlit chart rectangle (bright white lightbox inside dark bevelled frame).
  d_frame = sd_rbox(X, Y, 0.0, 0.0, 0.96, 0.88, rad=0.05)
  d_board = sd_rbox(X, Y, 0.0, 0.0, 0.86, 0.78, rad=0.025)
  paint_layer(buf, d_frame, 0.22, light_dir=(0.0, 0.8, 0.6), thickness=0.10, rim=0.20)

  # Per-row backlit bands on the chart so each row truly goes dark when pointed at!
  board_mask = np.clip(0.5 - d_board / 0.012, 0.0, 1.0)
  row_bands = [
      (0.16,  0.80, 1.0),          # Row 0: huge E (bright until inward vignette!)
      (-0.20, 0.16, 1.0 - dim_r1), # Row 1: F P
      (-0.48, -0.20, 1.0 - dim_r2),# Row 2: T O Z
      (-0.80, -0.48, 1.0 - dim_r3),# Row 3: L P E D
  ]
  lit_map = np.zeros_like(X)
  for y0, y1, br in row_bands:
    band = np.clip((Y - y0) / 0.04, 0.0, 1.0) * np.clip((y1 - Y) / 0.04, 0.0, 1.0)
    lit_map = np.maximum(lit_map, band * (0.08 + 0.88 * br))

  # Subtle soft glow around the bright board on the dark wall.
  add_glow(buf, X, Y, 0.0, 0.20, 1.25, 0.22 * (1.0 - 0.85 * close_e), strength=0.6)

  # Paint backlit chart interior!
  buf[:] = buf * (1.0 - board_mask[..., None]) + lit_map[..., None] * board_mask[..., None]

  # Paint crisp black letters onto each row!
  rows_spec = [
      (0.46, 0.22, [("E", 0.0)]),
      (-0.02, 0.12, [("F", -0.26), ("P", 0.26)]),
      (-0.34, 0.085, [("T", -0.34), ("O", 0.0), ("Z", 0.34)]),
      (-0.62, 0.062, [("L", -0.42), ("P", -0.14), ("E", 0.14), ("D", 0.42)]),
  ]
  for ry, sz, items in rows_spec:
    for ch, lx in items:
      d_ch = _sd_letter(X, Y, ch, lx, ry, sz)
      paint_flat(buf, d_ch, 0.04, alpha=0.95, blur=0.010)

  # Closing darkness from the edges inward over the giant E (and the whole board)!
  if close_e > 0.005:
    # Radius shrinks steadily from outside the giant E (1.15) all the way to 0 at (0.0, 0.46)!
    rad_open = lerp(1.18, 0.0, close_e)
    dist_e = np.hypot((X - 0.0) * 0.92, (Y - 0.46) * 1.15)
    dark_mask = np.clip((dist_e - rad_open) / 0.14, 0.0, 1.0)
    dark_mask = dark_mask * dark_mask * (3.0 - 2.0 * dark_mask)
    buf *= (1.0 - dark_mask[..., None] * 0.97)

  # --- Pointer stick & hand moving deliberately up row by row, then resting long on the large E ---
  # Stick target positions (slightly below-right of each row!).
  if fi < 11:
    t = smootherstep_s(0, 11, fi)
    tip_x, tip_y = lerp(1.35, 0.58, t), lerp(-0.88, -0.62, t)
  elif fi < 24:
    tip_x, tip_y = 0.58, -0.62
  elif fi < 38:
    t = smootherstep_s(24, 30, fi)
    tip_x, tip_y = lerp(0.58, 0.50, t), lerp(-0.62, -0.34, t)
  elif fi < 52:
    t = smootherstep_s(38, 44, fi)
    tip_x, tip_y = lerp(0.50, 0.46, t), lerp(-0.34, -0.02, t)
  else:
    # Moves up and RESTS quietly beside the giant E!
    t = smootherstep_s(52, 59, fi)
    tip_x, tip_y = lerp(0.46, 0.30, t), lerp(-0.02, 0.44, t)

  # Hand holding the lower-right end of the long pointer stick.
  hand_x = tip_x + 0.92
  hand_y = tip_y - 0.52
  d_stick = sd_capsule(X, Y, tip_x, tip_y, hand_x, hand_y, 0.018, 0.028)
  d_hand = smin(sd_ellipse(X, Y, hand_x, hand_y, 0.14, 0.11, ang=-0.45),
                sd_capsule(X, Y, hand_x, hand_y, hand_x + 0.45, hand_y - 0.28, 0.085, 0.095), 0.04)
  # Stick & hand darken gently with the final fade so they never float brightly in pitch black.
  vis_s = 1.0 - 0.78 * smootherstep_s(76, 86, fi)
  paint_layer(buf, d_stick, 0.14 * vis_s, light_dir=(-0.5, 0.7, 0.5), thickness=0.03, rim=0.25 * vis_s,
              shadow_offset=(-0.03, -0.04), shadow_strength=0.28 * vis_s)
  paint_layer(buf, d_hand, 0.52 * vis_s, light_dir=(-0.5, 0.7, 0.5), thickness=0.10, rim=0.22 * vis_s)

  return np.clip(buf, 0.0, 1.0)


def build(out_path):
  """Render and encode film 3 into out_path."""
  n_scene = 88
  frames = [_render_frame(fi, n_scene) for fi in range(n_scene)]
  return encode_film(
      frames, PAL_BW, out_path, monochrome=True,
      add_leader=True, leader_frames=10, seed=33,
      grain=0.030, flicker=0.024, tail_white=2,
  )
