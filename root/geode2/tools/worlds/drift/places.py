"""Landmarks, lamp links, wind zones, tiny off-path mote spires, flowers,
collectibles, exits and the 15 composed sightlines for the Drift.
"""
import worldkit as k
from .geo import floating_rock, blossom_tree, pennant_pole

B = k.brick

# Fourteen lamp posts numbered 1..14, keeping every fall recovery under ~10 s.
POSTS = (
    (33, 74, 118,   0, (11,)),        # 1: Arrival ledge
    (77, 63, 157, -45, (12,)),        # 2: Lift staging rock
    (102, 74, 148, 90, (4, 14, 10)),  # 3: Meadow of wind flowers (hub)
    (84, 78, 88, -135, (13,)),        # 4: High Garden blossom gate
    (106, 83, 55,  15, (6,)),         # 5: Blossom orchard
    (145, 78, 63,  70, ()),           # 6: Fan workshop
    (150, 63, 152, 15, (8, 10)),      # 7: The Dock
    (201, 65, 162, 140, (9,)),        # 8: The Net Loft
    (174, 68, 192, -60, ()),          # 9: The Lighthouse landing
    (122, 55, 131, 90, ()),           # 10: The Nest trapdoor porch
    (60, 74, 125,  80, (2,)),         # 11: First rock right behind the rope bridge
    (81, 75, 143, -60, (3, 4)),       # 12: Sun 1 Court lift landing
    (68, 83, 69,    0, (5,)),         # 13: Spilling Pool stair landing, beside the foot of the arch
    (115, 62, 155,  0, (7, 10)),      # 14: South Mast Overlook
)

# Fifteen composed views (foot-level x, y, z, yaw, pitch), kept clear of models
# and arranged to verify near, middle and far planes in dark, lit posts and day.
VIEWS = (
    ("01_arrival",     31.5, 74, 122.0,    4,  -6),  # rope bridge, Mast, distant Gate
    ("02_bridge",      44.5, 73, 122.5,   14,  -6),  # missing planks, blossom kite, Mast
    ("03_lift",        80.5, 63, 155.5,  -52,  14),  # tethered 6x5x2 lift, stratified rocks
    ("04_sun1_court",  80.5, 75, 137.5,  -62,  22),  # hovering 3-tied Sun 1 under bone ring
    ("05_meadow_whale",103.5, 74, 149.5,  76, -15),  # wind flowers, Whale at ~50 m, dome
    ("06_hg_stairs",   82.5, 78, 86.5,  -125,  10),  # floating air stairs to Spilling Pool
    ("07_pool",        64.5, 83, 66.5,  -135,  -8),  # spring basin, bone arch, cliff fall
    ("08_orchard",    101.5, 83, 58.0,    -5,   4),  # blossom orchard, flags, Workshop
    ("09_workshop",   145.5, 78, 57.5,   -85,   6),  # 3 fans & block-mural wall diagram
    ("10_sun2",       141.5, 78, 66.5,    50,  22),  # 9x3x7 rock on 2-thick neck & high ring
    ("11_dock_ship",  154.5, 63, 152.5,   32,  -4),  # wharf, crane, 7x9 ship, Lighthouse
    ("12_net_loft",   199.5, 65, 162.5,    8,   6),  # drying nets, warm loft, keepsake
    ("13_lighthouse", 174.5, 89, 196.5, -130, -10),  # Shard 7 roof panorama over whole Drift
    ("14_gate_arch",  174.5, 62, 134.0,  -45,  14),  # 30-high Gate arch & Sun 3 ring
    ("15_heart_room", 120.5, 95, 129.5,  -90,   4),  # 26-wide windowed Heart Room & Heart
)


def _offpath_spires(w):
    """Build three tiny isolated rocks off the main paths (all safely outside
    the whale's r=66..86 corridor) to hold visible distant motes.
    """
    # Mote 2 spire: south-west outer rock visible from Arrival and Meadow (r=97).
    floating_rock(w, (32, 162), top_y=66, rx=4, rz=4, depth=9,
                  spires=2, grass=True, float_veins=True, seed=60)
    B(w, (31, 66, 161), (33, 66, 163), "old_slab")
    B(w, (32, 67, 161), (32, 67, 161), "lantern")
    pennant_pole(w, (30, 67, 163), height=5, color="cloth_white", length=2)

    # Mote 6 spire: high blossom needle north-east of the Workshop (r=91).
    floating_rock(w, (176, 48), top_y=86, rx=4, rz=4, depth=9,
                  spires=1, grass=True, float_veins=True, seed=61)
    B(w, (175, 86, 47), (177, 86, 49), "old_slab")
    blossom_tree(w, (177, 87, 46), height=5, lean=(1, 0))

    # Mote 8 spire: tiny outer rock buoy between Net Loft and Gate (r=96).
    floating_rock(w, (214, 140), top_y=62, rx=4, rz=4, depth=9,
                  spires=2, grass=True, float_veins=True, seed=62)
    B(w, (213, 62, 139), (215, 62, 141), "old_slab")
    B(w, (214, 63, 141), (214, 63, 141), "lantern")
    pennant_pole(w, (212, 63, 140), height=5, color="cloth_orange", length=2)


def build(w):
    """Place start, lamps, flowers, motes, keepsake, shards, exits, wind zones
    and dark-corner spawners across the Drift.
    """
    _offpath_spires(w)
    w.mark("start", 28.5, 74, 120.5, yaw=0)

    for n, (x, y, z, yaw, links) in enumerate(POSTS, 1):
        kw = {"number": n}
        for i, target in enumerate(links):
            kw["next" if i == 0 else f"next{i+1}"] = target
        w.mark("lamp", x + 0.5, y, z + 0.5, yaw=yaw, **kw)

    # Six white flowers: at lamps 1, 3, 6, 8, 10 and beside the Heart.
    flowers = (
        (33, 74, 117),   # Lamp 1
        (101, 74, 148),  # Lamp 3
        (144, 78, 63),   # Lamp 6
        (201, 65, 161),  # Lamp 8
        (121, 55, 131),  # Lamp 10
        (121, 95, 123),  # Beside the Heart
    )
    for n, (x, y, z) in enumerate(flowers, 1):
        w.mark("flower", x + 0.5, y, z + 0.5, number=n)

    # Keepsake 3 (reel of string) in the Net Loft; Shard 6 right before the Lift, Shard 7 atop Lighthouse.
    w.mark("keepsake", 210.5, 66, 163.5, number=3)
    w.mark("shard", 83.5, 63, 155.5, scene=6)
    w.mark("shard", 172.5, 89, 199.5, scene=7)

    # Four exits: Arrival & Heart Room -> island; Gate pipe -> works;
    # High Garden ceiling old_seal -> obsidian.
    w.mark("exit", 21.5, 74, 120.5, world="island")
    w.mark("exit", 120.5, 94, 108.5, world="island")
    w.mark("exit", 176.5, 52, 120.5, world="works")
    w.mark("exit", 111.5, 103, 30.5, world="obsidian")

    # Dock mooring post (signal 2): recalls the Ship cleanly to the slipway.
    w.mark("signal", 167.5, 63, 153.5, number=2)

    # Ten motes: under Arrival, SW tiny spire, top of Sun 1 arch, behind pool
    # waterfall, high wind-perch above Orchard, NE tiny spire, under Dock wharf,
    # buoy spire between Loft & Gate, Gate arch crown, Mast east crow's-nest.
    motes = (
        (29, 66, 112),   # 1: under Arrival ledge
        (32, 67, 162),   # 2: tiny SW off-path spire
        (85, 97, 130),   # 3: atop Sun 1 bone arch
        (53, 77, 63),    # 4: alcove behind Spilling Pool waterfall
        (120, 96, 44),   # 5: high upward-wind blossom perch
        (176, 87, 48),   # 6: tiny NE off-path blossom needle
        (151, 56, 155),  # 7: hanging platform under Dock wharf
        (214, 63, 140),  # 8: tiny spire between Net Loft and Gate
        (195, 91, 120),  # 9: atop the Gate's 30-high arch crown
        (131, 81, 120),  # 10: Mast exterior crow's-nest balcony
    )
    for n, (x, y, z) in enumerate(motes, 1):
        w.mark("mote", x + 0.5, y, z + 0.5, number=n)

    # Wind zones: size=half-width, height=half-height, depth=half-length along yaw.
    # Keep the Orchard<->Workshop wind stream along z=61.5 so the z=55 stepping
    # stone remains cleanly passable in both directions (matching the Pool/Orchard arc).
    w.mark("zone", 81.5, 84, 60.5, yaw=0,   kind="wind", size=4, height=4, depth=13)
    w.mark("zone", 130.5, 82, 61.5, yaw=12, kind="wind", size=3, height=4, depth=7)
    w.mark("zone", 119.5, 89, 45.5, yaw=0,  flags=1, kind="wind", size=3, height=7, depth=3)
    w.mark("zone", 120.5, 48, 126.5, yaw=0, flags=1, kind="wind", size=3, height=7, depth=3)

    # Dimling spawners in dark pockets away from Arrival and lit posts.
    for x, y, z in ((206, 56, 118), (159, 82, 55), (118, 43, 126)):
        w.mark("spawner", x + 0.5, y, z + 0.5, kind=1, count=2)
