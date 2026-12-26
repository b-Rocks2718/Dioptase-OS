"""Up the stairs to the only window still lit. The landing, the office and
the room at the end form a walk, with the doors numbered in walking order.
Keep the west edge of the last room clear for the view down into the hall.
"""
from carve import Place
import kits
from kits import hub, kernel
from regions import region


@region("kernel_landing", "THE LANDING")
def landing():
    """The cables lead upstairs. Leave the long east wall free for the lettering."""
    c = Place("THE LANDING", 14, 22, 12, rock="kernel_concrete", exposure=1.2,
              ambient=(.056, .065, .087))
    box = 4, 3, 2, 10, 18, 9
    c.room(*box, floor="kernel_concrete", ceil="kernel_concrete", walls="kernel_concrete")
    hub.stairs(c, 4, 6, 2, 3, 6, "kernel_concrete")
    c.fill(4, 12, 2, 10, 18, 5, "kernel_concrete")
    c.paint(5, 12, 4, 6, 18, 5, "+z", "kernel_channel")
    c.paint(5, 3, 1, 6, 6, 2, "+z", "kernel_channel")
    for y in (5, 11, 16):
        kits.patch(c, box, "w", y, 2, y+1, 9, "kernel_cables")
    kits.patch(c, box, "n", 5, 5, 6, 9, "kernel_cables")
    c.lamps(6, 12, 8, 13, 9, "kernel_lamp")
    c.add("glow 6 6 4.1 1.6 1.13 .72")
    c.prop("cable_drum", 4.7, 4.6, 2, 31)
    kits.gate(c, 6, 3, 2, "s", 1, "nowhere", 0, "kernel_concrete", "hub_stone",
              wide=3, door=(4, "kernel_lamp"))
    kits.gate(c, 6, 18, 5, "n", 2, "kernel_office", 1, "kernel_wood", "hub_stone")
    c.add("start at=7,4,2 p0=90 p1=4")
    return c, """
cam foot 7.4 4.1 3.6 99 15
go 7 10
cam steps 7 9.75 5.6 101 11
go 7 16
expect near 7 16 5 .4
cam landing 8.6 16.9 6.6 244 -20
expect ground
"""


@region("kernel_office", "NIGHT SHIFT")
def office():
    """One desk, a narrow bed and a night shift that went on for weeks."""
    c = Place("NIGHT SHIFT", 14, 22, 9, rock="kernel_concrete", exposure=1.2)
    box = kernel.room(c, 4, 4, 2, 10, 18, 6, seed=8)
    # One side of the aisle for the machines, the other for the person.
    kits.patch(c, box, "down", 8, 4, 10, 18, "kernel_raised")
    kits.patch(c, box, "down", 8, 4, 9, 18, "kernel_channel")
    kits.patch(c, box, "e", 6, 2, 10, 5, "kernel_rack")
    kits.patch(c, box, "e", 10, 2, 11, 6, "kernel_cables")
    kits.patch(c, box, "e", 12, 3, 16, 5, "kernel_listing")
    kits.patch(c, box, "w", 6, 2, 9, 5, "kernel_books")
    kits.patch(c, box, "w", 10, 3, 12, 5, "kernel_listing")
    kits.patch(c, box, "w", 14, 4, 16, 6, "kernel_window")
    for y in (5.5, 11.5):
        c.prop("server_rack", 9.5, y, 2, 180)
    hub.shelf(c, 4, 7.5, 2, 0)
    c.prop("binders", 4, 8, 2.95, 0)
    c.prop("cot", 4.66, 15.5, 2, 270)
    c.prop("desk", 4.51, 11.1, 2)
    c.prop("desk_fan", 4.47, 11.7, 2.77, -21)
    c.prop("papers", 4.48, 11, 2.77, 14)
    c.prop("mug", 4.73, 10.5, 2.77, -16)
    c.prop("wooden_chair", 5.54, 11.3, 2, 196)
    c.add("glow 5.2 15 4.4 .25 .44 .92")
    kits.gate(c, 6, 4, 2, "s", 1, "kernel_landing", 2, "kernel_wood", "kernel_concrete")
    kits.gate(c, 6, 18, 2, "n", 2, "kernel_desk", 1, "kernel_wood", "hub_stone")
    c.add("start at=7,5,2 p0=90 p1=4")
    return c, """
wait 100
cam aisle 6.4 4.9 3.6 85 -7
go 7 9
cam cup 6.5 9.7 3.6 146 -16
go 7 13
cam bed 6.5 13 3.6 130 -12
go 7 17
expect near 7 17 2 .4
cam reverse 6.6 17 3.6 -85 -7
expect ground
"""


@region("kernel_desk", "BACK IN FIVE")
def desk():
    """An abandoned seat against the sky and a second window underfoot."""
    c = Place("BACK IN FIVE", 14, 14, 12, rock="hub_stone", exposure=1.2,
              ambient=(.04, .036, .042))
    box = 4, 4, 5, 12, 10, 9
    c.room(*box, floor="kernel_lino", ceil="kernel_wood", walls="kernel_concrete")
    for side in "nesw":
        kits.patch(c, box, side, 4, 5, 12 if side in "ns" else 10, 6, "kernel_wood")
    kits.patch(c, box, "e", 4, 5, 6, 8, "kernel_books")
    kits.patch(c, box, "e", 6, 6, 8, 8, "kernel_cork")
    kits.patch(c, box, "w", 8, 5, 10, 8, "kernel_books")
    kits.gate(c, 9, 10, 5, "n", 2, "nowhere", 0, "kernel_wood", "hub_stone",
              wide=3, door=(4, "kernel_lamp"))
    kernel.window(c, "n", 5, 10, 6, 4, 2)
    # Far below the glass, the four in their order on the brass strip.
    c.room(3, 5, 1, 7, 8, 4, floor="hub_stone", ceil="hub_stone", walls="hub_stone")
    c.pane(4, 6, 4, 6, 7, 5, frame="hub_stone")
    c.lit_by("together")
    for who, light in enumerate((".16 1.8 1.52", "3.2 1.5 .45", ".52 1.8 .4", ".55 1.2 2.7")):
        x = 4.28 + .44*who
        c.add(f"soul at={x:g},6.5,3.62 to={x:g},6.5,3.76 size=.15,0,0 p3=.08 p4=36 p5={who} while=together")
        c.add(f"glow {x:g} 6.5 3.68 {light} 2")
    # At the lip, the colours at the two ends spill on to the boards and lino.
    c.add("glow 4.34 6.5 5.34 .22 1.8 1.32 2")
    c.add("glow 5.66 6.5 5.34 .75 1.55 3.4 2")
    kernel.desk(c, 7, 10, 5, 270)
    c.prop("chair_scarf", 7.09, 8.58, 5, 82, "while=returned")
    kernel.coat(c, 4, 5.3, 5, 0)
    c.prop("wastebasket", 8.58, 9.5, 5, 24)
    hub.shelf(c, 12, 7.3, 5, 180)
    c.prop("binders", 12, 6.7, 5.95, 180)
    c.prop("cactus", 11.71, 8.35, 5.95)
    c.add("glow 8.9 6 7.4 1.14 .83 .54")
    kits.gate(c, 6, 4, 5, "s", 1, "kernel_office", 2, "kernel_wood", "kernel_concrete")
    # In front of the chair: here somebody gets up (ending.c).
    c.add("start at=7.5,7.6,5 p0=90 p1=4")
    return c, """
wait 120
cam door 6.45 4.8 6.6 83 -5
go 7 7
go 6 8
cam screen 6.11 8 6.6 61 -19
go 8.5 7
go 10.5 9.7
expect near 10.5 9.7 5 .4
go 8.5 7
cam coat 8.6 7.3 6.6 193 -12
go 6 6
cam below 6.3 5.9 6.6 153 -45
expect near 6 6 5 .4
expect ground
"""
