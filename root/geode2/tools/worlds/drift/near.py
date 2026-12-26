"""Region 1 (the Near Rocks): Arrival chimney, broken rope bridge spanning high
over the whale's corridor, stepping rocks, the tethered lift lesson, the first
sun tied beneath its bone arch, and the Meadow of wind flowers.
"""
import numpy as np
import worldkit as k
from .geo import (floating_rock, blossom_tree, pennant_pole, flag_string,
                  bone_arch, sun_ring, sun_cluster)

B = k.brick


def _arrival(w):
    """West rim arrival ledge (y 73) outside the whale's orbit, with the entry
    chimney from the island, rope railing and an under-ledge mote spur.
    """
    # Anchor buttress into the west selenite rind and carve the arrival chimney.
    floating_rock(w, (24, 120), top_y=73, rx=10, rz=9, depth=15,
                  spires=3, grass=True, float_veins=True, seed=10)
    # Keep x >= 34 below y 72 clear for the whale's orbital corridor.
    B(w, (34, 51, 108), (38, 71, 132), "air")
    w.fill(k.ellipsoid((16, 78, 120), (11, 14, 11)), "cloudstone")
    k.chimney(w, (20, 74, 120), 104, radius=3)
    k.gallery(w, [(20, 74, 120), (26, 74, 120)], width=5, height=6)

    # Paved lookout apron extending cleanly to the railing lip at x=34.
    B(w, (22, 73, 117), (34, 73, 124), "old_slab")
    B(w, (24, 74, 117), (35, 81, 124), "air")
    # Portal frame at the chimney mouth.
    for z in (118, 122):
        B(w, (24, 74, z), (24, 78, z), "old_pillar")
    B(w, (24, 79, 118), (24, 79, 122), "old_carved")
    B(w, (24, 79, 120), (24, 79, 120), "old_window")

    # Rope railing along the east lip, opening at z=121..123 for the bridge.
    for z in (116, 120, 124, 126):
        B(w, (34, 74, z), (34, 75, z), "palewood")
    B(w, (34, 74, 117), (34, 74, 119), "ropework")
    B(w, (34, 74, 125), (34, 74, 125), "ropework")
    pennant_pole(w, (33, 74, 116), height=6, color="cloth_red", length=3)
    pennant_pole(w, (33, 74, 125), height=5, color="cloth_yellow", length=2)

    # Hidden hanging crystal spur under the north lip for an observant explorer,
    # marked softly by a small post lantern beside the ladder head.
    floating_rock(w, (29, 111), top_y=65, rx=3, rz=3, depth=5,
                  spires=1, grass=False, float_veins=True, seed=11)
    B(w, (28, 65, 111), (30, 65, 113), "old_slab")
    B(w, (29, 66, 113), (29, 75, 113), "air")
    B(w, (29, 73, 114), (29, 73, 116), "old_slab")
    B(w, (29, 66, 114), (29, 73, 114), "ropework")
    B(w, (28, 74, 115), (28, 74, 115), "palewood")
    B(w, (28, 75, 115), (28, 75, 115), "lantern")


def _rope_bridge(w):
    """A high rope bridge (y 72..73) crossing clear above the whale's lane,
    with three missing boards between palewood planks and lanterns, and broken
    ones hanging beneath. Whoever walks on crosses a gap of one board; where two
    were missing the front of the far side filled the gap from eye height, looked
    like a step, and was the first death of many.
    """
    missing = {39, 45, 51}
    edges = {38, 40, 44, 46, 50, 52}
    for x in range(35, 57):
        t = (x - 35) / 21.0
        y = 73 - round(1.2 * 4 * t * (1 - t))
        # Clear headroom above bridge.
        B(w, (x, y + 1, 120), (x, y + 5, 124), "air")
        if x not in missing:
            mat = "palewood" if x in edges else "planks"
            B(w, (x, y, 121), (x, y, 123), mat)
        # Continuous side ropes, palewood gap posts, and lanterns on both sides of every gap.
        for z in (120, 124):
            B(w, (x, y + 1, z), (x, y + 1, z), "ropework")
            if x in edges:
                B(w, (x, y, z), (x, y + 1, z), "palewood")
                B(w, (x, y + 2, z), (x, y + 2, z), "lantern")
            elif x in (35, 56):
                B(w, (x, y, z), (x, y + 2, z), "palewood")
    # Broken hanging timber pieces 1..2 blocks below each gap for depth (still well above whale y<=69).
    for hx, hy, hz in (
        (39, 71, 121), (39, 70, 123),
        (45, 70, 121), (45, 71, 123),
        (51, 71, 121), (51, 70, 123),
    ):
        B(w, (hx, hy, hz), (hx, hy, hz), "planks")
    # Overhead string of flags sweeping from Arrival to the first perch.
    flag_string(w, (33, 79, 116), (59, 79, 118), sag=2)


def _stepping_rocks(w):
    """A sequence of wind-carved rocks curving south-east inside the whale's
    orbit, descending gently with four-post gap frames, contrasting kerbs,
    hanging broken rock chunks, and flank guard rails along non-crossing edges.
    """
    # R1-B: First landing rock (Kite Perch), y 73 with south terrace y 71.
    floating_rock(w, (63, 122), top_y=73, rx=7, rz=7, depth=13,
                  terraces=[(0, 6, 5, 3, -2)], spires=3, seed=12)
    # Flat paved plaza from the bridgehead past Lamp 11 straight into the lit steps down.
    B(w, (56, 73, 120), (65, 73, 125), "old_slab")
    B(w, (56, 74, 119), (66, 78, 126), "air")
    # Low parapet along the east rim overlooking Sun 1 so the open lit stair south reads as the path.
    for z in (119, 123, 126):
        B(w, (68, 74, z), (68, 74, z), "palewood")
    B(w, (68, 74, 120), (68, 74, 122), "ropework")
    B(w, (68, 74, 124), (68, 74, 125), "ropework")
    # Wide lantern-flanked steps down from y 73 to the south terrace y 71.
    B(w, (61, 72, 126), (65, 72, 127), "old_slab")
    B(w, (61, 73, 126), (65, 76, 127), "air")
    B(w, (61, 71, 128), (65, 71, 130), "old_slab")
    B(w, (61, 71, 130), (65, 71, 130), "palewood")
    B(w, (61, 72, 128), (65, 75, 130), "air")
    # Flank guard rail along the east drop of R1-B's south terrace (prevents walking off east).
    B(w, (66, 71, 127), (66, 71, 130), "old_slab")
    B(w, (66, 72, 127), (66, 72, 129), "ropework")
    for lx, ly, lz in ((61, 73, 126), (66, 73, 126), (61, 72, 130), (66, 72, 130)):
        B(w, (lx, ly, lz), (lx, ly, lz), "palewood")
        B(w, (lx, ly + 1, lz), (lx, ly + 1, lz), "lantern")
    blossom_tree(w, (66, 74, 118), height=7, lean=(2, 0), kite="cloth_red")
    pennant_pole(w, (59, 74, 118), height=6, color="cloth_white", length=3)

    # R1-C1: Stepping rock 1, y 70 north stepping down to y 68 south.
    floating_rock(w, (64, 136), top_y=70, rx=5, rz=4, depth=9,
                  spires=2, seed=13)
    B(w, (61, 68, 133), (66, 70, 135), "cloudstone")
    B(w, (61, 70, 133), (66, 70, 135), "old_slab")
    B(w, (61, 70, 133), (66, 70, 133), "palewood")
    B(w, (61, 68, 136), (66, 69, 136), "old_slab")
    B(w, (61, 67, 137), (66, 68, 139), "old_slab")
    B(w, (61, 68, 139), (66, 68, 139), "palewood")
    B(w, (61, 70, 136), (66, 75, 141), "air")
    B(w, (61, 71, 131), (66, 75, 135), "air")
    B(w, (61, 69, 137), (66, 75, 141), "air")
    # Four corner posts framing both gaps (north z=133, south z=139) + east flank rail.
    B(w, (61, 71, 133), (61, 72, 133), "palewood")
    B(w, (61, 72, 132), (61, 72, 132), "cloth_white")
    B(w, (66, 71, 133), (66, 71, 133), "palewood")
    B(w, (66, 72, 133), (66, 72, 133), "lantern")
    B(w, (66, 71, 134), (66, 71, 135), "ropework")
    B(w, (66, 70, 136), (66, 70, 136), "ropework")
    B(w, (66, 69, 137), (66, 69, 138), "ropework")
    B(w, (61, 69, 139), (61, 69, 139), "palewood")
    B(w, (61, 70, 139), (61, 70, 139), "lantern")
    B(w, (66, 69, 139), (66, 70, 139), "palewood")
    B(w, (67, 70, 139), (67, 70, 139), "cloth_orange")
    # Hanging broken stone pieces inside the R1-B -> R1-C1 gap (z=131..132) for depth.
    B(w, (62, 68, 131), (62, 68, 131), "cloudstone")
    B(w, (65, 67, 132), (65, 68, 132), "basalt")

    # R1-C2: Stepping rock 2, y 67 north stepping down to y 65 south-east.
    floating_rock(w, (69, 146), top_y=67, rx=5, rz=5, depth=10,
                  spires=2, seed=14)
    B(w, (62, 66, 141), (68, 67, 145), "cloudstone")
    B(w, (62, 67, 141), (68, 67, 145), "old_slab")
    B(w, (62, 67, 141), (67, 67, 141), "palewood")
    B(w, (68, 65, 145), (70, 66, 147), "old_slab")
    B(w, (70, 64, 147), (73, 65, 150), "old_slab")
    B(w, (73, 65, 147), (73, 65, 150), "palewood")
    B(w, (62, 68, 140), (74, 73, 151), "air")
    B(w, (68, 67, 145), (74, 72, 150), "air")
    B(w, (70, 66, 147), (74, 71, 150), "air")
    pennant_pole(w, (66, 68, 149), height=5, color="cloth_blue", length=2)
    # Four corner posts on north lip (z=141) and east crossing lip (x=73), plus north-east guard rail.
    B(w, (62, 68, 141), (62, 69, 141), "palewood")
    B(w, (61, 69, 141), (61, 69, 141), "cloth_blue")
    B(w, (67, 68, 141), (67, 68, 141), "palewood")
    B(w, (67, 69, 141), (67, 69, 141), "lantern")
    # Guard rail along the exposed north-east drop of R1-C2 (where players turn east early),
    # and a warm lantern right at the top of the descending steps beside the blue flagpole.
    B(w, (68, 68, 142), (68, 68, 144), "ropework")
    B(w, (68, 68, 145), (68, 68, 145), "palewood")
    B(w, (68, 69, 145), (68, 69, 145), "lantern")
    B(w, (69, 67, 145), (70, 67, 145), "ropework")
    B(w, (71, 66, 146), (72, 66, 146), "ropework")
    B(w, (73, 66, 146), (73, 66, 146), "palewood")
    B(w, (73, 67, 146), (73, 67, 146), "lantern")
    B(w, (73, 66, 150), (73, 67, 150), "palewood")
    B(w, (73, 67, 151), (73, 67, 151), "cloth_yellow")
    # Hanging broken stone pieces inside the R1-C1 -> R1-C2 gap (z=140).
    B(w, (63, 65, 140), (63, 65, 140), "cloudstone")
    B(w, (66, 66, 140), (66, 66, 140), "basalt")

    # R1-D: Lift staging rock (Lamp 2), west pad y 64 stepping down to court y 62.
    floating_rock(w, (83, 156), top_y=62, rx=9, rz=7, depth=13,
                  spires=3, seed=15)
    # Build clean landing terrace at west edge (x=74..77, z=148..154, y=64 -> 62).
    B(w, (74, 60, 148), (76, 64, 153), "cloudstone")
    B(w, (74, 64, 148), (76, 64, 153), "old_slab")
    B(w, (74, 64, 148), (74, 64, 153), "palewood")
    B(w, (77, 61, 149), (77, 63, 154), "old_slab")
    B(w, (78, 62, 149), (91, 62, 160), "old_slab")
    B(w, (74, 65, 148), (77, 70, 154), "air")
    B(w, (77, 64, 149), (77, 70, 154), "air")
    B(w, (78, 63, 149), (92, 70, 161), "air")
    # Corner posts framing the R1-C2 -> R1-D landing lip (x=74).
    B(w, (74, 65, 148), (74, 65, 148), "palewood")
    B(w, (74, 66, 148), (74, 66, 148), "lantern")
    B(w, (74, 65, 153), (74, 66, 153), "palewood")
    B(w, (74, 66, 154), (74, 66, 154), "cloth_white")
    # Clean straight north quay edge at z=149 facing the tethered lift.
    B(w, (84, 58, 149), (92, 62, 149), "old_brick")
    B(w, (84, 62, 149), (92, 62, 149), "old_slab")


def _tethered_lift(w):
    """Lesson 1: a 6x5x2 float-rich rock slab hovering above the quay on two
    taut vertical ropes tied to wooden bollards, with a guarded boarding stair
    and wide safety deck along its east side so Lamp 2 has a clear sightline
    and dropping off the raft always lands safely on deck.
    """
    # Carve a wide vertical shaft so the lift is isolated by air everywhere
    # except its two taut vertical ropes, and rises unobstructed to y 74.
    B(w, (85, 63, 141), (92, 74, 148), "air")
    # Wide flat quay directly beneath the bollards and catching drops east/south of the raft.
    B(w, (83, 59, 146), (94, 62, 153), "basalt")
    B(w, (83, 62, 146), (94, 62, 153), "old_slab")
    B(w, (83, 63, 146), (95, 70, 153), "air")
    # Low safety rail along the west quay drop edge (x=83, z=146..148).
    B(w, (83, 63, 146), (83, 64, 146), "palewood")
    B(w, (83, 63, 147), (83, 63, 148), "ropework")

    # Guarded wooden boarding stair along the EAST side (x=93..94), climbing from
    # the wide quay (y=62, z=151) up to the boarding deck (y=67, z=144..146).
    # Keeps x=92 clear air beside the lift and catches any drop past (92, 64, 150).
    B(w, (93, 60, 144), (94, 62, 152), "beam")
    for sz, sy in ((150, 63), (149, 64), (148, 65), (147, 66)):
        B(w, (93, 63, sz), (94, sy, sz), "planks")
        B(w, (93, sy, sz), (94, sy, sz), "palewood")
        B(w, (93, sy + 1, sz), (94, 71, sz), "air")
    B(w, (93, 67, 144), (94, 67, 146), "palewood")
    B(w, (93, 68, 144), (94, 71, 146), "air")
    # Outer guard rail along the east edge (x=95) of the stair & lower deck (z=144..153).
    B(w, (95, 62, 144), (95, 62, 153), "beam")
    for sz, ry in ((144, 68), (145, 68), (146, 68), (147, 67), (148, 66), (149, 65), (150, 64), (151, 63), (152, 63), (153, 63)):
        B(w, (95, 63, sz), (95, ry - 1, sz), "planks")
        B(w, (95, ry, sz), (95, ry, sz), "palewood" if sz in (144, 146, 150, 153) else "ropework")
    # Framing posts at the boarding stair lip (x=93, z=144 & z=146).
    B(w, (93, 68, 144), (93, 68, 144), "palewood")
    B(w, (93, 69, 144), (93, 69, 144), "lantern")
    B(w, (93, 68, 146), (93, 69, 146), "palewood")
    B(w, (94, 69, 146), (94, 69, 146), "cloth_yellow")

    # Hovering float-rich lift (MARK_BODY kind=3, w=6 h=3 d=5, x=86..91 y=66..68 z=142..146):
    # lower float hull (y=66) + top deck (y=67) + 1 block headroom (y=68) for 1-rope tilt.
    B(w, (86, 66, 142), (91, 66, 146), "cloudstone")
    B(w, (86, 67, 142), (91, 67, 146), "cloudstone")
    B(w, (87, 67, 143), (90, 67, 145), "old_slab")
    B(w, (91, 67, 143), (91, 67, 145), "palewood")
    B(w, (86, 67, 143), (86, 67, 145), "palewood")
    # 10 float blocks in the lower hull (other/float <= 5.0 < 8 -> rises briskly).
    for x, z in ((86, 142), (88, 142), (90, 142), (91, 143), (91, 145),
                 (90, 145), (88, 145), (86, 145), (86, 143), (88, 143)):
        B(w, (x, 66, z), (x, 66, z), "float")
    w.mark("body", 89.0, 67.5, 144.5, yaw=0, w=6, h=3, d=5, kind=3)
    # Two wooden bollards (y=63, z=147) and two 3-block vertical taut ropes (y=64..66, z=147)
    # standing cleanly at person height right in front of the straining violet raft.
    for x in (87, 90):
        B(w, (x, 64, 147), (x, 66, 147), "ropework")
        B(w, (x, 63, 147), (x, 63, 147), "palewood")
    # Warm mooring lanterns set wide to the flanks so Lamp 2 has a clear sightline to both ropes.
    for lx, lz in ((81, 149), (92, 149)):
        B(w, (lx, 63, lz), (lx, 64, lz), "palewood")
        B(w, (lx, 65, lz), (lx, 65, lz), "lantern")


def _sun1_and_meadow(w):
    """R1-E1 (Sun 1 Court at y 74) and R1-E2 (Meadow of wind flowers at y 73).
    Sun 1 hangs high above the paving on three long taut vertical ropes from
    wooden floor pegs up to its corners, beneath its bone arch and setting ring.
    """
    # R1-E1: Sun 1 Court, centred at (85, 130), y 74.
    floating_rock(w, (85, 130), top_y=74, rx=10, rz=12, depth=12,
                  spires=3, grass=True, float_veins=True, seed=16)
    # Keep the lift shaft completely clear below y 75 at x=85..92, z=141..148.
    B(w, (85, 58, 141), (92, 74, 148), "air")
    # West landing shelf seamlessly joined to Sun 1 Court (y 74, x=80..84, z=137..147).
    B(w, (80, 72, 137), (84, 74, 147), "cloudstone")
    B(w, (80, 74, 137), (84, 74, 147), "old_slab")
    B(w, (84, 74, 142), (84, 74, 147), "palewood")
    B(w, (80, 75, 137), (84, 79, 147), "air")
    # Framing posts along the upper lift landing lip.
    B(w, (84, 75, 142), (84, 75, 142), "palewood")
    B(w, (84, 76, 142), (84, 76, 142), "lantern")
    B(w, (84, 75, 147), (84, 76, 147), "palewood")
    B(w, (83, 76, 147), (83, 76, 147), "cloth_white")
    # Overhanging stone catch-lip at y=75..76 along the lift's north edge (z=142..143).
    # Stops the rising lift with its top deck flush at y=74 while keeping z=144..147 open sky.
    B(w, (85, 75, 142), (91, 76, 143), "old_brick")
    B(w, (85, 76, 142), (91, 76, 143), "old_slab")
    B(w, (85, 77, 142), (91, 80, 143), "air")
    # 1-block gap at x=85 so the rising lift stays cleanly detached from the landing shelf.
    B(w, (85, 74, 144), (85, 74, 146), "air")

    # Sun 1 Courtyard paving around (85, 74, 130).
    w.fill(k.cylinder((85, 73, 130), (85, 74, 130), 6.2), "old_slab")
    B(w, (78, 75, 123), (92, 91, 137), "air")

    # Sun 1: 5x4x5 crystal cluster on a 5x2x5 float slab hanging high at y=79..80
    # (three full blocks of clear air y=76..78 above the pegs, four above the paving),
    # held down by three long taut vertical ropes from floor pegs up to its corners.
    B(w, (83, 79, 128), (87, 80, 132), "cloudstone")
    B(w, (84, 80, 129), (86, 80, 131), "old_slab")
    # 16 float blocks embedded in the slab (other/float ~5.3 < 8 -> rises cleanly).
    for x in (83, 85, 87):
        for z in (128, 130, 132):
            if (x, z) != (85, 130):
                B(w, (x, 79, z), (x, 79, z), "float")
    for x, z in ((83, 129), (83, 131), (87, 129), (87, 131),
                 (84, 128), (86, 128), (84, 132), (86, 132)):
        B(w, (x, 80, z), (x, 80, z), "float")
    sun_cluster(w, (85, 81, 130), region=1, mark=True)
    # Register Sun 1 as tethered body kind=4 (5x7x5, y=79..85) so it visibly strains and leans on its ropes.
    w.mark("body", 85.5, 82.5, 130.5, yaw=0, w=5, h=7, d=5, kind=4)
    # Three floor pegs (y=75) and three 3-block taut vertical ropes (y=76..78) up to
    # the SW, SE, and N corners of the slab (each rope isolated in air on all 4 sides).
    for px, pz in ((83, 132), (87, 132), (85, 128)):
        B(w, (px, 75, pz), (px, 75, pz), "palewood")
        B(w, (px, 76, pz), (px, 78, pz), "ropework")

    # Sweeping bone-and-stone arch spanning East-West over Sun 1, carrying its
    # 8-stone old_carved setting ring 12 blocks directly above Sun 1 (y=94).
    bone_arch(w, (75, 74, 130), (95, 74, 130), rise=22, radius=1.8)
    # Crown stone boss holding the ring cleanly at y=94..99, rimmed with white crystal prongs.
    w.fill(k.cylinder((85, 94, 130), (85, 98, 130), 5.6), "cloudstone")
    w.fill(k.cylinder((85, 98, 130), (85, 99, 130), 4.8), "old_slab")
    sun_ring(w, (85, 94, 130), 1)
    for dx_g, dz_g in ((5, 0), (-5, 0), (0, 5), (0, -5)):
        B(w, (85 + dx_g, 94, 130 + dz_g), (85 + dx_g, 95, 130 + dz_g), "crystal_white")
        B(w, (85 + dx_g, 96, 130 + dz_g), (85 + dx_g, 96, 130 + dz_g), "lantern")
    # Two palewood poles with ribbons flanking the arch.
    pennant_pole(w, (77, 75, 124), height=6, color="cloth_white", length=3)
    pennant_pole(w, (93, 75, 124), height=6, color="cloth_orange", length=3)

    # Short 4-wide railed stone bridge connecting Sun 1 Court east-southeast to the Meadow.
    B(w, (92, 73, 136), (99, 73, 140), "old_slab")
    B(w, (92, 74, 136), (99, 77, 140), "air")
    for bx in (93, 97):
        B(w, (bx, 74, 136), (bx, 74, 136), "palewood")
        B(w, (bx, 74, 140), (bx, 74, 140), "palewood")
    B(w, (94, 74, 136), (96, 74, 136), "ropework")
    B(w, (94, 74, 140), (96, 74, 140), "ropework")

    # R1-E2: Meadow of Wind Flowers (Lamp 3, Shard 6, view of the whale).
    floating_rock(w, (103, 144), top_y=73, rx=8, rz=8, depth=11,
                  spires=3, grass=True, float_veins=True, seed=17)
    # Flatten a calm viewing terrace facing south over the whale's orbit and join bridge seamlessly.
    B(w, (96, 73, 137), (109, 73, 149), "windgrass")
    B(w, (99, 73, 148), (107, 73, 150), "old_slab")
    B(w, (96, 74, 137), (110, 79, 151), "air")
    B(w, (93, 74, 136), (93, 74, 136), "palewood")
    B(w, (97, 74, 136), (97, 74, 136), "palewood")
    B(w, (94, 74, 136), (96, 74, 136), "ropework")
    B(w, (93, 74, 140), (93, 74, 140), "palewood")
    B(w, (94, 74, 140), (96, 74, 140), "ropework")
    B(w, (97, 74, 140), (97, 74, 140), "palewood")
    # Low palewood posts framing an open central south vista onto the whale.
    for x in (99, 107):
        B(w, (x, 74, 150), (x, 75, 150), "palewood")
    B(w, (100, 74, 150), (101, 74, 150), "ropework")
    B(w, (105, 74, 150), (106, 74, 150), "ropework")
    blossom_tree(w, (98, 74, 142), height=7, lean=(2, 0), kite="cloth_yellow")
    blossom_tree(w, (108, 74, 141), height=6, lean=(2, -1))
    # Swaying wind flowers across the meadow.
    for x, z in ((99, 145), (101, 143), (104, 144), (106, 146), (102, 147), (107, 144)):
        w.mark("prop", x + 0.5, 74, z + 0.5, model="wind_flower")


def _north_steps(w):
    """Two rising stepping rocks linking Sun 1 Court (z=118, y=74) northward
    into Region 2 (High Garden Lamp 4 at z=86, y=77), with four-post gap
    frames, palewood kerbs, treads, and broken hanging stone pieces below each gap.
    """
    # Sun 1 Court north launch lip (z=118..120, y=74) with kerb and twin posts framing 3-wide lane.
    B(w, (82, 74, 118), (86, 74, 120), "old_slab")
    B(w, (82, 74, 118), (86, 74, 118), "palewood")
    B(w, (82, 75, 118), (82, 75, 118), "palewood")
    B(w, (82, 76, 118), (82, 76, 118), "lantern")
    B(w, (86, 75, 118), (86, 76, 118), "palewood")
    B(w, (87, 76, 118), (87, 76, 118), "cloth_white")

    # R1-N1 (z=107..115, y=75): gap z=116..117 (2 blocks) & z=105..106 (2 blocks).
    floating_rock(w, (84, 111), top_y=75, rx=5, rz=5, depth=8,
                  spires=2, grass=True, float_veins=True, seed=18)
    B(w, (80, 66, 116), (88, 79, 117), "air")
    B(w, (80, 66, 105), (88, 79, 106), "air")
    B(w, (82, 75, 107), (86, 75, 115), "old_slab")
    B(w, (82, 75, 115), (86, 75, 115), "palewood")
    B(w, (82, 75, 107), (86, 75, 107), "palewood")
    B(w, (81, 76, 107), (87, 80, 115), "air")
    # Four corner posts on R1-N1 (south lip z=115, north lip z=107) framing 3-wide lane x=83..85.
    B(w, (82, 76, 115), (82, 77, 115), "palewood")
    B(w, (81, 77, 115), (81, 77, 115), "cloth_orange")
    B(w, (86, 76, 115), (86, 76, 115), "palewood")
    B(w, (86, 77, 115), (86, 77, 115), "lantern")
    B(w, (82, 76, 107), (82, 76, 107), "palewood")
    B(w, (82, 77, 107), (82, 77, 107), "lantern")
    B(w, (86, 76, 107), (86, 77, 107), "palewood")
    B(w, (87, 77, 107), (87, 77, 107), "cloth_yellow")
    # Broken hanging rock chunks below gap z=116..117.
    B(w, (82, 72, 116), (82, 72, 116), "cloudstone")
    B(w, (86, 73, 117), (86, 73, 117), "basalt")

    # R1-N2 (z=97..104, y=76): gap z=105..106 & z=95..96.
    floating_rock(w, (84, 100), top_y=76, rx=5, rz=4, depth=8,
                  spires=2, grass=True, float_veins=True, seed=19)
    B(w, (80, 66, 105), (88, 80, 106), "air")
    B(w, (80, 66, 95), (88, 80, 96), "air")
    B(w, (82, 76, 97), (86, 76, 104), "old_slab")
    B(w, (82, 76, 104), (86, 76, 104), "palewood")
    B(w, (82, 76, 97), (86, 76, 97), "palewood")
    B(w, (81, 77, 97), (87, 81, 104), "air")
    # Four corner posts on R1-N2 (south lip z=104, north lip z=97) framing 3-wide lane x=83..85.
    B(w, (82, 77, 104), (82, 78, 104), "palewood")
    B(w, (81, 78, 104), (81, 78, 104), "cloth_white")
    B(w, (86, 77, 104), (86, 77, 104), "palewood")
    B(w, (86, 78, 104), (86, 78, 104), "lantern")
    B(w, (82, 77, 97), (82, 77, 97), "palewood")
    B(w, (82, 78, 97), (82, 78, 97), "lantern")
    B(w, (86, 77, 97), (86, 78, 97), "palewood")
    B(w, (87, 78, 97), (87, 78, 97), "cloth_blue")
    pennant_pole(w, (87, 77, 100), height=5, color="cloth_white", length=2)
    # Broken hanging rock chunks below gap z=105..106.
    B(w, (83, 73, 105), (83, 73, 105), "basalt")
    B(w, (86, 74, 106), (86, 74, 106), "cloudstone")
    # A tread sticks out of each higher rock at the height of the lower one, so that a gap of
    # one block is left, which one walks over, and the step up behind it is a step.
    for z, y in ((116, 74), (105, 75)):
        B(w, (82, y, z), (86, y, z), "palewood")
        for x in (82, 86):
            B(w, (x, y + 1, z), (x, y + 1, z), "ropework")


def build(w):
    """Build Region 1 from Arrival to the Meadow and the High Garden steps."""
    _arrival(w)
    _rope_bridge(w)
    _stepping_rocks(w)
    _sun1_and_meadow(w)
    _tethered_lift(w)
    _north_steps(w)
