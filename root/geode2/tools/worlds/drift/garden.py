"""Region 2 (the High Garden): high blossom islands (y 75..105) clear above the
whale's corridor, floating air stairs, a spring-fed pool spilling into nothing,
an orchard with a sealed ceiling shaft, wind streams, the fan workshop with its
block-mural diagram, and the second sun on a 9x3x7 rock grown by a 2-thick neck.
"""
import numpy as np
import worldkit as k
from .geo import (floating_rock, blossom_tree, pennant_pole, flag_string,
                  bone_arch, sun_ring, sun_cluster)

B = k.brick


def _entrance_and_stairs(w):
    """Lamp 4 blossom entrance (R2-A) linked from Region 1's north steps, and
    the floating air stairs climbing north-west to the Spilling Pool.
    """
    # Small linking step between R1-N2 (z=97, y=76) and R2-A (z=90, y=77),
    # framed with contrasting palewood kerbs, corner posts, and hanging rubble.
    floating_rock(w, (84, 93), top_y=76, rx=3, rz=2, depth=4,
                  spires=1, grass=False, float_veins=True, seed=20, min_y=72)
    B(w, (80, 72, 95), (88, 80, 96), "air")
    B(w, (80, 72, 91), (88, 80, 91), "air")
    B(w, (82, 76, 92), (86, 76, 94), "old_slab")
    B(w, (82, 76, 92), (86, 76, 92), "palewood")
    B(w, (82, 76, 94), (86, 76, 94), "palewood")
    B(w, (81, 77, 92), (87, 80, 94), "air")
    for px, pz, top_b in ((82, 94, "cloth_white"), (86, 94, "lantern"),
                          (82, 92, "lantern"), (86, 92, "cloth_orange")):
        B(w, (px, 76, pz), (px, 76, pz), "old_slab")
        B(w, (px, 77, pz), (px, 77, pz), "palewood")
        B(w, (px, 78, pz), (px, 78, pz), top_b)
    B(w, (82, 73, 95), (82, 73, 95), "cloudstone")
    B(w, (86, 74, 96), (86, 74, 96), "basalt")
    # Treads, as on the rocks before it: one walks over the block that is left open at z=96, and
    # the last one leads right to the foot of the step up to the garden.
    for z in (95, 91):
        B(w, (82, 76, z), (86, 76, z), "palewood")
        for px in (82, 86):
            B(w, (px, 77, z), (px, 77, z), "ropework")

    # R2-A: Blossom Gate island at y 77 (min_y 72 keeps whale corridor clear).
    floating_rock(w, (84, 83), top_y=77, rx=9, rz=7, depth=6,
                  spires=2, grass=True, float_veins=True, seed=21, min_y=72)
    B(w, (81, 77, 81), (87, 77, 90), "old_slab")
    B(w, (81, 77, 90), (87, 77, 90), "palewood")
    B(w, (76, 77, 78), (83, 77, 83), "old_slab")
    B(w, (76, 78, 78), (88, 83, 90), "air")
    B(w, (82, 78, 90), (82, 78, 90), "palewood")
    B(w, (82, 79, 90), (82, 79, 90), "lantern")
    B(w, (86, 78, 90), (86, 79, 90), "palewood")
    B(w, (87, 79, 90), (87, 79, 90), "cloth_yellow")
    blossom_tree(w, (89, 78, 80), height=7, lean=(2, 0), kite="cloth_white")
    blossom_tree(w, (78, 78, 86), height=6, lean=(2, -1))
    pennant_pole(w, (82, 78, 89), height=5, color="cloth_orange", length=2)

    # Floating air stairs climbing north-west from R2-A (76, 77, 79) to R2-B (69, 82, 72),
    # with palewood tread lips and warm lantern posts at both ends so they separate from the ceiling.
    treads = [
        (75, 77, 78), (74, 78, 77), (73, 79, 75),
        (72, 80, 74), (71, 81, 72), (70, 82, 71),
    ]
    for i, (tx, ty, tz) in enumerate(treads):
        B(w, (tx - 1, ty, tz - 1), (tx + 1, ty, tz + 1), "old_slab")
        B(w, (tx - 1, ty, tz + 1), (tx + 1, ty, tz + 1), "palewood")
        B(w, (tx - 1, ty + 1, tz - 1), (tx + 1, ty + 4, tz + 1), "air")
        if i % 2 == 0:
            B(w, (tx, ty - 1, tz), (tx, ty - 1, tz), "float")
    for lx, ly, lz in ((77, 78, 80), (69, 83, 72)):
        B(w, (lx, ly, lz), (lx, ly, lz), "palewood")
        B(w, (lx, ly + 1, lz), (lx, ly + 1, lz), "lantern")


def _spilling_pool(w):
    """R2-B: high spring-fed terrace (y 82) with a stone basin spilling over the
    cliff edge as a curtain of falling water into the floorless abyss.
    """
    floating_rock(w, (59, 63), top_y=82, rx=10, rz=10, depth=9,
                  spires=3, grass=True, float_veins=True, seed=22, min_y=72)
    # Clear pool court, landing pad, and fill concave rim notches cleanly.
    B(w, (52, 83, 53), (71, 92, 72), "air")
    B(w, (63, 82, 66), (71, 82, 72), "old_slab")
    B(w, (60, 82, 53), (68, 82, 56), "old_slab")

    # Recessed stone basin (water at y=81, enclosed by solid floor y=80 and rim y=82).
    B(w, (52, 80, 57), (63, 82, 68), "cloudstone")
    B(w, (52, 82, 57), (63, 82, 68), "old_slab")
    B(w, (53, 81, 58), (62, 82, 67), "air")
    B(w, (53, 81, 58), (62, 81, 67), "water")
    # One submerged stone step at y=81 on each side so taking the spring never traps the player.
    B(w, (57, 81, 58), (58, 81, 58), "old_slab")
    B(w, (57, 81, 67), (58, 81, 67), "old_slab")
    B(w, (62, 81, 62), (62, 81, 63), "old_slab")
    B(w, (53, 81, 59), (53, 81, 60), "old_slab")
    # Living spring at the north-east corner of the pool.
    B(w, (62, 82, 59), (62, 82, 59), "spring")

    # Spillway notch at the west rim (x=51..52, z=62..64): water meets fall,
    # and the fall curtain plunges straight down into nothing (y=81..1).
    B(w, (52, 81, 62), (52, 81, 64), "fall")
    B(w, (52, 82, 62), (52, 82, 64), "air")
    B(w, (49, 72, 61), (51, 83, 65), "air")
    B(w, (51, 1, 62), (51, 81, 64), "fall")
    # Hidden dry alcove tucked behind the waterfall curtain (for Mote 4).
    # Keep the entire pool bank at z=67..68 solid at y=81 so no water touches air.
    B(w, (52, 76, 61), (55, 76, 67), "old_slab")
    B(w, (52, 77, 61), (55, 79, 67), "air")
    B(w, (55, 77, 68), (55, 80, 68), "air")
    B(w, (55, 77, 69), (55, 82, 69), "air")
    B(w, (55, 77, 70), (55, 82, 70), "ropework")
    B(w, (54, 82, 68), (56, 82, 70), "palewood")
    B(w, (55, 82, 69), (55, 82, 69), "air")
    B(w, (54, 83, 70), (54, 83, 70), "palewood")
    B(w, (56, 83, 70), (56, 83, 70), "palewood")
    B(w, (56, 84, 70), (56, 84, 70), "lantern")

    # Bone arch soaring diagonally over the spilling pool, with a quiet rim lantern.
    bone_arch(w, (54, 82, 56), (66, 82, 69), rise=11, radius=1.3)
    B(w, (54, 83, 56), (54, 83, 56), "lantern")
    blossom_tree(w, (63, 83, 56), height=7, lean=(2, 0))
    # East wind-launch markers pointing toward the Orchard across the sky gap,
    # joined cleanly to the north-east stepping-stone apron with no rim notch.
    B(w, (66, 82, 54), (69, 82, 62), "old_slab")
    B(w, (66, 83, 54), (69, 86, 62), "air")
    pennant_pole(w, (68, 83, 58), height=6, color="cloth_yellow", length=3, dx=1, dz=0)
    pennant_pole(w, (68, 83, 63), height=6, color="cloth_white", length=3, dx=1, dz=0)

    # Stepping-stone arc along the north edge so players can cross both ways on foot.
    # Heights alternate (82 -> 81 -> 82 -> 81 -> 82) with palewood kerbs, four-post
    # corner frames (lanterns & rags), and broken hanging stones below each gap.
    arc = [
        (71, 52, 82, 23, "cloth_white", "cloth_yellow"),   # connects cleanly to pool apron (65..68)
        (78, 50, 81, 24, "cloth_blue", "cloth_orange"),    # gap 74..75
        (85, 50, 82, 25, "cloth_yellow", "cloth_white"),   # gap 81..82
        (91, 52, 81, 26, "cloth_orange", "cloth_blue"),    # gap 88..89, Orchard at 94 (y=82)
    ]
    for sx, sz, sy, seed, c_w, c_e in arc:
        floating_rock(w, (sx, sz), top_y=sy, rx=3, rz=3, depth=5,
                      spires=1, grass=True, float_veins=True, seed=seed, min_y=74)
    # Trim natural rock flanks outside the framed stepping-stone lanes and carve clean air gaps.
    B(w, (69, 74, 46), (73, 88, 49), "air")
    B(w, (76, 74, 53), (80, 88, 56), "air")
    for gx0, gx1 in ((74, 75), (81, 82), (88, 88)):
        B(w, (gx0, 74, 46), (gx1, 88, 56), "air")
    B(w, (93, 74, 48), (93, 88, 56), "air")
    # Pool north-east approach apron joining smoothly into stone 1 (x=65..73, y=82).
    B(w, (65, 82, 51), (73, 82, 54), "old_slab")
    B(w, (65, 83, 51), (73, 87, 54), "air")
    for sx, sz, sy, seed, c_w, c_e in arc:
        x0, x1 = sx - 2, sx + 2
        if sx == 91:
            x0, x1 = 89, 92
        B(w, (x0, sy - 2, sz - 1), (x1, sy - 1, sz + 1), "cloudstone")
        B(w, (x0, sy, sz - 1), (x1, sy, sz + 1), "old_slab")
        B(w, (x0, sy, sz - 1), (x0, sy, sz + 1), "palewood")
        B(w, (x1, sy, sz - 1), (x1, sy, sz + 1), "palewood")
        B(w, (x0, sy + 1, sz - 2), (x1, sy + 5, sz + 2), "air")
        # West & east corner posts framing both gaps of every stone.
        if sx != 71:
            B(w, (x0, sy, sz - 2), (x0, sy, sz - 2), "old_slab")
            B(w, (x0, sy, sz + 2), (x0, sy, sz + 2), "old_slab")
            B(w, (x0, sy + 1, sz - 2), (x0, sy + 1, sz - 2), "palewood")
            B(w, (x0, sy + 2, sz - 2), (x0, sy + 2, sz - 2), "lantern")
            B(w, (x0, sy + 1, sz + 2), (x0, sy + 2, sz + 2), "palewood")
            B(w, (x0, sy + 3, sz + 2), (x0, sy + 3, sz + 2), c_w)
        B(w, (x1, sy, sz - 2), (x1, sy, sz - 2), "old_slab")
        B(w, (x1, sy, sz + 2), (x1, sy, sz + 2), "old_slab")
        B(w, (x1, sy + 1, sz - 2), (x1, sy + 2, sz - 2), "palewood")
        B(w, (x1, sy + 3, sz - 2), (x1, sy + 3, sz - 2), c_e)
        B(w, (x1, sy + 1, sz + 2), (x1, sy + 1, sz + 2), "palewood")
        B(w, (x1, sy + 2, sz + 2), (x1, sy + 2, sz + 2), "lantern")
    # Hanging broken stone pieces below the three arc gaps for depth.
    for hx, hy, hz in ((74, 79, 50), (75, 78, 52), (81, 79, 49), (82, 78, 51), (88, 79, 51), (93, 79, 52)):
        B(w, (hx, hy, hz), (hx, hy, hz), "basalt" if hx % 2 else "cloudstone")


def _orchard_and_seal(w):
    """R2-C: Blossom Orchard (y 82..85, Lamp 5), upward wind perch, and the
    floating stair climbing to the old_seal hatch in the High Garden ceiling.
    """
    floating_rock(w, (109, 52), top_y=82, rx=15, rz=12, depth=9,
                  terraces=[(0, -8, 11, 5, 3)], spires=3, grass=True,
                  float_veins=True, seed=28, min_y=72)
    B(w, (95, 83, 46), (123, 91, 62), "air")
    # Clean stairs from the main orchard (y 82) up to the north terrace (y 85),
    # with warm lanterns at foot and top.
    for step in range(3):
        B(w, (108, 83 + step, 49 - step), (113, 83 + step, 49 - step), "old_slab")
        B(w, (108, 84 + step, 49 - step), (113, 88 + step, 49 - step), "air")
    B(w, (104, 85, 41), (116, 85, 46), "old_slab")
    B(w, (104, 86, 41), (116, 92, 46), "air")
    for lx, ly, lz in ((107, 83, 50), (114, 86, 46)):
        B(w, (lx, ly, lz), (lx, ly, lz), "palewood")
        B(w, (lx, ly + 1, lz), (lx, ly + 1, lz), "lantern")
    # East & west path aprons with palewood kerbs and framing corner posts.
    B(w, (94, 82, 50), (98, 82, 62), "old_slab")
    B(w, (94, 82, 50), (94, 82, 55), "palewood")
    B(w, (94, 83, 50), (94, 83, 50), "palewood")
    B(w, (94, 84, 50), (94, 84, 50), "lantern")
    B(w, (94, 83, 55), (94, 84, 55), "palewood")
    B(w, (94, 85, 55), (94, 85, 55), "cloth_white")
    B(w, (120, 82, 52), (124, 82, 57), "old_slab")
    B(w, (124, 82, 52), (124, 82, 57), "palewood")
    B(w, (124, 83, 52), (124, 84, 52), "palewood")
    B(w, (124, 85, 52), (124, 85, 52), "cloth_yellow")
    B(w, (124, 83, 57), (124, 83, 57), "palewood")
    B(w, (124, 84, 57), (124, 84, 57), "lantern")

    # Five wind-bent blossom trees in the orchard with stone curbs and kite strings.
    for i, (tx, ty, tz, h) in enumerate((
        (100, 83, 56, 7), (105, 83, 49, 8), (114, 83, 57, 7),
        (119, 83, 50, 6), (103, 86, 43, 6),
    )):
        B(w, (tx - 1, ty - 1, tz - 1), (tx + 1, ty - 1, tz + 1), "old_slab")
        blossom_tree(w, (tx, ty, tz), height=h, lean=(2, 0),
                     kite="cloth_red" if i == 1 else ("cloth_blue" if i == 2 else None))
    flag_string(w, (100, 88, 56), (114, 88, 57), sag=2)
    for fx, fz in ((102, 53), (109, 54), (112, 58), (116, 54), (107, 58)):
        w.mark("prop", fx + 0.5, 83, fz + 0.5, model="wind_flower")

    # High wind-perch rock above the orchard's east side (reached via upward wind).
    floating_rock(w, (120, 44), top_y=95, rx=4, rz=4, depth=5,
                  spires=1, grass=True, float_veins=True, seed=29, min_y=89)
    B(w, (119, 95, 43), (121, 95, 45), "old_slab")
    pennant_pole(w, (118, 86, 45), height=6, color="cloth_white", length=2, dx=0, dz=-1)

    # Floating air stair from north terrace (111, 85, 41) up to ceiling altar (111, 95, 31).
    for i in range(1, 11):
        sy = 85 + i
        sz = 41 - i
        B(w, (110, sy, sz), (112, sy, sz), "palewood" if i % 2 == 1 else "old_slab")
        B(w, (110, sy + 1, sz), (112, sy + 4, sz), "air")
        if i % 3 == 0:
            B(w, (111, sy - 1, sz), (111, sy - 1, sz), "float")
    B(w, (109, 95, 28), (113, 95, 31), "old_slab")
    B(w, (109, 96, 28), (113, 100, 31), "air")
    for lx, ly, lz in ((113, 86, 41), (113, 96, 30)):
        B(w, (lx, ly, lz), (lx, ly, lz), "palewood")
        B(w, (lx, ly + 1, lz), (lx, ly + 1, lz), "lantern")
    # Step plinth right under the ceiling seal so a player reaches y=101 easily.
    B(w, (110, 96, 29), (112, 96, 30), "old_carved")

    # Recessed circular hatch in the High Garden ceiling closed by old_seal -> obsidian.
    B(w, (109, 100, 28), (113, 105, 32), "cloudstone")
    B(w, (110, 102, 29), (112, 106, 31), "air")
    B(w, (110, 101, 29), (112, 101, 31), "old_seal")
    for dx_s, dz_s in ((-2, 0), (2, 0), (0, -2), (0, 2)):
        B(w, (111 + dx_s, 101, 30 + dz_s), (111 + dx_s, 101, 30 + dz_s), "old_carved")
    B(w, (111, 102, 29), (111, 105, 29), "ropework")


def _workshop_and_sun2(w):
    """R2-D: the fan Workshop (3 fans, wall diagram of slab + fan + arrow),
    Lamp 6, rich float veins, Sun 2 on an exact 9x3x7 rock joined by a 2-thick
    neck, and Sun 2's ring 26 above and 13 to the east.
    """
    # Stepping stone from Orchard (x=124, y=82) to Workshop terrace (x=134, y=80),
    # with clean 2-block air gaps, palewood kerbs, four corner posts, and hanging stone below.
    floating_rock(w, (129, 55), top_y=81, rx=3, rz=3, depth=5,
                  spires=1, grass=False, float_veins=True, seed=30, min_y=74)
    B(w, (125, 74, 50), (126, 87, 60), "air")
    B(w, (132, 74, 50), (133, 87, 60), "air")
    B(w, (127, 81, 53), (131, 81, 57), "old_slab")
    B(w, (127, 81, 53), (127, 81, 57), "palewood")
    B(w, (131, 81, 53), (131, 81, 57), "palewood")
    B(w, (127, 82, 53), (131, 86, 57), "air")
    for px, pz, top_b in ((127, 53, "lantern"), (127, 57, "cloth_white"),
                          (131, 53, "cloth_orange"), (131, 57, "lantern")):
        B(w, (px, 82, pz), (px, 82, pz), "palewood")
        B(w, (px, 83, pz), (px, 83, pz), top_b)
    for hx, hy, hz in ((125, 79, 54), (126, 78, 56), (132, 78, 54), (133, 79, 56)):
        B(w, (hx, hy, hz), (hx, hy, hz), "cloudstone" if hx % 2 else "basalt")

    # R2-D main island: Workshop terrace y 77, west landing step y 80 -> 77.
    floating_rock(w, (149, 57), top_y=77, rx=15, rz=12, depth=5,
                  spires=2, grass=True, float_veins=True, seed=31, min_y=72)
    # Trim south cliff cleanly at z=69 so Sun 2's 2-block neck stands out sharply.
    B(w, (132, 70, 70), (166, 86, 82), "air")
    # West entry stair descending from y=80 (x=134) down to y=77 (x=137), kerbed & lit at both ends.
    for s in range(4):
        B(w, (134 + s, 77, 53), (134 + s, 80 - s, 57), "old_slab")
        B(w, (134 + s, 81 - s, 53), (134 + s, 85, 57), "air")
    B(w, (134, 80, 53), (134, 80, 57), "palewood")
    for lx, ly, lz in ((134, 81, 53), (138, 78, 57)):
        B(w, (lx, ly, lz), (lx, ly, lz), "palewood")
        B(w, (lx, ly + 1, lz), (lx, ly + 1, lz), "lantern")
    B(w, (134, 81, 57), (134, 82, 57), "palewood")
    B(w, (134, 83, 57), (134, 83, 57), "cloth_blue")
    B(w, (138, 77, 48), (156, 77, 69), "old_slab")
    B(w, (138, 78, 48), (158, 86, 69), "air")
    # Guard rail & rim lanterns along the south cliff facing Sun 2 (leaving the 2-wide neck 147..148 open).
    B(w, (142, 77, 69), (152, 77, 69), "palewood")
    B(w, (143, 78, 69), (145, 78, 69), "ropework")
    B(w, (150, 78, 69), (151, 78, 69), "ropework")
    for lx in (146, 149):
        B(w, (lx, 78, 69), (lx, 78, 69), "palewood")
    for lx in (142, 152):
        B(w, (lx, 78, 69), (lx, 78, 69), "palewood")
        B(w, (lx, 79, 69), (lx, 79, 69), "lantern")

    # The Workshop Pavilion (x=140..153, z=48..59, open south front).
    B(w, (140, 77, 48), (153, 77, 59), "old_tile")
    # North wall (holds the block diagram) and west wall.
    B(w, (140, 78, 48), (153, 84, 48), "old_plaster")
    B(w, (140, 78, 49), (140, 83, 58), "old_plaster")
    B(w, (140, 80, 52), (140, 81, 55), "old_window")
    # Timber frame posts and airy pitched sailcloth awning roof.
    for x in (140, 146, 153):
        for z in (48, 59):
            B(w, (x, 78, z), (x, 84, z), "beam")
    for z in range(48, 60):
        rh = 85 - (z - 48) // 4
        B(w, (139, rh, z), (154, rh, z), "beam" if z in (48, 54, 59) else "sailcloth")
    # Workbench along the west wall with THREE fans ready to take, plus crates.
    B(w, (141, 78, 50), (142, 78, 57), "planks")
    for fz in (51, 53, 55):
        B(w, (142, 79, fz), (142, 79, fz), "fan")
    B(w, (151, 78, 50), (152, 79, 51), "crate")
    B(w, (152, 78, 53), (152, 78, 55), "float")

    # Block-mural drawing on the north wall (z=48, inlaid in dark basalt frame):
    # [fan] [cloudstone][float][cloudstone]   --->   (arrow pointing east)
    B(w, (142, 79, 48), (152, 83, 48), "basalt")
    B(w, (143, 81, 48), (143, 81, 48), "fan")
    B(w, (144, 81, 48), (146, 81, 48), "cloudstone")
    B(w, (145, 81, 48), (145, 81, 48), "float")
    # Bright yellow chevron arrow pointing right (+x / east).
    B(w, (147, 81, 48), (151, 81, 48), "cloth_yellow")
    B(w, (150, 82, 48), (150, 82, 48), "cloth_yellow")
    B(w, (150, 80, 48), (150, 80, 48), "cloth_yellow")
    B(w, (149, 83, 48), (149, 83, 48), "cloth_yellow")
    B(w, (149, 79, 48), (149, 79, 48), "cloth_yellow")

    # Exposed float veins in the eastern rocky bluff (40+ blocks ready to mine within
    # 12 blocks of Sun 2 with no gaps, exposed on west, south, and east faces so ships
    # arriving from the east see the float supply in the same frame as Sun 2's cradles).
    B(w, (156, 77, 52), (162, 81, 66), "cloudstone")
    B(w, (157, 81, 53), (161, 81, 65), "windgrass")
    for fx, fy, fz in (
        # West & south terrace faces (12 blocks from Sun 2 across the neck, zero falls)
        (156, 78, 54), (156, 78, 55), (156, 79, 55), (156, 79, 56), (156, 80, 56),
        (156, 78, 58), (156, 78, 59), (156, 79, 59), (156, 79, 60), (156, 80, 60),
        (156, 78, 62), (156, 79, 62), (157, 78, 54), (157, 79, 55), (157, 79, 56),
        (157, 78, 58), (157, 79, 59), (157, 79, 60), (157, 78, 62), (157, 79, 62),
        (158, 78, 55), (158, 79, 56), (158, 78, 59), (158, 79, 60), (158, 78, 62),
        (155, 78, 65), (156, 78, 65), (157, 78, 65), (155, 78, 66), (156, 78, 66),
        # Prominent south-east and east cliff veins visible directly from east-approaching ships
        (157, 78, 66), (158, 78, 66), (158, 79, 66), (159, 78, 66), (159, 79, 66),
        (160, 78, 66), (160, 79, 66), (160, 80, 66), (161, 78, 66), (161, 79, 65),
        (162, 78, 64), (162, 79, 63), (162, 78, 62), (162, 79, 61), (162, 78, 59),
    ):
        B(w, (fx, fy, fz), (fx, fy, fz), "float")
    B(w, (154, 78, 68), (154, 78, 68), "palewood")
    B(w, (154, 79, 68), (154, 79, 68), "lantern")
    blossom_tree(w, (159, 82, 57), height=6, lean=(2, 0))

    # --- SUN 2 PUZZLE ---
    # 2-block-thick neck connecting R2-D (z=69) to the Sun 2 rock (z=72):
    # cracks visibly once 6 floats are added and drops in one stroke.
    B(w, (147, 76, 70), (148, 77, 71), "cloudstone")
    # 9 x 3 x 7 rock (x=143..151, y=75..77, z=72..78, 2 underside corners trimmed -> 187 blocks):
    B(w, (143, 75, 72), (151, 77, 78), "cloudstone")
    B(w, (143, 75, 72), (143, 75, 72), "air")
    B(w, (151, 75, 78), (151, 75, 78), "air")
    B(w, (144, 77, 73), (150, 77, 77), "old_slab")
    B(w, (143, 77, 72), (151, 77, 72), "palewood")
    # 17 underside floats + 6 full rim cradles = 23 starter floats (246 total blocks -> lift -39;
    # opening the 38-block crystal shell still leaves lift -1, while adding 6 floats yields +9/+47).
    for fx, fz in (
        (145, 72), (147, 72), (149, 72), (151, 72),
        (143, 74), (145, 74), (149, 74), (151, 74),
        (143, 75), (147, 75), (151, 75),
        (143, 76), (145, 76), (149, 76), (151, 76),
        (145, 78), (149, 78),
    ):
        B(w, (fx, 75, fz), (fx, 75, fz), "float")

    # Pre-mounted east-pushing fan on the west rim (143, 78, 75) backed by palewood mount (144, 78, 75).
    B(w, (144, 78, 75), (144, 78, 75), "palewood")
    B(w, (143, 78, 75), (143, 78, 75), "fan")

    # Rim cradles at y=78 framed by 11 pale bone clasps: 6 full violet floats beside 6 empty
    # old_carved sockets (E: 151,75 & 151,77; S: 148,78; N: 150,72 & 145,72; W: 143,74) visible
    # from both east ship approach and north workshop/garden approach, all reachable on flat stone.
    for cx, cz in (
        (151, 72), (151, 74), (151, 76), (151, 78),
        (149, 78), (147, 78), (145, 78), (143, 78),
        (149, 72), (146, 72), (144, 72),
    ):
        B(w, (cx, 78, cz), (cx, 78, cz), "bone")
    for fx, fz in (
        (151, 73), (150, 78), (146, 78),
        (144, 78), (143, 73), (143, 77),
    ):
        B(w, (fx, 77, fz), (fx, 77, fz), "old_carved")
        B(w, (fx, 78, fz), (fx, 78, fz), "float")
    for ex, ez in (
        (151, 75), (151, 77), (148, 78),
        (150, 72), (145, 72), (143, 74),
    ):
        B(w, (ex, 77, ez), (ex, 77, ez), "old_carved")

    # Sun 2 cluster (5x4x5) centred at (147, 78, 75), mark at y=79.
    sun_cluster(w, (147, 78, 75), region=2, mark=True)
    # The star stands on a foot that no pick here goes through: when its shell has burst it still
    # belongs to the rock and flies away with it.
    B(w, (147, 78, 75), (147, 78, 75), "old_seal")

    # Sun 2's setting ring: 26 above and 13 east -> (160, 105, 75).
    # Framed by a softly lit crown of broken white crystal matching Sun 2's shell,
    # with the 5x4x5 star-cluster shape left wide open in the middle and nothing
    # dark hanging before it so standing beside Sun 2 shows at once where it fell from.
    rx, ry, rz = 160, 105, 75
    w.fill(k.cone((rx, 117, rz), (rx, ry + 1, rz), 7.5, 5.6), "cloudstone")
    sun_ring(w, (rx, ry, rz), 2)
    # Clear the 5x4x5 central socket hollow cleanly so the open star-cluster silhouette reads.
    B(w, (rx - 2, ry - 1, rz - 2), (rx + 2, ry + 4, rz + 2), "air")
    # Broken white crystal prongs ringing the outer rim (r ~ 4.4..5.2) around the open middle.
    # Keep y=104 open inside |dx|<=4, |dz|<=3 so Sun 2's 9x3x7 rock rises all the way into the socket.
    for i in range(12):
        ang = i * np.pi / 6.0
        cx_p = rx + round(4.6 * np.cos(ang))
        cz_p = rz + round(4.6 * np.sin(ang))
        if w.type[cx_p, cz_p, ry] != k.block("old_carved"):
            B(w, (cx_p, ry, cz_p), (cx_p, ry + 1, cz_p), "crystal_white")
        else:
            B(w, (cx_p, ry + 1, cz_p), (cx_p, ry + 2, cz_p), "crystal_white")
        if i % 2 == 0 and (abs(cx_p - rx) > 4 or abs(cz_p - rz) > 3):
            B(w, (cx_p, ry - 1, cz_p), (cx_p, ry - 1, cz_p), "crystal_white")
    # Inner crystal-white ring fragments at y=105 around the 5x4x5 open star hollow.
    for dx_i, dz_i in ((3, 0), (-3, 0), (0, 3), (0, -3), (3, 1), (-3, -1), (1, 3), (-1, -3)):
        B(w, (rx + dx_i, ry, rz + dz_i), (rx + dx_i, ry, rz + dz_i), "crystal_white")
    # Softly illuminate the crystal collar from behind/around its rim so it glows against the dark ceiling.
    for dx_l, dz_l in ((5, 0), (-5, 0), (0, 5), (0, -5)):
        B(w, (rx + dx_l, ry + 1, rz + dz_l), (rx + dx_l, ry + 1, rz + dz_l), "lantern")
    for dx_g, dz_g in ((4, 4), (-4, 4), (4, -4), (-4, -4)):
        B(w, (rx + dx_g, ry + 1, rz + dz_g), (rx + dx_g, ry + 1, rz + dz_g), "crystal_white")
        B(w, (rx + dx_g, ry + 2, rz + dz_g), (rx + dx_g, ry + 2, rz + dz_g), "lantern")
    # Unadorned pale bone backstop rib on the far east rim (x=165, y=79..106)
    # catches a fan-driven Sun 2 cleanly at x=160 and guides it straight up into the ring.
    B(w, (rx + 5, 79, rz - 2), (rx + 5, ry + 1, rz + 2), "bone")


def build(w):
    """Build Region 2 (the High Garden) above the northern sky."""
    _entrance_and_stairs(w)
    _spilling_pool(w)
    _orchard_and_seal(w)
    _workshop_and_sun2(w)
