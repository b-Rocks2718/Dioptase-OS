"""Build wall film 2 (night sepia, 104 frames @ 12 fps)."""

import math
import numpy as np
from _cine import (
    RENDER_W, RENDER_H, PAL_SEPIA_NIGHT,
    make_grid, smoothstep_s, smootherstep_s, ease_out_back_s, lerp,
    handheld_cam, solve_ik2,
    smin, sd_circle, sd_ellipse, sd_capsule, sd_rbox,
    paint_layer, paint_flat, add_glow, paint_simple_face, encode_film,
)


def _render_frame(fi, n_scene):
  """Render one 256x144 night-sepia frame of film 2."""
  cx, cy, tilt = handheld_cam(fi, seed=202, amp=0.016, tilt=0.50)
  # Gentle zoom slightly closer onto her once she climbs onto the sill!
  zoom = 1.0 + 0.14 * smootherstep_s(34, 52, fi)
  cam_x = cx - 0.05 * smootherstep_s(34, 52, fi)
  cam_y = cy + 0.08 * smootherstep_s(34, 52, fi)
  X, Y = make_grid(RENDER_W, RENDER_H, cam_x=cam_x, cam_y=cam_y, zoom=zoom, tilt_deg=tilt)

  # Deep night sky with twin stadium/finish floodlight cones shining down!
  buf = np.full((RENDER_H, RENDER_W, 3), 0.05, dtype=np.float64)
  add_glow(buf, X, Y, -1.25, 0.92, 0.72, 0.44, strength=0.65)
  add_glow(buf, X, Y, 1.25, 0.92, 0.68, 0.36, strength=0.55)
  # Floodlight shaft beams angled down onto the stopped car.
  beam_l = np.abs((X + 1.25) * 0.55 + (Y - 0.92) * 0.35) - 0.32
  paint_flat(buf, beam_l, 0.45, alpha=0.12, blur=0.22)
  # Road surface in lower foreground.
  paint_flat(buf, Y + 0.72, 0.14, alpha=0.85, blur=0.04)

  # --- Background cheering crowd silhouettes jumping & throwing arms up one after another! ---
  crowd_specs = [
      (-1.38, -0.34, 0.15, 0),
      (-1.02, -0.30, 0.16, 4),
      (-0.68, -0.32, 0.15, 8),
      (0.54,  -0.30, 0.16, 6),
      (0.92,  -0.32, 0.16, 11),
      (1.32,  -0.34, 0.15, 15),
  ]
  for px, py, r_h, delay in crowd_specs:
    # Wave of jumping and raised arms starting staggered by `delay`!
    t_c = max(0.0, fi - delay)
    jump = abs(math.sin(t_c * 0.36)) * 0.12 * smoothstep_s(0, 8, t_c) * (1.0 - 0.55 * smootherstep_s(70, 88, fi))
    arms_up = smoothstep_s(delay, delay + 9, fi)
    hy = py + 0.32 + jump
    d_c = smin(sd_ellipse(X, Y, px, py + jump, 0.15, 0.30), sd_circle(X, Y, px, hy, r_h * 0.85), 0.05)
    for sgn in (-1.0, 1.0):
      ay = lerp(py + 0.02, hy + 0.24, arms_up) + math.sin(fi * 0.4 + px * 5.0) * 0.05 * arms_up
      d_c = smin(d_c, sd_capsule(X, Y, px + sgn * 0.12, py + 0.14 + jump, px + sgn * 0.20, ay, 0.048), 0.03)
    paint_layer(buf, d_c, 0.20, light_dir=(0.0, 0.9, 0.4), thickness=0.10, rim=0.38)

  # --- Two hats flying high in joyful arcs across the dark floodlit sky! ---
  for h_start, hx0, hx1, peak_y, spin in ((12, -1.02, -0.76, 0.72, 0.22), (18, 0.92, 0.62, 0.78, -0.25)):
    if h_start <= fi <= h_start + 26:
      t = (fi - h_start) / 26.0
      hx = lerp(hx0, hx1, t)
      hy = -0.05 + 4.0 * peak_y * t * (1.0 - t)
      ang = t * math.pi * 2.2 * (1.0 if spin > 0 else -1.0)
      d_hat = np.minimum(
          sd_rbox(X, Y, hx, hy, 0.11, 0.025, rad=0.01, ang=ang),
          sd_rbox(X, Y, hx - math.sin(ang) * 0.04, hy + math.cos(ang) * 0.04, 0.068, 0.052, rad=0.02, ang=ang),
      )
      paint_layer(buf, d_hat, 0.68, light_dir=(0.0, 0.9, 0.4), thickness=0.06, rim=0.45)

  # --- Stopped car silhouette in lower foreground (door sill she climbs onto!) ---
  d_car = smin(
      sd_rbox(X, Y, -0.35, -0.64, 0.96, 0.24, rad=0.08),
      sd_rbox(X, Y, -0.45, -0.36, 0.48, 0.16, rad=0.06),
      0.06,
  )
  paint_layer(buf, d_car, 0.22, light_dir=(-0.3, 0.9, 0.4), thickness=0.18, rim=0.45)
  # Bright headlights & glowing wheel arches on the stopped car.
  add_glow(buf, X, Y, -1.32, -0.60, 0.34, 0.90, strength=0.60)
  paint_flat(buf, sd_circle(X, Y, -0.96, -0.80, 0.16), 0.10)
  paint_flat(buf, sd_circle(X, Y, 0.26, -0.80, 0.16), 0.10)

  # --- Chequered Finish Flag waving dramatically across upper-left (f 0..34)! ---
  flag_vis = 1.0 - smootherstep_s(26, 36, fi)
  if flag_vis > 0.02:
    wave = math.sin(fi * 0.65) * 0.22
    fx0, fy0 = -1.68, -0.10
    fx1, fy1 = -1.24 + wave * 0.5, 0.66 + wave * 0.3
    paint_flat(buf, sd_capsule(X, Y, fx0, fy0, fx1, fy1, 0.022), 0.72, alpha=flag_vis)
    # Waving chequered cloth attached along upper pole.
    ang_f = math.atan2(fy1 - fy0, fx1 - fx0) - math.pi * 0.5 + wave * 0.5
    fcx = fx1 + math.cos(ang_f) * 0.28
    fcy = fy1 + math.sin(ang_f) * 0.28 - 0.14
    d_flag = sd_rbox(X, Y, fcx, fcy, 0.32, 0.22, rad=0.03, ang=wave * 0.45)
    # Crisp 4x3 black-and-white checks inside the flag!
    chk = ((np.floor((X - fcx + 0.5) / 0.13).astype(np.int32) + np.floor((Y - fcy + 0.5) / 0.13).astype(np.int32)) & 1) == 0
    fcol = np.where(chk[..., None], 0.96, 0.10)
    cov_f = np.clip(0.5 - d_flag / 0.015, 0.0, 1.0) * flag_vis
    buf[:] = buf * (1.0 - cov_f[..., None]) + fcol * cov_f[..., None]

  # --- The Woman climbing onto the sill -> shading eyes -> looking R then L -> starting at touch! ---
  climb = smootherstep_s(14, 34, fi)
  hand_up = smootherstep_s(34, 43, fi) * (1.0 - smootherstep_s(76, 84, fi))
  look_r = smootherstep_s(43, 52, fi) * (1.0 - smootherstep_s(54, 62, fi))
  look_l = smootherstep_s(55, 65, fi) * (1.0 - smootherstep_s(75, 80, fi))
  # Sudden startle jolt when friend touches her right arm from the blind side!
  jolt = math.sin(max(0.0, min(1.0, (fi - 74) / 7.0)) * math.pi) if 74 <= fi <= 81 else 0.0
  snap_r = smootherstep_s(75, 81, fi)

  wx = -0.14 - 0.06 * jolt
  wy = lerp(-0.42, -0.02, climb) + 0.04 * jolt
  whx = wx + 0.04 * look_r - 0.04 * look_l + 0.05 * snap_r - 0.04 * jolt
  why = wy + 0.44 + 0.03 * jolt

  d_wbody = sd_ellipse(X, Y, wx, wy - 0.08, 0.24, 0.38)
  d_whair = smin(sd_ellipse(X, Y, whx, why + 0.04, 0.24, 0.22),
                 sd_circle(X, Y, whx - 0.12, why - 0.06, 0.14), 0.06)
  d_whead = smin(sd_ellipse(X, Y, whx, why, 0.19, 0.21),
                 sd_capsule(X, Y, whx, why - 0.14, wx, wy + 0.16, 0.075), 0.04)

  paint_layer(buf, d_wbody, 0.42, light_dir=(0.1, 0.9, 0.45), thickness=0.18, rim=0.48,
              shadow_offset=(0.0, -0.05), shadow_strength=0.35)
  paint_layer(buf, d_whair, 0.14, light_dir=(0.1, 0.9, 0.45), thickness=0.14, rim=0.40)
  paint_layer(buf, d_whead, 0.86, light_dir=(0.1, 0.9, 0.45), thickness=0.15,
              ambient=0.36, diffuse=0.62, rim=0.28)

  look_dir = 0.65 * look_r - 0.72 * look_l + 0.70 * snap_r
  paint_simple_face(
      buf, X, Y, whx, why, 0.19,
      look_x=look_dir, look_y=-0.04,
      smile=0.20 * (1.0 - hand_up) + 0.25 * smootherstep_s(82, 90, fi),
      surprise=jolt,
      ink=(0.08, 0.06, 0.06),
  )

  # Left arm: relaxed along her side -> rising cleanly to hold a CRISP FLAT HAND across her eyes!
  sh_l = (wx - 0.20, wy + 0.14)
  if hand_up > 0.05:
    brow_tgt = (lerp(wx - 0.25, whx + 0.04 * look_dir, hand_up),
                lerp(wy - 0.28, why + 0.11, hand_up))
    (elx, ely), (hx, hy) = solve_ik2(sh_l[0], sh_l[1], brow_tgt[0], brow_tgt[1], 0.30, 0.30, bend=1.0)
    d_arm_l = smin(sd_capsule(X, Y, sh_l[0], sh_l[1], elx, ely, 0.062, 0.052),
                   sd_capsule(X, Y, elx, ely, hx, hy, 0.052, 0.045), 0.03)
    if hand_up > 0.25:
      d_hand = sd_rbox(X, Y, hx + 0.09 * hand_up, hy + 0.01, 0.13 * hand_up, 0.036, rad=0.018)
      d_arm_l = smin(d_arm_l, d_hand, 0.02)
    paint_layer(buf, d_arm_l, 0.56 + 0.32 * hand_up, light_dir=(0.1, 0.9, 0.45), thickness=0.07, rim=0.35,
                shadow_offset=(0.0, -0.04), shadow_strength=0.30)
  else:
    paint_layer(buf, sd_capsule(X, Y, sh_l[0], sh_l[1], wx - 0.23, wy - 0.24, 0.062, 0.052),
                0.50, light_dir=(0.1, 0.9, 0.45), thickness=0.08, rim=0.32)

  # Her right arm (on the +x side, which she is NOT looking toward!).
  r_arm_x = wx + 0.22
  r_arm_y = wy - 0.08
  paint_layer(buf, sd_capsule(X, Y, wx + 0.18, wy + 0.14, r_arm_x, r_arm_y - 0.12, 0.062, 0.052),
              0.52, light_dir=(0.1, 0.9, 0.45), thickness=0.08, rim=0.35)

  # --- Friend stepping in gently from the RIGHT (+x) to take her by the arm! ---
  fr_in = smootherstep_s(62, 74, fi)
  if fr_in > 0.01:
    fx = lerp(1.18, 0.46, fr_in)
    fy = -0.10
    d_fr = smin(sd_ellipse(X, Y, fx, fy - 0.08, 0.22, 0.38),
                sd_circle(X, Y, fx - 0.02, fy + 0.38, 0.17), 0.06)
    paint_layer(buf, d_fr, 0.34, light_dir=(-0.3, 0.9, 0.4), thickness=0.16, rim=0.44)
    # Friend's reaching hand smoothly taking her right arm at f 74!
    reach = smootherstep_s(68, 75, fi)
    ftx = lerp(fx - 0.18, r_arm_x + 0.02, reach)
    fty = lerp(fy - 0.04, r_arm_y + 0.02, reach)
    d_fa = smin(sd_capsule(X, Y, fx - 0.16, fy + 0.10, ftx, fty, 0.062, 0.050),
                sd_circle(X, Y, ftx, fty, 0.066), 0.02)
    paint_layer(buf, d_fa, 0.80, light_dir=(-0.3, 0.9, 0.4), thickness=0.07, rim=0.35)

  return np.clip(buf, 0.0, 1.0)


def build(out_path):
  """Render and encode film 2 into out_path."""
  n_scene = 94
  frames = [_render_frame(fi, n_scene) for fi in range(n_scene)]
  return encode_film(
      frames, PAL_SEPIA_NIGHT, out_path, monochrome=True,
      add_leader=True, leader_frames=10, seed=22,
      grain=0.036, flicker=0.030, tail_white=4,
      hair_pos=(-1.56, -0.76),
  )
