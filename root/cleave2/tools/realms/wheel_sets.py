"""ANY MOMENT NOW. Follow the wheel's axle towards the ringed planet.
The garden closes on itself after four lengths. The spoke leads to a bench
under the beans, where the turning of the view is easiest to see.
"""
from carve import Place
from kits import gate, patch, wheel, yarn
from regions import region


def hatch(c, x, y, z, side, number, other):
    """Keep the two ends of a connection in the same orange livery."""
    entrance = other == "hub_hall"
    gate(c, x, y, z, side, number, other, 4 if entrance else 1-number,
         "wheel_padding", "wheel_grate", wide=3 if entrance else 2, door=(2, "wheel_lamp"))


def circuit(c, box):
    """Match the forward hatch on each floor to the rear one a quarter turn
    around the axle. All eight mouths sit clear of the middle of the glass.
    """
    for i, (x, z, up, width, height) in enumerate((
            (4, 3.5, "+z", 2, 3), (3.5, 12, "+x", 3, 2),
            (12, 12.5, "-z", 2, 3), (12.5, 4, "-x", 3, 2))):
        for side, y, direction, number in (("n", 20, "+y", i+1), ("s", 2, "-y", (i-1) % 4 + 1)):
            a, b = int(x-width/2), int(z-height/2)
            patch(c, box, side, a, b, a+width, b+height, "wheel_padding")
            c.add(f"pair at={x},{y},{z} dir={direction} up={up} p0={number} size=2,3,0")


@region("wheel_garden", "FOUR FLOORS")
def wheel_garden():
    """A meadow, bean and tomato beds, a sun deck and a working kitchen.
    Each farmer takes their own down across the next threshold.
    """
    c = Place("FOUR FLOORS", 16, 22, 16, plumb="own", exposure=1.1, ambient=(.02, .022, .029))
    box = wheel.room(c, 2, 2, 2, 14, 20, 14, up="wheel_planks", w="wheel_soil",
                     e="wheel_kitchen", n="wheel_hull", s="wheel_hull")
    for side, y in (("n", 20), ("s", 2)):
        sill = 5 if side == "s" else 3
        wheel.window(c, side, 5, y, sill, 6, 13-sill)
        patch(c, box, side, 3, 5, 13, 11, "sky")
    circuit(c, box)
    hatch(c, 7, 2, 2, "s", 0, "hub_hall")
    # An unbroken path past each plot. Mount the lamps in the outward
    # gutter, visible from the next floor as well as from the opposite one.
    for side, path, edge in (("down", 3, 12), ("w", 11, 3), ("up", 11, 3), ("e", 3, 12)):
        if side in ("down", "up"):
            deck = "wheel_grate" if side == "up" else "wheel_planks"
            patch(c, box, side, path, 2, path+2, 20, deck)
        else:
            patch(c, box, side, 2, path, 20, path+2, "wheel_planks")
        for y in (4, 10, 16):
            if side in ("down", "up"):
                patch(c, box, side, edge, y, edge+1, y+2, "wheel_lamp")
            else:
                patch(c, box, side, y, edge, y+2, edge+1, "wheel_lamp")
    for y in (4, 10, 16):
        patch(c, box, "w", y, 5, y+2, 10, "wheel_vegetables")
    patch(c, box, "up", 5, 6, 7, 16, "wheel_beans")
    # The open gate must never become a hole in the kitchen path at z = 4.
    hatch(c, 2, 13, 2, "w", 1, "wheel_spoke")

    c.prop("apple_tree", 6.6, 8, 2, 25, "size=.42,.42,2.25 p7=1")
    c.prop("beehive", 10.4, 13, 2, 205, "size=.9,.94,1.05 p7=1")
    c.prop("apple_tree", 9.5, 15.1, 2, 120, "size=.42,.42,2.25 p7=1")
    c.prop("tomato_plant", 2, 6.8, 9.6, 0, "up=+x")
    c.prop("tomato_crate", 2, 9.1, 9.72, 24, "up=+x")
    c.prop("watering_can", 2, 13, 9.8, 5, "up=+x")
    c.prop("hammock", 9.1, 9.4, 14, 0, "up=-z size=3.2,.9,1.2 p7=1")
    c.prop("radio", 10, 10.6, 14, 20, "up=-z")
    c.prop("kitchen_counter", 14, 8, 6.38, 180, "up=-x size=.92,1.8,.75 p7=1")
    c.prop("stove", 14, 9.35, 6.38, 180, "up=-x size=.92,.82,.75 p7=1")
    c.prop("kettle", 13.08, 8.32, 6.38, 180, "up=-x")
    c.prop("clothes_line", 14, 11.9, 6.41, 90, "up=-x")
    c.add("""
bench at=8,14,14 dir=+y up=-z size=2.2,.6,.9 p7=2 ev=1
start at=8.5,3,2 p0=90 p1=4
""")
    yarn(c, "spin", [(7.5, 2.5, 2), (7.5, 7.5, 2), (6.5, 7.5, 2),
                     (6.5, 13.5, 2), (2.5, 13.5, 2)])
    c.prop("windings", 6.6, 8, 2, 25)
    return c, """
cam thread 7.93 6.59 3.04 137 -23
wait 12
cam meadow 8.5 3.25 3.6 85 15
go 4 5
go 4 18
go 4 20.8
expect up 0
go 2 4.7 12
aim 2.8 8.5 9.5
shot tomatoes
go 2 18 12
go 2 20.8 12
expect up 5
go 12 12 14
aim 9.4 9.1 13.3
shot terrace
go 12 18 14
go 12 20.8 14
expect up 1
go 14 5.8 4
aim 13 9.4 6.7
shot kitchen
go 14 18 4
go 14 20.8 4
expect up 4
go 4 14
go 1.55 14
expect near 1.55 14 2 .4
"""


@region("wheel_spoke", "BETWEEN THE GARDENS")
def wheel_spoke():
    """The view from the axle. The two planted rims of the wheel are distant
    enough to paint on the moving sky. The deck and the ribs stay still.
    """
    c = Place("BETWEEN THE GARDENS", 10, 26, 9, exposure=1.26, ambient=(.015, .02, .03))
    c.sky(6, (.62, .76, .92), (.46, .53, .67))
    c.sky_turns("+y", 1.5)
    box = wheel.room(c, 2, 2, 2, 8, 24, 7, "spoke", n="wheel_hull", s="wheel_hull")
    for y in (4, 11, 18):
        for side in ("e", "w"):
            patch(c, box, side, y, 2, y+5, 7, "sky")
        patch(c, box, "up", 2, y, 8, y+5, "sky")
        for x in (2, 7):
            patch(c, box, "down", x, y, x+1, y+5, "wheel_hazard")
    for y in (3, 9, 16, 23):
        for side in ("e", "w"):
            patch(c, box, side, y, 2, y+1, 7, "wheel_padding")
        patch(c, box, "up", 2, y, 8, y+1, "wheel_hull")
        c.lamps(4, y, 6, y+1, 7, "wheel_lamp")
    # The thicker rib carries the first line of this core's log. There is
    # room to pass along the middle without waking the slate.
    patch(c, box, "e", 11, 2, 12, 7, "wheel_hull")
    c.log("+x", 8, 12, 3)
    hatch(c, 4, 2, 2, "s", 0, "wheel_garden")
    hatch(c, 4, 24, 2, "n", 1, "wheel_porch")
    c.prop("wall_fan", 2.02, 10.09, 3.31)
    c.prop("wall_fan", 7.98, 17.09, 3.31, 180)
    c.prop("hose_reel", 6.83, 3.1, 2, 180)
    c.prop("wheel_model", 3.34, 16.53, 7, 30, "scale=1")
    c.add("start at=5,3,2 p0=90 p1=4")
    yarn(c, "spin", [(5.5, 2.5, 2), (5.5, 3.5, 2), (2.5, 3.5, 2), (2.5, 10.5, 2),
                     (5.5, 10.5, 2), (5.5, 16.5, 2), (7.5, 16.5, 2), (7.5, 21.5, 2),
                     (4.5, 21.5, 2), (4.5, 23.5, 2)])
    c.prop("caught_fan", 2.02, 10.09, 3.31)
    c.prop("caught_fan", 7.98, 17.09, 3.31, 180)
    return c, """
cam caught 4.28 9.72 3.55 168 -15
wait 12
cam bridge 5 3.35 3.6 86 10
go 5 6.6
cam rim 5 6.6 3.6 0 4
wait 480
cam later 5 6.6 3.6 0 4
go 5 14
cam slate 5.71 10.54 3.6 0 -3
cam overhead 5 12 3.6 125 26
go 5 24.45
expect near 5 24.45 2 .4
"""


@region("wheel_porch", "UNDER THE BEANS")
def wheel_porch():
    """The wide bay faces the planet. A spare stool with a radio and a cup
    left out beside the bench make a small observatory on the veranda.
    """
    c = Place("UNDER THE BEANS", 14, 14, 9, exposure=1.22, ambient=(.02, .021, .03))
    box = wheel.room(c, 2, 2, 2, 12, 12, 7, "porch", seed=2)
    hatch(c, 6, 2, 2, "s", 0, "wheel_spoke")
    hatch(c, 12, 2, 2, "e", 1, "nowhere")
    wheel.window(c, "n", 3, 12, 2, 8, 4)
    for side in ("w", "e"):
        patch(c, box, side, 7, 2, 12, 7, "wheel_beans")
    patch(c, box, "e", 4, 4, 6, 6, "wheel_care")
    patch(c, box, "w", 4, 4, 6, 6, "wheel_drawing")
    c.fill(3, 8, 5, 11, 9, 6, "wheel_planks")
    c.fill(3, 9, 5, 11, 11, 6, "wheel_beans")
    for x in (3, 10):
        c.fill(x, 8, 2, x+1, 9, 5, "wheel_beans")
    c.prop("wind_chime", 8.65, 10.39, 5)
    c.prop("plant", 4.53, 10.92, 2)
    c.prop("tomato_plant", 10.4, 10.94, 2)
    c.prop("stool", 7.84, 9.24, 2, 0, "size=.42,.42,.49 p7=1")
    c.prop("radio", 7.84, 9.24, 2.49, 200)
    c.prop("stool", 4.8, 9.24, 2, 0, "size=.42,.42,.49 p7=1")
    c.prop("cup", 4.8, 9.24, 2.49, 42)
    c.prop("hammock", 3.21, 5.25, 2, 0, "size=.94,3.22,1.27 p7=1")
    c.prop("apple_tree", 10.45, 6.8, 2, 0, "size=.4,.4,2.32 p7=1")
    c.prop("watering_can", 10.57, 5.61, 2, 40)
    # One of the birds has come down to the little stool by the hammock.
    # The slate is behind the reader on arrival, clear of the return lane.
    c.prop("bird_mobile", 4.38, 5.6, 7)
    c.prop("stool", 4.52, 5.57, 2, 32)
    c.keep("keep_bird", 4.52, 5.57, 2.49, 34)
    c.log("-y", 5, 2, 3)
    c.add("""
glow 7.75 9.12 4.84 1.25 .93 .5
bench at=6.3,9.25,2 dir=+y size=2.27,.62,.92 p7=2 p0=60 ev=1
start at=7,3,2 p0=90 p1=4
""")
    yarn(c, "spin", [(7.5, 2.5, 2), (7.5, 4.5, 2), (10.5, 4.5, 2), (10.5, 6.5, 2),
                     (8.5, 6.5, 2), (8.5, 9.5, 2), (7.5, 9.5, 2)])
    c.prop("windings", 10.45, 6.8, 2)
    return c, """
cam thread 8.86 5.92 3.27 27 -30
wait 20
cam porch 7.7 3.15 3.6 98 1
go 6.3 7
cam bird 5.7 5.91 3.56 196 -36
cam slate 3.84 4.12 3.6 261 -2
cam beans 4.4 6.3 3.6 57 2
go 6.3 8.3
aim 6.3 9.25 2.5
use
wait 70
expect event 1
cam planet 6.3 9.25 3.15 72 6
use
go 6.3 6
go 9.3 5
cam hammock 9.3 5 3.6 146 8
go 7 3
go 7 1.55
expect near 7 1.55 2 .4
"""
