"""The Ember: a 40-wide, 90-high hexagonal basalt volcanic pipe inside a garnet
geode, glowing from a lava lake at y 14. Opposite mid-pipe entrances from the
Still Sea and the Works, stepped ledges every 12..15 blocks with steam basins
fed by a spring at y 70, the sun near the vaulted top, shard 12 beneath a tall
chimney, and the monumental smithy over the lava glow holding the heart behind
a grating door (signal 1).
"""
import numpy as np
import worldkit as k

B = k.brick
CX, CZ = 120, 120
X, Z = np.ogrid[:k.SIZE, :k.SIZE]
Y = k.Y

VIEWS = (
    ("01_arrival_pipe", 107.5, 51, 120.5,   35, -38),  # hero: pipe, lava glow, smithy below
    ("02_smithy_gate",  120.5, 21, 130.5,   90,   6),  # grating door looking into giant smithy
    ("03_smithy_in",    114.5, 21, 136.5,   52,   2),  # table-sized anvil, bellows, tongs, heart
    ("04_spring_ledge", 108.5, 64, 110.5,   32,  16),  # spring waterfall, ember basin, pipe up
    ("05_top_sun",      112.5, 92, 130.5,  -58,  10),  # topmost ledge, shard 12 chimney & sun
)


def _pipe_and_lava(w):
    """Carve the 40-across, 90-high basalt volcanic pipe (y 14..104) inside red
    garnet rind, sculpt vertical basalt columns around the rim, fill the bottom
    with lava (y 14), and leave rind_red overhead (BF_SKY) so the sun lights it.
    """
    w.type.fill(k.block("rind_black"))
    dist = np.hypot(X - CX, Z - CZ)[..., None]
    ang = np.arctan2(Z - CZ, X - CX)[..., None]

    # Garnet rind shell enclosing the pipe; keep ceiling y=105..109 as rind_red (BF_SKY).
    shell = (dist <= 27) & (Y >= 8) & (Y <= 112)
    w.fill(shell, "rind_red")
    # Basalt wall lining (radius 19..24) with 18 bold hexagonal-style column ribs.
    rib = 1.6 * np.cos(18.0 * ang) + 0.8 * np.sin(7.0 * ang + Y * 0.04)
    wall_r = 20.0 + rib
    pipe_air = (dist < wall_r) & (Y >= 15) & (Y <= 104)
    basalt_rim = (dist >= wall_r) & (dist <= wall_r + 3.8) & (Y >= 10) & (Y <= 104)
    w.fill(basalt_rim, "basalt")
    w.carve(pipe_air)

    # Vaulted red-rind ceiling cap (y=105..108) with a glowing garnet cluster rim.
    dome = (dist <= 22) & (Y >= 105) & (Y <= 107) & (dist ** 2 / 484.0 + ((Y - 103.0) / 6.0) ** 2 < 1.0)
    w.carve(dome)

    # Glowing lava lake at the bottom of the pipe (y=11..14) over solid slag bed.
    w.fill((dist < wall_r + 1.5) & (Y >= 10) & (Y <= 11), "slag")
    w.fill((dist < wall_r) & (Y >= 12) & (Y <= 14), "lava")
    # Dramatic stepped basalt columns rising straight out of the lava around the rim.
    for i in range(12):
        a = i * (np.pi / 6.0) + 0.14
        px = int(round(CX + 18.2 * np.cos(a)))
        pz = int(round(CZ + 18.2 * np.sin(a)))
        top_h = 26 + (i * 17) % 52
        w.fill(k.cylinder((px, 12, pz), (px, top_h, pz), 2.1), "basalt")
        if i % 3 == 0:
            k.cluster(w, (px, top_h + 1, pz), hue="red", height=6, count=3)

    # Low slag stepping island near the center-west of the lava lake (for Mote 2).
    w.fill(k.cylinder((111, 12, 118), (111, 15, 118), 3.2), "slag")
    w.fill(k.cylinder((116, 12, 123), (116, 15, 123), 2.5), "slag")
    w.fill(k.cylinder((118, 12, 127), (118, 17, 127), 2.4), "basalt")

    # Hanging garnet crystal sheaves high on the pipe wall catch the lava glow.
    for a_deg, cy in ((25, 86), (115, 88), (210, 84), (310, 86)):
        a = np.radians(a_deg)
        cx_c = int(round(CX + 17.5 * np.cos(a)))
        cz_c = int(round(CZ + 17.5 * np.sin(a)))
        k.cluster(w, (cx_c, cy, cz_c), hue="red", height=9, count=4, down=True)

    # Regions: 0 inside the Smithy vault (z >= 134), 1 throughout the pipe.
    w.region[:] = 1
    w.region[(X >= 107) & (X <= 133) & (Z >= 134) & (Z <= 152)] = 0


def _ledge(w, center, top_y, rx, rz, depth=4, basin=True):
    """Build a solid basalt shelf hugging the pipe wall with an optional 3x3
    stone steam basin and adjacent ember vein.
    """
    cx, cz = center
    w.fill(k.cylinder((cx, top_y - depth, cz), (cx, top_y, cz), max(rx, rz)), "basalt")
    B(w, (cx - rx, top_y + 1, cz - rz), (cx + rx, top_y + 7, cz + rz), "air")
    B(w, (cx - rx + 1, top_y, cz - rz + 1), (cx + rx - 1, top_y, cz + rz - 1), "old_slab")
    if basin:
        # 3x3 recessed stone basin ready for water + ember steam column (+16 lift).
        B(w, (cx - 1, top_y, cz - 1), (cx + 1, top_y, cz + 1), "old_carved")
        B(w, (cx, top_y, cz), (cx, top_y, cz), "air")
        B(w, (cx, top_y - 1, cz), (cx, top_y - 1, cz), "ember")
        # Two extra ember blocks tucked to the side of the basin, clear of the sightline.
        B(w, (cx - 1, top_y + 1, cz - 3), (cx, top_y + 1, cz - 3), "ember")


def _entrances_and_ledges(w):
    """Carve the two opposite mid-pipe entrances (Still Sea y 50 west, Works
    y 46 east), connect them down to the Smithy quay (y 20), and step ledges
    every 12..15 blocks up to the topmost chimney ledge and sun.
    """
    # --- West entrance: from Still Sea (y 50, Lamp 1, start) ---
    k.gallery(w, [(95, 51, 120), (104, 51, 120)], width=5, height=5)
    B(w, (95, 50, 118), (104, 50, 122), "tidestone")
    B(w, (97, 51, 117), (97, 55, 123), "tidestone")
    B(w, (97, 51, 119), (97, 54, 121), "air")
    _ledge(w, (103, 120), top_y=50, rx=5, rz=5, depth=5, basin=False)
    # Extend Arrival ledge north along the west wall to 2x2 Steam Basin 1 at
    # (104..105, 49, 110..111) right beside Ledge 3's south lip so riding steam
    # (+16 -> y 66) steps straight onto y 63.
    B(w, (101, 47, 108), (107, 50, 118), "basalt")
    B(w, (102, 50, 109), (106, 50, 118), "old_slab")
    B(w, (101, 51, 108), (107, 62, 118), "air")
    # 2x2 Steam Basin 1 at (104..105, 49, 110..111) -> ~3x3 updraft up to y 66.
    B(w, (103, 50, 109), (106, 50, 112), "old_carved")
    B(w, (104, 50, 110), (105, 50, 111), "water")
    B(w, (104, 49, 110), (105, 49, 111), "ember")
    # Low backstop curb on the far edge of Basin 1 prevents walking off before steam lifts.
    B(w, (103, 51, 108), (106, 51, 108), "old_carved")
    B(w, (102, 51, 114), (102, 52, 115), "ember")
    # Brazier 1 beside arrival: carved pedestal topped with a burning ember.
    B(w, (106, 51, 122), (106, 51, 122), "old_carved")
    B(w, (106, 52, 122), (106, 52, 122), "ember")

    # --- East entrance: from Works (y 46, opposite) ---
    k.gallery(w, [(136, 47, 120), (145, 47, 120)], width=5, height=5)
    B(w, (136, 46, 118), (145, 46, 122), "sootbrick")
    for z in (118, 122):
        B(w, (141, 47, z), (141, 51, z), "pipes")
    B(w, (141, 51, 118), (141, 51, 122), "iron")
    _ledge(w, (137, 120), top_y=46, rx=5, rz=5, depth=5, basin=False)
    # Hidden side nook north of the works pipe (Mote 1).
    B(w, (139, 47, 114), (142, 50, 118), "air")
    B(w, (139, 46, 114), (142, 46, 117), "iron")

    # Curved gallery ledge wrapping around the south wall from Sea entry (y=50)
    # smoothly down to Works entry (y=46) so walking between both is continuous.
    for i in range(60):
        t = i / 59.0
        a = np.pi - t * np.pi
        x = int(round(CX + 18.0 * np.cos(a)))
        z = int(round(CZ + 18.0 * np.sin(a)))
        y = 50 - int(round(4 * t))
        B(w, (x - 2, y - 2, z - 2), (x + 2, y, z + 2), "basalt")
        B(w, (x - 1, y, z - 1), (x + 1, y, z + 1), "old_slab")
        B(w, (x - 1, y + 1, z - 1), (x + 1, y + 4, z + 1), "air")

    # Stepped basalt stair curving down the east/southeast wall from Works (y=46)
    # to the Smithy Quay (y=20, South).
    for step in range(27):
        y = 46 - step
        a = 0.05 + (step / 26.0) * 1.15   # East (0) -> South-East (1.2 rad)
        sx = int(round(CX + 17.8 * np.cos(a)))
        sz = int(round(CZ + 17.8 * np.sin(a)))
        B(w, (sx - 1, y - 2, sz - 1), (sx + 1, y, sz + 1), "basalt")
        B(w, (sx - 1, y, sz - 1), (sx + 1, y, sz + 1), "old_slab")
        B(w, (sx - 1, y + 1, sz - 1), (sx + 1, y + 4, sz + 1), "air")

    # --- Helical steam ledges (13..14 vertical blocks apart, 2..3 horizontal blocks) ---
    # Ledge 3 (Spring Ledge, y=63, NW->N, Lamp 2):
    # Catches Steam Basin 1 at (104, 63, 108) and curves east along north wall to
    # Steam Basin 2 at (123, 62, 104).
    for i in range(24):
        t = i / 23.0
        a = -2.42 + t * 1.05   # NW -> NNE
        sx = int(round(CX + 17.2 * np.cos(a)))
        sz = int(round(CZ + 17.2 * np.sin(a)))
        B(w, (sx - 2, 60, sz - 2), (sx + 2, 63, sz + 2), "basalt")
        B(w, (sx - 2, 63, sz - 2), (sx + 2, 63, sz + 2), "old_slab")
        B(w, (sx - 2, 64, sz - 2), (sx + 2, 70, sz + 2), "air")
    # Clean catch lip at (103..107, 63, 105..107) with a 1-block-lower step porch at z=108
    # so riding Steam Basin 1 lands cleanly even if stepping forward early.
    B(w, (103, 61, 105), (107, 63, 107), "old_slab")
    B(w, (103, 61, 108), (107, 62, 108), "old_slab")
    B(w, (103, 63, 108), (107, 70, 108), "air")
    B(w, (103, 64, 105), (107, 70, 107), "air")
    # Keep column directly above 2x2 Steam Basin 1 (104..105, 51..69, 110..111) open.
    B(w, (103, 51, 109), (106, 69, 112), "air")
    # Living spring high in a basalt crack at y=70 pouring down onto Ledge 3.
    B(w, (112, 69, 100), (116, 73, 103), "basalt")
    B(w, (113, 70, 101), (115, 72, 103), "air")
    B(w, (114, 70, 102), (114, 70, 102), "spring")
    B(w, (114, 64, 103), (114, 69, 103), "fall")
    # 2x2 Steam Basin 2 on Ledge 3's east end at (122..123, 62, 104..105) -> rises to y 79.
    B(w, (121, 61, 103), (124, 63, 106), "basalt")
    B(w, (121, 63, 103), (124, 63, 106), "old_carved")
    B(w, (122, 63, 104), (123, 63, 105), "water")
    B(w, (122, 62, 104), (123, 62, 105), "ember")
    # Brazier 2 on Ledge 3: same carved pedestal with a burning ember along the walk.
    B(w, (117, 63, 103), (117, 63, 103), "old_slab")
    B(w, (117, 64, 103), (117, 64, 103), "old_carved")
    B(w, (117, 65, 103), (117, 65, 103), "ember")
    # Crystal pocket beside the y=70 spring crack (Mote 3) reached by ropework.
    # Its floor leaves the side open at which one climbs.
    B(w, (103, 70, 105), (104, 70, 107), "old_slab")
    B(w, (103, 71, 105), (105, 73, 107), "air")
    B(w, (105, 64, 105), (105, 70, 107), "air")
    B(w, (104, 64, 106), (104, 70, 106), "ropework")

    # Ledge 4 (High Garnet Ledge, y=77, NE->E — 14 above Ledge 3):
    # Catches Steam Basin 2 at (125..128, 77, 103..107) and curves south along east wall
    # to 2x2 Steam Basin 3 at (135..136, 76, 125..126).
    for i in range(28):
        t = i / 27.0
        a = -1.18 + t * 1.56   # NNE -> ESE
        sx = int(round(CX + 17.2 * np.cos(a)))
        sz = int(round(CZ + 17.2 * np.sin(a)))
        B(w, (sx - 2, 74, sz - 2), (sx + 2, 77, sz + 2), "basalt")
        B(w, (sx - 2, 77, sz - 2), (sx + 2, 77, sz + 2), "old_slab")
        B(w, (sx - 2, 78, sz - 2), (sx + 2, 84, sz + 2), "air")
    # Clean catch lip beside Steam Basin 2 with a 1-block-lower catch porch at x=125.
    B(w, (126, 75, 103), (128, 77, 107), "old_slab")
    B(w, (125, 75, 103), (125, 76, 107), "old_slab")
    B(w, (125, 77, 103), (125, 83, 107), "air")
    B(w, (121, 64, 103), (124, 82, 106), "air")
    k.cluster(w, (137, 78, 114), hue="red", height=6, count=3)
    # 2x2 Steam Basin 3 on Ledge 4's south end at (135..136, 76, 125..126) -> rises to y 93.
    B(w, (134, 75, 124), (137, 77, 127), "basalt")
    B(w, (134, 77, 124), (137, 77, 127), "old_carved")
    B(w, (135, 77, 125), (136, 77, 126), "water")
    B(w, (135, 76, 125), (136, 76, 126), "ember")
    B(w, (136, 78, 122), (136, 78, 123), "ember")

    # Ledge 5 (Topmost Chimney Ledge, y=91, SE->SW — 14 above Ledge 4):
    # Catches Steam Basin 3 at (131..134, 91, 128..131) and curves west to Shard 12 and Sun.
    for i in range(28):
        t = i / 27.0
        a = 0.62 + t * 1.56    # SE -> SW
        sx = int(round(CX + 17.0 * np.cos(a)))
        sz = int(round(CZ + 17.0 * np.sin(a)))
        B(w, (sx - 2, 88, sz - 2), (sx + 2, 91, sz + 2), "basalt")
        B(w, (sx - 2, 91, sz - 2), (sx + 2, 91, sz + 2), "old_slab")
        B(w, (sx - 2, 92, sz - 2), (sx + 2, 98, sz + 2), "air")
    # No dark cracks between the ledge and the wall behind it: one fell 38 blocks through them.
    back = w.type[108:132, 138:143, 88:92]
    back[back == 0] = k.block("basalt")
    # Clean catch lip beside Steam Basin 3 with a 1-block-lower catch porch at x=133.
    B(w, (131, 89, 128), (132, 91, 131), "old_slab")
    B(w, (133, 89, 128), (134, 90, 131), "old_slab")
    B(w, (133, 91, 128), (134, 97, 131), "air")
    B(w, (134, 78, 124), (137, 96, 127), "air")
    _ledge(w, (112, 130), top_y=91, rx=6, rz=5, depth=4, basin=False)
    # Chimney running straight up into the ceiling above Shard 12.
    k.chimney(w, (111, 92, 131), 124, radius=2.6)
    B(w, (109, 92, 128), (114, 96, 134), "air")
    # Solid chimney wall behind the ladder going straight up, with a scratched
    # patch of stone and gravel reachable with a stretched arm from its top rung.
    B(w, (107, 92, 129), (108, 99, 133), "basalt")
    B(w, (108, 95, 130), (108, 98, 132), "stone")
    for gy, gz in ((95, 131), (96, 130), (96, 132), (97, 131), (98, 130)):
        B(w, (108, gy, gz), (108, gy, gz), "gravel")
    w.mark("prop", 109.15, 92, 131.5, model="ladder", yaw=0)
    # High garnet spur across from Ledge 5 (y=91, NE) for Mote 4.
    _ledge(w, (129, 111), top_y=91, rx=4, rz=4, depth=4, basin=False)

    # Narrow basalt bridge jutting from Ledge 5 (y=91) right up beside THE SUN (120, 95, 120)
    # so the player can place an ember directly touching the Sun cluster.
    for i in range(9):
        bx = 113 + i
        bz = 128 - i
        by = 91 + (i // 3)
        B(w, (bx - 1, by, bz - 1), (bx + 1, by, bz + 1), "basalt")
        B(w, (bx - 1, by + 1, bz - 1), (bx + 1, by + 4, bz + 1), "air")
    # Brazier 3 at the foot of the bridge on Ledge 5, and the empty matching
    # old_carved block set in the bridge floor directly beneath the star.
    B(w, (112, 91, 127), (112, 91, 127), "old_slab")
    B(w, (112, 92, 127), (112, 92, 127), "old_carved")
    B(w, (112, 93, 127), (112, 93, 127), "ember")
    B(w, (CX, 93, CZ), (CX, 93, CZ), "old_carved")
    # Spare ember blocks right on Ledge 5 in case the player didn't bring one up.
    B(w, (116, 92, 133), (117, 92, 133), "ember")

    # The Sun: red garnet crystal cluster + star hanging at (120, 95, 120) under the dome.
    w.fill(k.ellipsoid((CX, 97, CZ), (3.0, 2.8, 3.0)), "crystal_red")
    B(w, (CX, 95, CZ), (CX, 96, CZ), "star")
    # Hanging chain of basalt/iron suspending the sun from the vaulted ceiling.
    B(w, (CX, 99, CZ), (CX, 106, CZ), "iron")
    w.mark("sun", CX + 0.5, 95, CZ + 0.5, region=1)
    # What it waits for belongs on the empty brazier below it. Asked, it
    # points to one that is not empty.
    w.mark("signal", 112, 93, 127, number=81)


def _smithy(w):
    """Build the monumental Smithy on a wide basalt ledge over the lava glow
    at y 20 (South), gated by a grating door (signal 1) that opens with the sun.
    Inside: table-sized anvil, giant bellows, wall tongs, water trough, keepsake 7
    and the red garnet Heart.
    """
    # Outer viewing quay over the lava lake (y=20, z=127..133, x=111..129, Lamp 3).
    B(w, (111, 13, 127), (129, 20, 134), "basalt")
    B(w, (112, 20, 128), (128, 20, 133), "old_slab")
    B(w, (111, 21, 127), (129, 28, 133), "air")
    # Low lava-side iron balustrade overlooking the lava lake below.
    for x in (112, 116, 124, 128):
        B(w, (x, 21, 127), (x, 22, 127), "iron")
    B(w, (112, 21, 127), (128, 21, 127), "grating")
    # Stepping bridge down from the lava quay to the central slag island (Mote 2).
    B(w, (117, 17, 127), (119, 19, 127), "basalt")
    k.ladder(w, (118, 15, 126), 6, "ropework")

    # Smithy Hall carved deep into the south basalt wall (x=109..131, z=134..150, y=20..30).
    B(w, (108, 18, 134), (132, 31, 151), "sootbrick")
    B(w, (110, 21, 135), (130, 29, 149), "air")
    B(w, (110, 20, 135), (130, 20, 149), "old_tile")
    # High vaulted sootbrick ribs and wide arched grating doorway looking out at the lava.
    for z in (135, 140, 145, 149):
        B(w, (110, 28, z), (130, 29, z), "sootbrick")
    # Grating door (x=117..123, y=21..26, z=134) — opens when the Sun wakes (signal 1).
    # Keep wide iron grating bars so the player sees the anvil and heart inside.
    B(w, (117, 21, 134), (123, 26, 134), "grating")
    B(w, (116, 21, 134), (116, 27, 134), "old_pillar")
    B(w, (124, 21, 134), (124, 27, 134), "old_pillar")
    B(w, (116, 27, 134), (124, 27, 134), "old_carved")
    w.mark("signal", 120.5, 22.5, 134.5, number=1)

    # --- Giant smithy furniture (for large, careful hands) ---
    # 1. Table-sized Iron Anvil in center of forge (x=117..123, z=138..140, y=21..23):
    B(w, (118, 21, 138), (122, 21, 140), "beam")     # massive timber stump
    B(w, (119, 22, 139), (121, 22, 139), "iron")     # anvil waist
    B(w, (117, 23, 138), (123, 23, 140), "iron")     # wide table top
    B(w, (116, 23, 139), (116, 23, 139), "iron")     # tapered horn
    # 2. Blazing Hearth Forge & Giant Bellows on the west wall (x=110..114, z=137..144):
    B(w, (110, 21, 137), (113, 22, 141), "sootbrick")
    B(w, (111, 22, 138), (112, 22, 140), "ember")    # glowing forge coals
    B(w, (110, 25, 137), (113, 29, 141), "sootbrick")# forge hood
    # Giant hinged bellows feeding the hearth (z=142..146).
    B(w, (111, 21, 142), (111, 22, 142), "pipes")    # nozzle into forge
    B(w, (111, 21, 143), (113, 23, 146), "planks")
    B(w, (111, 22, 143), (113, 22, 146), "cloth_red")# pleated leather bellows
    # 3. Stone Water Trough for quenching on the east side (x=126..129, z=138..143):
    B(w, (126, 21, 137), (129, 22, 143), "old_slab")
    B(w, (127, 22, 138), (128, 22, 142), "water")
    # 4. Giant Iron Tongs hung on the east wall (x=130, y=23..27, z=139..142):
    B(w, (130, 23, 140), (130, 27, 140), "iron")
    B(w, (130, 23, 141), (130, 27, 141), "iron")
    B(w, (130, 25, 140), (130, 25, 141), "brass")    # pivot rivet
    B(w, (130, 27, 139), (130, 27, 142), "iron")     # curved jaws
    # Stone workbench holding keepsake 7 (small pan).
    B(w, (114, 21, 136), (116, 21, 136), "old_slab")
    B(w, (111, 26, 147), (111, 26, 147), "lantern")
    B(w, (129, 26, 147), (129, 26, 147), "lantern")

    # --- THE HEART: 5x7x5 garnet crystal at the back of the Smithy (120, 21..27, 146) ---
    w.fill(k.cylinder((120, 20, 146), (120, 21, 146), 3.6), "old_carved")
    B(w, (118, 22, 144), (122, 28, 148), "crystal_red")
    for dx_c in (-2, 2):
        for dz_c in (-2, 2):
            B(w, (120 + dx_c, 22, 146 + dz_c), (120 + dx_c, 28, 146 + dz_c), "air")
    B(w, (118, 28, 144), (122, 28, 148), "air")
    B(w, (119, 28, 145), (121, 28, 147), "crystal_red")
    B(w, (120, 23, 146), (120, 26, 146), "star_out")
    B(w, (120, 23, 144), (120, 25, 144), "glass")
    B(w, (117, 22, 144), (117, 22, 144), "lantern")
    w.mark("heart", 120.5, 22, 142.5, yaw=90)


def _marks(w):
    """Place start, exits, 3 lamps, shard 12, keepsake 7, 4 motes and flowers."""
    w.mark("start", 101.5, 51, 120.5, yaw=0)
    w.mark("exit",   96.5, 51, 120.5, world="still_sea")
    w.mark("exit",  143.5, 47, 120.5, world="works")
    w.mark("shard", 116.5, 92, 131.5, scene=12)
    w.mark("keepsake", 115.5, 22, 136.5, number=7)

    # Three lamps: Arrival ledge (y 51), Spring ledge (y 64), Smithy quay (y 21).
    w.mark("lamp", 104.5, 51, 117.5, yaw=0,   number=1, next=2, next2=3)
    w.mark("lamp", 110.5, 64, 104.5, yaw=45,  number=2, next=3)
    w.mark("lamp", 115.5, 21, 130.5, yaw=90,  number=3)

    # Flowers beside the lamps and the heart.
    for n, (x, y, z) in enumerate((
        (104, 51, 116), (111, 64, 104), (114, 21, 130), (122, 22, 143),
    ), 1):
        w.mark("flower", x + 0.5, y, z + 0.5, number=n)

    # Four motes: works alcove, lava stepping rock, spring crystal pocket, high garnet spur.
    for n, (x, y, z) in enumerate((
        (140, 47, 115),
        (111, 16, 118),
        (104, 71, 106),
        (129, 92, 111),
    ), 1):
        w.mark("mote", x + 0.5, y, z + 0.5, number=n)


def build():
    """Build The Ember inside its garnet volcanic pipe."""
    w = k.World("ember", seed=79)
    _pipe_and_lava(w)
    _entrances_and_ledges(w)
    _smithy(w)
    _marks(w)
    k.seal(w)
    return w
