"""Build wall film 6 (quiet blue-black night, 6-frame lamp beat, 108 frames @ 12 fps)."""

import math
import numpy as np
from _cine import (
    RENDER_W, RENDER_H, PAL_BLUEBLACK,
    make_grid, smoothstep_s, smootherstep_s, lerp,
    handheld_cam,
    smin, sd_circle, sd_ellipse, sd_capsule, sd_rbox, sd_stroke_polyline,
    paint_layer, paint_flat, add_glow, paint_simple_face, encode_film,
)


def _render_frame(fi, n_scene):
  """Render one 256x144 quiet blue-black night frame of film 6."""
  # Very steady, quiet camera — nothing dramatic, gentle car ride hum.
  cx, cy, tilt = handheld_cam(fi, seed=606, amp=0.007, tilt=0.22)
  X, Y = make_grid(RENDER_W, RENDER_H, cam_x=cx, cam_y=cy, zoom=1.0, tilt_deg=tilt)

  # Deep blue-black night interior.
  buf = np.full((RENDER_H, RENDER_W, 3), 0.04, dtype=np.float64)

  # --- STRICT 6-FRAME BEAT: road lamps passing over her face: light, dark, light, dark! ---
  # Every 6 pictures (0.5 s @ 12 fps = 120 BPM quarter-note beat of the music!).
  beat_phase = (fi % 6) / 6.0
  # Smooth sharp pulse peaking at phase ~0.35, dark at 0.85..1.0!
  lamp_pulse = max(0.0, math.sin(beat_phase * math.pi)) ** 1.35
  lx_sweep = lerp(1.5, -1.6, beat_phase)
  key_dir = (lerp(0.85, -0.85, beat_phase), 0.72, 0.55)

  # --- Side window frame (left, x < -0.52) and dark night road outside right windscreen (x > 0.20) ---
  # Rain-streaked glass panes behind her and to the right.
  d_win_r = sd_rbox(X, Y, 0.96, 0.22, 0.76, 0.64, rad=0.05)
  paint_flat(buf, d_win_r, 0.08 + 0.06 * lamp_pulse, alpha=0.85)

  # --- Passing Highway Exit Sign with a Bold Right Arrow (->) growing and passing by (f 48..76)! ---
  if 48 <= fi <= 76:
    t_s = (fi - 48) / 28.0
    # Grows exponentially as the car drives right past it!
    sc = 0.20 + 1.45 * (t_s ** 1.9)
    sx = lerp(0.54, 1.95, t_s ** 1.65)
    sy = lerp(0.28, 0.34, t_s)
    # Bright crisp reflective road sign board with bold RIGHT ARROW (`->`)!
    d_sb = sd_rbox(X, Y, sx, sy, 0.34 * sc, 0.19 * sc, rad=0.02 * sc)
    d_post = sd_capsule(X, Y, sx, sy - 0.18 * sc, sx, sy - 0.85 * sc, 0.025 * sc)
    # Clamp sign visibility inside right windscreen window!
    in_win = (d_win_r < 0.0)
    sign_br = 0.78 + 0.20 * lamp_pulse
    paint_flat(buf, np.where(in_win, d_post, 1.0), 0.30, alpha=0.85)
    paint_flat(buf, np.where(in_win, d_sb, 1.0), sign_br, alpha=0.92, blur=0.010)
    # Crisp dark arrow shaft + right-pointing arrowhead inside the bright sign!
    d_arr = np.minimum(
        sd_capsule(X, Y, sx - 0.20 * sc, sy, sx + 0.18 * sc, sy, 0.036 * sc),
        np.minimum(
            sd_capsule(X, Y, sx + 0.04 * sc, sy + 0.10 * sc, sx + 0.20 * sc, sy, 0.034 * sc),
            sd_capsule(X, Y, sx + 0.04 * sc, sy - 0.10 * sc, sx + 0.20 * sc, sy, 0.034 * sc),
        ),
    )
    paint_flat(buf, np.where(in_win, d_arr, 1.0), 0.08, alpha=0.95, blur=0.008)

  # --- Subtle angled rain streaks & beaded droplets on the glass! ---
  for k in range(22):
    rx = ((k * 0.37 + 0.13) % 3.2) - 1.6
    ry = ((k * 0.51 - fi * 0.055) % 2.0) - 1.0
    d_drop = sd_capsule(X, Y, rx, ry, rx - 0.02, ry - 0.09, 0.009, 0.013)
    paint_flat(buf, d_drop, 0.52 + 0.38 * lamp_pulse, alpha=0.32, blur=0.008)

  # --- Her Quiet Profile / 3/4 Face: head slowly sinking to rest against the left window glass! ---
  head_sink = smootherstep_s(14, 40, fi)
  hx = lerp(-0.34, -0.64, head_sink)
  hy = lerp(0.18, 0.04, head_sink)
  h_tilt = lerp(0.0, 0.36, head_sink)  # tilts softly toward the left window!

  # Dark seat & left window pillar behind her head.
  paint_flat(buf, sd_capsule(X, Y, -1.10, -1.0, -0.96, 1.0, 0.14), 0.05, alpha=0.96)
  paint_layer(buf, sd_ellipse(X, Y, -0.36, -0.46, 0.44, 0.50),
              0.12 + 0.24 * lamp_pulse, light_dir=key_dir, thickness=0.22, rim=0.35 * lamp_pulse)

  # Soft hair & head tilted gently against the glass!
  d_hair = smin(
      sd_ellipse(X, Y, hx - 0.05, hy + 0.06, 0.34, 0.32, ang=h_tilt),
      sd_ellipse(X, Y, hx - 0.16, hy - 0.12, 0.24, 0.24, ang=h_tilt),
      0.08,
  )
  d_head = smin(
      sd_ellipse(X, Y, hx, hy, 0.255, 0.295, ang=h_tilt),
      sd_capsule(X, Y, hx + 0.04, hy - 0.22, -0.34, -0.22, 0.10),
      0.06,
  )
  paint_layer(buf, d_hair, 0.08 + 0.14 * lamp_pulse, light_dir=key_dir, thickness=0.18, rim=0.40 * lamp_pulse)
  # Face lights up unmistakably on every 6-frame beat, then falls gently into shadow!
  face_br = 0.20 + 0.72 * lamp_pulse
  paint_layer(buf, d_head, face_br, light_dir=key_dir, thickness=0.20,
              ambient=0.24, diffuse=0.76, rim=0.38 * lamp_pulse)
  # Calm closed eyes & peaceful unmoving mouth (rotates with head tilt!).
  # Compute rotated eye/mouth positions gently tilted by h_tilt.
  paint_simple_face(
      buf, X, Y, hx + 0.04 * math.sin(h_tilt), hy - 0.02 * head_sink, 0.26,
      look_x=0.22 - 0.12 * head_sink, look_y=-0.08 * head_sink,
      eyes_closed=True, smile=0.06, ink=(0.05, 0.05, 0.08),
  )

  # --- Gear Lever in Lower-Right Foreground: her hand rests on it, then slips softly off (f 30..52)! ---
  gx, gy = 0.42, -0.58
  # Stick & round gear knob.
  d_stick = sd_capsule(X, Y, gx - 0.06, -1.06, gx, gy, 0.034, 0.028)
  d_knob = sd_circle(X, Y, gx, gy + 0.04, 0.095)
  paint_layer(buf, np.minimum(d_stick, d_knob), 0.24 + 0.34 * lamp_pulse,
              light_dir=key_dir, thickness=0.08, rim=0.45 * lamp_pulse)

  # Hand resting on the gear knob, gently loosening and slipping down out of frame!
  slip = smootherstep_s(30, 54, fi)
  if slip < 0.99:
    hand_x = lerp(gx - 0.02, gx + 0.16, slip)
    hand_y = lerp(gy + 0.08, -1.22, slip ** 1.45)
    d_hand = smin(
        sd_ellipse(X, Y, hand_x, hand_y, 0.145, 0.105, ang=-0.25 - 0.45 * slip),
        sd_capsule(X, Y, hand_x - 0.10, hand_y - 0.04, hand_x - 0.48, hand_y - 0.26, 0.075, 0.085),
        0.04,
    )
    paint_layer(buf, d_hand, 0.26 + 0.56 * lamp_pulse, light_dir=key_dir, thickness=0.10, rim=0.38 * lamp_pulse)

  # Sweeping road-lamp glare band gliding across the rain-wet glass on the exact 6-frame beat!
  add_glow(buf, X, Y, lx_sweep, 0.35, 0.95, 0.42 * lamp_pulse, strength=0.72)

  return np.clip(buf, 0.0, 1.0)


def build(out_path):
  """Render and encode film 6 into out_path."""
  # 98 scene frames + 10 leader frames = 108 total (clean multiple of 6!).
  n_scene = 98
  frames = [_render_frame(fi, n_scene) for fi in range(n_scene)]
  return encode_film(
      frames, PAL_BLUEBLACK, out_path, monochrome=True,
      add_leader=True, leader_frames=10, seed=66,
      grain=0.034, flicker=0.022, tail_white=3,
  )
