"""The way round IDLE's machine. Follow the amber door lights from the
lamp-lit lip of the pit, down through the shaft and into the workshop.
The last door leads back to the beginning in idle_sets.py.
"""
from carve import Place
from kits import idle, patch, yarn
from regions import region


def gate(c, x, y, z, side, number, there, their, name, style=0, also=""):
    """The end of a corridor 3 x 3 m: a gate, and before it a door that opens when
    what is behind it is there, and the signal `also` if one is given. x, y is the
    middle of the opening on the wall."""
    d = {"e": (1, 0), "w": (-1, 0), "n": (0, 1), "s": (0, -1)}[side]
    look = {"e": "+x", "w": "-x", "n": "+y", "s": "-y"}[side]
    c.add("gate at=%g,%g,%g dir=%s p0=%d p1=@%s p2=%d p3=1 size=3,3,0 id=%s" % (x, y, z + 1.5, look, number, there, their, name))
    wide = (0.3, 3, 3) if d[0] else (3, 0.3, 3)
    c.add("door at=%g,%g,%g size=%g,%g,%g in=%s p0=%d" % (x - 3 * d[0], y - 3 * d[1], z, *wide, name + "," * bool(also) + also, style))


def corridor(c, x0, y0, x1, y1, z, lamp=None):
    """Run warm light along wooden boards between the paired crystals."""
    box = (x0, y0, z, x1, y1, z+3)
    c.room(*box, floor="station_planks", ceil="kernel_wood", walls="hotel_sage")
    if x1-x0 == 3:
        patch(c, box, "up", x0+1, y0, x0+2, y1, "grate")
        sides, at = ("e", "w"), (y0+y1)//2
    else:
        patch(c, box, "up", x0, y0+1, x1, y0+2, "grate")
        sides, at = ("n", "s"), (x0+x1)//2
    for side in sides:
        patch(c, box, side, at-1, z, at+1, z+3, "kernel_wood")
        patch(c, box, side, at, z+2, at+1, z+3, "crystal")
    if lamp:
        c.lamps(*lamp, z + 3, "amber")


def edge(c, x0, x1, y, z):
    """Broken ochre line at the lip, narrow enough to see the cuttable floor."""
    for x in range(x0, x1):
        c.add(f"decal -z 23 {x+.5} {y} {z}")


def exit_door(c, x, y, z, side, puzzle):
    """The way out of a room, 2 x 3 m: a door that `puzzle` opens, and that stays
    open once somebody has been through it, with the invisible end behind it."""
    d = {"e": (1, 0), "w": (-1, 0), "n": (0, 1), "s": (0, -1)}[side]
    wide = (0.3, 2, 3) if d[0] else (2, 0.3, 3)
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    c.add("logic at=1,1,1 in=%s,solved p0=2 id=open" % puzzle)
    c.add("door at=%g,%g,%g size=%g,%g,%g in=open" % (x + 0.5 * d[0], y + 0.5 * d[1], z, *wide))
    c.add("done at=%g,%g,%g size=2,2,3 p1=1 id=over" % (x + 2.5 * d[0], y + 2.5 * d[1], z))


@region("p2_one_half", "ONE HALF")
def one_half():
    """The cleaver with one stone. The only white stone in reach is under one's
    feet, so the first cut is a hole one falls into."""
    c = Place("ONE HALF", 16, 34, 13, exposure=1.37, ambient=(.029, .035, .039))
    corridor(c, 6, 2, 9, 8, 4, (7, 6, 8, 7))
    lip = idle.room(c, 4, 8, 4, 12, 14, 10, seed=3, down="floor")
    pit = (4, 14, 2, 12, 20, 10)
    c.room(*pit, floor="void", walls="kernel_wood", ceil="kernel_wood")
    far = (4, 20, 6, 12, 25, 10)
    c.room(*far, floor="station_planks", walls="hotel_sage", ceil="kernel_wood")
    # The cleaver floats against the unbroken dark face of the far bank.
    # A band across both lips shows the breadth of the drop from either side.
    patch(c, pit, "n", 4, 2, 12, 6, "idle_far")
    patch(c, far, "down", 4, 20, 12, 21, "kernel_wood")
    edge(c, 4, 12, 13.56, 4)
    edge(c, 4, 12, 13.82, 4)
    edge(c, 4, 12, 20.2, 6)
    for side in ("w", "e"):
        patch(c, lip, side, 12, 4, 14, 10, "station_planks")
        patch(c, pit, side, 14, 2, 20, 4, "crystal")
        patch(c, pit, side, 14, 4, 20, 5, "grate")
        patch(c, pit, side, 19, 5, 20, 10, "pipes")
        patch(c, far, side, 20, 6, 21, 10, "station_planks")
        patch(c, far, side, 20, 7, 21, 8, "crystal")
    idle.window(c, "w", 4, 15, 5, 4, 3)
    patch(c, far, "n", 6, 6, 10, 10, "kernel_wood")
    patch(c, far, "n", 10, 7, 12, 10, "station_planks")
    idle.shade(c, 5.6, 11.43, 10)
    idle.shade(c, 10.6, 11.43, 10)
    c.prop("counted_days", 11.99, 11, 5.05, 180)
    c.prop("woven_mat", 5.63, 22.64, 6)
    c.prop("visitor_gallery", 5.51, 24.98, 7, 270)
    c.add("glow 5.82 23.56 8.24 3.8 2.33 1.33")
    yarn(c, "idle", [(8.5, 2.5, 4), (8.5, 8.5, 4), (11.5, 8.5, 4)], knit=True)
    yarn(c, "idle", [(12, 8.5, 4.5), (12, 8.5, 8.5), (12, 21.5, 8.5),
                     (12, 21.5, 6.5)], "+x", knit=True)
    yarn(c, "idle", [(11.5, 21.5, 6), (8.5, 21.5, 6), (8.5, 31.5, 6)], knit=True)
    idle.doorway(c, 7, 25, 6, "n")
    corridor(c, 6, 26, 9, 32, 6, (7, 29, 8, 30))
    c.lamps(7, 22, 9, 23, 10)
    c.add("""
glow 8 11.5 5.16 .22 2.9 2.45
glow 11.64 22.5 7 1.95 .86 .11
start at=7.5,3.4,4 p0=90 p1=1
tool at=7.2,11.5,4 p0=1 ev=1
cleft at=12,22.5,7 dir=+x p0=1
trigger at=8,22.5,6 size=7,4,3 ev=2
""")
    gate(c, 7.5, 2, 4, "s", 1, "idle_loop", 1, "g1")
    gate(c, 7.5, 32, 6, "n", 2, "p3_two_halves", 1, "g2")
    exit_door(c, 8, 25, 6, "n", "there")
    c.add("trigger at=8,22.5,6 size=8,5,3 id=there")
    c.prop("plant", 11.2, 13.1, 4, 50, "scale=1")
    c.prop("mended_stool", 4.78, 13.25, 4, 30)
    c.prop("cup", 4.78, 13.25, 4.49, 155)
    c.prop("plant", 4.48, 9.12, 4, 12)
    c.prop("plant", 11.32, 24.28, 6, 70, "scale=1")
    c.add("motes at=8,16.5,2.5 size=6.5,4,3.8 p0=35 p2=0xBDA")
    return c, """
wait 5
cam lip 8 11.35 5.6 90 -21
cam threshold 7.5 6.65 5.6 85 -4
cam a 8 8.6 5.6 90 -5
go 7.5 9
wait 20
shot first
go 7.2 11.4
wait 10
turn 90 -55
shot tool
aim 8 12.8 4
fire 0
wait 20
expect linked
shot cut
go 8 12.6
until near 9.5 22.5 6 2.5
until ground
wait 10
shot over
cam return 8.9 22.4 7.6 264 -17
expect event 2
go 8 23.5
go 8 27.8
expect done
"""


def well(c):
    """Follow the two vertical pairs of guides from the glass at the crown
    to the bottom. Each passing metre of grating marks another four-metre fall.
    """
    box = (4, 11, 2, 12, 20, 18)
    c.room(*box, floor="floor", walls="hotel_sage", ceil="kernel_wood")
    for side in ("w", "e"):
        for y, pipe in ((12, 13), (17, 17)):
            patch(c, box, side, y, 2, y+2, 18, "station_planks")
            patch(c, box, side, pipe, 2, pipe+1, 18, "pipes")
        for z in (4, 8, 12, 16):
            patch(c, box, side, 11, z, 20, z+1, "grate")
            for u in (12, 18):
                patch(c, box, side, u, z-1, u+1, z+1, "crystal")
        patch(c, box, side, 15, 3, 16, 4, "lamp")
    patch(c, box, "s", 4, 2, 12, 6, "plain")
    patch(c, box, "s", 4, 6, 12, 7, "grate")
    patch(c, box, "n", 4, 8, 12, 9, "grate")
    for x in (5, 10):
        patch(c, box, "n", x, 2, x+1, 8, "kernel_wood")
        patch(c, box, "n", x, 3, x+1, 4, "amber")
        patch(c, box, "n", x, 7, x+1, 8, "crystal")
    # From the entrance, over the ceiling, down one ledge and up the other.
    # Keep the hem clear of the high white wall and both landing surfaces.
    yarn(c, "idle", [(12, 8.5, 10.5), (12, 8.5, 17.5)], "+x", knit=True)
    yarn(c, "idle", [(11.5, 8.5, 18), (4.5, 8.5, 18)], "+z", knit=True)
    yarn(c, "idle", [(4, 8.5, 17.5), (4, 8.5, 16.5), (4, 14.5, 16.5),
                     (4, 14.5, 8.5)], "-x", knit=True)
    for x, y, z, look in ((4, 14.5, 8, "-x"), (12, 16.5, 12, "+x")):
        c.prop("scarf_shelf", x, y, z, 0 if x == 4 else 180)
        yarn(c, "idle", [(x, y, z-2.5), (x, y, 2.5), (x, 19.5, 2.5)], look, knit=True)
    yarn(c, "idle", [(4.5, 20, 2.5), (11.5, 20, 2.5)], "+y", knit=True)
    yarn(c, "idle", [(12, 16.5, 12.5), (12, 16.5, 14.5), (12, 21.5, 14.5),
                     (12, 21.5, 9.5)], "+x", knit=True)
    c.prop("visitor_gallery", 8, 19.99, 3.09, 270)
    c.add("glow 8 18.74 4.3 3.15 2.28 1.22")
    for x in (5.8, 10.2):
        idle.shade(c, x, 14.5, 18)

    # The ceiling is the other target for the eye when looking back up.
    for j, row in enumerate(("..====..", ".=C==C=.", "=CLCCLC=", "==C..C==",
                             "==C..C==", "=CLCCLC=", ".=C==C=.", "..====..")):
        for i, tile in enumerate(row):
            if tile != ".":
                patch(c, box, "up", 4+i, 12+j, 5+i, 13+j, tile)
    c.add("""
glow 8 15.95 3.45 .06 .42 .96
glow 8 11.8 4 2.3 2.6 3
glow 8 8.95 15 3.5 3.9 4.2
glow 5.05 9.5 12.5 2.4 2.9 3.1
""")


@region("p3_two_halves", "TWO HALVES")
def two_halves():
    """The second stone lies at the bottom of a shaft. Up again is easy; across
    takes a fall."""
    c = Place("TWO HALVES", 16, 31, 22, exposure=1.30, ambient=(.024, .032, .036))
    corridor(c, 6, 2, 9, 8, 10, (7, 6, 8, 7))
    near = idle.room(c, 4, 8, 10, 12, 11, 18, "shaft", seed=2, down="station_planks",
                     keep=[("s", 5, 13, 11, 17, "plain"), ("w", 8, 11, 11, 14, "plain")])
    patch(c, near, "down", 4, 10, 12, 11, "grate")
    well(c)
    far = (4, 20, 9, 12, 23, 18)
    c.room(*far, floor="station_planks", walls="hotel_sage", ceil="kernel_wood")
    patch(c, far, "down", 4, 20, 12, 21, "grate")
    patch(c, far, "n", 6, 9, 10, 14, "kernel_wood")
    edge(c, 4, 12, 10.8, 10)
    edge(c, 4, 12, 20.2, 9)
    c.prop("counted_days", 5.5, 22.99, 10, 270)
    c.add("glow 6 21.7 11.3 4.45 2.84 1.34")
    yarn(c, "idle", [(8.5, 2.5, 10), (8.5, 8.5, 10), (11.5, 8.5, 10)], knit=True)
    yarn(c, "idle", [(11.5, 21.5, 9), (8.5, 21.5, 9), (8.5, 28.5, 9)], knit=True)
    patch(c, far, "n", 7, 12, 9, 13, "amber")
    idle.doorway(c, 7, 23, 9, "n")
    corridor(c, 6, 24, 9, 29, 9, (7, 26, 8, 27))
    c.add("""
start at=7.5,3.4,10 p0=90 p1=2
tool at=8,16,2 p0=2 ev=1
""")
    gate(c, 7.5, 2, 10, "s", 1, "p2_one_half", 2, "g1")
    gate(c, 7.5, 29, 9, "n", 2, "p4_you_first", 1, "g2")
    exit_door(c, 8, 23, 9, "n", "there")
    c.add("trigger at=8,21.5,9 size=8,3,4 id=there ev=2")
    c.prop("plant", 4.78, 21.96, 9, 45, "scale=1")
    c.prop("mended_stool", 11.3, 9.91, 10, 64)
    c.prop("watering_can", 11.2, 8.58, 10, 138)
    for x, y, z, yaw in ((4.02, 15.5, 7.5, 0), (11.98, 15.5, 11.5, 180)):
        c.prop("long_shelf", x, y, z, yaw)
        c.prop("plant", x + (.31 if yaw == 0 else -.31), y+.72, z+.5, 35)
    c.add("motes at=8,15.5,2.5 size=5,6,14 p0=76 p1=1 p2=0xBCD p3=125")
    return c, """
wait 5
cam threshold 7.5 7.8 11.6 88 -9
go 7.5 9.5
wait 10
shot top
cam fall 8 10.82 11.6 90 -57
cam shelf 7.9 13.26 8.2 150 -12
cam sketches 8 17.55 3.6 90 0
cam stone 8 12.5 3.6 90 -9
go 8 12.5
until ground
go 8 16
wait 10
shot bottom
cam crown 8 16 3.6 90 85
cam climb 8.75 18.4 3.6 248 39
# up again: beside the ledge, and here at the foot of the wall
go 9 18.8
aim 4 9.5 12.5
fire 1
aim 9 11 3
fire 0
wait 20
expect linked
go 9 10.6
until near 5 9.5 10 2
until ground
shot ledge
# across: over the way in, and far below
go 10.5 10.4
aim 8 8 15.5
fire 1
aim 8 15.4 2
fire 0
wait 20
expect linked
shot plan
go 8 10
aim 8 15.4 2
slide 8 15.4
until near 8 21 9 3
until ground
expect event 2
cam across 8 21.25 10.6 270 10
go 8 22
go 8 25.8
expect done
"""


@region("p4_you_first", "YOU FIRST")
def you_first():
    """A plate on a pillar behind a grating, over nothing. Nobody has to go there:
    the box can go alone."""
    c = Place("YOU FIRST", 28, 24, 12, exposure=1.32, ambient=(.025, .031, .034))
    corridor(c, 9, 2, 12, 8, 3, (10, 6, 11, 7))
    shop = idle.room(c, 6, 8, 3, 15, 15, 9, "workshop", seed=2, down="floor")
    patch(c, shop, "w", 11, 3, 15, 8, "station_planks")
    patch(c, shop, "e", 9, 3, 13, 7, "kernel_wood")
    patch(c, shop, "e", 13, 5, 15, 9, "station_planks")
    patch(c, shop, "e", 10, 6, 12, 7, "amber")
    idle.window(c, "w", 6, 9, 4, 3, 2)
    pit = (6, 16, 1, 15, 21, 9)
    c.room(*pit, floor="void", ceil="plain", walls="kernel_wood")
    c.fill(6, 15, 3, 15, 16, 9, "|")
    # No wider than the plate on it: a box that misses goes down and comes back.
    c.fill(10, 18, 1, 11, 19, 3, "steel")
    # The little island and the socket in the ceiling line up between two
    # uprights. Keep even the four lamp cells in the ceiling in their places.
    for x in (8, 13):
        patch(c, pit, "n", x, 1, x+1, 9, "pipes")
        patch(c, pit, "n", x, 3, x+1, 4, "crystal")
    patch(c, pit, "n", 6, 4, 8, 9, "hotel_sage")
    patch(c, pit, "n", 14, 6, 15, 9, "hotel_sage")
    patch(c, pit, "n", 9, 8, 13, 9, "grate")
    c.paint(10, 18, 1, 11, 19, 2, "-y", "grate")
    idle.doorway(c, 15, 10, 3, "e")
    corridor(c, 16, 9, 22, 12, 3, (18, 10, 19, 11))
    c.lamps(7, 18, 9, 20, 9, "amber")
    c.add("""
glow 11 18.45 7.96 3.8 4.2 4.6
glow 11 18.45 4.1 4.2 3.85 2.2
glow 11 17.56 2.8 2.85 1.25 .16
glow 8.1 11.65 4.52 .18 1.35 1.15
start at=10.5,3.4,3 p0=90 p1=4
box at=8,12,3
plate at=10.5,18.5,3 id=plate
trace plate -z 10.5,14.6,3 14.6,14.6,3 14.6,11,3
flush at=16.4,11,3 size=0.3,2,3
""")
    gate(c, 10.5, 2, 3, "s", 1, "p3_two_halves", 2, "g1")
    gate(c, 22, 10.5, 3, "e", 2, "idle_loop", 2, "g2")
    exit_door(c, 15, 11, 3, "e", "plate")
    c.prop("desk", 6.52, 9.7, 3)
    c.prop("mended_stool", 7.44, 9.42, 3, 18)
    c.prop("plant", 6.5, 9.12, 3.77, 45)
    c.prop("blue_puzzle", 6.5, 9.81, 3.77)
    c.prop("cup", 6.77, 10.49, 3.77, 174)
    c.prop("counted_days", 6.01, 13.49, 4.03)
    c.prop("visitor_gallery", 13.49, 8.01, 4.26, 90)
    c.add("glow 7.25 9.35 5.37 3.26 2.61 1.53")
    idle.shade(c, 7.48, 10, 9)
    idle.shade(c, 13.32, 12.7, 9)
    yarn(c, "idle", [(11.5, 2.5, 3), (11.5, 8.5, 3), (14.5, 8.5, 3),
                     (14.5, 10.5, 3), (21.5, 10.5, 3)], knit=True)
    c.prop("cable_drum", 14.44, 8.66, 3, 70)
    c.prop("plant", 6.52, 14.4, 3, 19)
    c.prop("long_shelf", 14.99, 18.4, 5.5, 180)
    c.prop("plant", 14.68, 18.8, 6)
    return c, """
wait 5
cam threshold 10.5 7.9 4.6 88 0
go 10.5 10
wait 10
shot first
cam jigsaw 7.24 9.91 4.53 183 -41
cam workshop 13.85 9.14 4.6 157 -3
cam plate 10.5 13.72 4.6 90 4
aim 10.5 18.5 9
fire 1
turn 180 -35
aim 11.5 12.5 3
fire 0
wait 20
expect linked
shot ends
go 9 12
aim 8 12 3.3
use
expect holding
turn 0 -30
go 10.2 12.5
aim 12 12.5 4
wait 10
shot over
use
until sig plate
wait 30
shot there
cam delivered 11.85 13.2 4.6 100 7
go 10.2 10.4
go 13 10
go 14.4 11
go 18.6 10.7
expect done
"""
