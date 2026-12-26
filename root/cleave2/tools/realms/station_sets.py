"""Between Ticks. The only journey still possible is on foot, past the train
and through a succession of iron arches to a small waiting room.
"""
from carve import Place
import kits
from kits import hub, station
from regions import region


def arch(c, y):
    """A stepped iron rib with four metres of headroom even near the springing."""
    for x, width, bottom in ((4, 1, 2), (5, 1, 6), (6, 1, 7), (7, 1, 8), (8, 2, 9),
                             (10, 1, 8), (11, 1, 7), (12, 1, 6), (13, 1, 2)):
        c.fill(x, y, bottom, x+width, y+1, 10, "station_iron")


@region("station_hall", "BETWEEN TICKS")
def hall():
    """Forty metres of shelter. The only disturbance is the snow coming indoors."""
    c = Place("BETWEEN TICKS", 18, 50, 13, rock="station_brick", exposure=1.2,
              detail=-1, ambient=(.068, .082, .119))
    box = 4, 4, 2, 14, 44, 10
    c.room(*box, floor="station_cobbles", ceil="station_planks", walls="station_brick")
    for side in ("w", "e"):
        kits.patch(c, box, side, 4, 2, 44, 3, "station_iron")
        for y in (6, 14, 22, 30, 38):
            kits.patch(c, box, side, y, 4, y+4, 6, "station_window")
            kits.patch(c, box, side, y, 7, y+4, 8, "station_iron")
    for y in (12, 20, 28, 36):
        arch(c, y)
    # One lower tie carries the stopped clock.
    c.fill(6, 20, 7, 12, 21, 10, "station_iron")
    c.prop("station_clock", 9, 20.5, 7, 270, "scale=1")
    c.add("glow 9 18.93 5.12 3.85 2.39 1.12")
    for x, y in ((5.5, 10.9), (12.5, 19), (5.5, 27), (12.5, 35)):
        station.lamp(c, x, y, 2)
    for y in (8, 16, 24, 32, 40):
        if y != 16:
            hub.bench(c, 5, y, 2, 0, style=3, width=3)
        hub.bench(c, 13, y, 2, 180, style=3, width=3)
    # The punched stub is at the far end of the sill, past the speaking slot.
    station.tickets(c, 4, 16.1, 2, 0)
    c.keep("keep_ticket", 4.33, 15.57, 2.97, 9)
    kits.patch(c, box, "w", 14, 4, 18, 6, "station_board")
    kits.patch(c, box, "n", 6, 6, 12, 8, "station_board")
    c.prop("suitcase", 6.2, 8.7, 2, 13)
    c.prop("suitcase", 11.85, 16.1, 2, 164)
    c.prop("steamer_trunk", 6.37, 23, 2, -9)
    c.prop("hatbox", 6.37, 23, 2.57, -19)
    c.prop("station_cart", 11.55, 32.8, 2, 151)
    c.prop("station_bell", 4, 18.8, 3.95)
    # Leave the light on the punched ticket after the queue has gone.
    c.add("glow 5.21 16.23 4.27 3.17 1.88 .71")
    c.write("+y", 7.72, 44, 5.18, "WAY OUT", .75, face="station")
    kits.gate(c, 8, 4, 2, "s", 1, "nowhere", 0, "station_iron", "station_brick",
              door=(3, "station_lamp"))
    c.log("-y", 14, 4, 3)
    c.add("glow 12.55 5.42 3.88 2.1 2.26 1.93")
    c.sky(*station.SKY)
    exit_bay = station.doorway(c, 8, 44, 2, "n", style="platform")
    c.side(*exit_bay, "n", "sky")
    hub.gate(c, "n", exit_bay, 2, "nowhere", 0)
    c.prop("station_leaves", 9, 43.99, 2, 270)
    c.add("glow 9 43.29 4.68 3.28 1.92 .84")
    for y, width in ((43, 4), (42, 3), (41, 2), (40, 1)):
        x = 9-width//2
        kits.patch(c, box, "down", x, y, x+width, y+1, "station_snow")
    # Compacted prints pick their way out through the last drift.
    for x, y in ((9.48, 40.74), (9.4, 41.5), (9.26, 42.29), (9.2, 43.04),
                 (9.18, 43.7), (9.19, 44.38)):
        c.add(f"decal -z 306 {x} {y} 2 scale=.61 ink=865")
    station.snow(c, 9, 41.5, 2, 4, 5, 3.4, 83)
    c.add("start at=9,9,2 p0=90 p1=4")
    # The iron feet interrupt the skirting. Carry the line out around each.
    route = [(8.5, 4.5, 2), (8.5, 6.5, 2), (5.5, 6.5, 2)]
    for y in (12, 20, 28, 36):
        route.extend([(5.5, y-.5, 2), (6.5, y-.5, 2), (6.5, y+1.5, 2), (5.5, y+1.5, 2)])
    kits.yarn(c, "halt", route + [(5.5, 42.5, 2), (8.5, 42.5, 2), (8.5, 43.5, 2)])
    c.prop("frost_tail", 4.38, 16.68, 2.96, 6)
    return c, """
cam thread 5.65 15.06 3.32 122 -22
wait 180
cam arch 8.4 9.2 3.6 87 8
cam slate 12.5 5.85 3.6 270 -3
go 9 14
cam clock 8.8 15.3 3.6 95 19
go 8 18
cam tickets 7.55 18.3 3.6 211 6
cam counter 5.91 15.29 3.6 146 -12
cam ticket 5.18 15.78 3.6 194 -31
go 9 37
cam snow 10.8 39 3.6 112 7
go 9 43
cam reverse 9 43.3 3.6 270 4
expect near 9 43 2 .4
expect ground
"""


def train(c):
    """A snub nose, two lamps, a short stack and a carriage receding into the dusk."""
    c.fill(11, 13, 2, 15, 26, 6, "station_iron")
    c.paint(12, 13, 3, 14, 14, 5, "-y", "hub_stone")
    c.fill(12, 14, 6, 14, 15, 8, "hub_stone")
    c.fill(11, 16, 6, 15, 26, 7, "station_iron")
    c.paint(11, 16, 6, 15, 26, 7, "+z", "station_snow")
    c.paint(11, 13, 2, 15, 14, 3, "-y", "hub_stone")
    c.paint(11, 16, 6, 15, 26, 7, "-x", "station_snow")
    c.paint(11, 13, 2, 15, 26, 3, "-x", "hub_stone")
    c.paint(11, 13, 2, 15, 26, 3, "+x", "hub_stone")
    for x in (11, 14):
        c.paint(x, 13, 3, x+1, 14, 4, "-y", "station_lamp")
    for y in (16, 20, 22):
        c.paint(11, y, 4, 15, y+2, 6, "-x", "station_window")
        c.paint(11, y, 4, 15, y+2, 6, "+x", "station_window")
    c.paint(12, 16, 5, 14, 17, 7, "-y", "station_window")


@region("station_platform", "THE LAST TRAIN")
def platform():
    """Blue evening beyond the edge of the cobbles, with one seat still under a lamp."""
    c = Place("THE LAST TRAIN", 24, 30, 13, rock="station_snow", detail=-1, exposure=1.2)
    c.sky(*station.SKY)
    box = 4, 4, 2, 20, 26, 10
    c.room(*box, floor="station_snow", walls="sky", ceil="sky")
    kits.patch(c, box, "down", 5, 4, 10, 26, "station_cobbles")
    kits.patch(c, box, "down", 12, 4, 14, 26, "station_rails")
    kits.patch(c, box, "down", 16, 4, 18, 26, "station_rails")
    for side in ("n", "s"):
        kits.patch(c, box, side, 4, 2, 11, 6, "station_brick")
        kits.patch(c, box, side, 4, 6, 11, 7, "station_iron")
    train(c)
    c.prop("frozen_steam", 13, 15.69, 8, 270)
    c.write("+y", 12.48, 13, 3.91, "17", 1.1, face="station")
    hub.bench(c, 5.35, 14, 2, 0, style=3, width=2.8)
    station.lamp(c, 5.55, 12.25, 2)
    c.prop("suitcase", 6.25, 15.3, 2, -14)
    c.prop("signal_mast", 18.81, 10, 2, 270, "in=still_snow")
    c.prop("lost_glove", 10.38, 8.5, 2, 180)
    c.prop("snow_shovel", 4.96, 25.61, 2, 290)
    station.snow(c, 12, 8.4, 2, 15, 8, 6.2, 208)
    station.snow(c, 7.4, 19, 2, 6, 13, 5.8, 192)
    kits.gate(c, 7, 4, 2, "s", 1, "nowhere", 0, "station_iron", "station_brick",
              wide=3, door=(3, "station_lamp"))
    kits.gate(c, 7, 26, 2, "n", 2, "nowhere", 0, "station_iron", "station_planks")
    kits.patch(c, box, "n", 4, 6, 8, 7, "station_sign")
    c.write("+y", 4.45, 26, 6.21, "PLATFORM", .78, face="station")
    for x in (6.43, 9.57):
        station.bracket(c, x, 26, 4.25, 270)
    c.add("start at=8,5,2 p0=90 p1=4")
    kits.yarn(c, "halt", [(8.5, 4.5, 2), (8.5, 7.5, 2), (10.5, 7.5, 2),
                          (10.5, 23.5, 2), (8.5, 23.5, 2), (8.5, 25.5, 2)])
    c.prop("frost_tail", 10.38, 8.5, 3.07, 180)
    return c, """
cam thread 8.85 7.08 3.32 51 -11
wait 150
cam arrival 8.25 5.2 3.6 78 4
cam glove 8.61 7.88 3.6 24 -5
go 9 9
cam rails 12.8 5.8 3.6 87 -3
go 8 13
cam seat 8.7 12.6 3.6 153 -5
go 8 22
cam carriage 6.2 22.6 3.6 -51 5
cam way 7.51 20.63 3.6 90 9
go 8 25
cam reverse 8 25.58 3.6 282 4
expect near 8 25 2 .4
expect ground
"""


@region("station_waiting", "THE WAITING ROOM")
def waiting():
    """The last cup of tea before the terminus. Frost comes down behind the stove."""
    c = Place("THE WAITING ROOM", 16, 14, 9, rock="station_brick", exposure=1.2,
              ambient=(.04, .057, .083))
    box = 4, 4, 2, 12, 10, 6
    c.room(*box, floor="station_planks", ceil="station_planks", walls="station_iron")
    for side, end in (("w", 10), ("n", 12), ("e", 10), ("s", 12)):
        kits.patch(c, box, side, 4, 2, end, 3, "station_planks")
        kits.patch(c, box, side, 4, 5, end, 6, "station_ice_wall")
    kits.patch(c, box, "w", 6, 4, 8, 6, "station_window")
    kits.patch(c, box, "down", 4, 9, 12, 10, "station_ice")
    kits.patch(c, box, "down", 7, 4, 9, 5, "station_snow")
    station.window(c, "n", 6, 10, 3, 4, 2)
    station.stove(c, 12, 8.1, 2, 180)
    c.prop("kettle", 11.4, 8.1, 3.06, 184)
    c.prop("coal_scuttle", 10.91, 8.98, 2, 204)
    hub.bench(c, 4.1, 7.7, 2, 0, style=3, width=3)
    # The saucer is still on the edge.
    c.prop("spilled_tea", 4.71, 8.01, 2.45, 289)
    c.prop("luggage_rack", 4, 8.99, 3.46, 0)
    c.add("glow 5.15 7.77 3.59 1.79 1.14 .64")
    c.prop("steamer_trunk", 5.29, 5.14, 2, 15)
    c.prop("hatbox", 5.29, 5.14, 2.57, 15)
    kits.gate(c, 12, 5, 2, "e", 2, "nowhere", 0, "station_iron", "sky",
              door=(3, "station_lamp"))
    kits.patch(c, box, "e", 5, 5, 7, 6, "hub_stone")
    c.write("+x", 12, 6.94, 5.31, "TERMINUS", .47, face="station")
    c.prop("station_leaves", 11.99, 6, 2, 180)
    c.add("glow 11.25 6 4.68 3.28 1.92 .84")
    # The snow on somebody's boots wore off as they crossed the boards.
    for x, y, ink in ((9.48, 5.93, "987"), (10.26, 5.8, "bba"), (11.02, 5.72, "dcc"),
                      (11.68, 5.75, "fed"), (12.43, 5.78, "fed")):
        c.add(f"decal -z 306 {x} {y} 2 rot=1 scale=.61 ink={ink}")
    kits.gate(c, 7, 4, 2, "s", 1, "nowhere", 0, "station_iron", "station_ice_wall")
    c.add("start at=8,5,2 p0=90 p1=4")
    kits.yarn(c, "halt", [(7.5, 4.5, 2), (7.5, 5.5, 2), (6.5, 5.5, 2),
                          (6.5, 9.5, 2), (9.5, 9.5, 2), (9.5, 6.5, 2), (11.5, 6.5, 2)])
    kits.yarn(c, "halt", [(4, 8.5, 4.5), (4, 9.5, 4.5), (4, 9.5, 2.5)], "-x")
    c.prop("frost_tail", 4.46, 9.51, 4.24, 350)
    return c, """
cam thread 6.61 8.74 3.47 158 8
wait 130
cam room 7 4.8 3.6 74 -3
go 9 7
cam fire 9.18 6.38 3.6 36 -17
go 6 7
cam tea 6.35 6.35 3.6 134 -21
cam saucer 5.72 7.26 3.6 142 -39
cam terminus 7.7 7.02 3.6 351 6
cam reverse 11.52 5.71 3.6 147 -7
go 8 8
cam door 8.9 9.3 3.6 -105 -9
expect near 8 8 2 .4
expect ground
"""
