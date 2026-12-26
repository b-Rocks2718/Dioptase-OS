"""The eighth figure (obsidian-dark coat, light only along edges): 16 vpm.

Shares the hooded-coat skeleton with a slightly taller, leaner silhouette and a
longer pointed hood. Unlike the other seven, the hood interior is dark; thin
pale silver-moonlight outlines trace only the hood rim, shoulders, and hem.
Includes stand, walk, look back, carry ladder, bow over a lamp, sit in the
dark, and hold out a flower.
"""
import numpy as np
import vox
from models import _figures as fig

STYLE = fig.FigureStyle(
    coat_main=(0.08, 0.08, 0.12),
    coat_dark=(0.05, 0.05, 0.07),
    coat_trim=(0.11, 0.12, 0.16),
    sash_col=(0.09, 0.10, 0.14),
    boot_col=(0.05, 0.05, 0.07),
    face_col=(0.04, 0.04, 0.06),
    hand_col=(0.09, 0.10, 0.14),
    face_glow=vox.GLOW_NONE,
    hand_glow=vox.GLOW_NONE,
    rim_col=(0.86, 0.92, 1.00),
    rim_glow=vox.GLOW_OWN,
    dark_hood_interior=True,
    scale_h=1.02,
    scale_w=0.95,
    hem_flare=1.04,
    hood_scale=1.06,
    hood_peak=3.3,
    stoop=2.0,
)


def _draw_carried_ladder(canvas, pose_state):
    """Draw a long wooden ladder resting diagonally over the right shoulder."""
    wood = (0.48, 0.31, 0.17)
    wood_dark = (0.32, 0.20, 0.10)
    sh = pose_state["sh_r"]
    ha = pose_state["ha_r"]
    # Anchor ladder near right shoulder, slanting forward-up and backward-down.
    anchor = sh + np.array([-1.6, 1.4, 0.0], dtype=np.float32)
    axis = np.array([0.05, 0.36, 0.93], dtype=np.float32)
    axis = axis / float(np.linalg.norm(axis))
    side = np.array([1.0, 0.0, 0.0], dtype=np.float32)
    # Two side rails spanning ~24 voxels (1.5 m section) for bold silhouette.
    r_half = 1.65
    t0, t1 = -11.5, 12.5
    for sgn in (-1.0, 1.0):
        off = side * (sgn * r_half)
        a = anchor + axis * t0 + off
        b = anchor + axis * t1 + off
        canvas.capsule(a, b, 0.58, 0.58, wood)
    # Seven rungs bridging the rails.
    for t in np.linspace(t0 + 2.0, t1 - 2.0, 7):
        ra = anchor + axis * float(t) - side * r_half
        rb = anchor + axis * float(t) + side * r_half
        canvas.capsule(ra, rb, 0.45, 0.45, wood_dark)


def _draw_held_flower(canvas, pose_state):
    """Draw a delicate five-petal white flower on a thin green stem in the right hand."""
    ha = pose_state["ha_r"]
    stem_col = (0.18, 0.52, 0.26)
    petal_col = (0.98, 0.98, 1.00)
    center_col = (1.00, 0.88, 0.36)
    # Slender 1-voxel stem rising gently forward from the hand.
    sx, sy, sz = float(ha[0]), float(ha[1]), float(ha[2]) + 0.6
    for k in range(5):
        canvas.put(sx, sy - 0.5 + k * 0.9, sz + k * 0.55, stem_col)
    tx, ty, tz = sx, sy + 3.4, sz + 2.6
    # Delicate 5-voxel cross/star blossom with glowing gold center.
    canvas.put(tx, ty, tz, center_col, glow=vox.GLOW_OWN)
    for dx, dy in ((0.0, 1.0), (1.0, 0.3), (0.6, -1.0), (-0.7, -1.0), (-1.0, 0.3)):
        canvas.put(tx + dx, ty + dy, tz + 0.2, petal_col, glow=vox.GLOW_OWN)


def _poses_look_back():
    """Turn head and upper torso back over the shoulder while pausing."""
    k0 = {
        "spine": (4.0, 18.0, 0.0),
        "head": (-2.0, 38.0, 0.0),
        "sh_l": (10.0, 0.0, 12.0),
        "el_l": (-22.0, 0.0, 0.0),
        "sh_r": (-20.0, 0.0, -14.0),
        "el_r": (-36.0, 0.0, 0.0),
    }
    k1 = {
        "spine": (2.0, 36.0, 0.0),
        "head": (-4.0, 76.0, 0.0),
        "sh_l": (18.0, 0.0, 18.0),
        "el_l": (-26.0, 0.0, 0.0),
        "sh_r": (-44.0, 0.0, -22.0),
        "el_r": (-46.0, 0.0, 0.0),
    }
    return vox.pose_cycle([k0, k1], 3, closed=False, ease=True)


def _poses_carry_ladder():
    """Walk cycle with right arm raised to steady the shouldered ladder."""
    walk = fig.poses_walk(6, stride=32.0, arm_swing=26.0, lean=9.0, bob=0.7)
    out = []
    for p in walk:
        q = dict(p)
        q["sh_r"] = (-82.0, 0.0, -18.0)
        q["el_r"] = (-48.0, 0.0, 14.0)
        out.append(q)
    return out


def _poses_bow_lamp():
    """Kneel forward gently, cupping both hands downward over a low flame."""
    k0 = {
        "root": (0.0, -3.5, 0.0),
        "spine": (28.0, 0.0, 0.0),
        "head": (22.0, 0.0, 0.0),
        "hip_l": (-62.0, 6.0, 0.0),
        "kn_l": (68.0, 0.0, 0.0),
        "hip_r": (10.0, -6.0, 0.0),
        "kn_r": (80.0, 0.0, 0.0),
        "sh_l": (-56.0, 10.0, 10.0),
        "el_l": (-28.0, 0.0, -14.0),
        "sh_r": (-56.0, -10.0, -10.0),
        "el_r": (-28.0, 0.0, 14.0),
    }
    k1 = {
        "root": (0.0, -5.0, 0.4),
        "spine": (42.0, 0.0, 0.0),
        "head": (30.0, 0.0, 0.0),
        "hip_l": (-78.0, 6.0, 0.0),
        "kn_l": (82.0, 0.0, 0.0),
        "hip_r": (18.0, -6.0, 0.0),
        "kn_r": (94.0, 0.0, 0.0),
        "sh_l": (-74.0, 18.0, 6.0),
        "el_l": (-22.0, 0.0, -22.0),
        "sh_r": (-74.0, -18.0, -6.0),
        "el_r": (-22.0, 0.0, 22.0),
    }
    return vox.pose_cycle([k0, k1, k1, k0], 4, closed=False, ease=True)


def _poses_sit_dark():
    """Seated quietly with head deeply bowed and forearms resting across knees."""
    k0 = {
        "root": (0.0, -6.4, 0.0),
        "spine": (24.0, 0.0, 0.0),
        "head": (34.0, 0.0, 0.0),
        "hip_l": (-84.0, 8.0, 0.0),
        "kn_l": (88.0, 0.0, 0.0),
        "hip_r": (-84.0, -8.0, 0.0),
        "kn_r": (88.0, 0.0, 0.0),
        "sh_l": (-38.0, 12.0, 8.0),
        "el_l": (-62.0, 0.0, -22.0),
        "sh_r": (-38.0, -12.0, -8.0),
        "el_r": (-62.0, 0.0, 22.0),
    }
    k1 = dict(k0)
    k1["spine"] = (28.0, 0.0, 0.0)
    k1["head"] = (38.0, 0.0, 0.0)
    return [k0, k1]


def _poses_hold_flower():
    """Extend the right hand gently forward holding out a single white flower."""
    k0 = {
        "spine": (4.0, -4.0, 0.0),
        "head": (6.0, 0.0, 0.0),
        "sh_l": (6.0, 0.0, 12.0),
        "el_l": (-20.0, 0.0, 0.0),
        "sh_r": (-52.0, 0.0, -10.0),
        "el_r": (-36.0, 0.0, 0.0),
    }
    k1 = {
        "spine": (8.0, -6.0, 0.0),
        "head": (10.0, 0.0, 0.0),
        "sh_l": (10.0, 0.0, 14.0),
        "el_l": (-18.0, 0.0, 0.0),
        "sh_r": (-84.0, 0.0, -8.0),
        "el_r": (-16.0, 0.0, 0.0),
    }
    return vox.pose_cycle([k0, k1], 3, closed=False, ease=True)


def build():
    """Construct the eighth ModelDef across all seven pose groups."""
    # Depth 36 accommodates the carried ladder projecting fore and aft.
    box = (28, 36, 36)
    stand = [fig.sculpt_figure(STYLE, a, box) for a in fig.poses_stand(3, arm_relax=10.0)]
    walk = [fig.sculpt_figure(STYLE, a, box) for a in fig.poses_walk(6, stride=32.0, arm_swing=28.0, lean=8.0)]
    look_back = [fig.sculpt_figure(STYLE, a, box) for a in _poses_look_back()]
    ladder = [
        fig.sculpt_figure(STYLE, a, box, prop_fn=_draw_carried_ladder)
        for a in _poses_carry_ladder()
    ]
    bow = [fig.sculpt_figure(STYLE, a, box, coat_mode="kneel") for a in _poses_bow_lamp()]
    sit_dark = [fig.sculpt_figure(STYLE, a, box, coat_mode="sit") for a in _poses_sit_dark()]
    flower = [
        fig.sculpt_figure(STYLE, a, box, prop_fn=_draw_held_flower)
        for a in _poses_hold_flower()
    ]

    return vox.ModelDef(
        "eighth",
        16,
        [
            ("stand", stand),
            ("walk", walk),
            ("look_back", look_back),
            ("carry_ladder", ladder),
            ("bow_lamp", bow),
            ("sit_dark", sit_dark),
            ("hold_flower", flower),
        ],
    )
