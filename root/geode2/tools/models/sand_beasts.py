"""The peaceful ones of the sandbox: grazer, strider, mossback (16 voxels per metre).

A grazer is a ball of long wool on short legs, with a dark face and curled horns. A strider is
a bird as tall as a horse, all legs and neck, with a back one can sit on. A mossback is an old
tortoise whose shell has become a garden.
"""
import math
import numpy as np
import vox

WOOL = (0.96, 0.92, 0.82)
WOOL_LIGHT = (1.00, 0.98, 0.94)
WOOL_DARK = (0.80, 0.72, 0.62)
FACE = (0.24, 0.18, 0.18)
HORN = (0.80, 0.68, 0.48)
HOOF = (0.18, 0.14, 0.14)
EYE = (0.96, 0.92, 0.80)


def _grazer(phase=None, down=0.0, shorn=False):
    """down: 0 looks about .. 1 its mouth in the grass; shorn: just brushed."""
    c = vox.Canvas(26, 36, 28)
    y = 9.0
    for i, (sx, sz) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        ph = 0.0 if phase is None else phase + (0 if i in (0, 3) else math.pi)
        fwd = 2.2 * math.sin(ph) if phase is not None else 0.0
        lift = max(0.0, math.cos(ph)) * 1.4 if phase is not None else 0.0
        c.capsule((sx * 3.4, y - 2.0, sz * 5.0), (sx * 3.4, 1.0 + lift, sz * 5.0 + fwd), 1.5, 1.2, FACE)
        c.ellipsoid((sx * 3.4, 0.8 + lift, sz * 5.0 + fwd + 0.3), (1.4, 0.9, 1.6), HOOF)
    fat = 0.78 if shorn else 1.0
    s = c.sdf()
    s.ellipsoid((0.0, y + 0.8, -0.5), (7.0 * fat, 6.4 * fat, 9.6 * fat))
    s.ellipsoid((0.0, y + 4.2 * fat, 4.2), (4.8 * fat, 4.4 * fat, 4.6 * fat), k=1.5)
    m = c.fill_sdf(s, WOOL)
    # Locks: rows of the wool that hang over each other.
    a = np.arctan2(c.gx, c.gz)
    wave = np.sin(a * 9.0) * 1.1
    for k, col in ((0, WOOL_DARK), (1, WOOL_LIGHT)):
        c.paint_mask(m & (np.mod(c.gy + wave + k * 2.2, 4.4) < 1.0), col)
    if not shorn:
        for i in range(11):
            t = i / 10.0 * math.tau
            c.capsule((6.2 * math.sin(t), y - 1.0, 8.4 * math.cos(t) - 0.5), (6.6 * math.sin(t), y - 5.0, 8.8 * math.cos(t) - 0.5), 1.4, 0.6, WOOL if i % 2 else WOOL_DARK)
    # Neck and head.
    hy = y + 5.4 - 9.6 * down
    hz = 11.6 + 0.6 * down
    c.capsule((0.0, y + 2.8, 6.6), (0.0, hy, hz - 1.6), 3.0, 2.4, WOOL)
    rot = vox.rot_matrix(pitch=22.0 + 40.0 * down)
    c.ellipsoid((0.0, hy, hz), (2.4, 2.3, 3.7), FACE, rot=rot)
    c.ellipsoid((0.0, hy + 2.0, hz - 1.6), (2.8, 1.6, 2.2), WOOL_LIGHT)
    for sx in (-1.0, 1.0):
        for i in range(8):
            t = i / 7.0 * 4.4
            c.ellipsoid((sx * (2.6 + 0.35 * i), hy + 1.0 + 1.9 * math.cos(t), hz - 2.4 - 1.9 * math.sin(t)), (1.15 - 0.07 * i,) * 3, HORN)
        c.put(sx * 2.2, hy + 0.7, hz + 1.2, EYE)
        c.put(sx * 2.4, hy + 0.7, hz + 1.2, EYE)
    c.fill_interior(WOOL)
    return c


def grazer():
    tau = math.tau
    return vox.ModelDef("grazer", 16, [
        ("stand", [_grazer()]),
        ("walk", [_grazer(phase=i * tau / 4, down=0.15) for i in range(4)]),
        ("graze", [_grazer(down=0.9), _grazer(down=1.0)]),
        ("shorn", [_grazer(shorn=True), _grazer(phase=0.8, shorn=True), _grazer(shorn=True, down=1.0), _grazer(phase=0.8 + math.pi, shorn=True)]),
    ])


BLUE = (0.20, 0.44, 0.52)
BLUE_LIGHT = (0.36, 0.64, 0.68)
BREAST = (0.94, 0.76, 0.46)
CREST = (0.90, 0.36, 0.24)
LEG = (0.88, 0.60, 0.28)
LEG_DARK = (0.62, 0.38, 0.20)
BEAK = (0.96, 0.82, 0.42)


def _strider(phase=None, run=0.0, nod=0.0):
    """phase: of its step; run: 0 walks .. 1 runs with its neck out; nod: it looks at the ground."""
    c = vox.Canvas(24, 44, 46)
    bob = 0.0 if phase is None else abs(math.sin(phase)) * 1.4 * (0.5 + run)
    y = 21.0 + bob
    for sx in (-1.0, 1.0):
        ph = 0.0 if phase is None else phase + (0.0 if sx > 0 else math.pi)
        reach = (4.0 + 4.0 * run) * math.sin(ph) if phase is not None else 0.6
        lift = max(0.0, math.cos(ph)) * (3.0 + 3.0 * run) if phase is not None else 0.0
        hip = np.array([sx * 3.0, y - 2.0, -1.0], dtype=np.float32)
        foot = np.array([sx * 3.0, 0.8 + lift, reach + 1.0], dtype=np.float32)
        knee = 0.5 * (hip + foot) + np.array([0.0, 1.4, -3.4 - 0.4 * lift], dtype=np.float32)
        c.capsule(hip, knee, 2.4, 1.2, BLUE)
        c.capsule(knee, foot, 1.0, 0.85, LEG)
        for tx in (-1.2, 0.0, 1.2):
            c.capsule(foot, foot + np.array([tx, -0.4, 3.2], dtype=np.float32), 0.75, 0.5, LEG_DARK)
    s = c.sdf()
    s.ellipsoid((0.0, y + 1.6, -1.0), (5.4, 5.0, 8.4))
    m = c.fill_sdf(s, BLUE)
    c.paint_mask(m & (c.gy < y + 0.6) & (c.gz > -3.0), BREAST)
    for sx in (-1.0, 1.0):
        w = c.ellipsoid((sx * 4.8, y + 2.2, -2.0), (1.7, 3.6, 6.8), BLUE_LIGHT)
        for k in (-6.0, -3.6, -1.2):
            c.paint_mask(w & (np.abs(c.gz - k) < 0.6), BLUE)
    # A fan of tail feathers.
    for tx in (-3.0, -1.0, 1.0, 3.0):
        c.capsule((tx * 0.6, y + 3.0, -8.0), (tx * 1.6, y + 7.5 - abs(tx) * 0.6, -13.0), 1.2, 0.8, BLUE_LIGHT if abs(tx) > 2 else CREST)
    # Neck in an S, small head, long beak.
    n0 = np.array([0.0, y + 3.4, 5.4], dtype=np.float32)
    n1 = np.array([0.0, y + 9.0 - 3.0 * run - 6.0 * nod, 9.4 + 2.0 * run], dtype=np.float32)
    n2 = np.array([0.0, y + 16.0 - 5.0 * run - 26.0 * nod, 9.0 + 4.6 * run + 4.0 * nod], dtype=np.float32)
    c.capsule(n0, n1, 2.9, 1.8, BLUE)
    c.capsule(n1, n2, 1.8, 1.5, BLUE_LIGHT)
    c.ellipsoid(n2 + np.array([0.0, 0.8, 0.6], dtype=np.float32), (2.1, 2.1, 2.7), BLUE)
    c.cone(n2 + np.array([0.0, 0.4, 2.4], dtype=np.float32), n2 + np.array([0.0, -0.6 - 1.4 * nod, 7.4], dtype=np.float32), 1.5, 0.4, BEAK)
    for k in range(3):
        c.capsule(n2 + np.array([0.0, 2.4, 0.0 - k], dtype=np.float32), n2 + np.array([0.0, 6.2 - k, -1.6 - k * 1.8], dtype=np.float32), 0.75, 0.5, CREST)
    for sx in (-1.0, 1.0):
        p = n2 + np.array([sx * 1.9, 1.2, 1.4], dtype=np.float32)
        c.put(p[0], p[1], p[2], (1.0, 0.94, 0.70), vox.GLOW_OWN)
        c.put(p[0], p[1] + 1, p[2], (0.08, 0.08, 0.10))
    c.fill_interior(BLUE)
    return c


def strider():
    tau = math.tau
    return vox.ModelDef("strider", 16, [
        ("stand", [_strider(), _strider(nod=0.12)]),
        ("walk", [_strider(phase=i * tau / 6) for i in range(6)]),
        ("run", [_strider(phase=i * tau / 6, run=1.0) for i in range(6)]),
        ("peck", [_strider(nod=0.8), _strider(nod=1.0)]),
    ])


SHELL = (0.42, 0.36, 0.26)
SHELL_DARK = (0.28, 0.22, 0.18)
MOSS = (0.36, 0.56, 0.22)
MOSS_LIGHT = (0.56, 0.74, 0.30)
SKIN = (0.60, 0.62, 0.40)
SKIN_DARK = (0.40, 0.44, 0.28)


def _mossback(phase=None, hidden=0.0, bare=False):
    """hidden: 0 .. 1 drawn into its shell; bare: somebody has just picked its garden."""
    c = vox.Canvas(34, 44, 36)
    y = 6.0 - 3.4 * hidden
    out = 1.0 - 0.75 * hidden
    for i, (sx, sz) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        ph = 0.0 if phase is None else phase + (0 if i in (0, 3) else math.pi)
        fwd = 2.0 * math.sin(ph) if phase is not None else 0.0
        lift = max(0.0, math.cos(ph)) * 1.2 if phase is not None else 0.0
        c.capsule((sx * 6.0, y, sz * 7.0), (sx * 9.4 * out, 1.6 + lift, sz * 9.0 * out + fwd), 2.8, 2.3, SKIN)
        c.ellipsoid((sx * 9.6 * out, 1.0 + lift, sz * 9.2 * out + fwd + 0.6), (2.4, 1.2, 2.6), SKIN_DARK)
    # Head on a wrinkled neck.
    hz = 13.0 + 4.6 * out
    c.capsule((0.0, y + 1.0, 9.0), (0.0, y + 2.6 * out, hz - 2.0), 2.6, 2.2, SKIN_DARK)
    c.ellipsoid((0.0, y + 3.2 * out, hz), (2.9, 2.6, 3.6), SKIN)
    for sx in (-1.0, 1.0):
        c.put(sx * 2.6, y + 3.8 * out, hz + 1.0, (0.10, 0.10, 0.10))
        c.put(sx * 2.6, y + 3.8 * out + 1, hz + 1.0, (0.96, 0.92, 0.66))
    # The shell, with a rim, and moss on all that looks up.
    s = c.sdf()
    s.ellipsoid((0.0, y + 1.0, -1.0), (11.6, 9.4, 13.6))
    s.round_box((0.0, y - 7.4, -1.0), (16.0, 8.0, 18.0), op="sub")
    m = c.fill_sdf(s, SHELL)
    a = np.arctan2(c.gx, c.gz + 1.0)
    c.paint_mask(m & (np.abs(np.sin(a * 4.0)) < 0.16), SHELL_DARK)
    c.paint_mask(m & (c.gy < y + 2.4), SHELL_DARK)
    c.paint_mask(m & (c.gy > y + 5.8 + 1.4 * np.sin(a * 5.0)), MOSS)
    c.paint_mask(m & (c.gy > y + 8.2 + 0.9 * np.sin(a * 7.0)), MOSS_LIGHT)
    top = y + 10.0
    # The garden: a small bent tree, a red cap, blue flowers, berries.
    c.capsule((-2.0, top - 1.0, -3.0), (-3.6, top + 6.0, -4.4), 1.1, 0.8, (0.42, 0.28, 0.18))
    c.ellipsoid((-3.8, top + 8.0, -4.4), (4.2, 3.0, 4.0), MOSS)
    c.ellipsoid((-4.6, top + 9.4, -4.0), (2.6, 1.8, 2.6), MOSS_LIGHT)
    if not bare:
        for p in ((-1.4, 7.6, -2.0), (-6.6, 8.2, -3.4), (-3.4, 6.4, -8.0), (-2.4, 10.4, -5.4)):
            c.ellipsoid((p[0], top + p[1], p[2]), (0.95, 0.95, 0.95), (0.92, 0.22, 0.26))
        c.capsule((4.0, top - 2.0, 2.0), (4.0, top + 1.6, 2.0), 0.9, 0.9, (0.94, 0.86, 0.70))
        c.ellipsoid((4.0, top + 2.4, 2.0), (2.6, 1.5, 2.6), (0.84, 0.24, 0.20))
        for fx, fz in ((1.0, 5.4), (-4.4, 4.0), (6.4, -4.0), (2.6, -7.4)):
            c.capsule((fx, top - 3.0, fz), (fx, top + 0.4, fz), 0.5, 0.5, MOSS)
            c.ellipsoid((fx, top + 0.8, fz), (1.1, 0.8, 1.1), (0.56, 0.66, 0.98))
    c.fill_interior(SHELL)
    return c


def mossback():
    tau = math.tau
    return vox.ModelDef("mossback", 16, [
        ("walk", [_mossback(phase=i * tau / 4) for i in range(4)]),
        ("hidden", [_mossback(hidden=1.0)]),
        ("bare", [_mossback(phase=i * tau / 4, bare=True) for i in range(4)]),
    ])


def build():
    return [grazer(), strider(), mossback()]
