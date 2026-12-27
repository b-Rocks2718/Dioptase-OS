"""Build wall film 4 (blue-black night cinema, 104 frames @ 12 fps)."""

import math
import numpy as np
from _cine import (
    RENDER_W, RENDER_H, PAL_BLUEBLACK,
    make_grid, smoothstep_s, smootherstep_s, ease_out_back_s, lerp,
    handheld_cam, solve_ik2,
    smin, sd_circle, sd_ellipse, sd_capsule, sd_rbox, sd_stroke_polyline,
    paint_layer, paint_flat, add_glow, paint_simple_face, encode_film,
)


def _render_frame(fi, n_scene):
  """Render one 256x144 blue-black night frame of film 4 (bonnet view through windscreen)."""
  cx, cy, tilt = handheld_cam(fi, seed=404, amp=0.012, tilt=0.40)
  # Subtle road vibration bumpiness!
  road_vib = math.sin(fi * 1.45) * 0.008 + math.cos(fi * 2.3) * 0.005
  X, Y = make_grid(RENDER_W, RENDER_H, cam_x=cx, cam_y=cy + road_vib, zoom=1.0, tilt_deg=tilt)

  # Deep blue-black night interior backdrop.
  buf = np.full((RENDER_H, RENDER_W, 3), 0.07, dtype=np.float64)

  # Passing overhead road-lamp light wave sweeping across the cabin every 14 frames!
  lamp_phase = (fi % 14) / 14.0
  # Lamp sweeps diagonally from upper-right across both faces to lower-left!
  lx_wave = lerp(1.9, -1.9, lamp_phase)
  ly_wave = lerp(1.1, -0.7, lamp_phase)
  # Lamp brightness envelope: bright wash as each streetlamp passes overhead!
  lamp_env = math.sin(lamp_phase * math.pi) ** 1.4
  # Directional key light vector moves with the passing overhead road lamp!
  key_dir = (lerp(0.75, -0.75, lamp_phase), lerp(0.85, 0.25, lamp_phase), 0.55)

  # Subtle seat headrests & rear window glow behind the two figures.
  paint_layer(buf, sd_rbox(X, Y, -0.60, -0.18, 0.34, 0.56, rad=0.14), 0.16, light_dir=key_dir, thickness=0.2)
  paint_layer(buf, sd_rbox(X, Y, 0.62, -0.18, 0.34, 0.56, rad=0.14), 0.16, light_dir=key_dir, thickness=0.2)

  # --- Acting beats ---
  look_over = smootherstep_s(18, 28, fi) * (1.0 - 0.55 * smootherstep_s(40, 50, fi))
  d_laugh = smootherstep_s(22, 32, fi)
  hands_up = ease_out_back_s(30, 44, fi, overshoot=0.45)
  eyes_shut = smootherstep_s(38, 46, fi)

  # Steering wheel turns on its own while her hands are folded behind her head!
  if fi < 40:
    wheel_ang = math.sin(fi * 0.18) * 0.12
  else:
    # Clear autonomous smooth left -> right -> left steering rotations!
    t_w = (fi - 40) / 14.0
    wheel_ang = math.sin(t_w * math.pi) * 0.72

  # Navigator notices wheel turning -> grabs roof with right hand, clutches pad with left, then laughs too!
  nav_notice = smootherstep_s(42, 50, fi)
  nav_grab = ease_out_back_s(47, 57, fi, overshoot=0.50)
  nav_laugh = smootherstep_s(70, 82, fi)

  # --- Driver (left side, x ~ -0.58) ---
  dx = -0.58 + 0.03 * look_over
  dy = -0.10 + 0.03 * hands_up + 0.02 * math.sin(fi * 0.7) * d_laugh
  dhx = dx + 0.04 * look_over
  dhy = dy + 0.34 + 0.04 * hands_up

  # Swept hair & coat shoulders.
  d_dhair = smin(
      sd_ellipse(X, Y, dhx - 0.02, dhy + 0.04, 0.31, 0.28),
      sd_ellipse(X, Y, dhx - 0.14, dhy - 0.12, 0.22, 0.22),
      0.08,
  )
  d_dbody = sd_ellipse(X, Y, dx, dy - 0.26, 0.38, 0.42)
  d_dhead = smin(
      sd_ellipse(X, Y, dhx, dhy, 0.225, 0.255),
      sd_capsule(X, Y, dhx, dhy - 0.18, dx, dy + 0.02, 0.09),
      0.05,
  )

  # Driver's raised elbows & arms folded behind her head: wide unmistakable diamond-wing silhouette!
  if hands_up > 0.25:
    t_el = smootherstep_s(0.25, 1.0, hands_up)
    for sgn in (-1.0, 1.0):
      sh_x, sh_y = dx + sgn * 0.24, dy - 0.04
      # Explicit wide flared elbow + forearm curving cleanly behind the head!
      elx = lerp(sh_x + sgn * 0.12, dx + sgn * 0.56, t_el)
      ely = lerp(sh_y - 0.14, dhy + 0.10, t_el)
      hx = lerp(sh_x + sgn * 0.08, dhx + sgn * 0.12, t_el)
      hy = lerp(sh_y - 0.26, dhy + 0.08, t_el)
      d_a = smin(sd_capsule(X, Y, sh_x, sh_y, elx, ely, 0.082, 0.070),
                 sd_capsule(X, Y, elx, ely, hx, hy, 0.070, 0.058), 0.04)
      paint_layer(buf, d_a, 0.52 + 0.26 * lamp_env, light_dir=key_dir, thickness=0.10, rim=0.50)

  paint_layer(buf, d_dbody, 0.24 + 0.14 * lamp_env, light_dir=key_dir, thickness=0.22, rim=0.35)
  paint_layer(buf, d_dhair, 0.14 + 0.08 * lamp_env, light_dir=key_dir, thickness=0.18, rim=0.38)
  paint_layer(buf, d_dhead, 0.56 + 0.34 * lamp_env, light_dir=key_dir, thickness=0.18,
              ambient=0.32, diffuse=0.68, rim=0.32)
  paint_flat(buf, sd_ellipse(X, Y, dhx - 0.02, dhy + 0.19, 0.21, 0.09), 0.12 + 0.06 * lamp_env, blur=0.015)

  # Driver face: looks over -> shuts eyes tightly & beams with joy!
  paint_simple_face(
      buf, X, Y, dhx, dhy, 0.23,
      look_x=0.52 * look_over,
      look_y=0.05 + 0.18 * hands_up,
      eyes_closed=(eyes_shut > 0.45),
      smile=0.15 + 0.85 * d_laugh,
      ink=(0.06, 0.06, 0.10),
  )

  # --- Navigator (right side, x ~ +0.62) ---
  nx = 0.62 - 0.04 * nav_notice + 0.03 * nav_laugh
  ny = -0.12 + 0.02 * math.sin(fi * 0.8) * nav_laugh
  nhx = nx - 0.04 * nav_notice
  nhy = ny + 0.36

  d_nbody = sd_ellipse(X, Y, nx, ny - 0.26, 0.38, 0.42)
  d_nhair = sd_ellipse(X, Y, nhx + 0.02, nhy + 0.07, 0.24, 0.22)
  d_nhead = smin(
      sd_ellipse(X, Y, nhx, nhy, 0.22, 0.245),
      sd_capsule(X, Y, nhx, nhy - 0.18, nx, ny + 0.02, 0.09),
      0.05,
  )
  paint_layer(buf, d_nbody, 0.22 + 0.12 * lamp_env, light_dir=key_dir, thickness=0.22, rim=0.30)
  paint_layer(buf, d_nhair, 0.26 + 0.12 * lamp_env, light_dir=key_dir, thickness=0.16, rim=0.30)
  paint_layer(buf, d_nhead, 0.54 + 0.34 * lamp_env, light_dir=key_dir, thickness=0.18,
              ambient=0.30, diffuse=0.68, rim=0.30)
  paint_simple_face(
      buf, X, Y, nhx, nhy, 0.22,
      look_x=-0.55 * nav_notice,
      look_y=0.08 * nav_laugh - 0.10 * (1.0 - nav_notice),
      eyes_closed=(nav_laugh > 0.65),
      smile=0.10 + 0.85 * nav_laugh,
      surprise=nav_notice * (1.0 - nav_laugh),
      ink=(0.06, 0.06, 0.10),
  )

  # Navigator's right arm (viewer-right side): resting naturally down -> shooting UP to grip the roof handle!
  n_sh_r = (nx + 0.26, ny - 0.02)
  roof_tgt = (lerp(nx + 0.28, nx + 0.40, nav_grab), lerp(ny - 0.46, 0.80, nav_grab))
  (elx, ely), (hx, hy) = solve_ik2(n_sh_r[0], n_sh_r[1], roof_tgt[0], roof_tgt[1], 0.42, 0.44, bend=-1.0)
  d_narm_r = smin(sd_capsule(X, Y, n_sh_r[0], n_sh_r[1], elx, ely, 0.08, 0.068),
                  sd_capsule(X, Y, elx, ely, hx, hy, 0.068, 0.058), 0.04)
  d_narm_r = smin(d_narm_r, sd_circle(X, Y, hx, hy, 0.082), 0.02)
  paint_layer(buf, d_narm_r, 0.50 + 0.26 * lamp_env, light_dir=key_dir, thickness=0.09, rim=0.42)
  # Roof grab-handle bar right where their hand clutches!
  paint_flat(buf, sd_capsule(X, Y, nx + 0.24, 0.82, nx + 0.56, 0.82, 0.024), 0.30 + 0.20 * lamp_env)

  # Navigator's bright white route-notes pad clutched in their other hand!
  pad_x = lerp(nx - 0.22, nx - 0.12, nav_grab)
  pad_y = lerp(-0.46, -0.22, nav_grab)
  pad_ang = lerp(0.18, -0.14, nav_grab)
  d_pad = sd_rbox(X, Y, pad_x, pad_y, 0.20, 0.24, rad=0.02, ang=pad_ang)
  paint_layer(buf, d_pad, 0.74 + 0.24 * lamp_env, light_dir=key_dir, thickness=0.06, rim=0.25, outline=0.015)
  # Crisp dark handwritten pace-note lines on the pad!
  for ly in (-0.10, 0.0, 0.10):
    paint_flat(buf, sd_capsule(X, Y, pad_x - 0.11, pad_y + ly, pad_x + 0.10, pad_y + ly, 0.014), 0.22, alpha=0.65)
  # Hand clutching the pad edge.
  paint_layer(buf, sd_circle(X, Y, pad_x - 0.16, pad_y - 0.04, 0.078),
              0.56 + 0.28 * lamp_env, light_dir=key_dir, thickness=0.08)

  # --- Big Steering Wheel in Lower-Left Foreground (turns cleanly by itself!) ---
  wx_c, wy_c, wr = -0.58, -0.60, 0.36
  d_ring = np.abs(sd_circle(X, Y, wx_c, wy_c, wr)) - 0.042
  # Three wheel spokes + bright top-center rally tape strip so rotation is UNMISTAKABLE at 40x22!
  d_hub = sd_circle(X, Y, wx_c, wy_c, 0.095)
  d_sp = d_hub
  for a_off in (math.pi * 0.5, math.pi * 1.18, math.pi * 1.82):
    a = wheel_ang + a_off
    d_sp = np.minimum(d_sp, sd_capsule(X, Y, wx_c, wy_c, wx_c + math.cos(a) * wr, wy_c + math.sin(a) * wr, 0.032))
  d_wheel = np.minimum(d_ring, d_sp)
  paint_layer(buf, d_wheel, 0.28 + 0.18 * lamp_env, light_dir=key_dir, thickness=0.06, rim=0.45)
  # Bright white top-dead-center wheel marker (rotates dramatically when wheel steers itself!).
  a_top = wheel_ang + math.pi * 0.5
  mx, my = wx_c + math.cos(a_top) * wr, wy_c + math.sin(a_top) * wr
  paint_flat(buf, sd_circle(X, Y, mx, my, 0.056), 0.96, alpha=0.95)

  # Driver's hands gripping the wheel BEFORE she lifts them off (f 0..34)!
  if hands_up < 0.45:
    lift_y = hands_up * 0.65
    for sgn in (-1.0, 1.0):
      a_h = wheel_ang + math.pi * 0.5 + sgn * 0.62
      hx = wx_c + math.cos(a_h) * wr
      hy = wy_c + math.sin(a_h) * wr + lift_y
      paint_layer(buf, sd_circle(X, Y, hx, hy, 0.082),
                  0.62 + 0.28 * lamp_env, light_dir=key_dir, thickness=0.08, rim=0.35)

  # --- Windscreen Frame, Roof Header, Dashboard Top, and Passing Road-Lamp Glare ---
  # Roof header & side A-pillars framing the bonnet-camera shot.
  d_frame = np.minimum(
      -(Y - 0.86),
      np.minimum(
          sd_capsule(X, Y, -1.78, -0.95, -1.52, 0.96, 0.12),
          sd_capsule(X, Y, 1.78, -0.95, 1.52, 0.96, 0.12),
      ),
  )
  paint_flat(buf, d_frame, 0.05, alpha=0.96)
  # Bottom dashboard edge + subtle bonnet edge reflection.
  paint_flat(buf, Y + 0.88, 0.08, alpha=0.95, blur=0.02)

  # Sweeping bright streetlamp reflection streak gliding diagonally across the glass & faces!
  add_glow(buf, X, Y, lx_wave, ly_wave, 0.95, 0.52 * lamp_env, strength=0.75)
  # Crisp glass specular streak across windscreen.
  streak_d = np.abs((X - lx_wave * 0.85) * 0.45 + (Y - ly_wave * 0.6) * 0.85) - 0.07
  paint_flat(buf, streak_d, 0.95, alpha=0.22 * lamp_env, blur=0.08)

  return np.clip(buf, 0.0, 1.0)


def build(out_path):
  """Render and encode film 4 into out_path."""
  n_scene = 94
  frames = [_render_frame(fi, n_scene) for fi in range(n_scene)]
  return encode_film(
      frames, PAL_BLUEBLACK, out_path, monochrome=True,
      add_leader=True, leader_frames=10, seed=44,
      grain=0.036, flicker=0.030, tail_white=4,
      hair_pos=(1.54, -0.78),
  )
