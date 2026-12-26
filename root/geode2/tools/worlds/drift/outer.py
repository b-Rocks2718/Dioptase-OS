"""Region 3 (the Outer Ring): approach islands south of the Mast, the Dock with
the moored 7x9 old ship (body kind=2), the Net Loft (keepsake 3), the Lighthouse
on a needle rock no larger than itself (shard 7), and the monumental 30-high
Gate straddling the whale's eastern orbit (Sun 3 ring + pipe to works).
"""
import numpy as np
import worldkit as k
from .geo import (floating_rock, blossom_tree, pennant_pole, flag_string,
                  bone_arch, sun_ring)

B = k.brick


def _dock_approach(w):
    """Four broken-road stepping rocks arcing south of the Mast (inside r<=62)
    from Region 1's Lift Staging rock (x=91, y=62) to the Dock (x=144, y=62).
    Each gap has a 1-block step change, contrasting basalt/palewood kerbs,
    four flanking corner posts with lanterns or rags, clean 2-block air splits,
    and hanging broken stone pieces below for unmistakable depth.
    """
    steps = [
        ((97, 156),  61, 4, 4, 8, 40),   # S1: x=94..101, y=61
        ((113, 155), 61, 9, 5, 11, 41),  # S2: South Mast Overlook, x=104..121, west lip y=62 -> terrace y=61
        ((128, 155), 62, 4, 4, 8, 42),   # S3: x=124..131, y=62
        ((138, 154), 61, 4, 4, 8, 43),   # S4: x=134..141, y=61
    ]
    for (cx, cz), ty, rx, rz, depth, seed in steps:
        floating_rock(w, (cx, cz), top_y=ty, rx=rx, rz=rz, depth=depth,
                      spires=2, grass=True, float_veins=True, seed=seed)

    # Carve clean 2-block vertical air channels between the road stones so rock
    # noise never creates half-bridged traps and each stone can sink/rise cleanly.
    # Keep gap 1 (x=92..93) strictly at z>=154 so it never cuts the east lift boarding stair.
    B(w, (92, 34, 154), (93, 70, 163), "air")
    for gx0, gx1 in ((102, 103), (122, 123), (132, 133), (142, 143)):
        B(w, (gx0, 34, 150), (gx1, 70, 163), "air")
    # Keep S1 and S4 cleanly north-bounded so rock noise stays inside framed lanes,
    # leaving x<=95 clear for the east lift boarding stair guard rail.
    B(w, (96, 40, 148), (102, 70, 152), "air")
    B(w, (134, 40, 148), (141, 70, 151), "air")

    # R1-D launch edge (x=90..91, y=62, z=154..158): dark basalt + palewood kerb, two corner posts.
    B(w, (90, 62, 154), (91, 62, 158), "old_slab")
    B(w, (90, 62, 154), (90, 62, 158), "basalt")
    B(w, (91, 62, 154), (91, 62, 158), "palewood")
    B(w, (90, 63, 154), (91, 67, 158), "air")
    B(w, (91, 63, 154), (91, 63, 154), "old_carved")
    B(w, (91, 64, 154), (91, 64, 154), "lantern")
    B(w, (91, 63, 158), (91, 64, 158), "old_carved")
    B(w, (91, 65, 158), (91, 65, 158), "cloth_red")
    # Broken stone chunks hanging off R1-D's cliff edge into gap 1 (x=92, y=58..59).
    B(w, (92, 59, 154), (92, 59, 154), "old_slab")
    B(w, (92, 58, 158), (92, 59, 158), "basalt")

    # S1 (x=94..101, y=61, z=154..158): 1 step down from R1-D, 1 step below S2.
    B(w, (94, 58, 154), (101, 60, 158), "cloudstone")
    B(w, (94, 61, 154), (101, 61, 158), "old_slab")
    B(w, (95, 61, 154), (95, 61, 158), "basalt")
    B(w, (100, 61, 154), (100, 61, 158), "basalt")
    B(w, (94, 61, 154), (94, 61, 158), "palewood")
    B(w, (101, 61, 154), (101, 61, 158), "palewood")
    B(w, (94, 62, 154), (101, 66, 158), "air")
    # Four corner posts on S1 (west x=94, east x=101).
    B(w, (94, 62, 154), (94, 63, 154), "old_carved")
    B(w, (94, 64, 154), (94, 64, 154), "cloth_yellow")
    B(w, (94, 62, 158), (94, 62, 158), "old_carved")
    B(w, (94, 63, 158), (94, 63, 158), "lantern")
    B(w, (101, 62, 154), (101, 62, 154), "old_carved")
    B(w, (101, 63, 154), (101, 63, 154), "lantern")
    B(w, (101, 62, 158), (101, 63, 158), "old_carved")
    B(w, (101, 64, 158), (101, 64, 158), "cloth_white")
    # Broken hanging rubble on S1's east edge (x=102, rises with S1).
    B(w, (102, 58, 154), (102, 58, 154), "old_slab")
    B(w, (102, 57, 158), (102, 58, 158), "basalt")

    # S2 South Mast Overlook (x=104..121, z=153..158): west lip y=62 (x=104..106) stepping
    # down to main terrace y=61 (x=107..121) where Lamp 14 stands at (115, 62, 155).
    B(w, (104, 59, 153), (106, 61, 158), "cloudstone")
    B(w, (104, 62, 153), (106, 62, 158), "old_slab")
    B(w, (105, 62, 153), (105, 62, 158), "basalt")
    B(w, (104, 62, 153), (104, 62, 158), "palewood")
    B(w, (104, 63, 153), (106, 67, 158), "air")
    B(w, (107, 61, 153), (121, 61, 158), "old_slab")
    B(w, (120, 61, 153), (120, 61, 158), "basalt")
    B(w, (121, 61, 153), (121, 61, 158), "palewood")
    B(w, (107, 62, 153), (121, 66, 158), "air")
    # Four corner posts on S2 (west x=104 at y=62, east x=121 at y=61).
    B(w, (104, 63, 153), (104, 64, 153), "old_carved")
    B(w, (104, 65, 153), (104, 65, 153), "cloth_red")
    B(w, (104, 63, 158), (104, 63, 158), "old_carved")
    B(w, (104, 64, 158), (104, 64, 158), "lantern")
    B(w, (121, 62, 153), (121, 62, 153), "old_carved")
    B(w, (121, 63, 153), (121, 63, 153), "lantern")
    B(w, (121, 62, 157), (121, 63, 157), "old_carved")
    B(w, (121, 64, 157), (121, 64, 157), "cloth_yellow")
    B(w, (122, 58, 153), (122, 58, 153), "old_slab")
    B(w, (122, 57, 157), (122, 58, 157), "basalt")

    # S3 (x=124..131, y=62, z=153..157): 1 step up from S2, 1 step above S4.
    B(w, (124, 59, 153), (131, 61, 157), "cloudstone")
    B(w, (124, 62, 153), (131, 62, 157), "old_slab")
    B(w, (125, 62, 153), (125, 62, 157), "basalt")
    B(w, (130, 62, 153), (130, 62, 157), "basalt")
    B(w, (124, 62, 153), (124, 62, 157), "palewood")
    B(w, (131, 62, 153), (131, 62, 157), "palewood")
    B(w, (124, 63, 153), (131, 67, 157), "air")
    B(w, (124, 63, 153), (124, 64, 153), "old_carved")
    B(w, (124, 65, 153), (124, 65, 153), "cloth_white")
    B(w, (124, 63, 157), (124, 63, 157), "old_carved")
    B(w, (124, 64, 157), (124, 64, 157), "lantern")
    B(w, (131, 63, 153), (131, 63, 153), "old_carved")
    B(w, (131, 64, 153), (131, 64, 153), "lantern")
    B(w, (131, 63, 157), (131, 64, 157), "old_carved")
    B(w, (131, 65, 157), (131, 65, 157), "cloth_blue")
    B(w, (132, 59, 153), (132, 59, 153), "old_slab")
    B(w, (132, 58, 157), (132, 59, 157), "basalt")

    # S4 (x=134..141, y=61, z=152..156): 1 step down from S3, 1 step below Dock (y=62).
    B(w, (134, 58, 152), (141, 60, 156), "cloudstone")
    B(w, (134, 61, 152), (141, 61, 156), "old_slab")
    B(w, (135, 61, 152), (135, 61, 156), "basalt")
    B(w, (140, 61, 152), (140, 61, 156), "basalt")
    B(w, (134, 61, 152), (134, 61, 156), "palewood")
    B(w, (141, 61, 152), (141, 61, 156), "palewood")
    B(w, (134, 62, 152), (141, 66, 156), "air")
    B(w, (134, 62, 152), (134, 63, 152), "old_carved")
    B(w, (134, 64, 152), (134, 64, 152), "cloth_orange")
    B(w, (134, 62, 156), (134, 62, 156), "old_carved")
    B(w, (134, 63, 156), (134, 63, 156), "lantern")
    B(w, (141, 62, 152), (141, 62, 152), "old_carved")
    B(w, (141, 63, 152), (141, 63, 152), "lantern")
    B(w, (141, 62, 156), (141, 63, 156), "old_carved")
    B(w, (141, 64, 156), (141, 64, 156), "cloth_red")

    # South Mast Overlook banners looking north at the Nest and south at the Whale.
    pennant_pole(w, (112, 62, 151), height=6, color="cloth_red", length=3)
    pennant_pole(w, (118, 62, 159), height=5, color="cloth_white", length=2)


def _dock_and_ship(w):
    """R3-A: The Dock island (y 62, Lamp 7) with a timber quay, crane, spare
    materials shed, under-wharf mote ledge, and the moored 7x9 old ship.
    """
    floating_rock(w, (153, 151), top_y=62, rx=10, rz=8, depth=13,
                  spires=3, grass=True, float_veins=True, seed=44)
    # Clear the mooring slipway completely (including 1-block air shell around ship).
    B(w, (159, 48, 155), (170, 70, 164), "air")

    # Timber wharf & walkway along the east and south dock edge, with a bright
    # palewood west landing threshold facing S4 across gap 5 (x=142..143).
    B(w, (142, 34, 148), (143, 70, 160), "air")
    B(w, (144, 62, 149), (162, 62, 154), "planks")
    B(w, (144, 62, 152), (144, 62, 156), "palewood")
    B(w, (145, 62, 155), (147, 62, 156), "planks")
    B(w, (144, 63, 146), (164, 69, 156), "air")
    # Twin entry bollards flanking the Dock threshold facing gap 5, plus hanging broken beam.
    B(w, (144, 63, 152), (144, 64, 152), "palewood")
    B(w, (144, 65, 152), (144, 65, 152), "lantern")
    B(w, (144, 63, 156), (144, 64, 156), "palewood")
    B(w, (144, 65, 156), (144, 65, 156), "cloth_yellow")
    B(w, (143, 59, 152), (143, 59, 152), "planks")
    B(w, (143, 58, 156), (143, 59, 156), "beam")
    B(w, (162, 62, 150), (168, 62, 154), "planks")
    B(w, (162, 62, 150), (168, 62, 150), "beam")
    B(w, (162, 62, 154), (168, 62, 154), "beam")
    for x in (163, 167):
        B(w, (x, 63, 154), (x, 63, 154), "palewood")
    # Dockside lantern beacon on a palewood post at the jetty tip.
    B(w, (168, 63, 150), (168, 66, 150), "palewood")
    B(w, (168, 67, 150), (168, 67, 150), "lantern")

    # Timber crane boom leaning out over the ship slipway.
    B(w, (157, 63, 154), (157, 69, 154), "beam")
    B(w, (158, 68, 154), (162, 68, 154), "beam")
    B(w, (162, 65, 154), (162, 67, 154), "ropework")

    # Small boathouse shed with spare float, planks and crates to repair the ship.
    B(w, (146, 62, 144), (155, 62, 149), "old_tile")
    for x in (146, 155):
        B(w, (x, 63, 144), (x, 66, 148), "palewood")
    B(w, (146, 63, 144), (155, 66, 144), "old_plaster")
    B(w, (149, 64, 144), (152, 65, 144), "old_window")
    B(w, (145, 67, 144), (156, 67, 149), "sailcloth")
    B(w, (147, 63, 145), (148, 64, 146), "crate")
    B(w, (151, 63, 145), (153, 63, 145), "float")
    B(w, (151, 63, 146), (153, 63, 146), "planks")
    # Small tethered demo right beside the shed doorway: a plank with a glowing float
    # beneath it tied down by a single rope to a peg so cutting it shows what a float lifts.
    B(w, (157, 63, 146), (157, 63, 146), "palewood")
    B(w, (157, 64, 146), (157, 64, 146), "ropework")
    B(w, (157, 65, 146), (157, 65, 146), "float")
    B(w, (156, 66, 146), (158, 66, 146), "planks")

    # Under-wharf hanging platform tucked beneath the quay (for Mote 7), hatch framed in palewood.
    B(w, (148, 55, 154), (153, 55, 156), "planks")
    B(w, (148, 56, 154), (153, 58, 156), "air")
    B(w, (148, 56, 155), (148, 63, 155), "air")
    B(w, (149, 56, 155), (149, 62, 155), "ropework")
    B(w, (147, 62, 154), (150, 62, 156), "palewood")
    B(w, (148, 62, 155), (148, 62, 155), "air")
    B(w, (149, 62, 155), (149, 62, 155), "ropework")
    B(w, (147, 63, 154), (150, 65, 156), "air")
    B(w, (147, 63, 154), (147, 64, 154), "palewood")
    B(w, (147, 63, 156), (147, 64, 156), "palewood")
    B(w, (147, 65, 156), (147, 65, 156), "lantern")

    # --- Old Ship (7 wide x 9 long, body kind=2) ---
    # Box: x=160..168 (9 long, facing east), z=156..162 (7 wide), y=61..67 (7 high).
    # Guaranteed 1-block air shell: x=159..169, z=155..163, y=60..68 is clear.
    # Lower hull keel (y=61) with 16 float blocks for comfortable buoyancy.
    # Use planks inside the keel so the 2x2 floor hole has no climbable underside lip.
    B(w, (161, 61, 157), (167, 61, 161), "planks")
    for fx, fz in (
        (161, 157), (163, 157), (165, 157), (167, 157),
        (161, 159), (167, 159),
        (161, 161), (163, 161), (165, 161), (167, 161),
        (162, 158), (166, 158), (162, 160), (166, 160),
        (164, 157), (164, 161),
    ):
        B(w, (fx, 61, fz), (fx, 61, fz), "float")
    # Main deck (y=62): tapered bow at x=168, square stern at x=160 (solid floor, no deck hole).
    B(w, (160, 62, 156), (167, 62, 162), "planks")
    B(w, (163, 61, 158), (164, 61, 159), "float")
    B(w, (168, 62, 157), (168, 62, 161), "palewood")
    B(w, (160, 62, 156), (167, 62, 156), "palewood")
    B(w, (160, 62, 162), (167, 62, 162), "palewood")
    # Low gunwale rails (with wide open boarding gangway x=163..166 on north side opposite jetty).
    for x in (160, 162, 167, 168):
        for z in (156, 162):
            if x == 168 and z in (156, 162):
                continue
            B(w, (x, 63, z), (x, 63, z), "palewood")
    B(w, (161, 63, 156), (161, 63, 156), "ropework")
    B(w, (161, 63, 162), (167, 63, 162), "ropework")
    B(w, (160, 63, 157), (160, 63, 161), "ropework")
    # Three spaced stern fans inset along the transom (push east; gives nimble
    # helm speed so re-boarding the whale takes under 20 s from any quadrant).
    for fz in (157, 159, 161):
        B(w, (160, 62, fz), (160, 62, fz), "fan")
    B(w, (167, 63, 159), (167, 63, 159), "helm")
    # Slender palewood mast, high-hoisted jib sail (y=66..67, clear above eye
    # level), and a 3-block ropework boarding ladder hanging down the stern
    # between the fans (y=58..61, keeping ship top at y=67 so it clears the Gate).
    B(w, (164, 63, 161), (164, 67, 161), "palewood")
    B(w, (165, 67, 161), (166, 67, 161), "sailcloth")
    B(w, (166, 66, 161), (166, 66, 161), "sailcloth")
    B(w, (160, 58, 158), (160, 61, 158), "ropework")
    B(w, (168, 63, 159), (168, 63, 159), "lantern")
    w.mark("body", 164.5, 63.0, 159.5, yaw=0, w=9, h=10, d=7, kind=2)


def _net_loft(w):
    """R3-B: Outer eastern island (r>=87, Lamp 8) carrying the tall timber Net
    Loft draped with drying ropework nets and holding keepsake 3.
    """
    floating_rock(w, (209, 163), top_y=64, rx=9, rz=8, depth=14,
                  spires=3, grass=True, float_veins=True, seed=45)
    # Ensure no edge touches the whale's r<=86 corridor.
    xs = np.arange(196, 206)[:, None]
    zs = np.arange(152, 162)[None, :]
    clip = np.hypot(xs - 120, zs - 120) <= 86.5
    w.type[196:206, 152:162, 50:72][clip] = 0

    # Landing deck on west edge (Lamp 8) and loft house (x=205..215, z=159..168).
    B(w, (201, 64, 160), (205, 64, 166), "planks")
    B(w, (201, 65, 159), (215, 73, 168), "air")
    B(w, (205, 64, 159), (215, 64, 168), "old_tile")
    B(w, (205, 65, 159), (215, 70, 168), "old_plaster")
    B(w, (206, 65, 160), (214, 70, 167), "air")
    # Wide open west doorway onto the quay + warm glowing windows.
    B(w, (205, 65, 161), (205, 69, 165), "air")
    for x in (205, 210, 215):
        for z in (159, 168):
            B(w, (x, 65, z), (x, 70, z), "beam")
    for z in (159, 168):
        B(w, (208, 67, z), (209, 68, z), "old_window")
        B(w, (212, 67, z), (213, 68, z), "old_window")
    # Gabled sailcloth & old_roof canopy.
    for step in range(6):
        B(w, (204, 71 + step, 158 + step), (216, 71 + step, 169 - step),
          "beam" if step == 5 else "old_roof")
    # Spools of string and crates inside around keepsake 3 (210, 65, 163).
    B(w, (213, 65, 160), (214, 67, 161), "crate")
    B(w, (213, 65, 165), (214, 66, 166), "shelf")
    B(w, (209, 65, 163), (211, 65, 164), "old_slab")
    B(w, (210, 69, 163), (210, 69, 163), "lantern")

    # Hanging curtains of drying nets draped off the south & west cliff edges.
    for x, z, h in ((202, 167, 7), (205, 169, 9), (209, 170, 8), (201, 160, 6)):
        B(w, (x, 65 - h, z), (x + 1, 64, z), "ropework")
    pennant_pole(w, (202, 65, 165), height=6, color="cloth_blue", length=3)


def _lighthouse(w):
    """R3-C: A banded white-and-basalt lighthouse standing on a razor-sharp
    floating needle rock no larger than its own footprint (Lamp 9, Shard 7).
    """
    cx, cz = 174, 198
    # Razor-sharp needle rock: radius 5.6 at y=66 tapering to a jagged spire at y=38.
    w.fill(k.cone((cx, 66, cz), (cx, 38, cz), 5.6, 0.8), "cloudstone")
    w.fill(k.cone((cx, 54, cz), (cx, 38, cz), 3.6, 0.8), "basalt")
    # Glowing float veins along the tapered needle underside.
    for dx_f, dy_f, dz_f in ((3, 56, 0), (-3, 55, 0), (0, 57, 3), (0, 54, -3),
                             (2, 48, 2), (-2, 49, -2), (1, 44, -1)):
        B(w, (cx + dx_f, dy_f, cz + dz_f), (cx + dx_f, dy_f + 1, cz + dz_f), "float")

    # Banded cylindrical lighthouse tower (y=67..81, radius 5.1 -> 4.3).
    for y in range(67, 82):
        r = 5.1 - 0.8 * (y - 67) / 14.0
        mat = "basalt" if (y - 67) % 5 == 2 else "cloudstone"
        w.fill(k.cylinder((cx, y, cz), (cx, y + 1, cz), r), mat)
    w.carve(k.cylinder((cx, 67, cz), (cx, 82, cz), 3.1))
    # Stone floor & north entrance doorway opening onto a tiny landing balcony.
    w.fill(k.cylinder((cx, 66, cz), (cx, 67, cz), 4.8), "old_slab")
    B(w, (cx - 1, 67, cz - 5), (cx + 1, 70, cz - 2), "air")
    B(w, (cx - 2, 67, cz - 7), (cx + 2, 67, cz - 5), "planks")
    B(w, (cx - 2, 68, cz - 7), (cx + 2, 71, cz - 5), "air")
    for x in (cx - 2, cx + 2):
        B(w, (x, 68, cz - 7), (x, 68, cz - 7), "palewood")

    # Lantern room (y=82..87): 360-degree glass drum with blazing 3x3 lantern core.
    w.fill(k.cylinder((cx, 81, cz), (cx, 82, cz), 4.9), "old_carved")
    w.fill(k.cylinder((cx, 82, cz), (cx, 87, cz), 4.2), "glass")
    w.carve(k.cylinder((cx, 82, cz), (cx, 87, cz), 3.1))
    for dx_p, dz_p in ((3, 3), (-3, 3), (3, -3), (-3, -3)):
        B(w, (cx + dx_p, 82, cz + dz_p), (cx + dx_p, 87, cz + dz_p), "old_pillar")
    B(w, (cx - 1, 83, cz - 1), (cx + 1, 85, cz + 1), "lantern")
    B(w, (cx, 82, cz), (cx, 82, cz), "old_carved")

    # Roof observation deck (y=88) for Shard 7, plus continuous interior ladder.
    w.fill(k.cylinder((cx, 87, cz), (cx, 88, cz), 4.9), "old_slab")
    for i in range(12):
        ang = i * np.pi / 6.0
        px, pz = cx + round(4.5 * np.cos(ang)), cz + round(4.5 * np.sin(ang))
        B(w, (px, 89, pz), (px, 89, pz), "old_carved")
    # Roof hatch on south side directly above the interior ropework ladder,
    # curbed in palewood with a 3-sided low rim (W, E, S) so turning on the roof never drops in.
    B(w, (cx - 2, 88, cz + 1), (cx + 2, 88, cz + 4), "palewood")
    B(w, (cx - 1, 87, cz + 2), (cx + 1, 88, cz + 3), "air")
    B(w, (cx - 2, 89, cz + 2), (cx - 2, 89, cz + 3), "ropework")
    B(w, (cx + 2, 89, cz + 2), (cx + 2, 89, cz + 3), "ropework")
    B(w, (cx - 2, 89, cz + 4), (cx + 2, 89, cz + 4), "palewood")
    B(w, (cx, 67, cz + 3), (cx, 88, cz + 3), "ropework")
    B(w, (cx, 67, cz + 2), (cx, 87, cz + 2), "air")
    pennant_pole(w, (cx + 3, 89, cz), height=5, color="cloth_yellow", length=3)


def _the_gate(w):
    """R3-D: The greatest rock of the Drift — a 30-high monumental arch at East
    (195, 120) through which the whale swims on every orbit. Holds Sun 3's
    setting ring in its arch soffit and the iron pipe exit to works underneath.
    """
    gx, gz = 195, 120
    # Twin colossal piers: West pier (x=171..182, r<=63) and East pier (x=208..219, r>=88).
    floating_rock(w, (176, gz), top_y=84, rx=6, rz=10, depth=38,
                  spires=3, grass=False, float_veins=True, seed=46, min_y=40)
    floating_rock(w, (214, gz), top_y=84, rx=6, rz=10, depth=38,
                  spires=3, grass=False, float_veins=True, seed=47, min_y=40)

    # Monumental arch vault spanning x=180..210, soffit clear up to y=83 so the
    # freed breaching Whale clears the arch cleanly while waking Sun 3.
    xs = np.arange(172, 219, dtype=np.float32)[:, None, None]
    zs = np.arange(gz - 10, gz + 11, dtype=np.float32)[None, :, None]
    ys = np.arange(72, 92, dtype=np.float32)[None, None, :]
    dx = xs - gx
    dz = zs - gz
    soffit = 83.2 - 11.0 * (dx / 15.0) ** 2
    width_z = 9.0 - 2.0 * (1.0 - np.clip(np.abs(dx) / 16.0, 0, 1))
    arch_mask = (ys >= soffit) & (ys <= 90.0) & (np.abs(dz) <= width_z)
    view = w.type[172:219, gz - 10:gz + 11, 72:92]
    mat = np.full(view.shape, k.block("cloudstone"), np.uint8)
    mat[np.broadcast_to((ys == 78) | (ys == 85), view.shape)] = k.block("basalt")
    mat[np.broadcast_to((ys == 90) & (np.abs(dz) <= width_z - 1.2), view.shape)] = k.block("windgrass")
    view[arch_mask] = mat[arch_mask]

    # Decorative bone arch ribs outlining the north and south faces of the Gate,
    # then carve the whale's passage cleanly (x=183..207, y=46..81) so nothing clips.
    for fz in (gz - 7, gz + 7):
        bone_arch(w, (181, 71, fz), (209, 71, fz), rise=16, radius=1.3)
    B(w, (183, 46, gz - 14), (207, 81, gz + 14), "air")

    # Sun 3's 8-stone old_carved setting ring right in the arch crown underside.
    sun_ring(w, (gx, 83, gz), 3)
    for dx_g, dz_g in ((5, 0), (-5, 0), (0, 5), (0, -5)):
        B(w, (gx + dx_g, 84, gz + dz_g), (gx + dx_g, 84, gz + dz_g), "float")

    # Twin beacon lanterns on the Gate crown (y=91..94) and lower pier landings
    # (y=56) so the Gate frames the entire eastern sky in the dark.
    for px in (177, 213):
        B(w, (px - 1, 85, gz - 2), (px + 1, 91, gz + 2), "old_carved")
        B(w, (px, 92, gz), (px, 93, gz), "old_pillar")
        B(w, (px, 94, gz), (px, 94, gz), "lantern")
    blossom_tree(w, (184, 91, gz - 2), height=6, lean=(2, 0))
    blossom_tree(w, (206, 91, gz + 2), height=6, lean=(2, -1))
    # West pier lower boat-landing quay at y=55 (for boarding the Gate & works pipe).
    B(w, (169, 55, gz - 4), (173, 55, gz + 4), "planks")
    B(w, (169, 56, gz - 4), (173, 60, gz + 4), "air")
    B(w, (170, 56, gz - 4), (170, 58, gz - 4), "palewood")
    B(w, (170, 59, gz - 4), (170, 59, gz - 4), "lantern")

    # Industrial pipe in the underside of the Gate's West Pier -> exit to works.
    B(w, (173, 52, gz - 2), (179, 55, gz + 2), "air")
    B(w, (173, 51, gz - 2), (179, 51, gz + 2), "iron")
    B(w, (175, 45, gz - 1), (177, 51, gz + 1), "pipes")
    B(w, (176, 45, gz), (176, 51, gz), "grating")
    B(w, (174, 52, gz - 2), (174, 54, gz - 2), "brass")
    B(w, (174, 52, gz + 2), (174, 54, gz + 2), "brass")
    B(w, (178, 53, gz), (178, 53, gz), "old_window")
    # Short ropework ladder from landing quay (y=55) down into the pipe gallery (y=52).
    B(w, (173, 52, gz - 1), (173, 55, gz - 1), "ropework")


def build(w):
    """Build Region 3 (the Outer Ring): approach, Dock & ship, Net Loft,
    Lighthouse and the Gate.
    """
    _dock_approach(w)
    _dock_and_ship(w)
    _net_loft(w)
    _lighthouse(w)
    _the_gate(w)
