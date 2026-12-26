"""The remaining six of the eight figures: diver, kite_flyer, machinist, singer,
smith, and grandmother (16 voxels per metre).

All six reuse the shared hooded-coat sculptor in _figures.py while diverging
strongly in height, breadth, stoop, head tilt, movement cadence, and held
signature items so each figure reads unmistakably from its 12 m silhouette.
"""
import math
import numpy as np
import vox
from models import _figures as fig


# ---------------------------------------------------------------------------
# 2. Diver (azurite blue — tall, walks as if in water, carries an oar)
# ---------------------------------------------------------------------------

DIVER_STYLE = fig.FigureStyle(
    coat_main=(0.12, 0.28, 0.56),
    coat_dark=(0.07, 0.16, 0.36),
    coat_trim=(0.36, 0.68, 0.80),
    sash_col=(0.20, 0.44, 0.58),
    boot_col=(0.10, 0.16, 0.28),
    face_col=(0.56, 0.88, 1.00),
    hand_col=(0.56, 0.88, 1.00),
    scale_h=1.10,
    scale_w=0.95,
    hem_flare=0.96,
    hood_scale=1.02,
    hood_peak=3.0,
    stoop=2.0,
)


def _draw_held_oar(canvas, pose_state):
    """Draw a tall wooden oar gripped diagonally across the diver's hands."""
    wood = (0.56, 0.38, 0.20)
    blade_col = (0.38, 0.64, 0.76)
    hl = pose_state["ha_l"]
    hr = pose_state["ha_r"]
    # Shaft runs from lower right hand up past left shoulder with broad paddle blade aloft.
    bot = hr + np.array([-1.5, -9.5, 1.2], dtype=np.float32)
    top = hl + np.array([2.2, 10.5, 0.5], dtype=np.float32)
    canvas.capsule(bot, top, 0.58, 0.58, wood)
    axis = top - bot
    axis = axis / max(1e-4, float(np.linalg.norm(axis)))
    b_start = top - axis * 6.5
    b_mid = top - axis * 2.5
    canvas.capsule(b_start, b_mid, 1.25, 1.85, blade_col)
    canvas.capsule(b_mid, top + axis * 0.8, 1.85, 1.15, blade_col)


def _build_diver():
    """Construct the tall azurite-blue diver ModelDef."""
    box = (28, 30, 40)
    stand = [fig.sculpt_figure(DIVER_STYLE, a, box) for a in fig.poses_stand(3, arm_relax=20.0, sway=6.0)]
    # Buoyant wading walk: wider floating arms and longer slow strides.
    walk = [fig.sculpt_figure(DIVER_STYLE, a, box) for a in fig.poses_walk(6, stride=36.0, arm_swing=38.0, lean=4.0, bob=1.3)]
    oar_a = {
        "spine": (4.0, 6.0, 0.0),
        "head": (-4.0, 0.0, 0.0),
        "sh_l": (-56.0, 0.0, 14.0),
        "el_l": (-46.0, 0.0, -8.0),
        "sh_r": (-34.0, 0.0, -14.0),
        "el_r": (-32.0, 0.0, 8.0),
    }
    oar_b = {
        "root": (0.0, 0.6, 0.0),
        "spine": (-3.0, -6.0, 0.0),
        "head": (-6.0, 0.0, 0.0),
        "sh_l": (-68.0, 0.0, 18.0),
        "el_l": (-40.0, 0.0, -8.0),
        "sh_r": (-44.0, 0.0, -18.0),
        "el_r": (-26.0, 0.0, 8.0),
    }
    carry_oar = [
        fig.sculpt_figure(DIVER_STYLE, a, box, prop_fn=_draw_held_oar)
        for a in vox.pose_cycle([oar_a, oar_b], 4, closed=True, ease=True)
    ]
    float_open = {
        "spine": (-4.0, 0.0, 0.0),
        "head": (-6.0, 0.0, 0.0),
        "sh_l": (-52.0, 22.0, 34.0),
        "el_l": (-34.0, 0.0, -8.0),
        "sh_r": (-52.0, -22.0, -34.0),
        "el_r": (-34.0, 0.0, 8.0),
    }
    float_lift = dict(float_open)
    float_lift["root"] = (0.0, 0.8, 0.0)
    float_lift["sh_l"] = (-66.0, 18.0, 42.0)
    float_lift["sh_r"] = (-66.0, -18.0, -42.0)
    buoy = [fig.sculpt_figure(DIVER_STYLE, a, box) for a in (float_open, float_lift)]
    sit = [fig.sculpt_figure(DIVER_STYLE, a, box, coat_mode="sit") for a in fig.poses_sit(2, head_bow=14.0)]
    sit_down = [
        fig.sculpt_figure(DIVER_STYLE, a, box, coat_mode="sit" if i == 2 else "stand")
        for i, a in enumerate(fig.poses_sit_down(3, head_bow=14.0))
    ]
    lift = [
        fig.sculpt_figure(DIVER_STYLE, a, box, prop_fn=lambda c, p: fig.draw_held_lamp(c, p))
        for a in fig.poses_lift_lamp(2)
    ]
    return vox.ModelDef(
        "diver", 16,
        [("stand", stand), ("walk", walk), ("carry_oar", carry_oar), ("buoy", buoy),
         ("sit", sit), ("sit_down", sit_down), ("lift_lamp", lift)],
    )


# ---------------------------------------------------------------------------
# 3. Kite flyer (selenite white — thin, always looks up, runs, carries a kite)
# ---------------------------------------------------------------------------

KITE_STYLE = fig.FigureStyle(
    coat_main=(0.82, 0.86, 0.92),
    coat_dark=(0.56, 0.62, 0.72),
    coat_trim=(0.94, 0.80, 0.86),
    sash_col=(0.70, 0.66, 0.78),
    boot_col=(0.40, 0.44, 0.52),
    face_col=(0.96, 0.98, 1.00),
    hand_col=(0.96, 0.98, 1.00),
    scale_h=1.03,
    scale_w=0.82,
    hem_flare=1.22,
    hood_scale=0.98,
    hood_peak=3.6,
    stoop=-2.0,
    head_tilt=-18.0,
)


def _draw_held_kite(canvas, pose_state, sway=0.0):
    """Draw a white-and-rose diamond kite bobbing above the raised right hand."""
    hr = pose_state["ha_r"]
    kc = hr + np.array([sway * 1.4, 7.2, 2.2], dtype=np.float32)
    # Taut string from hand up to kite center.
    canvas.capsule(hr + np.array([0.0, 0.5, 0.5]), kc + np.array([0.0, -1.5, 0.0]), 0.42, 0.36, (0.72, 0.76, 0.82))
    # Diamond kite frame + cloth sheet tilted slightly to catch the wind.
    p_top = kc + np.array([0.0, 3.8, -0.8])
    p_bot = kc + np.array([0.0, -3.6, 0.8])
    p_l = kc + np.array([3.2, 0.2, 0.0])
    p_r = kc + np.array([-3.2, 0.2, 0.0])
    canvas.sheet(p_top, p_l, p_r, p_bot, thickness=0.58, color=(0.96, 0.94, 0.98), glow=vox.GLOW_OWN, sag=(0.0, 0.0, -0.6))
    canvas.capsule(p_top, p_bot, 0.42, 0.42, (0.86, 0.58, 0.68))
    canvas.capsule(p_l, p_r, 0.42, 0.42, (0.86, 0.58, 0.68))
    # Trailing ribbon tail below the kite.
    t1 = p_bot + np.array([-sway * 1.2, -2.6, -1.4])
    t2 = t1 + np.array([sway * 1.5, -2.4, -1.6])
    canvas.capsule(p_bot, t1, 0.45, 0.38, (0.94, 0.72, 0.80))
    canvas.capsule(t1, t2, 0.38, 0.32, (0.94, 0.72, 0.80))


def _build_kite_flyer():
    """Construct the thin selenite-white kite flyer ModelDef."""
    box = (28, 32, 44)
    stand = [fig.sculpt_figure(KITE_STYLE, a, box) for a in fig.poses_stand(3, arm_relax=16.0, sway=5.0)]
    # Eager fast run leaning forward while chin stays tilted upward.
    run = [fig.sculpt_figure(KITE_STYLE, a, box) for a in fig.poses_walk(6, stride=44.0, arm_swing=46.0, lean=15.0, bob=1.4)]
    fly_k0 = {
        "spine": (-8.0, -6.0, 0.0),
        "head": (-14.0, 0.0, 0.0),
        "sh_r": (-138.0, 0.0, -14.0),
        "el_r": (-14.0, 0.0, 0.0),
        "sh_l": (-34.0, 0.0, 26.0),
        "el_l": (-28.0, 0.0, 0.0),
    }
    fly_k1 = dict(fly_k0)
    fly_k1["root"] = (0.0, 0.8, 0.0)
    fly_k1["sh_r"] = (-146.0, 0.0, -8.0)
    fly_k1["sh_l"] = (-44.0, 0.0, 34.0)
    fly_angles = vox.pose_cycle([fly_k0, fly_k1], 4, closed=True, ease=True)
    fly_kite = [
        fig.sculpt_figure(KITE_STYLE, a, box, prop_fn=lambda c, p, i=i: _draw_held_kite(c, p, math.sin(i * math.tau / 4.0)))
        for i, a in enumerate(fly_angles)
    ]
    pt0 = {
        "spine": (-6.0, 0.0, 0.0),
        "head": (-18.0, 0.0, 0.0),
        "sh_r": (-156.0, 0.0, -6.0),
        "el_r": (-6.0, 0.0, 0.0),
        "sh_l": (6.0, 0.0, 16.0),
        "el_l": (-18.0, 0.0, 0.0),
    }
    pt1 = dict(pt0)
    pt1["root"] = (0.0, 0.7, 0.0)
    pt1["sh_r"] = (-166.0, 0.0, -4.0)
    point_up = [fig.sculpt_figure(KITE_STYLE, a, box) for a in (pt0, pt1)]
    sit = [fig.sculpt_figure(KITE_STYLE, a, box, coat_mode="sit") for a in fig.poses_sit(2, head_bow=-4.0)]
    sit_down = [
        fig.sculpt_figure(KITE_STYLE, a, box, coat_mode="sit" if i == 2 else "stand")
        for i, a in enumerate(fig.poses_sit_down(3, head_bow=-4.0))
    ]
    return vox.ModelDef(
        "kite_flyer", 16,
        [("stand", stand), ("run", run), ("fly_kite", fly_kite), ("point_up", point_up),
         ("sit", sit), ("sit_down", sit_down)],
    )


# ---------------------------------------------------------------------------
# 4. Machinist (citrine yellow — short, quick, stops and counts, tool box)
# ---------------------------------------------------------------------------

MACHINIST_STYLE = fig.FigureStyle(
    coat_main=(0.76, 0.58, 0.16),
    coat_dark=(0.46, 0.34, 0.10),
    coat_trim=(0.24, 0.24, 0.28),
    sash_col=(0.22, 0.20, 0.22),
    boot_col=(0.18, 0.16, 0.18),
    face_col=(1.00, 0.90, 0.46),
    hand_col=(1.00, 0.90, 0.46),
    scale_h=0.84,
    scale_w=1.06,
    hem_flare=0.98,
    hood_scale=0.96,
    hood_peak=1.6,
    stoop=4.0,
)


def _draw_tool_box(canvas, pose_state):
    """Draw a compact brass-bound tool box carried in the machinist's right hand."""
    hr = pose_state["ha_r"]
    iron = (0.24, 0.25, 0.30)
    brass = (0.78, 0.60, 0.20)
    wood = (0.48, 0.30, 0.16)
    ctr = hr + np.array([-1.6, -2.5, 0.8], dtype=np.float32)
    bmask = canvas.round_box(ctr, (1.8, 1.9, 2.9), 0.35, wood)
    canvas.paint_band("y", float(ctr[1]) + 0.7, float(ctr[1]) + 1.5, brass, mask=bmask)
    canvas.paint_band("z", float(ctr[2]) - 3.0, float(ctr[2]) - 2.2, iron, mask=bmask)
    canvas.paint_band("z", float(ctr[2]) + 2.2, float(ctr[2]) + 3.0, iron, mask=bmask)
    # Handle arch meeting the hand.
    canvas.capsule(ctr + np.array([0.0, 1.8, -1.2]), hr + np.array([-0.8, 0.2, 0.4]), 0.45, 0.45, iron)
    canvas.capsule(ctr + np.array([0.0, 1.8, 1.2]), hr + np.array([-0.8, 0.2, 0.4]), 0.45, 0.45, iron)


def _build_machinist():
    """Construct the short, brisk citrine-yellow machinist ModelDef."""
    box = (26, 28, 32)
    stand = [fig.sculpt_figure(MACHINIST_STYLE, a, box) for a in fig.poses_stand(3, arm_relax=12.0)]
    walk = [fig.sculpt_figure(MACHINIST_STYLE, a, box) for a in fig.poses_walk(6, stride=26.0, arm_swing=38.0, lean=9.0, bob=1.1)]
    # Counting gesture: left hand flat in front, right hand ticking off beats.
    c0 = {
        "spine": (8.0, 0.0, 0.0),
        "head": (16.0, 0.0, 0.0),
        "sh_l": (-56.0, -24.0, 4.0),
        "el_l": (-56.0, -14.0, 0.0),
        "sh_r": (-44.0, 18.0, -14.0),
        "el_r": (-64.0, 12.0, 0.0),
    }
    c1 = dict(c0)
    c1["head"] = (22.0, -6.0, 0.0)
    c1["sh_r"] = (-64.0, 32.0, -4.0)
    c1["el_r"] = (-44.0, 22.0, 0.0)
    c2 = dict(c0)
    c2["head"] = (12.0, 6.0, 0.0)
    c2["sh_r"] = (-78.0, 20.0, -16.0)
    c2["el_r"] = (-30.0, 10.0, 0.0)
    c3 = dict(c1)
    c3["root"] = (0.0, 0.5, 0.0)
    c3["head"] = (4.0, 0.0, 0.0)
    count = [fig.sculpt_figure(MACHINIST_STYLE, a, box) for a in (c0, c1, c2, c3)]
    # Brisk walk carrying the brass-bound tool box in the right hand.
    carry_walk = []
    for a in fig.poses_walk(4, stride=24.0, arm_swing=32.0, lean=7.0, bob=0.9):
        q = dict(a)
        q["sh_r"] = (-10.0, 0.0, -18.0)
        q["el_r"] = (-14.0, 0.0, 0.0)
        carry_walk.append(fig.sculpt_figure(MACHINIST_STYLE, q, box, prop_fn=_draw_tool_box))
    sit = [fig.sculpt_figure(MACHINIST_STYLE, a, box, coat_mode="sit") for a in fig.poses_sit(2, head_bow=20.0)]
    sit_down = [
        fig.sculpt_figure(MACHINIST_STYLE, a, box, coat_mode="sit" if i == 2 else "stand")
        for i, a in enumerate(fig.poses_sit_down(3, head_bow=20.0))
    ]
    return vox.ModelDef(
        "machinist", 16,
        [("stand", stand), ("walk", walk), ("count", count), ("carry_box", carry_walk),
         ("sit", sit), ("sit_down", sit_down)],
    )


# ---------------------------------------------------------------------------
# 5. Singer (amethyst violet — stands very straight, carries a bell)
# ---------------------------------------------------------------------------

SINGER_STYLE = fig.FigureStyle(
    coat_main=(0.42, 0.22, 0.58),
    coat_dark=(0.24, 0.12, 0.36),
    coat_trim=(0.84, 0.72, 0.94),
    sash_col=(0.68, 0.54, 0.82),
    boot_col=(0.18, 0.12, 0.26),
    face_col=(0.86, 0.68, 1.00),
    hand_col=(0.86, 0.68, 1.00),
    scale_h=1.06,
    scale_w=0.90,
    hem_flare=0.90,
    hood_scale=1.00,
    hood_peak=2.8,
    stoop=-4.0,
)


def _draw_held_bell(canvas, pose_state, tilt=0.0):
    """Draw a bright brass-and-ivory hand bell held aloft in the singer's right hand."""
    hr = pose_state["ha_r"]
    brass = (0.86, 0.70, 0.28)
    rim_col = (1.00, 0.92, 0.58)
    handle_col = (0.36, 0.22, 0.14)
    r = vox.rot_matrix(pitch=tilt)
    top = hr + r @ np.array([0.0, 1.2, 0.8], dtype=np.float32)
    mouth = hr + r @ np.array([0.0, -2.6, 1.2], dtype=np.float32)
    canvas.capsule(hr, top, 0.52, 0.45, handle_col)
    canvas.cone(mouth, top, 2.0, 0.65, brass)
    canvas.paint_near_point(mouth, 1.4, rim_col, glow=vox.GLOW_OWN)


def _build_singer():
    """Construct the upright amethyst-violet singer ModelDef."""
    box = (28, 28, 38)
    # Very straight posture with hands poised near chest.
    st0 = {
        "spine": (-2.0, 0.0, 0.0),
        "head": (-2.0, 0.0, 0.0),
        "sh_l": (-22.0, -14.0, 8.0),
        "el_l": (-56.0, -12.0, 0.0),
        "sh_r": (-22.0, 14.0, -8.0),
        "el_r": (-56.0, 12.0, 0.0),
    }
    st1 = dict(st0)
    st1["root"] = (0.0, 0.4, 0.0)
    st1["head"] = (-5.0, 0.0, 0.0)
    stand = [fig.sculpt_figure(SINGER_STYLE, a, box) for a in vox.pose_cycle([st0, st1], 3, closed=True, ease=True)]
    walk = [fig.sculpt_figure(SINGER_STYLE, a, box) for a in fig.poses_walk(6, stride=26.0, arm_swing=16.0, lean=1.0, bob=0.5)]
    # Ringing the bell aloft in the right hand.
    r0 = {
        "spine": (-3.0, -6.0, 0.0),
        "head": (-6.0, 0.0, 0.0),
        "sh_r": (-118.0, 0.0, -14.0),
        "el_r": (-26.0, 0.0, 0.0),
        "sh_l": (-28.0, -10.0, 16.0),
        "el_l": (-46.0, 0.0, 0.0),
    }
    r1 = dict(r0)
    r1["sh_r"] = (-136.0, 0.0, -20.0)
    r1["el_r"] = (-12.0, 0.0, 0.0)
    ring_angles = vox.pose_cycle([r0, r1], 4, closed=True, ease=True)
    ring_tilts = (-18.0, 26.0, 10.0, -24.0)
    ring_bell = [
        fig.sculpt_figure(SINGER_STYLE, a, box, prop_fn=lambda c, p, t=t: _draw_held_bell(c, p, t))
        for a, t in zip(ring_angles, ring_tilts)
    ]
    # Singing / conducting: chin lifted, arms opening smoothly wide.
    sg0 = {
        "spine": (-4.0, 0.0, 0.0),
        "head": (-12.0, 0.0, 0.0),
        "sh_l": (-46.0, 16.0, 26.0),
        "el_l": (-34.0, 0.0, 0.0),
        "sh_r": (-46.0, -16.0, -26.0),
        "el_r": (-34.0, 0.0, 0.0),
    }
    sg1 = {
        "root": (0.0, 0.6, 0.0),
        "spine": (-8.0, 0.0, 0.0),
        "head": (-18.0, 0.0, 0.0),
        "sh_l": (-64.0, 28.0, 44.0),
        "el_l": (-22.0, 0.0, 0.0),
        "sh_r": (-64.0, -28.0, -44.0),
        "el_r": (-22.0, 0.0, 0.0),
    }
    sing = [fig.sculpt_figure(SINGER_STYLE, a, box) for a in vox.pose_cycle([sg0, sg1], 4, closed=True, ease=True)]
    sit = [fig.sculpt_figure(SINGER_STYLE, a, box, coat_mode="sit") for a in fig.poses_sit(2, head_bow=4.0)]
    sit_down = [
        fig.sculpt_figure(SINGER_STYLE, a, box, coat_mode="sit" if i == 2 else "stand")
        for i, a in enumerate(fig.poses_sit_down(3, head_bow=4.0))
    ]
    return vox.ModelDef(
        "singer", 16,
        [("stand", stand), ("walk", walk), ("ring_bell", ring_bell), ("sing", sing),
         ("sit", sit), ("sit_down", sit_down)],
    )


# ---------------------------------------------------------------------------
# 6. Smith (garnet red — very large, careful hands, carries a pan with fire)
# ---------------------------------------------------------------------------

SMITH_STYLE = fig.FigureStyle(
    coat_main=(0.58, 0.15, 0.16),
    coat_dark=(0.24, 0.10, 0.11),
    coat_trim=(0.82, 0.42, 0.24),
    sash_col=(0.20, 0.16, 0.16),
    boot_col=(0.16, 0.12, 0.12),
    face_col=(1.00, 0.68, 0.36),
    hand_col=(1.00, 0.68, 0.36),
    scale_h=1.10,
    scale_w=1.28,
    hem_flare=1.10,
    hood_scale=1.12,
    hood_peak=2.0,
    stoop=5.0,
    coat_hem_y=3.8,
)


def _draw_fire_pan(canvas, pose_state, flicker=0):
    """Draw a wide shallow iron pan heaped with glowing coals held in both hands."""
    mid = 0.5 * (pose_state["ha_l"] + pose_state["ha_r"]) + np.array([0.0, -0.4, 2.0], dtype=np.float32)
    iron = (0.20, 0.20, 0.24)
    ember = (1.00, 0.40, 0.14)
    flame = (1.00, 0.84, 0.34)
    # Wide shallow brazier pan.
    canvas.cone(mid + np.array([0.0, -1.2, 0.0]), mid + np.array([0.0, 0.4, 0.0]), 2.6, 3.6, iron)
    # Glowing coal mound & flickering tongue of fire.
    canvas.ellipsoid(mid + np.array([0.0, 0.6, 0.0]), (2.6, 1.1, 2.6), ember, glow=vox.GLOW_OWN)
    fh = (2.4, 3.1, 2.6, 2.9)[flicker % 4]
    fx = (0.0, 0.4, -0.4, 0.2)[flicker % 4]
    canvas.cone(mid + np.array([0.0, 0.8, 0.0]), mid + np.array([fx, 0.8 + fh, 0.0]), 1.5, 0.35, flame, glow=vox.GLOW_OWN)


def _build_smith():
    """Construct the very large garnet-red smith ModelDef."""
    box = (32, 32, 38)
    stand = [fig.sculpt_figure(SMITH_STYLE, a, box) for a in fig.poses_stand(3, arm_relax=16.0, sway=2.0)]
    walk = [fig.sculpt_figure(SMITH_STYLE, a, box) for a in fig.poses_walk(6, stride=25.0, arm_swing=18.0, lean=5.0, bob=0.6)]
    pan_a = {
        "spine": (6.0, 0.0, 0.0),
        "head": (12.0, 0.0, 0.0),
        "sh_l": (-56.0, -18.0, 8.0),
        "el_l": (-44.0, -10.0, 0.0),
        "sh_r": (-56.0, 18.0, -8.0),
        "el_r": (-44.0, 10.0, 0.0),
    }
    pan_b = dict(pan_a)
    pan_b["root"] = (0.0, 0.45, 0.0)
    pan_b["sh_l"] = (-62.0, -18.0, 8.0)
    pan_b["sh_r"] = (-62.0, 18.0, -8.0)
    pan_angles = vox.pose_cycle([pan_a, pan_b], 4, closed=True, ease=True)
    carry_pan = [
        fig.sculpt_figure(SMITH_STYLE, a, box, prop_fn=lambda c, p, i=i: _draw_fire_pan(c, p, i))
        for i, a in enumerate(pan_angles)
    ]
    # Seated rest with a subtle stirring of the right hand on frame 1.
    s0 = fig.poses_sit(1, head_bow=22.0)[0]
    s1 = dict(s0)
    s1["sh_r"] = (-38.0, 0.0, -12.0)
    s1["el_r"] = (-42.0, 0.0, 8.0)
    s2 = fig.poses_sit(2, head_bow=22.0)[1]
    sit = [fig.sculpt_figure(SMITH_STYLE, a, box, coat_mode="sit") for a in (s0, s1, s2)]
    sit_down = [
        fig.sculpt_figure(SMITH_STYLE, a, box, coat_mode="sit" if i == 2 else "stand")
        for i, a in enumerate(fig.poses_sit_down(3, head_bow=22.0))
    ]
    return vox.ModelDef(
        "smith", 16,
        [("stand", stand), ("walk", walk), ("carry_pan", carry_pan), ("sit", sit), ("sit_down", sit_down)],
    )


# ---------------------------------------------------------------------------
# 7. Grandmother (opal all colours — bent, sits wherever she can, blanket)
# ---------------------------------------------------------------------------

GRANDMOTHER_STYLE = fig.FigureStyle(
    coat_main=(0.86, 0.84, 0.90),
    coat_dark=(0.66, 0.72, 0.80),
    coat_trim=(0.94, 0.78, 0.84),
    sash_col=(0.74, 0.88, 0.86),
    boot_col=(0.44, 0.40, 0.44),
    face_col=(0.98, 0.94, 0.96),
    hand_col=(0.98, 0.94, 0.96),
    scale_h=0.86,
    scale_w=1.08,
    hem_flare=1.24,
    hood_scale=1.06,
    hood_peak=2.0,
    stoop=28.0,
    head_tilt=-12.0,
)


def _paint_opal_shawl(canvas, pose_state):
    """Add soft iridescent opal bands (rose, aqua, lavender) across the shawl."""
    chs_y = float(pose_state["chest"][1])
    non_glow = canvas.filled & (canvas.glow == vox.GLOW_NONE)
    canvas.paint_height(chs_y - 2.0, chs_y + 0.5, (0.94, 0.78, 0.84), mask=non_glow)
    canvas.paint_height(chs_y - 4.5, chs_y - 2.0, (0.76, 0.90, 0.88), mask=non_glow)
    canvas.paint_height(chs_y - 7.0, chs_y - 4.5, (0.84, 0.76, 0.92), mask=non_glow)


def _draw_blanket_bundle(canvas, pose_state):
    """Draw a thick folded opal-striped blanket cradled across both forearms."""
    _paint_opal_shawl(canvas, pose_state)
    mid = 0.5 * (pose_state["ha_l"] + pose_state["ha_r"]) + np.array([0.0, 0.0, 1.4], dtype=np.float32)
    b_mask = canvas.round_box(mid, (3.4, 2.0, 2.1), 0.75, (0.94, 0.82, 0.86))
    canvas.paint_band("x", -1.4, 1.4, (0.76, 0.90, 0.88), mask=b_mask)
    canvas.paint_height(float(mid[1]) - 2.2, float(mid[1]) - 0.6, (0.84, 0.76, 0.92), mask=b_mask)


def _build_grandmother():
    """Construct the bent iridescent-opal grandmother ModelDef."""
    box = (28, 30, 32)
    stand = [
        fig.sculpt_figure(GRANDMOTHER_STYLE, a, box, prop_fn=_paint_opal_shawl)
        for a in fig.poses_stand(3, arm_relax=8.0, sway=2.0)
    ]
    walk = [
        fig.sculpt_figure(GRANDMOTHER_STYLE, a, box, prop_fn=_paint_opal_shawl)
        for a in fig.poses_walk(6, stride=20.0, arm_swing=14.0, lean=8.0, bob=0.6)
    ]
    bl_a = {
        "spine": (6.0, 0.0, 0.0),
        "head": (4.0, 0.0, 0.0),
        "sh_l": (-46.0, -16.0, 8.0),
        "el_l": (-56.0, -12.0, 0.0),
        "sh_r": (-46.0, 16.0, -8.0),
        "el_r": (-56.0, 12.0, 0.0),
    }
    bl_b = dict(bl_a)
    bl_b["root"] = (0.0, 0.45, 0.0)
    bl_b["spine"] = (2.0, 0.0, 0.0)
    carry_blanket = [
        fig.sculpt_figure(GRANDMOTHER_STYLE, a, box, prop_fn=_draw_blanket_bundle)
        for a in vox.pose_cycle([bl_a, bl_b], 3, closed=True, ease=True)
    ]
    # Gentle seated rocking cycle (her favorite posture).
    sit = [
        fig.sculpt_figure(GRANDMOTHER_STYLE, a, box, coat_mode="sit", prop_fn=_paint_opal_shawl)
        for a in fig.poses_sit(3, head_bow=12.0)
    ]
    sit_down = [
        fig.sculpt_figure(GRANDMOTHER_STYLE, a, box, coat_mode="sit" if i == 2 else "stand", prop_fn=_paint_opal_shawl)
        for i, a in enumerate(fig.poses_sit_down(3, head_bow=12.0))
    ]
    # Joyful laugh leaning back slightly with both hands lifted.
    lg0 = {
        "spine": (-14.0, 0.0, 0.0),
        "head": (-14.0, 0.0, 0.0),
        "sh_l": (-62.0, 18.0, 28.0),
        "el_l": (-54.0, 0.0, 0.0),
        "sh_r": (-62.0, -18.0, -28.0),
        "el_r": (-54.0, 0.0, 0.0),
    }
    lg1 = dict(lg0)
    lg1["root"] = (0.0, 0.6, 0.0)
    lg1["spine"] = (-20.0, 0.0, 0.0)
    laugh = [
        fig.sculpt_figure(GRANDMOTHER_STYLE, a, box, prop_fn=_paint_opal_shawl)
        for a in (lg0, lg1)
    ]
    return vox.ModelDef(
        "grandmother", 16,
        [("stand", stand), ("walk", walk), ("carry_blanket", carry_blanket),
         ("sit", sit), ("sit_down", sit_down), ("laugh", laugh)],
    )


def build():
    """Return the ModelDefs for the remaining six figures."""
    return [
        _build_diver(),
        _build_kite_flyer(),
        _build_machinist(),
        _build_singer(),
        _build_smith(),
        _build_grandmother(),
    ]
