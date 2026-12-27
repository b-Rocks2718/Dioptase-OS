"""Write the three deterministic geometry and lighting stress regions.

The fixtures deliberately bypass the builder kit. A view down the first
corridor starts at (0, -5, 1.6) looking north (90 degrees).
"""
import itertools
import math
import random
import sys
from contextlib import redirect_stdout
from pathlib import Path

import numpy as np


def solid(kind, planes, tex=0):
    """Emit supporting half-spaces and an orthogonal texture frame."""
    print("solid", kind)
    for n, d in planes:
        n = np.asarray(n, float)
        facing = -n if kind == "sub" else n
        u = np.cross([0, 0, 1] if abs(n[2]) < .95 else [0, 1, 0], facing)
        u *= 64 / np.linalg.norm(u)
        v = np.cross(u, facing)
        print("f", *n, d, tex, *u, 0, *v, 0, 0, .5)
    print("end")


def box(lo, hi, kind="sub", tex=0, angle=0):
    """A rectangular volume turned about its centre."""
    x, y = math.cos(angle), math.sin(angle)
    axes = np.array([[x, y, 0], [-y, x, 0], [0, 0, 1]])
    m = (np.array(lo) + hi) / 2
    solid(kind, [(a*s, (a*s) @ m + (hi[i]-lo[i])/2)
                 for i, a in enumerate(axes) for s in (-1, 1)], tex)


def hull(points, kind="add", tex=0):
    """Enumerate supporting triangles, including coplanar sets only once."""
    p = np.asarray(points, float)
    a, b, c = p[np.array(list(itertools.combinations(range(len(p)), 3)))].transpose(1, 0, 2)
    n = np.cross(b-a, c-a)
    n /= np.maximum(np.linalg.norm(n, axis=1)[:, None], 1e-20)
    d = (n*a).sum(axis=1)
    side = n @ p.T - d[:, None]
    valid = (side.max(axis=1) < 1e-9) & (side.min(axis=1) < -1e-9)
    opposite = (side.min(axis=1) > -1e-9) & (side.max(axis=1) > 1e-9)
    planes = {}
    for i in np.flatnonzero(valid | opposite):
        s = 1 if valid[i] else -1
        planes[tuple(np.round(n[i]*s, 9))] = (n[i]*s, d[i]*s)
    solid(kind, planes.values(), tex)


def rooms():
    """Two doors, an inclined floor, steps, pool and separate ornaments."""
    box((-6, -7, 0), (6, 5, 6))
    box((-2, 5, 0), (2, 11, 4))
    box((-7, 11, 0), (7, 24, 8), tex=1)
    for y, door in [(5, 0), (11, -1)]:
        print(f"portal gate{y} {door} 4 -2 {y} 0 2 {y} 0 2 {y} 4 -2 {y} 4")
    print("piece shutter 0 5 0 moves")
    box((-2, 4.9, 0), (2, 5.1, 4), "add", 2)
    print("end")
    for x, y in itertools.product((-3, 3), (-3, 2)):
        print("piece -", x, y, 0)
        hull([(x+.51*math.cos(t), y+.51*math.sin(t), z)
              for t in np.arange(8)*math.pi/4 for z in (0, 6)], tex=1)
        print("end")
    for i in range(9):
        print("piece - 0 4.8 2")
        hull([(r*math.cos(t), y, 2+r*math.sin(t))
              for t in (i*math.pi/9, (i+1)*math.pi/9)
              for r in (2.03, 2.46) for y in (4.6, 5)], tex=1)
        print("end")
    for i in range(6):
        box((-7, 14+i*.5, 0), (-3, 14.5+i*.5, .25*(i+1)), "add", 2)
    box((-7, 17, 0), (-3, 24, 1.5), "add", 2)
    hull([(x, y, z) for x in (3, 7) for y, z in ((14, 0), (24, 0), (24, 2))])
    box((-2, 15, -2), (2, 21, 0), "water", 3)
    print("nav 0 -5 0")
    print("light ember -2 0 2 1.6 .7 .3 9 1")
    print("light ice 3 -2 4 .35 .85 1.5 9 own")
    print("light - 0 8 3 .7 1.3 .9 7 0")
    print("light - 0 16 4 1.4 1 .6 13 0")
    print("light - 0 21 1 .2 .6 1.6 10 2")


def caves():
    """Overlapping irregular pockets around a bridge and deep shaft."""
    rng = np.random.default_rng(713)
    for i in range(40):
        p = rng.normal(size=(14, 3))
        p /= np.linalg.norm(p, axis=1)[:, None]
        hull(p*[6, 7, 5] + [7*math.sin(i*.25), i-20, 1], "sub")
    box((-9, -3, -30), (9, 3, 6), tex=1)
    for _ in range(16):
        hull(rng.normal(size=(10, 3)) + rng.uniform([-5, -16, -3], [5, 16, -1]), tex=1)
    box((-1.5, -8, -.4), (1.5, 8, 0), "add", 2)
    print("nav 0 0 0")
    for i in range(0, 40, 4):
        print("light -", 7*math.sin(i*.25), i-20, 1, "1 .72 .38 10 0")
    print("light - 0 0 -6 .2 .7 1.5 16 0")


def stress():
    """Coincidences, one-unit separations, nested solids and random turns."""
    box((-26, -26, 0), (26, 26, 10))
    box((-26, 26, 0), (-20, 29, 4))
    box((-21, 26, 0), (-20, 27, 3), "add")
    box((-21+1/256, 26, 0), (-20, 26.75, 2), "sub")
    box((-25, 27, 0), (-23, 28, 4), "add")
    box((-24.5, 27.25, .5), (-24, 27.75, 2), "sub")
    rng = random.Random(3)
    for _ in range(300):
        x, y = rng.uniform(-23, 23), rng.uniform(-23, 23)
        box((x, y, 0), (x+rng.uniform(.3, 3), y+1, rng.uniform(1, 6)),
            "add", 1, rng.random()*math.pi)
    print("nav -25 -25 0")


for letter, make in zip("abc", (rooms, caves, stress)):
    with (Path(sys.argv[1]) / f"test_{letter}.txt").open("w") as out, redirect_stdout(out):
        print("region test_"+letter)
        print("tex rock_brown .46 .36 .32")
        print("tex brick_old .56 .34 .27")
        print("tex timber .60 .39 .25")
        print("tex water .14 .4 .55")
        print("ambient .105 .11 .16")
        make()
