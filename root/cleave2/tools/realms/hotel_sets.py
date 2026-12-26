"""AFTER YOU. An empty reception desk below the gallery, a corridor whose
guest doors get smaller by the pair, and a breakfast for two above the clouds.
Gate 0 looks back along this walk and gate 1 goes forward.
"""
from carve import Place
from kits import gate, hotel, patch, yarn
from regions import region


def passage(c, x, y, side, number, other):
    """The hall has a wide door. The private rooms have double leaves."""
    entrance = other == "hub_hall"
    gate(c, x, y, 2, side, number, other, 2 if entrance else 1-number,
         "hotel_walnut", "hotel_curtain", wide=3 if entrance else 2, door=(1, "hotel_lamp"))


@region("hotel_lobby", "RECEPTION")
def hotel_lobby():
    """The west gallery shelters the check-in queue. Keep the centre clear
    so the whole bay of clouds is visible from the front door.
    """
    c = Place("RECEPTION", 18, 20, 12, exposure=1.33, ambient=(.024, .022, .021))
    box = hotel.room(c, 2, 2, 2, 16, 18, 10)
    hotel.window(c, "n", 5, 18, 3, 10, 6)
    for x in (7, 12):
        patch(c, box, "n", x, 3, x+1, 9, "hotel_brass")
    for x in (4, 15):
        patch(c, box, "n", x, 2, x+1, 9, "hotel_curtain")
    # A runner from the hall joins the queue at right angles. The
    # loose end of the queue points straight at the double doors.
    patch(c, box, "down", 8, 2, 10, 8, "hotel_runner")
    patch(c, box, "down", 8, 8, 12, 12, "hotel_carpet")
    patch(c, box, "down", 4, 8, 8, 12, "hotel_carpet")
    patch(c, box, "e", 3, 2, 17, 7, "hotel_walnut")
    for y, picture in ((4, "hotel_porter"), (14, "hotel_umbrella")):
        patch(c, box, "e", y, 4, y+2, 6, picture)
    for y in (7, 12):
        patch(c, box, "e", y, 2, y+1, 7, "hotel_curtain")
    passage(c, 8, 2, "s", 0, "hub_hall")
    passage(c, 16, 9, "e", 1, "hotel_corridor")
    c.write("+x", 16, 11.4, 5.35, "AFTER YOU", .5, face="hotel")
    patch(c, box, "down", 12, 9, 16, 11, "hotel_green")

    # A deep gallery and a low parapet with green inlays. The shafts at
    # either end leave the sign and the key rack readable from the queue.
    c.fill(4, 2, 6, 5, 18, 7, "hotel_walnut")
    c.fill(4, 2, 7, 5, 18, 8, "hotel_brass")
    c.fill(2, 2, 6, 4, 18, 7, "hotel_parquet")
    for y in range(2, 18, 4):
        c.paint(4, y+1, 7, 5, y+3, 8, "+x", "hotel_green")
        c.add(f"door at=2.12,{y+2},7 size=0.2,1.5,2.6 p0=1 in=vacant")
    for y in (5, 14):
        c.fill(4, y, 2, 5, y+1, 6, "hotel_green")
        c.fill(4, y, 5, 5, y+1, 6, "hotel_brass")
    c.paint(2, 2, 6, 5, 18, 7, "-z", "hotel_ceiling")
    for y in (4, 9, 15):
        c.lamps(3, y, 4, y+1, 6, "hotel_lamp")
    # The gold number on its dark field must read from the front door.
    patch(c, box, "w", 6, 2, 14, 6, "hotel_walnut")
    for y in (7, 12):
        patch(c, box, "w", y, 2, y+1, 6, "hotel_curtain")
    patch(c, box, "w", 8, 3, 12, 6, "hotel_green")
    c.write("-x", 2, 8.32, 5.36, "NOW SERVING", .5, face="hotel")
    c.write("-x", 2, 8.81, 4.65, "0000", 1, face="hotel")
    c.prop("key_rack", 2.01, 10, 3.42)
    c.prop("reception", 4.35, 10, 2, 0, "size=.84,2.54,1.1 p7=1")
    for y in (8.96, 11.04):
        c.prop("rope_barrier", 6.38, y, 2, 90, "size=1.92,.18,1.05 p7=1")
    c.prop("chandelier", 9.75, 10, 10)
    c.prop("grandfather_clock", 15.53, 12, 2, 180, "size=.58,.78,2.24 p7=1")
    c.prop("plant", 4.25, 16.9, 2)
    c.prop("wall_lamp", 15.99, 8.56, 4, 180)
    # One check was never claimed. It lies below the gallery, around
    # the column from reception and out of sight of the queue.
    patch(c, box, "w", 2, 2, 6, 5, "hotel_walnut")
    hotel.lettering(c, "-x", 2, 4, 3.74, "CLOAKROOM")
    patch(c, box, "down", 2, 3, 4, 5, "hotel_green")
    c.keep("keep_tag", 2.92, 4.07, 2, 16)
    c.add("""
glow 9.75 10 8.9 2 1.3 .68
glow 15.5 8.56 4.4 2.9 1.76 .86
glow 3.14 10 5.12 1.5 .82 .31
bench at=12.6,15.3,2 dir=+y size=2.5,.58,.91 p7=1 ev=1
start at=9.8,3,2 p0=90 p1=4
""")
    # Turn aside for the queue and again for the clock.
    yarn(c, "yield", [(8.5, 2.5, 2), (8.5, 5.5, 2), (5.5, 5.5, 2),
                      (5.5, 12.5, 2), (14.5, 12.5, 2), (14.5, 10.5, 2), (15.5, 10.5, 2)])
    return c, """
cam thread 8.7 6.6 3.6 151 -28
wait 15
cam threshold 9.5 2.25 3.56 90 0
cam arrival 10.5 3.4 3.6 110 8
cam cloakroom 4.84 4.1 3.51 180 -15
go 9.8 9.95
cam gallery 10 10 3.6 180 15
go 5.4 10
expect near 5.4 10 2 .35
cam keys 5.4 10 3.6 180 11
go 9.8 10
go 10 15
cam morning 9.2 14.6 3.6 58 3
go 10 10
go 16.42 10
expect near 16.42 10 2 .35
"""


@region("hotel_corridor", "ROOM SERVICE")
def hotel_corridor():
    """The doors keep their proportions while the intervals between them
    shrink. The exit is around to the right, outside the vanishing point.
    """
    c = Place("ROOM SERVICE", 10, 48, 9, exposure=1.26)
    box = hotel.room(c, 3, 2, 2, 7, 46, 7, mood="lobby", seed=2)
    patch(c, box, "down", 4, 2, 6, 46, "hotel_runner")
    patch(c, box, "n", 4, 4, 6, 6, "hotel_porter")
    passage(c, 4, 2, "s", 0, "hotel_lobby")
    passage(c, 7, 42, "e", 1, "hotel_lounge")
    y = 6
    for i in range(10):
        scale = .85 ** i
        width, height = 2.4 * scale, 3.72 * scale
        for x, yaw, look, sign in ((3, 0, "-x", 1), (7, 180, "+x", -1)):
            c.add(f"door at={x+.12*sign},{y:g},2 size=.2,{width:g},{height:g} p0=1 in=vacant")
            # The room number stays large enough to read even at the very end.
            number = 101 + i * 2 + (x == 7)
            c.write(look, x, y - .44*sign, 2.12 + height, str(number), .5, face="hotel")
            lamp = y - width/2 - .42
            c.prop("wall_lamp", x+.01*sign, lamp, 2 + 1.95*scale, yaw, "scale=-1" if i >= 4 else "")
            if i % 2 == (x == 7):
                c.add(f"glow {x+.46*sign} {lamp:g} {2.25+1.95*scale:g} .57 .35 .12")
        y += 6.38 * scale
    c.prop("suitcase", 3.42, 8.25, 2, 12)
    c.prop("slippers", 6.52, 12.36, 2, 180)
    c.prop("door_sign", 3.24, 17.8, 3.16)
    c.prop("pointing_hand", 5, 45.99, 3.42, 270)
    # From the lounge the first view is across the corridor. Turn the second
    # hand over to point south, back towards the front desk.
    c.prop("pointing_hand", 3.01, 43, 3.8, 90, "up=-z")
    c.write("-x", 3, 41.63, 4.21, "RECEPTION", .5, face="hotel")
    c.prop("wall_lamp", 3.01, 44.76, 3.82)
    c.add("glow 3.52 43 4.3 1.35 .85 .36")
    c.write("+x", 7, 44.32, 5.3, "BREAKFAST", .5, face="hotel")
    patch(c, box, "down", 4, 42, 7, 44, "hotel_green")
    # Past the turn for breakfast, below the hand pointing back at it.
    c.log("+y", 3, 46, 2)
    c.add("start at=5,3,2 p0=90 p1=4")
    # Mind the case. Even when the doors shrink to a handspan the thread
    # holds its own width along the skirting.
    yarn(c, "yield", [(4.5, 2.5, 2), (4.5, 4.5, 2), (3.5, 4.5, 2), (3.5, 7.5, 2),
                      (4.5, 7.5, 2), (4.5, 9.5, 2), (3.5, 9.5, 2), (3.5, 42.5, 2),
                      (6.5, 42.5, 2)])
    return c, """
cam thread 5.2 6.11 3.6 125 -36
wait 15
cam first 5 3.15 3.6 90 0
go 5 14.8
cam service 5.85 14.8 3.6 125 -5
go 5 28
cam last 5 28 3.6 90 -7
go 5 40.7
cam return 5 40.7 3.6 270 -11
cam slate 4.5 43.78 3.54 90 -26
go 5 43
go 7.45 43
expect near 7.45 43 2 .4
"""


@region("hotel_lounge", "BREAKFAST")
def hotel_lounge():
    """Two covers on the rug. From the bench the sill is just below eye level."""
    c = Place("BREAKFAST", 16, 14, 9, exposure=1.29)
    box = hotel.room(c, 2, 2, 2, 12, 12, 7, mood="lounge", seed=3)
    passage(c, 8, 2, "s", 0, "hotel_corridor")
    passage(c, 12, 9, "e", 1, "h7_under_glass")
    hotel.window(c, "n", 3, 12, 3, 8, 3)
    patch(c, box, "down", 4, 4, 8, 8, "hotel_carpet")
    patch(c, box, "w", 4, 4, 6, 6, "hotel_queue")
    patch(c, box, "e", 6, 4, 8, 6, "hotel_porter")
    c.prop("tea_table", 5.7, 6, 2, 90, "size=.88,.78,.74 p7=1")
    for x, yaw in ((4.55, 0), (6.85, 180)):
        c.prop("armchair", x, 6, 2, yaw, "size=.92,1,.97 p7=1")
    c.prop("breakfast_trolley", 5.55, 7.46, 2, 90, "size=.88,.58,1.1 p7=1")
    c.prop("chandelier", 5.7, 6, 7)
    c.prop("plant", 2.62, 11.28, 2)
    c.prop("luggage_cart", 11.35, 3.65, 2, 180, "size=.8,1.58,1.6 p7=1")
    c.prop("slippers", 9.55, 10, 2, 90)
    # Turn away from the breakfast table and walk round the nearer chair.
    c.log("-y", 6, 2, 3)
    c.add("""
glow 5.7 6 5.95 1.55 .98 .48
bench at=8.6,9.5,2 dir=+y size=2.3,.62,.92 p7=1 p0=60 ev=1
start at=9,3,2 p0=90 p1=4
""")
    yarn(c, "yield", [(8.5, 2.5, 2), (8.5, 3.5, 2), (3.5, 3.5, 2),
                      (3.5, 8.5, 2), (10.5, 8.5, 2), (10.5, 9.5, 2), (11.5, 9.5, 2)])
    return c, """
cam thread 5.2 4.54 3.6 154 -29
wait 12
cam breakfast 7.6 3.25 3.6 112 -7
cam slate 4.5 4.31 3.58 270 -2
go 8.6 4
go 8.6 6
cam tea 7.94 7.7 3.6 217 -16
go 8.6 8.57
aim 8.6 9.5 2.55
use
wait 70
expect event 1
cam window 8.6 9.5 3.15 103 5
use
go 10.55 8.25
go 10.55 10.6
cam room 10.55 10.6 3.6 224 -5
go 10.6 10
turn 0 0
cam on 10.6 10 3.6 0 0
go 12.42 10
expect near 12.42 10 2 .35
"""
