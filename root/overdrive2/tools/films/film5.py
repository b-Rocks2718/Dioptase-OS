"""Build wall film 5 (bright sunlit daytime sepia, 104 frames @ 12 fps)."""

import math
import numpy as np
from _cine import (
    RENDER_W, RENDER_H, PAL_SEPIA,
    make_grid, smoothstep_s, smootherstep_s, lerp,
    handheld_cam,
    smin, sd_circle, sd_ellipse, sd_capsule, sd_rbox,
    paint_layer, paint_flat, add_glow, paint_simple_face, encode_film,
)


def _render_overhead(fi, n_a):
  """Shot A: sunlit car park from high above — car circling one lamp post whose shadow sweeps like a clock hand."""
  cx, cy, tilt = handheld_cam(fi, seed=505, amp=0.010, tilt=0.35)
  X, Y = make_grid(RENDER_W, RENDER_H, cam_x=cx, cam_y=cy, zoom=1.0, tilt_deg=tilt)

  # Bright sunlit concrete car park tarmac!
  buf = np.full((RENDER_H, RENDER_W, 3), 0.78, dtype=np.float64)
  # Subtle parking bay lines along the top & bottom edges of the lot.
  for px in (-1.40, -0.95, -0.50, 0.50, 0.95, 1.40):
    paint_flat(buf, sd_capsule(X, Y, px, 0.68, px, 0.98, 0.014), 0.94, alpha=0.55)
    paint_flat(buf, sd_capsule(X, Y, px, -0.68, px, -0.98, 0.014), 0.94, alpha=0.55)

  # Faint circular tyre track ring worn into the sunlit tarmac around the lamp post!
  ring_r = 0.58
  paint_flat(buf, np.abs(np.hypot(X, Y) - ring_r) - 0.055, 0.62, alpha=0.42, blur=0.03)
  # Subtle 12 clock-face tarmac tick marks around the big circle so the clock-hand metaphor sings!
  for k in range(12):
    a = 2.0 * math.pi * k / 12.0
    paint_flat(buf, sd_capsule(X, Y, math.cos(a) * 0.74, math.sin(a) * 0.74,
                               math.cos(a) * 0.84, math.sin(a) * 0.84, 0.012), 0.56, alpha=0.45)

  # Rotating shadow of the central lamp post sweeping cleanly round like the hand of a clock!
  t = fi / float(max(n_a - 1, 1))
  shadow_ang = math.pi * 0.5 - t * math.pi * 1.45
  sx1, sy1 = math.cos(shadow_ang) * 0.88, math.sin(shadow_ang) * 0.88
  paint_flat(buf, sd_capsule(X, Y, 0.0, 0.0, sx1, sy1, 0.042, 0.022), 0.24, alpha=0.72, blur=0.018)
  # Lamp head shadow blob at the tip of the clock hand.
  paint_flat(buf, sd_circle(X, Y, sx1, sy1, 0.075), 0.24, alpha=0.68, blur=0.020)

  # The car driving smoothly round and round in a circle around the central lamp post!
  car_ang = -math.pi * 0.2 + t * math.pi * 2.55
  car_x = math.cos(car_ang) * ring_r
  car_y = math.sin(car_ang) * ring_r
  heading = car_ang + math.pi * 0.5
  # Car shadow offset slightly along the sun direction.
  paint_flat(buf, sd_rbox(X, Y, car_x + 0.05, car_y - 0.05, 0.24, 0.125, rad=0.04, ang=heading),
             0.26, alpha=0.55, blur=0.025)
  # Crisp top-down coupe body + dark glass roof!
  d_car = sd_rbox(X, Y, car_x, car_y, 0.24, 0.12, rad=0.042, ang=heading)
  d_roof = sd_rbox(X, Y, car_x - math.cos(heading) * 0.03, car_y - math.sin(heading) * 0.03,
                   0.11, 0.095, rad=0.025, ang=heading)
  paint_layer(buf, d_car, 0.34, light_dir=(-0.5, 0.6, 0.6), thickness=0.07, rim=0.45, outline=0.012)
  paint_layer(buf, d_roof, 0.72, light_dir=(-0.5, 0.6, 0.6), thickness=0.05, rim=0.25)

  # Central concrete island & tall lamp post cap right in the center!
  paint_layer(buf, sd_circle(X, Y, 0.0, 0.0, 0.11), 0.56, light_dir=(-0.5, 0.6, 0.6), thickness=0.06)
  paint_layer(buf, sd_circle(X, Y, 0.0, 0.0, 0.052), 0.94, light_dir=(-0.5, 0.6, 0.6), thickness=0.04, outline=0.012)

  return np.clip(buf, 0.0, 1.0)


def _render_inside(fi_local, n_b):
  """Shot B: inside the car by day — small hands turning the wheel, large hands hovering beside without touching."""
  cx, cy, tilt = handheld_cam(fi_local + 50, seed=515, amp=0.014, tilt=0.45)
  X, Y = make_grid(RENDER_W, RENDER_H, cam_x=cx, cam_y=cy, zoom=1.0, tilt_deg=tilt)

  # Bright sunlit daytime car park spinning gently outside the windscreen!
  buf = np.full((RENDER_H, RENDER_W, 3), 0.86, dtype=np.float64)
  # Sweeping sunlit horizon & passing lamp post outside the windscreen as the car circles!
  post_x = ((fi_local * 0.14) % 4.4) - 2.2
  paint_flat(buf, np.abs(X - post_x) - 0.045, 0.45, alpha=0.35, blur=0.02)
  paint_flat(buf, Y - 0.24, 0.72, alpha=0.45, blur=0.03)
  # Dark car roof frame & A-pillars.
  paint_flat(buf, -(Y - 0.86), 0.14, alpha=0.95)
  paint_flat(buf, Y + 0.56, 0.24, alpha=0.92, blur=0.02)

  # Steering angle turning smoothly back & forth as the girl steers in joyful circles!
  t = fi_local / float(max(n_b - 1, 1))
  w_ang = 0.55 * math.sin(t * math.pi * 2.2) + 0.25 * math.sin(t * math.pi * 0.8)

  # --- Woman sitting warmly behind & slightly left of the child (smiling down over her!) ---
  wx, wy = -0.24, 0.36
  d_wbody = sd_ellipse(X, Y, wx + 0.08, wy - 0.52, 0.54, 0.50)
  d_whair = sd_ellipse(X, Y, wx - 0.03, wy + 0.18, 0.27, 0.25)
  d_whead = sd_ellipse(X, Y, wx, wy + 0.16, 0.21, 0.23)
  paint_layer(buf, d_wbody, 0.30, light_dir=(0.4, 0.7, 0.55), thickness=0.22, rim=0.28)
  paint_layer(buf, d_whair, 0.14, light_dir=(0.4, 0.7, 0.55), thickness=0.16, rim=0.26)
  paint_layer(buf, d_whead, 0.84, light_dir=(0.4, 0.7, 0.55), thickness=0.16, rim=0.20)
  paint_simple_face(buf, X, Y, wx, wy + 0.16, 0.21, look_x=0.35, look_y=-0.30, smile=0.85)

  # --- Small girl perched happily on her lap (clearly separated right-of-center above wheel!) ---
  gx = 0.14 + math.sin(w_ang) * 0.04
  gy = 0.14
  d_gbody = sd_ellipse(X, Y, gx, gy - 0.28, 0.22, 0.26)
  d_ghair = sd_ellipse(X, Y, gx + 0.01, gy + 0.05, 0.21, 0.19)
  d_ghead = sd_ellipse(X, Y, gx, gy, 0.165, 0.175)
  paint_layer(buf, d_gbody, 0.52, light_dir=(0.4, 0.7, 0.55), thickness=0.14, rim=0.26)
  paint_layer(buf, d_ghair, 0.18, light_dir=(0.4, 0.7, 0.55), thickness=0.14, rim=0.28)
  paint_layer(buf, d_ghead, 0.92, light_dir=(0.4, 0.7, 0.55), thickness=0.14, rim=0.22)
  paint_flat(buf, sd_ellipse(X, Y, gx, gy + 0.11, 0.15, 0.055), 0.18, blur=0.012)
  paint_simple_face(buf, X, Y, gx, gy, 0.17, look_x=w_ang * 0.35, look_y=-0.08, smile=0.80)

  # --- BIG Foreground Steering Wheel (center-bottom: unmistakable star of the shot!) ---
  wc_x, wc_y, wr = 0.0, -0.46, 0.48
  d_ring = np.abs(sd_circle(X, Y, wc_x, wc_y, wr)) - 0.052
  d_sp = sd_circle(X, Y, wc_x, wc_y, 0.11)
  for a_off in (math.pi * 0.5, math.pi * 1.18, math.pi * 1.82):
    a = w_ang + a_off
    d_sp = np.minimum(d_sp, sd_capsule(X, Y, wc_x, wc_y, wc_x + math.cos(a) * wr, wc_y + math.sin(a) * wr, 0.036))
  paint_layer(buf, np.minimum(d_ring, d_sp), 0.16, light_dir=(0.3, 0.8, 0.5), thickness=0.07, rim=0.45)

  # --- TWO SMALL HANDS gripping the wheel rim firmly and turning with it! ---
  for sgn in (-1.0, 1.0):
    a_s = w_ang + math.pi * 0.5 + sgn * 0.52
    shx = wc_x + math.cos(a_s) * wr
    shy = wc_y + math.sin(a_s) * wr
    d_sm = smin(sd_circle(X, Y, shx, shy, 0.078),
                sd_capsule(X, Y, shx, shy, gx + sgn * 0.16, gy - 0.30, 0.048, 0.055), 0.03)
    paint_layer(buf, d_sm, 0.94, light_dir=(0.3, 0.8, 0.5), thickness=0.07, rim=0.25, outline=0.014)

  # --- TWO LARGE PROTECTIVE HANDS hovering clearly OUTSIDE the rim — NOT touching it! ---
  # Warm forearms enter from their OWN side (left hand from -x, right hand from +x) with clear gap!
  for sgn in (-1.0, 1.0):
    # cos(pi/2 + sgn*0.94) has sign -sgn, so side_x = -sgn matches the hand's own side!
    side_x = -sgn
    a_b = math.pi * 0.5 + sgn * 0.94 + w_ang * 0.24
    bhx = wc_x + math.cos(a_b) * (wr + 0.26)
    bhy = wc_y + math.sin(a_b) * (wr + 0.26)
    d_big = smin(
        sd_ellipse(X, Y, bhx, bhy, 0.115, 0.145, ang=-side_x * 0.28),
        sd_capsule(X, Y, bhx + side_x * 0.08, bhy - 0.08, side_x * 1.28, -1.04, 0.082, 0.100),
        0.05,
    )
    paint_layer(buf, d_big, 0.78, light_dir=(0.3, 0.8, 0.5), thickness=0.11, rim=0.35, outline=0.016)

  return np.clip(buf, 0.0, 1.0)


def build(out_path):
  """Render and encode film 5 into out_path."""
  n_a = 44
  n_b = 50
  frames = [_render_overhead(i, n_a) for i in range(n_a)]
  # Single warm 1-frame splice flash between Shot A (above) and Shot B (inside)!
  splice = np.full((RENDER_H, RENDER_W, 3), 0.88, dtype=np.float64)
  frames.append(splice)
  frames.extend(_render_inside(i, n_b) for i in range(n_b))
  return encode_film(
      frames, PAL_SEPIA, out_path, monochrome=True,
      add_leader=True, leader_frames=9, seed=55,
      grain=0.028, flicker=0.026, tail_white=4,
  )
