"""Build wall film 1 (warm 8mm sepia, 102 frames @ 12 fps)."""

import math
import numpy as np
from _cine import (
    RENDER_W, RENDER_H, PAL_SEPIA,
    make_grid, smoothstep_s, smootherstep_s, ease_out_back_s, lerp,
    handheld_cam, solve_ik2,
    smin, sd_circle, sd_ellipse, sd_capsule, sd_rbox, sd_stroke_polyline,
    paint_layer, paint_flat, add_glow, paint_simple_face, encode_film,
)


def _render_frame(fi, n_scene):
  """Render one 256x144 sepia frame of film 1."""
  u = fi / float(max(n_scene - 1, 1))
  cx, cy, tilt = handheld_cam(fi, seed=101, amp=0.015, tilt=0.45)
  # Gentle zoom-in slightly during the second half so the final reaction reads huge!
  zoom = 1.0 + 0.08 * smootherstep_s(0.55, 0.85, u)
  cam_x = cx + 0.14 * smootherstep_s(0.55, 0.85, u)
  X, Y = make_grid(RENDER_W, RENDER_H, cam_x=cam_x, cam_y=cy, zoom=zoom, tilt_deg=tilt)

  # Sunlit yard background (bright warm sky/wall on right, shaded garage interior behind door).
  bg = np.clip(0.84 - 0.14 * Y - 0.10 * np.abs(X - 0.8), 0.45, 0.96)
  buf = np.repeat(bg[..., None], 3, axis=-1)
  # Ground shadow plane at bottom.
  paint_flat(buf, Y + 0.86, 0.42, alpha=0.55, blur=0.05)

  # --- Car door & roofline filling the left side (dark contrasting panel for bright white '7') ---
  d_door = sd_rbox(X, Y, -0.92, -0.26, 0.86, 0.68, rad=0.06)
  d_win = sd_rbox(X, Y, -0.92, 0.64, 0.72, 0.24, rad=0.04)
  d_pillar = sd_capsule(X, Y, -0.16, 0.36, -0.34, 0.92, 0.055)
  paint_layer(buf, d_door, 0.24, light_dir=(0.45, 0.75, 0.50), thickness=0.22,
              ambient=0.32, diffuse=0.55, rim=0.28, outline=0.016)
  # Bright specular strip along the car waistline!
  paint_flat(buf, np.abs(Y - 0.34) - 0.025 + np.maximum(0.0, X + 0.08) * 4.0, 0.82, alpha=0.65, blur=0.018)
  paint_layer(buf, d_pillar, 0.28, light_dir=(0.45, 0.75, 0.50), thickness=0.08, rim=0.25)
  paint_flat(buf, d_win, 0.56, alpha=0.55, blur=0.015)

  # --- Progressive hand-painted bright '7' on the car door! ---
  # Stroke 1 (horizontal top bar): f 12..25
  s1 = smootherstep_s(12, 25, fi)
  # Stroke 2 (long diagonal downstroke): f 28..42
  s2 = smootherstep_s(28, 42, fi)
  # Stroke 3 (quick crossbar): f 43..49
  s3 = smootherstep_s(43, 49, fi)

  if s1 > 0.01:
    x_end = lerp(-1.32, -0.62, s1)
    d_st1 = sd_capsule(X, Y, -1.32, 0.14, x_end, 0.16, 0.058, 0.054)
    paint_flat(buf, d_st1, 0.97, alpha=0.96, blur=0.014)
  if s2 > 0.01:
    dx_e = lerp(-0.66, -1.08, s2)
    dy_e = lerp(0.14, -0.58, s2)
    d_st2 = sd_capsule(X, Y, -0.66, 0.14, dx_e, dy_e, 0.060, 0.052)
    paint_flat(buf, d_st2, 0.97, alpha=0.96, blur=0.014)
  if s3 > 0.01:
    cx_e = lerp(-1.08, -0.74, s3)
    d_st3 = sd_capsule(X, Y, -1.08, -0.22, cx_e, -0.20, 0.042, 0.040)
    paint_flat(buf, d_st3, 0.97, alpha=0.95, blur=0.012)

  # --- Key timings for human movement (with weight, holds, and follow-through) ---
  step_back = smootherstep_s(44, 54, fi)
  turn_to_girl = smootherstep_s(55, 63, fi)
  dab_go = smootherstep_s(61, 68, fi)
  dab_ret = smootherstep_s(69, 75, fi)
  dab_peak = dab_go * (1.0 - dab_ret)
  has_dot = 1.0 if fi >= 67 else 0.0
  girl_startle = math.sin(clamp_f((fi - 66) / 8.0) * math.pi) if 66 <= fi <= 74 else 0.0
  tin_lift = ease_out_back_s(73, 83, fi, overshoot=0.55)
  laugh = smootherstep_s(74, 83, fi)

  # --- Woman in overalls (center, x around 0.12 -> 0.24 on step back) ---
  wx = 0.08 + 0.14 * step_back + 0.04 * turn_to_girl
  wy = -0.18 + 0.02 * math.sin(fi * 0.25) - 0.03 * laugh
  w_head_x = wx - 0.04 + 0.08 * turn_to_girl - 0.06 * laugh
  w_head_y = wy + 0.62 + 0.03 * laugh
  w_sh_x = wx + 0.04 * turn_to_girl
  w_sh_y = wy + 0.36

  # Woman torso (dark denim overalls over bright rolled-sleeve shirt).
  d_w_body = smin(
      sd_ellipse(X, Y, wx, wy - 0.10, 0.24, 0.44),
      sd_capsule(X, Y, wx - 0.10, wy - 0.50, wx - 0.12, -1.05, 0.11),
      0.08,
  )
  d_w_body = smin(d_w_body, sd_capsule(X, Y, wx + 0.10, wy - 0.50, wx + 0.12, -1.05, 0.11), 0.08)
  # Bright shirt shoulders beneath overalls.
  d_w_shirt = sd_ellipse(X, Y, wx, wy + 0.22, 0.25, 0.18)
  paint_layer(buf, d_w_shirt, 0.78, light_dir=(0.5, 0.7, 0.5), thickness=0.14, rim=0.20,
              shadow_offset=(-0.06, -0.04), shadow_strength=0.28)
  paint_layer(buf, d_w_body, 0.20, light_dir=(0.5, 0.7, 0.5), thickness=0.18,
              ambient=0.26, diffuse=0.62, rim=0.30, outline=0.014)
  # Overall straps & brass buttons.
  paint_flat(buf, sd_capsule(X, Y, wx - 0.10, wy + 0.12, wx - 0.11, wy + 0.34, 0.032), 0.18)
  paint_flat(buf, sd_capsule(X, Y, wx + 0.10, wy + 0.12, wx + 0.11, wy + 0.34, 0.032), 0.18)

  # Woman head & warm wavy hair!
  d_w_hair = smin(
      sd_ellipse(X, Y, w_head_x - 0.03 + 0.04 * turn_to_girl, w_head_y + 0.04, 0.23, 0.21),
      sd_circle(X, Y, w_head_x + 0.14 - 0.26 * turn_to_girl, w_head_y - 0.06, 0.14),
      0.07,
  )
  d_w_head = smin(
      sd_ellipse(X, Y, w_head_x, w_head_y, 0.175, 0.20),
      sd_capsule(X, Y, w_head_x, w_head_y - 0.14, wx, wy + 0.32, 0.065),
      0.04,
  )
  paint_layer(buf, d_w_hair, 0.14, light_dir=(0.5, 0.7, 0.5), thickness=0.15, rim=0.28)
  paint_layer(buf, d_w_head, 0.84, light_dir=(0.5, 0.7, 0.5), thickness=0.15,
              ambient=0.38, diffuse=0.58, rim=0.18)
  # Hair bang fringe over forehead.
  paint_flat(buf, sd_ellipse(X, Y, w_head_x + 0.02 * (1.0 - 2.0 * turn_to_girl), w_head_y + 0.13, 0.16, 0.075), 0.14, blur=0.014)
  w_look = lerp(-0.68, 0.72, turn_to_girl)
  paint_simple_face(buf, X, Y, w_head_x, w_head_y, 0.18,
                    look_x=w_look, look_y=0.05 + 0.22 * laugh,
                    eyes_closed=(laugh > 0.55), smile=0.25 + 0.75 * max(step_back * 0.5, laugh))

  # --- Girl of five (right side, x ~ 0.96, holding the big paint tin with BOTH hands!) ---
  gx = 0.98 + 0.04 * girl_startle
  gy = -0.46 - 0.02 * girl_startle
  g_head_x = gx - 0.02 + 0.06 * girl_startle
  g_head_y = gy + 0.46 + 0.03 * tin_lift
  g_nose_x = g_head_x - 0.14
  g_nose_y = g_head_y - 0.03

  # Girl body & bob haircut.
  d_g_body = smin(
      sd_ellipse(X, Y, gx, gy - 0.08, 0.19, 0.34),
      sd_capsule(X, Y, gx - 0.07, gy - 0.38, gx - 0.08, -1.05, 0.08),
      0.06,
  )
  d_g_body = smin(d_g_body, sd_capsule(X, Y, gx + 0.07, gy - 0.38, gx + 0.08, -1.05, 0.08), 0.06)
  d_g_hair = smin(
      sd_ellipse(X, Y, g_head_x + 0.02, g_head_y + 0.03, 0.19, 0.175),
      sd_circle(X, Y, g_head_x + 0.10, g_head_y - 0.06, 0.11),
      0.06,
  )
  d_g_head = sd_ellipse(X, Y, g_head_x, g_head_y, 0.155, 0.165)

  paint_layer(buf, d_g_body, 0.34, light_dir=(-0.5, 0.7, 0.5), thickness=0.14, rim=0.24,
              shadow_offset=(0.05, -0.04), shadow_strength=0.25)
  paint_layer(buf, d_g_hair, 0.16, light_dir=(-0.5, 0.7, 0.5), thickness=0.13, rim=0.25)
  paint_layer(buf, d_g_head, 0.88, light_dir=(-0.5, 0.7, 0.5), thickness=0.14,
              ambient=0.40, diffuse=0.56, rim=0.18)
  # Cute bob fringe.
  paint_flat(buf, sd_ellipse(X, Y, g_head_x - 0.01, g_head_y + 0.11, 0.14, 0.06), 0.16, blur=0.012)

  # Girl's face: watches intently -> surprised when dotted -> looks cross-eyed at nose dot -> grins!
  look_at_nose = smootherstep_s(68, 74, fi) * (1.0 - tin_lift * 0.7)
  paint_simple_face(
      buf, X, Y, g_head_x, g_head_y, 0.16,
      look_x=-0.55 - 0.25 * look_at_nose,
      look_y=0.05 - 0.55 * look_at_nose + 0.18 * tin_lift,
      smile=0.15 + 0.85 * tin_lift,
      surprise=girl_startle,
  )
  # Bright white paint dot right on the tip of the girl's nose!
  if has_dot > 0.5:
    paint_flat(buf, sd_circle(X, Y, g_nose_x, g_nose_y, 0.044), 0.99, alpha=0.98, blur=0.008)

  # --- Paint Tin (held in front of girl with both hands -> hoisted UP over her head like a cup!) ---
  tin_x = lerp(gx - 0.25, g_head_x - 0.02, tin_lift)
  tin_y = lerp(gy + 0.08 + 0.05 * smootherstep_s(2, 10, fi) * (1.0 - smootherstep_s(10, 14, fi)),
               g_head_y + 0.14, tin_lift)
  tin_ang = lerp(0.0, math.radians(-168.0), tin_lift)  # inverted like a cup over her head!
  d_tin = sd_rbox(X, Y, tin_x, tin_y, 0.135, 0.145, rad=0.022, ang=tin_ang)
  # Bright paint rim on the tin.
  paint_layer(buf, d_tin, 0.62, light_dir=(-0.4, 0.7, 0.5), thickness=0.12,
              ambient=0.32, diffuse=0.62, rim=0.32, outline=0.014)
  paint_flat(buf, sd_rbox(X, Y, tin_x, tin_y + 0.11 * math.cos(tin_ang), 0.135, 0.028, rad=0.01, ang=tin_ang),
             0.96, alpha=0.90)

  # Girl's two arms reaching cleanly to BOTH sides of the paint tin!
  for sgn, bend in ((-1.0, -1.0), (1.0, 1.0)):
    sh_x, sh_y = gx + sgn * 0.11, gy + 0.22
    tgt_x, tgt_y = tin_x + sgn * 0.13, tin_y - 0.03
    (elx, ely), (hx, hy) = solve_ik2(sh_x, sh_y, tgt_x, tgt_y, 0.22, 0.21, bend=bend)
    d_arm = smin(sd_capsule(X, Y, sh_x, sh_y, elx, ely, 0.052, 0.045),
                 sd_capsule(X, Y, elx, ely, hx, hy, 0.045, 0.040), 0.03)
    d_arm = smin(d_arm, sd_circle(X, Y, hx, hy, 0.052), 0.02)
    paint_layer(buf, d_arm, 0.84, light_dir=(-0.5, 0.7, 0.5), thickness=0.07, rim=0.20)

  # --- Woman's Painting Arm & Broad Paintbrush (2-bone IK following every stroke!) ---
  if fi < 12:
    # Dipping brush into the girl's paint tin!
    t_dip = smootherstep_s(0, 10, fi)
    bx = lerp(wx - 0.20, tin_x, t_dip)
    by = lerp(wy + 0.10, tin_y + 0.18, t_dip)
    b_ang = math.radians(-55.0)
  elif fi < 26:
    # Sweeping top bar of the '7' left to right!
    bx = lerp(-1.32, -0.62, s1) + 0.14
    by = lerp(0.14, 0.16, s1) - 0.05
    b_ang = math.radians(155.0)
  elif fi < 43:
    # Sweeping long diagonal downstroke of the '7'!
    bx = lerp(-0.66, -1.08, s2) + 0.14
    by = lerp(0.14, -0.58, s2) - 0.03
    b_ang = math.radians(165.0)
  elif fi < 50:
    # Quick crossbar stroke!
    bx = lerp(-1.08, -0.74, s3) + 0.14
    by = lerp(-0.22, -0.20, s3) - 0.02
    b_ang = math.radians(155.0)
  elif fi < 60:
    # Stepping back, lowering brush with satisfaction.
    t_sb = smootherstep_s(50, 58, fi)
    bx = lerp(-0.60, wx + 0.18, t_sb)
    by = lerp(-0.20, wy + 0.06, t_sb)
    b_ang = lerp(math.radians(145.0), math.radians(35.0), t_sb)
  else:
    # Playful arc reaching forward to dab the girl's nose, then pulling back laughing!
    bx = lerp(wx + 0.22, g_nose_x - 0.15, dab_peak) - 0.08 * laugh
    by = lerp(wy + 0.12, g_nose_y - 0.02, dab_peak) + 0.12 * laugh
    b_ang = lerp(math.radians(28.0), math.radians(10.0), dab_peak)

  # Natural downward-hanging human elbow: bend=+1 when reaching left (-x), bend=-1 when reaching right (+x).
  (elx, ely), (hx, hy) = solve_ik2(w_sh_x, w_sh_y, bx, by, 0.34, 0.32, bend=1.0 if bx < w_sh_x else -1.0)
  d_warm = smin(sd_capsule(X, Y, w_sh_x, w_sh_y, elx, ely, 0.068, 0.056),
                sd_capsule(X, Y, elx, ely, hx, hy, 0.056, 0.048), 0.035)
  d_warm = smin(d_warm, sd_circle(X, Y, hx, hy, 0.062), 0.02)
  paint_layer(buf, d_warm, 0.84, light_dir=(0.45, 0.75, 0.5), thickness=0.08, rim=0.22,
              shadow_offset=(-0.04, -0.04), shadow_strength=0.25)

  # Broad paintbrush with bright white paint-loaded bristle tip!
  tx = hx + math.cos(b_ang) * 0.18
  ty = hy + math.sin(b_ang) * 0.18
  paint_layer(buf, sd_capsule(X, Y, hx - math.cos(b_ang) * 0.08, hy - math.sin(b_ang) * 0.08, tx, ty, 0.024, 0.036),
              0.22, thickness=0.04)
  paint_flat(buf, sd_circle(X, Y, tx, ty, 0.048), 0.98, alpha=0.96, blur=0.010)

  return np.clip(buf, 0.0, 1.0)


def clamp_f(v):
  """Clamp scalar float to [0, 1]."""
  return max(0.0, min(1.0, float(v)))


def build(out_path):
  """Render and encode film 1 into out_path."""
  n_scene = 92
  frames = [_render_frame(fi, n_scene) for fi in range(n_scene)]
  return encode_film(
      frames, PAL_SEPIA, out_path, monochrome=True,
      add_leader=True, leader_frames=10, seed=11,
      grain=0.032, flicker=0.028, tail_white=5,
      hair_pos=(-1.55, 0.82),
  )
