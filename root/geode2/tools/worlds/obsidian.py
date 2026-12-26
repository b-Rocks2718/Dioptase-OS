"""The Obsidian: an unlit black-glass geode with no sun and nothing that glows.
A 60-block straight passage of nightglass narrows down into a 70-wide hollow
containing a 1/3-scale empty copy of the island, and at its far end the true-size
house imported directly from worlds.island.home — darkened, with a stool and
forty white flowers before its door, a ladder leaning under a walled-up brick
hole, and an empty open-fronted 5x7x5 black crystal behind it.
"""
import numpy as np
import worldkit as k
from worlds.island.home import house as build_island_house

B = k.brick
X, Z = np.ogrid[:k.SIZE, :k.SIZE]
Y = k.Y

VIEWS = (
    ("01_passage",      120.5, 38,  34.0,   90,   0),  # 60-block narrowing black-glass passage
    ("02_mini_island",  113.5, 39,  94.0,   68,   2),  # emerging onto the 1/3-scale dark island
    ("03_house_hero",   120.5, 38, 130.0,   90,   4),  # hero: dark true-size house, stool & flowers
    ("04_house_inside", 120.5, 38, 146.5,   90,   2),  # cold interior, dark window, 8 empty consoles
    ("05_empty_heart",  120.5, 38, 158.0,   90,   6),  # open-fronted 5x7x5 empty black crystal
    ("06_walled_hole",  137.5, 38, 148.5,    0,  16),  # leaning ladder under old_brick walled hole
)


def _passage_and_hollow(w):
    """Carve the 60-block straight narrowing passage of nightglass (z 26..86)
    opening into the 70-wide dark hollow (z 86..170, x 85..155).
    """
    w.type.fill(k.block("rind_black"))
    # Outer nightglass lining around passage and hollow.
    B(w, (112, 34, 23), (128, 52, 87), "nightglass")

    # 60-block straight narrowing black-glass passage (z=26..86, floor y=37):
    # Starts 9 wide x 9 high at z=26 and narrows smoothly to 3 wide x 5 high at z=86.
    for z in range(26, 87):
        t = (z - 26) / 60.0
        half_w = int(round(4.2 - 3.1 * t))      # 4 -> 1 (width 9 -> 3)
        height = int(round(9.0 - 4.0 * t))      # 9 -> 5
        B(w, (120 - half_w, 38, z), (120 + half_w, 37 + height, z), "air")
        B(w, (120 - half_w, 37, z), (120 + half_w, 37, z), "nightglass")
    # Small side alcove halfway down the passage (for Mote 1).
    B(w, (122, 38, 51), (125, 41, 54), "air")
    B(w, (122, 37, 51), (125, 37, 54), "nightglass")

    # 70-wide oval/rounded hollow (x=85..155, z=86..170, floor y=37, ceiling ~72).
    # Keep ceiling as rind_black so nothing glows even if sky-lit.
    hollow = k.ellipsoid((120, 48, 128), (37, 25, 44))
    w.fill(k.ellipsoid((120, 48, 128), (40, 28, 47)), "nightglass")
    w.carve(hollow.mask() & (Y >= 38))
    # Solid nightglass mirror floor at y=36..37 across the whole hollow.
    floor_mask = hollow.mask()[:, :, 38]
    w.type[floor_mask, 36] = k.block("nightglass")
    w.type[floor_mask, 37] = k.block("nightglass")
    # Ensure passage mouth opens cleanly into the hollow at z=84..90.
    B(w, (119, 38, 84), (121, 42, 92), "air")
    B(w, (118, 37, 84), (122, 37, 94), "nightglass")

    # Regions: 1 in passage & miniature island, 0 around the house & empty crystal.
    w.region[:] = 1
    w.region[(X >= 108) & (X <= 132) & (Z >= 142) & (Z <= 168)] = 0


def _mini_island(w):
    """Sculpt a 1/3-scale empty copy of the player's island in nightglass, ash
    and cloth_black in the middle of the hollow (centred at 120, 37, 112).
    """
    cx, cz = 120, 112
    # Low island mound (~44 across) of solid nightglass topped with supported ash.
    d = np.hypot((X - cx) * 1.0, (Z - cz) * 1.15)
    mound = d <= 20
    h = np.where(d < 14, 38, 37)
    w.fill(mound[..., None] & (Y == 37), "nightglass")
    w.fill((d < 14)[..., None] & (Y == 38), "ash")
    # Clear central walkway across the miniature island (stopping before the
    # house yard at z=130 so all 40 flowers sit on flat y=37 black glass).
    B(w, (119, 38, 92), (121, 38, 128), "nightglass")

    # 1/3-scale Tower in the middle (120, 38..50, 111): radius 3, empty lantern room.
    w.fill(k.cylinder((120, 38, 111), (120, 46, 111), 2.8), "nightglass")
    w.carve(k.cylinder((120, 39, 111), (120, 45, 111), 1.6))
    B(w, (120, 39, 113), (120, 41, 114), "air")  # tiny empty doorway
    w.fill(k.cylinder((120, 47, 111), (120, 47.4, 111), 3.1), "cloth_black")
    for dx_p, dz_p in ((2, 0), (-2, 0), (0, 2), (0, -2)):
        B(w, (120 + dx_p, 48, 111 + dz_p), (120 + dx_p, 49, 111 + dz_p), "nightglass")
    w.fill(k.cylinder((120, 50, 111), (120, 50.4, 111), 2.6), "cloth_black")
    B(w, (120, 51, 111), (120, 53, 111), "nightglass")  # miniature broken ladder stub

    # 1/3-scale Hollow Tree Stump in the NW (108, 38..42, 105).
    w.fill(k.cylinder((108, 38, 105), (108, 42, 105), 2.6), "nightglass")
    w.carve(k.cylinder((108, 39, 105), (108, 43, 105), 1.4))

    # 1/3-scale Ring of 8 Standing Stones in the N (120, 38..40, 97), rotated by
    # pi/8 so the passage mouth opens cleanly between two framing stones.
    for i in range(8):
        a = (i + 0.5) * np.pi / 4.0
        sx, sz = int(round(120 + 4.5 * np.cos(a))), int(round(97 + 4.5 * np.sin(a)))
        B(w, (sx, 38, sz), (sx, 40, sz), "nightglass")

    # 1/3-scale East Headland Cliff (134..139, y=38..44, z=108..116, Mote 2 on top).
    w.fill(k.ellipsoid((135, 38, 112), (5, 6, 5)), "nightglass")
    B(w, (132, 43, 111), (136, 43, 113), "nightglass")
    B(w, (132, 44, 111), (136, 44, 113), "ash")
    # Stepped dark climb up the west flank of the mini headland to Mote 2.
    for s in range(6):
        B(w, (127 + s, 38 + s, 112), (128 + s, 38 + s, 113), "nightglass")

    # 1/3-scale Miniature Empty House in the south of the mini-island (118..122, z=123..126).
    B(w, (118, 38, 123), (122, 41, 126), "cloth_black")
    B(w, (119, 39, 123), (121, 40, 125), "air")
    B(w, (117, 42, 122), (123, 42, 127), "nightglass")
    B(w, (118, 43, 123), (122, 43, 126), "nightglass")


def _true_house_and_crystal(w):
    """Import and build the player's own true-size house from worlds.island.home,
    then extinguish every light inside it. Place the stool and forty white flowers
    before its door, the leaning ladder beneath a walled-up brick hole, and the
    empty open-fronted 5x7x5 black crystal behind the house.
    """
    # Ensure solid dark foundation under and around the house & rear crystal.
    B(w, (108, 36, 134), (134, 37, 168), "nightglass")
    B(w, (109, 38, 135), (133, 55, 167), "air")

    # Build the exact player house from island/home.py, keeping only its interior
    # furniture props and discarding island-specific lamp/mote/flower/signal marks.
    before = len(w.marks)
    build_island_house(w)
    kept = [m for m in w.marks[before:] if m.kind == "prop"]
    del w.marks[before:]
    w.marks.extend(kept)

    # Extinguish both lanterns so nothing glows: dark window, cold soot stove.
    B(w, (115, 40, 145), (115, 40, 145), "air")
    B(w, (125, 39, 151), (125, 39, 151), "soot")
    # Ensure zero glowing blocks remain anywhere inside the house bounding box.
    house_box = w.type[111:130, 142:159, 37:53]
    house_box[house_box == k.block("lantern")] = k.block("air")

    # Place where somebody sat for a long time looking at the dark house:
    # a stool at (120.5, 38, 137.5) surrounded by forty white flowers.
    w.mark("prop", 120.5, 38, 137.5, model="stool", yaw=90)
    # Arrange 40 flowers organically in concentric rings around the stool.
    n_fl = 0
    for ring_r, count, phase in ((1.6, 8, 0.2), (2.9, 12, 0.0), (4.3, 12, 0.25), (5.7, 8, 0.1)):
        for i in range(count):
            n_fl += 1
            a = phase + i * (2 * np.pi / count)
            fx = 120.5 + ring_r * np.cos(a)
            fz = 137.5 + ring_r * np.sin(a)
            w.mark("flower", fx, 38, fz, number=n_fl)

    # Leaning ladder on the east black-glass wall under a hole walled up with old_brick;
    # behind the bricks lies a shallow 3-deep niche with the scratched patch, a hand lamp,
    # and one fresh white flower.
    B(w, (145, 37, 144), (151, 54, 152), "nightglass")
    B(w, (135, 38, 144), (144, 52, 152), "air")
    B(w, (135, 37, 144), (144, 37, 152), "nightglass")
    # Recessed opening at climbable height (sill y=40, opening y=41..44, z=147..149)
    # plugged with old_brick at x=145.
    B(w, (145, 41, 147), (145, 44, 149), "old_brick")
    B(w, (145, 40, 146), (145, 40, 150), "old_carved")
    B(w, (145, 45, 146), (145, 45, 150), "old_carved")
    B(w, (145, 41, 146), (145, 44, 146), "old_carved")
    B(w, (145, 41, 150), (145, 44, 150), "old_carved")
    # Shallow 3-deep niche behind the bricks (x=146..148, y=41..44, z=147..149).
    B(w, (146, 41, 147), (148, 44, 149), "air")
    # Scratched patch of stone and gravel on the niche's back wall (x=149).
    B(w, (149, 41, 147), (149, 44, 149), "stone")
    for gy, gz in ((41, 148), (42, 147), (42, 149), (43, 148), (44, 147)):
        B(w, (149, gy, gz), (149, gy, gz), "gravel")
    w.mark("prop", 147.5, 41, 147.5, model="hand_lamp", yaw=210)
    w.mark("flower", 147.5, 41, 149.2, number=41)
    w.mark("prop", 144.85, 38, 148.5, model="ladder", yaw=180)

    # Behind the house: 5x7x5 black crystal (crystal_black), open at the front
    # (z=160 facing north), and completely empty — nobody is in it.
    cx, cz = 120, 162
    w.fill(k.cylinder((cx, 37, cz), (cx, 37.4, cz), 3.6), "old_carved")
    B(w, (cx - 2, 38, cz - 2), (cx + 2, 44, cz + 2), "crystal_black")
    # Facet outer corners and crown.
    for dx_c in (-2, 2):
        for dz_c in (-2, 2):
            B(w, (cx + dx_c, 38, cz + dz_c), (cx + dx_c, 44, cz + dz_c), "air")
    B(w, (cx - 2, 44, cz - 2), (cx + 2, 44, cz + 2), "air")
    B(w, (cx - 1, 44, cz - 1), (cx + 1, 44, cz + 1), "crystal_black")
    # Hollow empty center and open front face (z=160, y=38..42, x=119..121).
    B(w, (cx - 1, 38, cz - 2), (cx + 1, 42, cz + 1), "air")
    # Clear walkway around the back of the house to the empty crystal without
    # erasing island_house's own rear roof ladder at (113, 38..45, 157..158).
    B(w, (109, 37, 144), (111, 37, 164), "nightglass")
    B(w, (109, 38, 144), (111, 43, 164), "air")
    B(w, (112, 37, 157), (128, 37, 160), "nightglass")
    B(w, (115, 38, 157), (128, 44, 160), "air")
    B(w, (112, 38, 159), (115, 44, 160), "air")
    # The eaves are open round that ladder: one does not climb against their underside.
    B(w, (111, 44, 157), (115, 47, 159), "air")
    B(w, (113, 38, 157), (113, 45, 157), "ropework")
    # From inside the house one sees it through the window behind the sideboard.
    B(w, (119, 41, 156), (122, 42, 156), "glass")
    w.mark("heart", cx + 0.5, 38, cz - 2.5, yaw=90)


def _marks(w):
    """Place start, exit, 3 dark lamps, shards 14 & 15, and 3 motes. No sun."""
    w.mark("start", 120.5, 38, 28.5, yaw=90)
    w.mark("exit",  120.5, 38, 26.5, world="drift")
    w.mark("shard", 120.5, 39, 115.5, scene=14)
    w.mark("shard", 117.5, 38, 135.5, scene=15)

    # Three dark lamp posts along the quiet walk (58 m and 46 m apart).
    w.mark("lamp", 122.5, 38,  34.5, yaw=90, number=1, next=2)
    w.mark("lamp", 117.5, 38,  92.5, yaw=90, number=2, next=3)
    w.mark("lamp", 112.5, 38, 138.5, yaw=40, number=3)

    # Three motes: passage alcove, miniature headland cliff, dark house roof.
    for n, (x, y, z) in enumerate((
        (124, 38, 52),
        (134, 45, 112),
        (124, 49, 150),
    ), 1):
        w.mark("mote", x + 0.5, y, z + 0.5, number=n)


def build():
    """Build The Obsidian — nothing glows, no sun."""
    w = k.World("obsidian", seed=83)
    _passage_and_hollow(w)
    _mini_island(w)
    _true_house_and_crystal(w)
    _marks(w)
    k.seal(w)
    return w
