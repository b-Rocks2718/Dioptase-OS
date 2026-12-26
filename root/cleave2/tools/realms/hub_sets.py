"""Common Ground. From the south the four lights in the glass point to a
single inhabited window over the north gate. The gallery on the west holds
the three paired doors and one door to the workshop. All thirteen passages
are three metres square. The story assigns their destinations.
"""
from carve import Place, SIDES
import kits
from kits import hub
from regions import region

LOW, HIGH = 7, 41
FLOOR, ROOF = 2, 22
HALL = LOW, LOW, FLOOR, HIGH, HIGH, ROOF
LIGHT = {"ice": (.017, .29, 1), "rose": (1, .115, .035),
         "teal": (.007, .82, .58), "green": (.14, 1, .015)}


def bay(side, a, depth, z, width, length, height):
    """A box along a wall. Depth increases outwards from the main wall plane."""
    edge = HIGH+depth if side in "ne" else LOW-depth-length
    if side in "ns":
        return a, edge, z, a+width, edge+length, z+height
    return edge, a, z, edge+length, a+width, z+height


def pool(c, side, a, distance, z, hue, power):
    """Wash the wall from a point measured inwards from its face."""
    x, y, _, _, _, _ = bay(side, a, -distance, z, 0, 0, 0)
    r, g, b = LIGHT[hue]
    c.add(f"glow {x} {y} {z} {r*power:g} {g*power:g} {b*power:g}")


def passage(c, number, side, a, z, depth=0):
    """Register the square sill behind a reveal, at the wall if it has no depth."""
    threshold = bay(side, a, depth, z, 3, 0, 3)
    hub.gate(c, side, threshold, number, "nowhere", 0)


def gateway(c, number, side, a, hue):
    """A pair of great fluted piers, two metres of lit reveal and the smaller gate beyond."""
    opening = bay(side, a, 0, FLOOR, 6, 2, 7)
    c.room(*opening, floor="hub_glass", ceil="hub_pier", walls="hub_ashlar")
    # The rear wall has a dark three-metre threshold at its centre. The jambs
    # are lit over the full height so the shafts run on into the mirror.
    c.side(*opening, side, "hub_pier")
    c.side(*bay(side, a+1, 0, FLOOR, 4, 2, 4), side, "hub_stone")
    passage(c, number, side, a+1.5, FLOOR, 2)
    across = "we" if side in "ns" else "sn"
    for i, edge in enumerate(across):
        c.side(*opening, edge, "hub_shaft_"+hue)
        start = a-2 if i == 0 else a+6
        # The west aperture fits directly beneath the gallery.
        if side != "w":
            c.fill(*bay(side, start, -1, FLOOR, 2, 1, ROOF-FLOOR), "hub_pier")
        front = -1 if side != "w" else 0
        band = start+1-i
        face = bay(side, band, front, FLOOR, 1, 1, 7)
        c.paint(*face, SIDES[side][0], "hub_shaft_"+hue)
        pool(c, side, start+1, 2.5, 3.4, hue, 10)
        pool(c, side, start+1, 2.25, 8.5, hue, 3.4)
    if side != "w":
        kits.patch(c, HALL, side, a, 9, a+6, 10, "hub_pier")
    pool(c, side, a+3, -.65, 6.2, hue, 9.5)


def return_door(c, number, side, a, hue):
    """A low, colour-keyed doorway beside the large opening in the same wall."""
    hole = bay(side, a, 0, FLOOR, 3, 1, 3)
    c.room(*hole, floor="hub_pier", ceil="hub_pier", walls="hub_stone")
    for jamb in ("we" if side == "n" else "sn"):
        c.side(*hole, jamb, "hub_shaft_"+hue)
    kits.patch(c, HALL, side, a+1, 5, a+2, 6, "hub_shaft_"+hue)
    pool(c, side, a+1.5, 1.3, 5, hue, 2.8)
    passage(c, number, side, a, FLOOR, 1)


# Centre of the lamp rail. The keepsakes light it in shelf order.
LAMPS = HIGH - .08, 39.5, FLOOR + 3.4


def last_door(c):
    """A plain door beside the shelf. It has eight small lamps instead of a colour."""
    _, middle, height = LAMPS
    a = int(middle - 1.5)
    hole = bay("e", a, 0, FLOOR, 3, 1, 3)
    c.room(*hole, floor="hub_pier", ceil="hub_pier", walls="hub_stone")
    kits.patch(c, HALL, "e", a, 5, a+3, 6, "hub_stone")
    c.prop("lamp_rail", *LAMPS, 180)
    c.add(f"glow {HIGH - 1.2} {middle} {height + .1} 1.3 .9 .54")
    passage(c, 13, "e", a, FLOOR, 1)


# In order along the gallery, then in order along the floor.
BRIDGES = {5: ("yield", "spin"), 6: ("spin", "halt"), 7: ("halt", "yield")}
COLOURS = {"yield": "rose", "spin": "green", "halt": "ice"}
# Decal ink is BGR with the high bit set for self-lit yarn and brass.
THREAD = {"rose": "856f", "green": "84f8", "ice": "8fc6"}
LANDING = {"rose": "834a", "green": "83a5", "ice": "8a74"}


def gallery(c):
    """The west stair rises eight metres to the paired inlays and the trailing cable."""
    hub.stairs(c, LOW, 9, FLOOR, 8, 3, "hub_ashlar")
    c.fill(LOW, 25, 9, 10, HIGH, 10, "hub_pier")
    c.add("glow 9 12 11 1.2 3 6")
    # The guest repaints only three marks per picture. Give the transom its
    # light first, before the long run of yarn, for arrivals on the gallery.
    for k in range(3):
        c.add(f"decal -x 31 7 {37.5+k} 13.5 when=workshop")
    for number in range(5, 9):
        pair = [COLOURS[who] for who in BRIDGES.get(number, ())]
        a = 25 + (number-5)*4
        mat = "hub_pier" if pair else "kernel_concrete"
        hole = bay("w", a, 0, 10, 3, 1, 3)
        c.room(*hole, floor=mat, ceil=mat, walls=mat, w="hub_stone")
        passage(c, number, "w", a, 10, 1)
        if pair:
            for i, hue in enumerate(pair):
                c.side(*hole, "sn"[i], "hub_"+hue)
                pool(c, "w", a+i*2+.5, 1.2, 12.8, hue, .28)
                # The rails continue the edge of a paper lamp across the landing.
                for k in range(3):
                    c.add(f"decal -x 30 7 {a-.1875+3.375*i} {10.5+k} ink={THREAD[hue]} when=pair{number}")
                    c.add(f"decal -z 30 {7.5+k} {a+.875+i*1.25} 10 rot=1 ink={LANDING[hue]} when=pair{number}")
            c.prop("gallery_" + "_".join(pair), 10, a+1.5, 10, 0, f"while=pair{number}")
        else:
            kits.patch(c, HALL, "w", a, 13, a+3, 14, mat)
            c.prop("trailing_cable", 7, 40.41, FLOOR)
            c.prop("gallery_workshop", 10, a+1.5, 10, 0, "while=workshop")
            c.add("glow 9 39 13.3 .62 .45 .24")


def lit_yarn(c, lane, hue, path, signal, wall=False, through=False):
    """Lay one lane of the braid through whole cells. The offset is from the
    centre to the left of travel, so a right turn takes the opposite radius.
    With through=True the next run or a lamp supplies the last square.
    """
    moves = []
    for (x, y), (u, v) in zip(path, path[1:]):
        if (x == u) == (y == v):
            raise ValueError(f"Gallery yarn needs one axis per run, got {(x, y)} to {(u, v)}")
        length = abs(u-x)+abs(v-y)
        dx, dy = (u-x)//length, (v-y)//length
        direction = ((1, 0), (0, 1), (-1, 0), (0, -1)).index((dx, dy))
        moves.extend((x+k*dx, y+k*dy, direction) for k in range(length))
    if not through:
        moves.append((*path[-1], moves[-1][2]))
    prev = moves[0][2]
    for x, y, out in moves:
        if out == prev:
            pic, rot = 24+lane, out
        elif (out-prev) % 4 == 1:
            pic, rot = 27+lane, prev
        else:
            pic, rot = 27+2-lane, (out+2) % 4
        face = "-x" if wall else "-z"
        at = f"7 {x+.5} {y+.5}" if wall else f"{x+.5} {y+.5} {FLOOR}"
        c.add(f"decal {face} {pic} {at} rot={rot} ink={THREAD[hue]} when={signal}")
        prev = out


def stair_threads(c):
    """Two threads meet under the bob and lead to their lamp. With three home
    they pass all three bridges and meet the cable over the workshop instead.
    """
    c.add("logic at=1,1,1 in=yield,spin,halt id=workshop")
    for n, (a, b) in BRIDGES.items():
        c.add(f"logic at=1,1,1 in={a},{b} id=pair{n}")
        c.add(f"logic at=1,1,1 in=pair{n},!workshop id=only{n}")

    climb = [(8, 2), (8, 4)]
    for y in range(10, 25, 2):
        climb.extend(((y, y//2-1), (y, y//2)))
    climb.extend(((24, 14), (25, 14)))
    for lane, (who, post) in enumerate((("yield", 22), ("spin", 26), ("halt", 29))):
        hue = COLOURS[who]
        signal = "up_"+who
        doors = [n for n, both in BRIDGES.items() if who in both]
        c.add(f"logic at=1,1,1 p0=2 in=pair{doors[0]},pair{doors[1]} id={signal}")
        floor = [(post, 25), (post, 20), (13, 20), (13, 8), (7, 8)]
        if who == "spin":
            c.add(f"decal -z 328 26.1 25.84 {FLOOR} ink={THREAD[hue]} when={signal}")
        lit_yarn(c, lane, hue, floor, signal)
        lit_yarn(c, lane, hue, climb, signal, wall=True, through=True)
        for n in doors + [8]:
            end = 26+4*(n-5)
            lit_yarn(c, lane, hue, [(25, 14), (end, 14), (end, 13)],
                     f"only{n}" if n != 8 else "workshop", wall=True, through=n == 8)


def high_window(c):
    """An enlarged silhouette tucked against the glass, clear of the balcony's rail."""
    c.fill(28, 35, 16, HIGH, HIGH, ROOF, "hub_ashlar")
    c.fill(34, 33, 16, 40, 35, 17, "hub_pier")
    c.pane(29, 35, 17, 34, 36, 21, frame="hub_pier")
    c.room(29, 36, 17, 34, 40, 21, floor="station_planks", ceil="hub_backlight",
           walls="station_planks", n="hub_backlight")
    c.prop("attic_window", 31.5, 36.64, 17, 0, "in=vacant")
    c.prop("balcony_rail", 37, 33.07, 17, 270, "size=6,.12,1 p7=1 in=woven")
    c.paint(35, 35, 17, 38, 36, 20, "-y", "hub_stone")
    c.prop("wall_lamp", 36.5, 35, 20.08, 270)
    c.add("glow 36.5 33.85 20.18 7.2 4.4 1.55")
    c.add("glow 31.5 33.46 17.6 1.7 .8 .3")
    hub.gate(c, "n", hub.sill(35, 35, 17, "n", 3, 3), 12, "nowhere", 0)


def join_threads(c):
    """Loose ends stop a few paces in from each gate. At a homecoming the
    same strand reaches the foot of its post. Only the last makes a scarf.
    """
    paths = {
        "idle": [(20.125, 5.5), (20.125, 10.5), (18.125, 10.5), (18.125, 25.5)],
        "yield": [(42.125, 25.5), (37.125, 25.5), (37.125, 22.5),
                  (22.125, 22.5), (22.125, 25.5)],
        "spin": [(5.125, 31.5), (12.125, 31.5), (12.125, 29.5), (26.125, 29.5), (26.125, 25.5)],
        "halt": [(23.125, 42.5), (23.125, 36.5), (30.125, 36.5), (30.125, 25.5)],
    }
    for who, route in paths.items():
        thread = [(x, y, FLOOR) for x, y in route]
        c.add(f"logic at=1,1,1 in=!{who} id=loose_{who}")
        kits.yarn(c, who, thread[:2], end=True, when="loose_"+who)
        kits.yarn(c, who, thread, when=who)
    c.add("logic at=1,1,1 in=idle,yield,spin,halt id=woven")
    c.prop("common_scarf", 24, 25.54, FLOOR, 0, "while=woven")


def homecoming(c):
    """Turn on the paper lights and their reflections only after the last arrival."""
    c.lit_by("woven")
    # The four sides carry the same hanging wire as the one over the scarf.
    # Keep it on the stone, below the high window on the north wall.
    for a in (12, 20, 28, 36):
        c.add(f"decal -y 308 {a} 7 16 scale=8 when=woven")
        c.add(f"decal -x 308 7 {a} 16 scale=8 when=woven")
    for a in (12, 34):
        c.add(f"decal +x 308 41 {a} 14 scale=10 when=woven")
        c.add(f"decal +y 308 {a} 41 13 scale=10 when=woven")
    for x in (12, 28, 36):
        c.add(f"decal -y 309 {x} 7 20 scale=4 when=woven")
    for x in (12, 24, 36):
        c.add(f"decal +y 309 {x} 41 10 scale=4 when=woven")
    for y in (12, 24, 34):
        c.add(f"decal -x 309 7 {y} 20 scale=4 when=woven")
        c.add(f"decal +x 309 41 {y} 18 scale=4 when=woven")
    # A scattered constellation over the four colours, repeated in the glass.
    for x, y, span in ((10, 10, 3), (15, 12, 2), (19, 9, 1), (24, 12, 5),
                       (30, 10, 2), (36, 14, 4), (39, 10, 1), (28, 17, 2),
                       (12, 20, 4), (17, 23, 2), (25, 22, 1), (33, 21, 3),
                       (37, 25, 2), (39, 30, 4), (35, 31, 2), (31, 28, 1),
                       (25, 29, 4), (21, 35, 2), (16, 32, 3), (10, 38, 2)):
        c.add(f"decal +z 309 {x} {y} 22 scale={span} when=woven")
    # Pools of amber on the bare masonry, with colder light in the corners.
    for x, y in ((12, 11), (26, 11), (37, 15), (37, 32), (31, 37), (13, 37), (11, 22)):
        c.add(f"glow {x} {y} 8 162 13 .12 2")
    for x, y, colour in ((13, 14, ".8 15 14"), (34, 15, "110 4 2"),
                         (13, 32, "25 27 .1"), (34, 31, "3 8 18")):
        c.add(f"glow {x} {y} 18 {colour} 2")
    for x, tint in ((18, "2 23 16"), (22, "21 3 1"), (26, "9 20 1"), (30, "2 8 21")):
        c.add(f"glow {x} 26.7 4.8 {tint} 2")
    c.add("glow 24 22 11 38 11 .3 2")
    c.add("glow 24 25 20 36 16 .6 2")
    c.add("glow 31 10 17 122 12 .1 2")
    c.add("glow 22.8 37.5 13 86 13 .1 2")


@region("hub_hall", "COMMON GROUND")
def hall():
    """The bench faces the four stations and the bare east wall at y=8..20, z=2..10."""
    c = Place("COMMON GROUND", 46, 48, 25, rock="hub_stone", detail=-1,
              exposure=1.2, ambient=(.011, .018, .037))
    c.room(*HALL, floor="hub_glass", walls="hub_ashlar", ceil="hub_stone")
    for side in "nesw":
        kits.patch(c, HALL, side, LOW, 2, HIGH, 3, "hub_stone")
        kits.patch(c, HALL, side, LOW, 19, HIGH, 22, "hub_stone")
    for number, (wall, a, hue) in enumerate((
            ("n", 21, "ice"), ("e", 22, "rose"), ("s", 18, "teal"), ("w", 29, "green")), 1):
        gateway(c, number, wall, a, hue)
    gallery(c)
    return_door(c, 9, "e", 32, "rose")
    return_door(c, 10, "w", 25, "green")
    return_door(c, 11, "n", 13, "ice")
    last_door(c)
    high_window(c)
    # The four brass rings are at x=18,22,26,30 on y=24.5. Leave their centres free.
    c.paint(16, 24, 1, 32, 25, 2, "+z", "hub_line")
    # Each lights up when the one it belongs to has come (tools/story_parts.py).
    for x, hue, who in zip((18, 22, 26, 30), ("teal", "rose", "green", "ice"), ("idle", "yield", "spin", "halt")):
        c.prop("post_"+hue, x, 25.8, FLOOR, 270, "in="+who)
        c.add(f"glow {x} 24.8 3.35 .86 .53 .23")
    join_threads(c)
    c.add("plumb_bob at=24,24.5,10 size=4,4,12 scale=2 p0=9.0")
    c.add("glow 24 22.7 10.6 13.2 8.9 3.8")
    c.add("glow 24 24.5 7 16.8 11.2 5")
    c.add("glow 24 24 19 6 13 30")
    kits.patch(c, HALL, "e", 8, 2, 20, 10, "hub_stone")
    hub.shelf(c, HIGH-.01, 36.5, FLOOR, 180)
    c.add("glow 39.85 36.5 4 .94 .75 .45")
    hub.bench(c, 12, 18.25, FLOOR, 0, width=3)
    homecoming(c)
    stair_threads(c)
    # Stay clear of the south pier through the full sweep of the title camera.
    c.add("start at=21,7.65,2 p0=78 p1=4")
    return c, """
wait 250
cam entry 21 7.65 3.6 78 1
go 24 19
go 20 24
go 14 18.25
cam bench 12.36 18.25 3.15 16 0
go 12 8
go 8.5 8
go 8.5 27
expect near 8.5 27 10 .4
go 8.5 37
cam gallery 9.4 37 11.6 -40 -9
go 8.5 39
expect near 8.5 39 10 .4
cam balcony 34.07 33.6 18.6 221 -45
expect ground
"""


# The lights keep their places even when somebody sits down at the table.
# The order is also their number in the story.
HERE_LIGHTS = (("idle", "teal", 7.52, 8.46, 277), ("yield", "rose", 7.52, 5.57, 80),
               ("spin", "green", 10.08, 8.46, 260), ("halt", "ice", 10.08, 5.57, 103))
HERE_SEAT = (8.8, 5.52, 2)


@region("hub_here", "HERE", music="AFTER", layers=255)
def here():
    """Daylight in the workshop. Seven places at the table, one drawn back."""
    c = Place("HERE", 15, 14, 8, exposure=1.05, ambient=(.012, .011, .018))
    box = 5, 3, 2, 12, 11, 6
    c.room(*box, floor="wheel_planks", walls="hotel_wallpaper", ceil="hotel_ceiling", e="hotel_sage")
    for side in "nsew":
        kits.patch(c, box, side, 3, 2, 12, 3, "hotel_walnut")
    for x in (5, 11):
        kits.patch(c, box, "n", x, 3, x+1, 6, "hotel_curtain")
    c.room(2, 6, 2, 5, 9, 5, floor="wheel_planks", walls="hotel_walnut", ceil="hotel_ceiling")
    hub.gate(c, "w", hub.sill(2, 6, 2, "w", 3, 3), 1, "nowhere", 0)
    c.add("start at=3,7.5,2 p0=0 p1=4")

    c.sky(1, (1.25, 1.76, 2.45), (1.83, 1.68, 1.52), ((-.15, 1, .21), (6.1, 4.2, 1.9), 2))
    c.room(6, 11, 3, 11, 12, 5, floor="station_snow", walls="station_iron",
           ceil="station_iron", n="sky")
    c.prop("morning_sash", 8.5, 10.98, 3, 270, "size=5,.09,2 p7=1")
    c.add("motes at=8.5,11.55,3 size=4.9,.85,1.95 p0=36 p1=1 p2=0xfed p3=135")
    c.prop("cutting_17", 6.41, 10.42, 2, 299, "size=.45,.45,1.2 p7=1")
    c.prop("spare_key", 5.04, 5.55, 3.38)
    c.prop("home_post", 11.96, 8.6, 3.68, 180)
    # Seven metres of wallpaper fit at 64 texels per metre. The four
    # half-em advances occupy 29 of the slip's 32 texels at minimum pen size.
    c.add("decal -y 307 6.5 3 3.5 scale=.5")
    em = 29/128
    c.write("-y", 6.5+em, 3, 3.50, "here", em, "322", face="kernel")
    c.write("-y", 6.5+em/4, 3, 3.32, "7", em, "322", face="kernel")

    c.prop("breakfast_rug", 8.8, 7, 2)
    c.prop("long_tea", 8.8, 7, 2, 0, "size=3.5,1.94,.79 p7=1")
    c.prop("breakfast_light", 8.8, 7, 5.97)
    c.prop("paper_flight", 7.5, 7.81, 4.05, 68, "scale=1")
    c.prop("idle_knitting", 7.01, 8.75, 2.02, 213)
    for who, hue, x, y, yaw in HERE_LIGHTS:
        c.prop(who+"_chair", x, y, 2, yaw, "size=.54,.5,1 p7=1")
        r, g, b = LIGHT[hue]
        c.add(f"glow {x} {y} 3.23 {r*.28:g} {g*.28:g} {b*.28:g}")
    c.prop("maker_at_tea", 10.99, 7, 2, 180, "size=.56,.56,1.4 p7=1")
    c.prop("wheel_at_tea", 8.87, 8.44, 2, 270, "size=.55,.55,1.35 p7=1")
    c.prop("last_chair", *HERE_SEAT, 90)
    c.add("""
glow 3.94 7.31 4.6 1 .58 .27
glow 8.8 7 4.18 2.6 1.65 .77
glow 5.79 5.49 3.98 .62 .36 .15
glow 11.38 8.42 4.04 .32 .17 .1
glow 6.68 3.79 3.9 .55 .31 .14
""")
    return c, """
wait 60
shot arrival
go 6 7.5
turn 0 -8
shot door
go 6 4.65
go 8.2 4.7
aim 8.8 5.52 2.4
use
wait 1300
expect event 1
expect event 2
expect event 3
expect event 4
expect sig seated
shot here
"""
