"""The two ends of each bridge share a room. Gates 1 and 2 are on the
near side of the glass. Only gate 3 leads to the button on the far side.
"""
from carve import Place
from kits import bridge, patch, yarn
from regions import STYLES, region


def entrances(c, near, far):
    """Leave a full three metres behind each sliding leaf for an arriving guest."""
    for gate, style, y in ((1, near, 2), (2, near, 8), (3, far, 16)):
        floor, _, band, ceil, _ = bridge.FINISH[style]
        if gate == 1:
            c.room(8, 2, 2, 11, 6, 5, floor=floor, walls=band, ceil=ceil)
            c.lamps(9, 3, 10, 5, 5, style+"_lamp")
            end, leaf = "9.5,2,3.5 dir=-y", "9.5,5,2 size=3,.24,3"
        else:
            c.room(18, y, 2, 22, y+3, 5, floor=floor, walls=band, ceil=ceil)
            c.lamps(19, y+1, 21, y+2, 5, style+"_lamp")
            end, leaf = f"22,{y+1.5},3.5 dir=+x", f"19,{y+1.5},2 size=.24,3,3"
        c.add(f"gate at={end} p0={gate} p3=1 size=3,3,0 id=g{gate}")
        c.add(f"door at={leaf} in=g{gate} p0={STYLES[style]}")
    c.add("start at=9.5,3.25,2 p0=90 p1=4")


def searching(c, style, side):
    """A long sweep, an impatient bob, a little hesitant step. Each finishes
    its own approach before the one-way journey starts at the same point.
    On subsequent visits the lights are already sitting together.
    """
    who = STYLES[style]
    x, z, speed, pause = {1: (8.85, 3.62, 1.03, 27),
                          2: (9.76, 4.93, 1.36, 12),
                          3: (10.18, 3.31, .56, 51)}[who]
    y, stop, seat = ((12.50, 11.85, 12.58), (14.50, 14.85, 13.42))[side]
    turn = f"10.86,{stop},3.95"
    rest = f"{seat},15.74,3.55"
    light = f"size=.165,0,0 p5={who} p6=1"
    c.add(f"""
soul at={x},{y},{z} to={turn} {light} p3={speed} p4={pause} in=!join{side},!already id=ready{side}
logic at=1,1,1 in=met,ready{side} p0=1 id=join{side}
soul at={turn} to={rest} {light} p3=1.45 in=join{side},!already id=sat{side}
soul at={rest} to={rest} {light} in=already
""")


def correspondence(c, near, far):
    """One shelf on each side, the two strings ending at opposite faces of
    the glass. When the glass opens the two cups share the stool by the bench.
    """
    c.prop("tin_phone", 6.02, 10.52, 3.52, 90, "up=+y")
    c.prop("tin_phone_side", 6.02, 16.32, 3.58, 0, "up=-y")
    c.add("glow 6.86 12.36 4.22 1.45 1.06 .63")
    c.add("glow 6.86 14.64 4.22 .86 1.44 1.74")
    stool = "size=.39,.39,.49 p7=1"
    for style, y, table, yaw in ((near, 11.37, 12.5, 90), (far, 15.63, 14.5, 270)):
        if style == "hotel":
            c.prop("armchair", 8, y, 2, yaw, "size=.92,.87,1.05 p7=1")
        else:
            c.prop("wooden_chair", 8, y, 2, yaw, "size=.5,.5,.96 p7=1")
        c.prop("stool", 8, table, 2, 0, stool)
        c.prop("cup", 8, table, 2.49, yaw, "p6=1 in=!met")
    c.prop("stool", 11.94, 14.49, 2, 0, stool)
    c.prop("cup", 11.84, 14.49, 2.49, 180, "p6=1 in=met")
    c.prop("cup", 12.04, 14.49, 2.49, 0, "p6=1 in=met")
    # The drawings face the room opposite the one they came from.
    pictures = {"wheel": "wheel_drawing", "station": "station_cove", "hotel": "hotel_umbrella"}
    c.fill(16, 13, 4, 18, 14, 6, "hotel_walnut")
    c.paint(16, 13, 4, 18, 14, 6, "-y", pictures[far])
    c.paint(16, 13, 4, 18, 14, 6, "+y", pictures[near])


def meeting(title, mood, seed):
    """A bench just beyond the opening leaves a passage on either side.
    The permanent latch remembers the button. A second, local latch tells
    a return visit from the one on which the two travellers first met.
    """
    c = Place(title, 24, 23, 9, exposure=1.34, ambient=(.022, .024, .03))
    box = bridge.room(c, 6, 6, 2, 18, 21, 7, mood, seed, axis="y", at=13)
    near, far = bridge.PAIRS[mood]
    entrances(c, near, far)
    c.fill(6, 13, 2, 18, 14, 7, "*")
    c.fill(11, 13, 2, 15, 14, 5, ".")
    c.fill(11, 13, 5, 15, 14, 6, bridge.TRIM[mood])
    c.add(f"""
pedestal at=15.75,15.52,2 p0=4000 id=push
logic at=1,1,1 in=push p0=1 p4=1 id=met
logic at=1,1,1 in=push p0=1 id=today
logic at=1,1,1 in=met,!today p0=1 id=already
logic at=1,1,1 in=push,met p0=2 id=open
door at=13,13.5,2 size=4,.24,3 p0={STYLES[near]} in=open id=opened
bench at=13,14.49,2 dir=+y size=1.7,.58,.91 p7={STYLES[far]} p0=900 p1=8 ev=1 in=met
""")
    searching(c, near, 0)
    searching(c, far, 1)
    correspondence(c, near, far)
    # Where the two ends of the telephone almost met, both strands
    # now feed one piece of knitting. Leave the sightline to the bench open.
    dye = {"hotel": "yield", "wheel": "spin", "station": "halt"}
    yarn(c, dye[near], [(9, 14.5, 2), (9, 17.5, 2), (8, 17.5, 2)])
    yarn(c, dye[far], [(17.5, 17.5, 2), (10.5, 17.5, 2), (10.5, 18.5, 2),
                       (7.5, 18.5, 2)])
    c.prop("knitting_" + mood, 7, 18, 2)
    c.add("glow 7.85 17.66 3.69 1.95 1.63 1.22")
    return c, box


# The first visit can be recorded and played back from the ordinary start.
ARRIVAL = """
wait 55
expect near 9.5 3.25 2 .15
shot arrival
go 9.5 9.5
aim 10 13.5 3.8
shot across
cam line 9.9 12.3 3.6 165 -4
cam chairs 10.58 9.2 3.45 120 -12
cam drawing 14.5 9.25 3.55 60 12
go 13 8.7
turn 90 0
shot glass
push f 85
expect near 13 13.08 2 .25
go 15.75 11.75
turn 90 0
push f 30
aim 15.75 15.52 2.95
use
expect near 15.75 12.7 2 .2
expect !sig met
expect !sig opened
go 16.5 9.5
go 20.75 9.5
expect near 20.75 9.5 2 .25
"""

# Exercise the whole return, including the end of the button timer, then
# come in from the hall again to check the memory and sit from the other side.
RETURN = """
wait 55
expect near 20.75 17.5 2 .15
shot return
cam knitting 9.34 17.24 3.1 163 -9
go 15.75 16.65
aim 15.75 15.52 2.95
shot button
use
until sig met
until sig opened
until sig sat0
until sig sat1
expect !sig already
cam together 13 11.25 3.35 90 2
cam cups 10.48 15.78 3.15 -34 -18
go 13 15.45
aim 13 14.49 2.54
use
wait 905
expect event 1
shot seated
wait 6300
expect event 2
expect event 3
expect event 4
expect event 5
expect event 6
expect event 7
expect event 8
expect !sig push
expect sig opened
use
go 14.58 15.45
go 14.58 12.2
go 9.5 8.5
go 9.5 3.25
expect near 9.5 3.25 2 .25
gate 1
wait 60
expect sig met
expect sig already
expect sig opened
expect !sig push
go 9.5 9.5
go 13 12.1
go 13 13.55
aim 13 14.49 2.54
use
wait 905
expect event 1
use
go 11.37 13.45
go 11.37 16.6
go 17 17.5
go 20.75 17.5
expect near 20.75 17.5 2 .25
gate 2
wait 60
expect near 20.75 9.5 2 .15
expect sig already
go 16.5 9.5
go 9.5 9.5
go 9.5 3.25
expect near 9.5 3.25 2 .25
"""


@region("b_rose", "A ROOM WITH A VIEW", style="wheel", visits={3: RETURN})
def rose():
    """The axle of the wheel is framed by the woodwork of a hotel suite."""
    c, box = meeting("A ROOM WITH A VIEW", "rose", 1)
    c.sky(6, (.62, .76, .92), (.46, .53, .67))
    c.sky_turns("+y", 1.5)
    bridge.window(c, "n", 8, 21, 2, 9, 4, style="hotel")
    bridge.window(c, "w", 6, 6, 3, 4, 3, style="hotel")
    bridge.window(c, "w", 6, 17, 3, 4, 3, style="wheel")
    patch(c, box, "s", 12, 2, 16, 5, "hotel_curtain")
    c.prop("grandfather_clock", 16.8, 6.53, 2, 90)
    c.prop("tea_table", 6.93, 8.21, 2, 90)
    c.prop("apple_tree", 16.83, 19.92, 2, 203, "size=.42,.42,2.25 p7=1")
    c.prop("tomato_plant", 8.44, 20.4, 2)
    c.prop("wind_chime", 16.19, 20.3, 7)
    c.prop("suitcase", 11.82, 6.52, 2, 112)
    return c, ARRIVAL + "cam rim 9.3 8.25 3.6 180 12\n"


@region("b_green", "FIRST SNOW", style="station", visits={3: RETURN})
def green():
    """At the first meeting the suspended snow begins falling on the garden."""
    c, box = meeting("FIRST SNOW", "green", 3)
    bridge.window(c, "n", 8, 21, 3, 9, 3, style="station")
    patch(c, box, "w", 6, 2, 10, 6, "wheel_beans")
    c.prop("apple_tree", 7.15, 7.2, 2, 0, "size=.42,.42,2.25 p7=1")
    c.prop("tomato_crate", 7.51, 8.42, 2, 12)
    patch(c, box, "down", 8, 18, 17, 21, "wheel_soil")
    patch(c, box, "down", 9, 18, 16, 21, "wheel_vegetables")
    patch(c, box, "n", 8, 2, 17, 3, "wheel_beans")
    for x in (9, 15):
        c.fill(x, 19, 2, x+2, 21, 3, "wheel_planks")
        c.paint(x, 19, 2, x+2, 21, 3, "+z", "wheel_vegetables")
        c.prop("tomato_plant", x+.82, 19.6, 3)
    c.prop("watering_can", 11.35, 19.2, 2, 22)
    c.prop("gas_lamp", 8.1, 19.9, 2)
    c.add("""
glow 8.1 19.9 4.51 4.45 2.86 1.32
motes at=12.5,19.42,2.14 size=9,3,4.65 p0=155 p1=1 p2=0xfff p3=245 in=met
""")
    return c, ARRIVAL


@region("b_ice", "PLEASE HOLD", style="hotel", visits={3: RETURN})
def ice():
    """Over the station clock and waiting chairs, the hotel's best chandelier."""
    c, box = meeting("PLEASE HOLD", "ice", 5)
    bridge.window(c, "w", 6, 6, 3, 4, 3, style="station")
    bridge.window(c, "n", 7, 21, 3, 4, 3, style="station")
    bridge.window(c, "n", 15, 21, 3, 2, 3, style="station")
    patch(c, box, "n", 11, 2, 15, 7, "hotel_curtain")
    patch(c, box, "n", 11, 2, 15, 3, "hotel_walnut")
    patch(c, box, "w", 17, 2, 21, 7, "hotel_walnut")
    # Keep the loose paper on the west wall. On the east a single scrap
    # would double the texel density of the wall around the entrance.
    patch(c, box, "e", 12, 2, 21, 7, "hotel_walnut")
    patch(c, box, "e", 13, 3, 21, 6, "hotel_sage")
    patch(c, box, "e", 13, 3, 16, 4, "hotel_green")
    # Light the hall by its windows, stove and candles instead of strip lights.
    patch(c, box, "up", 6, 6, 18, 13, "station_iron")
    patch(c, box, "s", 12, 3, 16, 5, "station_window")
    patch(c, box, "up", 6, 13, 18, 21, "hotel_ceiling")
    c.prop("station_clock", 8.97, 20.4, 7, 270, "p6=1 in=!met")
    c.prop("ticking_clock", 8.97, 20.4, 7, 270, "p6=1 in=met")
    c.prop("chandelier", 13, 19.48, 7, 0, "scale=1")
    for x in (11.88, 14.12):
        c.add(f"glow {x} 19.48 5.59 9.1 6 3.2")
    c.add("glow 13 18.38 5.53 7.7 4.9 2.3")
    for x in (11.35, 14.65):
        c.prop("wooden_chair", x, 20.46, 2, 270)
    c.prop("suitcase", 12.1, 20.47, 2)
    c.prop("iron_stove", 16.7, 6.45, 2, 90)
    c.add("glow 16.66 7.14 2.9 4.5 1.72 .68")
    return c, ARRIVAL
