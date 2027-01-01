"""Creatures of the Hollow: cinderhound, slagger, wisp-mother and her wisps, the masks of the
choir, hooksail, echo (16 voxels per metre).

Down there light is what lives: every one of them carries its own, and one reads them by it.
"""
import math
import numpy as np
import vox

TAU = math.tau
HOT = (1.00, 0.52, 0.16)
HOTTER = (1.00, 0.84, 0.44)
WHITE_HOT = (1.00, 0.98, 0.82)


# ---- cinderhound: a lean dog of coal with embers in its cracks ----

COAL = (0.13, 0.11, 0.13)
COAL_LIGHT = (0.28, 0.23, 0.25)
ASH = (0.62, 0.60, 0.60)
ASH_DARK = (0.42, 0.40, 0.42)


def _hound(phase=None, crouch=0.0, leap=0.0, head=0.0, ash=False, glow=0.5):
    """head: -1 to the ground .. 1 thrown back in a howl; ash: it has met water."""
    c = vox.Canvas(24, 48, 34)
    dark, light = (ASH_DARK, ASH) if ash else (COAL, COAL_LIGHT)
    y = 11.0 - 3.6 * crouch + 2.0 * leap
    for i, (sx, sz) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        ph = 0.0 if phase is None else phase + (0.6 if sx > 0 else 0.0) + (0 if sz > 0 else math.pi)
        fwd = 5.4 * math.sin(ph) if phase is not None else 0.0
        lift = max(0.0, math.cos(ph)) * 3.0 if phase is not None else 0.0
        if leap:
            fwd, lift = sz * 7.0 * leap, 4.0 * leap
        hip = np.array([sx * 2.8, y - 0.6, sz * 6.6], dtype=np.float32)
        foot = np.array([sx * 3.2, 0.8 + lift, sz * 7.4 + fwd], dtype=np.float32)
        knee = 0.5 * (hip + foot) + np.array([0.0, 0.0, 2.0 if sz > 0 else -2.8], dtype=np.float32)
        c.capsule(hip, knee, 2.1, 1.2, dark)
        c.capsule(knee, foot, 1.1, 0.8, light)
        c.capsule(foot, foot + np.array([0, -0.2, 1.8], dtype=np.float32), 1.0, 0.7, dark)
    s = c.sdf()
    s.capsule((0.0, y + 0.8, 6.4), (0.0, y + 0.2, -2.0), 4.2, 2.7, k=1.0)
    s.capsule((0.0, y + 0.2, -2.0), (0.0, y + 0.4, -7.0), 2.7, 3.1, k=1.0)
    m = c.fill_sdf(s, dark)
    c.paint_mask(m & (c.gy > y + 2.2), light)
    # Ribs of ember that show between the coal.
    crack = m & (np.mod(c.gz * 0.9 + c.gy * 0.7 + 1.6 * np.sin(c.gy), 4.6) < 0.9 + glow) & (np.abs(c.gx) > 1.4)
    if not ash:
        c.paint_mask(crack, HOT if glow < 0.9 else HOTTER, glow=vox.GLOW_OWN)
    # Neck, long head, jaws.
    h = np.array([0.0, y + 6.0 + 4.0 * max(head, 0) + 7.4 * min(head, 0) - 1.6 * leap, 12.6 - 2.0 * abs(head) + 2.0 * leap], dtype=np.float32)
    c.capsule((0.0, y + 2.2, 7.4), h, 3.1, 2.3, dark)
    d = np.array([0.0, 0.85 * head if head > 0 else 0.2 * head - 0.15, 1.0 - 0.4 * max(head, 0)], dtype=np.float32)
    c.ellipsoid(h, (2.7, 2.6, 3.0), light)
    c.capsule(h, h + d * 7.0 + np.array([0, 0.5, 0], dtype=np.float32), 1.9, 1.1, dark)
    c.capsule(h - np.array([0, 1.4, 0], dtype=np.float32), h + d * 6.0 - np.array([0, 2.2 + 1.6 * (crouch + leap), 0], dtype=np.float32), 1.2, 0.8, dark)
    if not ash:
        c.capsule(h + d * 2.0 - np.array([0, 1.0, 0], dtype=np.float32), h + d * 5.4 - np.array([0, 1.2, 0], dtype=np.float32), 0.9, 0.7, HOTTER, glow=vox.GLOW_OWN)
    for sx in (-1.0, 1.0):
        c.capsule(h + np.array([sx * 1.8, 1.6, -0.8], dtype=np.float32), h + np.array([sx * 2.6, 5.6, -2.8 - 2.0 * leap], dtype=np.float32), 1.0, 0.45, light)
        c.ellipsoid(h + np.array([sx * 1.9, 1.0, 1.8], dtype=np.float32), (0.9, 0.8, 1.0), WHITE_HOT if not ash else ASH_DARK, glow=vox.GLOW_NONE if ash else vox.GLOW_OWN)
    # A mane and a tail that burn.
    for k in range(6):
        p = np.array([0.0, y + 4.6 - 0.4 * k, 8.0 - 3.0 * k], dtype=np.float32)
        t = p + np.array([math.sin(k * 2.0) * 1.2, 3.4 + 2.0 * glow, -2.4], dtype=np.float32)
        c.capsule(p, t, 1.1, 0.45, ASH if ash else HOT, glow=vox.GLOW_NONE if ash else vox.GLOW_OWN)
    sw = 0.0 if phase is None else 2.0 * math.sin(phase)
    c.capsule((0.0, y + 1.4, -9.0), (sw, y + 4.6, -15.0), 1.5, 0.9, dark)
    c.capsule((sw, y + 4.6, -15.0), (sw * 1.6, y + 8.0, -17.6), 1.2, 0.5, ASH if ash else HOTTER, glow=vox.GLOW_NONE if ash else vox.GLOW_OWN)
    return c


def cinderhound():
    return vox.ModelDef("cinderhound", 16, [
        ("run", [_hound(i * TAU / 4) for i in range(4)]),
        ("stand", [_hound(head=0.3), _hound(head=1.0, glow=0.9)]),
        ("crouch", [_hound(crouch=0.6, head=-0.5, glow=0.9), _hound(crouch=1.0, head=-0.7, glow=1.5)]),
        ("leap", [_hound(leap=1.0, glow=1.2)]),
        ("ash", [_hound(crouch=0.2, head=0.2, ash=True)]),
    ])


# ---- slagger: a furnace on legs ----

IRON = (0.32, 0.28, 0.28)
IRON_LIGHT = (0.52, 0.45, 0.42)
IRON_DARK = (0.18, 0.15, 0.16)
RUST = (0.52, 0.28, 0.18)


def _slagger(phase=None, door=0.0, arm=0.0, stamp=0.0, slump=0.0, heat=0.5):
    """door: 0 shut .. 1 its core lies open; arm: the throwing arm drawn back 0 .. 1, thrown -1."""
    c = vox.Canvas(46, 34, 46)
    y = 13.0 - 5.0 * slump - 2.0 * stamp
    for sx in (-1.0, 1.0):
        ph = 0.0 if phase is None else phase + (0 if sx > 0 else math.pi)
        fwd = 3.4 * math.sin(ph) if phase is not None else 0.0
        lift = max(0.0, math.cos(ph)) * 3.0 if phase is not None else 0.0
        if stamp and sx > 0:
            lift = 7.0 * stamp
        c.capsule((sx * 6.0, y, 0.0), (sx * 7.4, 6.0 + lift * 0.7, fwd * 0.6 + 1.0), 3.2, 2.8, IRON_DARK)
        c.round_box((sx * 7.6, 2.4 + lift, fwd + 0.8), (3.8, 2.4, 4.8), 1.0, IRON)
        c.paint_near_point((sx * 7.6, 1.0 + lift, fwd + 4.6), 2.0, RUST)
    # The kiln: a barrel of plates with rivets, a grate for a belly.
    s = c.sdf()
    s.ellipsoid((0.0, y + 11.0, 0.0), (11.6, 12.0, 10.4))
    m = c.fill_sdf(s, IRON)
    c.paint_mask(m & (np.mod(c.gy, 6.0) < 1.0), IRON_DARK)
    a = np.arctan2(c.gx, c.gz)
    c.paint_mask(m & (np.mod(c.gy, 6.0) < 1.0) & (np.mod(a * 6.0, 1.0) < 0.24), IRON_LIGHT)
    c.paint_mask(m & (c.gy > y + 18.0), RUST)
    # The door in front, which slides up; behind it all is light.
    front = m & (c.gz > 4.0) & (np.abs(c.gx) < 5.6) & (np.abs(c.gy - (y + 10.0)) < 5.4)
    if door > 0.05:
        op = front & (c.gy < y + 4.6 + 10.8 * door)
        core = HOTTER if door < 0.9 else WHITE_HOT
        c.paint_mask(op, core, glow=vox.GLOW_OWN)
        c.paint_mask(op & ((np.abs(c.gx) > 4.4) | (c.gy < y + 5.6)), HOT, glow=vox.GLOW_OWN)
    c.paint_mask(front & (c.gy >= y + 4.6 + 10.8 * door), IRON_LIGHT)
    for k in (-3, 0, 3):
        c.paint_mask(front & (np.abs(c.gx - k) < 0.6) & (c.gy >= y + 4.6 + 10.8 * door), HOT, glow=vox.GLOW_OWN)
    # A chimney for a head, with two draught holes for eyes.
    c.cylinder((0.0, y + 21.0, -1.0), (0.0, y + 27.0 - 2 * slump, -1.0), 4.4, IRON_DARK)
    c.cylinder((0.0, y + 27.0 - 2 * slump, -1.0), (0.0, y + 28.6 - 2 * slump, -1.0), 5.2, IRON_LIGHT)
    c.cylinder((0.0, y + 28.0 - 2 * slump, -1.0), (0.0, y + 29.4 - 2 * slump, -1.0), 3.0 + heat, HOT, glow=vox.GLOW_OWN)
    for sx in (-1.0, 1.0):
        c.ellipsoid((sx * 2.0, y + 24.0 - 2 * slump, 3.0), (1.1, 1.0, 1.0), HOTTER, glow=vox.GLOW_OWN)
    # Arms: the right one a ladle.
    for sx in (-1.0, 1.0):
        sh = np.array([sx * 11.4, y + 15.0, 0.0], dtype=np.float32)
        lift = arm if sx > 0 else 0.0
        hand = sh + np.array([sx * 4.0, -11.0 + 22.0 * max(lift, 0) + 8.0 * max(-lift, 0), 3.0 - 9.0 * max(lift, 0) + 11.0 * max(-lift, 0)], dtype=np.float32)
        elbow = 0.5 * (sh + hand) + np.array([sx * 3.0, 0, -1.0], dtype=np.float32)
        c.ellipsoid(sh, (3.6, 3.6, 3.6), IRON_LIGHT)
        c.capsule(sh, elbow, 2.3, 2.0, IRON_DARK)
        c.capsule(elbow, hand, 2.1, 2.3, IRON)
        if sx > 0:
            c.ellipsoid(hand, (4.0, 3.4, 4.0), IRON_LIGHT)
            if arm >= 0:
                c.ellipsoid(hand + np.array([0, 2.2, 0], dtype=np.float32), (3.0, 2.0 + arm, 3.0), HOTTER, glow=vox.GLOW_OWN)
        else:
            c.round_box(hand, (3.4, 3.0, 3.4), 0.8, IRON_LIGHT)
    c.fill_interior(IRON_DARK)
    return c


def slagger():
    return vox.ModelDef("slagger", 16, [
        ("walk", [_slagger(i * TAU / 4) for i in range(4)]),
        ("ladle", [_slagger(arm=0.5, heat=1.0), _slagger(arm=1.0, heat=1.6)]),
        ("open", [_slagger(arm=-1.0, door=0.7), _slagger(arm=-0.6, door=1.0), _slagger(arm=-0.5, door=1.0, heat=1.4)]),
        ("stamp", [_slagger(stamp=1.0, heat=1.4), _slagger(stamp=0.2, heat=0.2)]),
        ("slump", [_slagger(slump=1.0, door=1.0, arm=-0.2, heat=0.0), _slagger(slump=0.9, door=1.0, arm=-0.2, heat=0.6)]),
    ])


# ---- wisp-mother: a bell of light with a skirt of threads ----

VEIL = (0.58, 0.90, 1.00)
VEIL_DEEP = (0.36, 0.58, 1.00)
VEIL_ROSE = (0.94, 0.66, 1.00)
SEED = (1.00, 0.96, 0.78)


def _mother(phase=0.0, open_=0.0, dim=0.0, down=0.0):
    """open_: 0 a closed bell .. 1 she sings, the rim spread; dim: her light has gone; down: she lies there."""
    c = vox.Canvas(44, 44, 48)
    y = 26.0 - 9.0 * down
    pulse = 0.8 * math.sin(phase)
    r = 11.0 + 3.6 * open_ + pulse + 2.0 * down
    h = 12.0 - 2.4 * open_ - pulse - 3.6 * down
    kind = vox.glow_crystal("blue") if dim < 0.5 else vox.GLOW_NONE
    rose = vox.glow_crystal("violet") if dim < 0.5 else vox.GLOW_NONE
    fade = 1.0 - 0.55 * dim
    s = c.sdf()
    s.ellipsoid((0.0, y, 0.0), (r, h, r))
    inner = c.sdf()
    inner.ellipsoid((0.0, y - 2.0, 0.0), (r - 1.7, h - 1.4, r - 1.7))
    shell = (s.d <= 0.0) & (inner.d > 0.0) & (c.gy > y - 3.0 + 1.6 * np.sin(np.arctan2(c.gx, c.gz) * 8.0 + phase))
    c.fill_mask(shell, vox.scale_rgb(VEIL, fade), glow=kind)
    a = np.arctan2(c.gx, c.gz)
    # Ribs of rose run down the bell; between them it is open, so that one sees her heart.
    c.paint_mask(shell & (np.abs(np.sin(a * 4.0)) > 0.93), vox.scale_rgb(VEIL_ROSE, fade), glow=rose)
    gaps = shell & (np.abs(np.sin(a * 4.0)) < 0.55) & (np.mod(c.gx + c.gy + c.gz, 2.0) < 1.0) & (c.gy < y + h * 0.7)
    c.filled[gaps] = False
    c.glow[gaps] = 0
    # The heart: a seed of warm light.
    if dim < 0.9:
        c.ellipsoid((0.0, y - 1.0, 0.0), (3.2 + pulse * 0.5, 4.2 + pulse, 3.2 + pulse * 0.5), SEED, glow=vox.GLOW_OWN)
    else:
        c.ellipsoid((0.0, y - 1.0, 0.0), (3.0, 3.6, 3.0), (0.62, 0.50, 0.44))
    # Threads: eight long ones that swing, and a frill.
    for k in range(8):
        ang = k * TAU / 8 + 0.2
        p = np.array([math.sin(ang) * r * 0.82, y - 3.4, math.cos(ang) * r * 0.82], dtype=np.float32)
        for j in range(4):
            t = (j + 1) / 4.0
            sw = 2.0 * math.sin(phase + k * 1.3 - t * 3.0) * t
            low = 21.0 * (1.0 - 0.72 * down)
            q = np.array([math.sin(ang) * (r * 0.82 * (1.0 - 0.3 * t + 0.5 * open_ * t)) + sw, max(y - 3.4 - low * t, 0.8), math.cos(ang) * (r * 0.82 * (1.0 - 0.3 * t + 0.5 * open_ * t)) + sw * 0.6], dtype=np.float32)
            c.capsule(p, q, 0.85 - 0.12 * j, 0.7 - 0.1 * j, vox.scale_rgb(VEIL_ROSE if k % 2 else VEIL_DEEP, fade), glow=rose if k % 2 else kind)
            p = q
        if dim < 0.5:
            c.ellipsoid(p, (1.1, 1.1, 1.1), SEED, glow=vox.GLOW_OWN)
    return c


def wisp_mother():
    return vox.ModelDef("wisp_mother", 16, [
        ("hover", [_mother(i * TAU / 6) for i in range(6)]),
        ("sing", [_mother(0.6, 0.5), _mother(1.4, 1.0), _mother(2.6, 0.8)]),
        ("dim", [_mother(0.0, 0.3, 1.0, 1.0), _mother(2.0, 0.4, 1.0, 1.0)]),
    ])


def _wisp(phase=0.0, dart=0.0):
    c = vox.Canvas(16, 24, 16)
    y = 7.0
    c.ellipsoid((0.0, y, 0.0), (2.6, 2.6, 2.8 + dart), VEIL, glow=vox.glow_crystal("blue"))
    c.ellipsoid((0.0, y, 0.6), (1.6, 1.6, 1.8), SEED, glow=vox.GLOW_OWN)
    for k in range(3):
        a = k * TAU / 3 + phase
        c.capsule((math.sin(a) * 1.6, y + math.cos(a) * 1.6, -1.4), (math.sin(a) * (3.4 - 2 * dart), y + math.cos(a) * (3.4 - 2 * dart), -5.0 - 4.0 * dart), 0.9, 0.45, VEIL_ROSE, glow=vox.glow_crystal("violet"))
    return c


def wisp():
    return vox.ModelDef("wisp", 16, [("float", [_wisp(i * TAU / 12) for i in range(4)]), ("dart", [_wisp(0.0, 1.0), _wisp(1.0, 1.0)])], keep_ground=True)


# ---- choir: a mask that sings ----

BONE = (0.90, 0.86, 0.76)
BONE_DARK = (0.62, 0.56, 0.52)
GOLD = (0.92, 0.72, 0.30)


def _mask(mouth=0.0, lead=False, sad=0.0, crack=False):
    c = vox.Canvas(30, 20, 36)
    y = 17.0
    s = c.sdf()
    s.ellipsoid((0.0, y, 0.0), (9.6, 13.0, 5.6))
    s.ellipsoid((0.0, y - 1.0, -4.4), (11.0, 14.0, 5.6), op="sub")
    m = c.fill_sdf(s, BONE)
    c.paint_mask(m & (np.abs(c.gx) > 7.4), BONE_DARK)
    # Eyes: long drops; the one that leads has light in them.
    for sx in (-1.0, 1.0):
        e = vox.sd_ellipsoid(c.gx, c.gy, c.gz, (sx * 3.8, y + 3.4, 4.0), (1.9, 3.0 - sad, 3.4), vox.rot_matrix(roll=sx * (10 + 16 * sad))) <= 0
        c.paint_mask(e & m, HOTTER if lead else (0.10, 0.08, 0.12), glow=vox.GLOW_OWN if lead else vox.GLOW_NONE)
        c.capsule((sx * 2.0, y + 7.6 + sad, 4.4), (sx * 6.4, y + 7.0 - 2.4 * sad, 3.0), 0.8, 0.6, GOLD)
    # The mouth: a slit that opens into a round O.
    e = vox.sd_ellipsoid(c.gx, c.gy, c.gz, (0.0, y - 5.4, 4.4), (1.6 + 1.6 * mouth, 0.8 + 3.2 * mouth, 4.0)) <= 0
    c.paint_mask(e & m, HOT if lead else (0.10, 0.08, 0.12), glow=vox.GLOW_OWN if lead else vox.GLOW_NONE)
    c.capsule((0.0, y + 5.0, 5.4), (0.0, y - 1.4, 6.2), 0.9, 1.3, BONE_DARK if not lead else GOLD)
    # A crown of five rays.
    for k in range(-2, 3):
        a = k * 0.34
        p = np.array([math.sin(a) * 9.0, y + math.cos(a) * 11.6, 1.0], dtype=np.float32)
        c.capsule(p, p + np.array([math.sin(a) * 5.0, math.cos(a) * (6.4 - abs(k)), 0], dtype=np.float32), 1.2, 0.5, GOLD, glow=vox.GLOW_OWN if lead else vox.GLOW_NONE)
    if crack:
        c.paint_mask(m & (np.abs(c.gx - 2.0 - 1.4 * np.sin(c.gy * 0.9)) < 0.7), (0.12, 0.08, 0.10))
    return c


def choir():
    return vox.ModelDef("choir", 16, [
        ("mute", [_mask(), _mask(0.12)]),
        ("sings", [_mask(0.5), _mask(1.0)]),
        ("leads", [_mask(0.1, True), _mask(0.55, True), _mask(1.0, True)]),
        ("falls", [_mask(0.2, sad=1.0, crack=True)]),
    ])


# ---- hooksail: a sail with a hook at each corner ----

SAIL = (0.58, 0.26, 0.34)
SAIL_LIGHT = (0.80, 0.44, 0.44)
SAIL_DARK = (0.34, 0.14, 0.24)
HOOK = (0.90, 0.84, 0.70)


def _hooksail(furled=0.0, billow=0.0, flap=0.0):
    """furled: 1 it hangs from its hooks, folded; billow: how full of air it is."""
    c = vox.Canvas(48, 40, 34)
    if furled:
        # Upside down from the ceiling (the top of the canvas): a long folded cloth.
        top = 32.0
        for sx in (-1.0, 1.0):
            c.capsule((sx * 3.0, top - 4.0, 0.0), (sx * 4.0, top, 1.6), 1.0, 0.7, HOOK)
            c.sheet((sx * 0.6, top - 3.0, -2.0), (sx * 5.0, top - 5.0, 0.0), (sx * 1.0, top - 27.0, 0.0), (sx * 3.4, top - 24.0, 1.4), 1.2, SAIL if sx > 0 else SAIL_DARK)
        c.capsule((0.0, top - 6.0, 0.0), (0.0, top - 24.0, 0.6), 2.4, 1.8, SAIL_DARK)
        for sx in (-1.0, 1.0):
            c.ellipsoid((sx * 1.3, top - 26.0, 2.0), (0.9, 0.9, 0.9), (0.80, 1.0, 0.50), glow=vox.GLOW_OWN)
        return c
    y = 16.0
    nose = np.array([0.0, y, 12.0], dtype=np.float32)
    tail = np.array([0.0, y, -13.0], dtype=np.float32)
    for sx in (-1.0, 1.0):
        tip = np.array([sx * 21.0, y + 3.0 + 7.0 * flap, 3.0], dtype=np.float32)
        back = np.array([sx * 12.0, y + 1.0 + 5.0 * flap, -13.0], dtype=np.float32)
        m = c.sheet(nose, tip, tail, back, 0.9, SAIL, sag=(0.0, 4.0 + 4.0 * billow, 0.0))
        c.paint_mask(m & (np.mod(c.gx * 0.7 + c.gz * 0.4, 5.0) < 1.0), SAIL_LIGHT)
        c.capsule(nose, tip, 1.3, 0.9, SAIL_DARK)
        c.capsule(tip, back, 0.8, 0.7, SAIL_DARK)
        for p in (tip, back):
            c.capsule(p, p + np.array([sx * 1.4, -3.4, 1.0], dtype=np.float32), 1.0, 0.7, HOOK)
            c.capsule(p + np.array([sx * 1.4, -3.4, 1.0], dtype=np.float32), p + np.array([0.0, -5.0, 2.6], dtype=np.float32), 0.8, 0.45, HOOK)
        c.ellipsoid((sx * 2.0, y + 0.6, 12.4), (1.1, 1.0, 1.1), (0.80, 1.0, 0.50), glow=vox.GLOW_OWN)
    c.capsule(nose, tail, 2.4, 1.4, SAIL_DARK)
    return c


def hooksail():
    return vox.ModelDef("hooksail", 16, [
        ("hangs", [_hooksail(1.0)]),
        ("glides", [_hooksail(0.0, 0.3, 0.1), _hooksail(0.0, 0.6, -0.2), _hooksail(0.0, 0.8, 0.25)]),
        ("dives", [_hooksail(0.0, 0.0, 0.9)]),
    ])


# ---- echo: what is left of somebody who went by here three seconds ago ----

SHADE = (0.10, 0.06, 0.16)
SHADE_LIGHT = (0.26, 0.16, 0.40)
SHADE_EDGE = (0.60, 0.34, 0.96)


def _echo(phase=None, arm=0.0, torn=0.0):
    """arm: 0 down .. 1 lifted for a blow, -1 the blow itself."""
    c = vox.Canvas(28, 30, 34)
    for sx in (-1.0, 1.0):
        ph = 0.0 if phase is None else phase + (0 if sx > 0 else math.pi)
        fwd = 5.0 * math.sin(ph) if phase is not None else 0.0
        c.capsule((sx * 2.0, 12.0, 0.0), (sx * 2.2, 1.0 + max(0.0, math.cos(ph)) * 1.6 * (phase is not None), fwd), 2.0, 1.5, SHADE)
    s = c.sdf()
    s.capsule((0.0, 12.0, 0.0), (0.0, 20.0, 0.2), 3.6, 4.2, k=1.0)
    s.ellipsoid((0.0, 25.8, 0.6), (3.6, 3.8, 3.8), k=0.8)
    c.fill_sdf(s, SHADE)
    # A coat that frays into threads.
    for k in range(9):
        a = k * TAU / 9
        p = np.array([math.sin(a) * 4.2, 14.0, math.cos(a) * 3.8], dtype=np.float32)
        c.capsule(p, p + np.array([math.sin(a) * (1.8 + 2 * torn), -7.0 - 1.6 * (k % 3), math.cos(a) * (1.8 + 2 * torn) - 1.2], dtype=np.float32), 1.7, 0.6, SHADE_LIGHT if k % 2 else SHADE)
    sh = np.array([-4.6, 19.6, 0.4], dtype=np.float32)
    hand = sh + np.array([-1.0, 9.0 * max(arm, 0) - 5.0 * (arm == 0) - 2.0 * max(-arm, 0), 2.0 - 3.0 * max(arm, 0) + 7.0 * max(-arm, 0)], dtype=np.float32)
    c.capsule(sh, hand, 1.6, 1.3, SHADE)
    d = np.array([0.0, 0.9 * max(arm, 0) + 0.5 * (arm == 0) - 0.1, 1.0 - 1.3 * max(arm, 0)], dtype=np.float32)
    d = d / np.linalg.norm(d)
    c.capsule(hand, hand + d * 11.0, 0.95, 0.5, SHADE_EDGE, glow=vox.glow_crystal("violet"))
    c.capsule((4.6, 19.6, 0.4), (5.6, 13.4, 1.6), 1.6, 1.2, SHADE)
    m = c.filled.copy()
    c.paint_rim(SHADE_EDGE, glow=vox.glow_crystal("violet"), min_exposed=4, mask=m)
    # No face: one slit where the eyes were.
    c.ellipsoid((0.0, 26.2, 4.2), (2.5, 0.6, 0.8), (0.94, 0.84, 1.0), glow=vox.GLOW_OWN)
    return c


def echo():
    return vox.ModelDef("echo", 16, [
        ("stand", [_echo()]),
        ("walk", [_echo(i * TAU / 4) for i in range(4)]),
        ("lift", [_echo(0.6, 1.0)]),
        ("strike", [_echo(0.9, -1.0)]),
        ("torn", [_echo(0.3, 0.0, 1.0), _echo(-0.3, 0.0, 1.0)]),
    ])


def build():
    return [cinderhound(), slagger(), wisp_mother(), wisp(), choir(), hooksail(), echo()]
