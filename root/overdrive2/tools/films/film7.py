"""Build wall film 7 (muted morning colour, 112 frames @ 12 fps)."""

import math
import numpy as np
from _cine import (
    RENDER_W, RENDER_H, PAL_MORNING,
    make_grid, smoothstep_s, smootherstep_s, lerp,
    handheld_cam, solve_ik2,
    smin, sd_circle, sd_ellipse, sd_capsule, sd_rbox,
    paint_layer, paint_flat, add_glow, encode_film,
)


def _sd_polygon(X, Y, pts):
  """Signed distance to a 2D closed polygon (negative inside, positive outside)."""
  n = len(pts)
  d2 = np.full_like(X, 1e9, dtype=np.float64)
  inside = np.zeros_like(X, dtype=bool)
  for i in range(n):
    x0, y0 = pts[i]
    x1, y1 = pts[(i + 1) % n]
    ex, ey = x1 - x0, y1 - y0
    wx, wy = X - x0, Y - y0
    denom = ex * ex + ey * ey
    t = np.clip((wx * ex + wy * ey) / max(denom, 1e-12), 0.0, 1.0)
    dx, dy = wx - ex * t, wy - ey * t
    d2 = np.minimum(d2, dx * dx + dy * dy)
    cond = ((y0 <= Y) & (Y < y1)) | ((y1 <= Y) & (Y < y0))
    # Crossings to the right of (X, Y) along +X ray.
    dy_e = y1 - y0
    if abs(dy_e) > 1e-12:
      x_cross = x0 + (Y - y0) * ex / dy_e
      inside ^= cond & (X < x_cross)
  d = np.sqrt(d2)
  return np.where(inside, -d, d)


def _render_frame(fi, n_scene):
  """Render one 256x144 muted morning-colour frame of film 7."""
  cx, cy, tilt = handheld_cam(fi, seed=707, amp=0.008, tilt=0.25)
  X, Y = make_grid(RENDER_W, RENDER_H, cam_x=cx, cam_y=cy, zoom=1.0, tilt_deg=tilt)

  # --- Dawn sky gradient over the calm coastal sea (muted morning colour!) ---
  sky_t = np.clip((Y - 0.18) / 0.85, 0.0, 1.0)
  sky_hor = np.array([0.92, 0.78, 0.68])   # soft dawn rose-gold
  sky_top = np.array([0.74, 0.80, 0.88])   # cool pale morning sky
  buf = sky_hor[None, None, :] * (1.0 - sky_t[..., None]) + sky_top[None, None, :] * sky_t[..., None]

  # Calm coastal sea band below horizon (Y in [-0.18, +0.18]).
  sea_mask = (Y < 0.18) & (Y >= -0.22)
  sea_col = np.array([0.36, 0.46, 0.56])
  buf[sea_mask] = sea_col
  # Soft pale morning shimmer across the sea.
  shimmer = sea_mask & (np.abs(X + 0.85) < 0.55) & (np.sin(Y * 46.0) > 0.2)
  buf[shimmer] = np.array([0.82, 0.78, 0.70])

  # Hard shoulder road asphalt (left/mid) and muted morning grass verge (right/foreground)!
  paint_flat(buf, Y + 0.22, (0.34, 0.34, 0.36), alpha=0.98, blur=0.015)
  # White shoulder road edge line.
  paint_flat(buf, np.abs(Y + 0.44 - (X + 0.2) * 0.12) - 0.022, (0.78, 0.78, 0.74), alpha=0.82, blur=0.012)
  # Gentle green grassy coastal verge on lower-right foreground!
  d_grass = Y + 0.54 - 0.16 * np.clip(X + 0.5, 0.0, 2.5)
  paint_flat(buf, d_grass, (0.26, 0.38, 0.24), alpha=0.98, blur=0.025)

  # --- Distant quiet people standing at a respectful distance, hats held down in their hands ---
  # Placed along the far right verge; nobody comes nearer!
  bystanders = [
      (0.76, -0.04, 0.78),
      (1.06, -0.02, 0.82),
      (1.36, -0.05, 0.80),
      (1.58, -0.08, 0.76),
  ]
  for bx, by, sc in bystanders:
    d_p = smin(
        sd_ellipse(X, Y, bx, by - 0.04 * sc, 0.10 * sc, 0.24 * sc),
        sd_circle(X, Y, bx, by + 0.26 * sc, 0.078 * sc),
        0.03 * sc,
    )
    # Legs.
    d_p = np.minimum(d_p, sd_capsule(X, Y, bx - 0.035 * sc, by - 0.24 * sc, bx - 0.04 * sc, by - 0.46 * sc, 0.035 * sc))
    d_p = np.minimum(d_p, sd_capsule(X, Y, bx + 0.035 * sc, by - 0.24 * sc, bx + 0.04 * sc, by - 0.46 * sc, 0.035 * sc))
    paint_layer(buf, d_p, (0.16, 0.17, 0.20), light_dir=(-0.6, 0.6, 0.5), thickness=0.08, rim=0.22)
    # Hat held quietly down in front of their waist.
    paint_layer(buf, sd_ellipse(X, Y, bx - 0.05 * sc, by - 0.08 * sc, 0.068 * sc, 0.038 * sc),
                (0.28, 0.24, 0.22), light_dir=(-0.6, 0.6, 0.5), thickness=0.04)

  # --- Seven parked quietly on the hard shoulder (exact side outline of `seven.py`) ---
  car_x, car_y = -0.68, -0.34
  sc_c = 0.375
  ground_y = car_y - 0.31
  def sx(xm): return car_x - xm * sc_c
  def sy(zm): return ground_y + zm * sc_c

  door_open = smootherstep_s(42, 52, fi)
  blanket_on = smootherstep_s(56, 68, fi)
  lamps_on = 1.0 - smootherstep_s(88, 93, fi)

  # Soft ground shadow under car.
  paint_flat(buf, sd_ellipse(X, Y, car_x, ground_y + 0.02, 0.86, 0.09), (0.12, 0.12, 0.14), alpha=0.68, blur=0.04)

  # Low fastback wedge silhouette taken directly from `seven.py` slices & greenhouse.
  hull_pts = [
      (sx(2.18), sy(0.23)),    # front chin
      (sx(2.18), sy(0.58)),    # low wedge nose
      (sx(1.48), sy(0.72)),    # long sweeping bonnet crest
      (sx(0.54), sy(0.77)),    # A-pillar cowl
      (sx(0.04), sy(1.19)),    # raked windscreen top
      (sx(-0.78), sy(1.175)),  # fastback roofline rear
      (sx(-1.48), sy(0.81)),   # fastback C-pillar base
      (sx(-2.14), sy(0.84)),   # kicked-up ducktail
      (sx(-2.14), sy(0.27)),   # rear transom bottom
      (sx(-1.58), sy(0.23)),   # rear sill
      (sx(1.48), sy(0.22)),    # front sill
  ]
  d_car = _sd_polygon(X, Y, hull_pts) - 0.010
  paint_layer(buf, d_car, (0.64, 0.22, 0.18), light_dir=(-0.6, 0.7, 0.5), thickness=0.14,
              ambient=0.34, diffuse=0.64, rim=0.28, rim_col=(0.95, 0.86, 0.74), outline=0.011)

  # Right side (-y) faces viewer when nose points left: subtle weathered primer right door panel.
  door_pts = [
      (sx(0.52), sy(0.23)),
      (sx(0.52), sy(0.76)),
      (sx(-0.82), sy(0.79)),
      (sx(-0.82), sy(0.23)),
  ]
  d_door_panel = np.maximum(d_car, _sd_polygon(X, Y, door_pts))
  paint_flat(buf, d_door_panel, (0.44, 0.50, 0.54), alpha=0.82, blur=0.008)
  # Dark low rub-strip and front/rear chin bumpers matching `seven`.
  paint_flat(buf, np.maximum(d_car, np.abs(Y - sy(0.36)) - 0.012), (0.14, 0.14, 0.16), alpha=0.85, blur=0.006)
  paint_flat(buf, sd_rbox(X, Y, sx(-2.18), sy(0.33), 0.04, 0.025, rad=0.008), (0.14, 0.14, 0.16), alpha=0.95)
  paint_flat(buf, sd_rbox(X, Y, sx(2.21), sy(0.31), 0.04, 0.022, rad=0.008), (0.14, 0.14, 0.16), alpha=0.95)

  # Fastback side window glass (raked A-pillar, slim B-pillar, fastback C-pillar).
  win_pts = [
      (sx(0.45), sy(0.81)),
      (sx(0.06), sy(1.14)),
      (sx(-0.75), sy(1.13)),
      (sx(-1.30), sy(0.83)),
  ]
  d_win = _sd_polygon(X, Y, win_pts)
  paint_flat(buf, d_win, (0.56, 0.64, 0.72), alpha=0.84, blur=0.010)
  # Slim dark B-pillar dividing front door glass from rear quarter glass.
  b_pil = sd_capsule(X, Y, sx(-0.32), sy(0.80), sx(-0.36), sy(1.14), 0.011)
  paint_flat(buf, np.maximum(d_win - 0.004, b_pil), (0.16, 0.16, 0.18), alpha=0.90, blur=0.006)

  # Open car door swinging gently outward (dark interior visible behind it!).
  if door_open > 0.02:
    paint_flat(buf, sd_rbox(X, Y, sx(-0.18), sy(0.64), 0.18 * door_open, 0.11, rad=0.02),
               (0.12, 0.11, 0.13), alpha=0.90)
    dx_d = sx(0.46) + 0.06 - 0.16 * door_open
    paint_layer(buf, sd_rbox(X, Y, dx_d, sy(0.56), 0.045 + 0.10 * door_open, 0.13, rad=0.02),
                (0.46, 0.50, 0.54), light_dir=(-0.6, 0.7, 0.5), thickness=0.06, outline=0.011)

  # Warm folded tan/cream blanket spread gently inside/across the open car seat!
  if blanket_on > 0.02:
    d_bl = sd_rbox(X, Y, sx(-0.16), sy(0.62), 0.15 * blanket_on, 0.075 * blanket_on, rad=0.02)
    paint_layer(buf, d_bl, (0.78, 0.64, 0.46), light_dir=(-0.5, 0.7, 0.5), thickness=0.06, rim=0.22)

  # Two dark wheels with crisp pale alloy rims at `seven`'s exact wheelbase (front +1.32, rear -1.28).
  wheel_fx = sx(1.32)
  wheel_rx = sx(-1.28)
  wheel_y = sy(0.36)
  for wx, wr in ((wheel_fx, 0.135), (wheel_rx, 0.140)):
    paint_flat(buf, sd_circle(X, Y, wx, wheel_y + 0.015, wr + 0.022), (0.10, 0.10, 0.12), alpha=0.92, blur=0.008)
    paint_layer(buf, sd_circle(X, Y, wx, wheel_y, wr), (0.12, 0.12, 0.14), thickness=0.06)
    paint_flat(buf, sd_circle(X, Y, wx, wheel_y, wr * 0.58), (0.68, 0.68, 0.70), alpha=0.92)

  # Low wedge headlights (left nose) & signature horizontal red tail slit (right rear)!
  if lamps_on > 0.02:
    add_glow(buf, X, Y, sx(2.24), sy(0.49), 0.34, (1.0, 0.94, 0.74), strength=0.80 * lamps_on)
    paint_flat(buf, sd_rbox(X, Y, sx(2.16), sy(0.49), 0.055, 0.026, rad=0.008), (1.0, 0.98, 0.88), alpha=lamps_on)
    # Wide horizontal red tail slit wrapping just around the kicked-up rear corner.
    add_glow(buf, X, Y, sx(-2.18), sy(0.70), 0.22, (0.98, 0.26, 0.20), strength=0.68 * lamps_on)
    paint_flat(buf, sd_rbox(X, Y, sx(-2.06), sy(0.70), 0.070, 0.022, rad=0.006), (1.0, 0.32, 0.22), alpha=lamps_on)
  else:
    # Unlit dark smoked rear tail slit still visible in the morning light!
    paint_flat(buf, sd_rbox(X, Y, sx(-2.06), sy(0.70), 0.070, 0.022, rad=0.006), (0.30, 0.12, 0.12), alpha=0.92)

  # --- Young Woman walking calmly through the people -> opening door -> spreading blanket -> sitting by wheel! ---
  walk_t = smootherstep_s(14, 42, fi)
  to_wheel = smootherstep_s(68, 78, fi)
  sit_t = smootherstep_s(76, 88, fi)

  # Position along her quiet journey.
  if fi < 44:
    yx = lerp(1.18, car_x + 0.26, walk_t)
    yy = lerp(-0.14, -0.34, walk_t) + abs(math.sin(fi * 0.55)) * 0.028 * (1.0 - smoothstep_s(38, 43, fi)) * smoothstep_s(14, 18, fi)
    y_sc = lerp(0.84, 1.0, walk_t)
  else:
    yx = lerp(car_x + 0.26, wheel_rx + 0.16, to_wheel)
    yy = lerp(-0.34, wheel_y - 0.02, sit_t)
    y_sc = 1.0

  # Sitting pose: back resting peacefully against the rear wheel, knees drawn up on the green grass!
  head_x = yx - 0.03 * sit_t
  head_y = yy + lerp(0.36, 0.17, sit_t) * y_sc
  torso_y = yy + lerp(0.05, -0.03, sit_t) * y_sc

  d_coat = sd_ellipse(X, Y, yx, torso_y, 0.13 * y_sc, lerp(0.24, 0.16, sit_t) * y_sc)
  if sit_t > 0.25:
    # Drawn-up knees sitting in the grass beside the wheel!
    k_t = smoothstep_s(0.25, 1.0, sit_t)
    d_legs = smin(
        sd_capsule(X, Y, yx + 0.04, torso_y - 0.10, yx + 0.22 * k_t, torso_y - 0.06, 0.065),
        sd_capsule(X, Y, yx + 0.22 * k_t, torso_y - 0.06, yx + 0.28 * k_t, torso_y - 0.22, 0.055),
        0.04,
    )
    d_coat = smin(d_coat, d_legs, 0.04)
  else:
    # Gentle walking stride legs.
    stride = math.sin(fi * 0.55) * 0.08 * smoothstep_s(14, 18, fi) * (1.0 - smoothstep_s(38, 43, fi))
    d_legs = np.minimum(
        sd_capsule(X, Y, yx - 0.03 * y_sc, yy - 0.14 * y_sc, yx - (0.03 + stride) * y_sc, yy - 0.42 * y_sc, 0.045 * y_sc),
        sd_capsule(X, Y, yx + 0.03 * y_sc, yy - 0.14 * y_sc, yx + (0.03 + stride) * y_sc, yy - 0.42 * y_sc, 0.045 * y_sc),
    )
    d_coat = smin(d_coat, d_legs, 0.03)

  d_hair = sd_ellipse(X, Y, head_x + 0.02 * y_sc, head_y + 0.02 * y_sc, 0.115 * y_sc, 0.11 * y_sc)
  d_head = sd_circle(X, Y, head_x, head_y, 0.092 * y_sc)

  paint_layer(buf, d_coat, (0.24, 0.28, 0.34), light_dir=(-0.6, 0.7, 0.5), thickness=0.10, rim=0.30,
              rim_col=(0.95, 0.88, 0.76))
  paint_layer(buf, d_hair, (0.16, 0.13, 0.12), light_dir=(-0.6, 0.7, 0.5), thickness=0.08, rim=0.25)
  paint_layer(buf, d_head, (0.82, 0.68, 0.56), light_dir=(-0.6, 0.7, 0.5), thickness=0.08, rim=0.20)

  # Her arm reaching forward cleanly while opening the door / spreading the blanket!
  reach = smootherstep_s(42, 48, fi) * (1.0 - smootherstep_s(66, 72, fi))
  if reach > 0.05:
    sh_x, sh_y = yx - 0.06, torso_y + 0.14
    tx = lerp(yx - 0.10, car_x + 0.06, reach)
    ty = lerp(torso_y - 0.04, car_y + 0.04, reach)
    paint_layer(buf, sd_capsule(X, Y, sh_x, sh_y, tx, ty, 0.046, 0.040),
                (0.76, 0.64, 0.52), light_dir=(-0.6, 0.7, 0.5), thickness=0.05)

  return np.clip(buf, 0.0, 1.0)


def build(out_path):
  """Render and encode film 7 into out_path (muted morning colour!)."""
  n_scene = 102
  frames = [_render_frame(fi, n_scene) for fi in range(n_scene)]
  return encode_film(
      frames, PAL_MORNING, out_path, monochrome=False,
      add_leader=True, leader_frames=10, seed=77,
      grain=0.024, flicker=0.020, tail_white=4,
  )
