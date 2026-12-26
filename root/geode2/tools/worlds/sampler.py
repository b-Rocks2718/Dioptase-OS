"""Three hanging gardens around a split in the rock. Stand at the western
bridgehead and the street frames the eastern gate. The high watercourse, low
gorge and hollow watchtower give three different views back to that spot.
"""
import numpy as np
import worldkit as k

X, Z = np.ogrid[:k.SIZE, :k.SIZE]
Y = k.Y


def landscape(w):
    """A nearly level saddle carries the main route between two raised banks."""
    grain = k.heightmap(0, 4, scale=29, octaves=3, seed=w.seed)
    grade = np.clip((np.abs(Z-120)-8)/16, 0, 1)
    floor = k.smooth_floor(34+grade*grain)
    floor[132:205, 83:150] = 34
    floor[40:107, 57:101] = 34
    banks = k.strata((.09, -.045), [("mudstone", 7), ("slate", 2), ("cliff", 4)],
                     fault=lambda x, z: 4*(x > 119+6*np.sin(z/18)))
    k.cavern(w, floor=floor, material=banks,
             bands=[("green", 3), ("opal", 2), ("blue", 4), ("green", 5), ("black", 1)])
    # A few wide rings of opal follow the same fault through ceiling and
    # wall. Make their centres sparse enough to leave broad areas of green.
    u, v = k.domain(X, Z, strength=11, scale=38, seed=27)
    radius, cell = k.worley(u, v, scale=43, seed=31)
    fold = np.hypot(u-122, v-120) + 6*radius + 2*(cell % 2)
    rings = (abs(fold-83) < 1.4) | (abs(fold-89) < .65) | (abs(fold-107) < 1)
    rind = (w.type == k.block("rind_green")) & (Y > 63)
    faces = k.ceiling_faces(w) | k.wall_faces(w)
    k.paint(w, faces & rind & rings[..., None], "rind_opal")
    # Broad scalloped steps above the southern grove, and along the north wall.
    edge = np.hypot((X-125)*.87, Z-117)+grain
    north = (Z < 77) & (X > 108)
    south = (Z > 147) & (X > 101)
    for mask, level, rock in ((north, 75, "slate"), (south, 72, "mudstone")):
        # Taper the ends of a bench back into the valley.
        taper = np.clip((X-(108 if mask is north else 101)+grain*2)/34, 0, 1)
        h = np.minimum(69, 34+(edge-level)*.84*taper)
        k.terrace(w, h, step=5, material=rock, base=30,
                  mask=mask & (edge > level) & (h >= 35))
    # Leave the section along the central axis clear to see both bridgeheads.
    k.paint(w, k.top_faces(w) & (Y < 59) & (Y > 22) &
            np.isin(w.type, [k.block(n) for n in ("mudstone", "slate", "cliff")]), "moss")
    k.vein(w, (55, 18, 64), (152, 30, 172), "crystal_blue", "mudstone", (.03, .06))
    return floor


def gorge(w):
    """Give the ravine a changing width below the main span."""
    route = [(106, 67), (115, 88), (120, 120), (113, 148), (130, 174)]
    distance = k.curve_distance(route, X, Z)
    edge = distance + 2*k.noise(X, Z, scale=15, seed=19)
    edge += np.clip((Z-146)*.26, 0, 10)+np.clip((93-Z)*.27, 0, 9)
    bottom = np.rint(12+np.maximum(0, edge-5)*1.2+1.6*np.sin(Z/9))
    w.carve((edge[..., None] < 12) & (Y > bottom[..., None]) & (Y < 57))
    k.paint(w, k.top_faces(w) & (Y < 20) & (edge[..., None] < 10), "slate")
    k.cluster(w, (116, 11, 139), "blue", 14, 7)
    k.cluster(w, (118, 9, 94), "opal", 19, 5)
    k.ledge(w, [(130, 23, 109), (128, 23, 119), (127, 23, 131)], 7, 3, "slate")
    # A continuous rib reaches the rim outside the bridge's low headroom.
    k.ladder(w, (126, 12, 119), 12, "oldroot")
    k.brick(w, (125, 13, 123), (127, 25, 125), "air")
    k.ladder(w, (126, 13, 124), 12, "oldroot")
    k.brick(w, (128, 23, 125), (135, 23, 127), "slate")
    k.brick(w, (128, 24, 125), (132, 38, 127), "air")
    k.brick(w, (131, 19, 118), (132, 23, 125), "slate")
    k.ladder(w, (132, 24, 126), 12, "oldroot")

    k.bridge(w, (103, 34, 120), (137, 34, 120), width=7, sag=3)
    for x in (104, 136):
        for z in (116, 124):
            k.pillar(w, (x, 34, z), 6)
            k.brick(w, (x, 40, z), (x, 40, z), "lantern")


def waters(w):
    """A spring-fed shelf spills into two joined bowls beside the west road."""
    u, v = k.domain(X, Z, strength=7, scale=21, seed=11)
    bowl = np.minimum(np.hypot((u-72)*.78, v-79)-19, np.hypot(u-87, v-90)-13)
    bed = np.maximum(21, np.rint(34+bowl*.83))
    w.carve((bowl[..., None] < 0) & (Y > bed[..., None]) & (Y <= 57))
    w.fill((bowl[..., None] < 0) & (Y <= bed[..., None]) & (Y > bed[..., None]-3),
           k.surface_material(bed, "clay", "mudstone", "slate"))
    escape = k.lake(w, (74, 29, 79), 31, bounds=(37, 44, 108, 108))
    if escape:
        raise ValueError(f"west lake leaked at {escape}")
    # Cut a bluff with a sharp lip. The stream is two blocks below its banks.
    rim = 62 + np.rint(k.noise(X, Z, scale=14, seed=33)*6)
    rim = np.where(abs(X-71) < 5, 62, rim)
    shelf = ((X-78)**2/35**2 + (Z-49)**2/25**2 < 1) & (Z <= rim)
    bank = 55+np.clip((52-Z)//3, 0, 5)
    w.fill(shelf[..., None] & (Y >= 31) & (Y <= bank[..., None]), "slate")
    w.fill(shelf[..., None] & (Y == bank[..., None]), "mossrock")
    k.river(w, [(96, 57, 38), (84, 55, 44), (72, 53, 47), (68, 53, 54), (71, 53, 62)], 5)
    # End the rounded spline flush with the lip. Downhill edges are flowing.
    k.brick(w, (67, 32, 63), (75, 56, 65), "air")
    k.waterfall(w, (71, 53, 63), 31, 5)
    k.brick(w, (95, 57, 37), (95, 57, 37), "spring")
    k.brick(w, (93, 57, 35), (98, 57, 36), "slate")
    k.brick(w, (93, 57, 37), (94, 57, 37), "slate")
    k.brick(w, (96, 57, 37), (98, 57, 38), "slate")
    k.brick(w, (96, 57, 39), (98, 57, 40), "slate")
    for x, z, r in ((58, 71, 4), (87, 81, 3), (80, 84, 2), (64, 96, 3)):
        k.boulder(w, (x, 30, z), (r, r+1, r))
    k.cluster(w, (57, 32, 71), "blue", 11)
    k.stairs(w, [(101, 34, 83), (101, 55, 62)], 3)
    k.cluster(w, (53, 55, 49), "blue", 13, 5)
    k.root(w, [(102, 57, 44), (111, 65, 55), (100, 50, 68), (97, 34, 74)], 2, 1)
    k.ladder(w, (90, 33, 63), 23, "oldroot")
    k.brick(w, (44, 55, 43), (44, 57, 43), "mossrock")


def street(w):
    """An old paired arcade points through the town to a sealed eastern wall."""
    k.brick(w, (136, 34, 116), (200, 34, 124), "old_slab")
    k.brick(w, (136, 34, 119), (200, 34, 121), "old_tile")
    for x in range(142, 200, 8):
        k.brick(w, (x, 34, 116), (x, 34, 124), "old_carved")
    for z, loss in ((114, .34), (126, .56)):
        k.colonnade(w, (145, 35, z), (185, 35, z), 9, 7, loss)
    for i, x in enumerate((144, 159, 175, 189)):
        k.house(w, (x, 34, 130), (11, 6+i%2, 11), .22+i*.11, south=False)
    for x, damage in ((142, .27), (183, .62)):
        k.house(w, (x, 34, 98), (13, 8, 12), damage)
    k.wall(w, (145, 35, 144), (186, 35, 144), 5, .52)
    k.gateway(w, (195, 35, 114), (195, 35, 126), 15)
    k.arch(w, (141, 35, 115), (141, 35, 125), 11)
    k.tower(w, (168, 34, 97), height=29, radius=8)
    k.brick(w, (166, 34, 105), (170, 34, 119), "old_tile")
    k.rubble(w, (181, 40, 127), 24, 6)
    k.brick(w, (189, 35, 107), (190, 43, 113), "air")
    # Clear the old processional walk and open a way between fallen houses.
    k.brick(w, (143, 35, 117), (190, 38, 123), "air")
    for a, b in [((152, 35, 123), (152, 38, 129)), ((166, 35, 136), (170, 38, 141)),
                 ((184, 35, 96), (193, 39, 98)), ((191, 35, 128), (192, 39, 139))]:
        k.brick(w, a, b, "air")
    k.brick(w, (153, 35, 142), (156, 42, 146), "air")
    k.collapse(w, (134, 34, 90), (202, 72, 151))
    # A small brass inlay repeats at the four corners of the crossing.
    for turn, (x, z) in enumerate(((164, 116), (170, 116), (170, 122), (164, 122))):
        k.stamp(w, (x, 34, z), [["bbb", "b c", "b  "]],
                {"b": "brass", "c": "old_carved"}, turn, mirror=turn%2 == 1)


def grove(w, floor):
    """Give each family of caps a clearing and leave a path through their stems."""
    road = k.curve_distance([(43, 144), (69, 153), (87, 137), (87, 121), (104, 120)], X, Z)
    trail = (road < 2.4)[..., None] & (Y == floor[..., None]) & (w.type == k.block("moss"))
    w.fill(trail, "path")
    sites = (((X-72)/34)**2+((Z-154)/33)**2 < 1) & (road > 5)
    faces = k.top_faces(w) & sites[..., None] & (w.type == k.block("moss"))
    spots = []

    def grow(x, y, z):
        """Place taller, cooler caps in the back of the wood."""
        kind = "blue" if z > 163 else ("red" if x > 70 else "pale")
        h = int(w.rng.integers(11, 25))
        k.mushroom(w, (x, y, z), kind, h)
        spots.append((x, y, z))
    k.scatter(w, faces, .19, 10, grow)
    for x, y, z in spots[::3]:
        k.brick(w, (x+3, y+1, z), (x+3, y+1, z), "glowcap")
    for x, z in ((52, 116), (60, 124), (47, 132), (90, 106), (96, 101)):
        k.tree(w, (x, int(floor[x,z]), z), 13)
    k.root(w, [(40, 84, 147), (44, 64, 150), (58, 49, 147), (63, 32, 137)], 4, 1)
    k.root(w, [(79, 111, 155), (94, 84, 148), (83, 68, 145), (90, 58, 157)], 4, .9)


def galleries(w):
    """Reach the northern gallery through three lit windows and a switchback."""
    # The gallery needs rock around it, with a broad buttress to carry the stairs.
    k.brick(w, (137, 33, 43), (142, 55, 49), "slate")
    k.brick(w, (146, 34, 67), (152, 55, 73), "slate")
    w.fill(k.wedge((161, 34, 82), (163, 45, 71), "z"), "old_brick")
    w.fill(k.wedge((161, 34, 71), (150, 55, 73)), "old_brick")
    k.stairs(w, [(161, 34, 82), (161, 45, 71), (150, 55, 71)], 3)
    k.ledge(w, [(150, 55, 71), (145, 55, 58), (137, 55, 47)], 9, 4, "slate")
    path = [(137, 56, 47), (131, 56, 31), (141, 56, 19), (159, 56, 27), (177, 56, 47)]
    # The ledge disappears into a folded buttress with two unequal shoulders.
    shoulder = k.smooth_union(k.ellipsoid((141, 54, 26), (27, 24, 30)),
                              k.ellipsoid((169, 47, 33), (19, 26, 28)), 7)
    rock = k.warp(shoulder, lambda x,y,z: k.noise(x,y,z,scale=20,seed=31), 4)
    w.fill(rock, k.strata((-.12, .08), [("slate", 4), ("mudstone", 2), ("cliff", 5)]))
    k.erode(w, (k.X > 115) & (k.Z < 63) & (Y > 55) & (Y < 84))
    k.gallery(w, path, 7, 7)
    k.gallery(w, [(137, 56, 47), (145, 56, 59)], 7, 7)
    k.rooms(w, [(141, 56, 19), (159, 56, 27)], (8, 7, 8), [])
    k.chimney(w, (141, 56, 19), 78, 3)
    for x, z in ((141, 22), (157, 31), (174, 45)):
        k.gallery(w, [(x, 56, z-6), (x, 56, z+14)], 5, 6)
        k.pillar(w, (x, 56, z), 5)
        k.brick(w, (x, 61, z), (x, 61, z), "lantern")
    k.gallery(w, [(199, 35, 120), (213, 35, 120), (223, 35, 137), (208, 35, 156)], 7, 7)
    k.rooms(w, [(223, 35, 137), (208, 35, 156)], (9, 8, 8))
    k.cluster(w, (221, 35, 140), "opal", 7)


def crown(w):
    """Three concentric crystal rosettes identify the districts from far away."""
    suns = [(76, 80, "blue"), (165, 106, "opal"), (97, 164, "green")]
    centers = np.array([(x, z) for x, z, _ in suns])
    d = (X[..., None]-centers[:, 0])**2 + (Z[..., None]-centers[:, 1])**2
    w.region[:] = np.argmin(d, axis=2)+1
    roof_map = k.HEIGHT-np.argmax((w.type == 0)[:, :, ::-1], axis=2)
    for i, (x, z, hue) in enumerate(suns, 1):
        roof = int(np.flatnonzero(w.type[x, z] == 0)[-1])+1
        k.cluster(w, (x, roof, z), hue, 18, 9, down=True)
        for n in range(8):
            a = n*np.pi/4
            u, v = round(x+13*np.cos(a)), round(z+13*np.sin(a))
            h = int(roof_map[u, v])
            k.cluster(w, (u, h, v), hue, 11 if n%2 else 15, 3, down=True)
            k.brick(w, (u, h-9, v), (u, h-9, v), "star")
        w.fill(k.torus((x, roof-8, z), 12, 1.3), "crystal_"+hue)
        w.mark("sun", x+.5, roof-21, z+.5, region=i)
    for x, z, r in ((38, 105, 6), (65, 182, 5), (145, 173, 7), (189, 84, 6), (103, 63, 4)):
        air = np.flatnonzero(w.type[x, z] == 0)
        k.dripstone(w, (x, int(air[0])-1, z), int(air[-1])+1, r, "cliff", 13)
    for x, z, hue in ((42, 128, "green"), (140, 72, "opal"), (173, 164, "blue"),
                      (134, 183, "green"), (206, 109, "opal"), (86, 185, "blue")):
        h = int(np.flatnonzero(w.type[x, z] == 0)[0])-1
        k.cluster(w, (x, h, z), hue, 22, 7)


def build():
    """Compose the survey in geological order, then lay out the lamp circuit."""
    w = k.World("sampler", seed=17)
    w.mark("start", 85.5, 35, 120.5)
    floor = landscape(w)
    gorge(w)
    waters(w)
    street(w)
    grove(w, floor)
    galleries(w)
    crown(w)
    # A sheltered market platform on the southern benches gives a long view north.
    dais = k.prism([(157, 172), (169, 172), (175, 178), (175, 187),
                    (169, 193), (157, 193), (151, 187), (151, 178)], 31, 46)
    w.fill(dais, "old_brick")
    k.brick(w, (151, 34, 177), (151, 35, 177), "old_brick")
    w.fill(k.intersect(dais, k.slab(46, 46)), "old_tile")
    k.stairs(w, [(162, 34, 160), (162, 46, 172)], 3)
    drum = k.shell(k.cylinder((163, 47, 182), (163, 55, 182), 7), 1)
    doors = k.union(k.box((161, 47, 173), (165, 52, 191)),
                    k.box((155, 47, 180), (171, 52, 184)))
    w.fill(k.subtract(drum, doors), "old_carved")
    w.fill(k.torus((163, 56, 182), 7, 1.2), "brass")
    w.fill(k.capsule((163, 48, 182), (163, 51, 182), 1), "crystal_opal")
    k.seal(w)
    k.settle(w)
    posts = [(99, 35, 117), (143, 35, 123), (168, 35, 110), (168, 64, 97),
             (194, 35, 120), (151, 35, 148), (128, 24, 119), (83, 0, 140),
             (63, 0, 152), (64, 0, 103), (97, 35, 86), (82, 56, 59)]
    for number, (x, y, z) in enumerate(posts, 1):
        w.mark("lamp", x+.5, y or int(floor[x,z])+1, z+.5, number=number, next=number%12+1)
    return w
