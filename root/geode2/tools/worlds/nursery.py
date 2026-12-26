"""The Nursery: a giant child's bedroom (100x80x60) seen at mouse scale, inside an
opal geode. A bed like a hill with climbable folded blanket, a chair whose seat
is a roof, stair-like open drawers, house-sized building blocks, a rocking horse,
a walkable doll's house, a starry night window, an eight-piece ceiling mobile,
a bedside night-light sun, and the heart resting in a rocking chair by the window.
"""
import numpy as np
import worldkit as k

B = k.brick
X, Z = np.ogrid[:k.SIZE, :k.SIZE]
Y = k.Y

# Room interior bounds: x=70..170 (100), z=80..160 (80), y=20..80 (60).
X0, X1 = 70, 170
Z0, Z1 = 80, 160
Y0, Y1 = 20, 80

# Order of the eight colours matching the ceiling mobile (signal 60..67):
# can, oar, kite, box, bell, pan, blanket, ladder.
ORDER = (
    "cloth_green", "cloth_blue", "cloth_white", "cloth_yellow",
    "cloth_violet", "cloth_red", "cloth_orange", "cloth_black",
)

VIEWS = (
    ("01_door_hero",   120.5, 21, 154.0,  -90,  10),  # whole room: bed hill, mobile, window
    ("02_bed_hill",    120.5, 21, 134.0, -135,  14),  # giant bed, hanging blanket, night light
    ("03_bed_shelf",    85.5, 40, 101.0,  -90,  28),  # shelf with 8 places & faded dots
    ("04_mobile_up",   120.5, 36, 134.0,  -90,  36),  # eight sculptural hanging pieces overhead
    ("05_window_heart",138.5, 35, 115.5,    0,   4),  # rocking chair, opal heart, starry window
    ("06_dollhouse",   132.5, 21, 146.0,    6,  10),  # walkable doll's house & drawers
)


def _room_shell(w):
    """Fill the outer map with rind, carve the 100x80x60 bedroom in the middle,
    lay plank floorboards with a central patchwork rug, wainscot walls, giant
    south door with mouse-hole entry, and the starry night window on the east.
    Leave the ceiling as rind_opal (BF_SKY) so awakening the sun floods the room.
    """
    w.type.fill(k.block("rind_black"))
    # Opal rind lining around the room so ceiling emits daylight when Sun 1 wakes.
    B(w, (X0 - 4, Y0 - 4, Z0 - 4), (X1 + 4, Y1 + 4, Z1 + 4), "rind_opal")
    # Plaster walls on the 4 sides only; leave y=Y1+1 ceiling as rind_opal (BF_SKY).
    B(w, (X0 - 1, Y0, Z0 - 1), (X1 + 1, Y1, Z1 + 1), "plaster")
    B(w, (X0, Y0 + 1, Z0), (X1, Y1, Z1), "air")
    B(w, (X0, Y0, Z0), (X1, Y0, Z1), "planks")
    # Alternating floorboard seams give huge timber-plank scale.
    for x in range(X0, X1 + 1, 6):
        B(w, (x, Y0, Z0), (x, Y0, Z1), "palewood")
    # Woven patchwork rug in the middle of the room.
    B(w, (104, Y0, 108), (138, Y0, 138), "cloth_white")
    B(w, (106, Y0, 110), (136, Y0, 136), "cloth_orange")
    B(w, (110, Y0, 114), (132, Y0, 132), "cloth_yellow")
    B(w, (116, Y0, 120), (126, Y0, 126), "cloth_blue")
    # Baseboard wainscoting (y=21..27) and ceiling beams (y=79..80).
    for x in (X0 - 1, X1 + 1):
        B(w, (x, Y0 + 1, Z0), (x, Y0 + 7, Z1), "palewood")
        B(w, (x, Y0 + 8, Z0), (x, Y0 + 8, Z1), "beam")
    for z in (Z0 - 1, Z1 + 1):
        B(w, (X0, Y0 + 1, z), (X1, Y0 + 7, z), "palewood")
        B(w, (X0, Y0 + 8, z), (X1, Y0 + 8, z), "beam")
    for x in range(X0 + 14, X1, 18):
        B(w, (x, Y1 - 1, Z0), (x + 1, Y1, Z1), "beam")

    # Giant south bedroom door (x=108..132, y=21..62) with a mouse-hole entry.
    B(w, (108, Y0 + 1, Z1 + 1), (132, 62, Z1 + 1), "palewood")
    for x in (108, 120, 132):
        B(w, (x, Y0 + 1, Z1), (x, 62, Z1), "beam")
    for y in (36, 50, 62):
        B(w, (108, y, Z1), (132, y, Z1), "beam")
    # Giant brass doorknob towering high above the player.
    B(w, (128, 41, Z1 - 1), (130, 43, Z1), "brass")
    # Mouse-hole archway at floor level (exit back to underwood).
    B(w, (118, Y0 + 1, Z1), (122, Y0 + 5, Z1 + 4), "air")
    B(w, (118, Y0, Z1), (122, Y0, Z1 + 4), "planks")
    B(w, (117, Y0 + 1, Z1 + 1), (117, Y0 + 5, Z1 + 4), "old_brick")
    B(w, (123, Y0 + 1, Z1 + 1), (123, Y0 + 5, Z1 + 4), "old_brick")
    B(w, (117, Y0 + 6, Z1 + 1), (123, Y0 + 6, Z1 + 4), "old_carved")

    # Giant East Window with starry night sky box behind it (z=98..134, y=34..68).
    B(w, (X1 + 1, 34, 98), (X1 + 6, 68, 134), "air")
    B(w, (X1 + 6, 33, 97), (X1 + 7, 69, 135), "cloth_blue")
    B(w, (X1 + 1, 33, 97), (X1 + 6, 33, 135), "cloth_blue")
    B(w, (X1 + 1, 69, 97), (X1 + 6, 69, 135), "cloth_blue")
    B(w, (X1 + 1, 33, 97), (X1 + 6, 69, 97), "cloth_blue")
    B(w, (X1 + 1, 33, 135), (X1 + 6, 69, 135), "cloth_blue")
    # Twinkling stars set into the dark blue night sky beyond the glass.
    for sy, sz in ((42, 103), (58, 106), (48, 112), (63, 116), (39, 121),
                   (55, 125), (64, 130), (45, 131), (52, 101), (60, 119)):
        B(w, (X1 + 6, sy, sz), (X1 + 6, sy, sz), "star")
    # Glass panes & giant palewood mullions + deep walkable windowsill (y=34).
    B(w, (X1 + 1, 35, 99), (X1 + 1, 67, 133), "glass")
    for z in (98, 110, 122, 134):
        B(w, (X1, 34, z), (X1 + 1, 68, z), "palewood")
    for y in (34, 46, 57, 68):
        B(w, (X1, y, 98), (X1 + 1, y, 134), "palewood")
    B(w, (X1 - 3, 34, 97), (X1, 34, 135), "palewood")
    # Regions: 0 around rocking chair & heart, 1 everywhere else.
    w.region[:] = 1
    w.region[(X >= 142) & (X <= 168) & (Z >= 102) & (Z <= 128)] = 0


def _bed_and_sun(w):
    """The bed like a hill (x=72..112, z=81..114, mattress y=39), hanging folded
    blanket with climbable ropework hem, shelf over the bed (signal 60..67),
    and the bedside table with the night-light sun 26 blocks above the floor.
    """
    # Four massive corner bedposts & tall wooden headboard against north wall.
    for px in (72, 111):
        for pz in (81, 112):
            h = 54 if pz == 81 else 45
            B(w, (px, Y0 + 1, pz), (px + 2, h, pz + 2), "beam")
            B(w, (px, h + 1, pz), (px + 2, h + 1, pz + 2), "old_carved")
    B(w, (74, 34, 81), (110, 53, 82), "palewood")
    # Bed frame rails and open space underneath (with hidden Mote 1 beneath).
    B(w, (73, 29, 82), (112, 33, 113), "palewood")
    # Plump mattress (y=34..39) topped by a colourful patchwork quilt.
    B(w, (74, 34, 83), (111, 38, 112), "cloth_white")
    # Quilt patches on top surface y=39.
    for x in range(74, 112):
        for z in range(83, 113):
            patch = ((x - 74) // 6 + (z - 83) // 6) % 4
            col = ("cloth_orange", "cloth_yellow", "cloth_red", "cloth_white")[patch]
            w.type[x, z, 39] = k.block(col)
    # Soft white pillow hill near the headboard (z=83..92, y=40..43).
    w.fill(k.ellipsoid((92, 40, 87), (14, 3.6, 5.2)), "cloth_white")
    # Step down neatly from pillow to mattress.
    B(w, (78, 39, 92), (106, 39, 93), "cloth_white")

    # Hanging draped blanket folds falling off the south-east side of the bed
    # down to the floor, edged with climbable ropework along its hem.
    for z in range(113, 121):
        # Sweeping cloth cascade from y=39 at z=113 down to y=21 at z=120.
        top_y = max(21, 39 - int((z - 112) * 2.3))
        for x in range(84, 108):
            wave = int(round(1.4 * np.sin((x - 84) * 0.45)))
            hy = min(39, max(21, top_y + wave))
            B(w, (x, 21, z), (x, hy, z), "cloth_orange" if (x // 4) % 2 == 0 else "cloth_yellow")
    # Climbable ropework hem ribbon running cleanly from floor (y=21) up to bed top (y=39).
    for step in range(19):
        y = 21 + step
        z = 120 - (step * 7) // 18
        B(w, (95, y, z + 1), (97, y, z + 1), "ropework")
        B(w, (95, y, z + 2), (97, y, z + 2), "air")
    # Warm floor lantern beside the draped blanket hem so the bed climb is visible from the rug.
    B(w, (98, 21, 121), (98, 21, 121), "lantern")
    # Wide backed vertical ropework climb on the bed's east side (x=112, z=102..106);
    # the cloth valance behind it at x=111 stops players from walking through under the bed.
    B(w, (111, 21, 102), (111, 39, 106), "cloth_orange")
    B(w, (112, 21, 102), (112, 39, 106), "ropework")
    B(w, (113, 21, 102), (113, 40, 106), "air")
    # The frame of the bed ends beside it: whoever climbs at its very edge does not strike it.
    for z in (101, 107):
        B(w, (112, 29, z), (112, 33, z), "air")
    B(w, (113, 21, 101), (113, 21, 101), "lantern")

    # Shelf over the bed (y=48, z=83..86, x=76..98) reached via stairs up the pillow.
    B(w, (76, 48, 83), (98, 48, 86), "palewood")
    B(w, (76, 49, 83), (98, 55, 86), "air")
    # Climbable ropework & plank rungs on the headboard to reach the shelf cleanly.
    B(w, (76, 40, 84), (76, 48, 84), "ropework")
    B(w, (77, 40, 84), (77, 50, 84), "air")
    # Eight places, 1 apart (x=78,80,82,84,86,88,90,92), each with a faded dot
    # above it (y=52, recessed in headboard z=82) and signal 60..67.
    for i, col in enumerate(ORDER):
        sx = 78 + i * 2
        B(w, (sx, 48, 84), (sx, 48, 84), "old_slab")
        B(w, (sx, 52, 82), (sx, 52, 82), col)
        w.mark("signal", sx + 0.5, 49, 84.5, number=60 + i)
    # Asked what it waits for, the night light points at the shelf.
    w.mark("signal", 85, 50, 84, number=81)
    # Soft warm headboard sconces light the shelf slots and eight coloured dots clearly.
    for wx, wy in ((76, 51), (85, 54), (94, 51)):
        B(w, (wx, wy, 82), (wx, wy, 82), "old_window")

    # Bedside table (x=116..129, z=82..94, top y=42) carrying THE SUN (night light,
    # 26 blocks above floor -> y=46, under a translucent glass shade).
    for lx in (117, 128):
        for lz in (83, 93):
            B(w, (lx, 21, lz), (lx + 1, 41, lz + 1), "beam")
    B(w, (116, 42, 82), (129, 43, 94), "palewood")
    # Bridge from the bed (x=111, y=39) onto the bedside table (x=116, y=43).
    for i in range(5):
        B(w, (112 + i, 39 + i, 87), (112 + i, 39 + i, 90), "planks")
        B(w, (112 + i, 40 + i, 87), (112 + i, 45 + i, 90), "air")
    # Night-light lamp base (y=44..45), crystal_opal + star sun (y=46..48), glass shade (y=46..51).
    B(w, (121, 44, 87), (124, 44, 90), "brass")
    B(w, (122, 45, 88), (123, 45, 89), "old_pillar")
    B(w, (121, 46, 87), (124, 48, 90), "crystal_opal")
    B(w, (122, 46, 88), (123, 48, 89), "star")
    # Translucent conical glass lampshade surrounding the sun.
    for y, r in ((46, 4.0), (47, 3.8), (48, 3.5), (49, 3.2), (50, 2.8), (51, 2.3)):
        w.fill(k.shell(k.cylinder((122.5, y, 88.5), (122.5, y + 0.5, 88.5), r), 1.0), "glass")
    w.mark("sun", 122.5, 47, 88.5, region=1)


def _furniture_and_toys(w):
    """Build the chest of drawers (stair drawers), rocking chair with Heart,
    walkable doll's house, chair whose seat is a roof, rocking horse, and
    house-sized building blocks in all eight colours.
    """
    # --- 1. Chest of drawers (x=136..165, z=81..94, top y=48) ---
    # Pulled-out drawers form giant climbable stairs from floor to top.
    B(w, (136, 21, 81), (165, 48, 91), "palewood")
    B(w, (135, 48, 80), (166, 49, 92), "beam")
    drawers = [
        (22, 27, 92, 102),  # bottom drawer pulled way out
        (29, 34, 92, 99),   # 2nd drawer
        (36, 41, 92, 96),   # 3rd drawer
        (43, 47, 92, 94),   # top drawer
    ]
    for i, (y0, y1, z0, z1) in enumerate(drawers):
        B(w, (138, y0, z0), (163, y1, z1), "planks")
        # Fill drawer interior with neatly folded clothes 1 block below the rim
        # so open drawers look stuffed with linen and never trap a player.
        linen = ("cloth_white", "cloth_blue", "cloth_yellow", "cloth_orange")[i]
        B(w, (139, y0 + 1, z0), (162, y1 - 1, z1 - 1), linen)
        B(w, (139, y1, z0), (162, y1, z1 - 1), "air")
        # Brass drawer pulls + hanging climbable ropework tassels.
        B(w, (145, (y0 + y1) // 2, z1 + 1), (146, (y0 + y1) // 2, z1 + 1), "brass")
        B(w, (156, (y0 + y1) // 2, z1 + 1), (157, (y0 + y1) // 2, z1 + 1), "brass")
    # Clean climbable ropework strip climbing the front edge of the open drawers.
    B(w, (143, 21, 103), (143, 27, 103), "ropework")
    B(w, (143, 28, 100), (143, 34, 100), "ropework")
    B(w, (143, 35, 97),  (143, 41, 97),  "ropework")
    B(w, (143, 42, 95),  (143, 49, 95),  "ropework")
    # The linen in the top drawer lies in a pile there: a step from the rope to the top.
    B(w, (142, 47, 93), (145, 48, 93), "cloth_orange")
    B(w, (141, 47, 93), (146, 47, 93), "cloth_white")
    B(w, (142, 48, 93), (145, 48, 93), "cloth_orange")
    # Timber ruler bridge connecting Chest top (x=136, y=49) to Bedside table (x=129, y=43).
    for i in range(7):
        B(w, (135 - i, 48 - i, 87), (135 - i, 48 - i, 89), "planks")
        B(w, (135 - i, 49 - i, 87), (135 - i, 53 - i, 89), "air")

    # --- 2. Rocking chair by the window (Heart in seat y=35, Region 0) ---
    cx, cz = 154, 116
    # Curved wooden rockers on the floor (z=108..124, x=147 & 161).
    for rx in (147, 161):
        for dz in range(-9, 10):
            ry = 21 + (dz * dz) // 20
            B(w, (rx, ry, cz + dz), (rx + 1, ry + 1, cz + dz), "beam")
    # Four chair legs rising to the broad seat at y=34.
    for lx in (147, 161):
        for lz in (109, 123):
            B(w, (lx, 22, lz), (lx + 1, 34, lz + 1), "beam")
    # Seat platform (x=146..163, z=108..124, y=34) with quilted cushion.
    B(w, (146, 34, 108), (163, 34, 124), "palewood")
    B(w, (148, 34, 110), (161, 34, 122), "cloth_orange")
    # Tall slatted chair back facing the window (on the west side? Put back on
    # south side z=124 so sitting in it faces the bed/room and catches window light).
    B(w, (146, 35, 123), (147, 56, 124), "beam")
    B(w, (162, 35, 123), (163, 56, 124), "beam")
    B(w, (146, 55, 123), (163, 57, 124), "palewood")
    for sx in range(150, 161, 3):
        B(w, (sx, 35, 124), (sx, 54, 124), "palewood")
    # Armrests on west & east sides.
    for ax in (146, 162):
        B(w, (ax, 40, 109), (ax + 1, 41, 123), "palewood")
        B(w, (ax, 35, 110), (ax + 1, 39, 110), "palewood")
    # Draped shawl hanging off the north edge of the seat so the player climbs up.
    B(w, (152, 21, 107), (156, 34, 107), "cloth_violet")
    B(w, (154, 21, 106), (154, 34, 106), "ropework")
    # Plank step from rocking chair east armrest to the giant windowsill (x=167, y=34).
    B(w, (163, 34, 114), (167, 34, 117), "planks")
    # The Heart: 5x7x5 opal crystal resting in the rocking chair seat.
    B(w, (cx - 2, 35, cz - 2), (cx + 2, 41, cz + 2), "crystal_opal")
    for dx_c in (-2, 2):
        for dz_c in (-2, 2):
            B(w, (cx + dx_c, 35, cz + dz_c), (cx + dx_c, 41, cz + dz_c), "air")
    B(w, (cx - 2, 41, cz - 2), (cx + 2, 41, cz + 2), "air")
    B(w, (cx - 1, 41, cz - 1), (cx + 1, 41, cz + 1), "crystal_opal")
    B(w, (cx, 36, cz), (cx, 39, cz), "star_out")
    B(w, (cx, 36, cz - 2), (cx, 38, cz - 2), "glass")
    B(w, (cx - 3, 35, cz - 3), (cx - 3, 35, cz - 3), "lantern")
    w.mark("heart", cx + 0.5, 35, cz - 4.5, yaw=90)

    # --- 3. Walkable doll's house (SE corner: x=142..165, z=137..156) ---
    B(w, (142, 21, 137), (165, 33, 156), "plaster")
    B(w, (143, 21, 138), (164, 32, 155), "air")
    B(w, (142, 21, 137), (165, 21, 156), "old_tile")
    # Second floor inside doll's house (y=27) with interior ladder.
    B(w, (143, 27, 138), (164, 27, 155), "planks")
    B(w, (144, 27, 151), (147, 27, 154), "air")
    k.ladder(w, (144, 22, 154), 7, "ropework")
    # Pitched doll's house roof (y=34..42) with small dormer attic for Mote 3.
    for step in range(10):
        B(w, (141, 34 + step, 136 + step), (166, 34 + step, 157 - step), "old_roof")
    B(w, (143, 34, 138), (164, 39, 155), "air")
    B(w, (151, 33, 146), (154, 33, 149), "air")
    k.ladder(w, (154, 28, 149), 7, "ropework")
    # Player-scale front door (west face x=142) & bright windows.
    B(w, (142, 22, 145), (142, 25, 148), "air")
    for z in (141, 152):
        B(w, (142, 23, z), (142, 24, z + 1), "glass")
        B(w, (142, 29, z), (142, 30, z + 1), "glass")
    B(w, (153, 29, 137), (155, 30, 137), "glass")
    B(w, (160, 22, 142), (161, 22, 143), "lantern")
    w.mark("prop", 160.5, 22, 151.5, model="bed", yaw=180)
    w.mark("prop", 153.5, 22, 146.5, model="small_table")
    w.mark("prop", 152.5, 22, 148.5, model="stool")

    # --- 4. Chair whose seat is a roof (West side: x=73..90, z=120..136) ---
    for lx in (74, 88):
        for lz in (121, 134):
            B(w, (lx, 21, lz), (lx + 1, 34, lz + 1), "beam")
    B(w, (73, 34, 120), (90, 35, 136), "palewood")
    B(w, (73, 36, 120), (74, 54, 136), "palewood")
    B(w, (73, 53, 120), (75, 55, 136), "beam")
    # Slatted openings in chair back.
    for z in (123, 127, 131):
        B(w, (73, 38, z), (74, 51, z + 1), "air")
    # Leaning wooden plank ramp from floor up onto the chair seat.
    for i in range(14):
        B(w, (91 + i, 34 - i, 126), (91 + i, 34 - i, 129), "planks")

    # --- 5. Rocking horse (SW area: x=82..104, z=142..152) ---
    # Curved rockers (x=80..106, z=144 & 150).
    for rz in (144, 150):
        for dx in range(-12, 13):
            ry = 21 + (dx * dx) // 28
            B(w, (93 + dx, ry, rz), (93 + dx, ry + 1, rz), "beam")
    # Legs, barrel body, curved neck, toy-horse head, and yarn ropework tail.
    for lx in (85, 100):
        for lz in (145, 149):
            B(w, (lx, 22, lz), (lx + 1, 29, lz), "palewood")
    B(w, (84, 29, 145), (101, 34, 149), "palewood")
    B(w, (89, 34, 145), (96, 35, 149), "cloth_red")  # red saddle
    # Neck & head rising on east end (x=99..106, y=34..43).
    B(w, (99, 35, 146), (103, 40, 148), "palewood")
    B(w, (101, 40, 146), (107, 43, 148), "palewood")
    B(w, (105, 42, 145), (105, 42, 145), "basalt")   # eye
    B(w, (105, 42, 149), (105, 42, 149), "basalt")   # eye
    B(w, (101, 44, 146), (102, 45, 146), "palewood") # ear
    B(w, (101, 44, 148), (102, 45, 148), "palewood") # ear
    # Climbable ropework tail on west end (x=83, y=21..34, z=147).
    B(w, (83, 21, 147), (83, 34, 147), "ropework")

    # --- 6. Giant house-sized building blocks in the eight colours ---
    # Set off the central axis so stepping through the door frames the bed hill
    # and ceiling mobile cleanly.
    blocks_spec = [
        (96,  21, 134, 6, "cloth_green"),
        (103, 21, 136, 5, "cloth_blue"),
        (97,  27, 135, 5, "cloth_yellow"),   # stacked on green
        (128, 21, 130, 6, "cloth_red"),
        (134, 21, 126, 5, "cloth_violet"),
        (129, 27, 131, 5, "cloth_white"),    # stacked on red
        (122, 21, 102, 5, "cloth_orange"),
        (128, 21, 102, 5, "cloth_black"),
    ]
    for bx, by, bz, sz, col in blocks_spec:
        B(w, (bx, by, bz), (bx + sz - 1, by + sz - 1, bz + sz - 1), col)
        # Palewood timber edges frame them as children's alphabet blocks.
        for ex in (bx, bx + sz - 1):
            B(w, (ex, by, bz), (ex, by + sz - 1, bz), "palewood")
            B(w, (ex, by, bz + sz - 1), (ex, by + sz - 1, bz + sz - 1), "palewood")
        for ez in (bz, bz + sz - 1):
            B(w, (bx, by, ez), (bx + sz - 1, by, ez), "palewood")
            B(w, (bx, by + sz - 1, ez), (bx + sz - 1, by + sz - 1, ez), "palewood")
    # Small ropework strips on the two stacked towers for climbing up.
    k.ladder(w, (95, 21, 137), 12, "ropework")
    k.ladder(w, (127, 21, 133), 12, "ropework")


def _mobile(w):
    """Hang the giant ceiling mobile at (120, 58..78, 118) with eight sculptural
    block miniatures suspended in exact clockwise order:
    1 can (green), 2 oar (blue), 3 kite (white), 4 box (yellow),
    5 bell (violet), 6 pan (red), 7 blanket (orange), 8 ladder (black).
    """
    cx, cz = 120, 118
    # Central hanging stem & crossed palewood spreader arms at y=74 (radius 22).
    B(w, (cx, 73, cz), (cx, Y1, cz), "ropework")
    B(w, (cx - 22, 74, cz), (cx + 22, 74, cz), "palewood")
    B(w, (cx, 74, cz - 22), (cx, 74, cz + 22), "palewood")
    # Diagonal cross-braces to reach all 8 positions cleanly.
    for s in range(-15, 16):
        B(w, (cx + s, 74, cz + s), (cx + s, 74, cz + s), "palewood")
        B(w, (cx + s, 74, cz - s), (cx + s, 74, cz - s), "palewood")

    # Eight positions clockwise starting from North (-z) so reading round matches left-to-right.
    angles = [(-np.pi / 2) + i * (np.pi / 4) for i in range(8)]
    heights = (57, 55, 58, 55, 57, 55, 58, 55)
    # Soft lantern tucked in the mobile hub and lower stem illuminates the hanging miniatures.
    B(w, (cx, 72, cz), (cx, 72, cz), "lantern")
    B(w, (cx, 62, cz), (cx, 71, cz), "ropework")
    B(w, (cx, 61, cz), (cx, 61, cz), "lantern")
    for i, (ang, hy) in enumerate(zip(angles, heights)):
        px = int(round(cx + 21 * np.cos(ang)))
        pz = int(round(cz + 21 * np.sin(ang)))
        B(w, (px, hy + 2, pz), (px, 73, pz), "ropework")
        if i == 0:    # 1. Watering can (green)
            B(w, (px - 1, hy - 1, pz - 1), (px + 1, hy + 1, pz + 1), "cloth_green")
            B(w, (px + 2, hy, pz), (px + 3, hy + 1, pz), "iron")     # spout
            B(w, (px - 2, hy, pz), (px - 2, hy + 1, pz), "iron")     # handle
        elif i == 1:  # 2. Oar (blue)
            B(w, (px, hy - 4, pz), (px, hy + 2, pz), "palewood")
            B(w, (px - 1, hy - 4, pz), (px + 1, hy - 2, pz), "cloth_blue")
        elif i == 2:  # 3. Kite (white)
            B(w, (px, hy - 2, pz), (px, hy + 2, pz), "cloth_white")
            B(w, (px - 2, hy, pz), (px + 2, hy, pz), "cloth_white")
            B(w, (px - 1, hy - 1, pz), (px + 1, hy + 1, pz), "sailcloth")
            B(w, (px, hy - 5, pz), (px, hy - 3, pz), "ropework")
        elif i == 3:  # 4. Tool box (yellow)
            B(w, (px - 2, hy - 1, pz - 1), (px + 2, hy + 1, pz + 1), "cloth_yellow")
            B(w, (px - 1, hy + 2, pz), (px + 1, hy + 2, pz), "brass")
        elif i == 4:  # 5. Bell (violet)
            B(w, (px - 1, hy, pz - 1), (px + 1, hy + 1, pz + 1), "cloth_violet")
            B(w, (px - 2, hy - 1, pz - 2), (px + 2, hy - 1, pz + 2), "cloth_violet")
            B(w, (px, hy - 2, pz), (px, hy - 2, pz), "ivory")
        elif i == 5:  # 6. Fire pan (red)
            B(w, (px - 2, hy, pz - 2), (px + 2, hy, pz + 2), "cloth_red")
            B(w, (px - 1, hy + 1, pz - 1), (px + 1, hy + 1, pz + 1), "ember")
            B(w, (px + 3, hy, pz), (px + 5, hy, pz), "iron")
        elif i == 6:  # 7. Folded blanket (orange)
            B(w, (px - 2, hy - 1, pz - 1), (px + 2, hy + 1, pz + 1), "cloth_orange")
            B(w, (px - 2, hy, pz - 1), (px + 2, hy, pz + 1), "cloth_white")
        elif i == 7:  # 8. Ladder (black)
            B(w, (px - 1, hy - 3, pz), (px - 1, hy + 2, pz), "cloth_black")
            B(w, (px + 1, hy - 3, pz), (px + 1, hy + 2, pz), "cloth_black")
            for ry in (hy - 2, hy, hy + 2):
                B(w, (px, ry, pz), (px, ry, pz), "beam")


def _loose_colour_blocks(w):
    """Place the eight single coloured blocks to be gathered around the room,
    each in a memorable climbable spot (including one inside the doll's house).
    """
    spots = (
        ("cloth_green",  (92, 36, 147)),   # on the rocking horse saddle
        ("cloth_blue",   (168, 35, 112)),  # on the starry east windowsill
        ("cloth_white",  (155, 28, 144)),  # upstairs inside the doll's house
        ("cloth_yellow", (99, 32, 137)),   # atop the west building-block tower
        ("cloth_violet", (81, 36, 128)),   # on the chair whose seat is a roof
        ("cloth_red",    (150, 50, 86)),   # atop the tall chest of drawers
        ("cloth_orange", (100, 40, 102)),  # on the patchwork hill of the bed
        ("cloth_black",  (131, 32, 133)),  # atop the east building-block tower
    )
    for col, (x, y, z) in spots:
        B(w, (x, y, z), (x, y, z), col)


def _marks(w):
    """Place start, exit, 3 lamps, shard 13, keepsake 8, 4 motes and flowers."""
    w.mark("start", 120.5, 21, 155.5, yaw=-90)
    w.mark("exit",  120.5, 21, 158.5, world="underwood")
    w.mark("shard", 120.5, 21, 153.5, scene=13)
    w.mark("keepsake", 149.5, 35, 118.5, number=8)

    # Three lamps: near the door, atop the bed hill, and atop the chest of drawers.
    w.mark("lamp", 125.5, 21, 152.5, yaw=-90, number=1, next=2)
    w.mark("lamp", 104.5, 40, 106.5, yaw=-35, number=2, next=3)
    w.mark("lamp", 148.5, 50, 88.5,  yaw=155, number=3)

    # Flowers beside the lamps and the heart.
    for n, (x, y, z) in enumerate((
        (124, 21, 152), (103, 40, 106), (147, 50, 88), (153, 35, 111),
    ), 1):
        w.mark("flower", x + 0.5, y, z + 0.5, number=n)

    # Four motes: under the bed, high windowsill corner, doll's house attic, chair seat.
    for n, (x, y, z) in enumerate((
        (82, 21, 96),     # under the bed hill
        (168, 35, 130),   # far south end of the giant windowsill
        (158, 34, 146),   # doll's house attic
        (78, 36, 123),    # back corner of the roof-sized chair seat
    ), 1):
        w.mark("mote", x + 0.5, y, z + 0.5, number=n)


def build():
    """Build the Nursery inside its opal geode."""
    w = k.World("nursery", seed=73)
    _room_shell(w)
    _bed_and_sun(w)
    _furniture_and_toys(w)
    _mobile(w)
    _loose_colour_blocks(w)
    _marks(w)
    k.seal(w)
    return w
