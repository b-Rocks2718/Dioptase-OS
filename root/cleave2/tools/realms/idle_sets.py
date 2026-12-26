"""BE RIGHT WITH YOU. The two familiar doors lead around the loop of puzzles.
The unexpected route is through the high grating, to a room full of plants.
"""
from carve import Place
from kits import idle, patch, yarn
from kits.hub import stairs
from realms.idle import corridor, gate
from regions import region


@region("idle_loop", "BE RIGHT WITH YOU")
def idle_loop():
    """Ten metres between two ends of the same room. On the way back the
    visitor has the tools to reach the patch of light across the shaft.
    """
    c = Place("BE RIGHT WITH YOU", 20, 19, 14, exposure=1.62, ambient=(.055, .057, .055))
    box = idle.room(c, 7, 2, 4, 12, 12, 8, "loop", down="floor",
                    n="plain", s="plain", e="plain", w="plain")
    for side, y, direction in (("n", 12, "+y"), ("s", 2, "-y")):
        patch(c, box, side, 8, 4, 11, 8, "kernel_wood")
        patch(c, box, side, 9, 7, 10, 8, "crystal")
        c.add(f"pair at=9.5,{y},5.5 dir={direction} size=2,3,0 p0=1")
    patch(c, box, "e", 6, 4, 9, 6, "idle_mended")
    patch(c, box, "w", 3, 6, 6, 8, "idle_mended")
    patch(c, box, "n", 11, 5, 12, 8, "station_planks")
    patch(c, box, "e", 11, 6, 12, 8, "kernel_wood")
    patch(c, box, "s", 7, 4, 8, 7, "station_planks")
    # The crystal is centred over the same stitch at both ends of the pair.
    yarn(c, "idle", [(9.5, 2.5, 4), (9.5, 3.5, 4), (10.5, 3.5, 4),
                     (10.5, 5.5, 4)], knit=True)
    c.prop("wrapped_pipe", 10.5, 7, 4)
    yarn(c, "idle", [(10.5, 8.5, 4), (10.5, 10.5, 4), (9.5, 10.5, 4),
                     (9.5, 11.5, 4)], knit=True)
    idle.shade(c, 10.99, 8.91, 8)
    idle.shade(c, 7.96, 4.79, 8)
    c.add("glow 10.81 9.09 5.18 2.47 1.79 .72")
    c.prop("idle_knitting", 11.15, 9.37, 4, 247, "scale=1")
    patch(c, box, "w", 9, 7, 10, 8, "amber")
    patch(c, box, "e", 4, 7, 5, 8, "idle_spent")
    corridor(c, 2, 8, 7, 11, 4, (5, 9, 6, 10))
    c.prop("woven_mat", 4.55, 9.5, 4, 90)
    c.prop("visitor_gallery", 6.02, 10.99, 5.23, 270, "scale=-1")
    gate(c, 2, 9.5, 4, "w", 2, "p2_one_half", 1, "first")
    corridor(c, 12, 3, 17, 6, 4, (14, 4, 15, 5))
    c.prop("counted_days", 15.63, 3.01, 5, 90)
    # The way back from the fourth room. It must not be a way into it.
    gate(c, 17, 4.5, 4, "e", 1, "p4_you_first", 2, "last", also="round")

    # One metre of bars, four of air. The slab starts at the lip of a narrow
    # landing, with a continuation north behind the return wall.
    c.room(13, 7, 1, 17, 12, 12, walls="station_planks", floor="void", ceil="kernel_wood")
    c.fill(14, 7, 1, 17, 12, 6, "kernel_wood")
    c.paint(14, 7, 5, 17, 12, 6, "+z", "grate")
    c.pane(12, 8, 6, 13, 11, 7, frame="steel", what="|")
    c.paint(17, 8, 6, 18, 11, 9, "-x", "plain")
    c.add("glow 16.15 9.5 8.25 4.3 3.8 2.9")
    corridor(c, 14, 12, 17, 17, 6, (15, 14, 16, 15))
    gate(c, 15.5, 17, 6, "n", 3, "idle_garden", 1, "beyond")

    c.prop("cutting_12", 11.18, 11.04, 4, 216, "scale=1 size=.68,.68,.56 p7=1")
    c.prop("mended_stool", 11.47, 8.39, 4, 18)
    c.prop("cutting_13", 7.46, 2.63, 4, 27)
    # Slow flecks of crystal light under the lintel, just above the visitor
    # one sees at the other end. Leave the figure itself in silhouette.
    c.add("""
glow 9.5 11.4 6.85 .08 2.7 2.25
motes at=9.5,11.4,6.22 size=1.7,.36,.66 p0=13 p1=0 p2=0xCFA p3=170
start at=9.5,7,4 p0=90
""")
    return c, """
wait 12
shot waking
cam mending 9.16 7.48 5.62 37 -26
cam join 8.62 10 5.47 61 -33
cam yarn 10.58 8.02 5.24 49 -36
cam frames 6.02 9.44 5.48 90 0
go 9.5 11
go 9.5 12.75
expect near 9.5 2.1 4 .5
go 9.5 5.5
cam again 9.5 5.5 5.6 90 0
go 8.35 7.55
cam bars 8.35 7.55 5.6 20 12
go 9.5 9.5
cam first 10.25 6.4 5.6 138 4
go 3 9.5
expect near 3 9.5 4 .3
"""


@region("idle_garden", "STILL GROWING")
def idle_garden():
    """Five cuttings from the same plant. A short stair
    leads out and a clear walk runs along either side to the far door.
    """
    c = Place("STILL GROWING", 17, 28, 13, exposure=1.36, ambient=(.029, .035, .038))
    box = idle.room(c, 2, 7, 4, 15, 21, 11, seed=2, down="floor", n="plain",
                    keep=[("w", 10, 5, 17, 9, "idle_mended"), ("e", 11, 5, 16, 9, "plain")])
    corridor(c, 7, 2, 10, 7, 4, (8, 5, 9, 6))
    gate(c, 8.5, 2, 4, "s", 1, "idle_loop", 3, "back")
    corridor(c, 7, 21, 10, 26, 4, (8, 23, 9, 24))
    gate(c, 8.5, 26, 4, "n", 2, "idle_landing", 1, "ahead")
    patch(c, box, "n", 7, 7, 10, 8, "crystal")
    patch(c, box, "down", 4, 9, 13, 18, "station_planks")
    c.room(5, 10, 3, 12, 17, 4, floor="wheel_grass", ceil="kernel_wood", walls="station_planks")
    stairs(c, 7, 15, 3, 1, 3, "grate")
    for x, y, height in ((2, 7, 3), (12, 19, 3), (2, 19, 1), (12, 7, 1)):
        c.fill(x, y, 4, x+3, y+2, 4+height, "station_planks")
        c.prop("plant", x+1.5, y+(1.24 if y == 7 else .76), 4+height, 36*x, "scale=2 size=1.44,1.44,1.1 p7=1")
    # The two wooden columns on the north wall bound the original white stone.
    for x, y, z in ((2, 7, 8), (4, 18, 6), (10, 18, 7), (13, 7, 8)):
        patch(c, box, "n" if y > 10 else "s", x, z, x+2, 11, "kernel_wood")
    # All five pots face the bench. The cuttings have the same leaf bent over.
    for i in range(5):
        c.prop("cutting_"+str(i+12), 11.32, 11.42+i*1.04, 3, 180, "scale=1")
    c.prop("mended_stool", 3.18, 15.67, 4)
    c.prop("cup", 3.18, 15.67, 4.49, 90)
    c.prop("watering_can", 12.53, 19.41, 7, 160)
    c.prop("woven_mat", 13.53, 13.55, 4)
    c.prop("counted_days", 14.0, 7.01, 5.28, 90)
    for x, y in ((5.74, 9), (11.92, 17.99)):
        idle.shade(c, x, y, 11)
    c.add("glow 10.6 12.75 5.56 3.4 2.5 .97")
    # The wool runs to the bench, folds over the pipe and comes up again.
    yarn(c, "idle", [(7.5, 2.5, 4), (7.5, 9.5, 4), (4.5, 9.5, 4),
                     (4.5, 11.5, 4)], knit=True)
    c.prop("wrapped_pipe", 4.5, 13, 4)
    yarn(c, "idle", [(4.5, 14.5, 4), (4.5, 18.5, 4), (7.5, 18.5, 4),
                     (7.5, 25.5, 4)], knit=True)
    c.prop("idle_knitting", 3.22, 11.45, 4, 111)
    c.add("""
prop at=8.5,13.5,3.48 size=1.65,1.65,5.5 p0=0 p1=64 p2=0
glow 8.5 13.5 5 .25 4.1 3.25
glow 8.5 13.5 8 .26 2.2 1.9
motes at=8.5,13.5,3 size=7,7,6 p0=48 p1=0
bench at=3.2,13.5,4 dir=+x size=.6,2.6,.94 p7=0 p0=420 p1=4 ev=1
start at=8.5,3.5,4 p0=90 p1=4
""")
    return c, """
wait 12
go 8.5 8.6
cam nursery 9.64 11.9 4.38 24 -13
cam garden 8.5 7.8 5.6 90 7
go 7 9.52
go 4.16 9.52
go 4.16 10.9
go 4.16 13.5
aim 3.2 13.5 4.6
use
wait 430
expect event 1
cam seated 3.2 13.5 5.15 0 7
use
go 4.3 13.55
go 6.4 13.55
until ground
slide 6.4 13.55
expect near 6.4 13.55 3 .4
cam ivy 6.4 13.55 4.6 124 16
go 6.75 14.66
go 8.5 14.7
go 8.5 19.4
expect near 8.5 19.4 4 .35
cam home 8.5 19.3 5.6 258 5
go 8.5 25
expect near 8.5 25 4 .35
"""


@region("idle_landing", "THE LAST LIGHT")
def idle_landing():
    """A lit ceramic gallery runs out of replacement parts. Beyond it a
    narrow iron causeway goes on through an unlit expanse of the machine.
    """
    c = Place("THE LAST LIGHT", 23, 39, 17, exposure=1.29, detail=-1, ambient=(.008, .014, .017))
    corridor(c, 10, 2, 13, 7, 6, (11, 5, 12, 6))
    gate(c, 11.5, 2, 6, "s", 1, "idle_garden", 2, "back")
    hall = (9, 7, 6, 14, 22, 10)
    c.room(*hall, floor="floor", walls="plain", ceil="plain")
    for side in ("w", "e"):
        patch(c, hall, side, 11, 6, 16, 10, "idle_mended")
        patch(c, hall, side, 16, 6, 22, 10, "station_planks")
        patch(c, hall, side, 15, 7, 16, 10, "kernel_wood")
        patch(c, hall, side, 16, 6, 17, 10, "pipes")
    for side, mat in (("up", "kernel_wood"), ("down", "station_planks")):
        patch(c, hall, side, 9, 15, 14, 22, mat)
    for y, w, lamp in ((8, 3, "lamp"), (12, 2, "lamp"), (16, 1, "amber"), (20, 1, "idle_spent")):
        c.lamps(11-w//2, y, 11-w//2+w, y+1, 10, lamp)
    c.prop("cutting_16", 13.28, 12.6, 6, 170, "scale=1")
    c.prop("mended_stool", 9.51, 19.5, 6)
    c.prop("cup", 9.51, 19.5, 6.49, 20)

    c.prop("counted_days", 13.99, 18.35, 7.06, 180)
    c.prop("woven_mat", 10.04, 18.52, 6)
    idle.shade(c, 12.3, 16.41, 10)
    c.room(3, 22, 1, 20, 37, 15, floor="void", walls="idle_far", ceil="idle_far")
    # A few joints on widely separated piers reveal the extent of the hall.
    for x, y, z in ((4, 26, 3), (17, 28, 11), (6, 33, 10), (15, 35, 4)):
        c.fill(x, y, 1, x+2, y+2, 15, "idle_far")
        c.paint(x, y, z, x+2, y+1, z+1, "-y", "crystal")
    c.add("motes at=11.5,29,2 size=14,13,12 p0=85 p1=0")
    c.fill(10, 22, 5, 13, 37, 6, "steel")
    c.paint(10, 22, 5, 13, 37, 6, "+z", "grate")
    for y in (22, 26, 30, 34):
        for x in (10, 12):
            c.paint(x, y, 5, x+1, y+1, 6, "+z", "crystal")
    # The last long row of knitting crosses the dark between two broken lines.
    yarn(c, "idle", [(10.5, 2.5, 6), (10.5, 14.5, 6), (12.5, 14.5, 6),
                     (12.5, 21.5, 6), (11.5, 21.5, 6), (11.5, 36.5, 6)], knit=True)
    for y in range(22, 33):
        for x in (10.17, 12.83):
            c.add(f"decal -z 23 {x} {y+.5} 6 rot=1")
    for x in (8, 13):
        c.fill(x, 33, 1, x+2, 37, 11, "basalt")
        c.paint(x, 33, 7, x+2, 34, 8, "-y", "crystal")
    c.fill(10, 33, 9, 13, 37, 11, "basalt")
    c.lamps(11, 34, 12, 35, 9, "amber")
    c.add("glow 11.5 21.8 7.2 .12 .93 .78")
    c.add("glow 11.5 32 8.3 1.4 .94 .5")
    gate(c, 11.5, 37, 6, "n", 2, "hub_hall", 3, "hall")
    c.add("start at=11.5,3.5,6 p0=90 p1=4")
    return c, """
wait 20
go 11.5 8
cam white 11.5 7.7 7.6 90 4
go 11.5 15
cam old 11.5 14.6 7.6 94 3
go 11.5 21
cam threshold 11.5 21 7.6 90 -4
go 11.5 30
cam back 11.5 30 7.6 267 -2
go 11.5 36
expect near 11.5 36 6 .35
"""
