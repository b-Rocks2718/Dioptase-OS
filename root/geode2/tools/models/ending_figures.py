"""Ending-only figures appended at the end of models.dat: 16 vpm.

Defines two models used exclusively in the two endings and the morning meadow:
- player_small: the small figure of the ninth (about 1.3 m tall), in a pale
  warm travelling coat, seen from outside with a small hand lamp and then free.
- eighth_unhooded: the eighth figure with his dark hood drawn back into the
  sunlight, revealing a warm luminous face, with unhood, shade-eyes, stand, and
  walk poses.
"""
import numpy as np
import vox
from models import _figures as fig

PLAYER_STYLE = fig.FigureStyle(
    coat_main=(0.74, 0.69, 0.60),
    coat_dark=(0.48, 0.43, 0.36),
    coat_trim=(0.88, 0.82, 0.68),
    sash_col=(0.56, 0.44, 0.30),
    boot_col=(0.24, 0.18, 0.14),
    face_col=(1.00, 0.94, 0.78),
    hand_col=(1.00, 0.92, 0.74),
    face_glow=vox.GLOW_OWN,
    hand_glow=vox.GLOW_OWN,
    rim_col=(0.98, 0.90, 0.68),
    rim_glow=vox.GLOW_NONE,
    scale_h=0.78,
    scale_w=0.84,
    hem_flare=1.06,
    hood_scale=0.92,
    hood_peak=2.0,
    stoop=0.0,
)

EIGHTH_SUN_STYLE = fig.FigureStyle(
    coat_main=(0.09, 0.10, 0.14),
    coat_dark=(0.05, 0.06, 0.09),
    coat_trim=(0.14, 0.16, 0.22),
    sash_col=(0.10, 0.11, 0.16),
    boot_col=(0.05, 0.05, 0.07),
    face_col=(1.00, 0.94, 0.80),
    hand_col=(0.98, 0.90, 0.76),
    face_glow=vox.GLOW_OWN,
    hand_glow=vox.GLOW_OWN,
    rim_col=(0.92, 0.94, 1.00),
    rim_glow=vox.GLOW_OWN,
    dark_hood_interior=False,
    scale_h=1.02,
    scale_w=0.95,
    hem_flare=1.04,
    hood_scale=0.58,
    hood_peak=0.8,
    stoop=0.5,
)


def _draw_small_lamp(canvas, pose_state):
    """Draw a tiny glowing brass hand lamp held in the left hand."""
    ha = pose_state["ha_l"]
    brass = (0.78, 0.60, 0.22)
    flame = (1.00, 0.92, 0.56)
    cx, cy, cz = float(ha[0]), float(ha[1]) - 1.8, float(ha[2]) + 0.6
    # Bail handle up to the hand.
    canvas.capsule((cx, cy + 1.4, cz), (cx, cy + 2.4, cz), 0.35, 0.35, brass)
    # Lantern cap & base.
    canvas.round_box((cx, cy + 1.2, cz), (1.2, 0.4, 1.2), 0.1, brass)
    canvas.round_box((cx, cy - 1.3, cz), (1.2, 0.4, 1.2), 0.1, brass)
    # Warm glowing glass core.
    canvas.round_box((cx, cy, cz), (0.95, 0.95, 0.95), 0.1, flame, glow=vox.GLOW_OWN)


def _draw_dropped_hood(canvas, pose_state):
    """Sculpt a folded dark hood resting back behind the collar of eighth_unhooded."""
    neck = pose_state["neck"]
    col = (0.06, 0.07, 0.10)
    rim = (0.86, 0.92, 1.00)
    nx, ny, nz = float(neck[0]), float(neck[1]) - 0.8, float(neck[2]) - 2.4
    canvas.ellipsoid((nx, ny, nz), (3.2, 1.8, 2.0), col)
    canvas.put(nx - 2.6, ny + 0.8, nz + 0.4, rim, glow=vox.GLOW_OWN)
    canvas.put(nx + 2.6, ny + 0.8, nz + 0.4, rim, glow=vox.GLOW_OWN)


def _poses_look_up():
    """Stand still, tilting head back to gaze up at the full sky."""
    k0 = {
        "spine": (-4.0, 0.0, 0.0),
        "head": (-22.0, 0.0, 0.0),
        "sh_l": (-18.0, 0.0, 10.0),
        "el_l": (-28.0, 0.0, 0.0),
        "sh_r": (6.0, 0.0, -8.0),
        "el_r": (-14.0, 0.0, 0.0),
    }
    k1 = dict(k0)
    k1["head"] = (-28.0, 2.0, 0.0)
    return [k0, k1]


def _poses_set_lamp():
    """Kneel forward gently to set the small lamp down into the grass."""
    k0 = {
        "spine": (12.0, 0.0, 0.0),
        "head": (18.0, 0.0, 0.0),
        "sh_l": (-34.0, 0.0, 8.0),
        "el_l": (-22.0, 0.0, 0.0),
        "sh_r": (8.0, 0.0, -10.0),
        "el_r": (-16.0, 0.0, 0.0),
    }
    k1 = {
        "root": (0.0, -4.5, 0.0),
        "spine": (34.0, 0.0, 0.0),
        "head": (24.0, 0.0, 0.0),
        "hip_l": (-68.0, 6.0, 0.0),
        "kn_l": (78.0, 0.0, 0.0),
        "hip_r": (8.0, -6.0, 0.0),
        "kn_r": (84.0, 0.0, 0.0),
        "sh_l": (-64.0, 0.0, 6.0),
        "el_l": (-18.0, 0.0, 0.0),
        "sh_r": (-24.0, 0.0, -12.0),
        "el_r": (-32.0, 0.0, 0.0),
    }
    return vox.pose_cycle([k0, k1], 3, closed=False, ease=True)


def _poses_unhood():
    """Lift both hands to the hood and draw it smoothly back off the head."""
    k0 = {
        "spine": (4.0, 0.0, 0.0),
        "head": (6.0, 0.0, 0.0),
        "sh_l": (-110.0, 0.0, 18.0),
        "el_l": (-76.0, 0.0, -14.0),
        "sh_r": (-110.0, 0.0, -18.0),
        "el_r": (-76.0, 0.0, 14.0),
    }
    k1 = {
        "spine": (-2.0, 0.0, 0.0),
        "head": (-10.0, 0.0, 0.0),
        "sh_l": (-135.0, 0.0, 28.0),
        "el_l": (-46.0, 0.0, -12.0),
        "sh_r": (-135.0, 0.0, -28.0),
        "el_r": (-46.0, 0.0, 12.0),
    }
    k2 = {
        "spine": (-4.0, 0.0, 0.0),
        "head": (-14.0, 0.0, 0.0),
        "sh_l": (-16.0, 0.0, 16.0),
        "el_l": (-24.0, 0.0, 0.0),
        "sh_r": (-16.0, 0.0, -16.0),
        "el_r": (-24.0, 0.0, 0.0),
    }
    return vox.pose_cycle([k0, k1, k2], 4, closed=False, ease=True)


def _poses_shade_eyes():
    """Raise the right hand across the brow to shield the eyes from bright morning sun."""
    k0 = {
        "spine": (-2.0, 0.0, 0.0),
        "head": (-10.0, -6.0, 0.0),
        "sh_l": (8.0, 0.0, 10.0),
        "el_l": (-18.0, 0.0, 0.0),
        "sh_r": (-108.0, 0.0, -14.0),
        "el_r": (-86.0, 0.0, 20.0),
    }
    k1 = dict(k0)
    k1["head"] = (-12.0, 10.0, 0.0)
    return vox.pose_cycle([k0, k1], 3, closed=False, ease=True)


def build():
    """Build player_small and eighth_unhooded ModelDefs."""
    p_box = (24, 30, 24)
    p_stand_lamp = [
        fig.sculpt_figure(PLAYER_STYLE, a, p_box, prop_fn=_draw_small_lamp)
        for a in fig.poses_stand(3, arm_relax=12.0)
    ]
    p_look_up = [
        fig.sculpt_figure(PLAYER_STYLE, a, p_box, prop_fn=_draw_small_lamp)
        for a in _poses_look_up()
    ]
    p_walk_lamp = [
        fig.sculpt_figure(PLAYER_STYLE, a, p_box, prop_fn=_draw_small_lamp)
        for a in fig.poses_walk(6, stride=28.0, arm_swing=20.0, lean=4.0)
    ]
    p_set_lamp = [
        fig.sculpt_figure(PLAYER_STYLE, a, p_box, coat_mode="kneel", prop_fn=_draw_small_lamp)
        for a in _poses_set_lamp()
    ]
    p_stand_free = [
        fig.sculpt_figure(PLAYER_STYLE, a, p_box)
        for a in fig.poses_stand(3, arm_relax=10.0)
    ]
    player_def = vox.ModelDef(
        "player_small",
        16,
        [
            ("stand_lamp", p_stand_lamp),
            ("look_up", p_look_up),
            ("walk_lamp", p_walk_lamp),
            ("set_lamp", p_set_lamp),
            ("stand_free", p_stand_free),
        ],
    )

    e_box = (28, 36, 28)
    e_unhood = [
        fig.sculpt_figure(EIGHTH_SUN_STYLE, a, e_box, prop_fn=_draw_dropped_hood)
        for a in _poses_unhood()
    ]
    e_shade = [
        fig.sculpt_figure(EIGHTH_SUN_STYLE, a, e_box, prop_fn=_draw_dropped_hood)
        for a in _poses_shade_eyes()
    ]
    e_stand = [
        fig.sculpt_figure(EIGHTH_SUN_STYLE, a, e_box, prop_fn=_draw_dropped_hood)
        for a in fig.poses_stand(3, arm_relax=10.0)
    ]
    e_walk = [
        fig.sculpt_figure(EIGHTH_SUN_STYLE, a, e_box, prop_fn=_draw_dropped_hood)
        for a in fig.poses_walk(6, stride=30.0, arm_swing=24.0, lean=5.0)
    ]
    eighth_sun_def = vox.ModelDef(
        "eighth_unhooded",
        16,
        [
            ("unhood", e_unhood),
            ("shade_eyes", e_shade),
            ("stand", e_stand),
            ("walk", e_walk),
        ],
    )
    return [player_def, eighth_sun_def]
