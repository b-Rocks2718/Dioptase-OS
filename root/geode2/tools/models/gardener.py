"""The first figure (green, broad, slow, kneels often): 16 voxels per metre.

Sculpted on the shared hooded-coat skeleton with broad shoulders, a wide flared
coat hem, warm earth-brown boots and belt, and bright dioptase-green light under
the hood. Includes poses for standing, slow walking, kneeling to plant, sitting,
sitting down, lifting a lamp, and clapping.
"""
import numpy as np
import vox
from models import _figures as fig

STYLE = fig.FigureStyle(
    coat_main=(0.14, 0.44, 0.32),
    coat_dark=(0.08, 0.28, 0.21),
    coat_trim=(0.35, 0.72, 0.54),
    sash_col=(0.38, 0.24, 0.13),
    boot_col=(0.24, 0.15, 0.09),
    face_col=(0.56, 1.00, 0.78),
    hand_col=(0.56, 1.00, 0.78),
    face_glow=vox.GLOW_OWN,
    hand_glow=vox.GLOW_OWN,
    scale_h=0.96,
    scale_w=1.12,
    hem_flare=1.12,
    hood_scale=1.06,
    hood_peak=2.4,
    stoop=4.0,
    coat_hem_y=3.6,
)


def _poses_kneel_plant():
    """Kneeling low on one knee, reaching forward to press a sprout into soil."""
    k_down = {
        "root": (0.0, -4.8, -0.5),
        "spine": (26.0, 0.0, 0.0),
        "head": (22.0, 0.0, 0.0),
        "hip_l": (-78.0, 8.0, 0.0),
        "kn_l": (82.0, 0.0, 0.0),
        "hip_r": (18.0, -6.0, 0.0),
        "kn_r": (94.0, 0.0, 0.0),
        "sh_l": (-56.0, 0.0, 12.0),
        "el_l": (-22.0, 0.0, -8.0),
        "sh_r": (-62.0, 0.0, -12.0),
        "el_r": (-24.0, 0.0, 8.0),
    }
    k_press = {
        "root": (0.0, -5.2, 0.2),
        "spine": (38.0, 0.0, 0.0),
        "head": (28.0, 0.0, 0.0),
        "hip_l": (-82.0, 8.0, 0.0),
        "kn_l": (86.0, 0.0, 0.0),
        "hip_r": (20.0, -6.0, 0.0),
        "kn_r": (96.0, 0.0, 0.0),
        "sh_l": (-76.0, 0.0, 8.0),
        "el_l": (-10.0, 0.0, -12.0),
        "sh_r": (-78.0, 0.0, -8.0),
        "el_r": (-10.0, 0.0, 12.0),
    }
    k_pat = {
        "root": (0.0, -4.6, -0.2),
        "spine": (24.0, 0.0, 0.0),
        "head": (16.0, 0.0, 0.0),
        "hip_l": (-78.0, 8.0, 0.0),
        "kn_l": (82.0, 0.0, 0.0),
        "hip_r": (18.0, -6.0, 0.0),
        "kn_r": (94.0, 0.0, 0.0),
        "sh_l": (-52.0, 0.0, 18.0),
        "el_l": (-38.0, 0.0, -6.0),
        "sh_r": (-52.0, 0.0, -18.0),
        "el_r": (-38.0, 0.0, 6.0),
    }
    return vox.pose_cycle([k_down, k_press, k_pat], 4, closed=False, ease=True)


def _poses_clap():
    """Open arms wide, clap hands sharply together in front of chest, then open."""
    open_p = {
        "spine": (-4.0, 0.0, 0.0),
        "head": (-6.0, 0.0, 0.0),
        "sh_l": (-46.0, 26.0, 36.0),
        "el_l": (-52.0, 0.0, 0.0),
        "sh_r": (-46.0, -26.0, -36.0),
        "el_r": (-52.0, 0.0, 0.0),
    }
    shut_p = {
        "root": (0.0, 0.5, 0.0),
        "spine": (5.0, 0.0, 0.0),
        "head": (4.0, 0.0, 0.0),
        "sh_l": (-66.0, -34.0, -6.0),
        "el_l": (-46.0, -22.0, -10.0),
        "sh_r": (-66.0, 34.0, 6.0),
        "el_r": (-46.0, 22.0, 10.0),
    }
    return [open_p, shut_p, vox.pose_lerp(shut_p, open_p, 0.5)]


def build():
    """Construct the gardener ModelDef across all seven pose groups."""
    box = (28, 30, 36)
    stand = [fig.sculpt_figure(STYLE, a, box) for a in fig.poses_stand(3, arm_relax=14.0)]
    walk = [fig.sculpt_figure(STYLE, a, box) for a in fig.poses_walk(6, stride=28.0, arm_swing=24.0, lean=6.0)]
    kneel = [fig.sculpt_figure(STYLE, a, box, coat_mode="kneel") for a in _poses_kneel_plant()]
    sit = [fig.sculpt_figure(STYLE, a, box, coat_mode="sit") for a in fig.poses_sit(2, head_bow=16.0)]
    sit_down = [
        fig.sculpt_figure(STYLE, a, box, coat_mode="sit" if i == 2 else "stand")
        for i, a in enumerate(fig.poses_sit_down(3, head_bow=16.0))
    ]
    lift = [
        fig.sculpt_figure(STYLE, a, box, prop_fn=lambda c, p: fig.draw_held_lamp(c, p))
        for a in fig.poses_lift_lamp(3)
    ]
    clap = [fig.sculpt_figure(STYLE, a, box) for a in _poses_clap()]

    return vox.ModelDef(
        "gardener",
        16,
        [
            ("stand", stand),
            ("walk", walk),
            ("kneel_plant", kneel),
            ("sit", sit),
            ("sit_down", sit_down),
            ("lift_lamp", lift),
            ("clap", clap),
        ],
    )
